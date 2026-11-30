//------------------------------------------------------------------------------------------------
//! ATH_PlayerFactionEditorAttribute
//! Athena - Game Master Overhaul
//!
//! Adds the same Faction selector UI used by AI groups (SCR_BaseFactionEditableAttribute)
//! directly to Player characters and Player delegates in Game Master Properties, allowing
//! Game Masters to switch a player's faction on the fly.
//------------------------------------------------------------------------------------------------

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_PlayerFactionEditorAttribute : SCR_BaseFactionEditableAttribute
{
	//------------------------------------------------------------------------------------------------
	void ATH_PlayerFactionEditorAttribute()
	{
		if (!m_aValues)
			m_aValues = new array<ref SCR_EditorAttributeFloatStringValueHolder>();

		m_iButtonsOnRow = 4;
		m_bUseIcon = true;
		m_bHasButtonDescription = true;
		m_sButtonDescription = "%1";
	}

	//------------------------------------------------------------------------------------------------
	void ATH_ApplyVanillaFactionPresentation(ResourceName layout, ResourceName categoryConfig)
	{
		if (!layout.IsEmpty())
			m_Layout = layout;
		if (!categoryConfig.IsEmpty())
			m_CategoryConfig = categoryConfig;
	}

	//------------------------------------------------------------------------------------------------
	protected int ATH_ResolvePlayerIdFromEditable(SCR_EditableEntityComponent editableEntity, GenericEntity entity)
	{
		if (editableEntity)
		{
			int editablePid = editableEntity.GetPlayerID();
			if (editablePid > 0)
				return editablePid;
		}

		if (!entity)
			return 0;

		SCR_EditablePlayerDelegateComponent playerDelegate = SCR_EditablePlayerDelegateComponent.Cast(entity.FindComponent(SCR_EditablePlayerDelegateComponent));
		if (playerDelegate && playerDelegate.GetPlayerID() > 0)
			return playerDelegate.GetPlayerID();

		int mainPid = SCR_PossessingManagerComponent.GetPlayerIdFromMainEntity(entity);
		if (mainPid > 0)
			return mainPid;

		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (playerMgr)
			return playerMgr.GetPlayerIdFromControlledEntity(entity);

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected override void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = new array<ref SCR_EditorAttributeFloatStringValueHolder>();

		super.CreatePresets();
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		GenericEntity owner = editableEntity.GetOwner();
		int targetPlayerId = ATH_ResolvePlayerIdFromEditable(editableEntity, owner);
		if (targetPlayerId <= 0)
			return null;

		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return null;

		Faction faction = ATH_GetPlayerFaction(editableEntity, owner, targetPlayerId);
		if (!faction)
			return null;

		SCR_DelegateFactionManagerComponent delegateFactionManager = SCR_DelegateFactionManagerComponent.GetInstance();
		if (!delegateFactionManager)
			return null;

		SCR_SortedArray<SCR_EditableFactionComponent> factionDelegates = new SCR_SortedArray<SCR_EditableFactionComponent>();
		int count = delegateFactionManager.GetSortedFactionDelegates(factionDelegates);
		if (factionDelegates.IsEmpty())
			return null;

		int factionIndex = factionManager.GetFactionIndex(faction);
		for (int i = 0; i < count; i++)
		{
			if (factionDelegates.GetValue(i).GetFactionIndex() == factionIndex)
				return SCR_BaseEditorAttributeVar.CreateInt(i);
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected Faction ATH_GetPlayerFaction(SCR_EditableEntityComponent editableEntity, GenericEntity entity, int targetPlayerId)
	{
		SCR_FactionManager factionMgr = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (factionMgr)
		{
			Faction playerFaction = factionMgr.GetPlayerFaction(targetPlayerId);
			if (playerFaction)
				return playerFaction;
		}

		IEntity charEntity = entity;
		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!ChimeraCharacter.Cast(charEntity) && playerMgr)
			charEntity = playerMgr.GetPlayerControlledEntity(targetPlayerId);

		if (charEntity)
		{
			FactionAffiliationComponent factionAff = FactionAffiliationComponent.Cast(charEntity.FindComponent(FactionAffiliationComponent));
			if (factionAff && factionAff.GetAffiliatedFaction())
				return factionAff.GetAffiliatedFaction();
		}

		if (editableEntity)
			return editableEntity.GetFaction();

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !Replication.IsServer())
			return;

		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;

		GenericEntity entity = editableEntity.GetOwner();
		int targetPlayerId = ATH_ResolvePlayerIdFromEditable(editableEntity, entity);
		if (targetPlayerId <= 0)
			return;

		FactionManager factionManager = GetGame().GetFactionManager();
		SCR_DelegateFactionManagerComponent delegateFactionManager = SCR_DelegateFactionManagerComponent.GetInstance();
		if (!factionManager || !delegateFactionManager)
			return;

		SCR_SortedArray<SCR_EditableFactionComponent> factionDelegates = new SCR_SortedArray<SCR_EditableFactionComponent>();
		int count = delegateFactionManager.GetSortedFactionDelegates(factionDelegates);
		int selectedIdx = var.GetInt();
		if (selectedIdx < 0 || selectedIdx >= count)
			return;

		int factionIndex = factionDelegates.GetValue(selectedIdx).GetFactionIndex();
		Faction faction = factionManager.GetFactionByIndex(factionIndex);
		if (!faction)
			return;

		PlayerManager playerMgr = GetGame().GetPlayerManager();
		if (!playerMgr)
			return;

		// 1. Update the player's PlayerController & SCR_FactionManager affiliation (replicates to all clients)
		PlayerController pc = playerMgr.GetPlayerController(targetPlayerId);
		if (pc)
		{
			SCR_PlayerFactionAffiliationComponent playerFactionComp = SCR_PlayerFactionAffiliationComponent.Cast(pc.FindComponent(SCR_PlayerFactionAffiliationComponent));
			if (playerFactionComp && playerFactionComp.GetAffiliatedFaction() != faction)
			{
				playerFactionComp.SetFaction_S(faction);
			}
		}

		// 2. Move the player out of their old faction's squad and into an available squad of the new faction
		SCR_GroupsManagerComponent groupsMgr = SCR_GroupsManagerComponent.GetInstance();
		if (groupsMgr)
		{
			SCR_AIGroup currentGroup = groupsMgr.GetPlayerGroup(targetPlayerId);
			if (currentGroup && currentGroup.GetFaction() != faction)
			{
				currentGroup.RemovePlayer(targetPlayerId);
			}

			if (!groupsMgr.GetPlayerGroup(targetPlayerId))
			{
				SCR_AIGroup newGroup = groupsMgr.GetFirstNotFullForFaction(faction);
				if (!newGroup)
				{
					SCR_Faction scrFaction = SCR_Faction.Cast(faction);
					if (scrFaction && scrFaction.IsPlayable() && !scrFaction.GetCanCreateOnlyPredefinedGroups())
						newGroup = groupsMgr.CreateNewPlayableGroup(faction);
				}

				if (newGroup)
					groupsMgr.AddPlayerToGroup(newGroup.GetGroupID(), targetPlayerId);
			}
		}

		// 3. Update the player's live controlled character's FactionAffiliationComponent & replicate to all clients
		IEntity charEntity = entity;
		if (!ChimeraCharacter.Cast(charEntity))
			charEntity = playerMgr.GetPlayerControlledEntity(targetPlayerId);

		if (charEntity)
		{
			SCR_EditableEntityComponent charEditable = SCR_EditableEntityComponent.Cast(charEntity.FindComponent(SCR_EditableEntityComponent));
			if (charEditable)
			{
				charEditable.ATH_SetFactionOverride(factionIndex);
			}
			else
			{
				FactionAffiliationComponent charFactionComp = FactionAffiliationComponent.Cast(charEntity.FindComponent(FactionAffiliationComponent));
				if (charFactionComp)
					charFactionComp.SetAffiliatedFaction(faction);
			}
		}

		// 4. Refresh the player delegate icon in Game Master if the GM clicked the delegate
		if (entity)
		{
			SCR_EditablePlayerDelegateComponent delegateComp = SCR_EditablePlayerDelegateComponent.Cast(entity.FindComponent(SCR_EditablePlayerDelegateComponent));
			if (delegateComp)
				delegateComp.ATH_SetFactionOverride(factionIndex);
		}

		Print(string.Format("ATH_PlayerFactionEditorAttribute: Switched player %1 to faction '%2'.", targetPlayerId, faction.GetFactionKey()), LogLevel.NORMAL);
	}
}

//------------------------------------------------------------------------------------------------
// Automatically copy the exact vanilla ButtonBox layout from SCR_BaseFactionEditableAttribute
// and Character category from SCR_CharacterBloodEditorAttribute so ATH_PlayerFactionEditorAttribute
// matches the AI faction selector UI 1:1.
modded class SCR_AttributesManagerEditorComponentClass : SCR_BaseEditorComponentClass
{
	void SCR_AttributesManagerEditorComponentClass(IEntityComponentSource componentSource, IEntitySource parentSource, IEntitySource prefabSource)
	{
		ATH_PlayerFactionEditorAttribute playerFactionAttr = null;
		ResourceName factionButtonLayout = ResourceName.Empty;
		ResourceName characterCategory = ResourceName.Empty;

		foreach (SCR_BaseEditorAttribute attr : m_aAttributes)
		{
			if (!attr)
				continue;

			if (ATH_PlayerFactionEditorAttribute.Cast(attr))
			{
				playerFactionAttr = ATH_PlayerFactionEditorAttribute.Cast(attr);
				continue;
			}

			if (factionButtonLayout.IsEmpty() && SCR_BaseFactionEditableAttribute.Cast(attr))
				factionButtonLayout = attr.GetLayout();

			if (characterCategory.IsEmpty() && SCR_BloodEditorAttribute.Cast(attr))
				characterCategory = attr.GetCategoryConfig();
		}

		if (playerFactionAttr)
			playerFactionAttr.ATH_ApplyVanillaFactionPresentation(factionButtonLayout, characterCategory);
	}
}

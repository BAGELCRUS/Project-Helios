[ComponentEditorProps(category: "GameScripted/Intel", description: "Component that opens a custom UI to configure and spawn intel when placed in Game Master.")]
class ATHENA_IntelSpawnerComponentClass : ScriptComponentClass
{
}

class ATHENA_IntelSpawnerComponent : ScriptComponent
{
	[Attribute("{6AE58B21CE701D23}UI/layouts/Intel/IntelSpawnerDialog.layout", UIWidgets.ResourcePickerThumbnail, desc: "The UI layout opened when spawning intel in GM.", params: "layout", category: "Intel Spawner")]
	protected ResourceName m_sUI;

	[Attribute("{5256290A5C99C729}Prefabs/Props/Military/AmmoBoxes/EquipmentBoxStack/US/EquipmentBoxStack_US_01__intel_Test.et", UIWidgets.ResourcePickerThumbnail, desc: "Fallback Intel prefab if none is selected in config.", params: "et", category: "Intel Spawner")]
	protected ResourceName m_DefaultFallbackPrefab;

	[Attribute("Confidential Intel", UIWidgets.EditBox, desc: "Default Title shown in the Spawner UI.", category: "Intel Defaults")]
	protected string m_sDefaultTitle;

	[Attribute("Document", UIWidgets.EditBox, desc: "Default Type shown in the Spawner UI.", category: "Intel Defaults")]
	protected string m_sDefaultType;

	[Attribute("Top secret description...", UIWidgets.EditBoxMultiline, desc: "Default Description shown in the Spawner UI.", category: "Intel Defaults")]
	protected string m_sDefaultDescription;

	[Attribute("Read Intel", UIWidgets.EditBox, desc: "Default Action Text shown in the Spawner UI.", category: "Intel Defaults")]
	protected string m_sDefaultActionText;

	[Attribute("1", UIWidgets.ComboBox, desc: "Default Share Type in the Spawner UI.", enums: ParamEnumArray.FromEnum(EAthenaIntelShareType), category: "Intel Defaults")]
	protected EAthenaIntelShareType m_DefaultShareType;

	[Attribute("false", UIWidgets.CheckBox, desc: "Default Ping GM setting in the Spawner UI.", category: "Intel Defaults")]
	protected bool m_bDefaultPingGM;

	[Attribute("false", UIWidgets.CheckBox, desc: "Default Delete on Completion setting in the Spawner UI.", category: "Intel Defaults")]
	protected bool m_bDefaultDeleteOnCompletion;

	[Attribute("0", UIWidgets.Slider, desc: "Default Action Duration (seconds) in the Spawner UI.", params: "0 60 1", category: "Intel Defaults")]
	protected float m_fDefaultActionDuration;

	protected bool m_bDialogOpened = false;

	//------------------------------------------------------------------------------------------------
	string GetDefaultTitle() { return m_sDefaultTitle; }
	string GetDefaultType() { return m_sDefaultType; }
	string GetDefaultDescription() { return m_sDefaultDescription; }
	string GetDefaultActionText() { return m_sDefaultActionText; }
	EAthenaIntelShareType GetDefaultShareType() { return m_DefaultShareType; }
	bool GetDefaultPingGM() { return m_bDefaultPingGM; }
	bool GetDefaultDeleteOnCompletion() { return m_bDefaultDeleteOnCompletion; }
	float GetDefaultActionDuration() { return m_fDefaultActionDuration; }
	ResourceName GetDefaultFallbackPrefab() { return m_DefaultFallbackPrefab; }

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		if (!GetGame().InPlayMode())
			return;

		// Wait briefly for Game Master placement state to finish initializing
		GetGame().GetCallqueue().CallLater(CheckGMSpawn, 150, false, owner);
	}

	//------------------------------------------------------------------------------------------------
	void CheckGMSpawn(IEntity owner)
	{
		if (!owner || m_bDialogOpened)
			return;

		// Ignore ghost preview entities while dragging in Game Master
		SCR_EditablePreviewComponent previewComp = SCR_EditablePreviewComponent.Cast(owner.FindComponent(SCR_EditablePreviewComponent));
		if (previewComp)
			return;

		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || !editorManager.IsOpened())
			return;

		// Only auto-open for the specific Game Master who placed this module (never for other GMs in the session)
		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		SCR_EditableEntityComponent editableComp = SCR_EditableEntityComponent.Cast(owner.FindComponent(SCR_EditableEntityComponent));
		if (editableComp)
		{
			SCR_EditableEntityAuthor author = editableComp.GetAuthor();
			if (author && author.m_iAuthorID > 0)
			{
				if (author.m_iAuthorID != localPlayerId)
					return;

				OpenIntelSpawnerUI(owner);
				return;
			}
		}

		// In multiplayer, wait for SCR_PlacingEditorComponent::CreateEntityOwner (which runs only on the placing GM)
		if (Replication.IsRunning() && !Replication.IsServer())
			return;

		// On a listen-server or offline Workbench with multiple players, verify the entity is selected by this local GM
		SCR_BaseEditableEntityFilter selectedFilter = SCR_BaseEditableEntityFilter.GetInstance(EEditableEntityState.SELECTED);
		if (Replication.IsRunning() && editableComp && selectedFilter && !selectedFilter.Contains(editableComp))
			return;

		OpenIntelSpawnerUI(owner);
	}

	//------------------------------------------------------------------------------------------------
	void OpenIntelSpawnerUI(IEntity owner)
	{
		if (m_bDialogOpened)
			return;

		m_bDialogOpened = true;
		Print("ATHENA_IntelSpawnerComponent: Opening Intel Spawner Dialog UI.", LogLevel.NORMAL);
		ATHENA_IntelSpawnerDialogUI.Open(this);
	}

	//------------------------------------------------------------------------------------------------
	void SpawnConfiguredIntel(
		ResourceName prefab,
		string title,
		string intelType,
		string description,
		string actionText,
		EAthenaIntelShareType shareType,
		bool pingGM,
		bool deleteOnCompletion,
		int soundIndex,
		float actionDuration
	)
	{
		ResourceName prefabToSpawn = prefab;
		if (prefabToSpawn.IsEmpty())
			prefabToSpawn = m_DefaultFallbackPrefab;
		if (prefabToSpawn.IsEmpty())
			prefabToSpawn = ATHENA_IntelConfig.FALLBACK_PREFAB;

		// Pack shareType (0..15), pingGM (16), deleteOnCompletion (32),
		// soundIndex (0..1023 * 64), and actionDuration in tenths of a second (0..1023 * 65536)
		// to stay within Enfusion's 8-parameter RPC limit.
		int packedFlags = (shareType & 0x0F);
		if (pingGM)
			packedFlags = packedFlags | 16;
		if (deleteOnCompletion)
			packedFlags = packedFlags | 32;
		if (soundIndex > 0)
			packedFlags = packedFlags + ((soundIndex & 0x3FF) * 64);

		int durationTenths = Math.ClampInt(Math.Round(actionDuration * 10.0), 0, 1023);
		packedFlags = packedFlags + ((durationTenths & 0x3FF) * 65536);

		if (Replication.IsServer())
		{
			ServerSpawnConfiguredIntel(
				prefabToSpawn,
				title,
				intelType,
				description,
				actionText,
				packedFlags
			);
			return;
		}

		// On a dedicated server, the placed spawner module is server-owned, so relay the spawn
		// via the local client's PlayerController-owned ATHENA_PlayerIntelComponent.
		ATHENA_PlayerIntelComponent playerIntel = ATHENA_PlayerIntelComponent.GetLocalInstance();
		RplId spawnerId = Replication.FindItemId(this);
		if (playerIntel && spawnerId.IsValid())
		{
			playerIntel.RequestSpawnConfiguredIntelOnServer(
				spawnerId,
				prefabToSpawn,
				title,
				intelType,
				description,
				actionText,
				packedFlags
			);
		}
		else
		{
			Rpc(
				RpcDo_SpawnConfiguredIntel,
				prefabToSpawn,
				title,
				intelType,
				description,
				actionText,
				packedFlags
			);
		}
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcDo_SpawnConfiguredIntel(
		ResourceName prefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		ServerSpawnConfiguredIntel(
			prefab,
			title,
			intelType,
			description,
			actionText,
			packedFlags
		);
	}

	//------------------------------------------------------------------------------------------------
	void ServerSpawnConfiguredIntel(
		ResourceName prefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		EAthenaIntelShareType shareType = (packedFlags & 0x0F);
		bool pingGM = ((packedFlags & 16) != 0);
		bool deleteOnCompletion = ((packedFlags & 32) != 0);
		int soundShifted = packedFlags / 64;
		int soundIndex = (soundShifted & 0x3FF);
		int durationShifted = packedFlags / 65536;
		int durationTenths = (durationShifted & 0x3FF);
		float actionDuration = durationTenths * 0.1;

		ResourceName actionSound = "";
		string soundStart = "";
		string soundEnd = "";

		ATHENA_IntelConfig config = ATHENA_IntelConfig.LoadConfig();
		if (config && config.m_aActionSounds && soundIndex >= 0 && soundIndex < config.m_aActionSounds.Count())
		{
			ATHENA_IntelSoundSetting soundSetting = config.m_aActionSounds[soundIndex];
			if (soundSetting)
			{
				actionSound = soundSetting.m_ActionSound;
				soundStart = soundSetting.m_sActionSoundEventStart;
				soundEnd = soundSetting.m_sActionSoundEventEnd;
			}
		}

		vector mat[4];
		owner.GetTransform(mat);

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform = mat;

		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
		{
			Print("ATHENA_IntelSpawnerComponent: Failed to load prefab resource: " + prefab, LogLevel.ERROR);
			return;
		}

		IEntity newIntel = GetGame().SpawnEntityPrefab(res, owner.GetWorld(), params);
		if (newIntel)
		{
			ATHENA_IntelComponent intelComp = ATHENA_IntelComponent.Cast(newIntel.FindComponent(ATHENA_IntelComponent));
			if (intelComp)
			{
				intelComp.ApplyIntelSettings(
					title,
					intelType,
					description,
					actionText,
					shareType,
					pingGM,
					deleteOnCompletion,
					actionSound,
					soundStart,
					soundEnd,
					actionDuration
				);
			}
			else
			{
				Print("ATHENA_IntelSpawnerComponent: Spawned prefab does not have an ATHENA_IntelComponent!", LogLevel.WARNING);
			}

			// Delete the temporary spawner module
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
		}
	}
}

//------------------------------------------------------------------------------------------------
// Hook SCR_PlacingEditorComponent so the Intel Spawner Dialog opens exclusively on the Game Master
// client who placed the module (CreateEntityOwner is an RplRcver.Owner RPC).
modded class SCR_PlacingEditorComponent
{
	override protected void CreateEntityOwner(int prefabID, array<RplId> entityIds, int entityIndex, int isQueue, bool hasRecipients, RplId currentLayerID, int attempt)
	{
		super.CreateEntityOwner(prefabID, entityIds, entityIndex, isQueue, hasRecipients, currentLayerID, attempt);

		if (!entityIds || entityIds.IsEmpty())
			return;

		foreach (RplId id : entityIds)
		{
			SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(Replication.FindItem(id));
			if (!editable || !editable.GetOwner())
				continue;

			ATHENA_IntelSpawnerComponent spawner = ATHENA_IntelSpawnerComponent.Cast(editable.GetOwner().FindComponent(ATHENA_IntelSpawnerComponent));
			if (spawner)
				spawner.OpenIntelSpawnerUI(editable.GetOwner());
		}
	}
}

//------------------------------------------------------------------------------------------------
// Guarantee ATHENA's system modules stay registered in Game Master's placeable entities
// regardless of mod load order or other mods overriding Systems.conf / EditorModeEdit.et.
modded class SCR_PlacingEditorComponentClass
{
	protected static const ResourceName ATHENA_INTEL_SPAWNER_PREFAB = "{78F30CAF558BC0F6}PrefabsEditable/Auto/Intel/E_ATHENA_IntelSpawnerModule.et";
	protected static const ResourceName ATHENA_GRASS_CUTTER_PREFAB = "{6AF4C2029C4F5E21}PrefabsEditable/Auto/Systems/E_ATHENA_GrassCutterModule.et";

	//------------------------------------------------------------------------------------------------
	void SCR_PlacingEditorComponentClass(IEntityComponentSource componentSource, IEntitySource parentSource, IEntitySource prefabSource)
	{
		// Only inject into Game Master Edit mode (skip Campaign/Free-Roam Building subclasses)
		if (SCR_CampaignBuildingPlacingEditorComponentClass.Cast(this))
			return;

		if (!m_Registries)
			m_Registries = {};

		array<ResourceName> requiredPrefabs = {
			ATHENA_INTEL_SPAWNER_PREFAB,
			ATHENA_GRASS_CUTTER_PREFAB
		};

		// Find which required prefabs are missing from any exposed registry
		SCR_PlaceableEntitiesRegistry targetRegistry = null;
		array<ResourceName> missingPrefabs = {};
		foreach (ResourceName reqPrefab : requiredPrefabs)
		{
			bool found = false;
			foreach (SCR_PlaceableEntitiesRegistry registry : m_Registries)
			{
				if (!registry || !registry.IsExposed())
					continue;

				targetRegistry = registry;
				array<ResourceName> prefabs = registry.GetPrefabs();
				if (prefabs && prefabs.Contains(reqPrefab))
				{
					found = true;
					break;
				}
			}

			if (!found)
				missingPrefabs.Insert(reqPrefab);
		}

		if (missingPrefabs.IsEmpty())
			return;

		// If Systems.conf was overwritten by another mod, inject missing prefabs into an exposed registry
		if (targetRegistry)
		{
			targetRegistry.AddPrefabs(missingPrefabs);
		}
		else
		{
			Resource containerRes = BaseContainerTools.LoadContainer("{3A9124B8692C3F39}Configs/Editor/PlaceableEntities/Systems/Systems.conf");
			if (containerRes && containerRes.IsValid())
			{
				SCR_PlaceableEntitiesRegistry fallbackReg = SCR_PlaceableEntitiesRegistry.Cast(BaseContainerTools.CreateInstanceFromContainer(containerRes.GetResource().ToBaseContainer()));
				if (fallbackReg)
				{
					array<ResourceName> regPrefabs = fallbackReg.GetPrefabs();
					array<ResourceName> toAdd = {};
					foreach (ResourceName missing : missingPrefabs)
					{
						if (!regPrefabs || !regPrefabs.Contains(missing))
							toAdd.Insert(missing);
					}
					if (!toAdd.IsEmpty())
						fallbackReg.AddPrefabs(toAdd);
					m_Registries.Insert(fallbackReg);
				}
			}
		}

		// Rebuild flat prefab index table so GetPrefab() / GetPrefabID() / CountPrefabs() match on both Client and Server
		m_aIndexes.Clear();
		m_iPrefabCount = 0;
		foreach (SCR_PlaceableEntitiesRegistry reg : m_Registries)
		{
			if (!reg)
			{
				m_aIndexes.Insert(m_iPrefabCount);
				continue;
			}

			array<ResourceName> regPrefabs = reg.GetPrefabs();
			m_aIndexes.Insert(m_iPrefabCount);
			if (regPrefabs)
				m_iPrefabCount += regPrefabs.Count();
		}
	}
}

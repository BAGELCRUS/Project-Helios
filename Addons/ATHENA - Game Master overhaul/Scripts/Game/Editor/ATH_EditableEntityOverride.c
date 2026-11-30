//------------------------------------------------------------------------------------------------
//! ATH_EditableEntityOverride
//! Athena - Game Master Overhaul
//!
//! Adds replicated Game Master state (Invisibility and Vehicle Lock) to SCR_EditableEntityComponent
//! so changes made by the server in Game Master Attributes replicate reliably to all clients.
//------------------------------------------------------------------------------------------------

modded class SCR_EditableEntityComponent : ScriptComponent
{
	[RplProp(onRplName: "ATH_OnInvisibilityChanged")]
	protected bool m_bATH_IsInvisible;

	[RplProp(onRplName: "ATH_OnVehicleLockChanged")]
	protected bool m_bATH_IsVehicleLocked;

	[RplProp(onRplName: "ATH_OnEngineForcedChanged")]
	protected bool m_bATH_EngineForcedOn;

	[RplProp(onRplName: "ATH_OnLightsForcedChanged")]
	protected int m_iATH_LightsForcedState;

	[RplProp(onRplName: "ATH_OnFactionOverrideChanged")]
	protected int m_iATH_FactionOverrideIndex = -1;

	//------------------------------------------------------------------------------------------------
	// Invisibility
	//------------------------------------------------------------------------------------------------
	bool ATH_IsInvisible()
	{
		return m_bATH_IsInvisible;
	}

	//------------------------------------------------------------------------------------------------
	void ATH_SetInvisible(bool invisible)
	{
		m_bATH_IsInvisible = invisible;
		Replication.BumpMe();
		ATH_OnInvisibilityChanged();

		IEntity owner = GetOwner();
		if (owner)
		{
			PerceptionComponent perception = PerceptionComponent.Cast(owner.FindComponent(PerceptionComponent));
			if (perception)
			{
				if (m_bATH_IsInvisible)
					perception.SetPerceptionFactor(0.0);
				else
					perception.SetPerceptionFactor(1.0);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_OnInvisibilityChanged()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (m_bATH_IsInvisible)
			owner.ClearFlags(EntityFlags.VISIBLE, true);
		else
			owner.SetFlags(EntityFlags.VISIBLE, true);

		CharacterIdentityComponent identity = CharacterIdentityComponent.Cast(owner.FindComponent(CharacterIdentityComponent));
		if (identity)
			identity.SetVisibleAll(!m_bATH_IsInvisible);
	}

	//------------------------------------------------------------------------------------------------
	// Vehicle Lock
	//------------------------------------------------------------------------------------------------
	bool ATH_IsVehicleLocked()
	{
		return m_bATH_IsVehicleLocked;
	}

	//------------------------------------------------------------------------------------------------
	void ATH_SetVehicleLocked(bool locked)
	{
		m_bATH_IsVehicleLocked = locked;
		Replication.BumpMe();
		ATH_OnVehicleLockChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_OnVehicleLockChanged()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		BaseCompartmentManagerComponent compartmentMgr = BaseCompartmentManagerComponent.Cast(owner.FindComponent(BaseCompartmentManagerComponent));
		if (compartmentMgr)
		{
			array<BaseCompartmentSlot> compartments = {};
			compartmentMgr.GetCompartments(compartments);

			foreach (BaseCompartmentSlot slot : compartments)
			{
				slot.SetCompartmentAccessible(!m_bATH_IsVehicleLocked);
			}
		}

		SCR_BaseLockComponent lockComp = SCR_BaseLockComponent.Cast(owner.FindComponent(SCR_BaseLockComponent));
		if (lockComp)
			lockComp.SetLocked(m_bATH_IsVehicleLocked);
	}

	//------------------------------------------------------------------------------------------------
	// Vehicle Engine & Lights Overrides
	//------------------------------------------------------------------------------------------------
	bool ATH_IsEngineForcedOn()
	{
		return m_bATH_EngineForcedOn;
	}

	void ATH_SetEngineForcedOn(bool forced)
	{
		m_bATH_EngineForcedOn = forced;
		Replication.BumpMe();
		ATH_OnEngineForcedChanged();
	}

	protected void ATH_OnEngineForcedChanged()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		VehicleControllerComponent controller = VehicleControllerComponent.Cast(owner.FindComponent(VehicleControllerComponent));
		if (controller && controller.ATH_IsEngineForcedOn() != m_bATH_EngineForcedOn)
			controller.ATH_SetEngineForcedOn(m_bATH_EngineForcedOn);
	}

	int ATH_GetLightsForcedState()
	{
		return m_iATH_LightsForcedState;
	}

	void ATH_SetLightsForcedState(int state)
	{
		m_iATH_LightsForcedState = state;
		Replication.BumpMe();
		ATH_OnLightsForcedChanged();
	}

	protected void ATH_OnLightsForcedChanged()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		VehicleControllerComponent controller = VehicleControllerComponent.Cast(owner.FindComponent(VehicleControllerComponent));
		if (controller && controller.ATH_GetLightsForcedState() != m_iATH_LightsForcedState)
			controller.ATH_SetLightsForcedState(m_iATH_LightsForcedState);
	}

	//------------------------------------------------------------------------------------------------
	// Runtime Faction Override (used for switching player character faction on the fly)
	//------------------------------------------------------------------------------------------------
	void ATH_SetFactionOverride(int factionIndex)
	{
		m_iATH_FactionOverrideIndex = factionIndex;
		Replication.BumpMe();
		ATH_OnFactionOverrideChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_OnFactionOverrideChanged()
	{
		if (m_iATH_FactionOverrideIndex < 0)
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		FactionManager factionMgr = GetGame().GetFactionManager();
		if (!factionMgr)
			return;

		Faction faction = factionMgr.GetFactionByIndex(m_iATH_FactionOverrideIndex);
		if (!faction)
			return;

		FactionAffiliationComponent factionAff = FactionAffiliationComponent.Cast(owner.FindComponent(FactionAffiliationComponent));
		if (factionAff && factionAff.GetAffiliatedFaction() != faction)
			factionAff.SetAffiliatedFaction(faction);

		Refresh();
		if (GetOnUIRefresh())
			GetOnUIRefresh().Invoke();
	}
}

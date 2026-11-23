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
}

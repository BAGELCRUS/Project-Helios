modded class VehicleControllerComponent : BaseVehicleControllerComponent
{
	[RplProp(onRplName: "OnEngineOverrideChanged")]
	protected bool m_bATH_EngineForcedOn;

	[RplProp(onRplName: "OnLightsOverrideChanged")]
	protected int m_iATH_LightsForcedState; // 0 = Auto, 1 = Off, 2 = Headlights, 3 = HiBeam, 4 = Hazard
	[RplProp(onRplName: "OnLockStateChanged")]
	protected bool m_bATH_IsVehicleLocked;
	protected bool m_bATH_WatchdogActive;

	//------------------------------------------------------------------------------------------------
	protected void ATH_UpdateOverrideWatchdog()
	{
		bool needsWatchdog = (m_bATH_EngineForcedOn || m_iATH_LightsForcedState != 0);
		if (needsWatchdog && !m_bATH_WatchdogActive)
		{
			m_bATH_WatchdogActive = true;
			GetGame().GetCallqueue().CallLater(ATH_EnforceOverridesTick, 2000, true);
		}
		else if (!needsWatchdog && m_bATH_WatchdogActive)
		{
			m_bATH_WatchdogActive = false;
			GetGame().GetCallqueue().Remove(ATH_EnforceOverridesTick);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_EnforceOverridesTick()
	{
		IEntity owner = GetOwner();
		if (!owner)
		{
			m_bATH_WatchdogActive = false;
			GetGame().GetCallqueue().Remove(ATH_EnforceOverridesTick);
			return;
		}

		if (m_DamageManager && m_DamageManager.GetState() == EDamageState.DESTROYED)
			return;

		if (m_bATH_EngineForcedOn && !IsEngineOn())
		{
			ForceStartEngine();
		}

		if (m_iATH_LightsForcedState != 0)
		{
			ATH_ApplyForcedLights();
		}
	}
	
	//------------------------------------------------------------------------------------------------
	// Lock Override
	//------------------------------------------------------------------------------------------------
	bool ATH_IsVehicleLocked()
	{
		return m_bATH_IsVehicleLocked;
	}
	
	void ATH_SetVehicleLocked(bool locked)
	{
		m_bATH_IsVehicleLocked = locked;
		Replication.BumpMe();
		OnLockStateChanged();
	}
	
	protected void OnLockStateChanged()
	{
		BaseCompartmentManagerComponent compartmentMgr = BaseCompartmentManagerComponent.Cast(GetOwner().FindComponent(BaseCompartmentManagerComponent));
		if (!compartmentMgr)
			return;
			
		array<BaseCompartmentSlot> compartments = {};
		compartmentMgr.GetCompartments(compartments);
		
		foreach (BaseCompartmentSlot slot : compartments)
		{
			slot.SetCompartmentAccessible(!m_bATH_IsVehicleLocked);
		}
	}

	//------------------------------------------------------------------------------------------------
	// Engine Override
	//------------------------------------------------------------------------------------------------
	bool ATH_IsEngineForcedOn()
	{
		return m_bATH_EngineForcedOn;
	}

	void ATH_SetEngineForcedOn(bool forced)
	{
		m_bATH_EngineForcedOn = forced;
		Replication.BumpMe();
		OnEngineOverrideChanged();
		ATH_UpdateOverrideWatchdog();
	}
	
	protected void OnEngineOverrideChanged()
	{
		if (m_bATH_EngineForcedOn && !IsEngineOn())
		{
			ForceStartEngine();
		}
		else if (!m_bATH_EngineForcedOn && IsEngineOn())
		{
			ForceStopEngine();
		}
		ATH_UpdateOverrideWatchdog();
	}

	override void OnEngineStop()
	{
		super.OnEngineStop();
		
		if (m_bATH_EngineForcedOn)
		{
			if (m_iOccupants > 0)
			{
				// A player manually turned it off while inside.
				// Clear the override so it stays off.
				m_bATH_EngineForcedOn = false;
				Replication.BumpMe();

				IEntity owner = GetOwner();
				if (owner)
				{
					SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(owner.FindComponent(SCR_EditableEntityComponent));
					if (editable && editable.ATH_IsEngineForcedOn())
						editable.ATH_SetEngineForcedOn(false);
				}
				ATH_UpdateOverrideWatchdog();
			}
			else
			{
				// Auto-shutoff triggered because it's empty; defer restart by 100ms outside OnEngineStop stack
				GetGame().GetCallqueue().CallLater(ATH_EnforceOverridesTick, 100, false);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	// Lights Override
	//------------------------------------------------------------------------------------------------
	int ATH_GetLightsForcedState()
	{
		return m_iATH_LightsForcedState;
	}

	void ATH_SetLightsForcedState(int state)
	{
		m_iATH_LightsForcedState = state;
		Replication.BumpMe();
		OnLightsOverrideChanged();
		ATH_UpdateOverrideWatchdog();
	}

	protected void OnLightsOverrideChanged()
	{
		ATH_ApplyForcedLights();
		ATH_UpdateOverrideWatchdog();
	}

	protected void ATH_ApplyForcedLights()
	{
		BaseLightManagerComponent lightManager = GetLightManager();
		if (!lightManager) 
			return;
		
		// If Auto, we do nothing and let the game handle it
		if (m_iATH_LightsForcedState == 0) 
			return;
			
		bool bOff = m_iATH_LightsForcedState == 1;
		bool bHeadlights = m_iATH_LightsForcedState == 2;
		bool bHiBeam = m_iATH_LightsForcedState == 3;
		bool bHazard = m_iATH_LightsForcedState == 4;
		
		if (bOff)
		{
			lightManager.SetLightsState(ELightType.AllLights, false);
		}
		else
		{
			// Reset all first
			lightManager.SetLightsState(ELightType.AllLights, false);
			
			if (bHeadlights)
			{
				lightManager.SetLightsState(ELightType.Head, true);
				lightManager.SetLightsState(ELightType.Rear, true);
				lightManager.SetLightsState(ELightType.Dashboard, true);
			}
			else if (bHiBeam)
			{
				lightManager.SetLightsState(ELightType.Head, true);
				lightManager.SetLightsState(ELightType.Rear, true);
				lightManager.SetLightsState(ELightType.Dashboard, true);
				lightManager.SetLightsState(ELightType.HiBeam, true);
			}
			else if (bHazard)
			{
				lightManager.SetLightsState(ELightType.Hazard, true);
			}
		}
	}
	
	// When compartment is left, the game natively shuts off lights after a timeout.
	// We can hook into OnCompartmentLeft to continually enforce our light state.
	// But it might be delayed. An alternative is to enforce it in OnPostInit with a timer, 
	// but hooking into OnCompartmentLeft might be enough.
	override void OnCompartmentLeft(IEntity vehicle, BaseCompartmentManagerComponent mgr, IEntity occupant, int managerId, int slotID)
	{
		super.OnCompartmentLeft(vehicle, mgr, occupant, managerId, slotID);
		
		if (m_iATH_LightsForcedState != 0)
		{
			// Enforce it next frame to override any vanilla shutoff that happens in this exact call stack
			GetGame().GetCallqueue().CallLater(ATH_ApplyForcedLights, 50, false);
		}
	}
}

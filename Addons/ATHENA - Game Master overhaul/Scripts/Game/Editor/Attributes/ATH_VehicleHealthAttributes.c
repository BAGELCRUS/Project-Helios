[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleOverallHealthAttribute : SCR_BaseValueListEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return null;
		
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return null;
		
		SCR_VehicleDamageManagerComponent dmgMgr = SCR_VehicleDamageManagerComponent.Cast(entity.FindComponent(SCR_VehicleDamageManagerComponent));
		if (!dmgMgr) return null;
		
		return SCR_BaseEditorAttributeVar.CreateFloat(dmgMgr.GetHealthScaled());
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var) return;
		
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return;
		
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return;
		
		SCR_VehicleDamageManagerComponent dmgMgr = SCR_VehicleDamageManagerComponent.Cast(entity.FindComponent(SCR_VehicleDamageManagerComponent));
		if (!dmgMgr) return;
		
		dmgMgr.SetHealthScaled(var.GetFloat());
	}
}

// Base class for component health attributes
class ATH_VehicleComponentHealthAttributeBase : SCR_BaseValueListEditorAttribute
{
	protected float GetHitzonesHealthScaled(Managed item, typename hitzoneType)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return -1.0;
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return -1.0;
		
		SCR_VehicleDamageManagerComponent dmgMgr = SCR_VehicleDamageManagerComponent.Cast(entity.FindComponent(SCR_VehicleDamageManagerComponent));
		if (!dmgMgr) return -1.0;
		
		array<HitZone> hitzones = {};
		dmgMgr.GetAllHitZonesInHierarchy(hitzones);
		
		float totalHealth = 0;
		float totalMax = 0;
		
		foreach (HitZone hz : hitzones)
		{
			if (hz && hz.IsInherited(hitzoneType))
			{
				SCR_WheelHitZone wheelHz = SCR_WheelHitZone.Cast(hz);
				if (wheelHz && wheelHz.GetWheelIndex() < 0)
					continue;

				totalHealth += hz.GetHealth();
				totalMax += hz.GetMaxHealth();
			}
		}
		
		if (totalMax == 0) return -1.0;
		return totalHealth / totalMax;
	}
	
	protected void SetHitzonesHealthScaled(Managed item, typename hitzoneType, float scale)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return;
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return;
		
		SCR_VehicleDamageManagerComponent dmgMgr = SCR_VehicleDamageManagerComponent.Cast(entity.FindComponent(SCR_VehicleDamageManagerComponent));
		if (!dmgMgr) return;
		
		array<HitZone> hitzones = {};
		dmgMgr.GetAllHitZonesInHierarchy(hitzones);
		
		foreach (HitZone hz : hitzones)
		{
			if (hz && hz.IsInherited(hitzoneType))
			{
				SCR_WheelHitZone wheelHz = SCR_WheelHitZone.Cast(hz);
				if (wheelHz && wheelHz.GetWheelIndex() < 0)
					continue;

				hz.SetHealthScaled(scale);
			}
		}
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleEngineHealthAttribute : ATH_VehicleComponentHealthAttributeBase
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		float val = GetHitzonesHealthScaled(item, SCR_EngineHitZone);
		if (val < 0) return null;
		return SCR_BaseEditorAttributeVar.CreateFloat(val);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (var) SetHitzonesHealthScaled(item, SCR_EngineHitZone, var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleWheelsHealthAttribute : ATH_VehicleComponentHealthAttributeBase
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		float val = GetHitzonesHealthScaled(item, SCR_WheelHitZone);
		if (val < 0) return null;
		return SCR_BaseEditorAttributeVar.CreateFloat(val);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (var) SetHitzonesHealthScaled(item, SCR_WheelHitZone, var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleRotorHealthAttribute : ATH_VehicleComponentHealthAttributeBase
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		float val = GetHitzonesHealthScaled(item, SCR_RotorHitZone);
		if (val < 0) return null;
		return SCR_BaseEditorAttributeVar.CreateFloat(val);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (var) SetHitzonesHealthScaled(item, SCR_RotorHitZone, var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleFuelTankHealthAttribute : ATH_VehicleComponentHealthAttributeBase
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		float val = GetHitzonesHealthScaled(item, SCR_FuelHitZone);
		if (val < 0) return null;
		return SCR_BaseEditorAttributeVar.CreateFloat(val);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (var) SetHitzonesHealthScaled(item, SCR_FuelHitZone, var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleSingleWheelHealthAttribute : SCR_BaseValueListEditorAttribute
{
	[Attribute("0", UIWidgets.EditBox, desc: "0-based wheel index on the vehicle")]
	protected int m_iWheelIndex;

	override bool BoolAllowDuplicate()
	{
		return true;
	}

	protected int GetTargetWheelIndex()
	{
		return m_iWheelIndex;
	}

	protected SCR_WheelHitZone FindWheelHitZone(Managed item)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;

		SCR_VehicleDamageManagerComponent dmgMgr = SCR_VehicleDamageManagerComponent.Cast(entity.FindComponent(SCR_VehicleDamageManagerComponent));
		if (!dmgMgr)
			return null;

		array<HitZone> hitzones = {};
		dmgMgr.GetAllHitZonesInHierarchy(hitzones);

		int targetIdx = GetTargetWheelIndex();
		array<SCR_WheelHitZone> activeWheels = {};
		foreach (HitZone hz : hitzones)
		{
			SCR_WheelHitZone wheelHz = SCR_WheelHitZone.Cast(hz);
			if (!wheelHz)
				continue;

			if (wheelHz.GetWheelIndex() == targetIdx)
				return wheelHz;

			if (wheelHz.GetWheelIndex() >= 0)
				activeWheels.Insert(wheelHz);
		}

		if (targetIdx >= 0 && targetIdx < activeWheels.Count())
			return activeWheels[targetIdx];

		return null;
	}

	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_WheelHitZone wheelHz = FindWheelHitZone(item);
		if (!wheelHz)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(wheelHz.GetHealthScaled());
	}

	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		SCR_WheelHitZone wheelHz = FindWheelHitZone(item);
		if (wheelHz)
			wheelHz.SetHealthScaled(var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire1HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 0; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire2HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 1; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire3HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 2; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire4HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 3; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire5HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 4; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire6HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 5; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire7HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 6; }
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_VehicleTire8HealthAttribute : ATH_VehicleSingleWheelHealthAttribute
{
	override protected int GetTargetWheelIndex() { return 7; }
}

//------------------------------------------------------------------------------------------------
// Local 1-argument change adapter for ATHENA's vehicle health attribute sliders.
// Vanilla SCR_EventHandlerComponent::OnChange invokes m_OnChange with 1 arg (Widget), while
// SCR_SliderComponent::OnValueChanged declares 2 params (Widget w, bool playSound = true).
// Scoped strictly to ATHENA's vehicle health attributes so global SCR_EventHandlerComponent
// behavior and third-party UI sliders remain untouched.
modded class SCR_SliderComponent
{
	protected bool m_bATHSliderAdapterBound;

	//------------------------------------------------------------------------------------------------
	void ATH_BindSingleArgChangeHandler()
	{
		if (m_bATHSliderAdapterBound || !m_Handler)
			return;

		m_Handler.GetOnChange().Remove(OnValueChanged);
		m_Handler.GetOnChange().Insert(ATH_OnSliderValueChanged);
		m_bATHSliderAdapterBound = true;
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerDeattached(Widget w)
	{
		if (m_bATHSliderAdapterBound && m_Handler)
		{
			m_Handler.GetOnChange().Remove(ATH_OnSliderValueChanged);
			m_bATHSliderAdapterBound = false;
		}

		super.HandlerDeattached(w);
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_OnSliderValueChanged(Widget w)
	{
		OnValueChanged(w, true);
	}
}

modded class SCR_SliderEditorAttributeUIComponent
{
	//------------------------------------------------------------------------------------------------
	override void Init(Widget w, SCR_BaseEditorAttribute attribute)
	{
		super.Init(w, attribute);

		if (!m_SliderWidgetComponent || !attribute)
			return;

		if (ATH_VehicleOverallHealthAttribute.Cast(attribute)
			|| ATH_VehicleComponentHealthAttributeBase.Cast(attribute)
			|| ATH_VehicleSingleWheelHealthAttribute.Cast(attribute))
		{
			m_SliderWidgetComponent.ATH_BindSingleArgChangeHandler();
		}
	}
}

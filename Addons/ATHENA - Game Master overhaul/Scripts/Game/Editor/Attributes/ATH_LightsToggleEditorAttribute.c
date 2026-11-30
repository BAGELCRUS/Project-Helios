[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_LightsToggleEditorAttribute : SCR_BasePresetsEditorAttribute
{
	override void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = new array<ref SCR_EditorAttributeFloatStringValueHolder>();
			
		m_aValues.Clear();
		
		SCR_EditorAttributeFloatStringValueHolder val0 = new SCR_EditorAttributeFloatStringValueHolder();
		val0.SetName("Auto");
		val0.SetFloatValue(0);
		m_aValues.Insert(val0);
		
		SCR_EditorAttributeFloatStringValueHolder val1 = new SCR_EditorAttributeFloatStringValueHolder();
		val1.SetName("Off");
		val1.SetFloatValue(1);
		m_aValues.Insert(val1);
		
		SCR_EditorAttributeFloatStringValueHolder val2 = new SCR_EditorAttributeFloatStringValueHolder();
		val2.SetName("Headlights");
		val2.SetFloatValue(2);
		m_aValues.Insert(val2);
		
		SCR_EditorAttributeFloatStringValueHolder val3 = new SCR_EditorAttributeFloatStringValueHolder();
		val3.SetName("HiBeams");
		val3.SetFloatValue(3);
		m_aValues.Insert(val3);

		SCR_EditorAttributeFloatStringValueHolder val4 = new SCR_EditorAttributeFloatStringValueHolder();
		val4.SetName("Hazards");
		val4.SetFloatValue(4);
		m_aValues.Insert(val4);
	}
	
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return null;
		
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return null;
		
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle) return null;
		
		VehicleControllerComponent controller = VehicleControllerComponent.Cast(vehicle.FindComponent(VehicleControllerComponent));
		if (!controller) return null;
		
		int state = editableEntity.ATH_GetLightsForcedState();
		if (state == 0)
			state = controller.ATH_GetLightsForcedState();

		return SCR_BaseEditorAttributeVar.CreateInt(state);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var) return;
		
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity) return;
		
		IEntity entity = editableEntity.GetOwner();
		if (!entity) return;
		
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle) return;
		
		VehicleControllerComponent controller = VehicleControllerComponent.Cast(vehicle.FindComponent(VehicleControllerComponent));
		if (!controller) return;
		
		int state = var.GetInt();
		editableEntity.ATH_SetLightsForcedState(state);
		controller.ATH_SetLightsForcedState(state);
	}
}

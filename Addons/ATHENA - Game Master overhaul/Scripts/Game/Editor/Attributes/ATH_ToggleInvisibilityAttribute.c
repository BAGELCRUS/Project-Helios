[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_ToggleInvisibilityAttribute : SCR_BaseEditorAttribute
{
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;
			
		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;
			
		bool isInvisible = editableEntity.ATH_IsInvisible() || ((entity.GetFlags() & EntityFlags.VISIBLE) == 0);
		return SCR_BaseEditorAttributeVar.CreateBool(isInvisible);
	}
	
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;
			
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;
			
		editableEntity.ATH_SetInvisible(var.GetBool());
	}
}

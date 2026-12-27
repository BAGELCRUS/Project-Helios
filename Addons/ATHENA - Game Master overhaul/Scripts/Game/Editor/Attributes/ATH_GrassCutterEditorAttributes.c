[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_GrassCutterShapeEditorAttribute : SCR_BasePresetsEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = new array<ref SCR_EditorAttributeFloatStringValueHolder>();

		m_aValues.Clear();

		SCR_EditorAttributeFloatStringValueHolder circleVal = new SCR_EditorAttributeFloatStringValueHolder();
		circleVal.SetName("Circle");
		circleVal.SetFloatValue(EATH_GrassCutterShape.CIRCLE);
		m_aValues.Insert(circleVal);

		SCR_EditorAttributeFloatStringValueHolder boxVal = new SCR_EditorAttributeFloatStringValueHolder();
		boxVal.SetName("Box");
		boxVal.SetFloatValue(EATH_GrassCutterShape.BOX);
		m_aValues.Insert(boxVal);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return null;

		return SCR_BaseEditorAttributeVar.CreateInt(grassCutter.GetShape());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return;

		grassCutter.SetShape(var.GetInt());
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		if (isInit)
		{
			manager.SetAttributeAsSubAttribute(ATH_GrassCutterRadiusEditorAttribute);
			manager.SetAttributeAsSubAttribute(ATH_GrassCutterWidthEditorAttribute);
			manager.SetAttributeAsSubAttribute(ATH_GrassCutterLengthEditorAttribute);
		}

		bool isCircle = (var && var.GetInt() == EATH_GrassCutterShape.CIRCLE);
		bool isBox = (var && var.GetInt() == EATH_GrassCutterShape.BOX);

		manager.SetAttributeEnabled(ATH_GrassCutterRadiusEditorAttribute, isCircle);
		manager.SetAttributeEnabled(ATH_GrassCutterWidthEditorAttribute, isBox);
		manager.SetAttributeEnabled(ATH_GrassCutterLengthEditorAttribute, isBox);
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_GrassCutterRadiusEditorAttribute : SCR_BaseValueListEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(grassCutter.GetRadius());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return;

		grassCutter.SetRadius(var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_GrassCutterWidthEditorAttribute : SCR_BaseValueListEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(grassCutter.GetWidth());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return;

		grassCutter.SetWidth(var.GetFloat());
	}
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_UIInfo")]
class ATH_GrassCutterLengthEditorAttribute : SCR_BaseValueListEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return null;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return null;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(grassCutter.GetLength());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var)
			return;

		SCR_EditableEntityComponent editableEntity = SCR_EditableEntityComponent.Cast(item);
		if (!editableEntity)
			return;

		IEntity entity = editableEntity.GetOwner();
		if (!entity)
			return;

		ATH_GrassCutterComponent grassCutter = ATH_GrassCutterComponent.Cast(entity.FindComponent(ATH_GrassCutterComponent));
		if (!grassCutter)
			return;

		grassCutter.SetLength(var.GetFloat());
	}
}

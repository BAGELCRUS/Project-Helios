//------------------------------------------------------------------------------------------------
//! Extends SCR_InterfaceSettingsSubMenu to add per-category notification toggles.
//! Programmatically injects new spinbox widgets at runtime right after the vanilla
//! Notifications toggle while preserving sibling Z-order for other mods.
modded class SCR_InterfaceSettingsSubMenu : SCR_SettingsSubMenuBase
{
	// Widget names for the notification category spinboxes
	protected const string NOTIF_PLAYER_JOIN_LEAVE_WIDGET = "NotifPlayerJoinLeave";
	protected const string NOTIF_KILLFEED_WIDGET = "NotifKillfeed";
	protected const string NOTIF_OBJECTIVES_WIDGET = "NotifObjectives";
	protected const string NOTIF_BASE_CAPTURE_WIDGET = "NotifBaseCapture";
	protected const string NOTIF_FACTION_CHANGES_WIDGET = "NotifFactionChanges";
	protected const string NOTIF_EDITOR_GM_WIDGET = "NotifEditorGM";
	protected const string NOTIF_WEATHER_WIDGET = "NotifWeather";

	// Track our injected category spinboxes separately for clean removal on OnTabRemove
	protected ref array<ref SCR_SpinBoxComponent> m_aNotifCategorySpinBoxes = {};

	// Track injected root widgets for cleanup
	protected ref array<Widget> m_aInjectedWidgets = {};

	// Resource name for the standard vanilla SpinBox layout
	protected const ResourceName SPINBOX_LAYOUT = "{C9DF0E6590F6C388}UI/layouts/WidgetLibrary/SpinBox/WLib_SpinBox.layout";

	//------------------------------------------------------------------------------------------------
	override void OnTabCreate(Widget menuRoot, ResourceName buttonsLayout, int index)
	{
		// Let vanilla set up all its spinboxes first
		super.OnTabCreate(menuRoot, buttonsLayout, index);

		if (!m_InterfaceSettings || !m_wRoot)
			return;

		// Guard against duplicate creation if OnTabCreate is invoked more than once
		if (!m_aInjectedWidgets.IsEmpty() || m_wRoot.FindAnyWidget(NOTIF_PLAYER_JOIN_LEAVE_WIDGET))
			return;

		// Prefer the vanilla Notifications toggle so category toggles sit directly beneath it.
		// Fall back to Hints if a custom layout omits the Notifications widget.
		Widget anchorWidget = m_wRoot.FindAnyWidget(NOTIFICATIONS_SPINBOX_WIDGET_NAME);
		if (!anchorWidget)
		{
			anchorWidget = m_wRoot.FindAnyWidget(HINTS_SPINBOX_WIDGET_NAME);
			if (!anchorWidget)
			{
				Print("SCR_InterfaceSettingsSubMenuMod: Could not find any anchor widget for injection", LogLevel.WARNING);
				return;
			}
		}

		// Get the parent container (SettingsEntries VerticalLayout)
		Widget parentContainer = anchorWidget.GetParent();
		if (!parentContainer)
		{
			Print("SCR_InterfaceSettingsSubMenuMod: Anchor widget has no parent", LogLevel.WARNING);
			return;
		}

		// Snapshot widgets up to and including the anchor before mutating Z-order.
		// Assigning negative Z-orders strictly below 0 to the prefix and our 7 toggles places
		// them right after Notifications while leaving all following siblings untouched at
		// ZOrder >= 0, so dynamically injected mod widgets with default ZOrder 0 (e.g.
		// MEU_GrenadeAimDotToggle) and layout-delta widgets (e.g. M224A1) keep their position
		// regardless of addon load order.
		array<Widget> precedingWidgets = {};
		bool foundAnchor = false;
		Widget child = parentContainer.GetChildren();
		while (child)
		{
			precedingWidgets.Insert(child);
			if (child == anchorWidget)
			{
				foundAnchor = true;
				break;
			}

			child = child.GetSibling();
		}

		bool applyZOrder = foundAnchor;
		int targetZOrder = 0;
		if (foundAnchor)
		{
			int targetEndZ = Math.Min(anchorWidget.GetZOrder(), 0);
			int z = targetEndZ - precedingWidgets.Count() - SCR_ENotificationCategory.COUNT;
			foreach (Widget preceding : precedingWidgets)
			{
				preceding.SetZOrder(z++);
			}
			targetZOrder = z;
		}

		// Inject the widgets right after the anchor in category order
		InjectCategorySpinbox(parentContainer, NOTIF_PLAYER_JOIN_LEAVE_WIDGET, "m_bShowNotif_PlayerJoinLeave", "   Player Join/Leave", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_KILLFEED_WIDGET, "m_bShowNotif_Killfeed", "   Kill Feed", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_OBJECTIVES_WIDGET, "m_bShowNotif_Objectives", "   Objectives", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_BASE_CAPTURE_WIDGET, "m_bShowNotif_BaseCapture", "   Base Capture", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_FACTION_CHANGES_WIDGET, "m_bShowNotif_FactionChanges", "   Faction Changes", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_EDITOR_GM_WIDGET, "m_bShowNotif_EditorGM", "   Editor / GM", applyZOrder, targetZOrder++);
		InjectCategorySpinbox(parentContainer, NOTIF_WEATHER_WIDGET, "m_bShowNotif_Weather", "   Weather", applyZOrder, targetZOrder++);

		// Sync vanilla master switch now that our spinboxes are registered in m_aAllSpinBoxes
		ChangeMasterSwitchState();
	}

	//------------------------------------------------------------------------------------------------
	//! Injects a single spinbox layout, configures its name and text, populates items, then runs standard setup.
	//! \param parentContainer The parent widget to inject into
	//! \param widgetName The name to assign to the new widget (for lookup)
	//! \param settingName The setting field name to bind to
	//! \param labelText The display text for the spinbox label
	//! \param applyZOrder Whether to set an explicit Z-order relative to the anchor
	//! \param zOrder The Z-order to apply to the widget for sorting
	protected void InjectCategorySpinbox(Widget parentContainer, string widgetName, string settingName, string labelText, bool applyZOrder, int zOrder)
	{
		// Create the vanilla spinbox layout instance
		Widget w = GetGame().GetWorkspace().CreateWidgets(SPINBOX_LAYOUT, parentContainer);
		if (!w)
			return;

		// Keep track for cleanup
		m_aInjectedWidgets.Insert(w);

		// Apply Z-order to place it directly after the anchor
		if (applyZOrder)
			w.SetZOrder(zOrder);

		// The root widget of WLib_SpinBox.layout is named "SpinBox". Rename it so SetupSpinboxes can find it.
		w.SetName(widgetName);

		// Configure Hide/Show options and label
		SCR_SpinBoxComponent comp = SCR_SpinBoxComponent.Cast(w.FindHandler(SCR_SpinBoxComponent));
		if (comp)
		{
			// Index 0 = Hide (false), Index 1 = Show (true)
			comp.AddItem("#AR-Settings_Hide");
			comp.AddItem("#AR-Settings_Show");

			// Enable cycle mode so both arrows remain visible/active (like vanilla settings)
			comp.SetCycleMode(true);

			TextWidget label = TextWidget.Cast(w.FindAnyWidget("Text"));
			if (!label)
				label = TextWidget.Cast(w.FindAnyWidget("Name"));
			if (!label)
				label = TextWidget.Cast(w.FindAnyWidget("NameText"));

			if (label)
				label.SetText(labelText);
		}

		// Bind through vanilla SetupSpinboxes, which registers the component in m_aAllSpinBoxes
		SetupSpinboxes(widgetName, settingName);

		// Track for master switch and OnTabRemove cleanup
		if (m_SpinnerBoxComp)
		{
			m_SpinnerBoxComp.m_OnChanged.Insert(OnSpinBoxChange);
			m_aNotifCategorySpinBoxes.Insert(m_SpinnerBoxComp);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Clean up injected controls only when the tab is removed (not on OnTabHide, because
	//! SettingsSuperMenu keeps hidden tabs alive with m_bKeepHiddenTabs = 1).
	override void OnTabRemove()
	{
		foreach (SCR_SpinBoxComponent comp : m_aNotifCategorySpinBoxes)
		{
			if (!comp)
				continue;

			comp.m_OnChanged.Remove(OnSpinBoxChange);
			m_aAllSpinBoxes.RemoveItem(comp);
		}
		m_aNotifCategorySpinBoxes.Clear();

		foreach (Widget w : m_aInjectedWidgets)
		{
			if (w)
				w.RemoveFromHierarchy();
		}
		m_aInjectedWidgets.Clear();

		super.OnTabRemove();
	}
}

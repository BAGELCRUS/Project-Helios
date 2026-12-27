//------------------------------------------------------------------------------------------------
//! ODIN Core - Helios Settings SubMenu
//! This script attaches to the root of the new HELIOS tab layout.
//! It fetches the registered mods from ODIN_SettingsManager and populates a dropdown.
class ODIN_HeliosSettingsSubMenu : SCR_SettingsSubMenuBase
{
	protected Widget m_wModSelectorFrame;
	protected SCR_ComboBoxComponent m_ModSelector;
	protected Widget m_wCurrentSettingsRoot;
	protected ref array<string> m_aDisplayedModIds = {};

	//------------------------------------------------------------------------------------------------
	override void OnTabCreate(Widget menuRoot, ResourceName buttonsLayout, int index)
	{
		super.OnTabCreate(menuRoot, buttonsLayout, index);

		Widget root = GetRootWidget();
		if (!root)
			return;

		// The container where the child mod's specific settings layout will be loaded
		m_wModSelectorFrame = root.FindAnyWidget("SettingsContainer");

		// The dropdown to select which mod's settings to view
		Widget comboWidget = root.FindAnyWidget("ModSelectorDropdown");
		if (comboWidget)
			m_ModSelector = SCR_ComboBoxComponent.Cast(comboWidget.FindHandler(SCR_ComboBoxComponent));

		if (m_ModSelector)
		{
			m_ModSelector.m_OnChanged.Insert(OnModSelected);
			PopulateModList();
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnTabShow()
	{
		super.OnTabShow();
		PopulateModList();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsModListUpToDate(map<string, ref ODIN_ModSettingsModule> mods)
	{
		if (!mods)
			return m_aDisplayedModIds.IsEmpty();

		if (mods.Count() != m_aDisplayedModIds.Count())
			return false;

		for (int i = 0; i < mods.Count(); i++)
		{
			ODIN_ModSettingsModule mod = mods.GetElement(i);
			if (!mod || mod.m_sModId != m_aDisplayedModIds[i])
				return false;
		}

		if (mods.Count() > 0 && !m_wCurrentSettingsRoot)
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void PopulateModList()
	{
		if (!m_ModSelector)
			return;

		ODIN_SettingsManager settingsManager = ODIN_SettingsManager.GetInstance();
		if (!settingsManager)
			return;

		map<string, ref ODIN_ModSettingsModule> mods = settingsManager.GetRegisteredMods();
		if (IsModListUpToDate(mods))
			return;

		string previousModId = string.Empty;
		int currentIdx = m_ModSelector.GetCurrentIndex();
		if (currentIdx >= 0)
		{
			ODIN_ModSettingsModule prevMod = ODIN_ModSettingsModule.Cast(m_ModSelector.GetItemData(currentIdx));
			if (prevMod)
				previousModId = prevMod.m_sModId;
		}

		m_ModSelector.ClearAll();
		m_aDisplayedModIds.Clear();

		int selectedIdx = 0;
		for (int i = 0; i < mods.Count(); i++)
		{
			ODIN_ModSettingsModule mod = mods.GetElement(i);
			if (!mod)
				continue;

			int addedIdx = m_aDisplayedModIds.Insert(mod.m_sModId);
			m_ModSelector.AddItem(mod.m_sDisplayName, false, mod);
			if (!previousModId.IsEmpty() && mod.m_sModId == previousModId)
				selectedIdx = addedIdx;
		}

		if (!m_aDisplayedModIds.IsEmpty())
		{
			m_ModSelector.SetCurrentItem(selectedIdx, false, false, false);
			OnModSelected(m_ModSelector, selectedIdx);
		}
		else if (m_wCurrentSettingsRoot)
		{
			m_wCurrentSettingsRoot.RemoveFromHierarchy();
			m_wCurrentSettingsRoot = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnModSelected(SCR_ComboBoxComponent comp, int item)
	{
		if (!comp)
			return;

		ODIN_ModSettingsModule mod = ODIN_ModSettingsModule.Cast(comp.GetItemData(item));
		if (!mod || !m_wModSelectorFrame)
			return;

		// Remove previous settings layout from the frame
		if (m_wCurrentSettingsRoot)
		{
			m_wCurrentSettingsRoot.RemoveFromHierarchy();
			m_wCurrentSettingsRoot = null;
		}

		// Load the newly selected mod's layout into the container
		if (mod.m_sLayoutPath != string.Empty)
		{
			m_wCurrentSettingsRoot = GetGame().GetWorkspace().CreateWidgets(mod.m_sLayoutPath, m_wModSelectorFrame);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! ATH_NightVisionToolbarAction
//! Athena - Game Master Overhaul
//!
//! A toggle toolbar action for the editor to enable Night Vision.
//! Supports Green (G) and White Phosphorus (WP) color modes, selectable
//! via the Athena settings SubMenu in the Helios settings tab.
//! Passively integrates with GRS NVGs (and RHS Status Quo) at runtime if loaded
//! so IR lasers, illuminators, and strobes are visible in GM Night Vision without
//! requiring any hard mod dependency.
//------------------------------------------------------------------------------------------------

[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class ATH_NightVisionToolbarAction : SCR_BaseToggleToolbarAction
{
	[Attribute("{AACFACA17D0A10CA}Assets/NV/Colors/GM_NV_G.emat", UIWidgets.ResourceNamePicker, "The Green HDR material for NVG.", "emat")]
	protected ResourceName m_sHDRMaterial_Green;

	[Attribute("{08BC012E8984531F}Assets/NV/Colors/GM_NV_WP.emat", UIWidgets.ResourceNamePicker, "The White Phosphorus HDR material for NVG.", "emat")]
	protected ResourceName m_sHDRMaterial_WP;

	protected static const ResourceName NORMAL_HDR = "{9DEECCABE8357209}Common/Postprocess/HDR.emat";
	protected static const int NV_HDR_SLOT = 16;

	protected static bool m_s_bNVActive;
	protected static bool m_s_bEffectApplied;
	protected static int m_s_iAppliedCameraId = -1;
	protected static ResourceName m_s_AppliedMaterial;

	// Passive runtime bridge state for optional NV mods (GRS NVGs / RHS)
	protected static bool m_s_bExternalModsChecked;
	protected static bool m_s_bGRSAvailable;
	protected static bool m_s_bRHSAvailable;
	protected static bool m_s_bGRSRHSCompatAvailable;
	protected static typename m_s_GRSCameraFilterType;
	protected static typename m_s_GRSNVGComponentType;
	protected static ref SCR_CameraFilterEditor m_s_GRSFilterBridge;
	protected static bool m_s_bGRSBridgeApplied;
	protected static bool m_s_bRHSBridgeApplied;
	protected static bool m_s_bHandlingFilterChange;
	protected static SCR_EditorManagerEntity m_s_HookedEditorManager;

	// Keep a static reference so the settings handler can trigger a hot-swap
	protected static ATH_NightVisionToolbarAction s_Instance;

	//------------------------------------------------------------------------------------------------
	override void OnInit(SCR_ActionsToolbarEditorUIComponent toolbar)
	{
		super.OnInit(toolbar);
		s_Instance = this;

		HookEditorLifecycleEvents();

		InputManager inputManager = GetGame().GetInputManager();
		if (inputManager)
		{
			inputManager.AddActionListener("ATH_ToggleNightVision", EActionTrigger.DOWN, OnHotkeyToggled);
		}

		if (m_s_bNVActive)
		{
			SyncExternalNVSystems(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnExit(SCR_ActionsToolbarEditorUIComponent toolbar)
	{
		InputManager inputManager = GetGame().GetInputManager();
		if (inputManager)
		{
			inputManager.RemoveActionListener("ATH_ToggleNightVision", EActionTrigger.DOWN, OnHotkeyToggled);
		}

		if (s_Instance == this)
			s_Instance = null;

		super.OnExit(toolbar);
	}

	//------------------------------------------------------------------------------------------------
	protected static void HookEditorLifecycleEvents()
	{
		SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		if (!editorManager || m_s_HookedEditorManager == editorManager)
			return;

		editorManager.GetOnOpened().Insert(OnEditorOpenedStatic);
		editorManager.GetOnClosed().Insert(OnEditorClosedStatic);
		m_s_HookedEditorManager = editorManager;
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnEditorOpenedStatic()
	{
		if (m_s_bNVActive)
		{
			m_s_bEffectApplied = false;
			m_s_iAppliedCameraId = -1;
			SyncExternalNVSystems(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnEditorClosedStatic()
	{
		// Release external IR visibility gates first so 1st-person gameplay respects the player's own NV state.
		if (m_s_bGRSBridgeApplied || m_s_bRHSBridgeApplied)
		{
			SyncExternalNVSystems(false);
		}

		// Explicitly clear ATHENA's HDR slot when leaving Game Master so slot 16 does not leak onto
		// the player's camera when GRS is absent, while avoiding clobbering active 1st-person NV.
		if (m_s_bEffectApplied)
		{
			if (!IsExternalPlayerNVActive())
			{
				BaseWorld world = GetGame().GetWorld();
				if (world)
				{
					int cameraId = m_s_iAppliedCameraId;
					if (cameraId < 0)
						cameraId = world.GetCurrentCameraId();

					world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, NORMAL_HDR);
				}
			}

			m_s_bEffectApplied = false;
			m_s_iAppliedCameraId = -1;
			m_s_AppliedMaterial = ResourceName.Empty;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Detects optional NV mods (GRS NVGs, GRS-RHS compat, RHS Status Quo) purely via runtime typename
	//! lookup so ATHENA requires zero hard dependencies in addon.gproj.
	protected static void CheckExternalNVMods()
	{
		if (m_s_bExternalModsChecked)
			return;

		m_s_bExternalModsChecked = true;

		m_s_GRSCameraFilterType = "GRS_CameraFilterEditor".ToType();
		m_s_GRSNVGComponentType = "GRS_NVGComponent".ToType();
		if (m_s_GRSCameraFilterType)
		{
			m_s_bGRSAvailable = true;
			Print("[Athena|NVG] Detected GRS NVGs - enabling passive IR laser & illuminator support in GM Night Vision.", LogLevel.NORMAL);
		}

		typename grsRhsCompatType = "GRS_RHSNVProvider".ToType();
		if (grsRhsCompatType)
		{
			m_s_bGRSRHSCompatAvailable = true;
		}

		typename rhsType = "RHS_NightVisionComponent".ToType();
		if (rhsType)
		{
			m_s_bRHSAvailable = true;
			Print("[Athena|NVG] Detected RHS Status Quo - enabling passive IR device support in GM Night Vision.", LogLevel.NORMAL);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Queries GRS_CameraFilterEditor.GetActive() via ScriptModule.Call.
	//! Returns true when the lookup succeeded, writing the active filter (or null) to activeFilter.
	protected static bool TryGetActiveGRSFilter(SCR_CameraFilterEditor grsBridge, out SCR_CameraFilterEditor activeFilter)
	{
		activeFilter = null;
		if (!m_s_bGRSAvailable || !grsBridge)
			return false;

		ScriptModule sm = GetGame().GetScriptModule();
		if (!sm)
			return false;

		return sm.Call(grsBridge, "GetActive", false, activeFilter);
	}

	//------------------------------------------------------------------------------------------------
	//! Validates ATHENA's cached m_s_bGRSBridgeApplied flag against GRS_CameraFilterEditor.GetActive().
	//! Clears m_s_bGRSBridgeApplied if a GRS photo filter replaced or cleared our bridge so ATHENA
	//! never assumes ownership of a superseded bridge and can restore IR support after deselection.
	protected static bool IsOwnedGRSBridgeActive(SCR_CameraFilterEditor grsBridge)
	{
		if (!m_s_bGRSBridgeApplied || !grsBridge)
			return false;

		SCR_CameraFilterEditor activeFilter;
		if (TryGetActiveGRSFilter(grsBridge, activeFilter))
		{
			if (activeFilter != grsBridge)
			{
				m_s_bGRSBridgeApplied = false;
				return false;
			}

			return true;
		}

		if (HasExternalGRSFilterActive(grsBridge))
		{
			m_s_bGRSBridgeApplied = false;
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Checks whether another GRS Photo-mode filter is already active so ATHENA never overwrites
	//! GRS_CameraFilterEditor.s_Active or stacks its bridge over an active Photo-mode filter.
	protected static bool HasExternalGRSFilterActive(SCR_CameraFilterEditor grsBridge)
	{
		if (!m_s_bGRSAvailable || !m_s_GRSCameraFilterType)
			return false;

		SCR_CameraFilterEditor activeFilter;
		if (TryGetActiveGRSFilter(grsBridge, activeFilter))
		{
			if (activeFilter && activeFilter != m_s_GRSFilterBridge)
				return true;
		}

		SCR_CameraFiltersEditorComponent filtersComp = SCR_CameraFiltersEditorComponent.Cast(SCR_CameraFiltersEditorComponent.GetInstance(SCR_CameraFiltersEditorComponent));
		if (filtersComp)
		{
			array<SCR_CameraFilterEditor> filters = {};
			int count = filtersComp.GetFilters(filters);
			int currentIdx = filtersComp.GetCurrentFilter();
			if (currentIdx >= 0 && currentIdx < count)
			{
				SCR_CameraFilterEditor currentFilter = filters[currentIdx];
				if (currentFilter && currentFilter != m_s_GRSFilterBridge && currentFilter.IsInherited(m_s_GRSCameraFilterType))
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Checks whether an external mod's 1st-person player NV is currently active on the local player.
	protected static bool IsExternalPlayerNVActive()
	{
		CheckExternalNVMods();

		ScriptModule sm = GetGame().GetScriptModule();
		if (!sm)
			return false;

		if (m_s_bGRSAvailable && m_s_GRSNVGComponentType)
		{
			PlayerController pc = GetGame().GetPlayerController();
			if (pc)
			{
				ScriptComponent nvgComp = ScriptComponent.Cast(pc.FindComponent(m_s_GRSNVGComponentType));
				if (nvgComp)
				{
					bool grsActive = false;
					if (sm.Call(nvgComp, "IsLocalNVGActive", false, grsActive) && grsActive)
						return true;

					bool grsThermal = false;
					if (sm.Call(nvgComp, "IsThermalActive", false, grsThermal) && grsThermal)
						return true;
				}
			}
		}

		if (m_s_bRHSAvailable)
		{
			SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
			if (pc)
			{
				bool rhsOff = true;
				if (sm.Call(pc, "RHS_IsNVOff", false, rhsOff) && !rhsOff)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Lazily instantiates a headless GRS_CameraFilterEditor (with m_eVision = NIGHT_VISION and empty m_Effects)
	//! in memory via BaseContainerTools.CreateContainer so no $profile: disk writes are needed.
	protected static SCR_CameraFilterEditor GetOrCreateGRSBridge()
	{
		CheckExternalNVMods();
		if (!m_s_bGRSAvailable)
			return null;

		if (m_s_GRSFilterBridge)
			return m_s_GRSFilterBridge;

		Resource holder = BaseContainerTools.CreateContainer("GRS_CameraFilterEditor");
		if (holder && holder.IsValid() && holder.GetResource())
		{
			BaseContainer bc = holder.GetResource().ToBaseContainer();
			if (bc)
			{
				bc.Set("m_eVision", 1);
				bc.SetObjectArray("m_Effects");
				m_s_GRSFilterBridge = SCR_CameraFilterEditor.Cast(BaseContainerTools.CreateInstanceFromContainer(bc));
			}
		}

		return m_s_GRSFilterBridge;
	}

	//------------------------------------------------------------------------------------------------
	//! Passively notifies loaded NV mods (GRS NVGs / RHS) when GM Night Vision toggles on or off.
	protected static void SyncExternalNVSystems(bool enable)
	{
		CheckExternalNVMods();

		// 1. GRS NVGs: validate bridge ownership against GRS_CameraFilterEditor.GetActive() before toggling
		bool ownedGRSActive = false;
		if (m_s_bGRSAvailable)
		{
			SCR_CameraFilterEditor grsBridge = GetOrCreateGRSBridge();
			if (grsBridge)
			{
				ownedGRSActive = IsOwnedGRSBridgeActive(grsBridge);
				if (enable)
				{
					if (!ownedGRSActive && !HasExternalGRSFilterActive(grsBridge))
					{
						grsBridge.Apply();
						m_s_bGRSBridgeApplied = true;
						ownedGRSActive = true;
					}
				}
				else if (ownedGRSActive)
				{
					grsBridge.Revert();
					m_s_bGRSBridgeApplied = false;
					ownedGRSActive = false;
				}
			}
		}

		// 2. RHS Status Quo: toggle RHS_SetTemporaryNVState only when ATHENA owns the state change
		// and GRS NVGs - RHS Compat has not already synced it via an active owned GRS bridge.
		if (m_s_bRHSAvailable)
		{
			SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
			ScriptModule sm = GetGame().GetScriptModule();
			if (pc && sm)
			{
				if (enable)
				{
					if (!m_s_bRHSBridgeApplied && !(m_s_bGRSRHSCompatAvailable && ownedGRSActive))
					{
						bool rhsOff = true;
						bool checked = sm.Call(pc, "RHS_IsNVOff", false, rhsOff);
						if (!checked || rhsOff)
						{
							sm.Call(pc, "RHS_SetTemporaryNVState", false, null, true);
							m_s_bRHSBridgeApplied = true;
						}
					}
				}
				else if (m_s_bRHSBridgeApplied)
				{
					sm.Call(pc, "RHS_SetTemporaryNVState", false, null, false);
					m_s_bRHSBridgeApplied = false;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnHotkeyToggled()
	{
		// Manually trigger the toolbar button's Perform action
		Perform(null, new set<SCR_EditableEntityComponent>, vector.Zero, 0);
	}

	//------------------------------------------------------------------------------------------------
	override bool IsServer()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		const SCR_EditorManagerEntity editorManager = SCR_EditorManagerEntity.GetInstance();
		return editorManager && !editorManager.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		SetNightVision(!m_s_bNVActive);
	}

	//------------------------------------------------------------------------------------------------
	//! Returns the correct HDR material based on the user's color preference.
	protected ResourceName GetSelectedMaterial()
	{
		int color = ATH_AthenaSettingsSubMenu.GetSelectedNVColor();
		if (color == ATH_AthenaSettingsSubMenu.NV_COLOR_WP)
			return m_sHDRMaterial_WP;

		return m_sHDRMaterial_Green;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetNightVision(bool enable)
	{
		const BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		HookEditorLifecycleEvents();

		const int cameraId = world.GetCurrentCameraId();

		if (enable)
		{
			ResourceName mat = GetSelectedMaterial();
			if (mat.IsEmpty())
			{
				Print("[Athena|NVG] No HDR material assigned for the selected NV color mode - skipped.", LogLevel.WARNING);
				return;
			}

			SyncExternalNVSystems(true);
			world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, mat);
			m_s_bEffectApplied = true;
			m_s_iAppliedCameraId = cameraId;
			m_s_AppliedMaterial = mat;
			Print("[Athena|NVG] Night Vision ENABLED.", LogLevel.NORMAL);
		}
		else
		{
			SyncExternalNVSystems(false);

			if (m_s_bEffectApplied)
			{
				world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, NORMAL_HDR);
				m_s_bEffectApplied = false;
				m_s_iAppliedCameraId = -1;
				m_s_AppliedMaterial = ResourceName.Empty;
				Print("[Athena|NVG] Night Vision DISABLED.", LogLevel.NORMAL);
			}
		}

		m_s_bNVActive = enable;

		Toggle(m_s_bNVActive, m_s_bNVActive);
	}

	//------------------------------------------------------------------------------------------------
	//! Called by ATH_AthenaSettingsSubMenu when the user changes the NV color
	//! while NV is currently active. Hot-swaps the post-process material.
	static void OnNVColorPreferenceChanged()
	{
		if (!m_s_bNVActive || !m_s_bEffectApplied || !s_Instance)
			return;

		const BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		ResourceName mat = s_Instance.GetSelectedMaterial();
		if (mat.IsEmpty())
			return;

		int cameraId = world.GetCurrentCameraId();
		world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, mat);
		m_s_iAppliedCameraId = cameraId;
		m_s_AppliedMaterial = mat;
		Print("[Athena|NVG] NV color hot-swapped.", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	override void Track()
	{
		Toggle(m_s_bNVActive, m_s_bNVActive);

		// Only re-apply if the active camera changed (e.g. re-entering GM) or the material changed.
		// Calling SetCameraPostProcessEffect on the same camera during toolbar rebuilds reloads HDR and causes a bright flash.
		if (m_s_bNVActive)
		{
			CheckExternalNVMods();
			bool ownedGRSActive = IsOwnedGRSBridgeActive(m_s_GRSFilterBridge);
			bool needGRS = m_s_bGRSAvailable && !ownedGRSActive;
			bool needRHS = m_s_bRHSAvailable && !m_s_bRHSBridgeApplied && !(m_s_bGRSRHSCompatAvailable && ownedGRSActive);
			if (needGRS || needRHS)
			{
				SyncExternalNVSystems(true);
				if (!ownedGRSActive && m_s_bGRSBridgeApplied)
					m_s_bEffectApplied = false;
			}

			const BaseWorld world = GetGame().GetWorld();
			if (world)
			{
				int cameraId = world.GetCurrentCameraId();
				ResourceName mat = GetSelectedMaterial();
				if (!mat.IsEmpty() && (!m_s_bEffectApplied || cameraId != m_s_iAppliedCameraId || mat != m_s_AppliedMaterial))
				{
					world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, mat);
					m_s_bEffectApplied = true;
					m_s_iAppliedCameraId = cameraId;
					m_s_AppliedMaterial = mat;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Re-applies ATHENA's active HDR material on slot 16 (used when restoring after GRS HandBackCamera
	//! cleared slot 16 upon photo-filter deselection).
	protected static void ReapplyActiveHDRMaterial()
	{
		const BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		ResourceName mat = m_s_AppliedMaterial;
		if (s_Instance)
		{
			ResourceName selected = s_Instance.GetSelectedMaterial();
			if (!selected.IsEmpty())
				mat = selected;
		}

		if (mat.IsEmpty())
			return;

		int cameraId = world.GetCurrentCameraId();
		world.SetCameraPostProcessEffect(cameraId, NV_HDR_SLOT, PostProcessEffectType.HDR, mat);
		m_s_bEffectApplied = true;
		m_s_iAppliedCameraId = cameraId;
		m_s_AppliedMaterial = mat;
	}

	//------------------------------------------------------------------------------------------------
	//! Called after vanilla SCR_CameraFiltersEditorComponent::SetCurrentFilter completes.
	//! Syncs ATHENA's GRS bridge ownership against GRS_CameraFilterEditor.GetActive() so selecting
	//! a GRS photo filter yields cleanly without taking it over, and deselecting it immediately
	//! restores ATHENA's owned GRS bridge (and slot-16 HDR if GRS HandBackCamera cleared it).
	static void OnCameraFilterChanged()
	{
		if (m_s_bHandlingFilterChange)
			return;

		CheckExternalNVMods();
		if (!m_s_bGRSAvailable)
			return;

		m_s_bHandlingFilterChange = true;

		bool ownedGRSActive = IsOwnedGRSBridgeActive(m_s_GRSFilterBridge);
		if (m_s_bNVActive && !ownedGRSActive && SCR_EditorManagerEntity.IsOpenedInstance())
		{
			SCR_CameraFilterEditor grsBridge = GetOrCreateGRSBridge();
			if (grsBridge && !HasExternalGRSFilterActive(grsBridge))
			{
				SyncExternalNVSystems(true);
				if (m_s_bGRSBridgeApplied)
					ReapplyActiveHDRMaterial();
			}
		}

		m_s_bHandlingFilterChange = false;
	}

	//------------------------------------------------------------------------------------------------
	override void Untrack()
	{
		// Do not disable NV here. Untrack is called when context changes (e.g., entity placement).
		// We want the NV effect to persist while placing holograms.
	}
}

//------------------------------------------------------------------------------------------------
// Chain vanilla SCR_CameraFiltersEditorComponent::SetCurrentFilter so ATHENA reacts immediately
// to Photo-mode filter selection and deselection without timers or polling.
modded class SCR_CameraFiltersEditorComponent
{
	//------------------------------------------------------------------------------------------------
	override void SetCurrentFilter(int index)
	{
		super.SetCurrentFilter(index);
		ATH_NightVisionToolbarAction.OnCameraFilterChanged();
	}
}

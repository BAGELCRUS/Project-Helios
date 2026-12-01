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
	protected static const string GRS_BRIDGE_CONF_PATH = "$profile:ATHENA_GRS_GM_NV_Bridge.conf";

	protected static bool m_s_bNVActive;
	protected static bool m_s_bEffectApplied;
	protected static int m_s_iAppliedCameraId = -1;
	protected static ResourceName m_s_AppliedMaterial;

	// Passive runtime bridge state for optional NV mods (GRS NVGs / RHS)
	protected static bool m_s_bExternalModsChecked;
	protected static bool m_s_bGRSAvailable;
	protected static bool m_s_bRHSAvailable;
	protected static ref SCR_CameraFilterEditor m_s_GRSFilterBridge;
	protected static bool m_s_bGRSBridgeApplied;
	protected static bool m_s_bRHSBridgeApplied;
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
		// When leaving Game Master, release external IR visibility gates so 1st-person gameplay
		// immediately respects the player's own worn NVG state.
		if (m_s_bGRSBridgeApplied || m_s_bRHSBridgeApplied)
		{
			SyncExternalNVSystems(false);
		}

		m_s_bEffectApplied = false;
		m_s_iAppliedCameraId = -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Detects optional NV mods (GRS NVGs, RHS Status Quo) purely via runtime typename lookup
	//! so ATHENA requires zero hard dependencies in addon.gproj.
	protected static void CheckExternalNVMods()
	{
		if (m_s_bExternalModsChecked)
			return;

		m_s_bExternalModsChecked = true;

		typename grsType = "GRS_CameraFilterEditor".ToType();
		if (grsType)
		{
			m_s_bGRSAvailable = true;
			Print("[Athena|NVG] Detected GRS NVGs - enabling passive IR laser & illuminator support in GM Night Vision.", LogLevel.NORMAL);
		}

		typename rhsType = "RHS_NightVisionComponent".ToType();
		if (rhsType)
		{
			m_s_bRHSAvailable = true;
			Print("[Athena|NVG] Detected RHS Status Quo - enabling passive IR device support in GM Night Vision.", LogLevel.NORMAL);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Lazily instantiates a headless GRS_CameraFilterEditor (with m_eVision = NIGHT_VISION and empty m_Effects)
	//! cast to vanilla SCR_CameraFilterEditor so Apply()/Revert() open/close GRS's GM IR visibility gate
	//! without overwriting ATHENA's Green/WP HDR post-process materials.
	protected static SCR_CameraFilterEditor GetOrCreateGRSBridge()
	{
		CheckExternalNVMods();
		if (!m_s_bGRSAvailable)
			return null;

		if (m_s_GRSFilterBridge)
			return m_s_GRSFilterBridge;

		FileHandle fh = FileIO.OpenFile(GRS_BRIDGE_CONF_PATH, FileMode.WRITE);
		if (fh)
		{
			fh.WriteLine("GRS_CameraFilterEditor {");
			fh.WriteLine(" m_eVision 1");
			fh.WriteLine(" m_Effects {}");
			fh.WriteLine("}");
			fh.Close();
		}

		Resource res = BaseContainerTools.LoadContainer(GRS_BRIDGE_CONF_PATH);
		if (res && res.IsValid() && res.GetResource())
		{
			BaseContainer bc = res.GetResource().ToBaseContainer();
			if (bc)
			{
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

		// 1. GRS NVGs: toggle GRS_CameraFilterEditor's NIGHT_VISION state & OnLocalNVGToggled invoker
		if (m_s_bGRSAvailable)
		{
			SCR_CameraFilterEditor grsBridge = GetOrCreateGRSBridge();
			if (grsBridge)
			{
				if (enable && !m_s_bGRSBridgeApplied)
				{
					grsBridge.Apply();
					m_s_bGRSBridgeApplied = true;
				}
				else if (!enable && m_s_bGRSBridgeApplied)
				{
					grsBridge.Revert();
					m_s_bGRSBridgeApplied = false;
				}
			}
		}

		// 2. RHS Status Quo: toggle RHS_SetTemporaryNVState on local SCR_PlayerController
		if (m_s_bRHSAvailable && enable != m_s_bRHSBridgeApplied)
		{
			SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
			if (pc && GetGame().GetScriptModule())
			{
				GetGame().GetScriptModule().Call(pc, "RHS_SetTemporaryNVState", true, null, enable);
				m_s_bRHSBridgeApplied = enable;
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
			if ((m_s_bGRSAvailable && !m_s_bGRSBridgeApplied) || (m_s_bRHSAvailable && !m_s_bRHSBridgeApplied))
				SyncExternalNVSystems(true);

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
	override void Untrack()
	{
		// Do not disable NV here. Untrack is called when context changes (e.g., entity placement).
		// We want the NV effect to persist while placing holograms.
	}
}

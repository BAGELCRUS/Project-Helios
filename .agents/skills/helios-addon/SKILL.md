---
name: helios-addon
description: Change or verify Project HELIOS addons for Arma Reforger. Use for Workbench resources, Enforce Script, settings registration, GM tools, map markers, notification filters and multiplayer tests.
---

# Working on a HELIOS addon

Start with the [contributor guide](../../../AGENTS.md) and the records for
the affected feature. Read the addon's `addon.gproj` before opening it in
Workbench. Use the declared dependencies for the first test. Extra addons
can hide a missing dependency.

## Follow a change across addons

- **Settings.** [ODIN Core](../../../Addons/ODIN%20Core/Scripts/Game/ODIN_SettingsManager.c)
  stores one entry per mod ID. The first registration wins. Follow
  `ATH_Init.c` or `ATLAS_Init.c` from the game mode's `EOnInit` to
  `RegisterMod`. The child provides its own layout. ODIN loads that layout
  when the player selects the module. Test ODIN alone, then switch between
  both panels with ATHENA and ATLAS loaded.
- **Resource identity.** Compare the resource GUID, path and matching
  `.meta` in Workbench. In particular, the ATLAS settings registration
  includes an extra `Map/` directory and the ODIN submenu metadata omits
  `UI/layouts/`. Verify which resource loads before changing references.
  Keep existing GUIDs and leave unrelated resource database changes out.
- **Night vision.** ODIN defines `ATH_ToggleNightVision` in
  `Configs/System/ActionContext/EditorContext.conf` and lists it in
  `keyBindingMenu.conf`. ATHENA listens in `ATH_NightVisionToolbarAction.c`.
  Check the hotkey and toolbar together. See the
  [optional addon decision](../../../docs/adr/0003-optional-night-vision.md).
- **IRIS.** The Interface tab uses the game's settings directly. Test
  without ODIN. Switch tabs twice to check that the controls appear only
  once. Verify the [notification rules](../../../docs/scope/0003-notification-filters.md).
- **ATLAS.** Check `Scripts/Game/Map/Markers/` and the marker layout.
  Move the pointer away and change zoom. Check the name limit in both
  custom and military marker dialogs.

## Verify Game Master behavior

Use a dedicated server and a connected client for multiplayer changes.
Check the same player action before and after the change.

- **Intel.** Trace client requests through `ATHENA_PlayerIntelComponent`
  on the player controller. Check who owns the request, what the server
  accepts and which players receive the result. For placement changes,
  verify the [spawner registry](../../../docs/adr/0004-intel-spawner-registration.md)
  on both peers.
- **Budgets.** Check the [default and the toggle](../../../docs/scope/0002-gm-budgets.md)
  from two clients. Compare placement before and after the setting changes.
- **Voice.** Follow the [GM voice tests](../../../tests/gm-voice/README.md).
  Revoking access can delete an active edit mode without a normal close.
  Test both paths. Report position and cleanup separately from audible
  speech. Keep probes in the test folder and inject them only into the
  runner's temporary addon copy.

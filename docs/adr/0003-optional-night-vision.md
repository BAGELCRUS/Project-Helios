# ADR-0003: Detect optional night vision addons at runtime

- **Status:** Proposed
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Related:** [Addon boundaries](0001-addon-boundaries.md), [GM tools](https://github.com/BAGELCRUS/Project-Helios/issues/1)

## Context

The GM camera has its own night vision. Some servers also load GRS NVGs
or RHS Status Quo to control infrared visibility.

## Decision

Keep both integrations optional. ATHENA looks up their types at runtime:

- **GRS NVGs:** Build the headless `GRS_CameraFilterEditor` bridge in memory
  with `BaseContainerTools.CreateContainer` (no `$profile:` disk writes) and
  skip applying it when another `GRS_CameraFilterEditor` filter is already
  active (such as a GRS Photo-mode filter).
- **RHS Status Quo:** Skip direct `RHS_SetTemporaryNVState` calls when
  `GRS NVGS - RHS COMPAT` (`GRS_RHSNVProvider`) already synced RHS through the
  GRS bridge. Otherwise check `RHS_IsNVOff()` before enabling so ATHENA only
  reverts temporary RHS NV state that it actually enabled.
- **Editor close:** Explicitly restore the default HDR material on slot 16
  when ATHENA applied GM night vision and no 1st-person player NV is active,
  rather than relying on GRS camera handback.

## Consequences

Test the camera with just the declared dependencies first. For a change
to either integration, also test that addon (and GRS-RHS compat when both
are present). Toggle night vision off and leave the editor with and without
1st-person NV active to check that slot 16 and temporary RHS NV state both
restore cleanly.

## Alternatives considered

Declaring either addon in the project manifest would require every
ATHENA user to load it. Referencing its classes directly would also
prevent compilation when those classes are absent.

## Evidence

The [toolbar action](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/ATH_NightVisionToolbarAction.c)
contains the type lookups and calls. The [manifest](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/addon.gproj)
declares ODIN Core and the base game. This proposal documents the behavior
in the November 30 implementation.

# ADR-0001: Keep shared settings in ODIN and gameplay in the owning addon

- **Status:** Accepted
- **Date:** 2026-12-26
- **Area:** Addons
- **Related:** [Project architecture](../../README.md#architecture)

## Context

Communities choose which HELIOS features to load. A shared menu needs to
work with different sets of addons.

## Decision

ODIN owns the settings registry and menu. Each participating addon registers
its own layout and owns the behavior behind it. Check each `addon.gproj` for
the dependencies that Workbench actually loads.

## Consequences

ATHENA and ATLAS depend on ODIN. ODIN can load without either one.
IRIS and APOLLO currently declare only the base game. Adding either to the
shared menu would require updating its manifest.

## Alternatives considered

Listing all module layouts in ODIN would couple the shared menu to
resources from addons that players might not have installed.

## Evidence

The [development philosophy](../../README.md#development-philosophy)
describes this split. Compare the
[ODIN Core manifest](../../Addons/ODIN%20Core/addon.gproj) and the other four
manifests under `Addons/` with `ODIN_SettingsManager.c`, `ATH_Init.c` and
`ATLAS_Init.c`.

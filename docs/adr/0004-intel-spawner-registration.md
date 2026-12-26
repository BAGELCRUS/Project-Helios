# ADR-0004: Keep the Intel Spawner available when registries change

- **Status:** Proposed
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Related:** [Addon boundaries](0001-addon-boundaries.md)

## Context

ATHENA lists the Intel Spawner in the Game Master systems registry.
Another addon can replace that registry or the edit mode prefab. The GM
can then lose the option to place the spawner.

## Decision

Keep the configuration entry and the runtime check. Skip campaign building.
If an exposed registry already contains the prefab, leave it alone.
Otherwise add the prefab to an exposed registry. If none exists, try
loading the systems configuration to create one.

## Consequences

Rebuild the prefab offsets and count after changing the registry list.
The client and server must resolve each prefab ID to the same resource.
Test the normal and replacement configurations. Check for one visible
entry and place it from a connected GM client.

## Alternatives considered

Configuration alone can be replaced. Unconditional insertion can duplicate
the entry when the original configuration survives.

## Evidence

Compare [Systems.conf](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Configs/Editor/PlaceableEntities/Systems/Systems.conf)
with the placing component constructor in
[ATHENA_IntelSpawnerComponent.c](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Intel/ATHENA_IntelSpawnerComponent.c).
The [original change](https://github.com/BAGELCRUS/Project-Helios/commit/7b933ad)
identifies addon load order as the reason for the check.

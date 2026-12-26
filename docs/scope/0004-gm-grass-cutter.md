# SCOPE-0004: Provide a placeable Game Master grass cutter module

- **Decision:** In
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Revisit when:** Additional shapes, strength/falloff controls, or permanent terrain clutter removal are needed.
- **Related:** [Grass cutter component](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/ATH_GrassCutterComponent.c), [Grass cutter attributes](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/Attributes/ATH_GrassCutterEditorAttributes.c), [Systems registry](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Configs/Editor/PlaceableEntities/Systems/Systems.conf), [ADR-0004](../adr/0004-intel-spawner-registration.md)

## Decision

ATHENA provides a placeable **Grass Cutter** system module in the Game Master
entity catalog. The module supports two shapes (**Circle** and **Box**) and
replicated size controls in the Game Master attributes panel:

- **Circle:** Radius from 1 to 15 m (1 m step, default 5 m).
- **Box:** Width and Length from 1 to 30 m (1 m step, default 10 m each),
  rotated with the entity's yaw.

While Game Master is open, selecting or hovering the module draws a
terrain-following wireframe outline of the active clearing area. Removing the
module restores the grass. Strength and edge-falloff sliders are excluded for
now to keep the attributes focused on shape and size.

## Reason

Game Masters need a quick way to flatten tall grass around emplacements,
landing zones, and mission sites without modifying terrain permanently.
Enfusion does not expose a runtime API to delete or mask procedural terrain
clutter; `GenericTerrainEntity.AffectFoliageCircle` and `AffectFoliageRect`
flatten foliage per frame with a ~30 m per-obstacle size cap and a small
per-frame obstacle budget. Keeping each module to a single obstacle within
15 m radius / 30 m box bounds avoids buffer overflow and tiling flicker,
while replicating parameters keeps flattening synchronized across players and
reversible when the module is deleted.

## History

Added on 2026-12-26 on branch `feat/athena-grass-cutter`. Pending Workbench
compilation and multiplayer verification on a dedicated server with a
connected client.

# ADR-0003: Detect optional night vision addons at runtime

- **Status:** Proposed
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Related:** [Addon boundaries](0001-addon-boundaries.md), [GM tools](https://github.com/BAGELCRUS/Project-Helios/issues/1)

## Context

The GM camera has its own night vision. Some servers also load GRS NVGs
or RHS Status Quo to control infrared visibility.

## Decision

Keep both integrations optional. ATHENA looks up their types at runtime.
It applies or reverts the GRS camera filter and calls the RHS temporary
night vision method on the local player controller when available.

## Consequences

Test the camera with just the declared dependencies first. For a change
to either integration, also test that addon. Toggle night vision off and
leave the editor to check that the effect clears.

## Alternatives considered

Declaring either addon in the project manifest would require every
ATHENA user to load it. Referencing its classes directly would also
prevent compilation when those classes are absent.

## Evidence

The [toolbar action](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/ATH_NightVisionToolbarAction.c)
contains the type lookups and calls. The [manifest](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/addon.gproj)
declares ODIN Core and the base game. This proposal documents the behavior
in the November 30 implementation.

# ADR-0002: Keep the server's voice listener at the active GM camera

- **Status:** Proposed
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Related:** [Local voice scope](../scope/0001-gm-local-voice.md), [issue #1](https://github.com/BAGELCRUS/Project-Helios/issues/1)

## Context

Reforger's voice system asks for the active editor entity and its position.
The camera updates the editor manager locally. With no character on Arland,
the dedicated server still reported the map origin after two camera moves.
Reopening the editor gave it the previous camera position.

## Decision

Use the camera component on the player's existing edit mode. Register the
remote editor's voice component on the server during that mode. Disconnect
it on deactivation or deletion. Revoking GM access can delete the mode
without deactivating it. A local host already connects its own editor.

Send the camera position to the server at most ten times per second. Only
the owning client can send the update. Accept it only for the current,
open, unrestricted edit mode. Use the editor manager that owns that mode.

## Consequences

No character, extra voice addon or new radio channel is required. The engine
still controls range, mute and playback. The editor position is also visible
to native code that locates a speaking GM. Check outgoing voice in playtests.

Each update replaces the last one. A lost packet can delay a move until the
next update, including after the camera stops.

## Alternatives considered

Enabling network simulation or interpolation on the server alone left the
listener behind in separate tests. Moving a character would affect gameplay
and would fail before the first spawn.

## Evidence

Reforger 1.9.0.42, Game Master Arland, dedicated server and one client.
Implemented in [ATH_GMVoiceCamera.c](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/ATH_GMVoiceCamera.c).
The [position test](../../tests/gm-voice/README.md) failed without the change
at the first stop. With it, the server's active editor followed the camera
and cleared on both closes. The removal check also caught a stale voice
reference after the GM lost edit access. These checks run with audio disabled.
They cannot confirm native voice registration or playback.

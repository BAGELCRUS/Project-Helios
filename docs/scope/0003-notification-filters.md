# SCOPE-0003: Let each player filter notifications by category

- **Decision:** In
- **Date:** 2026-12-26
- **Area:** IRIS
- **Revisit when:** The notification defaults or priority rules change.
- **Related:** [IRIS](../../README.md#iris), [Addon boundaries](../adr/0001-addon-boundaries.md)

## Decision

Players control notifications in their own Interface settings. If the
main notification switch is off, IRIS blocks all notifications that pass
through its filter. If it is on, priority and uncategorized messages
pass through. Other messages follow the player's category settings.

Player and GM pings (`EDITOR_PING_*` and `EDITOR_GM_ONLY_PING*`) and the
player's own teleport notice (`EDITOR_GM_TELEPORTED_PLAYER`) stay
uncategorized. Hiding Editor / GM activity keeps those notices and their
jump targets available. IRIS filters incoming messages before the game
updates notification history or the last location.

## Reason

Players can silence a category without losing priority messages. The
main switch still lets them silence everything.

## History

Recorded from the existing [client filter](../../Addons/IRIS%20-%20Interface%20changes/Scripts/Game/Network/Notifications/SCR_NotificationsComponentMod.c)
and [category rules](../../Addons/IRIS%20-%20Interface%20changes/Scripts/Game/Network/Notifications/SCR_NotificationCategoryHelper.c).
The filter allows notifications if it cannot load the Interface settings.

On 2026-12-26, Kill Feed also covers `PLAYER_DIED`, `POSSESSED_AI_DIED` and
`AI_IN_GROUP_DIED`. A death follows the same setting whether another addon
reports it as a kill or leaves the original death message intact.

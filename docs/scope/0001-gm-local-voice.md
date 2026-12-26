# SCOPE-0001: Hear local speech at the Game Master camera

- **Decision:** In
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Revisit when:** The maintainers extend listening to another editor mode or change voice permissions.
- **Related:** [ATHENA issue #1](https://github.com/BAGELCRUS/Project-Helios/issues/1)

## Decision

In full Game Master edit mode, a GM should hear players within normal local
voice range of the camera, even before spawning or with a character far
away. Moving the camera out of range should end reception. Closing the
editor should restore normal play.

Keep existing mute settings, radio channels and transmit controls. This
feature gives no new listening ability to players in photo or building mode.

## Reason

A GM needs to follow nearby conversation without placing a character at
the scene. The roadmap lists dedicated GM communication separately.

## History

The maintainer included local voice in issue #1 on 2026-12-24. This record
adds the no-character test case. Release status is tracked separately.

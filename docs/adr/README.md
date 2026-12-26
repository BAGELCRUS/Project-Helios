# Architecture decision records

An architecture decision record (ADR) explains one technical choice in this project: the problem, the decision, what it commits you to, and what was tried and rejected. Read the relevant ADRs before you change a system, so that you do not undo a choice that someone already made on purpose.

- Product calls about what the project includes, leaves out, or puts off are in [scope records](../scope/README.md).

## How to add or change a record

1. Copy the closest record. Use the next free number and name the file `NNNN-short-title.md`. Match the heading number to the filename.
2. Fill in **Status**, **Date**, **Area**, and **Related**, then write Context, Decision, Consequences, Alternatives considered, and Evidence.
3. To reverse a decision, write a new ADR. Set the old record's status to `Superseded by ADR-NNNN` and leave its text as it was.
4. Regenerate the index with `node scripts/decision-index.mjs`. Run `node scripts/decision-index.mjs --check` to check fields, indexes and local file links. Check anchors and external links separately.

Statuses: `Accepted`, `Accepted (not confirmed in code)`, `Proposed`, `Superseded by ADR-NNNN`.

## Index

### ATHENA

| ADR | Decision | Status | Date |
| --- | --- | --- | --- |
| [ADR-0002](0002-gm-voice-position.md) | Keep the server's voice listener at the active GM camera | Proposed | 2026-12-26 |
| [ADR-0003](0003-optional-night-vision.md) | Detect optional night vision addons at runtime | Proposed | 2026-12-26 |
| [ADR-0004](0004-intel-spawner-registration.md) | Keep the Intel Spawner available when registries change | Proposed | 2026-12-26 |

### Addons

| ADR | Decision | Status | Date |
| --- | --- | --- | --- |
| [ADR-0001](0001-addon-boundaries.md) | Keep shared settings in ODIN and gameplay in the owning addon | Accepted | 2026-12-26 |

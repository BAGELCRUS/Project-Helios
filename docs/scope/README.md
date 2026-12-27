# Scope records

A scope record states one product call about this project: a feature or behavior that is **In**, **Out**, or **Deferred**. Each record also says why, and when to revisit the call. Check these records before you propose or build a feature, so that you do not reopen a call that was already made.

- Technical choices are in [architecture decision records](../adr/README.md).

## How to add or change a record

1. Copy the closest record. Use the next free number and name the file `NNNN-short-title.md`. Match the heading number to the filename.
2. Set **Decision** to `In`, `Out`, or `Deferred`, and fill in **Date**, **Area**, **Revisit when**, and **Related**.
3. When a call changes, update **Decision** and keep the history in the record.
4. Regenerate the index with `node scripts/decision-index.mjs`. CI runs it with `--check`.

## In

| Record | Scope call | Area | Date |
| --- | --- | --- | --- |
| [SCOPE-0001](0001-gm-local-voice.md) | Hear local speech at the Game Master camera | ATHENA | 2026-12-26 |
| [SCOPE-0002](0002-gm-budgets.md) | Make Game Master placement budgets optional | ATHENA | 2026-12-26 |
| [SCOPE-0003](0003-notification-filters.md) | Let each player filter notifications by category | IRIS | 2026-12-26 |
| [SCOPE-0004](0004-gm-grass-cutter.md) | Provide a placeable Game Master grass cutter module | ATHENA | 2026-12-26 |

## Deferred

_None yet._

## Out

_None yet._

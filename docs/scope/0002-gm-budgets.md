# SCOPE-0002: Make Game Master placement budgets optional

- **Decision:** In
- **Date:** 2026-12-26
- **Area:** ATHENA
- **Revisit when:** The default changes or campaign building needs its own budget policy.
- **Related:** [Game settings](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Configs/Editor/AttributeLists/Edit.conf), [Budget toggle](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/Attributes/ATH_ToggleBudgetsEditorAttribute.c)

## Decision

ATHENA starts with Game Master placement budgets disabled. Turning on
**Enforce GameMaster Budgets** in Game Settings restores the game's
budget checks. The setting applies to the game session across players.

## Reason

The GM can choose whether to enforce placement limits. The campaign
building component still delegates its cap check to the base game.
This record covers standard GM placement only.

## History

The August 10 implementation sets the [initial value](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/GameMode/ATH_GameModeBudgets.c)
and changes [placement checks](../../Addons/ATHENA%20-%20Game%20Master%20overhaul/Scripts/Game/Editor/ATH_BudgetEditorComponent.c).
Recorded on 2026-12-26 from the existing code.

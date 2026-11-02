# Spec Delta

## REMOVED Requirements

### Requirement: Opening the wheel
**Reason**: The first play check found the wheel hard to use. The user asked for a plain keyed menu instead.
**Migration**: C opens the command menu (`command-menu`: Opening the menu).

### Requirement: Picking and confirming
**Reason**: Replaced by keys. The first page's entries are numbered and every page below it lettered.
**Migration**: `command-menu`: Keys pick entries, The pages, Aim at the moment of the pick.

### Requirement: Cancelling
**Reason**: Replaced with the menu's going back and closing.
**Migration**: Backspace or RMB goes back a page and Esc closes (`command-menu`: Going back and closing).

### Requirement: Producing from the wheel
**Reason**: The mouse wheel no longer sets the count. A digit does, after the unit is picked.
**Migration**: `command-menu`: Counts for production, Research and upgrades.

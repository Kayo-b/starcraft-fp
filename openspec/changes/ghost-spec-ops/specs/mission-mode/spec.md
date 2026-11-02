## MODIFIED Requirements

### Requirement: Mission messages, objectives and timer on the HUD
Text from Display Text Message and Transmission run by the local player's triggers SHALL show on the HUD for about 8
seconds each, newest last, word-wrapped to 70% of the view's width, at most 6 lines at a time, above the HP block.
Set Mission Objectives SHALL replace the objectives panel and show it. O shows and hides the panel. A running countdown
timer SHALL show as minutes and seconds. StarCraft's colour and formatting codes in the text are removed. The local
player's command feedback shows below the crosshair, clear of the messages. Verified by the mission window self-tests
(the Ghost plan's screenshot shows a wrapped briefing).

#### Scenario: A message
- **WHEN** a trigger of player 1 displays "Reach the evac point"
- **THEN** the HUD shows "Reach the evac point" for about 8 seconds

#### Scenario: Objectives
- **WHEN** a trigger sets the mission objectives to "Destroy the Hatchery"
- **THEN** the objectives panel shows "Destroy the Hatchery"

#### Scenario: A long message
- **WHEN** a message is wider than 70% of the view
- **THEN** it is shown on as many lines as it needs, and none overlaps the HP block

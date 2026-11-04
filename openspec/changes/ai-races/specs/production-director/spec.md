## MODIFIED Requirements

### Requirement: List order is funding priority
Entries SHALL be served in list order. An entry that could go ahead but lacks the minerals stops the entries below it
from spending. One that lacks only gas holds the gas back from them, and they may still spend minerals. One waiting for
a building does not stop them. A research or upgrade that costs gas has a gas building built, as a unit does. Verified
by `fp_dirtest` and `fp_aitest`.

#### Scenario: Two entries on one Barracks
- **WHEN** the list is "Marine x3", then "Firebat x3", with a Barracks and an Academy
- **THEN** the third Marine starts no later than the first Firebat

#### Scenario: Short of gas
- **WHEN** a Zerg list is "Metabolic Boost", then "Zergling x12", and there is no gas yet
- **THEN** an Extractor is built and Zerglings are made while the gas comes in

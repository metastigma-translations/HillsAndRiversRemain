# Gameplay text reference — original English .strings

Source: the supplied original archive, Payload/国破れて山河.app/English.lproj/.
The .strings resources in this archive are binary property lists; this note records the decoded user-facing English values relevant to the game rules. This is descriptive evidence from the original UI, not a substitute for confirming implementation details in ARM code.

## Core explanation resources

### ExplainOverview.strings
The game is a real-time territory battle with two basic operations: moving troops and moving the headquarters.

### ExplainRule.strings
Each revolution of the timer surrounding the screen causes the headquarters (the base with the flag) to gain troops according to the number of bases occupied. The headquarters can be moved to any friendly base. Victory requires occupying all bases and wiping out enemies; defeat occurs when all troops are destroyed.

### ExplainControl.strings
- Move troops: tap a base to show its dispatch gauge, set the soldier count, then tap a destination.
- Relocate HQ: lightly press and hold a base. Troops stationed at the HQ receive replenishment each term.
- Items: open the item list and tap an item to use it.
- Other commands: two-finger zoom or double-tap.

### ExplainItem.strings and ItemText.strings

The canonical item IDs are the base indices 0–9 in Item.strings. The two text resources provide short and detailed descriptions:

| Item ID | Name in Item.strings | ItemText short description | ExplainItem detail |
|---:|---|---|---|
| 0 | Speed-up | Increases troop speed | For a specified number of seconds |
| 1 | Battle | Increases combat power | Increases both offense and defense for a specified number of seconds |
| 2 | Offense | Increases offense | Increases troop offensive power for a specified number of seconds |
| 3 | Defense | Increases defense | Increases troop defensive power for a specified number of seconds |
| 4 | Hold | Halts enemy troops | Halts enemy troop movement for a specified number of seconds |
| 5 | Shield | Stops enemies invading a base | Prevents enemy invasion of the base for a specified number of seconds |
| 6 | Teleporter | Sends troops to neutral bases | Detailed help says Free Mode only; troops can be teleported to friendly or neutral bases, provided the target is not in battle |
| 7 | Bomb | Delayed detonation | Detonates three turns later and reduces enemy troops to the specified rate |
| 8 | Field HQ | Increases troops at a base for a number of turns | Described as increasing troops at the target base over the specified number of turns |
| 9 | Draft | Increases troops at a base by a number | Immediate troop increase by the specified number |

Item.strings also provides two enhanced variants for each category:
- IDs 10–19 append A to the base item name (for example, Field HQA).
- IDs 20–29 append S to the base item name (for example, Field HQS).

### Field HQ — relevant native state

The string tables establish the user-facing name and intended effect of item 8. The native trace establishes its state representation:

- UseItem() dispatches on the item category (ID modulo 10); category 8 is Field HQ.
- Field HQ writes the selected target BASE_DATA index to STATE_DATA +0x10.
- Its remaining-turn counter is element 8 of the ten-element array at STATE_DATA +0x3C, i.e. STATE_DATA +0x5C.
- turnEnd() applies the normal per-turn HQ reinforcement amount to both the primary headquarters at STATE_DATA +0x04 and the Field HQ target at +0x10, then decreases the Field HQ duration. At zero, the target index is cleared.
- Item IDs 8, 18 and 28 correspond to Field HQ, Field HQA and Field HQS. In the native branch the duration is derived as itemID / 10 + 3, giving the three item tiers their respective turn counts. Keep this as a code-derived value, not as literal wording from the text resource.

Therefore, the recommended descriptive names for the two runtime values are fieldHqBaseIndex for STATE_DATA +0x10 and fieldHqTurnsRemaining for STATE_DATA +0x5C (array index 8). Do not confuse Field HQ with the primary headquarters at +0x04.

### ExplainSpecialBase.strings

| ID | Name | Documented effect |
|---:|---|---|
| 0 | Castle | Increases troop offense and defense |
| 1 | Stable | Increases troop speed |
| 2 | Port | Allows passage by sea |
| 3 | Cannon | Fires at enemy bases within two squares vertically or horizontally; does not fire at neutral bases |
| 4 | Gold Mine | Increases troops added each turn by 50% per occupied Gold Mine for three turns |
| 5 | Fort | Begins castle construction when captured; becomes a castle after five turns if not recaptured |
| 6 | Red Bridge | In Free Mode, bridges vanish and reappear after a certain number of turns |

These are player-facing explanations. Scenario-specific Game.strings, MapInfo.strings, FreeTxt*.strings, and LiteMapInfo.strings contain additional map objectives, timed events, and scenario rules; they should be consulted for scenario-specific mechanics rather than generalized to every map.

### Tutorial.strings

The tutorial independently confirms the main-HQ behavior: the base carrying the red flag is the headquarters, soldiers are generated there every turn, moving the headquarters uses a light press-and-hold, and dispatching troops uses the gauge. It does not define the internal state layout.

## Resource inventory

The archive contains 56 English .strings resources under English.lproj. Particularly relevant resources are:
- ExplainOverview.strings, ExplainRule.strings, ExplainControl.strings
- ExplainItem.strings, Item.strings, ItemText.strings, ItemMessage0.strings–ItemMessage7.strings
- ExplainSpecialBase.strings
- Tutorial.strings and Trial.strings
- Game.strings, MapInfo.strings, LiteMapInfo.strings, FreeTxt28.strings–FreeTxt35.strings

The last group describes campaign/free-map objectives and scenario-specific conditions. It is not a class/function symbol database. Use the English help texts as a semantic cross-check, while native code remains authoritative for exact field layouts, timers, transition order, and special-case behavior.


## Native STATE_DATA mapping for item effects

The ten item names in Item.strings are category IDs 0–9; IDs 10–19 are the A variants and 20–29 the S variants. Native code uses itemID % 10 to choose the category and itemID / 10 for the tier.

The ten-element per-faction array at STATE_DATA +0x3C is not a one-to-one set of ten active timers:

| Item category | STATE_DATA storage / implementation |
|---|---|
| Speed-up (0) | Per-faction +0x3C[0] timer; SetArmySpeed applies the bonus while positive |
| Battle (1) | Per-faction +0x3C[1] timer; DamageCalculate applies the combat bonus |
| Offense (2) | Per-faction +0x3C[2] timer; DamageCalculate applies the offense modifier |
| Defense (3) | Per-faction +0x3C[3] timer; DamageCalculate applies the defense modifier |
| Hold (4) | Per-faction +0x3C[4] timer for eligible opponents; drives held-army overlays |
| Shield (5) | Timer belongs to the selected base at BASE_DATA +0x30, not STATE_DATA +0x3C[5] |
| Teleporter (6) | Immediate teleport; no persistent STATE_DATA timer was found |
| Bomb (7) | Turn counter +0x3C[7] = 3; target at STATE_DATA +0x08, strength/rate tier at +0x0C |
| Field HQ (8) | Turn counter +0x3C[8] = tier + 3; target base at STATE_DATA +0x10 |
| Draft (9) | Immediate troop increase; no persistent STATE_DATA timer was found |

For item IDs 8/18/28, the native duration calculation yields 3/4/5 turns. Draft IDs 9/19/29 immediately add 10/15/20 troops. Speed-up, Battle, Offense, and Defense all add 600 + 300*tier to their state counter, capped at 1800. Hold adds 450 + 150*tier, capped at 900. Shield adds 900 + 300*tier, capped at 1800, to the selected BASE_DATA record's separate timer.

The generic TurnEndFunc() path decrements positive per-faction +0x3C counters except 7 and 8. Bomb and Field HQ counters decrement only at the active faction's turn boundary in turnEnd(). The native macro mapping is now recovered in [ITEM_MACRO_EXPANSION_NOTES.md](ITEM_MACRO_EXPANSION_NOTES.md): Speed-up/Battle/Offense/Defense display 20/30/40 seconds, Hold 15/20/25, and Shield 30/40/50. These values match the native process-9 counter additions at 30 updates per displayed second. This proves the nominal display scale, not a guaranteed wall-clock cadence if process-9 updates pause or frame pacing changes. See MAP_RECORD_NOTES.md section STATE_DATA +0x3C for storage/consumer details.


## Native Bomb state fields and turn sequence

The original help text says Bomb detonates three turns later and reduces enemy troops to a dynamic [rate]. The native state supporting this effect is:

- STATE_DATA +0x08: selected Bomb target BASE_DATA index.
- STATE_DATA +0x0C: variant selector itemID / 10 (0=Bomb, 1=BombA, 2=BombS).
- STATE_DATA +0x3C[7]: countdown 3, then -1 while detonation resolution is pending, then 0 when resolution finishes.

turnEnd() decrements the countdown only on the owning faction's turn; at expiry it collects the target position and starts BombAnimation. updateBombItem(), called from Game::update(), performs the troop/army resolution and clears the target. 
The [rate] placeholder is resolved by Object::Item::getMacro() and getAfter(), then inserted by replaceMacro(). For the ASCII replacement branch used by the supplied English localization, item IDs 7/17/27 display 1/2, 1/4, and 1 respectively. These are the remaining troop amounts described by the help text, not the percentage removed. BombS therefore displays the literal target value 1.

The native update routine uses an integer removal amount. For a nonnegative input n it removes floor(n/2) for Bomb, floor(3n/4) for BombA, and n for BombS. The single-pool remainders would be ceil(n/2), ceil(n/4), and zero before guards. The source n is target BASE_DATA soldier slot 0, with the current ARMY_DATA soldier value added only for active state 0 on a Sally base. updateBombItem() then applies the shared removal through the five soldier slots, synchronizes army/cache values, and uses an owner-slot clamp to at most n-1. Thus the user-facing fractions are the intended effect descriptions, but the exact integer result for every troop slot is not equivalent to independently multiplying each slot by the displayed fraction. ARMv7 addresses and ordering details are in MAP_RECORD_NOTES.md, section STATE_DATA +0x08 / +0x0C.


## Native faction-state fields used for general identity and AI item selection

The native state model supplements the user-facing strings with these additional meanings:

- STATE_DATA +0x14 is the faction general/character ID. Story initialization sources it from StoryStageData::getGeneral(stage,state); Game::getGeneral(state) returns it for runtime/UI lookups.
- STATE_DATA +0x18 is the computer player's selected inventory slot (0–4), not the item ID. GetItemIndex() honors this override or finds a slot by item category.
- STATE_DATA +0x1C is the selected BASE_DATA target for an AI item-use attempt. For Teleporter, this is the owned source base.
- STATE_DATA +0x20 is the separate destination BASE_DATA index for the AI Teleporter attempt. IsTeleport(state, source, destination) validates that destination as friendly or neutral and not under attack.

This is AI/runtime selection state, not four more item-duration counters. ARMv7 addresses, lifecycles, and reset cautions are documented in MAP_RECORD_NOTES.md, section STATE_DATA +0x14 / +0x18 / +0x1C / +0x20.


The 30:1 nominal timer conversion is corroborated by the application startup code, not just inferred from the macro and effect-table numbers: `EAGLView::setAnimationInterval(1/30)` is called before starting its repeating NSTimer. See [EAGLVIEW_UPDATE_CADENCE_NOTES.md](EAGLVIEW_UPDATE_CADENCE_NOTES.md). This remains a configured cadence rather than a guarantee that every timer callback arrives on time.

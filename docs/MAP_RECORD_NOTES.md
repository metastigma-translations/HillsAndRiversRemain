# First map DAT record — native read-path findings

Status: the outer indexed-container format is known. The first map record is partially decoded from the ARMv7 reader: its format marker, directly consumed header bytes, SetRegulation control bits, conditional 33-row scan, and 100-entry BASE_DATA initialization are documented. Native gameplay consumers now prove the empty-slot sentinel, base-type index, owner-state index, five-slot faction/neutral soldier-count array, five-slot dispatch and pending-send arrays, four directional outgoing-army reservation masks, bombard transient/target state at +0x24/+0x28, per-base Shield duration/combat gate at +0x30, neutral count, and hit-test rectangle. Other BASE_DATA fields remain unresolved.

See [ARMY_DATA_NOTES.md](ARMY_DATA_NOTES.md) for the 30-record ARMY_DATA layout and the send → movement → arrival/relay lifecycle.

## Binary read path

The ARMv7 executable contains these routines:

| Method | Address | Confirmed behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads two big-endian bytes |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads four big-endian bytes |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Selects a byte range from the indexed data buffer |
| MapData::readPackData(int) const | 0x6beec | Chooses the map-data resource and calls ReadBuffPackData |
| MapData::SetRegulation(std::string const&) | 0x6b994 | Reads the record's regulation/control header and updates internal arrays/flags |
| MapData::LoadMapData(bool) | 0x6c1e4 | Consumes the selected map record |

The ARMv7 instructions in GetBuffTo2Byte and GetBuffTo4Byte explicitly combine the first byte as the most significant byte. The format is big-endian.

For the mode-0 path used by MapData::readPackData, ReadBuffPackData:
1. Reads a u16 value from source offset 0.
2. Computes a source byte offset as 2 * (selector + 1).
3. Reads a u32 start offset at that byte offset.
4. Reads a u32 end offset four bytes later.
5. Copies exactly end - start bytes from the source buffer into the output string.

For selector 1, this yields the first payload section:
- map.dat: [0x3C, 0x1699)
- trial_map.dat: [0x38, 0x16DC)

This confirms the first section's byte range against the offsets in the outer header. The selector is taken from a MapData member at offset +4; its full relationship to stage identifiers has not yet been named.

## Outer indexed-container header clarification

| Offset | Width | Field |
|---|---:|---|
| 0x00 | u16 BE | version |
| 0x02 | u16 BE | section_count |
| 0x04 | u32 BE | first section start (also the header size) |
| 0x08 onward | section_count × u32 BE | exclusive end offset of each section |

The first section begins at the u32 stored at offset 4; the first exclusive end is the u32 at offset 8. The end-offset table has one entry per section, and the final one equals the file length. The complete header size is 8 + 4 * section_count.

## First section — bytes read by MapData::LoadMapData

The selected first section begins with byte 0x31, ASCII '1'. MapData::LoadMapData reads the first character and logs an error if it is not '1'. It then passes the full section string to MapData::SetRegulation.

The native code directly reads these section-relative offsets:

| Section offset | Native destination | Read signedness |
|---|---|---|
| 0 | format check for ASCII '1' | signed byte load |
| 1 and 2 | consumed by SetRegulation | signed byte loads |
| 15 | MapData + 0x30 | unsigned byte load |
| 25 | STATE_DATA[0] + 0x04 | signed byte load |
| 26 | STATE_DATA[1] + 0x04 | signed byte load |
| 27 | STATE_DATA[2] + 0x04 | signed byte load |
| 28 | STATE_DATA[3] + 0x04 | signed byte load |
| 29 | MapData + 0x28 | signed byte load |
| 30 | MapData + 0x2C | signed byte load |

These are address-level facts from MapData::LoadMapData at 0x6c1e4. The semantic names of those fields have not yet been established. Keep their signedness and raw byte values; do not relabel them as army counts, dimensions, or map flags without further evidence.

## SetRegulation — confirmed control behavior

MapData::SetRegulation (ARMv7 0x6b994) interprets the first few bytes and updates internal state. The following behaviors are visible directly in its instructions; labels such as "regulation count" below describe mechanics, not the game's final semantics.

1. It selects a 12-byte row in a compiled-in table using the MapData word at +0x5064. The row's third u32 (row offset +8) is copied to MapData +0x18 as a default count-like value.
2. If the byte at MapData +0x5068 is nonzero, that value is overridden with 4.
3. If the input string is nonempty and its signed byte at section offset 1 is not -1, that byte is treated as unsigned and the count-like value becomes byte[1] + 2.
4. It resets the count at MapData +0x506C, then fills an int[12] at MapData +0x5070 with consecutive values beginning at 7, for the current count-like value.
5. It compares two signed 32-bit values per selected compiled-in table row against this list. The code can replace a generated value of the form value+7 with the table value, or append the table value. The exact gameplay meaning of these table entries is not established yet.

The unsigned byte at section offset 11 is stored as a control bitfield at MapData +0x50A0:

| Bit | Native behavior |
|---|---|
| 0x01 | Clears MapData byte +0x10, which disables the later optional scan branch |
| 0x02 | Copies section bytes 3, 4, 5, and 6 as unsigned bytes into STATE_DATA[0..3] field +0x14 |
| 0x04 | Overrides `STATE_DATA[0..3] +0x00` (`teamIndex`) from unsigned section bytes 7, 8, 9, and 10 |
| 0x08 | Set when section byte[1] is not -1; the code builds a low-N-bit mask at MapData +0x0C, where N is the count-like value at +0x18 |
| 0x10 | Set when section byte[2] is not -1 |

The bitfield and destination offsets are proven by the stores and bit tests. Flags 0x02 and 0x04 seed the general identity at STATE_DATA +0x14 and the team assignment at STATE_DATA +0x00, respectively. The gameplay meaning of the other SetRegulation flags and MapData bytes remains open.

## Optional scan area beginning at section offset 31

MapData::LoadMapData checks the object's byte at +0x10. If it is zero, this branch is skipped. When nonzero, the native scan traverses the fixed region from section offset 31 up to (but not including) 0x589.

The geometry is exact:

- 0x589 - 31 = 1,386 bytes
- 1,386 = 33 × 42 bytes
- the scan performs 33 iterations, advancing the row base by 42 bytes each time
- in each 42-byte row, it checks two 14-byte slot starts: row offset +0 and +14
- the third 14-byte span at row offset +28 is not read by this particular scan loop; it may be consumed elsewhere

For each of the two inspected slots:
1. Read the signed byte at slot offset +1. It must equal -1 (raw byte 0xFF).
2. Read the unsigned value byte at slot offset +0. Reject it if it is 0xFF or 0x03.
3. If accepted, append the slot's native index to the int[100] list whose count is at MapData +0x440.
4. If the value byte is nonzero, also append that index to a second int[100] list whose count is at MapData +0x5D0.

The index sequence is not contiguous: for row r, the two inspected indices are 3*r and 3*r+1. The index 3*r+2 corresponds to the third 14-byte span, which this scan loop does not inspect.

This is a byte-accurate description of the branch predicates and writes. It does not establish that these values are cities, bases, terrain, or map coordinates. The inspector reports the values and candidate index lists conditionally; it cannot know whether a particular MapData instance entered the optional branch.

## Conditional scan results in the supplied files

Applying exactly the native slot predicates to each first section:

| File | Primary-list candidate indices | Nonzero-list candidate indices |
|---|---|---|
| map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | none |
| trial_map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | 3, 21 |
| tgs2009_map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | none |
| freemap.dat | 0, 3, 4, 10, 12, 13, 21, 24, 31, 33, 34, 42, 43 | none |

These are the lists the branch would build if MapData +0x10 enabled the scan. They are not yet named game objects.


## BASE_DATA — 100 fixed 14-byte records

After the optional scan, MapData::LoadMapData initializes exactly 100 BASE_DATA entries from the same section-relative data area.

- Input record area: [0x1F, 0x597), i.e. 31 + 100 × 14 = 1,431 bytes.
- Input record size: 14 bytes.
- Record i begins at section offset 31 + 14*i.
- Record 99 begins at 0x589 and ends at 0x597.
- This explains the scan's end at 0x589: the optional scan covers the first 99 record positions in a 3-slot row arrangement, while the subsequent initializer consumes all 100 records linearly.
- Two bytes at offsets 0x597 and 0x598 are read by a later path, but their meaning has not yet been recovered.

The in-memory array is a 100-element boost::array<BASE_DATA,100>. The native operator[] computes a 0xB4 (180-byte) stride per BASE_DATA object. The file record is only 14 bytes; the loader expands its values into a larger in-memory structure.

### Input-byte to BASE_DATA field mapping

All input offsets below are relative to the beginning of each 14-byte record.

| Record byte | Input type | BASE_DATA byte offset | Native operation |
|---|---|---:|---|
| 0 | s8 | 0x00 | base_type_index; -1 marks an empty BASE_DATA slot, otherwise indexes one of eight base-type counters |
| 1 | s8 | 0x04 | owner_state_index; 0..3 select one of four STATE_DATA records, -1 denotes a neutral base |
| 2 | u8 | 0x18 | Neutral-owner soldier count (soldier slot 4) |
| 3 | s8 | 0x34 | Neighbor BASE_DATA index for direction slot 0; -1 means no link |
| 4 | s8 | 0x38 | Neighbor BASE_DATA index for direction slot 1; -1 means no link |
| 5 | s8 | 0x3C | Neighbor BASE_DATA index for direction slot 2; -1 means no link |
| 6 | s8 | 0x40 | Neighbor BASE_DATA index for direction slot 3; -1 means no link |
| 7 | u8 | 0x44, 0x48, 0x4C, 0x50 | Four 2-bit passability rules, direction slots 0..3, most-significant pair first |
| 8 | s8 | 0x64 | Item-drop reward code 0; signed value preserved |
| 9 | u8 | 0x70 | Item-drop threshold 0 |
| 10 | s8 | 0x68 | Item-drop reward code 1; signed value preserved |
| 11 | u8 | 0x74 | Item-drop threshold 1 |
| 12 | s8 | 0x6C | Item-drop reward code 2; signed value preserved |
| 13 | u8 | 0x78 | Item-drop threshold 2 |

The 2-bit fields derived from record byte 7 are:
- bits 7..6 -> BASE_DATA +0x44, passability rule for direction slot 0
- bits 5..4 -> BASE_DATA +0x48, passability rule for direction slot 1
- bits 3..2 -> BASE_DATA +0x4C, passability rule for direction slot 2
- bits 1..0 -> BASE_DATA +0x50, passability rule for direction slot 3

Bytes 3–6 are neighbor BASE_DATA indices; byte 7 contains their four per-direction passability rules. Bytes 8–13 form three signed reward-code / unsigned threshold pairs used by ItemDrop(). The state-data recipient used by ItemDrop() is a separate in-memory field at BASE_DATA +0x1C; its source/initialization is not part of these 14 input bytes and is not assumed to equal owner_state_index.


### Four directional neighbor-base links

The signed input bytes 3–6 are copied into four 32-bit BASE_DATA fields at +0x34, +0x38, +0x3C, and +0x40. Each field stores a target BASE_DATA index; -1 means no link.

| Direction argument / slot | BASE_DATA offset | Meaning established by the native API |
|---:|---:|---|
| 0 | +0x34 | Neighbor link slot 0 |
| 1 | +0x38 | Neighbor link slot 1 |
| 2 | +0x3C | Neighbor link slot 2 |
| 3 | +0x40 | Neighbor link slot 3 |

The native code consistently uses numeric direction arguments 0..3. I am keeping those numeric identifiers rather than assigning compass names:

- `Scene::Game::IsPassable(int baseIndex, int ownerState, int direction) const` (ARMv7 0x11124) computes the link field as `BASE_DATA + 0x34 + direction*4`.
- `Scene::Game::GetBasePath(int,int,int)` (0x11c58) tries direction arguments 0, 1, 2, and 3 and follows the matching slot when IsPassable returns true.
- `Scene::Game::GetChain(int baseIndex, int targetBaseIndex) const` (0x10d14) compares the target index against the four link fields in order. It returns 0, 1, 2, or 3 for the matching slot only if the target BASE_DATA record is occupied; otherwise it returns -1.
- Army creation/carry/movement callers use that return value as the chain-direction slot and preserve the referenced target base index in ARMY_DATA.

The 10×10 matrix mapping is used to derive hit-test layout coordinates. The observed neighbor index differences often resemble row/column movement, but there are also diagonal-looking and multi-cell differences. The binary evidence does not require us to rename direction slots to up/down/left/right, so the portable model should preserve the original numeric slot values.

### Actual neighbor-link validation

Every occupied BASE_DATA record in the four supplied indexed files has four signed link slots. Across each file:

- 20 occupied base records.
- 54 non-sentinel neighbor links.
- 0 out-of-range target indices.
- 0 links to empty BASE_DATA records.

The direction-slot counts and index-delta distribution are identical in all four files:

| Direction slot | Observed target-index differences |
|---:|---|
| 0 | -10: 13 links; -20: 1 |
| 1 | +10: 13; +20: 1; +11: 1; +9: 1 |
| 2 | -1: 10; -2: 1; -11: 1 |
| 3 | +1: 10; +2: 1; -9: 1 |

The link data should be represented as references to other base indices, not collapsed to a boolean or assumed one-cell movement. Game pathfinding and passability remain responsible for determining whether a particular link can be used in a given state.

### Directional passability rules

`Scene::Game::IsPassable(int,int,int) const` at ARMv7 0x11124 reads the two-bit value for the requested direction from BASE_DATA +0x44 + direction*4:

| Rule value | Native behavior |
|---:|---|
| 0 | Passable, provided the neighbor link exists and its target BASE_DATA entry is occupied |
| 1 | Passable only when STATE_DATA[ownerState]'s eight-element counter at index 3 is greater than zero |
| 2 | Not passable |
| 3 | Not passable |

This is an exact description of the current function. It does not identify what the STATE_DATA counter at index 3 represents in gameplay terms. All 80 directional rule values in each of the four supplied map files are 0, so rules 1–3 are confirmed from code but are not exercised by these sample map records.

### BASE_DATA +0x54..+0x60 — four directional outgoing-army reservation masks

This contiguous 16-byte range is four independent 32-bit bitfields, one for each of the four numeric direction slots already used by the neighbor links at +0x34..+0x40 and passability rules at +0x44..+0x50.

| Field offset | Direction slot | Confirmed role |
|---:|---:|---|
| +0x54 | 0 | Outgoing-army reservation mask for direction 0 |
| +0x58 | 1 | Outgoing-army reservation mask for direction 1 |
| +0x5C | 2 | Outgoing-army reservation mask for direction 2 |
| +0x60 | 3 | Outgoing-army reservation mask for direction 3 |

Each mask uses bit `1 << stateIndex`. A set bit means an army belonging to that STATE_DATA owner currently has a route segment reserved on this BASE_DATA record's corresponding outgoing direction. It is not a soldier count, a neighbor link, or a passability rule. Preserve the four masks separately and retain the original numeric direction identifiers; do not rename them to compass directions.

#### Initialization

`MapData::LoadMapData(bool)` explicitly writes zero to all four words for each BASE_DATA record after loading its neighbor/passability fields:

| Field | ARMv6 | ARMv7 |
|---|---:|---:|
| +0x54 = 0 | 0x6E440 | 0x6CC7C |
| +0x58 = 0 | 0x6E480 | 0x6CCBC |
| +0x5C = 0 | 0x6E4C0 | 0x6CCFC |
| +0x60 = 0 | 0x6E500 | 0x6CD3C |

The 14-byte map input record does not populate these fields. They are runtime route-state, initialized empty when a map is loaded.

#### Set and clear lifecycle

`Scene::Game::SetArmyMove(int armyIndex, int direction, bool reserve)` is the positive writer. On the `reserve == true` path it:

1. Reads the army's current/source BASE_DATA index from `ARMY_DATA+0x0C`.
2. Validates the selected numeric direction against that base's neighbor link at `BASE_DATA+0x34+4*direction`.
3. Stores the direction in `ARMY_DATA+0x10` and the linked next BASE_DATA index in `ARMY_DATA+0x14`.
4. Reads the army owner's STATE_DATA index from `ARMY_DATA+0x00`, sets bit `1 << ownerState` in `BASE_DATA+0x54+4*direction`, and continues the send/event update.

The actual set sequence is ARMv7 0x22E04–0x22E18 and ARMv6 0x23C08–0x23C1C. The boolean gate is significant: the mask bit is only set on the true/reserving path.

`Scene::Game::ArmyArrival(int armyIndex)` clears the same owner bit from the same source-base/direction mask when that army completes its current route segment. It can then advance the army's current base and call SetArmyMove() again for the next segment, which reserves the next outgoing direction. Relevant bit-clear sequences are ARMv7 0x2C9AC–0x2C9B4 and 0x2CB4C–0x2CB54; ARMv6 0x2D924–0x2D92C and 0x2DAC4–0x2DACC.

`Scene::Game::ArmyCarry(int,int,int,int,int,int)` has additional cleanup branches that zero the affected direction-mask word while reconciling carried/merged armies: ARMv7 0x2CCD4 and 0x2CDE8; ARMv6 0x2DC4C and 0x2DD60. These are whole-word clears of the selected direction field, not per-owner bit clears.

#### Readers and behavioral effect

- `Scene::Game::IsTroops(int,int,int,int) const` checks the mask at `BASE_DATA+0x54+4*direction` and tests the bit for the requested state index while walking passable directional neighbors. `Scene::Game::troop(int)` uses this predicate before allowing the active player's gauge/send path.
- The computer route-selection routines also test the per-direction masks before selecting or continuing a route. The ARMv7 ComputerRetreat / ComputerSendArmy / ComputerInroad code reads these fields using the candidate direction, so the AI observes the same reservation state as the player-facing troop predicate.
- Because SetArmyMove reserves the source base's selected outgoing slot, two candidate routes can be distinguished even when they share the same base but use different direction indices. The masks express route occupancy per owner and direction; they do not encode army size or arrival time.

#### Suspend persistence and architecture comparison

The outer suspend projection preserves BASE_DATA +0x54..+0x60 as four words in each of 100 rows. The live 100 × 0xB4 BASE_DATA block is first copied to a stack staging buffer, but the payload contains a selected 35-word-per-row projection (see `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6), not a raw 0xB4-byte copy. The separate ordinary StorySlot save path does not store these fields.

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `MapData::LoadMapData(bool)` | 0x6D9B0 | 0x6C1E4 |
| `IsTroops(int,int,int,int) const` | 0x11BE4 | 0x11200 |
| `SetArmyMove(int,int,bool)` | 0x23AF8 | 0x22CF4 |
| `ArmyArrival(int)` | 0x2D8AC | 0x2C934 |
| `ArmyCarry(int,int,int,int,int,int)` | 0x2DB08 | 0x2CB90 |

The direction selection, owner-bit arithmetic, and set/clear lifecycle agree in ARMv6 and ARMv7.




### BASE_DATA +0x2C — confirmed runtime flags

The BASE_DATA constructor (`BASE_DATA::BASE_DATA()`, ARMv7 0x6B658) initializes the 32-bit field at +0x2C to zero, and MapData::LoadMapData() also resets it to zero for every loaded record. Two individual bits have confirmed independent meanings (0x01 and 0x02). A separate `Scene::Game::singleTapEnd()` path writes the entire word as -1 after setting up an army from a base; that full-word write is documented below and is not evidence for a third independently interpreted flag.

| Bit | Writer | Reader / effect |
|---:|---|---|
| 0x01 | `Scene::Game::ItemDrop(int)` at 0x156E4 | One-shot ItemDrop guard. If already set, ItemDrop returns; after a reward option is selected, it sets bit 0 before writing the reward to STATE_DATA. |
| 0x02 | `Script::forbiddenScript(std::string const&)` at 0x6E4B0 (opcode 13) | Excludes the marked base from the computer player's candidate inroad/path selection; see below. |
| Whole-word write | `Scene::Game::singleTapEnd(CGPoint const&)` at ARMv7 0x303AC / ARMv6 0x31374 | Writes `0xFFFFFFFF` to the field after creating an army and debiting the source base's soldier count. This sets the two known bits as well as all other bits, whose meanings remain unknown. |

#### Bit 0x02 — AI route-candidate exclusion

The confirmed reader is `Scene::Game::ComputerInroad(int,int&)` at ARMv7 0x23BD0.

- `Scene::Game::ComputerFunc(int)` at 0x2545C calls ComputerInroad before ComputerSendArmy and ComputerRetreat.
- `Scene::Game::updateComputer()` at 0x254F4 drives ComputerFunc as part of the computer-turn update.
- ComputerInroad considers the four neighbor slots of a candidate base. It first calls `IsPassable(sourceBase, ownerState, direction)`; only if that succeeds does it resolve the neighbor BASE_DATA record.
- For each of the four directional candidates, it loads the target record's +0x2C field and tests bit 0x02. If the bit is set, that candidate is skipped before the following ownership / strength / troop evaluation.
- The check appears once for each direction slot (0..3) in ComputerInroad at ARMv7 0x23D38, 0x23F2C, 0x2469C, and 0x24798.

Therefore opcode 13 does not disable the link itself and does not change `IsPassable()`. It marks a destination base so that the computer player's inroad selection ignores it. The link can remain present and passable for other game paths; this flag is an additional AI-only candidate filter in the traced code.

The same word at +0x2C also stores ItemDrop's independent bit 0x01. Preserve it as a 32-bit bitfield, not as a single boolean.

The script writer's boolean is read from the signed byte at command-record offset +1, while the signed BASE_DATA index is read from command-record offset +2. A nonzero boolean sets only bit 0x02 with ORR; zero clears only bit 0x02 with BIC. Both branches preserve bit 0x01 and every other bit. The matching ARMv6 implementation is at 0x6FCA8 (field load 0x6FCD4/0x6FCD8, ORR 0x6FCDC, BIC 0x6FCE0, store 0x6FCE4); ARMv7 is at 0x6E4B0 (field load 0x6E4DC/0x6E4E0, ORR 0x6E4E4, BIC 0x6E4E8, store 0x6E4EC).

#### Whole-word assignment in singleTapEnd()

There is one additional BASE_DATA writer which does not manipulate an individual flag. In a branch of `Scene::Game::singleTapEnd(CGPoint const&)`, the code:
1. allocates/initializes an `ARMY_DATA` record for the active state;
2. resolves the selected source BASE_DATA record;
3. subtracts the army's `ARMY_DATA+0x08` quantity from that state's soldier slot in the base;
4. writes -1 to the base's +0x1C and +0x28 words;
5. writes -1 (`0xFFFFFFFF`) to BASE_DATA +0x2C;
6. writes zero to BASE_DATA +0x30;
7. then calls `SetArmyAnim()` and `EventCheck()`.

Pointer provenance is explicit: immediately before the +0x1C/+0x28/+0x2C/+0x30 stores, the function calls `boost::array<BASE_DATA,100>::operator[]` and keeps the returned BASE_DATA pointer in r0. The army record is a separate pointer held in r12. ARMv7 instructions 0x30320–0x303C4; ARMv6 0x31320–0x3138C. The exact full-word flag stores are ARMv7 0x303AC and ARMv6 0x31374.

This is a write of -1 to the entire flags word, not a new mask test or a third flag with an identified meaning. At that point bits 0x01 and 0x02 are both set, and all other bits become 1 as well. No reader assigning a separate meaning to any of those other bits has been found.

#### Exhaustive direct-field access classification

The direct ARM disassembly references to `[BASE_DATA*, #0x2C]` in both slices resolve to:
- construction / map-load initialization;
- ItemDrop's bit-0 test and bit-0 set;
- ComputerInroad's repeated bit-1 tests for its directional candidates;
- Script::forbiddenScript's bit-1 set/clear;
- the singleTapEnd full-word -1 assignment;
- raw BASE_DATA snapshot/restore during suspendLoad.

Other instructions that happen to address offset +0x2C belong to different pointer types or objects, including ARMY_DATA, STATE_DATA/inventory, MapData itself, graphics/animation structures, UI objects, and unrelated containers. They are not additional BASE_DATA flag consumers.

BASE_DATA +0x2C is included as one raw word in the 35-word-per-row outer suspend projection. The preceding 0x4650-byte full-array memcpy is only a stack staging copy; it does not mean every word of each 0xB4-byte row is present in the payload. Do not infer ordinary StorySlot persistence from this suspend projection. Keep +0x2C as a 32-bit bitfield in the portable model; preserve the full-word -1 assignment exactly, and do not normalize it to a boolean or replace it with a write to only bits 0/1.



### 10 × 10 matrix index and hit-test geometry

MapData::indexToMatrix (ARMv7 0x6b7fc) converts BASE_DATA array index i as:

- matrix_x = i % 10
- matrix_y = i // 10

The loader stores these values at BASE_DATA offsets +0x7C and +0x80. It derives hit-test origin coordinates:
- hit_test_origin_x = 160 * matrix_x + 240, stored at +0x84
- hit_test_origin_y = 144 * matrix_y + 160, stored at +0x88

The two origins are consumed by BASE_DATA::contain(CGPoint const&) (ARMv7 0x6b45c). For a nonempty base, that method constructs a CGRect at (+0x84, +0x88) with width 128 and height 128 and calls CGRectContainsPoint. Scene::Game::getBaseIndex(CGPoint const&) (0x19938) iterates the 100 BASE_DATA entries and uses contain() to identify the record under a point. Thus these floats are confirmed hit-test rectangle origins, not speculative world coordinates.

### Confirmed base-type and owner semantics from gameplay consumers

The first two record bytes now have stronger, consumer-backed names:

- Record byte 0 is base_type_index. It is stored at BASE_DATA +0 and used as an index into the 8-element base-type counter array in a STATE_DATA record. The valid range is therefore 0..7; -1 is the empty-slot sentinel.
- Record byte 1 is owner_state_index. It is stored at BASE_DATA +4 and selects one of four STATE_DATA records (0..3). The value -1 means the base is neutral and has no STATE_DATA owner link.

Relevant native consumers:

| Method | ARMv7 address | Confirmed behavior |
|---|---:|---|
| Scene::Game::isEmptyBase(int) const | 0x1024c | Returns true exactly when BASE_DATA +0 equals -1 |
| Scene::Game::isBaseUser(int,int) const | 0x10270 | Compares BASE_DATA +4 with the requested owner/user index |
| Scene::Game::GetBaseTotal() const | 0x10b3c | Counts all 100 records whose base_type_index is not -1 |
| Scene::Game::GetBaseNum(int) const | 0x1363c | Sums all eight base-type counters in STATE_DATA[state] |
| Scene::Game::getNeutralBaseCount() const | 0x1378c | Computes GetBaseTotal() minus GetBaseNum(0), (1), (2), and (3) |
| Scene::Game::GetBaseSoldier(int) const | 0x115d4 | Selects a soldier-count slot using owner_state_index; -1 selects slot 4 |
| BASE_DATA::contain(CGPoint const&) const | 0x6b45c | Rejects empty records and tests the 128×128 hit rectangle |

During loading, if owner_state_index is 0..3, the loader selects STATE_DATA[owner_state_index], indexes its eight-element counter array by base_type_index, and increments that counter. If owner_state_index is -1, this counting link is skipped; the record may still be a valid neutral base because base_type_index can be nonnegative.

GetBaseSoldier selects the slot at `BASE_DATA +0x08 + 4*owner_state_index` for owner_state_index 0..3. For owner_state_index == -1, it selects slot 4 instead. The record's input byte 2 is copied to BASE_DATA +0x18, which is exactly integer slot 4 in the five-element soldier-count array beginning at BASE_DATA +0x08. Therefore this byte supplies the neutral-owner soldier value read by GetBaseSoldier. The other four slots correspond to owner/state indices 0..3 and are initialized to zero, then updated by gameplay paths described below.

Scene::Game::getNeutralBaseCount() confirms the neutral interpretation independently: neutral bases are the total occupied BASE_DATA records left after subtracting the base counts for all four STATE_DATA entries.

### BASE_DATA +0x08..+0x18 — five soldier-count slots

The contiguous range `[BASE_DATA+0x08, BASE_DATA+0x1C)` contains five 32-bit integer slots, spaced four bytes apart. `BASE_DATA::BASE_DATA()` initializes this entire range to zero with a `std::fill<int*>` call whose begin pointer is `this+0x08` and end pointer is `this+0x1C`. This is a fixed five-slot array, not five unrelated flags or item fields.

| BASE_DATA offset | Array index | Selection / meaning |
|---:|---:|---|
| +0x08 | 0 | Soldier count for owner/state index 0 |
| +0x0C | 1 | Soldier count for owner/state index 1 |
| +0x10 | 2 | Soldier count for owner/state index 2 |
| +0x14 | 3 | Soldier count for owner/state index 3 |
| +0x18 | 4 | Neutral-owner soldier count when owner_state_index is -1; seeded from input record byte 2 |

The input record initializes only slot 4. Input byte 2 is unsigned and copied to `BASE_DATA+0x18`; the constructor leaves slots 0–3 at zero. Runtime code then addresses the array by integer index.

#### Readers

- `Scene::Game::GetBaseSoldier(int) const` loads `BASE_DATA+0x04` (owner_state_index). If it is -1, it uses index 4; otherwise it uses the owner value directly, then reads `BASE_DATA+0x08+4*index`. For the active state's Sally Base, the returned value additionally includes the associated army's `ARMY_DATA+0x08` count. Thus this getter is not always a raw slot read.
- `Scene::Game::GetBaseSolPow(int baseIndex, int stateIndex) const` calls GetBaseSoldier when the base owner matches the queried state. For a neutral base it reads slot 4; for another non-neutral owner it reads that owner's slot, then passes the count to GetSolPow. Union/team regulation can add further power contributions after this selection.

#### Writers and battle processing

See [BATTLE_RESOLUTION_NOTES.md](BATTLE_RESOLUTION_NOTES.md) for the full native-confirmed battle round: coalition power, integer chance, random rolls, casualties, capture, and Sally Base caveats.

| Method | Confirmed effect on the five slots |
|---|---|
| `Scene::Game::AddSoldier(int baseIndex, int stateIndex, int amount)` | Computes `+0x08+4*stateIndex` and updates that faction slot, including the native 999 cap / Sally Base adjustment path. An index of -1 returns without changing the neutral slot. |
| `Scene::Game::SetBattle(BASE_DATA&, int armyIndex)` | Takes the attacking army's owner index from `ARMY_DATA+0x00` and its force from `ARMY_DATA+0x08`, then writes that force into the corresponding target-base slot. It separately records the attacking state at `BASE_DATA+0x1C` and clears `BASE_DATA+0x20`. |
| `Scene::Game::ArmyArrival(int armyIndex)` | When an army reaches its target, adds `ARMY_DATA+0x08` to the target base's slot selected by the army's owner index. |
| `Scene::Game::DamageCalculate(int baseIndex)` | Reads all five slot values into a temporary five-int array, performs the battle calculation, then writes the resulting values back to the five BASE_DATA offsets. |
| `Script::setBaseSoldierScript(std::string const&)` | The script record supplies a base index and a BE16 amount. One command branch calls AddSoldier with the base's current owner. The other computes/replaces the count and directly stores it in the current owner's slot, or in +0x18 when the base owner is -1. |

`Scene::Game::SetBaseUser(int,int,int)` writes the owner field at `BASE_DATA+0x04`, but has no direct store to the five-slot counter range. Its Sally Base branch does call `SetBattle`, which can indirectly update the slot for the arriving army. A nearby store to offset +0x14 in that branch is not a BASE_DATA write: at that point the pointer returned by `boost::array<ARMY_DATA,30>::operator[]` is in the destination register, so the store is to `ARMY_DATA+0x14` (the army's target-base field).

One indexing edge case is visible in the native API: SetBaseUser validates owner values from -1 through 4, while GetBaseSoldier uses the owner value directly except for -1. Therefore a runtime owner value of 4 aliases physical slot 4; the supplied map-record convention remains 0..3 for factions and -1 for neutral bases. Do not model a sixth soldier slot.

#### Suspend persistence

`suspendSave(bool)` first calls `teleportArmyArrival()`, then copies the complete live BASE_DATA range (100 × 0xB4 = 0x4650 bytes) into a stack staging buffer. It subsequently serializes a selected **35-word projection per row**, not the complete raw 0xB4-byte records: +0x00, +0x04, +0x08[5], +0x8C[5], +0xA0[5], +0x1C..+0x30 (six words), +0x34[4], +0x44[4], and +0x54[4]. `suspendLoad()` restores exactly those destinations in the corresponding 100 rows. All five soldier slots, dispatch pool and pending-send arrays are included; other row words +0x64..+0x88 are not in this projection. The ARMv6/ARMv7 addresses and element indexes are recorded in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6.

#### ARMv6 / ARMv7 entry points

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `BASE_DATA::BASE_DATA()` (C2) | 0x6CE10 | 0x6B658 |
| `GetBaseSoldier(int) const` | 0x11FC8 | 0x115D4 |
| `GetBaseSolPow(int,int) const` | 0x19B04 | 0x18ED4 |
| `AddSoldier(int,int,int)` | 0x13E9C | 0x13454 |
| `SetBattle(BASE_DATA&,int)` | 0x2C168 | 0x2B240 |
| `ArmyArrival(int)` | 0x2D8AC | 0x2C934 |
| `DamageCalculate(int)` | 0x2EEA8 | 0x2DEFC |
| `SetBaseUser(int,int,int)` | 0x2DDA4 | 0x2CE2C |
| `Script::setBaseSoldierScript(std::string const&)` | 0x70BC8 | 0x6F3B4 |
| `suspendSave(bool)` | 0x2CAEC | 0x2BBAC |
| `suspendLoad()` | 0x39BB8 | 0x389E8 |

The slot arithmetic and the identified read/write paths agree in both executable slices.

### BASE_DATA +0x8C..+0xB0 — dispatch pool and pending send amount

The BASE_DATA constructor initializes two consecutive five-element `int` arrays to zero:

| Array | Element offsets | Native-confirmed role |
|---|---|---|
| Dispatch pool | `+0x8C, +0x90, +0x94, +0x98, +0x9C` | Per-state amount available to the troop-send flow |
| Pending send amount | `+0xA0, +0xA4, +0xA8, +0xAC, +0xB0` | Per-state amount currently selected for an army send / gauge operation |

The fill ranges are exact: `[this+0x8C, this+0xA0)` and `[this+0xA0, this+0xB4)`, each five 32-bit integers. Together they occupy the final 40 bytes of the 0xB4-byte BASE_DATA record. The 14-byte map input record does not populate either array; they start at zero and are maintained by gameplay.

The indices used by the normal send UI and army movement path are the faction/state indices 0..3. The fifth integer exists in each fixed-size array, in parallel with the fifth neutral soldier slot at +0x18; the inspected active-player gauge path does not establish a separate neutral troop-send UI. Keep the fifth words in the data model without inventing a user-facing neutral-send behavior.

#### Pending-gauge flow

- `Scene::Game::getUseSize(float) const` reads the active base's pending amount at `+0xA0+4*activeState` and its dispatch pool at `+0x8C+4*activeState`. It converts them to float values and derives the gauge's displayed size/ratio.
- `Scene::Game::longTapGauge()` reads both values for the active state, updates the pending amount at +0xA0, copies the selected amount into the active `ARMY_DATA+0x08`, and adjusts the corresponding base soldier slot at +0x08.
- `Scene::Game::touchGauge(CGPoint)` reads the dispatch pool at +0x8C. It clamps the selected amount to zero or above; when the base belongs to the active state, the maximum is pool minus one, so at least one soldier remains there. It writes the selection to +0xA0, writes `pool-selection` into the base's active soldier slot at +0x08+4*state, and writes the selected amount to `ARMY_DATA+0x08`.
- `Scene::Game::troop(int)` tests the active state's +0xA0 value. A positive selection enters the send path and calls `SetArmyMove(..., true)`.

Thus +0xA0 is not the base's standing soldier count. It is the pending quantity selected for dispatch, and the touch-gauge path partitions the pool between the remaining garrison and the associated army record.

#### Commit, cancellation, arrivals, and battle updates

| Method | Confirmed effect |
|---|---|
| `Scene::Game::SetArmyMove(int,int,bool)` | On the `true` commit path, subtracts the army's `ARMY_DATA+0x08` quantity from the matching +0x8C dispatch-pool element and clears the matching +0xA0 pending selection. The `false` path is not described as this same commit. |
| `Scene::Game::cancelArmy()` | Restores the selected base's active soldier slot at +0x08 from its +0x8C pool value, clears the active +0xA0 selection, then calls `ArmyInit()` for the pending army. |
| `Scene::Game::AddSoldier(int,int,int)` | Updates the dispatch pool by the same delta applied to the faction's ordinary soldier slot: new pool = old pool + new soldier count - old soldier count. This keeps additions/removals made through this API reflected in the sendable amount. |
| `Scene::Game::ArmyArrival(int)` | When an arriving army is merged at its destination, adds its `ARMY_DATA+0x08` quantity to both the matching BASE_DATA soldier slot and the corresponding +0x8C pool element. |
| `Scene::Game::SetBattle(BASE_DATA&,int)` | Assigns the arriving army's quantity to its attacker-state soldier slot and subtracts that quantity from the same +0x8C pool element while the army is committed to battle. |
| `Scene::Game::DamageCalculate(int)` | Applies battle losses to the ordinary soldier slot and adjusts the matching +0x8C pool by the same loss. Its Sally Base resolution path also reads +0xA0; in the branch that converts the pending amount into the surviving base garrison, it writes the amount into the soldier slot, synchronizes +0x8C, clears +0xA0, and reinitializes the army. |
| `Scene::Game::updateBombItem()` | When the Bomb effect reduces a target's soldier values, it applies the corresponding reduction to +0x8C as well as the ordinary +0x08 soldier slot, preserving the send-pool relationship. |

These transitions explain why +0x8C can move independently of the current visible garrison during an army's travel or battle: it tracks the troop amount still available to the send operation, while troops already committed to an army/battle are not freely selectable a second time. This is a behavioral description of the observed paths, not a claim that every possible BASE_DATA writer has been exhaustively enumerated.

#### Suspend persistence and ARM slice comparison

The suspend path stages 100 × 0xB4-byte BASE_DATA rows, then serializes a selected 35-word projection per row. Both five-element arrays at +0x8C (dispatch pool) and +0xA0 (pending-send) are included in that projection, as are the other explicitly listed fields. The ten words +0x64..+0x88 are not part of this serialized projection. See `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6.

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `BASE_DATA::BASE_DATA()` (C2) | 0x6CE10 | 0x6B658 |
| `getUseSize(float) const` | 0x12084 | 0x11688 |
| `longTapGauge()` | 0x12184 | 0x11778 |
| `AddSoldier(int,int,int)` | 0x13E9C | 0x13454 |
| `cancelArmy()` | 0x19114 | 0x1850C |
| `touchGauge(CGPoint)` | 0x21450 | 0x2070C |
| `SetArmyMove(int,int,bool)` | 0x23AF8 | 0x22CF4 |
| `troop(int)` | 0x23C84 | 0x22E80 |
| `updateBombItem()` | 0x16A48 | 0x15F28 |
| `SetBattle(BASE_DATA&,int)` | 0x2C168 | 0x2B240 |
| `ArmyArrival(int)` | 0x2D8AC | 0x2C934 |
| `DamageCalculate(int)` | 0x2EEA8 | 0x2DEFC |

The field arithmetic and primary gauge/send/battle transitions agree in ARMv6 and ARMv7.

### ItemDrop — three reward-code / threshold options

`Scene::Game::ItemDrop(int)` is at ARMv7 address 0x156e4. The three pairs at BASE_DATA offsets +0x64/+0x70, +0x68/+0x74, and +0x6C/+0x78 feed this routine.

1. If bit 0 is already set in BASE_DATA +0x2C, ItemDrop returns; this is a one-shot guard for that base record.
2. It checks option 0, then option 1, then option 2. Each threshold is compared with a fresh `Common::Random(255)` result.
3. `Common::Random(int)` at 0x3ec68 returns `(mt19937() >> 4) % bound`, so for bound 255 the result is in 0..254.
4. A candidate is selected only when its unsigned threshold is strictly greater than the random result. The first passing option wins; later options are not checked after a success. Threshold 0 never passes; threshold 255 always passes for this generator.
5. The selected signed reward code is read from BASE_DATA +0x64 + 4*option.
6. ItemDrop uses the separate 32-bit field BASE_DATA +0x1C to select a STATE_DATA record. It searches that state's five-integer inventory at STATE_DATA +0x28 for the first -1 empty slot and writes the selected reward code there. If all five slots are occupied, no inventory slot is available.

### Runtime meaning of BASE_DATA +0x1C — active attacking state

The earlier interpretation of this field as an unexplained item-recipient index is superseded by the full native dataflow. **BASE_DATA +0x1C is a transient signed state-owner index for the side currently attacking/assaulting this base**. It is not the base's persistent owner (+0x04) and is not an independent inventory-owner setting. ItemDrop() reuses this attack-state index as the reward recipient when the attack captures the base.

Evidence and lifecycle:

| Operation | ARMv7 | ARMv6 | Confirmed effect |
|---|---:|---:|---|
| BASE_DATA::BASE_DATA() | 0x6B658, store at 0x6B6BC | 0x6CE10, store at 0x6CE70 | Initializes +0x1C to -1 |
| MapData::LoadMapData() | store at 0x6CBEC | store at 0x6E3B0 | Initializes each loaded base's +0x1C to -1; it is not populated by the 14-byte source record |
| Scene::Game::SetBattle(BASE_DATA&, int) | 0x2B240, store at 0x2B338 | 0x2C168, store at 0x2C260 | Reads the selected ARMY_DATA record's first word (its state/owner index) and writes it to base +0x1C |
| Scene::Game::ArmyArrival(int) | 0x2C934, read at 0x2C978 | 0x2D8AC, read at 0x2D8F0 | Checks an existing attacking-state index when another army arrives at the base; the existing value participates in the same-side/allied-battle decision |
| Scene::Game::GetBaseSolPow(int,int) const | 0x18ED4 | 0x19B04 | Reads +0x1C as the attacking state, adds that state's army strength and union contributions, and applies that strength opposite the base owner's strength in the requested-state power calculation |
| Scene::Game::DamageCalculate(int) | 0x2DEFC | 0x2EEA8 | Uses the stored attacking state during combat resolution; on capture it calls ItemDrop, passes this state to EventCheck, clears +0x1C, then passes the same state to SetBaseUser(baseIndex, state) to transfer ownership |
| Scene::Game::BetrayFunc(int,int) | 0x2B4C8, clear at 0x2B640 | 0x2C3F4, clear at 0x2C568 | Clears +0x1C to -1 in its betrayal/attack-cleanup branch |
| Script::setBaseUserScript (opcode 11) | clear at 0x6F280 | clear at 0x70A8C | Clears +0x1C to -1 while changing a base's ownership |

The exact native dataflow is visible at instruction level.

**SetBattle and army field:** Scene::Game::SetBattle(BASE_DATA&, int) receives an army index as its second explicit argument. It indexes the boost::array<ARMY_DATA,30> at Game +0x9D50, then loads the first 32-bit word of that ARMY_DATA record and stores it into base +0x1C:
- ARMv7: array indexing at 0x2B264; load ARMY_DATA[0] at 0x2B334; store at 0x2B338.
- ARMv6: array indexing at 0x2C190; load ARMY_DATA[0] at 0x2C25C; store at 0x2C260.

**ItemDrop recipient:** Scene::Game::ItemDrop(int) reads base +0x1C and passes it unchanged as the index to boost::array<STATE_DATA,4>::operator[]. It then scans the five inventory entries beginning at STATE_DATA +0x28 and writes the selected reward code into the first -1 slot:
- ARMv7: attacker index load 0x15778; STATE_DATA array lookup 0x15780; inventory lookup/scan begins 0x15790.
- ARMv6: attacker index load 0x16274; STATE_DATA array lookup 0x1627C; inventory lookup/scan begins 0x1628C.

**DamageCalculate ownership-change path:** the end of Scene::Game::DamageCalculate(int) uses the saved attacker index in this order:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Call ItemDrop(baseIndex) | 0x2EB74 | 0x2FB20 |
| Read attacker state from base +0x1C | 0x2EB78 | 0x2FB24 |
| First EventCheck(2, 4, baseIndex, attackerState) | 0x2EB90 | 0x2FB3C |
| Reload attacker state and clear base +0x1C to -1 | 0x2EB94 / 0x2EB9C | 0x2FB40 / 0x2FB48 |
| Call SetBaseUser(baseIndex, savedAttackerState) | 0x2EBAC | 0x2FB58 |
| Second EventCheck(2, 6, baseIndex, savedAttackerState) | 0x2EBC4 | 0x2FB70 |

This makes the relationship concrete: the army-side index stored by SetBattle is reused as the ItemDrop inventory recipient and is then passed through the base-capture event/ownership-change sequence. It is not the base's current owner field (+0x04). ARMv6 and ARMv7 contain the same ordering and argument values.

Consequences for the data model:
- -1 means no active attacking side is attached to the base.
- 0..3 identify the attacking STATE_DATA/faction slot for the current assault.
- The field is runtime battle state, not a byte stored in the 14-byte map record.
- ItemDrop() uses it as the STATE_DATA inventory index because the reward is awarded to the attacking side after a successful capture.
- Do not alias it to BASE_DATA +0x04: the base owner and the active attacker are deliberately separate during a battle.

The reward-code value is preserved as an opaque signed integer. `GetItemIndex(int,int)` compares a stored inventory value modulo 10 with its query argument, while `getItemCount(int)` compares the complete stored value. This proves that the stored value can contain more than the low-digit lookup key; it is not safe to reduce the input code to a plain item ID.

### BASE_DATA +0x20 — preserved runtime word, semantic purpose unknown

The word at BASE_DATA +0x20 remains **semantically unidentified**. The instruction-level audit establishes its initialization, reset, persistence, and absence of a proven gameplay consumer:

| Operation | ARMv7 | ARMv6 | Confirmed effect |
|---|---:|---:|---|
| BASE_DATA constructor | 0x6B6C0 | 0x6CE74 | Stores zero at +0x20 |
| Scene::Game::SetBattle | 0x2B360 | 0x2C288 | Stores zero at +0x20 when the base is assigned an arriving army |
| DamageCalculate — total-soldier branch | 0x2EA20 | 0x2F9CC | Conditional store of zero |
| DamageCalculate — sally-base branch | 0x2EADC | 0x2FA88 | Store of zero on the branch where the source value is zero |
| DamageCalculate — follow-up branch | 0x2EB5C | 0x2FB08 | Store of zero on the branch where the loaded source value is zero |
| suspendSave BASE_DATA staging copy | 0x2BC54–0x2BC64 | 0x2CB90–0x2CBA4 | Copies Game +0x5700 and 0x4650 bytes (100 × 0xB4) into a local staging buffer. The later outer payload loop serializes only 35 selected words per row, including +0x20; see `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6 |
| suspendLoad restore | 0x38FF4 | 0x3A1C4 | Copies the saved record's +0x04 word into runtime BASE_DATA +0x20 |

The apparent +0x20 reads in nearby battle routines are not reads from BASE_DATA:
- BetrayFunc's +0x20 read uses an ARMY_DATA pointer.
- ArmyArrival's +0x20 read uses an ARMY_DATA pointer.
- GetArmyPath and GetArmyPoint also read ARMY_DATA +0x20.
- The other direct +0x20 hits in the executable belong to unrelated containers, Objective-C objects, or stack locals.

No gameplay read from a confirmed BASE_DATA pointer +0x20 has been identified in this audit. Preserve it as a raw 32-bit field in the portable data model and in saves. Do not assign it a name or infer a battle/ownership meaning merely from its proximity to +0x1C.

#### Ordinary StorySlot persistence boundary

The normal StorySlot path does not serialize the BASE_DATA array, so it does not persist BASE_DATA +0x20. The outer suspend projection does include +0x20 as one of its six scalar words per row; the full-size 0x4650 memcpy is intermediate staging, not a byte-for-byte saved record.

`Scene::Game::createSaveData()` and `loadSaveData()` use a 72-byte staging StorySlot at `SaveData::Story +0x360`. The two routines transfer the following projected values:

| StorySlot payload offset | Source on create / destination on load |
|---:|---|
| +0x04 | `Game +0xA7E0` map identifier, incremented by one on create |
| +0x08..+0x18 | Five inventory integers from the active `STATE_DATA +0x28..+0x38` |
| +0x1C | Scalar `Game +0x38` |
| +0x20..+0x47 | Ten integers from the separate `Game +0xA854` array |

The remaining first word is initialized by the StorySlot constructor. Critically, these methods do not obtain a BASE_DATA pointer (the runtime array begins at `Game +0x5700`) and do not copy any BASE_DATA record. The load method reverses the same projection. It also does not copy the Field HQ target at `STATE_DATA +0x10` or its duration at `STATE_DATA +0x5C[8]`.

The persistent Story manager maintains twelve 72-byte StorySlot entries. `SaveData::Story::saveSlot()/loadSlot()` serialize and restore those entries through a 76-byte NSData wrapper, and `Story::save()/load()` iterate slot indices 0..11. This serialization is of the StorySlot records, not the 100-record BASE_DATA array.

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::createSaveData()` | 0x154B8 | 0x14A0C |
| `Scene::Game::loadSaveData()` | 0x15578 | 0x14AC4 |
| `SaveData::Story::loadSlot(int)` | 0xC5830 | 0xC3D08 |
| `SaveData::Story::load()` | 0xC5994 | 0xC3E6C |
| `SaveData::Story::saveSlot(int) const` | 0xC5A30 | 0xC3F08 |
| `SaveData::Story::save() const` | 0xC5BA0 | 0xC4078 |

The earlier interpretation of `createSaveData()` 0x14A70..0x14A80 and `loadSaveData()` 0x14B10..0x14B20 as copies of `STATE_DATA +0x10` was incorrect. At those instructions, the register used as the load base already points to `STATE_DATA +0x28`; the load at displacement +0x10 is therefore the fifth inventory integer at `STATE_DATA +0x38`. Its StorySlot destination is payload +0x18, not a Field HQ target field. The same pointer arithmetic and stores are present in ARMv6. This corrects the former Field HQ save claim below.

Therefore, the proven persistence split for BASE_DATA +0x20 is:
- ordinary StorySlot: not included;
- suspend snapshot: included as one selected scalar in the 35-word-per-row BASE_DATA projection (the full 100 × 0xB4 copy is only staging).



### BASE_DATA +0x24 / +0x28 — bombard turn gate and selected target

These two words participate in the native bombard path for occupied BASE_DATA records whose `base_type_index` at +0x00 equals 4. Their roles differ: +0x24 is a transient gate/counter used while processing a turn-end bombard; +0x28 stores the selected target BASE_DATA index consumed by the bombard update.

#### Initialization distinction: constructor versus map loader

| Operation | ARMv6 | ARMv7 | +0x24 | +0x28 |
|---|---:|---:|---|---|
| `BASE_DATA::BASE_DATA()` | 0x6CE10 | 0x6B658 | 0 | 0 |
| Constructor stores | 0x6CE78 | 0x6B6C4 | 0 | — |
| Constructor stores | 0x6CE7C | 0x6B6C8 | — | 0 |
| `MapData::LoadMapData(bool)` per-record reset | 0x6D9B0 | 0x6C1E4 | 0 | -1 |
| Loader stores | 0x6E3C4 | 0x6CC00 | 0 | — |
| Loader stores | 0x6E3D8 | 0x6CC14 | — | -1 |

The difference is deliberate and material: a newly constructed BASE_DATA object starts with both words zero, but loading a map sets +0x28 to the no-target sentinel -1. Do not treat the constructor's +0x28 value as the initialized gameplay state of a loaded base.

#### +0x24 — transient turn-end processing gate/counter

`Scene::Game::turnEndBombard()` iterates the BASE_DATA array and selects records whose `base_type_index == 4`. For each such record it:
1. loads +0x24,
2. adds one and stores the result,
3. branches away when the incremented signed value is less than or equal to zero,
4. otherwise resets +0x24 to zero, calls GetBombardTarget(baseIndex), and writes that result to +0x28.

For a record in the normal initialized state, the observed sequence is therefore `0 → 1 → 0` on this turn-end pass. The field does not accumulate a multi-turn countdown on the normal path. No separate BASE_DATA reader/writer has been confirmed for +0x24 outside this routine in the examined ARMv6/ARMv7 slices. Its precise design intent is still unknown; preserve it as a 32-bit raw field with the documented turnEndBombard behavior rather than naming it a timer, cooldown, or bombard frequency.

There are four repeated code blocks in turnEndBombard with the same increment/check/reset shape. ARMv7 sites: loads at 0x1D148, 0x1D308, 0x1D3A8, 0x1D448; increment stores at 0x1D154, 0x1D314, 0x1D3B4, 0x1D454; zero resets at 0x1D164, 0x1D324, 0x1D3C4, 0x1D464. ARMv6 equivalents: 0x1DDDC, 0x1DF9C, 0x1E03C, 0x1E0DC; 0x1DDE8, 0x1DFA8, 0x1E048, 0x1E0E8; and 0x1DDF8, 0x1DFB8, 0x1E058, 0x1E0F8.

#### +0x28 — selected bombard target index

`Scene::Game::GetBombardTarget(int baseIndex) const` returns -1 when it finds no eligible target; otherwise it returns a BASE_DATA index selected from its candidate search. `turnEndBombard()` stores the returned value directly into the source/type-4 record's +0x28 field. The caller tests the result against -1 before queuing the source and target BASE_DATA positions for the CannonAnimation vectors.

`Scene::Game::BombardFunc()` later scans the type-4 records:
- reads the source record's +0x28;
- skips the bombard update when the value is -1;
- otherwise uses the value as an index into the 100-entry BASE_DATA array and calls `GetBaseSoldier(targetIndex)`, while also resolving the target record and its position;
- after processing the source record, writes -1 back to that source's +0x28.

Thus +0x28 is a pending selected target index, not a persistent target link or a neighbor direction. Its normal lifecycle is map-load sentinel -1 → target index (or -1 when none) during turnEndBombard → consumed by BombardFunc → reset to -1. The source record is the type-4 base; the selected target is a separate BASE_DATA record.

#### Turn order and suspend persistence

`Scene::Game::turnEnd()` calls `turnEndBombard()` (ARMv7 call site 0x1D9CC; ARMv6 0x1E66C). `BombardFunc()` is a separate update routine which consumes pending targets and handles the corresponding bombard/cannon effect. BASE_DATA +0x24 and +0x28 are both included as scalar words in the 35-word-per-row suspend projection and are restored by the corresponding scalar stores. The full 0xB4 row copy is only a staging copy, not the payload layout. This proves suspend persistence only; it does not establish how the ordinary StorySlot save path handles these fields.

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `GetBombardTarget(int) const` | 0x10D54 | 0x10378 |
| `BombardFunc()` | 0x1CABC | 0x1BE44 |
| `BombardFunc()` +0x28 reads / reset | 0x1CB8C, 0x1CBB0 / 0x1D568 | 0x1BF14, 0x1BF38 / 0x1C8F0 |
| `turnEndBombard()` | 0x1DD3C | 0x1D0A8 |
| `turnEndBombard()` target stores | 0x1DE10, 0x1DFD0, 0x1E070, 0x1E110 | 0x1D17C, 0x1D33C, 0x1D3DC, 0x1D47C |
| `turnEnd()` → `turnEndBombard()` call | 0x1E66C | 0x1D9CC |

The target-index lifecycle and the +0x24 increment/reset sequence agree in ARMv6 and ARMv7.

### BASE_DATA +0x30 — Shield duration, presentation, and combat gate

`BASE_DATA +0x30` is the per-base Shield duration counter. Shield item categories 5 / 15 / 25 write this field on the selected base; the value is then consumed by the shield-position effect path, the gameplay-update timer pass, and BattleFunc. It is not a STATE_DATA timer: the item branch does not write `STATE_DATA +0x3C[5]`.

#### Initialization and item writer

The default `BASE_DATA::BASE_DATA()` constructor initializes +0x30 to zero. `MapData::LoadMapData(bool)` also explicitly writes zero to +0x30 for every one of the 100 records, so a newly loaded map starts with no active Shield duration in any base. Do not confuse this per-record store with the unrelated `MapData +0x30` field that receives the raw section byte at offset 15.

| Operation | ARMv6 | ARMv7 | Effect |
|---|---:|---:|---|
| `BASE_DATA::BASE_DATA()` | 0x6CE10 | 0x6B658 | Initializes +0x30 = 0 |
| Loader's per-record reset | 0x6E400 | 0x6CC3C | Initializes every BASE_DATA +0x30 = 0 |
| `Scene::Game::UseItem(int,int)` | 0x229B0 | 0x21BBC | Shield category 5 updates selected base +0x30 |
| Shield branch field read | 0x23058 | 0x22264 | Loads existing +0x30 value |
| Shield branch field store | 0x230AC | 0x222B8 | Stores capped new duration |

For Shield item IDs 5, 15, and 25, UseItem adds `900 + 300*tier` to the selected base's existing +0x30 value, where `tier = itemID / 10`, then clamps the result to a maximum of 1800. Thus the raw additions are 900, 1200, and 1500 respectively, but a prior positive value can make the resulting counter reach the cap. The same branch calls `getShieldPositions()` and refreshes the Shield ItemEffect positions after the write.

The `Object::Item` macro displays Shield as 30/40/50 seconds for item IDs 5/15/25. This matches the native additions 900/1200/1500 at 30 eligible process-9 updates per displayed second; see `ITEM_MACRO_EXPANSION_NOTES.md` and `EAGLVIEW_UPDATE_CADENCE_NOTES.md`. This is the configured nominal cadence, not a guarantee under run-loop stalls or process gating.

#### Presentation reader

`Scene::Game::getShieldPositions() const` iterates the 100 BASE_DATA records and tests +0x30. Records with a positive value contribute their base position beginning at BASE_DATA +0x84 to the returned position vector; nonpositive values are omitted. The resulting list is passed to the Shield ItemEffect through `setShieldPositions()`.

- ARMv7 getter: 0x1CCBC; positive-counter reads at 0x1CDA4 and 0x1CDF8.
- ARMv6 getter: 0x1D950; positive-counter reads at 0x1DA38 and 0x1DA8C.
- `updateGamePlay()` also calls `ItemEffect::updateShield()` (ARMv7 call site 0x30D80), independently updating the visual effect object.

This confirms that +0x30 determines which bases are included in the active Shield presentation. It does not imply that the position vector itself stores duration.

#### Counter update cadence

`Scene::Game::TurnEndFunc()` walks all 100 BASE_DATA records and processes +0x30 for each record, independent of base owner or base type:

1. Read the current signed counter.
2. Subtract one.
3. Clamp negative results to zero.
4. Store the resulting value back to +0x30.

The loop is unrolled in groups of four records and continues through the full 100-record array. Representative first-record load/store sites:
- ARMv7: load 0x25AEC, decrement 0x25AF8, clamp selection 0x25B04, store 0x25B14.
- ARMv6: load 0x2693C, decrement 0x26948, clamp selection 0x26954, store 0x26964.

Important naming distinction: `TurnEndFunc()` is called from `Scene::Game::updateGamePlay()` (ARMv7: updateGamePlay 0x30B2C, call at 0x30DCC; ARMv6: updateGamePlay 0x31B5C, call at 0x31DFC). It is therefore decremented once per invocation of that gameplay-update path. This is not the separate logical player-turn function `turnEnd()`; do not describe the Shield counter as a number of turns. The nominal update rate is now traced: `EAGLView` is configured with a repeating NSTimer interval of 1/30 second and each delivered callback performs one Manager update. See `EAGLVIEW_UPDATE_CADENCE_NOTES.md`; runtime delays and process gates may extend actual wall-clock duration.

After decrementing the base counters, TurnEndFunc rebuilds the active Shield positions with `getShieldPositions()` and passes them to `ItemEffect::setShieldPositions()`.

#### Ownership change and combat consumer

`Scene::Game::SetBaseUser(int,int,int)` clears the changed base's +0x30 field to zero in its ownership-update path:
- ARMv7 SetBaseUser: 0x2CE2C; clear store: 0x2D0E8.
- ARMv6 SetBaseUser: 0x2DDA4; clear store: 0x2E060.

Thus a base does not retain its previous owner's Shield duration after a successful ownership change.

`Scene::Game::BattleFunc()` is a separate gameplay reader:
- ARMv7: BattleFunc 0x2EEE0, BASE_DATA +0x30 read/compare at 0x2EFEC.
- ARMv6: BattleFunc 0x2FE9C, corresponding read/compare at 0x2FFA8.

BattleFunc obtains the army's target BASE_DATA record and checks whether its +0x30 counter is positive. When positive, it compares the attacking state with the target base's owner via `IsUnion()`. For a hostile non-union army still before `progressLimit - segmentSpan`, it caps route progress at `progressLimit - segmentSpan - 1`, preventing the army from entering the final destination-entry segment. Same-owner/union armies proceed normally. An enemy army already at or beyond the boundary when Shield is applied is not rewound and continues normally. The network-mode selector-5 client path skips this Shield test; the authoritative server path retains it. Full instruction-level explanation and both slice addresses are in `GAME_SHIELD_ENTRY_BARRIER_NOTES.md`. `DamageCalculate()` has no confirmed BASE_DATA +0x30 read: Shield is not a direct damage/casualty multiplier.

#### Suspend persistence and save-path boundary

BASE_DATA +0x30 is included as one scalar word in the 35-word-per-row suspend projection and restored by the matching scalar store. The preceding 100 × 0xB4 copy is only the staging buffer; the actual payload does not store every raw word in each row. This does not establish that the normal StorySlot save copies this runtime field; no such ordinary-save path is claimed here.

The writer, presentation reader, decrement path, ownership reset, and BattleFunc consumer agree in the ARMv6/ARMv7 slices.

| Method | ARMv6 | ARMv7 |
|---|---:|---:|
| `UseItem(int,int)` | 0x229B0 | 0x21BBC |
| `getShieldPositions() const` | 0x1D950 | 0x1CCBC |
| `TurnEndFunc()` | 0x264AC | 0x25658 |
| `updateGamePlay()` | 0x31B5C | 0x30B2C |
| `SetBaseUser(int,int,int)` | 0x2DDA4 | 0x2CE2C |
| `BattleFunc()` | 0x2FE9C | 0x2EEE0 |

## Trailing map data after BASE_DATA

After the 100th BASE_DATA record ends at section offset 0x597, MapData::LoadMapData reads the following fields:

| Section offset | Native read | Destination / behavior |
|---:|---|---|
| 0x597 | u8 | First extent byte; multiplied by the next byte |
| 0x598 | u8 | Second extent byte |
| 0x599 | signed byte | Stored at MapData +0x20 |
| 0x59A | signed byte then normalized to boolean | Stored at MapData +0x24 |

The product of the two extent bytes determines how many entries the loader skips over. The code initializes a cursor at 0x59B and advances it by two bytes for each entry, then repeats the same skip loop a second time. The loop performs cursor arithmetic only; it does not dereference the skipped cell bytes. In the first-record path, no consumer of these two spans has yet been identified.

For all four supplied first records:

- extent bytes: 15 and 15; product: 225
- each skipped span: 2 × 225 = 450 bytes
- combined skipped region: 900 bytes
- first skipped span starts at 0x59B
- the two spans end at 0x91F (exclusive)
- byte 0x599 is 8
- byte 0x59A is 0

The native parser reads the signed control byte at section offset 0x91F (the first byte immediately after the two spans). Its low two bits select the parser branch; its unsigned byte value is also the mode-0 prefix-byte count. The following payload begins at 0x920. The first signed-BE16 value there is 0x000C for map.dat/trial_map.dat/tgs2009_map.dat and 0x0006 for freemap.dat; this is parser data, not the mode byte. In the first sections, the control bytes are 0x05 for map.dat/trial_map.dat/tgs2009_map.dat (mode 1) and 0x0C for freemap.dat (mode 0). The two skipped spans remain ignored by this loader; the control byte and following parser payload are distinct from those spans.

## Comparison of supplied first sections

| File | First section bounds | Size | Byte 0 | Byte 15 | Bytes 25–30 |
|---|---|---:|---:|---:|---|
| map.dat | 0x3C–0x1699 | 5,725 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| trial_map.dat | 0x38–0x16DC | 5,796 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| tgs2009_map.dat | 0x3C–0x1646 | 5,642 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| freemap.dat | 0xA8–0x158F | 5,351 | 0x31 | 0x01 | FF FF FF FF 05 05 |

map.dat and trial_map.dat have identical first 31 bytes. They differ in 34 byte positions within the first 0x589 bytes, and the complete first section is 71 bytes longer in trial_map.dat. Their sections 2–8 are byte-identical; that observation is useful for later work but does not establish those sections' meanings.

## Read-only inspector

tools/inspect_map_record.py reports the native-confirmed prefix fields and mirrors the optional scan's selection predicates. Its index lists are explicitly marked conditional on MapData +0x10; it does not infer semantic names.

Run:

    python tools/inspect_map_record.py path/to/map.dat
    python tools/inspect_map_record.py path/to/trial_map.dat --section 1 --json
    python -m unittest discover -s tests -v

The 13 map-record tests cover prefix extraction, the exact 33-row/two-slot scan geometry, BASE_DATA parsing, numeric neighbor slots, passability bits, three reward-code/threshold pairs, hit-test geometry, and post-grid skipped-gap/mode-byte offsets.

## Next bounded task

The native event-descriptor and nested-command consumers are now documented in MAP_EVENT_NOTES.md. For resource selection and the missing no-extension MapInfo payload, see DAT_FORMAT_NOTES.md. Continue by reconciling the exact ARMv7 cursor arithmetic for the selected fresh-story path: `Game +0xA7E0 = 0` selects zero-based `map.dat` section index 0. See DAT_FORMAT_NOTES.md and MAP_EVENT_NOTES.md. Do not reinterpret other rejected sections without additional native evidence.


## STATE_DATA — four per-faction records and the map-seeded head base index

The native code has two parallel arrays of four STATE_DATA records:

| Owner | Array start | Element stride | Element addresses |
|---|---:|---:|---|
| Scene::Game | Game +0x5450 | 0xAC (172 bytes) | +0x5450, +0x54FC, +0x55A8, +0x5654 |
| temporary MapData | MapData +0x764 | 0xAC (172 bytes) | +0x764, +0x810, +0x8BC, +0x968 |

Scene::Game::Game() constructs the four Game-owned records at ARMv7 0x32C68, 0x32C80, 0x32C8C, and 0x32C98. MapData::MapData() constructs the temporary array at 0x49170, 0x49180, 0x4918C, and 0x49198. The four elements occupy exactly 4 * 0xAC = 0x2B0 bytes.

### Constructor-known fields

STATE_DATA::STATE_DATA() (ARMv7 0x6B5A8) initializes a 172-byte record. The current native evidence supports these initialization facts:

| Offset | Initial value / range | Evidence |
|---:|---|---|
| +0x00 | 0 | Constructor store; mode-specific `initState(int)` writes the state index in modes 0, 2, and 3; `SetRegulation` can override it from section bytes 7–10 when control bit 0x04 is set |
| +0x04 | -1 | Constructor store; subsequently used as headBaseIndex |
| +0x08 | -1 | Bomb target BASE_DATA index; reset by initState(int), cleared after Bomb resolution |
| +0x0C | 0 | Bomb variant selector (item ID / 10: 0=Bomb, 1=BombA, 2=BombS); retained after resolution but inactive when +0x08 is -1 |
| +0x10 | -1 | Constructor store; Field HQ target BASE_DATA index written by item category 8; paired with +0x5C[8] duration |
| +0x14 | -1 | General/character ID; initialized by StoryStageData or mode-specific defaults |
| +0x18 | -1 | Selected AI inventory slot (0..4) override; reset by initState and after computer-item processing |
| +0x1C | -1 | AI item target BASE_DATA index; source base in the Teleporter path |
| +0x20 | -1 | AI Teleporter destination BASE_DATA index |
| +0x24 | 0 | AI item-use cooldown/cadence counter; initialized and updated by Game AI paths, decremented during updateComputer() processing |
| +0x28..+0x3B | five 32-bit entries set to -1 | Five-slot inventory; ItemDrop() writes a reward code to the first free slot |
| +0x3C..+0x63 | ten 32-bit entries set to 0 | Mixed item-effect counters; indices 0–4, 7, and 8 have confirmed uses. See the per-index cross-reference below. |
| +0x64..+0x83 | eight 32-bit entries set to 0 | Per-base-type counts, incremented during map loading and summed by GetBaseNum() |
| +0x84..+0xAB | ten 32-bit entries set to 0 | Per-faction item-use counts by category (0–9); incremented by UseItem() and read by Free Map achievement checks. See the dedicated cross-reference below. |

This is a partial layout, not a declaration that all unnamed integers have been semantically decoded. Keep unexplained values intact.

## STATE_DATA +0x24 — AI item-use cooldown

`STATE_DATA +0x24` is an AI item-use cooldown/cadence counter, not an item ID, inventory slot, or per-turn effect timer. Its operational meaning is established by the interaction of `initState(int)`, `ComputerUseItem()`, `GetItemIndex()`, and `updateComputer()`.

- `STATE_DATA::STATE_DATA()` initializes +0x24 to 0 (ARMv7 0x6B5A8).
- `Scene::Game::initState(int)` at ARMv7 0x1B744 seeds the selected state's +0x24 from `120 * (4 - Game+0xA7F0)` (0x1B784–0x1B7A0). This is an initialization delay derived from the current AI/turn index; it is not copied from the map section.
- `Scene::Game::updateComputer()` at ARMv7 0x254F4 calls parameterless `ComputerUseItem()` when its computer-item process gate is idle (0x25520–0x25534). This path runs as part of computer update processing.
- `Scene::Game::ComputerUseItem()` at ARMv7 0x19E3C visits the four faction-state records. For each record it subtracts one from +0x24, clamps the value at zero, and writes it back (e.g. state 0 at 0x19E68–0x19E94; corresponding blocks for states 1–3 at 0x19EE0–0x1A00C). When the AI has selected an item action, it seeds the chosen state's +0x24 to `4 * (4 - Game+0xA7F0)` (0x1A080–0x1A098).
- `Scene::Game::GetItemIndex(int,int) const` at ARMv7 0xFE44 reads +0x24 after checking the explicit selected-slot override +0x18. If +0x24 is positive, it returns -1 instead of scanning the five inventory slots (0xFE80–0xFE88). Thus the cooldown temporarily suppresses automatic AI item selection; an explicit +0x18 slot override is checked first.
- `Scene::Game::ComputerFunc(int)` calls `ComputerUseItem(int,int)` as part of its AI action processing (ARMv7 0x2545C, call at 0x254E8).

**Modeling rule:** preserve +0x24 as a signed integer counter and decrement it only in the native computer-item update path. Do not convert it to turns or seconds: the evidence establishes per-`updateComputer()` countdown behavior and the initialization/reseed formulas, but not a stable real-time unit or an independent gameplay-facing timer.

### Initialization and map-load transfer order

The actual Scene::Game::GameStart(bool) sequence is:

1. At 0x37F28, call Scene::Game::initState().
2. initState() calls initState(0), (1), (2), and (3) at 0x1B900, 0x1B90C, 0x1B918, and 0x1B928.
3. initState(int) at 0x1B744 resets the selected Game-owned record's +0x04 to -1 (along with several other fields).
4. At 0x37F34, GameStart() calls Scene::Game::LoadMapData(true).
5. LoadMapData() constructs a temporary MapData, initializes it, then copies 688 bytes (4 * 0xAC) from Game +0x5450 into MapData +0x764 (0x37BA4..0x37BBC).
6. MapData::LoadMapData(true) then reads section bytes 25, 26, 27, and 28 as signed bytes and stores them into STATE_DATA[0..3] +0x04, respectively (0x6C490..0x6C524).
7. While expanding the 100 BASE_DATA input records, the loader increments STATE_DATA[ownerStateIndex] +0x64[baseTypeIndex] for each owned base. The eight slots at +0x64..+0x83 are therefore rebuilt from the map's owned-base records.
8. After parsing, LoadMapData() copies all 688 bytes from MapData +0x764 back to Game +0x5450 (0x37C10..0x37C1C).

The four 31-byte section-prefix values are therefore written into the four actual per-faction Game state records, not left in a temporary parser structure. The parser representation StateDataSeed in core/resources/free_map_section.hpp exposes them as initialHeadBaseIndex while also preserving the raw signed bytes.

### Why STATE_DATA +0x04 is a head-base index

This semantic name is supported by independent native consumers/writers:

- Scene::Game::selectPlayerHeadBase(int) (ARMv7 0x2D8C8) stores its base-index argument into the active player's STATE_DATA +0x04 (0x2D970..0x2D980) and into Game +0xA624 (0x2D984).
- Scene::Game::longTap() (0x2A610) checks whether a tapped BASE_DATA entry belongs to the active player (BASE_DATA +0x04 == Game +0xA7E8). When it accepts a different owned base, it stores that BASE_DATA index into both Game +0xA624 and the active STATE_DATA +0x04 (0x2A818..0x2A858, and equivalent branches for the other candidate slots). It also compares STATE_DATA +0x10, the Field HQ target-base index described below, to avoid choosing that base as the main head.
- Scene::Game::GameSceneInit() (0x38034) reads STATE_DATA[0] +0x04 and copies it into Game +0xA624 (0x38110..0x38124).
- Scene::Game::updateItemCursor() (0x1FA04) treats Game +0xA624 as a BASE_DATA array index. It retrieves that record and positions/updates the item-cursor animation from the record's coordinates at BASE_DATA +0x84 and +0x88.

Thus STATE_DATA +0x04 is the per-faction head-base index. -1 means unset; otherwise it is a zero-based index into the 100-entry BASE_DATA array. At scene initialization, faction 0's value also seeds the active item-cursor target in Game +0xA624.

### Validation against all 40 bundled Free Map sections

For every section in the supplied original freemap.dat, each signed seed value at offsets 25–28 was either -1 or an index in 0..99. Across the 40 sections:

| State slot | Unset (-1) | Set (0..99) |
|---:|---:|---:|
| 0 | 23 | 17 |
| 1 | 23 | 17 |
| 2 | 29 | 11 |
| 3 | 34 | 6 |
| Total | 109 | 51 |

All 51 set values point to an occupied BASE_DATA input record in their own section; none point outside the 100-entry array or to an empty slot. The C++ parser's StateDataSeed::hasInitialHeadBase() checks the same 0..99 range but does not reject or rewrite the raw value. This is an observation over the supplied 40 Free Map sections, not a rule that changes the structural parser's preservation behavior.

The native state array and head-base field are now documented, but this does not complete the state machine: the remaining STATE_DATA fields, other mode-specific initialization, state switching, and their full gameplay consumers are still open.


## STATE_DATA +0x00 — team assignment and union identity

`STATE_DATA +0x00` is the faction's team identifier (`teamIndex`). It is used to determine whether two distinct faction-state records belong to the same union. It is not the base-owner index: BASE_DATA +0x04 continues to identify which one of the four state records owns an individual base.

### Initialization and map override

- `STATE_DATA::STATE_DATA()` at ARMv7 0x6B5A8 initializes +0x00 to 0.
- `Scene::Game::initState(int)` at ARMv7 0x1B744 writes the supplied state index to +0x00 in the mode-0, mode-2, and mode-3 branches (stores at 0x1B7CC, 0x1B880, and 0x1B8B4). The mode-1 and mode-4 branches call `SetFreeItem()` and do not write +0x00 in this function. `Scene::Game::initState()` invokes the indexed initializer for state slots 0, 1, 2, and 3. Thus the usual initialized value is the state index in the branches that assign it, but +0x00 must not be assumed to equal the state-array index for every mode.
- `MapData::SetRegulation(std::string const&)` reads the control byte at section offset 11 into MapData +0x50A0. When bit 0x04 is set, it writes the four unsigned bytes at section offsets 7, 8, 9, and 10 into `STATE_DATA[0..3] +0x00` in the temporary MapData state array. ARMv7: bit test at 0x6BCE0; state-record stores at 0x6BD0C, 0x6BD28, 0x6BD44, and 0x6BD5C. The source loads are `LDRB`, so the values are 0..255 and are stored as 32-bit integers. ARMv6 performs the same override at 0x6D49C–0x6D518.
- `Game::LoadMapData()` copies all four 0xAC-byte records from Game into the temporary MapData array before parsing, then copies the 688-byte array back after the parse (ARMv7 0x37BA4–0x37BBC and 0x37C10–0x37C1C). Therefore the optional map-header override becomes the live Game `STATE_DATA +0x00` value; when bit 0x04 is absent, this branch leaves the prior initialized value unchanged.

### Consumers that confirm the team meaning

| Method | ARMv7 address | Confirmed use |
|---|---:|---|
| `Scene::Game::getTeam(int) const` | 0xFE28 | Returns the selected state's +0x00 word directly |
| `Scene::Game::IsUnion(int,int) const` | 0x10044 | Returns false for the same state or either argument -1; otherwise compares the two states' +0x00 values for equality |
| `Scene::WarInfo::getUnionCount(int) const` | 0x8C870 | Counts other entered, non-ruined states whose team value matches the queried state |
| `Scene::WarInfo::drawUnionColor(int,int) const` | 0x8D7E8 | Compares the selected states' team values when assigning a shared union color |
| `Script::GetExpressionVariable(char,int)` | 0x70240 | Expression selector 3 returns `getTeam(stateIndex)` |

`getTeam()` and `IsUnion()` have matching ARMv6 implementations at 0x10800 and 0x10A1C; the union comparison semantics are identical. WarInfo's corresponding ARMv6 consumer also calls `getTeam()` for the same-member comparisons.

**Modeling rule:** retain `teamIndex` as its own integer field. Do not normalize map-provided values to 0..3 or alias them to BASE_DATA +0x04. The documented evidence establishes unsigned-byte map inputs and equality-based union membership; it does not establish a narrower global range or a separate save-format rule for this field.

## STATE_DATA +0x10 — Field HQ target base

STATE_DATA +0x10 is the target BASE_DATA index for the Field HQ item. It is not a permanent second head. While this effect is active, the target base receives the same periodic troop increase as the primary headquarters.

### Positive writer: UseItem

Scene::Game::UseItem(int,int) begins at ARMv7 0x21BBC. Its first argument is split into quotient and remainder by 10; the remainder selects one of ten item-effect categories. Category 8 is named Field HQ in Item.strings; IDs 8, 18, and 28 are Field HQ, Field HQA, and Field HQS. The category-8 branch (0x22454..0x224FC):

1. Game +0xA888 supplies the currently selected target BASE_DATA index.
2. The state record selected by the function's second argument receives that value at STATE_DATA +0x10 (0x22480..0x22490).
3. The same state record's ten-element integer array at +0x3C is indexed at 8; its element is +0x5C.
4. The timer value written there is (firstArgument / 10) + 3 (0x224AC..0x224CC).

This is the positive store into the state record's +0x10 field found in the direct item-effect path. The section prefix does not seed this field. Do not copy the headBaseIndex naming from +0x04 onto +0x10.

### Turn-end consumer: additional periodic soldiers

Scene::Game::turnEnd() at 0x1D4D8 checks STATE_DATA +0x5C[8]. If the value is positive:

- it resolves STATE_DATA +0x10 as a BASE_DATA index;
- it calls AddSoldier() for that base using the same state index and the same per-turn reinforcement amount that was just calculated and applied to STATE_DATA +0x04;
- AddSoldier() updates the target base's soldier count, subject to ownership/cap checks;
- it decrements STATE_DATA +0x5C[8];
- when the decremented value reaches zero, it resets STATE_DATA +0x10 to -1 (0x1D8D0..0x1D910).

The result is a temporary Field HQ target alongside the faction's primary headquarters. The duration is derived from the item ID as described above: IDs 8, 18, and 28 produce 3, 4, and 5 turns respectively.

### Early clearing and head-base interaction

- Scene::Game::SetBaseUser() at 0x2CE2C checks whether the transferred base equals the previous owner's STATE_DATA +0x10. If so, it clears the field to -1 at 0x2D208 and clears timer element +0x5C[8] at 0x2D228.
- Scene::Game::SetNewHead() at 0x1477C avoids confusing this extra target with the head-base candidate list. If the sole remaining head candidate is the same index as STATE_DATA +0x10, it promotes that index into +0x04, clears +0x10, and clears timer element +0x5C[8] (0x148D4..0x14940).
- longTap() and ComputerMoveHead() also compare against +0x10 when choosing a new head, keeping the temporary reinforcement destination distinct from the main head while the effect remains active.
- initState(int) resets +0x10 to -1 at 0x1B77C.
- **Correction — ordinary StorySlot persistence:** `createSaveData()/loadSaveData()` do not copy STATE_DATA +0x10 or its +0x5C[8] Field HQ duration. The previous identification of instructions 0x14A70..0x14A80 / 0x14B10..0x14B20 as +0x10 was wrong: the register is based at STATE_DATA +0x28, so displacement +0x10 is the fifth inventory word at +0x38. The StorySlot path copies the five inventory words, Game +0x38, and the separate Game +0xA854 ten-int array. The complete suspendSave/load path does preserve the full STATE_DATA records, including +0x10 and +0x5C[8].

### Naming contract

The string resources identify this effect as Field HQ. The recommended runtime names are fieldHqBaseIndex for STATE_DATA +0x10 and fieldHqTurnsRemaining for array element STATE_DATA +0x5C (index 8). These are runtime-state field names for future port code; they do not represent bytes in the Free Map section format. The rest of the ten-element array at +0x3C is still not semantically decoded.


## STATE_DATA +0x3C — mixed item-effect counters, not ten interchangeable timers

The array contains ten 32-bit entries at offsets +0x3C, +0x40, ..., +0x60. The UseItem() dispatch uses item ID modulo 10 as the category index, but not every item category stores its lifetime in this array. The original English Item.strings, ItemText.strings, and ExplainItem.strings give the category names and intended effects; the following mapping is additionally checked against ARMv7 writers and consumers.

| Index | Item category / string name | Native storage and behavior |
|---:|---|---|
| 0 | Speed-up | STATE_DATA +0x3C[0]. UseItem() adds 600 + 300*tier, capped at 1800. SetArmySpeed() checks whether it is positive and applies the speed bonus; TurnEndFunc() decrements it and restores normal speed when it expires. |
| 1 | Battle | STATE_DATA +0x3C[1]. Uses the same add/cap rule as slots 0–3. DamageCalculate() checks this slot and adds the Battle bonus to both combat-side accumulators. |
| 2 | Offense | STATE_DATA +0x3C[2]. Uses the same add/cap rule as slots 0–3. DamageCalculate() checks this slot and applies the offense-item multiplier to its combat accumulator. |
| 3 | Defense | STATE_DATA +0x3C[3]. Uses the same add/cap rule as slots 0–3. DamageCalculate() checks this slot and applies the defense-item multiplier to its combat accumulator. |
| 4 | Hold | STATE_DATA +0x3C[4] on each affected faction state. UseItem() adds 450 + 150*tier, capped at 900, for eligible non-allied factions. getHoldPositions() reads the positive value to build held-army positions; TurnEndFunc() decrements it. |
| 5 | Shield | No active STATE_DATA slot-5 timer write is present in the item branch. The shield duration is stored on the selected BASE_DATA +0x30; getShieldPositions() reads that field and TurnEndFunc() decreases it. UseItem() adds 900 + 300*tier, capped at 1800. |
| 6 | Teleporter | No persistent slot-6 timer write is present. The selected army is teleported immediately; the effect is not represented by a STATE_DATA duration counter. |
| 7 | Bomb | STATE_DATA +0x3C[7] is a turn counter set to 3. The target BASE_DATA index is stored separately at STATE_DATA +0x08; the tier/rate parameter is stored at +0x0C. turnEnd() decrements this counter on the faction's turn; at expiry the target is released to the bomb/detonation processing path. |
| 8 | Field HQ | STATE_DATA +0x3C[8] is a turn counter set to tier + 3 (3/4/5 turns for item IDs 8/18/28). The Field HQ target BASE_DATA index is separately stored at STATE_DATA +0x10. turnEnd() applies the periodic headquarters reinforcement to that target and decrements this counter; at expiry it clears +0x10. |
| 9 | Draft | No active slot-9 timer write is present. UseItem() immediately adds troops to the selected base; the native branch calculates 10/15/20 troops for item IDs 9/19/29. |

### Timing and update boundaries

- In UseItem(), the item category is itemID % 10 and the tier is itemID / 10. Before dispatch, the game increments the corresponding per-category usage counter at STATE_DATA +0x84[itemCategory]. This is a separate array from the effect counters at +0x3C.
- The generic TurnEndFunc() loop visits all ten +0x3C entries and decrements positive entries, except indices 7 and 8. The comparison at ARMv7 0x256F4..0x25700 explicitly diverts those two indices to the turn-based path. The generic pass is invoked from Scene::Game::update().
- turnEnd() handles Bomb and Field HQ counters only at the active faction's turn boundary. This matches the English Bomb description ("three turns later") and Field HQ's turn-duration wording.
- The English help text calls the lifetimes of Speed-up, Battle, Offense, Defense, Hold, and Shield seconds. The ARM code stores and decrements integer counters, but the exact conversion between these internal counter units and the displayed/user-facing seconds has not been established here. Do not equate the raw values 600/900/1800 with seconds.
- Slot indices 5, 6, and 9 are still part of the ten-element array layout, but the current item dispatch and consumers do not establish active STATE_DATA timer semantics for them. Shield, Teleporter, and Draft are handled as described above; do not model phantom counters in those slots.
- getItemEffectList() only includes positive entries from indices 0–3 in its visible timed-effect list. Hold uses its own held-position rendering path; Bomb and Field HQ are turn-bound effects, not entries in that four-item list.

This mapping is a code-to-string cross-reference. The exact on-screen duration presentation for the second-based items, plus the meanings of all other STATE_DATA words and the unused portions of the +0x3C array, remain open.


## STATE_DATA +0x84..+0xAB — per-category item-use counters

This is a ten-element array of signed 32-bit integers. Element *i* is stored at `STATE_DATA + 0x84 + 4*i`; the full byte range is `+0x84..+0xAB`. It counts calls through the shared item-use path by item category, not inventory quantity, effect duration, or item tier.

### Writer and category mapping

`Scene::Game::UseItem(int itemID, int stateIndex)` computes the category as `itemID % 10` (equivalently, `itemID - 10 * (itemID / 10)`). It selects `STATE_DATA[stateIndex]`, indexes the ten-element array at +0x84, then performs an unconditional integer increment before the category dispatch:

- ARMv7: `UseItem()` at `0x21BBC`; array lookup at `0x21C88..0x21C8C`; load / add-one / store at `0x21C90..0x21C98`.
- ARMv6: `UseItem()` at `0x229B0`; array lookup at `0x22A7C..0x22A80`; load / add-one / store at `0x22A84..0x22A8C`.

The item string table confirms the category order. The A and S variants share their base category slot because the category is the remainder modulo 10; there are no separate tier counters.

| Counter index | Item category | Item IDs sharing this counter |
|---:|---|---|
| 0 | Speed-up | 0 / 10 / 20 |
| 1 | Battle | 1 / 11 / 21 |
| 2 | Offense | 2 / 12 / 22 |
| 3 | Defense | 3 / 13 / 23 |
| 4 | Hold | 4 / 14 / 24 |
| 5 | Shield | 5 / 15 / 25 |
| 6 | Teleporter | 6 / 16 / 26 |
| 7 | Bomb | 7 / 17 / 27 |
| 8 | Field HQ | 8 / 18 / 28 |
| 9 | Draft | 9 / 19 / 29 |

The state index is the second `UseItem()` argument, so the counts belong to the faction record passed to the function. The increment occurs before category-specific effect handling. The safe semantic description is therefore “number of entries into UseItem by category”; do not reinterpret this array as item pickups or as a per-tier breakdown.

### Initialization and lifecycle

- `STATE_DATA::STATE_DATA()` zero-fills the exact half-open range `[this + 0x84, this + 0xAC)`, i.e. all ten counters. ARMv7: constructor at `0x6B5A8`, range pointer formed at `0x6B5BC`, fill call at `0x6B644`. ARMv6: constructor at `0x6CD60`, range pointer formed at `0x6CD7C`, fill call at `0x6CDFC`.
- `Scene::Game::initState(int)` at ARMv7 `0x1B744` resets selected fields including +0x04, +0x08, +0x10, +0x18, and +0x24, but contains no reset/fill for +0x84..+0xAB. Do not assume this array is cleared by that routine.
- The map-load path bulk-copies all four 0xAC-byte `STATE_DATA` records to temporary `MapData` storage and back (688 bytes total). The section parser rebuilds +0x04 and +0x64..+0x83 but does not individually initialize +0x84..+0xAB.

### Readers and Free Map achievement checks

`Achievement::FreeMap::getUseItemCount(int)` reads the current faction record selected by `Game + 0xA7E8`, then returns the requested category element:

- ARMv7: `0xE71D4..0xE7208`.
- ARMv6: `0xE9028..0xE905C`.

The no-argument overload uses `std::accumulate` over all ten elements in that same current faction record:

- ARMv7: `0xE720C..0xE7238`.
- ARMv6: `0xE9064..0xE9090`.

The observed consumers are inside the `Achievement::FreeMap::getGold(int)` evaluation path. They apply these exact conditions:

| Category/count read | Condition required |
|---|---|
| Category 6 (Teleporter) | count `<= 1` |
| Sum of all ten categories | total `== 0` |
| Category 0 (Speed-up) | count `<= 2` |

ARMv7 call sites are `0xE7824`, `0xE78AC`, and `0xE79F0`; corresponding ARMv6 call sites are `0xE968C`, `0xE9714`, and `0xE9858`. These are achievement predicates, not array saturation limits: the getter returns the recorded count unchanged.

### Save-path boundary

The ordinary `Scene::Game::createSaveData()/loadSaveData()` StorySlot staging copy transfers the five inventory words at STATE_DATA +0x28..+0x38, the separate Game +0x38 scalar, and a Game-owned ten-integer array at `Game + 0xA854`. It does **not** copy STATE_DATA +0x10 (Field HQ target), +0x5C[8] (Field HQ duration), +0x3C..+0x63, +0x84..+0xAB, or any BASE_DATA record. The ten-integer Game array is not the per-faction STATE_DATA array.

The distinct `Scene::Game::suspendSave(bool)/suspendLoad()` path does preserve the per-faction counters. It iterates all four STATE_DATA records and serializes/restores each ten-integer array at +0x84:

- ARMv7: source array copied into the suspend vector at `suspendSave()` `0x2C184..0x2C188`; restored into STATE_DATA at `suspendLoad()` `0x38E7C..0x38EA4`.
- ARMv6: corresponding copy at `0x2D0C4..0x2D0C8`; restore at `0x3A04C..0x3A07C`.

Thus “not in StorySlot” must not be generalized to “not persisted”: suspend saves explicitly round-trip this array. ARMv6 and ARMv7 agree on the writer, constructor initialization, achievement accessors, and suspend serialization behavior.


## STATE_DATA +0x08 / +0x0C — delayed Bomb target and variant

The two words are Bomb-specific runtime state. Their meanings are confirmed by the item-category branch in UseItem(), the turn-boundary countdown in turnEnd(), and the animation/resolution routine updateBombItem().

| Field | Constructor / reset | Meaning |
|---|---:|---|
| STATE_DATA +0x08 | -1; reset to -1 by initState(int) | bombTargetBaseIndex: target BASE_DATA index while a Bomb is pending or being resolved |
| STATE_DATA +0x0C | 0 in constructor; written on Bomb use | bombVariantIndex: item tier 0/1/2 for Bomb, BombA, BombS |

### Setup from UseItem()

Scene::Game::UseItem(int,int) starts at ARMv7 0x21BBC. Its item category is itemID modulo 10 and the variant tier is itemID divided by 10. The category-7 branch is at 0x223E0:

1. It selects the STATE_DATA record passed as the second UseItem() argument.
2. It reads the selected target base index from Game +0xA888 and stores it in STATE_DATA +0x08 (0x223F8..0x22400).
3. It stores itemID / 10 in STATE_DATA +0x0C (0x22410..0x22424).
4. It sets STATE_DATA +0x3C[7] to 3 (0x22434..0x22444).

The English Item.strings gives IDs 7, 17, and 27 the names Bomb, BombA, and BombS. Therefore +0x0C is a variant selector, not the literal display percentage represented by the [rate] placeholder in ExplainItem.strings.

### Three-turn countdown and animation handoff

Scene::Game::turnEnd() starts at ARMv7 0x1D4D8. For each faction whose turn bit is active:

- It checks the Bomb counter at STATE_DATA +0x3C[7].
- If positive, it decrements the counter by one.
- When that decrement reaches zero, it changes the counter to -1 and reads STATE_DATA +0x08 as the BASE_DATA index used to obtain the target's position for the Bomb animation (0x1D5C8..0x1D678).
- After the faction loop, a nonempty collection of target positions starts BombAnimation and raises the Game-wide Bomb-animation flag at Game +0xA806 (0x1D938..0x1D9BC).

Thus -1 in timer slot 7 is a transient "countdown expired; resolution pending" state, not the ordinary inactive value.

### Resolution and clearing

Scene::Game::updateBombItem() starts at ARMv7 0x15F28 and is called from Scene::Game::update() at 0x30DEC.

- It runs while the Game-wide Bomb-animation flag at +0xA806 is set and the BombAnimation object is updated.
- For each faction state, it requires STATE_DATA +0x08 != -1 and STATE_DATA +0x3C[7] == -1 before resolving the bomb.
- It resolves the target BASE_DATA record from +0x08 and reads +0x0C to select one of the three item-tier calculation branches.
- See the following [rate] substitution and integer-reduction trace. Important correction: the tier-0/tier-1 values are removal amounts floor(n/2) and floor(3n/4), not ceil values.
- Once that state's resolution is complete, the routine clears STATE_DATA +0x08 to -1 and sets STATE_DATA +0x3C[7] to 0 (0x162C8..0x16308). The +0x0C variant word is not cleared; it is inactive once +0x08 is -1.

### Save-path boundary

The ordinary StorySlot staging copy in Scene::Game::createSaveData()/loadSaveData() transfers the five inventory words at STATE_DATA +0x28..+0x38, a separate Game +0x38 scalar, and the Game-owned ten-integer array at Game +0xA854. It does not copy STATE_DATA +0x08/+0x0C, +0x10 (Field HQ target), +0x3C..+0x63, or +0x84..+0xAB. It also does not copy the BASE_DATA array or BASE_DATA +0x20. Do not confuse Game +0xA854 with any per-faction STATE_DATA array.

The current semantic names for future runtime code are bombTargetBaseIndex (+0x08) and bombVariantIndex (+0x0C). The [rate] UI mapping and integer mutation are now traced below; preserve the caveat that the runtime applies a shared integer reduction across ordered soldier slots rather than multiplying each slot independently.


### ExplainItem [rate] substitution and the English values

The player-facing placeholder is resolved by the original item text code, not by a percentage literal in the string table:

1. ExplainItem.strings key 7 contains: "Detonates three turns later, reducing the number of enemy troops to [rate]."
2. Object::Item::getMacro(int), ARMv7 0x98180, dispatches on itemID modulo 10. Category 7 returns the literal macro [rate].
3. Object::Item::getAfter(int), ARMv7 0x98250, dispatches on the full item ID. IDs 7, 17, and 27 select the variant-specific replacement string. When getLocale() returns 0, the helper selects the Japanese CFStrings; the nonzero branch returns the ASCII values "1/2", "1/4", and "1" used by the supplied English localization.
4. Object::Item::replaceMacro(NSString*, int), ARMv7 0x98444, calls getAfter() and getMacro(), then invokes NSString's stringByReplacingOccurrencesOfString:withString:. Object::Item::explain(int), at 0x9873C, supplies/caches the substituted explanation.

The exact English display is therefore:

| Item ID | Item.strings name | [rate] replacement | Intended wording |
|---:|---|---|---|
| 7 | Bomb | 1/2 | reduce the enemy troop count to one-half |
| 17 | BombA | 1/4 | reduce the enemy troop count to one-quarter |
| 27 | BombS | 1 | reduce the enemy troop count to one |

These are remaining amounts, not percentages of troops removed. In particular, BombS displays the literal value 1, not 100%.

### Exact reduction and ordered five-slot mutation in updateBombItem()

The reduction seed is one signed 32-bit value, not the sum of all five BASE_DATA soldier slots:

```text
n = BASE_DATA[target] soldier slot 0
if Game.activeState == 0 and IsSallyBase(target):
    n += ARMY_DATA[Game +0xABB8].soldierCount
```

The Sally addition is only the temporary input to the variant arithmetic. The provisional army is not a sixth BASE_DATA soldier slot. ARMv7 performs this read/add at 0x15FD8..0x16014; ARMv6 at 0x16AF0..0x16B34.

STATE_DATA +0x0C selects the initial shared removal amount. For ordinary nonnegative troop counts:

| Variant | Item | Initial removal d |
|---:|---|---:|
| 0 | Bomb | floor(n / 2) |
| 1 | BombA | floor(3n / 4) |
| 2 | BombS | n |
| other | unrecognized selector | 0 |

The implementation preserves the actual 32-bit ARM sequence, including the sign-bit adjustment before tier-0 ASR and the conditional +3 before tier-1 ASR. ARMv7 arithmetic is at 0x1601C..0x16060; ARMv6 is at 0x16B3C..0x16B84. The values above are removal amounts, not the display fraction remaining in the UI text.

#### Ordered physical slots and owner clamp

The routine then visits the five physical BASE_DATA soldier slots in order: 0, 1, 2, 3, 4. Slots 0..3 map to state indices 0..3; physical slot 4 maps to owner index -1 (neutral).

There is one shared d for the entire walk. Immediately before a slot is changed, if that slot's mapped owner equals BASE_DATA +0x04, the shared value becomes:

```text
d = min(d, n - 1)
```

Earlier slots have already consumed the previous d. The clamped value is used by the owner slot and every later slot. ARMv7 owner mapping/clamp is 0x16064..0x160A0; ARMv6 is 0x16B84..0x16BC0.

This is why the calculation is not five independent `newSlot = floor(oldSlot * rate)` operations. The exact result depends on the first slot, Bomb tier, Sally temporary addition, owner slot position, and the mutations that precede the owner slot.

#### Game loss counters

Two raw integers at Game +0xA808/+0xA80C are updated during this same five-slot loop. Their higher-level gameplay meaning remains unidentified; do not rename them score, reward, or casualty totals.

- Game +0xA808 (array element 0) receives the current shared d on each of the five iterations when Game +0xA7E8 (active state) equals the STATE_DATA row currently being resolved.
- Game +0xA80C (array element 1) receives d on the one iteration where the active state equals the current physical soldier slot (0..3).
- Each addition is followed by a signed upper clamp at 99999. The values are raw 32-bit counters; they are not percentages and do not change the five soldier slots themselves.

ARMv7 counter paths: +0xA808, 0x160A0..0x16100; +0xA80C, 0x16104..0x1616C. ARMv6: +0xA808, 0x16BC0..0x16C20; +0xA80C, 0x16C24..0x16C8C.

#### Ordinary slot update versus the active Sally slot

For an ordinary slot, including physical slot 4, native code performs direct 32-bit subtraction:

```text
soldier[i] -= d
dispatchPool[i] -= d
```

There is no general zero-floor clamp. A result can become negative. ARMv7 common path is 0x16330..0x16350; ARMv6 is 0x16E50..0x16E70.

Only when the current physical slot equals Game +0xA7E8 and `IsSallyBase(target)` is true does the special provisional-army branch replace that ordinary slot update:

1. Compute `newGarrison = oldGarrison - d`.
2. If the base owner equals the active state, clamp the garrison to at least 1 (the native comparison is <= 0). If the selected Sally base is owned by a different state on the same team, clamp the garrison to at least 0 (the native comparison is < 0).
3. Subtract d from the provisional `ARMY_DATA +0x08` at Game +0xABB8 and clamp a negative result to zero.
4. Write the new garrison to the active BASE_DATA soldier slot and write the new provisional army count to ARMY_DATA +0x08.
5. Overwrite BASE_DATA +0x8C+4*activeState with `newGarrison + newProvisionalArmy`. This is a direct recomposition, not the ordinary dispatch-pool subtraction.
6. If the provisional army count is now zero, call `ArmyInit(Game +0xABB8)` and then clear Game byte +0xA698. The raw +0xABB8 index is not cleared by this callsite and can remain stale. ArmyInit resets only ARMY_DATA +0x00=-1, +0x04=-1 and +0x08=0; it also clears Game +0xA800 only when that scalar equals the freed army index. BASE_DATA +0xA0 pending-send is not changed by this Bomb branch.

ARMv7 active-slot/Sally branch: 0x16104..0x162B8; ArmyInit/flag clear: 0x16294..0x162B4. ARMv6 corresponding ranges: 0x16C24..0x16DD8 and 0x16DB4..0x16DD4.

#### Battle-attacker marker, Bomb clear and outer gate

After all five slots, the routine reads BASE_DATA +0x1C. If the marker is not -1, it indexes the same BASE_DATA soldier array at `+0x08 + 4*attackerState`; only when that soldier slot equals zero does it write -1 to +0x1C. This is a BASE_DATA slot check, **not** an ARMY_DATA lookup. ARMv7: 0x162C8..0x162EC; ARMv6: 0x16DE8..0x16E0C.

The resolved STATE_DATA row is then cleared by writing -1 to +0x08 and zero to effect timer +0x3C[7]. The +0x0C variant word is retained. After all four STATE_DATA rows are processed, Game +0xA806 is cleared to zero. ARMv7 row clear/outer completion: 0x162F0..0x1632C; ARMv6: 0x16E10..0x16E4C.

#### Entry and caller boundary

The routine begins by checking Game +0xA806, calls `BombAnimation::update()`, and only proceeds when the animation collection's native queue/list gate is nonempty. If that gate is empty, the function returns without clearing +0xA806. ARMv7: 0x15F3C..0x15F64; ARMv6: 0x16A5C..0x16A84.

The portable `MapRouteRuntime::applyBombItemUpdateAfterAnimation()` implements the four-state resolver after the host has performed the BombAnimation update and supplies the resulting animation-list gate. It owns none of the BombAnimation resource loading, rendering or playback callback itself.




## STATE_DATA +0x14 / +0x18 / +0x1C / +0x20 — general and AI item-selection state

These four words do not form one homogeneous group. They hold the faction's general identity and the computer player's temporary item-selection parameters.

| Offset | Recommended field name | Confirmed meaning |
|---:|---|---|
| +0x14 | generalIndex | General/character ID associated with this faction state |
| +0x18 | selectedItemInventorySlot | Inventory slot index (0..4) selected by the computer-item-use path; -1 means no forced slot |
| +0x1C | itemTargetBaseIndex | BASE_DATA index selected as the base for the current AI item-use attempt; for Teleporter it is the source base |
| +0x20 | teleportDestinationBaseIndex | Destination BASE_DATA index paired with +0x1C specifically for the AI Teleporter path |

### +0x14 — general identity

- Scene::Game::initState(int) at ARMv7 0x1B744 initializes this field from the current story stage through StoryStageData::getGeneral(stageNo, stateIndex) (0x1B818..0x1B830). The current player's designated state uses general value 0 (0x1B7D0..0x1B7E4).
- Mode-specific branches in the same function assign fixed values as well: one branch stores 0 (0x1B878..0x1B888), and another stores 6 (0x1B89C..0x1B8B8). Do not assume every mode obtains this value from StoryStageData.
- Scene::Game::getGeneral(int) const at 0xFE0C returns the selected state's +0x14 word directly (0xFE14..0xFE24).
- The value is consumed as a general/character identifier by the game's character-name and character-file lookup APIs (Text::getGeneralName(int) at 0xD20EC, Scene::CharacterSelect::getGeneralFileName(int) const at 0x950B8). The character-file helper has defined cases for IDs 0 through 10 and asserts for out-of-range values.

This is an identifier, not a troop/base index and not the current owner number. The precise semantic role of every general ID (story protagonist versus other character classes) belongs to the separate character catalog; this field itself is confirmed.

### +0x18 — selected inventory slot for computer item use

- STATE_DATA::STATE_DATA() initializes it to -1; Scene::Game::initState(int) resets it to -1 (0x1B780).
- Scene::Game::GetItemIndex(int stateIndex, int itemCategory) const at 0xFE44 first reads STATE_DATA[stateIndex] +0x18. If it is not -1, it returns that integer directly (0xFE68..0x10008).
- If it is -1, the function searches the five inventory words at STATE_DATA +0x28..+0x3B and returns the slot 0..4 whose stored item ID has the requested category (itemID % 10).
- Scene::Game::ComputerUseItem(int,int) uses that return value as the selected inventory slot and writes it back to STATE_DATA +0x18 (for example 0x1B228..0x1B230 and 0x1B528..0x1B530).
- The parameterless Scene::Game::ComputerUseItem() reads the item ID from that inventory slot, checks whether it can be used on the selected base, then resets +0x18 to -1 for all four faction states (0x19E88..0x19EB4, 0x1A2C8..0x1A308).

Therefore +0x18 is a selected inventory slot index, not an item ID, category number, active-effect timer, or BASE_DATA index.

### +0x1C — selected base for AI item use

- The computer-item planner Scene::Game::ComputerUseItem(int,int) at 0x1A324 evaluates candidate bases for the faction. In its item-specific branches it calls Scene::Game::IsItemUse(itemID, stateIndex, candidateBaseIndex) and, when accepted, stores the selected inventory slot in +0x18 and the selected candidate BASE_DATA index in +0x1C.
- The parameterless Scene::Game::ComputerUseItem() at 0x19E3C reads +0x1C, passes it as the third argument to IsItemUse(), and copies it into Game +0xA888 before invoking the ordinary item-use path.
- IsItemUse(int itemID, int stateIndex, int baseIndex) const at 0x19A94 uses its third argument to look up the candidate BASE_DATA record and check whether that item category is legal for that base. For Teleporter category 6, this base is the owned source base; category-specific checks for Bomb and other items also use this parameter as their selected target base.

The neutral field name itemTargetBaseIndex describes the generic item-use role. In the Teleporter branch it is the source base, but do not rename the entire field teleportSourceBaseIndex: other item categories also pass it as the base under evaluation.

### +0x20 — AI Teleporter destination base

- The ComputerUseItem(int,int) category-6 branch is the positive writer for +0x20: after selecting the source item-use base in +0x1C, it selects a distinct destination BASE_DATA index and stores that destination in +0x20 (0x1B510..0x1B564).
- The parameterless ComputerUseItem() reads both values for item category 6 and calls IsTeleport(stateIndex, sourceIndex, destinationIndex) (0x1A0F0..0x1A120).
- Scene::Game::IsTeleport(int stateIndex, int sourceBaseIndex, int destinationBaseIndex) const at 0x10298 verifies that the destination exists, is not the source, and is either owned by the acting state or neutral and not currently being attacked (BASE_DATA +0x1C == -1). It does not interpret +0x20 as an item slot or a troop count.
- After validation, the computer-item path stores the selected source/destination into the new ARMY_DATA record and updates soldiers at the source base (0x1A128..0x1A28C).

The confirmed role of STATE_DATA +0x20 is therefore the destination base index for the AI Teleporter attempt. Do not conflate it with BASE_DATA +0x20, which is a separate unresolved raw word documented in the BASE_DATA section above.

### Scope and persistence cautions

initState(int) explicitly resets +0x18, but does not contain matching reset stores for +0x1C or +0x20; those two are initialized to -1 by the STATE_DATA constructor and filled by the computer item-selection branch. The item-use path gates the selection through +0x18, then clears that slot after processing. Preserve the observed lifecycle rather than adding speculative resets.

The ordinary StorySlot copy already documented for inventory/effect arrays does not establish persistence for these four words. The general is reconstructed from StoryStageData during story initialization; the AI item-selection fields are transient selection state. No new save-format rule is inferred here.


## Base ownership transition cross-reference

The full ARMv6/ARMv7 ownership-transfer audit is in `GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`. It covers `SetBaseUser()` per-state type-counter updates, `GetBaseNum()` aggregation, Shield/Cannon/Fort/Field-HQ cleanup, Sally handoff, Stable-triggered speed recalculation, and the AI neutral type-0 capture path in `SetComputerBase()`.
The eight `STATE_DATA +0x64..+0x83` base-type counters are maintained incrementally by SetBaseUser during ownership transitions; GetBaseNum sums all eight slots. Do not treat the counters as a fresh BASE_DATA scan on every query.

### Trailing map-section header and post-BASE_DATA parser boundary

The two bytes immediately after the 100 × 14-byte BASE_DATA input table are active parser inputs, not unused padding. ARMv6 and ARMv7 perform the same operations.

| Section offset | Load | Destination / use |
|---|---|---|
| `0x597` | unsigned byte | First factor in a 32-bit product |
| `0x598` | unsigned byte | Second factor in the product |
| `0x599` | signed byte | Stored in `MapData +0x20` |
| `0x59A` | signed byte | Converted to boolean (nonzero → 1) and stored in `MapData +0x24` |
| `0x59B...` | variable parser data | Start of the following encoded block |

The loader computes:

`elementCount = u8[0x597] * u8[0x598]`

It then skips **two consecutive spans**, each containing `2 * elementCount` bytes. The inner loop advances by two bytes per element; an outer loop executes that scan twice. The resulting cursor and next control-byte cursor are:

`dataEnd = 0x59B + 4 * elementCount`

`controlOffset = dataEnd`

At `controlOffset`, it reads a signed control byte, preserves its unsigned low-byte value for the mode-0 prefix-byte count, and branches according to its low two bits. The following payload begins at `controlOffset + 1`. In mode 0, the parser consumes the prefix bytes as four-entry variable-length groups, then performs 256 chained signed-BE16 reads and passes the resulting cursor to `Script::LoadMapEvent()`. Nonzero modes take separate branches.

For the four supplied first sections, the observed tail values are:

| File | factors at 0x597/0x598 | product | each skipped span | control byte at dataEnd | low-two-bit mode | first BE16 at dataEnd+1 |
|---|---:|---:|---:|---:|---:|---:|
| `map.dat` | 15 × 15 | 225 | 450 bytes | 0x05 | 0x00 | 0x000C |
| `trial_map.dat` | 15 × 15 | 225 | 450 bytes | 0x05 | 0x00 | 0x000C |
| `tgs2009_map.dat` | 15 × 15 | 225 | 450 bytes | 0x05 | 0x00 | 0x000C |
| `freemap.dat` | 15 × 15 | 225 | 450 bytes | 0x0C | 0x00 | 0x0006 |

For these files, both spans occupy `0x59B..0x91E`; the signed control byte is at `0x91F`; the following parser payload and first BE16 begin at `0x920`. The values 0x000C and 0x0006 are the first signed-BE16 payload values, not mode bytes. The complete 900-byte region `0x59B..0x91E` is byte-identical across all four supplied first sections (SHA-256 `bb866d655d79d5083de16e4ec01342693cd98ce462f21d443dcdc085bd6e3dc6`). This proves that the provided map variants share this exact trailing block; it does not identify what the two spans encode.

The fixed follow-up parser performs 256 iterations, advancing an internal record counter by eight each iteration and consuming eight variable-length 2-byte values per iteration. The cursor movement depends on the values returned by `GetBuffTo2Byte()`; these are not a flat fixed-width array of 256 × 8 words. The full value semantics and the meanings of the low-two-bit parser modes have not yet been established.

**Do not assign guessed names** such as width, height, map dimensions, terrain count or event count to the two factors yet. What is proven is that they are unsigned factors whose product determines the size of two consecutive 2-byte-per-element spans. In all four supplied first sections (`map.dat`, `trial_map.dat`, `tgs2009_map.dat`, `freemap.dat`), the values are 15 and 15, giving 225 elements and two 450-byte spans. Likewise, `MapData +0x20` and `MapData +0x24` are distinct from the similarly numbered BASE_DATA fields; only their signed-byte / boolean storage is established here.

ARMv7 anchors: byte reads and MapData stores `0x6CFC4–0x6D020`; product/two-span cursor setup, including the outer two-pass loop, `0x6D024–0x6D070`; variable parser and 256×8 follow-up `0x6D0AC–0x6D3E8+`; eventual `Script::LoadMapEvent` call at `0x6D0F0` on the corresponding path.

ARMv6 anchors: literal-pool offsets `0x6E98C–0x6E99C` resolve to section offsets `0x597–0x59B`; byte reads and MapData stores `0x6E788–0x6E7E4`; product/two-span cursor setup, including the outer two-pass loop, `0x6E7E8–0x6E834`; variable parser and 256×8 follow-up `0x6E870–0x6EB84+`; eventual `Script::LoadMapEvent` call at `0x6E8B4` on the corresponding path.

The two architectures agree on the factor multiplication, signedness of the stored bytes, cursor formula, low-two-bit branch and fixed 256-iteration / eight-value follow-up structure. The parser's domain-level purpose remains open.


## Trailing 15×15 block — first consumer audit (2026-12-09)

The two 450-byte spans at section offsets `0x59B..0x75C` and `0x75D..0x91E` remain **opaque**. The loader's cursor arithmetic proves that it advances across both spans, but this pass has not identified a routine that reads their values.

A bounded audit of the demangled ARMv7 `MapData` method set found these relevant methods:

| Method | ARMv7 address | Observed relationship to the trailing spans |
|---|---:|---|
| `MapData::Initialize()` | `0x6B7CC` | Initializes selected scalar members; does not initialize or copy a 225-entry array |
| `MapData::indexToMatrix(int)` | `0x6B7FC` | Converts a linear index using a divisor/multiplier corresponding to a 10-column matrix; no read from either trailing span |
| `MapData::GetBaseNum(int) const` | `0x6B848` | Reads the eight base-type counters from STATE_DATA; unrelated to the 15×15 byte ranges |
| `MapData::SetRegulation(std::string const&)` | `0x6B994` | Reads the regulation header and updates internal scalar/list state; no access to the trailing spans |
| `MapData::readPackData(int) const` | `0x6BEEC` | Selects a packed resource section; not a consumer of the already extracted first-section spans |
| `MapData::LoadMapData(bool)` | `0x6C1E4` | Advances its input cursor over the two spans, then continues parsing later data; no decoded values from those spans are stored by the observed path |

This is a **negative result with a bounded scope**, not proof that the bytes are unused by the entire application. The audit covered the named MapData methods and the first-section load path; it did not exhaust every raw-buffer consumer or renderer call site in the executable.

One useful distinction: `MapData::indexToMatrix()` uses a 10-column base-index mapping. That is a separate, directly observed mapping and must not be conflated with the 15×15 dimensions read at section offsets `0x597` and `0x598`.

The two spans are byte-identical across the four supplied map files (SHA-256 of the combined 900 bytes: `bb866d655d79d5083de16e4ec01342693cd98ce462f21d443dcdc085bd6e3dc6`). Their repeated values may help identify a shared template or static table, but this alone does not establish whether they encode topology, visual data, lookup tables, or reserved data.

**Next evidence target:** inspect non-MapData consumers that receive the raw map section or its backing buffer, and compare the two spans against any separately loaded map/render/resource tables. Until such a consumer is found, keep both spans as opaque 225 × 2-byte regions; do not assign terrain, route, elevation, or signedness semantics.


### Exact-byte search across the supplied app bundle

A byte-for-byte search for the complete 900-byte block (SHA-256 `bb866d655d79d5083de16e4ec01342693cd98ce462f21d443dcdc085bd6e3dc6`) was run against every other regular file under the extracted app's `Payload` tree. It found the block only in the corresponding first sections of the other three map packs:

| File | File-relative block offset |
|---|---:|
| `trial_map.dat` | 1491 |
| `tgs2009_map.dat` | 1495 |
| `freemap.dat` | 1603 |

No exact 900-byte match was found in any other supplied bundle file. This supports that the identical block is shared specifically among these four map-pack records in the provided archive; it does not rule out transformed copies, generated runtime data, or code-level use without a byte-identical duplicate.


### Loader ownership and disposition of the 900-byte spans

A caller/callee audit narrows the negative result further:

- The only ARMv7 direct caller of `MapData::LoadMapData(bool)` is `Scene::Game::LoadMapData(bool)` at `0x37BDC`. That function constructs a temporary `MapData` object on its stack at `sp+0x50` (constructor call at `0x37B28`), initializes it, calls the loader, copies selected parsed members into the live `Game` object, then destroys the temporary object at `0x37E88` on success.
- The packed section is held as a local `std::string` at `sp+448` inside `MapData::LoadMapData`. The two 450-byte spans are skipped by advancing the string index from `0x59B` by `4 * (u8[0x597] * u8[0x598])`; no element load or store is performed for either span.
- The next read is the signed control byte at the post-span cursor. The later call to `Script::LoadMapEvent(std::string const&, int)` at `0x6D0F0` receives the same local string and that post-span cursor (`sp+0x30`). It therefore starts after the two spans; it is not passed a pointer to either span.
- The local string is destroyed before `MapData::LoadMapData` returns. The temporary `MapData` is subsequently destroyed by its caller. The caller copies known parsed members (including STATE_DATA / BASE_DATA and selected scalar/vector data), but there is no 900-byte copy or retained pointer to the skipped range in this path.
- Cross-reference search in the ARMv7 disassembly finds no other direct call to `MapData::LoadMapData`; the corresponding Game loader is the only call site.

**Conclusion, scoped to the supplied ARMv7 native loader:** the 900-byte spans are not consumed by this map-loading path and are not retained in the live Game state through the observed MapData object. They are skipped/reserved payload from the perspective of this implementation. This does not prove that no unrelated code can independently reopen a map pack and inspect the same offsets, nor does it establish what earlier/other game versions intended them to mean. The data format documentation should continue to preserve them as opaque bytes, while noting that the supplied native loader ignores them.

ARMv7 anchors: Game caller `0x37A7C–0x37EE8`; temporary MapData construction `0x37B28`; loader call `0x37BDC`; destruction `0x37E88`; span cursor advance `0x6D024–0x6D058`; post-span control read `0x6D068–0x6D074`; `Script::LoadMapEvent` call `0x6D0F0`.

The ARMv6 slice independently confirms the same ownership and cursor flow: the only direct call to `MapData::LoadMapData(bool)` is from `Scene::Game::LoadMapData(bool)` at `0x38D04`; the temporary object is constructed at `0x38C50`; the caller later destroys it at `0x39088`; the post-span cursor is passed to `Script::LoadMapEvent` at `0x6E8B4`. The two-span advance is at `0x6E7E8–0x6E834`, followed by the control-byte read at `0x6E838–0x6E848`. Thus the scoped “skipped and not retained by this loader” conclusion is consistent across ARMv6 and ARMv7.


### Whole-pack structural census — all 78 indexed sections

The existing read-only section parser was applied to every section in the four supplied indexed map packs, not just section 1. This is a byte-layout census, not proof that every section is selected by a reachable game mode.

| Pack | Sections | Tag byte `0x31` | Complete 100 × 14-byte BASE_DATA region | Complete two-span region | Mode 0 / 1 / 2 / 3 |
|---|---:|---:|---:|---:|---|
| `map.dat` | 13 | 13 | 13 | 13 | 2 / 4 / 2 / 5 |
| `trial_map.dat` | 12 | 12 | 12 | 12 | 2 / 3 / 2 / 5 |
| `tgs2009_map.dat` | 13 | 13 | 13 | 13 | 2 / 3 / 3 / 5 |
| `freemap.dat` | 40 | 40 | 40 | 40 | 38 / 1 / 1 / 0 |
| **Total** | **78** | **78** | **78** | **78** | **44 / 11 / 8 / 15** |

All 78 sections contain enough bytes for the two skipped spans and the signed control byte at dataEnd. No section failed the structural extent check.

The factor-pair frequency in the 40 Free Map sections is:

| Factors at `0x597/0x598` | Sections |
|---|---:|
| 21 × 21 | 12 |
| 30 × 30 | 11 |
| 15 × 15 | 3 |
| 21 × 30 | 2 |
| 27 × 21 | 2 |
| 18 × 18 | 1 |
| 30 × 21 | 1 |
| 27 × 27 | 1 |
| 24 × 18 | 1 |
| 21 × 27 | 1 |
| 15 × 27 | 1 |
| 15 × 30 | 1 |
| 24 × 24 | 1 |
| 27 × 30 | 1 |
| 21 × 15 | 1 |

The signed control-byte mode distribution across all 78 sections is: `map.dat` 2 mode-0, 2 mode-2, 4 mode-1, 5 mode-3; `trial_map.dat` 2 mode-0, 2 mode-2, 3 mode-1, 5 mode-3; `tgs2009_map.dat` 2 mode-0, 3 mode-2, 3 mode-1, 5 mode-3; `freemap.dat` 38 mode-0, 1 mode-1, 1 mode-2. The first BE16 payload values are separate: all 40 Free Map sections begin with `0x0006`; scenario-pack frequency counts are recorded above. Do not derive parser mode from the first BE16 payload word.

These factor pairs may resemble rectangular extents, but because the supplied native loader skips both spans and does not retain them, their domain meaning is still not established. Do not convert them into board width/height fields in the core parser.


## Correction: native post-span control byte and mode-0 cursor walk (2026-12-09)

This section supersedes earlier statements in this file that placed the parser mode byte at section offset 0x920 or derived its low-two-bit selector from the first BE16 there.

After the two spans, define:

- dataEnd = 0x59B + 4 * (u8[0x597] * u8[0x598])
- controlOffset = dataEnd
- payloadOffset = controlOffset + 1

The ARMv7 code retains the post-loop r1 = dataEnd, stores r1 + 1 as the following payload cursor, then calls std::string::operator[](r1) and applies AND #3 to that byte. ARMv6 performs the same sequence. Thus the byte at dataEnd is the signed control byte; its low two bits select the branch. Its unsigned value is used as the mode-0 prefix-byte count. The first BE16 at payloadOffset is data consumed by the selected parser, not a control word.

For mode 0, the native cursor walk is now reproduced:
1. Start at payloadOffset.
2. Consume controlByte prefix bytes. Each prefix byte is an unsigned length; advance by byte + 1. The loop processes these entries in groups of four, so mode-0 control values are multiples of four in the supplied files.
3. Consume 256 signed big-endian 16-bit values. After each value, advance by value + 2. The native implementation groups these reads as 32 groups of eight; the chained cursor is continuous across group boundaries.
4. Pass the resulting cursor to Script::LoadMapEvent.

The signed BE16 behavior is confirmed by GetBuffTo2Byte: it sign-extends the first byte and combines it with the unsigned second byte.

### Corrected mode census and mode-0 validation

| Pack | Sections | Mode 0 | Mode 1 | Mode 2 | Mode 3 |
|---|---:|---:|---:|---:|---:|
| map.dat | 13 | 2 | 4 | 2 | 5 |
| trial_map.dat | 12 | 2 | 3 | 2 | 5 |
| tgs2009_map.dat | 13 | 2 | 3 | 3 | 5 |
| freemap.dat | 40 | 38 | 1 | 1 | 0 |

All 38 mode-0 Free Map sections complete the prefix and all 256 chained BE16 reads within their section bounds. Both mode-0 sections in each of the three scenario packs also complete all 256 reads within bounds. The other sections use modes 1–3 and are not classified by this mode-0 simulator; their branch-specific cursor logic remains a separate task.

For the 15×15 first section, the control byte is at 0x91F and the first payload word at 0x920:
- map.dat / trial_map.dat / tgs2009_map.dat: control 0x05 -> mode 1; first payload BE16 0x000C.
- freemap.dat: control 0x0C -> mode 0 with 12 prefix bytes; first payload BE16 0x0006.

This explains why the earlier calculation that treated 0x920 as the mode byte produced incorrect mode classifications and cursor bounds. Preserve the actual control byte separately from the first payload word in all parsers and reports.


## Scene::Game::AddSoldier and GetSoldier — direct ARMv6/ARMv7 body comparison

The original universal Mach-O was re-extracted from the supplied archive and its ARMv6 and ARMv7 symbol bodies were compared. Both slices implement the same order and branch semantics:

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::AddSoldier(int,int,int)` | `0x13E9C–0x14080` | `0x13454–0x13638` |
| `Scene::Game::GetSoldier(int) const` | `0x13B24–0x13E98` | `0x130DC–0x13450` |

`AddSoldier(base,state,amount)` first returns unchanged for state `-1`. Otherwise it loads BASE_DATA +0x08+4*state, adds `amount`, applies the state-dependent floor (1 when BASE_DATA +0x04 equals `state`, otherwise 0), and clamps the individual base slot to 999 before storing it. It then calls `GetSoldier(state)` and compares the resulting total against 999. If the total is greater, it subtracts exactly the excess from the current base's slot.

`GetSoldier(state)` scans BASE_DATA indices 0..99, skips only rows with raw base type +0x00 equal to -1, and sums that state's soldier slot from every remaining base; this is not filtered by BASE_DATA owner. For state indices 0..3 it then scans all ARMY_DATA records 0..29 and adds +0x08 for every row whose +0x00 owner matches the requested state. No progress/movement filter is applied to that army sum. The faction-wide cap is therefore based on garrisons plus all allocated army troop counts.

After the global 999 cap, `AddSoldier` checks Game +0xA7E4 for selector 2. In this branch it reads Game +0xA698. If nonzero, the provisional ARMY_DATA +0x08 value at Game +0xABB8 is included; if zero, the army contribution is zero. If the base's resulting soldier slot plus this value exceeds 100, the base slot is replaced by `100 - armySoldiers`. This check belongs to selector-2 mode and is not gated by `SallyModeRuntimeState::isSallyBase`; the Sally byte only determines the provisional-army contribution. The 100 combined cap follows the faction-wide 999 correction.

The final dispatch-pool write at BASE_DATA +0x8C+4*state is the old pool plus the delta between the final and original soldier slot. Pending-send +0xA0 is not touched by this method. The native `state==-1` branch returns before this write.

Portable implementation: `core/game/add_soldier_runtime.hpp`, `MapRouteRuntime::applyNativeAddSoldier`, and `tests/cpp/test_add_soldier_runtime.cpp`. CI #1527 passed exact SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native groups, 52 Python tests and SDL3 CTest 3/3.


## BASE_DATA constructor writes for +0x24 and +0x30 — ARMv6/ARMv7

The original `BASE_DATA::BASE_DATA()` constructor initializes both fields to zero on every base row. ARMv7: `0x6B6C4` stores zero to `+0x24`; `0x6B6D0` stores zero to `+0x30`. ARMv6: `0x6CE78` stores zero to `+0x24`; `0x6CE84` stores zero to `+0x30`. The +0x24 member is one shared storage word reused by distinct base-type-specific logical turn-end processors; its semantic interpretation is supplied by the current base type/callsite, not by a universal wall-clock timer. `+0x30` is the Shield duration.

Portable state: `BaseRuntimeRecord::turnEndCounter24` and `shieldDuration30` both seed to zero. SetBaseUser's observed reset still writes +0x24 only when the old base is raw type 5 and clears +0x30 for every occupied base. A restored raw +0x24 can be applied through `setBaseTurnEndCounter24`.

`MapRouteRuntime::applyTurnEndFortAndGoldMine()` reuses +0x24 in the native order: owned type-5 rows increment and convert to type 1 on post-increment `>4`; owned type-6 rows increment and convert to type 7 on post-increment `>2`. Counter transfers are recorded in the corresponding state's type counters. CI #1537 passed with five new strict transition tests (339 native groups total).

## BASE_DATA matrix and world positions +0x7C..+0x88 — ARMv6/ARMv7

The missing +0x84/+0x88 source is calculated by `MapData::LoadMapData`; these floats are not bytes in the 14-byte on-disk BASE_DATA record and are not read from the skipped map-section spans.

`MapData::indexToMatrix(index)` divides the zero-based BASE_DATA index by 10 using the reciprocal constant `0x66666667`, returning:

```
column = index % 10       // BASE_DATA +0x7C
row    = index / 10       // BASE_DATA +0x80
```

Paired function entries: ARMv7 `indexToMatrix` `0x6B7FC` (constant at `0x6B828`); ARMv6 `0x6CFC0` (constant at `0x6CFEC`). In both slices `LoadMapData` walks all 100 BASE_DATA rows and stores the returned column/row before computing the world point.

The coordinate arithmetic is:

```
BASE_DATA +0x84 = float(column * 160 + 240)
BASE_DATA +0x88 = float(row * 144 + 160)
```

ARMv7 `LoadMapData`: `indexToMatrix` call `0x6C8B4`, matrix stores `0x6C8C4/0x6C8C8`, world-X float store `0x6C920`, world-Y float store `0x6C93C`. ARMv6: call `0x6E078`, matrix stores `0x6E088/0x6E08C`, world-X float store `0x6E0F4`, world-Y float store `0x6E100`. The ARMv6 VFP instructions are decoded with VFP2 enabled: `VCVT.F32.S32` followed by `VSTR` to `[base,#132]` and `[base,#136]`; the arithmetic preceding conversion matches ARMv7.

All 100 records receive these points regardless of occupancy, because the index-to-matrix/point pass is not guarded by the base-type sentinel. Representative coordinates: index 0 `(240,160)`, 9 `(1680,160)`, 10 `(240,304)`, 23 `(720,448)`, 99 `(1680,1456)`. These are exact integer-valued float coordinates.

Portable projection: `BaseNativePosition` in `BaseRuntimeState`; `MapRouteRuntime::baseNativePosition(index)`. Bomb slot-7 expiry now resolves its collected non--1 base indices into these native world points in `TurnEndReinforcementPassResult::bombAnimationPositions`. The presentation layer still owns BombAnimation resource loading and `play()`.


## Story mode-3 parser control versus the optional +0x10 scan flag

The section header byte at +0x0B is a bitfield copied into MapData +0x50A0; bit 0 clears MapData byte +0x10, disabling the separate optional scan from section offset 31 to 0x589. This is not the final parser control byte at dataEnd. The latter is read later by MapData::LoadMapData and selects the prefix parser using its low two bits; its full unsigned value is the prefix progress bound.

On the ordinary Story selector-0 path, Game::initState explicitly clears Game +0xA828 before Game::LoadMapData copies that byte to MapData +0x10, so the optional scan is skipped. Story still calls GameStart → Game::LoadMapData(true) → MapData::LoadMapData(true), and the independent final section control byte still selects mode 3 for map.dat sections 6–9. Paired PCs, bit tests, exact section dimensions/dataEnd values and the counter-versus-cursor trace: docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.

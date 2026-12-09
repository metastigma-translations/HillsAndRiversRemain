# Native m_generalDat table and AI parameter consumers

This note records the compiled-in `Scene::Game::m_generalDat` table and the direct gameplay uses of its raw columns at +0x0C and +0x10. It does not invent player-facing stat names. ARMv6 and ARMv7 were compared, including the complete static table contents.

## 1. Static object layout and table values

The symbol `Scene::Game::m_generalDat` is a read-only object in `__TEXT,__const`:

| Architecture | Symbol address | Object extent |
|---|---:|---:|
| ARMv7 | `0xFDAF0` | `0xF0` bytes |
| ARMv6 | `0xFFAF0` | `0xF0` bytes |

The extent is exactly 12 rows × 0x14 bytes. Callers index the row using the general/character ID stored in `STATE_DATA[state] +0x14`, then load fields at the row-relative offsets. Each row is five 32-bit integers:

| Row | +0x00 | +0x04 | +0x08 | +0x0C | +0x10 |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 40 | 70 | 5 | 3 |
| 1 | 1 | 60 | 90 | 10 | 2 |
| 2 | 2 | 90 | 50 | 15 | 1 |
| 3 | 3 | 0 | 80 | 24 | 4 |
| 4 | 4 | 100 | 10 | 29 | 5 |
| 5 | 5 | 30 | 80 | 34 | 6 |
| 6 | 6 | 70 | 70 | 20 | 0 |
| 7 | 0 | 45 | 50 | 21 | 3 |
| 8 | 1 | 55 | 50 | 22 | 2 |
| 9 | 2 | 80 | 50 | 23 | 1 |
| 10 | 3 | 20 | 50 | 22 | 5 |
| 11 | 7 | 80 | 50 | 0 | 0 |

All 60 integers are identical between ARMv6 and ARMv7. The object addresses differ by the expected slice layout (+0x2000). The table has no separate mutable initialization path; these are compiled-in constants.

The row index is the caller-provided general ID. Do not treat the first word of the row (+0x00) as that index: the array is already indexed by general ID, and the semantic meaning of the first word remains unassigned.

## 2. Raw column +0x0C: two native scoring consumers

The direct gameplay uses found for row +0x0C read the same integer through the general ID at STATE_DATA +0x14.

### 2.1 ComputerInroad directional weighting

`ComputerInroad(state,int&)` reads:

```
g = m_generalDat[STATE_DATA[state].generalId].int32_at(+0x0C)
```

For each eligible directional neighbor, it computes `delta = sourcePower - (neighborOwnerPower - neighborActingStatePower)`. The integer weight is:

```
if delta > 0:
    k = max(150, 100 + g)
else:
    k = max(150, 200 - g)

score += trunc_toward_zero(delta * k / 100)
```

The division is native signed integer division/truncation. This +0x0C field changes the magnitude of the directional score; it is not the final candidate score and does not directly set the number of dispatched troops. Full source/direction selection and cross-slice addresses are in [COMPUTER_AI_NOTES.md](COMPUTER_AI_NOTES.md).

### 2.2 GetImportantBase target ranking

`GetImportantBase(state)` reads the same row-relative +0x0C integer once and derives:

```
g8    = trunc_toward_zero(g / 8)
g4    = trunc_toward_zero(g / 4)
g2    = trunc_toward_zero(g / 2)
g50_2 = trunc_toward_zero((g - 50) / 2)
```

Those signed truncated values feed separate neutral-neighbor, different-team-neighbor and final candidate adjustments in the native ranking. The divisions are independent operations; do not combine them algebraically in a way that changes truncation for negative inputs. The complete score branches, static type-weight tables, candidate tie order and return behavior are in [GET_IMPORTANT_BASE_NOTES.md](GET_IMPORTANT_BASE_NOTES.md).

These two consumers establish that row +0x0C is an AI scoring input. They do not establish its source-language member name or a player-visible attribute label.

## 3. Raw column +0x10: retreat and bomb-avoidance gates

The direct +0x10 consumers use the same general-ID row but apply it in different random gates.

### 3.1 ComputerRetreat

For an owned-base candidate that has a free army slot and passes the in-flight army-count limit, `ComputerRetreat(state)` calls `Common::Random::operator()(200)` and compares the result to:

```
g = m_generalDat[generalId].int32_at(+0x10)
```

The routine continues to the source under-attack/negative-GetBaseSolPow checks only when the random value is strictly less than `g`. The threshold is not converted into a displayed percentage or clamped by this caller. The full evacuation flow is in [COMPUTER_AI_NOTES.md](COMPUTER_AI_NOTES.md), section 7.

### 3.2 ComputerAvoidBomb

At entry, `ComputerAvoidBomb(state)` obtains the same +0x10 value and builds the threshold:

```
threshold = 5 * Game[+0xA7F0] + g
randomValue = Common::Random::operator()(100)

if randomValue >= threshold:
    return without scanning Bomb targets or owned bases
```

This gate occurs before the Bomb owner/target/countdown matching and the active-owned-base evacuation scan. Its exact threshold and strict comparison are documented in [COMPUTER_AVOID_BOMB_NOTES.md](COMPUTER_AVOID_BOMB_NOTES.md).

The same raw value is used by both routines but the random bounds and surrounding conditions differ. Preserve each caller's comparison and draw order; do not collapse them into one generic escape chance.

## 4. GeneralParameter UI helpers are a separate mapping

The executable also contains methods named:

| Method | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `GeneralParameter::active(int)` | `0xBCD88` | `0xBE874` |
| `GeneralParameter::escape(int)` | `0xBCBA8` | `0xBE694` |
| `GeneralParameter::item(int)` | `0xBC9C8` | `0xBE4B4` |
| `TeamConfig::drawGeneralParameter(int,Vector2 const&)` | `0xB0484` | `0xB1F08` |
| `TeamConfig::drawGeneralParameter()` | `0xB0528` | `0xB1FB4` |

The per-general TeamConfig drawing helper calls `active(id)`, `escape(id)`, and `item(id)`, then passes their returned integers into three separate `drawParameter` rows. Each GeneralParameter helper lazily builds its own static `boost::unordered_map<int,int>` lookup table. These are separate static lookup objects; they are not direct reads of `Scene::Game::m_generalDat` row offsets +0x0C or +0x10.

The names `active`, `escape`, and `item` therefore must not be assigned to m_generalDat columns merely because the same general ID is used by both systems. The available instruction/data-flow evidence does not prove that +0x0C means “active”, +0x10 means “escape”, or that either column is directly displayed by TeamConfig.

## 5. Confirmed facts vs unresolved labels

Confirmed in both ARM slices:
- `m_generalDat` is a 12 × 0x14-byte static table, with all 60 words identical between slices.
- AI callers choose rows using STATE_DATA +0x14 and use +0x0C/+0x10 as described above.
- +0x0C affects signed integer candidate scoring in ComputerInroad and GetImportantBase.
- +0x10 gates ComputerRetreat through Random(200) and ComputerAvoidBomb through Random(100) with a difficulty-derived threshold.
- TeamConfig's active/escape/item display helpers use separate lazily initialized lookup maps.

Not established:
- the original C++ names of any of the five raw m_generalDat columns;
- the user-facing meanings of +0x0C and +0x10;
- whether the two AI fields are intended to be described as “aggression”, “escape tendency”, “initiative”, or another design concept;
- whether the other raw columns (+0x00/+0x04/+0x08) have gameplay consumers outside the paths already traced.

For porting and future notes, keep descriptive names such as `generalDataRowPlus0C` and `generalDataRowPlus10` until a string resource, runtime label, or additional native consumer establishes a stronger semantic name.


## 6. Localization and GeneralParameter display cross-check

The archive/UI naming cross-check does not establish a source or player-facing name for raw m_generalDat +0x0C or +0x10.

- The supplied English bundle has 57 `.strings` resources; none is a General, Character, or GeneralParameter stat-definition resource. The relevant general UI labels in `System.strings` are `kActivity` → “Attack”, `kRetreat` → “Defense”, and `kItem` → “Item”.
- `TeamConfig::drawGeneralParameter(int,Vector2 const&)` (ARMv7 `0xB0484`, ARMv6 `0xB1F08`) calls `GeneralParameter::active(id)`, `GeneralParameter::escape(id)`, and `GeneralParameter::item(id)`, then passes the returned integers to `drawParameter` as display rows 0, 1, and 2.
- These three helpers each lazily construct their own `boost::unordered_map<int,int>` lookup table. They do not load or index `Scene::Game::m_generalDat`. Their names and the localized strings therefore describe a separate UI lookup/display path; they are not proof that raw m_generalDat +0x0C means “Activity/Attack” or +0x10 means “Escape/Defense”.
- `drawParameter` receives a row index and an integer display value and draws the corresponding parameter graphic. No direct read of the `m_generalDat` table occurs along this display helper chain.

This cross-check strengthens the negative conclusion: the user-facing Attack/Defense/Item display labels are not directly connected to the raw AI columns by the retained call/data flow. Continue to use `generalDataRowPlus0C` and `generalDataRowPlus10`; do not rename them based on the nearby UI labels.

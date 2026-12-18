# map.dat section 1 — first Story resource event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

The original supplied archive has SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

Current-main parser blobs used on the original `map.dat`:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

The read-only pack inspector reports version1, 13 sections, header size `0x3C`, strictly increasing exclusive end offsets, final end equal to file size, and validation OK.

Section1 bounds are file offsets `[0x3C,0x1699)`, size `0x165D` (5,725 bytes). Section SHA-256: `74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598` are `15,15`. The native post-span control location is `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F` is `0x05`: low two bits select mode1; unsigned count is five prefix records.
- Prefix payload begins at `0x920`. Mode1 uses five groups of one entry each; each prefix record advances the cursor by `length+1`.
- The chained signed-BE16 table begins at section offset `0x94D`; its first signed value is `+238`, producing initial cursor `0x0A3D`.
- All 256 chained reads end at section offset `0x1237`, which is also the event-count byte offset. Event count is six.
- First descriptor begins at `0x1238`; all six descriptors and nested command vectors consume through exclusive section end `0x1699`; trailing bytes: zero.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | 0 | `0x0921` |
| 1 | 1 | `0x0921` | 12 | `0x092E` |
| 2 | 2 | `0x092E` | 6 | `0x0935` |
| 3 | 3 | `0x0935` | 8 | `0x093E` |
| 4 | 4 | `0x093E` | 14 | `0x094D` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x3C`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x1238` | `0x1274` | 9 | `00 00 00` | `c1da88fe4aa2a36a20e09952826a4666ffa75902898716ca123bdf96c88f090d` |
| 1 | 1 | `0x1287` | `0x12C3` | 46 | `00 00 00` | `bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d` |
| 2 | 4 | `0x1392` | `0x13CE` | 28 | `03 01 04` | `8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2` |
| 3 | 4 | `0x1441` | `0x147D` | 22 | `04 03 00` | `185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2` |
| 4 | 4 | `0x14DC` | `0x1518` | 4 | `04 00 00` | `f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98` |
| 5 | 4 | `0x1510` | `0x154C` | 43 | `05 04 00` | `b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09` |

Numeric event-type inventory: one type0 (event0), one type1 (event1), and four type4 records (events2–5). The raw descriptor bytes are not promoted to caller/selector proof in this structural note. Event2's `03 01 04` is especially kept opaque until the matching native selector reader is found.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, section count13, section1 file bounds/hash, 15×15 dimensions, mode1/control byte, five single-entry prefix groups and exact prefix offsets.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 values, native command hashes, exact event payload consumption to section end and zero trailing bytes.
- All six native event streams are structurally decoded; this does not establish their execution order.

**Open**
- Whether this is selected through the ordinary Story selector0 path and the exact native mapping from Story stage index to `map.dat` section index.
- Native caller routes and selector readers for type4 events2–5, including event2's raw selector byte3.
- Actual EventDataInit scheduling and RunStartScript release path for event0/type0 and event1/type1 in the Story startup transition.
- Command graphs, runtime predicates, state mutations, message/resource names and player-facing meaning for all six bodies.

## Next bounded native action

Trace the Story startup call chain that selects `map.dat` section1 and prove the event0/type0 immediate and event1/type1 deferred reservation/handoff in both ARMv6 and ARMv7. In parallel within this same active map trace, match type4 events2–5 against actual `EventCheck` callers and selector-specific readers, preserving exact PCs, arguments and caller gates. Do not assign routes from event index or raw +18..+20 bytes. Decode the nested bodies only after their callers/scheduling routes are established.

## 5. Confirmed type-4 caller route — event2 / CheckExtraEvent selector3

Event2 is descriptor file offset `0x13CE`, with type byte +1=`4`, appearance byte +6=`0`, and raw selector fields +18..+20=`03 01 04`. Its native caller is not inferred from the bytes alone: the paired ARMv6/ARMv7 `Scene::Game::SetBattle(BASE_DATA&, int)` callsite independently supplies the matching selector and owner-pair arguments.

### 5.1 CheckExtraEvent selector3 semantics

`Script::CheckExtraEvent(std::string const&, int selector, int predicateValue, int auxiliaryValue) const` dispatches selector3 at ARMv7 `0x6F918` and ARMv6 `0x71148`.

The selector3 branch:
1. Calls `Scene::Game::isBattled(predicateValue, auxiliaryValue)`; a nonzero result rejects the candidate.
2. Reads signed descriptor byte +19. It must equal either `predicateValue` or `auxiliaryValue`, unless it is sentinel value5.
3. Reads signed descriptor byte +20. It must independently equal either `predicateValue` or `auxiliaryValue`, unless it is sentinel value5.
4. Returns success only after the battle-state and both descriptor-field checks pass.

The operand detail in points 2–3 matters: the native code tests each descriptor byte against either supplied argument; it does not bind +19 only to the third argument and +20 only to the fourth. Because this descriptor contains distinct values `(1,4)`, both supplied arguments must collectively provide the pair 1 and4 (in either order), absent the sentinel path. The `isBattled` call still receives the ordered caller tuple.

### 5.2 SetBattle caller and argument provenance

`Scene::Game::SetBattle(BASE_DATA&, int)` entries and relevant sites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0x2B240` | `0x2C168` |
| `ARMY_DATA[armyIndex]` lookup | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| Compare BASE_DATA owner (`+0x04`) with ARMY_DATA owner (`+0x00`) | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| `EventCheck(4,3,armyOwner+1,baseOwner+1)` | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |
| Adjacent, distinct type-2 `EventCheck` | `0x2B2B0–0x2B2D8` | `0x2C1D8–0x2C200` |

The selector3 call is bypassed when the army owner and base owner are equal. On the differing-owner path, the third EventCheck argument is selected `ARMY_DATA[armyIndex]+0x00` owner plus1; the fourth argument is `BASE_DATA+0x04` owner plus1. The call therefore supplies an ordered owner-pair to `isBattled`, and the selector3 byte comparisons require both values1 and4 to be present in that pair (either ownership orientation).

For this section1 descriptor, a passing match requires the caller's two `owner+1` values to be `{1,4}` and `Game::isBattled(thirdArgument,fourthArgument)==false`. The event's +6 appearance byte is zero, so `IsEventAppear` succeeds immediately. Script::EventCheck still applies its normal `hasWinner()` gate before reserving the matching index.

The following call at ARMv7 `0x2B2D8` / ARMv6 `0x2C200` is `EventCheck(2,3,...)`, not another type-4 candidate; its event-type argument is2.

**Confirmed:** event2 maps to the SetBattle owner-pair / CheckExtraEvent selector3 route in both executable slices, including its unequal-owner gate, exact argument sources/order, battle-state test and descriptor comparisons.

**Open:** whether the owner pair `{1,4}` and false `isBattled` predicate occur during a live fresh Story stage0 session; whether an earlier type4 descriptor can satisfy the same search before event2; the 28-command body remains undecoded pending completion of the caller audit.

## 6. Remaining type-4 caller routes — events3,4,5

The three remaining records are matched by the paired native EventCheck/CheckExtraEvent dispatch, not by descriptor index or raw bytes alone.

### 6.1 Event3 — selector4, SetGameEnd state3

Event3 descriptor is section offset `0x1441` / file offset `0x147D`; type4, +6=0, raw +18..+20=`04 03 00`.

`CheckExtraEvent` selector4 is the native branch reached at ARMv7 `0x6F978` / ARMv6 `0x711A8`. It reads signed descriptor byte +19 and compares it with the third EventCheck argument. Descriptor byte +20 is not read by this selector.

`Scene::Game::SetGameEnd()` calls `EventCheck(4,4,3,3)` from its state3 branch:

| State3 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetGameEnd entry | `0x15CA4` | `0x167B8` |
| Test Game+0xA7EC bit3 | `0x15E4C–0x15E50` | `0x16960–0x16964` |
| Read state3 completion boolean at Game+0xA810[3] | `0x15E5C–0x15E70` | `0x16970–0x16984` |
| Call `GetSoldier(3)` | `0x15E74–0x15E80` | `0x16988–0x16994` |
| Set completion boolean true | `0x15E88–0x15EA4` | `0x1699C–0x169B8` |
| `EventCheck(4,4,3,3)` | `0x15EB0` | `0x169C4` |

The caller skips this EventCheck unless state3's A7EC bit is set, its completion boolean is false, and `GetSoldier(3)==0`. It stores the completion boolean before asking EventCheck. Event3 matches because descriptor +19 is3; +20=0 is unused by selector4. Script::EventCheck still applies the outer `hasWinner()` gate before reserving.

### 6.2 Event4 — selector4, SetGameEnd state0

Event4 descriptor is section offset `0x14DC` / file offset `0x1518`; type4, +6=0, raw +18..+20=`04 00 00`.

It uses the same selector4 reader (`0x6F978` / `0x711A8`) and matches `Scene::Game::SetGameEnd()` state0's `EventCheck(4,4,0,0)` call:

| State0 guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetGameEnd entry | `0x15CA4` | `0x167B8` |
| Test Game+0xA7EC bit0 | `0x15CB4–0x15CBC` | `0x167C4–0x167D0` |
| Read state0 completion boolean at Game+0xA810[0] | `0x15CCC–0x15CE0` | `0x167E0–0x167F4` |
| Call `GetSoldier(0)` | `0x15CE4–0x15CEC` | `0x167F8–0x16800` |
| Set completion boolean true | `0x15CF4–0x15D08` | `0x16808–0x1681C` |
| `EventCheck(4,4,0,0)` | `0x15D1C` | `0x16830` |

The caller skips the check unless state0's A7EC bit is set, its completion boolean is false, and `GetSoldier(0)==0`. It sets the completion boolean before EventCheck. Descriptor +19=0 matches the third argument0; +20=0 is not read by selector4.

### 6.3 Event5 — selector5, SetBaseUser owner change

Event5 descriptor is section offset `0x1510` / file offset `0x154C`; type4, +6=0, raw +18..+20=`05 04 00`.

`CheckExtraEvent` selector5 is the dispatch-table branch at ARMv7 `0x6F984` / ARMv6 `0x711B4`. It reads signed descriptor +19; value4 is an unconditional wildcard, otherwise it compares with the third EventCheck argument. It does not read descriptor +20.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` provides the matching call `EventCheck(4,5,newOwner,0)`:

| Guard/action | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| Check `newOwner+1 <= 5` and coordinate bounds | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| Resolve selected BASE_DATA row and test its leading sentinel | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| Compare old BASE_DATA owner against newOwner | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

The EventCheck call is bypassed if the selected BASE_DATA row has leading sentinel `-1`, or if its existing owner already equals `newOwner`. It runs only on the valid-row / actual-owner-change path. The third argument is the new owner value (not incremented); fourth argument is0. Event5's +19=4 matches selector5's wildcard; +20=0 is ignored. The same candidate still needs +6 appearance success and the outer no-winner gate.

**Confirmed:** all four section1 type4 records now have paired native caller/selector matches: event2 selector3 SetBattle owner pair; event3 selector4 SetGameEnd state3; event4 selector4 SetGameEnd state0; event5 selector5 SetBaseUser owner change.

**Open:** live state/owner values and whether each predicate is ever true during fresh Story stage0; actual event queue admission order among type4 candidates; command bodies for events2–5.

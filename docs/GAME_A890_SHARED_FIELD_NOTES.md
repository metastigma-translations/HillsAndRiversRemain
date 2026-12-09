# Game +0xA890 — shared path-search and scene-transition field

This note resolves the *operational* role of Game +0xA890 in the ComputerSendArmy route choice and documents its other confirmed consumers. It is not a permanent AI setting: the same Game word is reused by path search and several scene-transition/fade routines. ARMv6 and ARMv7 agree on the control flow.

## 1. GetBasePath writes a native path-search metric

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::GetBasePath(int,int,int)` | `0x11C58` | `0x1267C` |

`GetBasePath(sourceBase, destinationBase, state)` traverses the four directional neighbor links at BASE_DATA +0x34/+0x38/+0x3C/+0x40, applying `IsPassable` and maintaining local distance/search data for the 100-base graph. When it reaches the matching destination, it reads the destination's local distance value and writes:

```
Game[+0xA890] = localDistance[destination] + 1
```

The ARMv7 store is at `0x12114–0x12124`: it selects the local int[100] entry, loads the distance, adds one, and stores the result through Game +0xA890. ARMv6 has the equivalent write in the same function and uses a literal-pool constant `0x0000A890`.

Thus +0xA890 receives a path-search distance-like metric, with one added to the local distance value. This is a per-call scratch/result value, not an item setting, difficulty, or probability. A failed path returns -1; the ComputerSendArmy caller tests that return before using the metric.

## 2. ComputerSendArmy selects the smallest eligible path metric

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::ComputerSendArmy(int)` | `0x234CC` | `0x242E8` |

The ordinary send routine first obtains its important target through `GetImportantBase(state)`. It then scans source bases in the candidate list. For a source to be considered, the caller checks the candidate's owner/union relationship, obtains a route direction from `GetBasePath(source, target, state)`, rejects a -1 route, and validates the direction with `IsTroops(source,state,direction,1)`.

After those gates, it reads the metric written by GetBasePath from Game +0xA890 and compares it with a stack-local best metric at `sp+0x10`.

ARMv7 comparator: `0x236B0–0x236C8`.

```
currentMetric = Game[+0xA890]
if previousBest > currentMetric:
    bestSourceIndex = sourceCandidateIndex
    bestDirection = routeDirection
    previousBest = currentMetric
```

The local best metric is initialized to 100 before the second pass (the source-candidate scan has just reached its 100-entry bound). The native conditional stores are `strgt`: they run only when the old best is strictly greater than the current metric. Consequently:
- the selected ComputerSendArmy source/direction has the smallest path-search metric among candidates that pass the preceding gates;
- only path metrics below the initial sentinel 100 can replace the initial best; the comparator does not accept a metric equal to 100;
- equal metrics do not replace the earlier candidate, preserving candidate scan order;
- GetImportantBase's own signed neighbor/base score is a separate ranking step and must not be relabeled as path distance.

ARMv6 comparator: `0x244CC–0x244E4`. It loads the same `0xA890` member from a literal pool and uses the same `cmp previousBest,currentMetric` plus `strgt` conditional stores for source index, direction and best metric. The comparison and stable tie behavior match ARMv7.

This explains the observed ComputerSendArmy comparator use. It is not a standalone AI difficulty or score field: GetBasePath writes it immediately before the caller reads it. The original design reason for storing this transient result in the Game object rather than returning a second out-parameter remains unknown.

## 3. Scene initialization resets the shared word

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::GameSceneInit()` | `0x38034` | `0x391A0` |

GameSceneInit writes zero to Game +0xA890 at two initialization points in both slices. This establishes a reset at gameplay-scene initialization. It does not prove that the Game constructor globally zeroes the member before any scene initialization, nor that every caller of GetBasePath relies on this reset.

## 4. Other confirmed uses: animation/fade progress

The same member is read, incremented/decremented and reset by several process-specific update routines. These are separate consumers of the shared word; they do not imply that ComputerSendArmy is executed during a fade.

| Function / process | ARMv7 VA | ARMv6 VA | Confirmed use |
|---|---:|---:|---|
| `updateStageAnimation()` | `0x170C0` | `0x17C68` | Advances a staged YAS-animation gate, then counts down to cleanup |
| `updateFadeIn()` | `0x17314` | `0x17ED0` | Increments transition progress; dispatches the next process at the threshold |
| `updateFadeOut()` | `0x34D94` | `0x35E84` | Increments transition progress; enters end-scene routing at the threshold |
| `updateGameEnd()` | `0x12CD0` | `0x13710` | Resets +0xA890 before advancing to fade-out |
| `updateIntroduction()` | `0x175E8` | `0x181B4` | Resets +0xA890 when the introduction hands off to the next process |
| `drawStageAnimation()` | `0x3E0E8` | `0x3F3E8` | Converts +0xA890 to float / 10 and passes it to `drawBlackFade` |
| `drawFadeIn()` | `0x3E208` | `0x3F510` | Reads transition progress for `drawSpecialFade` |
| `drawWinAnimation()` | `0x3E34C` | `0x3F658` | Converts +0xA890 to float / 10 and passes it to `drawBlackFade` |

### Stage animation

While the YAS animation has not ended, `updateStageAnimation()` increments +0xA890 while its value is at most 3. On reaching 4 it advances the word to 5, makes the YAS animation visible and starts playback. After the animation reports completion, the function decrements +0xA890 while positive. At zero it closes the animation, disposes its texture, and changes the Game process. The raw integer is stage progress; it is not shown to be a duration in seconds.

### Fade-in

`updateFadeIn()` increments +0xA890 and returns while the new value is <=37. At 38 it resets the field to zero and chooses the next process/start-script/BGM path according to the Game mode selector at +0xA7E4. The threshold is based on update passes, not a proven real-time interval.

### Fade-out

`updateFadeOut()` increments +0xA890 and returns while the new value is <=38. At 39 it enters `endEventScene()` and then routes to result or game-over handling according to the end-state fields. The strict threshold matters: it is not a 38-pass completion check.

### Drawing

`drawStageAnimation()` and `drawWinAnimation()` both convert the signed integer at +0xA890 to a float and divide by 10 before calling `Scene::Base::drawBlackFade(float)`. `drawFadeIn()` uses the value in its `drawSpecialFade` arguments. These draw consumers confirm a presentation/fade use in their own processes; they do not make +0xA890 a permanent fade property.

## 5. Safe naming and limits for the port

Use a context-sensitive name instead of one permanent member name:

- During `GetBasePath → ComputerSendArmy`, refer to it as the **Game path-search metric scratch word** or `pathMetricScratch`.
- During StageAnimation/FadeIn/FadeOut, refer to it as **scene transition progress** or `sceneTransitionProgress`.

The binary has one raw Game member at +0xA890 serving both roles. These context-specific names are documentation/port labels, not recovered source member names.

Confirmed in both ARM slices:
- GetBasePath writes local destination distance +1 to +0xA890.
- ComputerSendArmy reads the just-written metric and selects the smallest metric; strict comparison preserves the earlier candidate on ties.
- GameSceneInit and transition handlers reset/reuse the same Game word.
- Stage/fade drawing consumes the same word as progress input.

Not established:
- the original source-level design rationale for sharing this word across path search and scene transitions;
- its value before GameSceneInit or in modes that do not execute that initializer;
- a conversion of its animation/fade update-pass values into fixed seconds;
- any additional semantic relationship between the path metric and the visual fade paths.

Do not turn +0xA890 into a persistent AI configuration field or a general-purpose distance property in the C++ port. Its meaning is determined by the active native call path.

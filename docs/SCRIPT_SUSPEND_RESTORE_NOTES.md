# Script suspend snapshot and deferred-event restoration

This note follows a pending EventDataInit type-1 event through the native suspend-save and suspend-load path. The instruction flow was compared in the ARMv7 and ARMv6 slices of the supplied executable. It establishes static serialization and scheduling, not a live device resume capture.

## The Script vector really contains +0x118

The Game suspend serializer asks the embedded Script object for its integer-vector snapshot, then appends that entire vector to the outer Game suspend payload.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::suspendSave entry | 0x2BBAC | 0x2CAEC |
| Call Script::getSuspendSaveData | 0x2C5EC | 0x2D52C |
| Copy returned Script vector to outer payload | 0x2C608 | 0x2D548 |
| Script::getSuspendSaveData entry | 0x712CC | 0x72AF8 |

The first four zero-based entries of the Script vector are:

| Vector entry | Script member | Serialization behavior |
|---:|---|---|
| 0 | +0x108 | Active event index, pushed directly |
| 1 | +0x10C | max(value - 1, 0); this is not a raw copy of the command cursor |
| 2 | +0x11C | Pushed directly |
| 3 | +0x118 | Pending deferred type-1 event index, pushed directly |

The push sites are ARMv7 0x71354, 0x7138C, 0x71398, 0x713A8 and ARMv6 0x72B80, 0x72BB8, 0x72BC4, 0x72BD4. At element 1 the getter subtracts one from Script +0x10C, then selects zero if the result would be negative. A portable implementation must preserve this normalization and must not serialize +0x10C as a raw integer without evidence.

## Resume restores the saved index after its initial map load

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::suspendLoad entry | 0x389E8 | 0x39BB8 |
| Call Script::setSuspendSaveData | 0x3926C | 0x3A43C |
| Call Script::getSuspendSaveData again for vector sizing | 0x39278 | 0x3A448 |
| Script::setSuspendSaveData entry | 0x70F34 | 0x72760 |

The setter consumes the saved vector in the same order:

- input word 0 -> Script +0x108;
- input word 1 -> Script +0x10C;
- input word 2 -> Script +0x11C;
- input word 3 at input pointer +0x0C -> Script +0x118.

The decisive stores are ARMv7 0x70F44, 0x70F50, 0x70F58, 0x70F60 and ARMv6 0x72770, 0x7277C, 0x72784, 0x7278C respectively. Thus the pending index is restored from the fourth vector entry exactly.

Ordering matters. suspendLoad restores the saved stage index before GameStart(true). That GameStart performs an initial map load and can initialize a fresh Script event list; afterward setSuspendSaveData overwrites the Script fields with the saved snapshot, including +0x118. The following getSuspendSaveData call is used to measure the restored vector size and advance the pointer to the next saved block; it does not clear or reserve the pending index.

There is no ScriptStackClear between this setter and the ordinary RunStartScript restore calls described below. A later GameStart(false) in one special process-1 fallback is an exception and is covered separately.

## RunStartScript transfers the pending index through ReserveScript

RunStartScript is ARMv7 0x70CD0 / ARMv6 0x724FC. It reads Script +0x118; if the value is not -1, it calls ReserveScript(index) and then stores -1 back to +0x118. It writes byte Script +0xB48 = 1 unconditionally and returns. It does not call ScriptFunc or EventCtrl inline.

ReserveScript behaves differently depending on whether an event is already active:

- If Script +0x108 == -1, the pending event becomes active in +0x108; the routine resets +0x10C to 0 and +0x110/+0x11C to -1. The idle activation path is ARMv7 0x70C60–0x70C84, with a matching ARMv6 path.
- If Script +0x108 != -1, the active event is retained and the pending index is put in the first free slot of the 16-entry queue at Script +0xC8..+0x104. The existing active script continues first; the restored deferred event waits for ScriptFuncEnd to promote the queue.

ReserveScript entry is ARMv7 0x709CC / ARMv6 0x721F4. The active-event test is at ARMv7 0x709D4 / ARMv6 0x721FC. Queue-full handling follows a separate native fallback and is not equivalent to normal insertion into a free queue slot.

## Why the suspend vector stores the cursor one command behind

This is not a raw checkpoint of the current in-memory execution state. The native serializer stores one less than Script +0x10C and omits both active operation-control fields; the resulting runtime effect is command replay as described below:

- Script +0x110 (current command/wait state) is not pushed into the suspend vector and is not restored by setSuspendSaveData.
- Script +0x114 (the opcode-28 wait countdown) is also not pushed/restored.
- The vector stores max(Script +0x10C - 1, 0) as element 1. The setter writes that value directly back to +0x10C; it does not add one.

On the resume path covered here, GameStart(true) has already reloaded the map and called LoadMapEvent. That calls ScriptStackClear, which sets Script +0x110=-1. setSuspendSaveData leaves that value untouched. The ordinary RunStartScript restore calls then set Script +0xB48=1. ScriptFunc consequently enters its normal command dispatch path with state -1 and reads the restored +0x10C as the command-vector index.

Therefore, when a command had already advanced the in-memory cursor before yielding, the saved cursor points back to that same command. The first resumed ScriptFunc dispatch re-runs it; it does not continue its old +0x110 wait state or preserve the remaining +0x114 countdown. The effect is a restart of the currently yielded command from its beginning. When the saved cursor was still zero, clamping keeps it at zero and the first command is started normally.

### Native examples that prove the replay behavior

| Command | Before suspension | What is absent from the saved vector | First resumed dispatch |
|---|---|---|---|
| Opcode 1 generalMessageScript | Queues EventText, sets +0x110=0, increments +0x10C and returns 1 | +0x110 | Cursor rewind points back to the same general-message command; it queues the EventText again |
| Opcode 18 effectScript with byte +10 nonzero | Starts the effect, sets +0x110=18, increments +0x10C and returns 1 | +0x110 | Cursor rewind points back to effectScript; the effect command is run again from its start |
| Opcode 20 fadeScript | Initializes fade data, increments +0x10C, sets +0x110=20 and returns 1 | +0x110 | The same fade command is re-dispatched and its initialization resets progress |
| Opcode 21 flashScript | Initializes flash, increments +0x10C, sets +0x110=21 and returns 1 | +0x110 | The same flash command is re-dispatched |
| Opcode 22 toneScript when its wait flag is nonzero | Initializes tone, increments +0x10C, sets +0x110=22 and returns 1 | +0x110 | The same tone command is re-dispatched and its progress is initialized again |
| Opcode 23 shakeScript when its wait flag is enabled and duration is nonzero | Increments +0x10C, sets +0x110=23 and returns 1 | +0x110 | The same shake command is re-dispatched |
| Opcode 24 mapScrollScript | Initializes scroll, increments +0x10C, sets +0x110=24 and returns 1 | +0x110 | The same scroll command is re-dispatched |
| Opcode 28 waitScript | Increments +0x10C, sets +0x110=28, stores 2 × argument at +0x114 and returns 1 | Both +0x110 and +0x114 | The same wait command is re-dispatched; its full 2 × argument wait is initialized again, not the pre-suspend remainder |

The individual handler cursor/state writes are documented in the opcode sections of docs/MAP_EVENT_NOTES.md. These examples cover the native handlers that explicitly advance the cursor and yield. The serializer's cursor-minus-one rule is shared by the whole Script snapshot, not selected per opcode.

Synchronous handlers return zero; ScriptFunc increments +0x10C in its common postamble and can continue dispatching subsequent commands during the same EventCtrl call. A still-active ScriptFunc invocation normally remains active across GameScene updates because it reached a handler/state that yielded. The suspend rewind targets the command that most recently yielded, not an arbitrary earlier synchronous command that had already been consumed within that same call.

**Porting consequence:** do not “fix” the saved cursor by adding one after setSuspendSaveData. That would skip the native re-dispatch of the last yielded command. Also do not preserve a stale +0x110/+0x114 wait state on this resume path: those fields are deliberately absent from the Script suspend vector, and the saved command is reinitialized instead.


## Which restored processes reach EventCtrl

The four suspendLoad RunStartScript sites and their branches are:

| Saved process | ARMv7 call | ARMv6 call | Restored path |
|---:|---:|---:|---|
| 18 | 0x392BC | 0x3A48C | RunStartScript, then Result pre-suspend transfer and toResultScene |
| 1 | 0x394AC | 0x3A67C | Set process 1, then RunStartScript; a selector/stage-mask fallback may reload the map |
| 5 or 6 | 0x39534 | 0x3A704 | RunStartScript, then set process 5 / restore BaseSelectInfo |
| 7–9, 12–17, or generic default | 0x39630 | 0x3A838 | RunStartScript, restore dialog state and set process 9 |

For the ordinary GameScene-returning branches (process 1 when no fallback reload occurs, process 5/6, and the generic process-9 restore), the first later GameScene update calls EventCtrl before checking isRun and before dispatching the restored process. EventCtrl calls ScriptFunc first. Therefore:

- if RunStartScript activated the pending event because +0x108 was -1, the next EventCtrl/ScriptFunc pass can begin it;
- if a saved active event already occupied +0x108, ScriptFunc continues that event and the deferred type-1 event remains queued until ScriptFuncEnd promotes it.

This preserves the distinction between restoring a pending index and executing it. RunStartScript only reserves; it does not dispatch the nested command list.

The saved-process-18 branch is different in how it restores the embedded Result view, but it does return to the existing Game scene. After RunStartScript it restores Result pre-suspend/suspend data and calls Game::toResultScene(), which sets Game process 18 and calls Result::show; it does not switch Manager to a separate Result scene. Process 18 still enters GameScene's normal EventCtrl path on later eligible updates. The corrected order and its consequences are detailed below.

## Process-1 fallback can clear the reservation and re-derive it

One non-obvious edge exists in the saved-process-1 branch. After RunStartScript at ARMv7 0x394AC / ARMv6 0x3A67C, a nonzero mode selector checks the restored stage index against the 29..36 mask 0xBF. If that gate fails, the same branch calls GameStart(false) (ARMv7 0x394F8; ARMv6 0x3A5A8), then GameSceneInit and sets process 2.

That later GameStart(false) runs the normal LoadMapData(true) path. LoadMapEvent therefore calls ScriptStackClear, clearing the just-reserved active/queued Script state and +0x118, then parses the selected map section again. The stage index was restored before the initial GameStart(true), and this fallback does not change it before the second GameStart, so the same section is loaded. In the supplied corpus each type-1 descriptor has immediate appearance (+6=0); EventDataInit can therefore reconstruct the section's pending +0x118 slot again. The original reservation does not survive as the same queue entry: the type-1 candidate is re-derived during the reload and awaits a later normal RunStartScript transition caller.

This fallback is not the ordinary successful process-1 resume path and should not be generalized to all suspend resumes.

## Restored processes without an immediate RunStartScript call

Saved process values 0, 2, 3 and 4 take GameStart/GameSceneInit restoration paths without a direct RunStartScript call; the restored +0x118 remains in Script until a later transition caller handles it, if that path reaches one. Saved processes 10/11 and 19–21 route through Result/GameOver/Ending/Congraturation paths without the generic RunStartScript call. Do not assert immediate reservation for those saved process values.

## Scope

This is an ARMv6/ARMv7 static reconstruction of the Script vector, pending-index transfer, active-versus-queued ReserveScript behavior, process-18 Result dispatch ordering, and yielded-command replay. It establishes the native control-flow path by which the restored type-1 event is processed while Game remains in process 18, subject to the ordinary GameScene outer dialog gate and EventCtrl scheduling. It is not a live suspend/resume capture and does not prove that every resource's conditional type-1 appearance fields qualify.

The sequential Story mode-3/control-7-or-11 loader blocker remains a separate unresolved issue; this suspend path does not repair it.

## Saved process 18 — the Result display is Game process 18, not a separate Manager scene

The special saved-process-18 branch in Game::suspendLoad is a restore of the embedded Result view inside the existing Scene::Game object. It does not switch Manager to a separate Scene::Result object.

1. suspendLoad calls RunStartScript before transferring the saved Result context: ARMv7 0x392BC; ARMv6 0x3A48C. Any restored pending type-1 index is therefore moved into the active Script slot or queued behind an already-active Script event.
2. It calls Result::setPreSuspendSaveData with the first saved Result-vector word (ARMv7 0x392D4; ARMv6 0x3A4A4). The setter writes that word to Result +0xC74. The Result getter serializes +0xC74 as vector element 0; this is the item index used by Result::createItemText / Result::show, not a Script event index.
3. Game::toResultScene runs (ARMv7 entry 0x34AB4; ARMv6 0x35BA0). It disposes the attack-animation textures, initializes Result data and sets Game process 18 (ARMv7 setProcess call 0x34DA4; ARMv6 0x35DA4). It then calls the embedded Result::show (ARMv7 0x34D58; ARMv6 0x35E38). Result is located at Game +0x24DC. This routine does not call Manager::setNextScene and does not call LoadMapEvent or ScriptStackClear.
4. suspendLoad then calls Result::setSuspendSaveData with the remaining three Result-vector words (ARMv7 0x392EC; ARMv6 0x3A4BC). Those restore Result UI flags; they do not write the Script object. Result::getSuspendSaveData contains four words: Result +0xC74, byte +0xC94, byte +0xC8B, and byte +0xC9C. The separate pre-suspend setter consumes word 0; the suspend setter consumes the remaining three.

### Why the restored Script still executes while Game is on Result process 18

GameScene's dispatch order is unchanged for process 18. In both slices it performs the outer dialog guard, skips EventCtrl only for process 8, calls EventCtrl, checks Script::isRun, and only then dispatches the selected process handler:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| GameScene entry | 0x387C8 | 0x3998C |
| EventCtrl call | 0x38810 | 0x399D4 |
| isRun call | 0x38818 | 0x399DC |
| process-18 updateResult dispatch | 0x38974 | 0x39B34 |

Consequently, on each eligible GameScene update after process18 has been restored:
- EventCtrl gets its normal opportunity to run ScriptFunc first, even though the selected Game process is 18.
- If Script is active, GameScene then observes isRun()==true and returns before calling Game::updateResult (process 18 is not the process-20 exception). The embedded Result screen remains in its process-18 state while the event script executes through EventCtrl on later updates.
- If the restored active Script event exists, it continues first. A pending +0x118 event was already queued behind it by RunStartScript and is promoted through ScriptFuncEnd. If no active event existed, ReserveScript activated the pending event directly and EventCtrl runs it.
- Once the active event and any queued events have completed, isRun becomes false and a later GameScene update reaches Game::updateResult, which calls the embedded Result::update().

The outer GameScene dialog guard can delay entry to EventCtrl for an update when updateDialog reports an active dialog (unless the Game selector is 5); that does not change the process-18/EventCtrl ordering once the guard permits the normal path. Result's own embedded TextWindow state is separate from Script's active-event queue.


### Process-18 drawing does not invoke the ordinary Script overlay

The process-18 GameSceneDraw case draws the embedded Result view and then jumps directly to the draw epilogue. It bypasses the common Script/dialog drawing calls:

| Draw operation | ARMv7 | ARMv6 |
|---|---:|---:|
| GameSceneDraw entry | 0x3E3F4 | 0x3F? (see note below) |
| Result::draw call | 0x3E528 | 0x3F83C |
| Branch after Result::draw | 0x3E52C → 0x3E640 | 0x3F840 → 0x3F954 |
| Common Script::DrawEventCtrl | 0x3E59C | 0x3F8B0 |
| Common Game::drawDialog | 0x3E5B4 | 0x3F8C8 |

The process-18 branch does not fall through to Script::DrawEventCtrl or Game::drawDialog. This is distinct from the update path: GameScene still invokes EventCtrl for process 18, and an active script can advance, but the normal Script event overlay/dialog draw path is not called by that process-18 draw branch. Do not claim that Script-generated EventText is visibly overlaid on Result based only on the fact that EventCtrl advances; Result::draw has its own internal UI, and their interaction has not been captured live.

ARMv6 GameSceneDraw is reached from Game::draw at 0x3F9B0. The process-18 Result branch is the call at 0x3F83C and branch at 0x3F840; the common overlay calls are at 0x3F8B0 and 0x3F8C8. The entry address for the ARMv6 GameSceneDraw body is the branch target from Game::draw and is not needed to establish this call ordering.

### Draw order — Script UI is drawn after the embedded Result view

The Game renderer's process switch has a dedicated process-18 Result draw call. After the process-specific draw branch returns, it calls Script::DrawEventCtrl() unconditionally, then optionally draws the Game dialog. Both slices preserve that order:

| Draw operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::draw entry | 0x3E658 | 0x3F960 |
| embedded Result::draw | 0x3E528 | 0x3F83C |
| Script::DrawEventCtrl | 0x3E59C | 0x3F8B0 |
| Game::drawDialog (conditional) | 0x3E5B4 | 0x3F8C8 |

The process18 arm calls Result::draw on the subobject at Game +0x24DC, then branches to the common draw tail. The common tail passes Game +0x04 (the embedded Script object) to Script::DrawEventCtrl. Thus Result draws first and Script's own dialogue/effect/fade/tone overlays draw afterwards in the same Game::draw call. This confirms overlay ordering on Result in both architectures; it is not merely inferred from the update path.

This draw ordering does not guarantee that a message is present on every frame: Script::DrawEventCtrl and the Message/Select controllers still apply their own state and visibility checks. It does establish that process18 does not suppress Script drawing and that script visuals can be composited after the embedded Result view.

### What happens after the Result process finishes

Result::toNextStage is driven by the Result UI/update sequence. For selector 0, it records the relevant Story completion flag in SaveData::Stage and NewStage, then sets the Result fade-out byte +0xC8B and clears Result +0xC74. Game::updateResult continues calling Result::update and waits for Game byte +0x3165 before disposing the Result display and choosing the next Game flow.

For the ordinary Story selector-0 path, if Game +0xA7E0 is not 9, updateResult increments the stage index and calls GameStart(false) (ARMv7 0x38758; ARMv6 0x39908). That reload goes through LoadMapEvent/ScriptStackClear and replaces the Script event state with the next section's EventDataInit result. If the stage index is 9, updateResult changes to process 21 and starts Congraturation instead of reloading the map. The branch for selector 1 calls Manager::setNextScene(2) (ARMv7 0x3872C; ARMv6 0x398DC); other selector paths have their own result/scene transitions.

Because GameScene blocks Game::updateResult while Script::isRun is true, the restored active/queued Script sequence gets processed before these Result-completion branches can run. Thus the process-18 branch does not abandon the pending type-1 event merely because it restores a Result display. On the normal GameScene path, it is released and executed by EventCtrl while process 18 remains selected; after the Script queue drains, the Result process can continue. A subsequent Story GameStart(false), if any, then clears/rebuilds the Script state as part of loading the next map.

This is a static ARMv6/ARMv7 control-flow conclusion, not a live UI capture. It depends on GameScene reaching the ordinary process-18 path (including passing the outer dialog gate), and on ReserveScript's normal available-slot behavior; queue-full fallback remains the separately documented native exceptional path.
# Script suspend snapshot and deferred-event restoration

This note follows a pending EventDataInit type-1 event through the native suspend-save and suspend-load path. The instruction flow was compared in the ARMv7 and ARMv6 slices of the supplied executable. It establishes static serialization and scheduling, not a live device resume capture.

## Script vector prefix and outer-vector call sites

The Game suspend serializer asks the embedded Script object for its integer-vector snapshot, then appends that entire vector to the outer Game suspend payload.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Game::suspendSave entry | 0x2BBAC | 0x2CAEC |
| Call Script::getSuspendSaveData | 0x2C5EC | 0x2D52C |
| Copy returned Script vector to outer payload | 0x2C608 | 0x2D548 |
| Script::getSuspendSaveData entry | 0x712CC | 0x72AF8 |

The four entries below are only the **prefix** of the Script component; they are not the complete vector length. The complete fixed 72-word layout and paired getter/setter field map are in the final section of this note.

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
| process-18 updateResult dispatch | 0x38974 | 0x39B38 |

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
| GameSceneDraw entry | 0x3E3F4 | 0x3F708 |
| Result::draw call | 0x3E528 | 0x3F83C |
| Branch after Result::draw | 0x3E52C → 0x3E640 | 0x3F840 → 0x3F954 |
| Common Script::DrawEventCtrl | 0x3E59C | 0x3F8B0 |
| Common Game::drawDialog | 0x3E5B4 | 0x3F8C8 |

The process-18 branch does not fall through to Script::DrawEventCtrl or Game::drawDialog. This is distinct from the update path: GameScene still invokes EventCtrl for process 18, and an active script can advance, but the normal Script event overlay/dialog draw path is not called by that process-18 draw branch. Do not claim that Script-generated EventText is visibly overlaid on Result based only on the fact that EventCtrl advances; Result::draw has its own internal UI, and their interaction has not been captured live.

ARMv6 GameSceneDraw entry is 0x3F708; Game::draw branches to it at 0x3F9B0. The process-18 Result branch is the call at 0x3F83C and branch at 0x3F840; the common overlay calls are at 0x3F8B0 and 0x3F8C8.

### Process-18 draw branch bypasses Script overlays

The process-18 GameSceneDraw case draws the embedded Result view and then jumps directly to the draw epilogue. It bypasses the common Script/dialog drawing calls:

| Draw operation | ARMv7 | ARMv6 |
|---|---:|---:|
| GameSceneDraw entry | 0x3E3F4 | 0x3F708 |
| Result::draw call | 0x3E528 | 0x3F83C |
| Branch after Result::draw | 0x3E52C → 0x3E640 | 0x3F840 → 0x3F954 |
| Common Script::DrawEventCtrl (bypassed) | 0x3E59C | 0x3F8B0 |
| Common Game::drawDialog (bypassed) | 0x3E5B4 | 0x3F8C8 |

Therefore the restored Script event can execute through EventCtrl while process18 is selected, but the normal Script-generated EventText/effect/fade/tone overlay is not drawn by this process-18 branch. Do not claim that Script dialogue is visibly composited over the Result view from the update path alone. Result::draw has its own internal UI; their live visual interaction has not been captured.

This corrects the former statement that Result::draw falls through to the common Script overlay tail. That control-flow interpretation was wrong; the direct branch to the draw epilogue proves the bypass.

### What happens after the Result process finishes

Result::toNextStage is driven by the Result UI/update sequence. For selector 0, it records the relevant Story completion flag in SaveData::Stage and NewStage, then sets the Result fade-out byte +0xC8B and clears Result +0xC74. Game::updateResult continues calling Result::update and waits for Game byte +0x3165 before disposing the Result display and choosing the next Game flow.

For the ordinary Story selector-0 path, if Game +0xA7E0 is not 9, updateResult increments the stage index and calls GameStart(false) (ARMv7 0x38758; ARMv6 0x39908). That reload goes through LoadMapEvent/ScriptStackClear and replaces the Script event state with the next section's EventDataInit result. If the stage index is 9, updateResult changes to process 21 and starts Congraturation instead of reloading the map. The branch for selector 1 calls Manager::setNextScene(2) (ARMv7 0x3872C; ARMv6 0x398DC); other selector paths have their own result/scene transitions.

Because GameScene blocks Game::updateResult while Script::isRun is true, the restored active/queued Script sequence gets processed before these Result-completion branches can run. Thus the process-18 branch does not abandon the pending type-1 event merely because it restores a Result display. On the normal GameScene path, it is released and executed by EventCtrl while process 18 remains selected; after the Script queue drains, the Result process can continue. A subsequent Story GameStart(false), if any, then clears/rebuilds the Script state as part of loading the next map.

This is a static ARMv6/ARMv7 control-flow conclusion, not a live UI capture. It depends on GameScene reaching the ordinary process-18 path (including passing the outer dialog gate), and on ReserveScript's normal available-slot behavior; queue-full fallback remains the separately documented native exceptional path.


## Result completion and next-map Script replacement

This closes the transition after the process18 Result display. The important completion flag is an alias between the Game and embedded Result object:

- Result is embedded at Game +0x24DC.
- Game +0x3165 is exactly (Game +0x24DC) + 0xC89, i.e. Result +0xC89.
- Game::updateResult reads it as the completion gate only after calling Result::update.

### Fade-out and completion flag

When the embedded Result view is shown:
- ARMv7 Result::show entry 0x538F8; ARMv6 0x54C70.
- Both slices explicitly set Result +0xC89=0 and Result +0xC8A=0 during show. They initialize the Result fade-out progress +0xC90 to zero and the fade-out state +0xC8B to zero as part of the wider reset.
- Result::toNextStage (ARMv7 0x53B80; ARMv6 0x54F00) records the current Story completion in SaveData::Stage and SaveData::NewStage where required, then sets +0xC8B=1 and clears the pending reward-item field +0xC74 to -1. This starts the Result fade-out path.

Result::update dispatches to Result::updateFadeOut when +0xC8B is nonzero:
- ARMv7 Result::update 0x540C0; ARMv6 0x55458.
- ARMv7 updateFadeOut 0x52394; ARMv6 0x536F8.
- Each updateFadeOut call increments Result +0xC90.
- When the incremented value is <=36, it returns without signaling completion.
- Once it exceeds 36, it tests Result +0xC8A. Embedded toResultScene called Result::show, which set +0xC8A=0; therefore this path sets Result +0xC89=1 and returns. The nonzero +0xC8A branch instead calls Manager::setNextScene(1), which is not the embedded process18 configuration.

Game::updateResult calls Result::update, then reads Game +0x3165. Since this byte aliases Result +0xC89, updateResult remains pending until Result::updateFadeOut has advanced past 36 and sets +0xC89=1. The check is not an unrelated Game flag.

### Non-final Story stage: old Script state is replaced synchronously by the next map load

For selector 0 and current Story stage index other than 9, Game::updateResult takes this sequence:

1. Calls Result::update, sees Result +0xC89 complete, then calls Result::dispose. ARMv7 updateResult entry 0x386A4; ARMv6 entry 0x39854. The completion read is ARMv7 0x386C0 (Game +0x3165) / ARMv6 0x39870.
2. Increments Game +0xA7E0 by one and clears Game +0xA84C to zero:
   - ARMv7 0x38744–0x38750;
   - ARMv6 0x398F0–0x39900.
3. Calls GameStart(false):
   - ARMv7 call 0x38758;
   - ARMv6 0x39908.
4. GameStart first calls initState(), then calls Game::LoadMapData(true), regardless of the false boolean passed to GameStart:
   - ARMv7 GameStart 0x37F10; initState call 0x37F28; LoadMapData(true) call 0x37F34.
   - ARMv6 GameStart 0x39064; initState call 0x3907C; LoadMapData(true) call 0x39088.
5. Game::LoadMapData constructs/initializes MapData, copies the incremented Game +0xA7E0 stage index to MapData +0x04, and calls MapData::LoadMapData(true):
   - ARMv7 Game::LoadMapData 0x37A7C; MapData call 0x37BDC.
   - ARMv6 Game::LoadMapData 0x38B90; MapData call 0x38D2C.
6. MapData's selected section load calls Script::LoadMapEvent. That loader invokes ScriptStackClear, sets Script +0x11C=-1, calls ScriptInit, then runs EventDataInit for every new descriptor (ARMv7 LoadMapEvent 0x74010; ARMv6 0x75854). This is the exact replacement boundary for the previous process18 Script active/queue state.
7. During EventDataInit on the new section, qualifying type-0 records immediately call ReserveScript; qualifying type-1 records write their index to Script +0x118. In the supplied data, all type-0/type-1 records have +6=0. Other event types undergo their own existing initialization behavior.
8. After GameStart returns, updateResult resets transition/game UI fields, calls GameSceneInit (ARMv7 0x387A0 / ARMv6 0x39950), loads the stage texture, sets process 0, and shows IntroductionText for the incremented stage (ARMv7 process0 0x387B4 / ARMv6 0x39964).

The same GameScene invocation that called updateResult had already performed EventCtrl at its entry, before dispatching process18. The synchronous GameStart/map-load path therefore creates new Script reservations after that update's EventCtrl call. It does not execute new EventDataInit events inline. On the next eligible GameScene update:
- EventCtrl runs first and can dispatch any type-0 event that LoadMapEvent reserved immediately;
- if Script is active, isRun then prevents process0 Introduction update until the active event/queue drains;
- a type-1 event remains pending in +0x118 until a later RunStartScript transition caller releases it. For the Story path, updateStageAnimation is one such direct caller after its stage-animation completion path (unless selector 5); the earlier caller inventory documents the exact gate.

Thus the old process18 script list is not continued into the next Story map. The next map's LoadMapEvent calls ScriptStackClear and rebuilds its active queue and deferred start slot from the new map records. New type-0 scripts can start on the first EventCtrl after the transition; type-1 scripts wait for a later RunStartScript call.

### Final Story stage index 9 is a separate branch

If Game +0xA7E0 equals 9 after the Result completion gate:
- Game::updateResult sets process 21 and calls Congraturation::show with the Game +0xA854 ten-integer result array (ARMv7 setProcess call 0x386FC / show 0x38714; ARMv6 0x398AC / show 0x398C4).
- It does not increment the stage index.
- It does not call GameStart(false), LoadMapData, LoadMapEvent or ScriptStackClear in this branch.
- The process18 Script queue has already been drained before updateResult can run, because GameScene's isRun guard returns before process dispatch whenever the Script controller is active.

Selector 1 is also separate: after disposing Result, updateResult calls Manager::setNextScene(2) (ARMv7 0x3872C; ARMv6 0x398DC). Neither branch should be described as loading the next Story map.

This is static ARMv6/ARMv7 order, not a live Result-to-next-stage screen capture. If the incremented non-final stage selects one of the known mode-3/control-7-or-11 sections, the existing loader non-advancing blocker is encountered synchronously during GameStart(false); the Result-to-map transition does not repair or bypass it.


## Non-final Story resume: process0 Introduction → FadeIn → MapView → StageAnimation → type-1 release

The post-Result new-map path has a deterministic process sequence in both executable slices. This section follows how immediate type-0 events interact with IntroductionText and where the new map's deferred type-1 event is released.

### 1. GameStart returns into process 0 after creating the new map's Script event list

On the non-final selector-0 Story route, Game::updateResult increments Game +0xA7E0 and calls GameStart(false). That synchronously calls initState, LoadMapData(true), MapData::LoadMapData and Script::LoadMapEvent. LoadMapEvent clears/reinitializes Script and runs EventDataInit across the new map's descriptors: type 0 + appearance success -> ReserveScript immediately; type 1 + appearance success -> store one event index at Script +0x118.

After GameStart returns, updateResult runs GameSceneInit, sets process0 and shows IntroductionText for the incremented stage. All supplied type0/type1 records use byte +6=0, so their appearance succeeds in this corpus.

The updateResult call is itself the process18 handler, which is reached only after that GameScene invocation already called EventCtrl. Therefore the just-created type0 reservation cannot execute in that same invocation.

### 2. First eligible GameScene update gives type0 EventCtrl priority over IntroductionText

The relevant GameScene order is outer dialog/flag gates -> EventCtrl -> isRun -> process handler dispatch.

On the first eligible update after the new LoadMapEvent, EventCtrl/ScriptFunc can activate and execute the type0 event reserved during EventDataInit. If Script remains active, isRun returns true and GameScene exits before process0 updateIntroduction. After the Script queue drains, a later GameScene update reaches process0.

Thus the new map's immediate type0 events run before IntroductionText advances. They can delay the introduction, but they are not executed inline by EventDataInit.

### 3. process0 IntroductionText completes and selects process2

Scene::Game::updateIntroduction():
- ARMv7 entry 0x175E8; calls IntroductionText::update at 0x175FC and IntroductionText::isEnd at 0x17604.
- ARMv6 entry 0x181B4; calls IntroductionText::update at 0x181C8 and IntroductionText::isEnd at 0x181D0.

While isEnd is false, it returns and remains process0. When true, it calls Game::createTexture(), sets process2, resets Game +0xA890 to zero and returns: ARMv7 createTexture 0x17614, setProcess(2) 0x17620, clear +0xA890 0x1762C; ARMv6 createTexture 0x181E0, setProcess(2) 0x181EC, clear +0xA890 0x181F8.

### 4. process2 FadeIn for Story selector0 builds MapView and selects process4

Scene::Game::updateFadeIn increments Game +0xA890 each call. If the incremented value is <=37, it remains in process2. Once it exceeds 37, it resets +0xA890 to zero and branches on Game +0xA7E4. Selector3 releases +0x118 through RunStartScript and sets process9; selector2 sets process1 then releases +0x118; selector1 prepares its separate MapView path; selector0 sets process4 and calls MapView::init. The selector0 branch does not call RunStartScript.

Addresses: ARMv7 updateFadeIn entry 0x17314; threshold compare/store 0x17370–0x17378; selector0 setProcess(4) 0x17430–0x1743C; MapView::init 0x174E0. ARMv6 entry 0x17ED0; threshold compare/store 0x17F2C–0x17F34; selector0 setProcess(4) 0x17FEC–0x17FF8; MapView::init 0x1809C.

The +0xA890 value here is the FadeIn transition counter, distinct from the timer counters previously discussed.

### 5. process4 MapView for selector0 loads the stage animation and selects process3

Scene::Game::updateMapView first updates MapView::forward and checks its local active byte at Game +0x43A1. If that byte is zero it returns. On the Story selector0 branch it sets process3, reads the current stage index Game +0xA7E0, opens that stage's YAS animation and loads its texture into the Game animation object at Game +0x4514.

Addresses: ARMv7 updateMapView entry 0x17188; selector0 test 0x1720C; setProcess(3) 0x17218; animation resource/open call 0x17244; loadTexture call 0x17250. ARMv6 entry 0x17D38; selector0 test 0x17DBC; setProcess(3) 0x17DC8; animation open 0x17DF4; loadTexture 0x17E00.

This is the Story selector0 route. Other selectors have separate stage-index masks and can call RunStartScript directly; do not merge those branches with selector0.

### 6. process3 StageAnimation completion releases the new type1 slot

Scene::Game::updateStageAnimation updates the YAS animation and advances its local Game +0xA890 phase. It first advances to phase4, makes the animation visible and starts playback. Once isPlayEnd becomes true, it decrements the local completion countdown; while the countdown remains positive it returns. When it reaches zero, it closes/disposes the animation, sets process1, then calls Script::RunStartScript unless Game +0xA7E4 equals5.

Addresses: ARMv7 function entry 0x170C0; isPlayEnd 0x170D8; completion branch 0x17128; close/dispose 0x1714C/0x17154; setProcess(1) 0x17160; selector check 0x1716C; RunStartScript 0x17178; final Animation::update 0x17180. ARMv6 entry 0x17C68; isPlayEnd 0x17C80; completion branch 0x17CD0; close/dispose 0x17CF4/0x17CFC; setProcess(1) 0x17D08; selector check 0x17D14; RunStartScript 0x17D20; final Animation::update 0x17D28.

Story selector0 is not5, so the call reaches RunStartScript on this normal path. That transfers the new map's pending type1 index from Script +0x118 into ReserveScript and clears +0x118. The call occurs after the current GameScene EventCtrl invocation; therefore the newly reserved type1 script first runs at the next eligible GameScene EventCtrl pass. If a prior event were still active, ReserveScript would queue it, but process3 can only reach this completion path when isRun allowed process dispatch.

### 7. process1 PreEvent then waits for EventText; no duplicate type1 release

Scene::Game::updatePreEvent(): ARMv7 entry 0x1754C; EventText::update at 0x17560; byte Game +0xBE0 gate at 0x17564; Story selector0 goes to toStartAnimation at 0x175E0 after the EventText completion path. ARMv6 entry 0x18114; EventText::update at 0x18128; byte gate at 0x1812C; Story selector0 goes to toStartAnimation at 0x181A8.

toStartAnimation itself calls RunStartScript only when Game +0xA7E4 == 1 (ARMv7 0x151C4; ARMv6 0x15C9C). For Story selector0 it skips that internal call. Thus the type1 event released by updateStageAnimation is not released a second time when the subsequent EventText completes and toStartAnimation runs.

The complete non-final Story order is:

updateResult -> GameStart(false) -> LoadMapEvent/EventDataInit -> process0 Introduction (after type0 Script queue drains) -> process2 FadeIn -> process4 MapView -> process3 StageAnimation -> RunStartScript releases type1 -> process1 PreEvent/EventText -> toStartAnimation (no second release for selector0).

This is static control-flow evidence in both slices, not a live screen capture. It applies only if the selected map section loads successfully. The known sequential Story mode-3/control-7-or-11 loader blocker prevents this sequence from being reached on the affected supplied stage indexes; this sequence does not bypass that blocker.
## Complete Script suspend component — fixed 72-word layout

**Status: Confirmed in both ARMv6 and ARMv7.** `Script::getSuspendSaveData()` appends exactly 72 signed 32-bit vector elements on every call. `reserve(100)` is only a capacity reservation; it does not set the vector size to 100. The field-push sequence contains no data-dependent length branch. All 16 event queue slots are included, including their native empty-slot sentinel values.

| Local vector word | Native Script source | Encoding / meaning established by code |
|---:|---|---|
| 0 | `+0x108` | Active event index, raw int32 |
| 1 | `+0x10C` | `max(value - 1, 0)`; yielded-command replay cursor |
| 2 | `+0x11C` | Raw int32 |
| 3 | `+0x118` | Pending deferred type-1 event index, raw int32 |
| 4–22 | `+0x120, +0x124, …, +0x168` | 19 consecutive raw int32 words |
| 23–30 | `+0x14, +0x18, …, +0x30` | 8 consecutive raw int32 words |
| 31–50 | `+0x78, +0x7C, …, +0xC4` | 20 consecutive raw int32 words, copied in two ten-word runs |
| 51 | `+0x0C` | Signed byte load (`LDRSB`), sign-extended to int32 in the vector; restore writes the low byte with `STRB` |
| 52 | `+0x10` | Raw int32 |
| 53 | `+0xB44` | Raw int32 |
| 54 | `+0x754` | `VCVT.S32.F32(float32 * 100.0)`; conversion truncates toward zero |
| 55 | `+0x758` | `VCVT.S32.F32(float32 * 100.0)`; conversion truncates toward zero |
| 56–71 | `+0xC8, +0xCC, …, +0x104` | All 16 pending-event queue slots, raw int32 values including empty sentinels |

Count check: `4 + 19 + 8 + 20 + 5 + 16 = 72` words. The final queue field is `Script +0x104`; the next byte after the Script component is not part of this vector.

### Getter construction and ARM address map

`Script::getSuspendSaveData() const` is ARMv7 `0x712CC` / ARMv6 `0x72AF8`. Both slices:

- construct an empty `std::vector<int>`;
- call `reserve(100)` at ARMv7 `0x71348` / ARMv6 `0x72B74`;
- append the four-word prefix (V7 push sites `0x71354`, `0x7138C`, `0x71398`, `0x713A8`; V6 `0x72B80`, `0x72BB8`, `0x72BC4`, `0x72BD4`);
- append the 19 raw words `+0x120..+0x168`, the eight words `+0x14..+0x30`, and the 20 words `+0x78..+0xC4`;
- append the five scalar/conversion entries 51–55;
- append all 16 queue slots `+0xC8..+0x104`.

The 19-word run uses direct `push_back` calls (ARMv7 `0x713BC–0x714DC`; ARMv6 `0x72BE4–0x72D04`). The eight-word run is direct (ARMv7 `0x71674–0x71754`; ARMv6 `0x72E90–0x72F80`). The 20-word area is copied in two fixed ten-word passes over `+0x78..+0xC4` (ARMv7 loop setup/body `0x714E4–0x7198C`; ARMv6 `0x72D10–0x731B8`). The five scalar entries use ARMv7 `0x71538–0x715CC` / ARMv6 `0x72D58–0x72DF8` (the first ARMv6 signed-byte load is at `0x72D64`). The 16 queue slots are copied in two fixed eight-slot passes (ARMv7 `0x715D8–0x71850` plus its paired continuation; ARMv6 `0x72E04–0x731B8`).

The vector returned by the getter therefore has a stable size of 72; the value 100 passed to `reserve` is not part of the serialized format.

### Setter consumes the same 72 words in the same logical order

`Script::setSuspendSaveData(int*)` is ARMv7 `0x70F34` / ARMv6 `0x72760`. It restores all 72 entries to the source offsets above:

| Input words | Restore destination | ARMv7 store/load region | ARMv6 store/load region |
|---:|---|---:|---:|
| 0–3 | `+0x108`, `+0x10C`, `+0x11C`, `+0x118` | `0x70F40–0x70F60` | `0x7276C–0x7278C` |
| 4–22 | `+0x120..+0x168` | `0x70F64–0x71000` | `0x72790–0x7282C` |
| 23–30 | `+0x14..+0x30` | `0x71004–0x71024` | `0x72830–0x72850` |
| 31–50 | `+0x78..+0xC4` | `0x71028–0x71054` | `0x72854–0x72880` |
| 51–55 | `+0x0C`, `+0x10`, `+0xB44`, `+0x754`, `+0x758` | `0x71058–0x710B4` | `0x72884–0x728E0` |
| 56–71 | `+0xC8..+0x104` | `0x710B8–0x710D4` | `0x728E4–0x72900` |

The two float values are restored in the reverse direction: signed int32 → `VCVT.F32.S32` → divide by `100.0` → store float32 at `+0x754/+0x758`. The byte at `+0x0C` is written with `STRB`; because the getter sign-extends the original byte, the original eight bits survive the round trip. The queue restore writes all 16 slots, not only occupied entries.

The 20-word range at Script +0x78..+0xC4 is the substitution array used by GetExpressionVariable type 6 and written by opcode 5 / expressionScript action 6; see the native producer/consumer analysis in MAP_EVENT_NOTES.md. Its suspend words are local Script-vector indices 31..50. The 19-word +0x120..+0x168 range has a confirmed visual-state mapping in `MAP_EVENT_NOTES.md` (opcodes 20–22):
- words 4–10: Fade direction, style, RGB, progress and target duration at `+0x120..+0x138`;
- words 11–15: Flash countdown and RGBA at `+0x13C..+0x14C`;
- words 16–22: Tone direction, duration, RGBA and progress at `+0x150..+0x168`.

The portable owner is `ScriptEventRuntimeSnapshot::visualEffects` (`ScriptVisualEffectSnapshot`); the outer-payload adapter restores all nineteen values as signed int32 without interpreting update-pass counts as milliseconds or rendered frames. This preserves the three visual state machines but does not implement their drawing renderer or host-side update scheduling. The eight-word +0x14..+0x30 range is raw in this vector-layout table, but its owner is independently identified by the EventFlag native audit: `Script::EventFlag` group 0 is exactly eight words at Script +0x14 (see `MAP_EVENT_NOTES.md`, “Event flag storage and opcode 4”). The suspend adapter restores local Script words 23–30 into `ScriptEventRuntimeSnapshot::eventFlags.group0`; this does not restore group 1 (+0x34) or group 2 (+0x38..+0x74), which are outside this 72-word component.

The setter receives a pointer to the first Script word and has no separate vector-length argument. The outer loader must therefore position that pointer at the start of a complete 72-word Script block. The caller-side offset/advance is documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.

### Fields deliberately absent from this component

`Script +0x110` (current command/wait state), `+0x114` (wait countdown), and `+0xB48` (RunStartScript reservation marker) are not among the 72 pushed words and are not written by this setter. The existing cursor-minus-one/replay analysis above remains applicable: the restored command is re-dispatched from its beginning rather than resuming the old wait-state countdown. No semantics are assigned here to the 19-word `+0x120..+0x168` group, the eight-word `+0x14..+0x30` group, or the 20-word `+0x78..+0xC4` group beyond their exact serialized offsets.


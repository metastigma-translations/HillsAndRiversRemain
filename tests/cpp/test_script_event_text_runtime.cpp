#include "../../core/script/script_event_text_runtime.hpp"
#include "../../core/events/event_text_page_queue.hpp"
#include "../../core/events/native_event_text_animation.hpp"
#include "../../core/events/event_text_pointer_gesture.hpp"
#include "../../core/events/event_text_seek_bar.hpp"
#include "../../core/resources/item_localization.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testNativeEventTextAnimationFadesThreeLineScalarsAndBobsEveryEightUpdates() {
    events::NativeEventTextAnimation animation;
    animation.setLineCount(2u);
    const auto first = animation.lineFade(0u);
    if (!expect(events::NativeEventTextAnimation::kNativePageIndicatorSourceX == 112
                    && events::NativeEventTextAnimation::kNativePageIndicatorSourceY == 112
                    && events::NativeEventTextAnimation::kNativePageIndicatorBaseX == 332
                    && events::NativeEventTextAnimation::kNativePageIndicatorWidth == 16
                    && events::NativeEventTextAnimation::kNativePageIndicatorHeight == 16
                    && first.has_value()
                    && *first == 0.0F
                    && !animation.pageIconVisible()
                    && animation.pageIndicatorY() == 139
                    && animation.updatesUntilIndicatorToggle() == 8u,
                "a new EventText owner starts the three scalar fade slots at the inferred zero seed")) {
        return false;
    }

    for (int update = 0; update < 14; ++update) {
        animation.update(false);
    }
    const auto penultimate = animation.lineFade(0u);
    const auto secondLine = animation.lineFade(1u);
    const auto thirdSlot = animation.allLineFadeValues()[2];
    if (!expect(penultimate.has_value() && secondLine.has_value()
                    && *penultimate >= 0.97F && *penultimate < 1.0F
                    && *secondLine >= 0.97F && *secondLine < 1.0F
                    && thirdSlot >= 0.97F && thirdSlot < 1.0F
                    && !animation.pageIconVisible(),
                "all three native scalar slots advance by 0.07 even when only two lines are currently rendered")
        || !expect(animation.pageIndicatorY() == 140
                        && animation.updatesUntilIndicatorToggle() == 2u,
                    "the native +0x18C indicator offset toggles after eight update calls")) {
        return false;
    }

    animation.update(false);
    if (!expect(animation.lineFade(0u) == std::optional<float>{1.0F}
                    && animation.lineFade(1u) == std::optional<float>{1.0F}
                    && animation.pageIconVisible(),
                "the 15th update clamps the active line values and opens the page-icon visibility gate")) {
        return false;
    }

    animation.update(false);
    if (!expect(animation.pageIndicatorY() == 139
                    && animation.updatesUntilIndicatorToggle() == 8u,
                "the page-indicator offset toggles back after 16 total update calls")) {
        return false;
    }

    // changeText only replaces the Texture vector; no writer resets +0x1C8.
    // Changing the current line count therefore preserves all three values.
    animation.setLineCount(3u);
    if (!expect(animation.lineCount() == 3u
                    && animation.lineFade(2u) == std::optional<float>{1.0F}
                    && animation.pageIconVisible()
                    && animation.pageIndicatorY() == 139,
                "changing a message/page line vector preserves the EventText-level fade array and 8-frame phase")) {
        return false;
    }
    animation.setLineCount(0u);
    animation.setLineCount(1u);
    if (!expect(animation.lineFade(0u) == std::optional<float>{1.0F}
                    && animation.pageIconVisible(),
                "ending and replacing the text vector does not reset the shared EventText fade values")) {
        return false;
    }

    events::NativeEventTextAnimation bypassedAnimation;
    bypassedAnimation.setLineCount(3u);
    bypassedAnimation.update(
        events::NativeEventTextAnimation::shouldBypassFade(4));
    return expect(bypassedAnimation.allLineFadeValues() ==
                      events::NativeEventTextAnimation::LineFadeValues{
                          {1.0F, 1.0F, 1.0F}}
                      && bypassedAnimation.pageIconVisible(),
                  "EventData word zero >1 reaches the native instant-visible +0x30 branch")
        && expect(!events::NativeEventTextAnimation::shouldBypassFade(0)
                      && !events::NativeEventTextAnimation::shouldBypassFade(1)
                      && events::NativeEventTextAnimation::shouldBypassFade(2)
                      && events::NativeEventTextAnimation::shouldBypassFade(-1),
                  "the native CMP/BLS condition is an unsigned 32-bit comparison against one");
}

bool testEventTextPointerGestureMirrorsNativeButtonDownCancelUp() {
    events::EventTextPointerGesture gesture;
    if (!expect(!gesture.begin(false) && !gesture.active(),
                "native Button.down is not entered when touchBegin starts outside the button")) {
        return false;
    }
    if (!expect(gesture.begin(true) && gesture.active() && !gesture.cancelled(),
                "touchBegin inside the native Log rectangle enters Button.down")) {
        return false;
    }
    gesture.move(true);
    if (!expect(gesture.active() && !gesture.cancelled(),
                "touchMove inside preserves the pressed button state")) {
        return false;
    }
    gesture.move(false);
    if (!expect(gesture.active() && gesture.cancelled(),
                "touchMove outside invokes native Button.cancel")) {
        return false;
    }
    gesture.move(true);
    if (!expect(!gesture.end(true) && !gesture.active(),
                "moving back inside cannot reactivate a cancelled press before touchEnd")) {
        return false;
    }

    (void)gesture.begin(true);
    gesture.move(true);
    return expect(gesture.end(true) && !gesture.active(),
                  "touchEnd inside after an uncancelled Button.down invokes the Log action")
        && expect(!gesture.end(true),
                  "one native button release can activate at most once");
}

bool testNativeEventTextSeekBarOpensClosesAndAutoHides() {
    events::NativeEventTextSeekBar seekBar;
    seekBar.open();
    if (!expect(seekBar.visible()
                    && seekBar.sliderValue() == 1.0F
                    && seekBar.command() ==
                        events::NativeEventTextSeekBar::kOpenCommand
                    && seekBar.offset() == 0
                    && seekBar.alpha() == 0.0F,
                "Log button starts the native seek-bar open sequence")) {
        return false;
    }

    for (int frame = 0; frame < 20; ++frame) seekBar.update();
    if (!expect(seekBar.visible() && seekBar.offset() == 40
                    && seekBar.alpha() == 0.0F,
                "seek-bar opens vertically by two units per frame for 20 frames")) {
        return false;
    }
    seekBar.update();
    if (!expect(seekBar.offset() == 42 && seekBar.alpha() == 0.1F,
                "the 21st frame clamps offset to 42 and advances alpha by native 0.1")) {
        return false;
    }

    for (int frame = 0; frame < 8; ++frame) seekBar.update();
    if (!expect(!seekBar.fullyOpen() && seekBar.alpha() > 0.8F,
                "native seek-bar fade-in advances by 0.1 over each frame")) {
        return false;
    }
    seekBar.update();
    if (!expect(seekBar.fullyOpen() && seekBar.alpha() == 1.0F
                    && seekBar.offset() == 42,
                "the tenth alpha update clamps to one and enters idle-visible state")) {
        return false;
    }

    for (int frame = 0; frame < 90; ++frame) seekBar.update();
    if (!expect(seekBar.command() ==
                    events::NativeEventTextSeekBar::kIdleCommand
                    && seekBar.idleFrames() == 90 && seekBar.visible(),
                "seek-bar remains visible through 90 idle frames")) {
        return false;
    }
    if (!expect(!seekBar.selectAt(341.0F, 117.0F, 224.0F, 5u).has_value()
                    && seekBar.idleFrames() == 0,
                "touchSeekBar resets +0x2C before rejecting the exclusive right edge")) {
        return false;
    }
    if (!expect(seekBar.selectAt(117.0F, 117.0F, 224.0F, 5u) ==
                    std::optional<std::size_t>{0}
                    && seekBar.idleFrames() == 0,
                "a native Slider touch resets the +0x2C idle-frame counter")) {
        return false;
    }
    for (int frame = 0; frame < 90; ++frame) seekBar.update();
    if (!expect(seekBar.idleFrames() == 90 && seekBar.visible(),
                "slider interaction grants a fresh 90-frame idle window")) {
        return false;
    }
    seekBar.update();
    if (!expect(seekBar.command() ==
                    events::NativeEventTextSeekBar::kClosedCommand
                    && seekBar.idleFrames() == 0,
                "the 91st idle frame triggers native automatic hide")) {
        return false;
    }

    int closeFrames = 0;
    while (seekBar.visible() && closeFrames < 140) {
        seekBar.update();
        ++closeFrames;
    }
    return expect(!seekBar.visible() && seekBar.offset() == 0
                      && seekBar.alpha() == 0.0F
                      && seekBar.sliderValue() == 0.0F
                      && seekBar.command() ==
                          events::NativeEventTextSeekBar::kIdleCommand,
                  "native close sequence fades alpha before collapsing the 42-unit offset and preserves the last slider value")
        && expect(closeFrames == 30,
                  "native close uses ten 0.1 alpha steps then twenty 2-unit collapse steps");
}

bool testNativeEventTextSeekBarUsesSliderPositionToSelectRecord() {
    events::NativeEventTextSeekBar seekBar;
    const auto first = seekBar.selectAt(117.0F, 117.0F, 224.0F, 5u);
    const auto second = seekBar.selectAt(117.0F + 224.0F * 0.2F,
                                         117.0F, 224.0F, 5u);
    const float priorValue = seekBar.sliderValue();
    const auto rightEdge = seekBar.selectAt(341.0F, 117.0F, 224.0F, 5u);
    const auto leftOutside = seekBar.selectAt(116.0F, 117.0F, 224.0F, 5u);

    events::NativeEventTextSeekBar singleRecordBar;
    singleRecordBar.open();
    for (int frame = 0; frame < 30; ++frame) singleRecordBar.update();
    singleRecordBar.update();
    singleRecordBar.update();
    singleRecordBar.update();
    const int priorIdleFrames = singleRecordBar.idleFrames();
    const auto singleRecord =
        singleRecordBar.selectAt(117.0F, 117.0F, 224.0F, 1u);

    return expect(first == std::optional<std::size_t>{0}
                      && second == std::optional<std::size_t>{1}
                      && priorValue == 0.25F,
                  "native slider maps the left and 20-percent positions to EventData indices 0 and 1")
        && expect(!rightEdge.has_value() && !leftOutside.has_value()
                      && seekBar.sliderValue() == priorValue,
                  "slider rejects out-of-range positions without changing its selected value")
        && expect(priorIdleFrames == 3 && !singleRecord.has_value()
                      && singleRecordBar.idleFrames() == 0
                      && singleRecordBar.sliderValue() == 1.0F,
                  "native touchSeekBar resets its idle timer before the single-record index guard");
}

bool testNativeEventTextPageQueueGroupsThreeNSStringLines() {
    events::NativeEventTextPageQueue queue;
    queue.load("first\nsecond\nthird\nfourth");

    const auto* first = queue.currentPage();
    if (!expect(queue.pageCount() == 2u
                    && first != nullptr
                    && first->lines.size() == 3u
                    && first->lines[0].text == "first"
                    && first->lines[1].text == "second"
                    && first->lines[2].text == "third",
                "native EventText queue groups its first three NSString line ranges")) {
        return false;
    }

    if (!expect(queue.hasNextPage()
                    && queue.currentPageIndex() == 0u
                    && queue.advance()
                    && queue.currentPageIndex() == 1u
                    && !queue.hasNextPage()
                    && !queue.advance(),
                "native page queue advances only while another three-line segment exists")) {
        return false;
    }

    const auto* last = queue.currentPage();
    return expect(last != nullptr
                      && last->lines.size() == 1u
                      && last->lines[0].text == "fourth",
                  "last incomplete native page is retained as a one-line segment");
}

bool testNativeEventTextPageQueuePreservesCRLFBlankLines() {
    const auto pages =
        events::splitNativeEventTextPages("first\r\n\r\nthird\nfourth\nfifth");
    return expect(pages.size() == 2u
                      && pages[0].lines.size() == 3u
                      && pages[0].lines[0].text == "first"
                      && pages[0].lines[1].text.empty()
                      && pages[0].lines[2].text == "third",
                  "a standalone native CRLF range occupies one empty line in the three-line page")
        && expect(pages[1].lines.size() == 2u
                      && pages[1].lines[0].text == "fourth"
                      && pages[1].lines[1].text == "fifth",
                  "line count after a CRLF blank line continues across page boundaries");
}

bool testNativeEventTextPageQueueMatchesNSStringTrailingLineRules() {
    const auto trailing = events::splitNativeEventTextPages("last\n");
    const auto empty = events::splitNativeEventTextPages("");
    const auto blankLines = events::splitNativeEventTextPages("\n\n");

    return expect(trailing.size() == 1u
                      && trailing[0].lines.size() == 1u
                      && trailing[0].lines[0].text == "last",
                  "a trailing line terminator does not synthesize another NSString line range")
        && expect(empty.size() == 1u
                      && empty[0].lines.size() == 1u
                      && empty[0].lines[0].text.empty(),
                  "an empty NSString still creates one empty line range")
        && expect(blankLines.size() == 1u
                      && blankLines[0].lines.size() == 2u
                      && blankLines[0].lines[0].text.empty()
                      && blankLines[0].lines[1].text.empty(),
                  "consecutive LF terminators preserve each real blank NSString line");
}

bool testNativeEventTextPageTransitionUsesNativeEightFrameStepAndMinusEightyGate() {
    events::NativeEventTextPageTransition transition;
    if (!expect(!transition.active() && !transition.tick(),
                "native page transition is idle until touchEnd begins it")) {
        return false;
    }
    if (!expect(transition.begin() && transition.active()
                    && transition.counter() == 0,
                "touchEnd starts the page transition at counter zero")) {
        return false;
    }
    if (!expect(!transition.begin(),
                "a second touch cannot restart an active page transition")) {
        return false;
    }

    for (std::size_t frame = 0; frame < 10u; ++frame) {
        if (!expect(!transition.tick()
                        && transition.counter() ==
                            -8 * static_cast<std::int32_t>(frame + 1u),
                    "native page transition remains active through counter -80")) {
            return false;
        }
    }
    if (!expect(transition.active() && transition.counter() == -80,
                "the native threshold comparison is strict at exactly -80")) {
        return false;
    }
    if (!expect(transition.tick()
                    && !transition.active()
                    && transition.counter() == 0
                    && !transition.tick(),
                "the eleventh eight-unit tick passes -80 and releases the next page")) {
        return false;
    }

    (void)transition.begin();
    (void)transition.tick();
    transition.reset();
    return expect(!transition.active() && transition.counter() == 0
                      && !transition.tick(),
                  "EventText end/detach resets an in-flight transition countdown");
}

bool testNativeEventTextPageQueueRecognizesUnicodeLineTerminators() {
    const std::string text =
        "one\xE2\x80\xA8two\xC2\x85three\ffour";
    const auto pages = events::splitNativeEventTextPages(text);
    return expect(pages.size() == 2u
                      && pages[0].lines.size() == 3u
                      && pages[0].lines[0].text == "one"
                      && pages[0].lines[1].text == "two"
                      && pages[0].lines[2].text == "three",
                  "NSString Unicode line and paragraph separators count as line ranges")
        && expect(pages[1].lines.size() == 1u
                      && pages[1].lines[0].text == "four",
                  "form-feed is also preserved as a native line boundary");
}

bool testShowStoresModeAndMapWithoutClearingRecords() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 23);
    runtime.addEventText({{{0, 7, -1, 4}}});
    runtime.addEventText({{{1, 9, 3, 5}}});

    const auto countBefore = runtime.recordCount();
    runtime.show(5, 23);
    return expect(countBefore == 2 && runtime.recordCount() == 2,
                  "EventText::show does not clear or reconstruct the EventData vector")
        && expect(runtime.modeSelector() == 5 && runtime.mapIndex() == 23,
                  "show stores the current native mode selector and map index")
        && expect(runtime.currentRecordCursor() == 2,
                  "show selects vector.size() as the next/current record cursor")
        && expect(runtime.cachedNameFaceKey() == 3,
                  "same map index does not invalidate the cached face/name key");
}

bool testShowInvalidatesNameCacheOnlyWhenMapIndexChanges() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 8);
    runtime.addEventText({{{1, 2, 7, 3}}});
    runtime.show(3, 8);
    const auto sameMapKey = runtime.cachedNameFaceKey();
    runtime.show(3, 9);
    return expect(sameMapKey == 7 && runtime.cachedNameFaceKey() == -1,
                  "changing map index invalidates the cached name/face key")
        && expect(runtime.recordCount() == 1
                      && runtime.currentRecordCursor() == 1,
                  "map change leaves records intact and moves cursor to existing vector size");
}

bool testAddAppendsFourRawWordsAndRunsChangeOnBack() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 6, 12}}});
    const auto record = runtime.record(0);
    return expect(record == std::optional<script::NativeEventDataRecord>{
                      script::NativeEventDataRecord{{1, 20, 6, 12}}},
                  "addEventText stores the exact four int32 EventData words")
        && expect(runtime.recordCapacity() >= 1
                      && runtime.currentRecordCursor() == 0,
                  "push_back preserves vector storage and change(back()) selects the appended record")
        && expect(runtime.cachedWords() ==
                      script::NativeEventDataRecord{{1, 20, 6, 12}}
                      && runtime.cachedNameFaceKey() == 6,
                  "change(back()) mirrors the raw words and field-2 name cache key");
}

bool testEventTextSkipAdvancesOneExistingRecordAndKeepsVectorStable() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(5, 23);
    runtime.addEventText(script::ScriptEventTextArguments{{10, 11, 12, 13}});
    runtime.addEventText(script::ScriptEventTextArguments{{20, 21, 22, 23}});
    runtime.addEventText(script::ScriptEventTextArguments{{30, 31, 32, 33}});
    const auto count = runtime.recordCount();
    const auto capacity = runtime.recordCapacity();

    // EventText::skip increments the native cursor once, then change() selects
    // the corresponding EventData. It does not erase the vector or copy rows.
    const auto first = runtime.touchSeekBar(0u);
    const auto next = runtime.skipToNextRecord();
    if (!expect(first && next
                    && next.selectedIndex == std::optional<std::size_t>{1u}
                    && runtime.currentRecordCursor() == std::optional<std::size_t>{1u}
                    && runtime.cachedWords() == script::NativeEventDataRecord{{20, 21, 22, 23}},
                "native EventText::skip advances to the next existing EventData record")) {
        return false;
    }
    const auto last = runtime.skipToNextRecord();
    if (!expect(last && last.selectedIndex == std::optional<std::size_t>{2u}
                    && runtime.currentRecordCursor() == std::optional<std::size_t>{2u},
                "a second native skip selects the last EventData record")) {
        return false;
    }
    const auto end = runtime.skipToNextRecord();
    return expect(!end
                      && end.status == script::ScriptEventTextStatus::record_index_out_of_range
                      && end.selectedIndex == std::optional<std::size_t>{3u}
                      && runtime.currentRecordCursor() == std::optional<std::size_t>{3u},
                  "native EventText::skip retains its one-past-end cursor after the final record")
        && expect(runtime.recordCount() == count
                      && runtime.recordCapacity() == capacity
                      && runtime.record(0u) == script::NativeEventDataRecord{{10, 11, 12, 13}}
                      && runtime.record(2u) == script::NativeEventDataRecord{{30, 31, 32, 33}},
                  "EventText skip never mutates or resizes the EventData vector");
}

bool testTouchSeekBarSelectsWithoutMutatingOrResizingVector() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    runtime.addEventText({{{0, 11, -1, 2}}});
    runtime.addEventText({{{1, 12, 8, 3}}});
    const auto before = runtime.records();
    const auto count = runtime.recordCount();
    const auto selected = runtime.touchSeekBar(0);
    const auto after = runtime.records();

    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == 0
                      && runtime.currentRecordCursor() == 0,
                  "touchSeekBar selects the requested EventData vector element")
        && expect(runtime.recordCount() == count && before == after,
                  "touchSeekBar does not edit or resize the selected raw record vector")
        && expect(runtime.cachedWords() ==
                      script::NativeEventDataRecord{{0, 11, -1, 2}}
                      && runtime.cachedNameFaceKey() == -1,
                  "selecting a record runs change() and refreshes the four raw cached words");
}

bool testTouchSeekBarRejectsInvalidIndexWithoutMutation() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    runtime.addEventText({{{0, 1, 2, 3}}});
    const auto before = runtime.cachedWords();
    const auto selected = runtime.touchSeekBar(1);
    return expect(selected.status ==
                      script::ScriptEventTextStatus::record_index_out_of_range,
                  "seek-bar index outside the logical EventData vector is rejected")
        && expect(runtime.currentRecordCursor() == 0
                      && runtime.cachedWords() == before
                      && runtime.recordCount() == 1,
                  "invalid selection cannot mutate the native record cache or vector");
}

bool testEndClearsLogicalSizeButRetainsCapacityCursorAndCache() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 33);
    runtime.addEventText({{{1, 2, 9, 4}}});
    runtime.show(1, 33);
    const auto capacity = runtime.recordCapacity();
    const auto cursor = runtime.currentRecordCursor();
    const auto cached = runtime.cachedWords();
    const auto key = runtime.cachedNameFaceKey();

    runtime.end();
    return expect(runtime.recordCount() == 0
                      && runtime.recordCapacity() == capacity,
                  "EventText::end sets logical size to zero without releasing vector capacity")
        && expect(runtime.currentRecordCursor() == cursor
                      && runtime.cachedWords() == cached
                      && runtime.cachedNameFaceKey() == key,
                  "end does not reset cursor + cache fields outside its native write set");
}

bool testSkipableFlagIsOwnedAndSnapshotRestored() {
    script::ScriptEventTextRuntime source;
    source.show(1, 29);
    source.setSkipable(true);
    source.addEventText({{{0, 4, 2, 1}}});
    const auto snapshot = source.copyState();

    script::ScriptEventTextRuntime restored;
    restored.restoreState(snapshot);
    const bool restoredBeforeSkipEnd =
        snapshot.skipable && restored.skipable();
    restored.skipEnd();
    return expect(restoredBeforeSkipEnd,
                  "EventText skip flag mirrors the imported Script::isSkipable value")
        && expect(!restored.skipable() && source.skipable(),
                  "native EventText::skipEnd clears only the active object's +0x1B4 flag")
        && expect(restored.recordCount() == 1
                      && restored.record(0) ==
                          std::optional<script::NativeEventDataRecord>{
                              script::NativeEventDataRecord{{0, 4, 2, 1}}},
                  "skipEnd leaves the corresponding raw EventData record untouched");
}

bool testEventTextRuntimeImplementsInjectedTextCommandSink() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    script::ScriptEventTextArguments arguments{{0, 4, -1, 7}};
    runtime.addEventText(arguments);
    return expect(runtime.recordCount() == 1
                      && runtime.record(0) ==
                          std::optional<script::NativeEventDataRecord>{
                              script::NativeEventDataRecord{{0, 4, -1, 7}}},
                  "ScriptEventTextRuntime can directly receive opcode 0/1 sink arguments");
}

bool testEventTextResolvesCurrentNameIdAndMapOverride() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 10, 12}}});

    const auto resolution = runtime.resolveCurrentNameId();
    const auto raw = runtime.record(0);
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::resolved
                      && resolution->rawLookup.selectedKey ==
                          std::optional<events::EventNameIdKey>{
                              events::EventNameIdKey{1, 29}}
                      && resolution->rawLookup.nameId ==
                          std::optional<std::int32_t>{9}
                      && resolution->finalNameId ==
                          std::optional<std::int32_t>{12}
                      && resolution->overrideApplied,
                  "current EventText record resolves map-29 raw ID 9 and its native 9-to-12 override")
        && expect(raw == std::optional<script::NativeEventDataRecord>{
                            script::NativeEventDataRecord{{1, 20, 10, 12}}}
                      && runtime.cachedWords() ==
                          script::NativeEventDataRecord{{1, 20, 10, 12}},
                  "name-ID resolution is derived and leaves the four raw EventData words untouched");
}

bool testEventTextCurrentResolutionTracksSeekBarSelection() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 9);
    runtime.addEventText({{{0, 7, 8, 0}}});  // Free Map (1,9): raw vector ID 7 -> final 13
    runtime.addEventText({{{1, 8, 9, 0}}});  // Free Map (1,9): raw vector ID 8 -> final 15

    const auto current = runtime.resolveCurrentNameId();
    const auto firstByIndex = runtime.resolveNameIdAt(0);
    if (!expect(current.has_value()
                    && current->finalNameId == std::optional<std::int32_t>{15}
                    && firstByIndex.has_value()
                    && firstByIndex->finalNameId == std::optional<std::int32_t>{13},
                "per-record name-ID derivation uses field2 first and field1 override separately")) {
        return false;
    }

    const auto selected = runtime.touchSeekBar(0);
    const auto afterSelection = runtime.resolveCurrentNameId();
    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == std::optional<std::size_t>{0}
                      && afterSelection.has_value()
                      && afterSelection->rawLookup.nameId ==
                          std::optional<std::int32_t>{7}
                      && afterSelection->finalNameId ==
                          std::optional<std::int32_t>{13},
                  "current name-ID resolution follows the record selected by touchSeekBar");
}

bool testEventTextPreservesUnregisteredNetworkNameIdKey() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(5, 32);
    runtime.addEventText({{{0, 100, 1, 0}}});

    const auto resolution = runtime.resolveCurrentNameId();
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::unregistered_key
                      && resolution->rawLookup.selectedKey ==
                          std::optional<events::EventNameIdKey>{
                              events::EventNameIdKey{5, 32}}
                      && !resolution->rawLookup.nameId.has_value()
                      && !resolution->finalNameId.has_value(),
                  "EventText selector 5 keeps the absent (5,32) key instead of aliasing Free Map (1,32)");
}

bool testEventTextNegativeField2ReturnsNoNameBeforeDictionaryLookup() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(5, 32);
    runtime.addEventText({{{0, 100, -1, 0}}});

    const auto resolution = runtime.resolveCurrentNameId();
    return expect(resolution.has_value()
                      && resolution->rawLookup.status ==
                          events::EventNameIdLookupStatus::no_name
                      && resolution->rawLookup.nameId ==
                          std::optional<std::int32_t>{-1}
                      && resolution->finalNameId ==
                          std::optional<std::int32_t>{-1},
                  "negative EventData field2 returns the native no-name sentinel before missing mode-5 lookup");
}

bool testEventTextNameIdResolutionRequiresCurrentOwnedRecordAndModeMap() {
    script::ScriptEventTextRuntime runtime;
    if (!expect(!runtime.resolveCurrentNameId().has_value()
                    && !runtime.resolveNameIdAt(0).has_value(),
                "uninitialized EventText has no lookup context or current record")) {
        return false;
    }

    runtime.show(1, 29);
    if (!expect(!runtime.resolveCurrentNameId().has_value(),
                "show cursor at vector end is not a valid EventData record")) {
        return false;
    }

    runtime.addEventText({{{0, 4, 10, 0}}});
    const auto beforeEnd = runtime.resolveCurrentNameId();
    runtime.end();
    return expect(beforeEnd.has_value()
                      && beforeEnd->finalNameId ==
                          std::optional<std::int32_t>{12}
                      && !runtime.resolveCurrentNameId().has_value(),
                  "logical EventText::end removes lookup eligibility without resetting the native cursor");
}

bool testEventTextResolvesLowNameFaceCoordinatesWithSignedDelta() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 0);
    runtime.addEventText({{{0, 7, 2, 0}}}); // Free Map key (1,0): field2 2 -> name ID 1.

    const auto resolution = runtime.resolveCurrentFaceCoordinates();
    return expect(resolution.has_value()
                      && resolution->nameId.finalNameId ==
                          std::optional<std::int32_t>{1}
                      && resolution->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::resolved
                      && resolution->faceCoordinates.lowNameIdBranch
                      && resolution->faceCoordinates.delta ==
                          std::optional<std::int64_t>{-5}
                      && resolution->faceCoordinates.gridColumn ==
                          std::optional<std::int64_t>{-1}
                      && resolution->faceCoordinates.gridRow ==
                          std::optional<std::int64_t>{-2}
                      && resolution->faceCoordinates.rect.has_value()
                      && resolution->faceCoordinates.rect->x ==
                          -events::kEventFaceWidth
                      && resolution->faceCoordinates.rect->y ==
                          -2.0F * events::kEventFaceHeight,
                  "current EventText record derives the low-ID face rectangle with native signed arithmetic");
}

bool testEventTextFaceCoordinatesUsePostOverrideNameId() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 29);
    runtime.addEventText({{{1, 20, 10, -33}}}); // raw ID 9 -> overridden ID 12.

    const auto resolution = runtime.resolveCurrentFaceCoordinates();
    return expect(resolution.has_value()
                      && resolution->nameId.rawLookup.nameId ==
                          std::optional<std::int32_t>{9}
                      && resolution->nameId.finalNameId ==
                          std::optional<std::int32_t>{12}
                      && resolution->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::resolved
                      && !resolution->faceCoordinates.lowNameIdBranch
                      && resolution->faceCoordinates.delta ==
                          std::optional<std::int64_t>{5}
                      && resolution->faceCoordinates.gridColumn ==
                          std::optional<std::int64_t>{1}
                      && resolution->faceCoordinates.gridRow ==
                          std::optional<std::int64_t>{2}
                      && resolution->faceCoordinates.rect->x ==
                          events::kEventFaceWidth
                      && resolution->faceCoordinates.rect->y ==
                          2.0F * events::kEventFaceHeight,
                  "face coordinates consume the post-override name ID and high-ID branch ignores field3");
}

bool testEventTextFaceCoordinatesFollowSeekBarCurrentRecord() {
    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 9);
    runtime.addEventText({{{0, 0, 8, 1}}}); // raw 7 -> final 13.
    runtime.addEventText({{{1, 0, 9, 2}}}); // raw 8 -> final 15.

    const auto current = runtime.resolveCurrentFaceCoordinates();
    if (!expect(current.has_value()
                    && current->nameId.finalNameId ==
                        std::optional<std::int32_t>{15}
                    && current->faceCoordinates.delta ==
                        std::optional<std::int64_t>{8},
                "the appended current record resolves through map-9 name override 8-to-15")) {
        return false;
    }

    const auto selected = runtime.touchSeekBar(0);
    const auto selectedFace = runtime.resolveCurrentFaceCoordinates();
    return expect(static_cast<bool>(selected)
                      && selected.selectedIndex == std::optional<std::size_t>{0}
                      && selectedFace.has_value()
                      && selectedFace->nameId.finalNameId ==
                          std::optional<std::int32_t>{13}
                      && selectedFace->faceCoordinates.delta ==
                          std::optional<std::int64_t>{6},
                  "face-coordinate accessor follows the selected EventText record rather than the newest append");
}

bool testEventTextFaceResolutionDistinguishesNoNameFromMissingKey() {
    script::ScriptEventTextRuntime noNameRuntime;
    noNameRuntime.show(5, 32);
    noNameRuntime.addEventText({{{0, 100, -1, 8}}});
    const auto noName = noNameRuntime.resolveCurrentFaceCoordinates();

    script::ScriptEventTextRuntime missingRuntime;
    missingRuntime.show(5, 32);
    missingRuntime.addEventText({{{0, 100, 1, 8}}});
    const auto missing = missingRuntime.resolveCurrentFaceCoordinates();

    return expect(noName.has_value()
                      && noName->nameId.rawLookup.status ==
                          events::EventNameIdLookupStatus::no_name
                      && noName->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::no_name
                      && !noName->faceCoordinates.rect.has_value(),
                  "negative field2 propagates the native no-name result without a face rectangle")
        && expect(missing.has_value()
                      && missing->nameId.rawLookup.status ==
                          events::EventNameIdLookupStatus::unregistered_key
                      && missing->faceCoordinates.status ==
                          events::EventFaceCoordinateStatus::name_id_unavailable
                      && !missing->faceCoordinates.rect.has_value(),
                  "unregistered Network dictionary key does not collapse into the no-name sentinel");
}


std::vector<std::uint8_t> oneStringBinaryPlist(
    const std::string& key,
    const std::string& value) {
    // Minimal bplist00 dictionary with one ASCII string key/value pair.
    // Extended lengths use the native 0x5F + integer length-object form;
    // adding a long length directly to 0x50 changes the marker type.
    std::vector<std::uint8_t> bytes{
        'b', 'p', 'l', 'i', 's', 't', '0', '0'
    };
    const auto appendString = [&bytes](const std::string& text) {
        const std::size_t length = text.size();
        if (length < 0x0Fu) {
            bytes.push_back(static_cast<std::uint8_t>(0x50u | length));
        } else if (length <= 0xFFu) {
            bytes.push_back(0x5Fu);
            bytes.push_back(0x10u); // One-byte integer length object.
            bytes.push_back(static_cast<std::uint8_t>(length));
        } else if (length <= 0xFFFFu) {
            bytes.push_back(0x5Fu);
            bytes.push_back(0x11u); // Two-byte integer length object.
            bytes.push_back(static_cast<std::uint8_t>((length >> 8u) & 0xFFu));
            bytes.push_back(static_cast<std::uint8_t>(length & 0xFFu));
        } else {
            bytes.push_back(0x5Fu);
            bytes.push_back(0x12u); // Four-byte integer length object.
            for (int shift = 24; shift >= 0; shift -= 8) {
                bytes.push_back(static_cast<std::uint8_t>(
                    (length >> static_cast<unsigned>(shift)) & 0xFFu));
            }
        }
        bytes.insert(bytes.end(), text.begin(), text.end());
    };

    const std::size_t dictionaryOffset = bytes.size();
    bytes.push_back(0xD1);
    bytes.push_back(0x01);
    bytes.push_back(0x02);

    const std::size_t keyOffset = bytes.size();
    appendString(key);

    const std::size_t valueOffset = bytes.size();
    appendString(value);

    const std::size_t offsetTable = bytes.size();
    bytes.push_back(static_cast<std::uint8_t>(dictionaryOffset));
    bytes.push_back(static_cast<std::uint8_t>(keyOffset));
    bytes.push_back(static_cast<std::uint8_t>(valueOffset));

    for (std::size_t index = 0; index < 6u; ++index) bytes.push_back(0);
    bytes.push_back(1); // Offset integer size.
    bytes.push_back(1); // Object reference size.
    const auto appendBigEndian64 = [&bytes](std::uint64_t number) {
        for (int shift = 56; shift >= 0; shift -= 8) {
            bytes.push_back(static_cast<std::uint8_t>(
                (number >> static_cast<unsigned>(shift)) & 0xFFu));
        }
    };
    appendBigEndian64(3); // Object count.
    appendBigEndian64(0); // Top object.
    appendBigEndian64(static_cast<std::uint64_t>(offsetTable));
    return bytes;
}

bool testItemLocalizationUsesFullNameIdAndModuloTenDescriptionTemplate() {
    resources::ItemLocalizationCatalog catalog;
    const auto names = catalog.loadNameBytes(
        oneStringBinaryPlist("26", "TeleporterS"));
    const auto descriptions = catalog.loadDescriptionBytes(
        oneStringBinaryPlist("6", "Sends troops to neutral bases."));
    if (!expect(names == resources::ItemLocalizationTableStatus::loaded
                    && descriptions == resources::ItemLocalizationTableStatus::loaded
                    && catalog.loadReport().ready(),
                "native Item.strings and ItemText.strings binary plists load independently")) {
        return false;
    }

    const auto teleporter = catalog.lookup(26);
    const auto invalid = catalog.lookup(30);
    return expect(static_cast<bool>(teleporter)
                      && teleporter.itemId == 26
                      && teleporter.descriptionKey == 6
                      && teleporter.name ==
                          std::optional<std::string_view>{"TeleporterS"}
                      && teleporter.descriptionTemplate ==
                          std::optional<std::string_view>{
                              "Sends troops to neutral bases."}
                      && teleporter.descriptionReadyForPresentation(),
                  "Object::Item::name uses full ID while Object::Item::text uses itemID modulo ten")
        && expect(invalid.status ==
                      resources::ItemLocalizationLookupStatus::invalid_item_id,
                  "ItemGet localization rejects IDs outside the native 0..29 table");
}

bool testItemLocalizationDoesNotPresentUnsubstitutedNativeMacros() {
    resources::ItemLocalizationCatalog catalog;
    (void)catalog.loadNameBytes(
        oneStringBinaryPlist("17", "BombA"));
    (void)catalog.loadDescriptionBytes(
        oneStringBinaryPlist(
            "7", "Detonates three turns later, reducing enemy troops to [rate]."));

    const auto bomb = catalog.lookup(17);
    return expect(static_cast<bool>(bomb)
                      && bomb.name ==
                          std::optional<std::string_view>{"BombA"}
                      && bomb.descriptionKey == 7
                      && bomb.descriptionHasUnresolvedNativeMacro
                      && !bomb.descriptionReadyForPresentation(),
                  "ItemText template remains available for lookup but [rate] is not displayed as a resolved value");
}

bool testEventTextMessageVectorResolvesThroughEnglishTables() {
    resources::EventTextLocalizationCatalog localization;
    const auto gameStatus = localization.loadGameBytes(
        oneStringBinaryPlist("0", "Game line"));
    const auto commonStatus = localization.loadCommonSentenceBytes(
        oneStringBinaryPlist("4", "Shared line"));
    const auto storyStatus = localization.loadStoryTextBytes(
        oneStringBinaryPlist("7", "Story line"));
    const auto freeStatus = localization.loadFreeTextBytes(
        oneStringBinaryPlist("0", "Free text"));
    const auto tutorialStatus = localization.loadTutorialBytes(
        oneStringBinaryPlist("4", "Tutorial"));
    const auto epilogueStatus = localization.loadEpilogueBytes(
        oneStringBinaryPlist("2", "Epilogue"));

    if (!expect(gameStatus == resources::EventTextTableLoadStatus::loaded
                    && commonStatus == resources::EventTextTableLoadStatus::loaded
                    && storyStatus == resources::EventTextTableLoadStatus::loaded
                    && freeStatus == resources::EventTextTableLoadStatus::loaded
                    && tutorialStatus == resources::EventTextTableLoadStatus::loaded
                    && epilogueStatus == resources::EventTextTableLoadStatus::loaded,
                "binary plist string tables load into the EventText localization catalog")) {
        return false;
    }

    const auto gameMessage =
        events::resolveEventTextMessage(1, 32, 0, localization);
    const auto commonMessage =
        events::resolveEventTextMessage(1, 32, 15, localization);
    const auto storyMessage = localization.lookup(2, 7);
    const auto missingKey =
        events::resolveEventTextMessage(1, 32, 1, localization);
    const auto noMessage =
        events::resolveEventTextMessage(1, 32, 2, localization);
    const auto freeMessage =
        events::resolveEventTextMessage(1, 32, 110, localization);
    const auto tutorialMessage = localization.lookup(4, 4);
    const auto epilogueMessage = localization.lookup(5, 2);
    const auto unsupportedTable = localization.lookup(6, 0);
    const auto unsupportedMap =
        events::resolveEventTextMessage(1, 31, 0, localization);
    const auto outOfRange =
        events::resolveEventTextMessage(1, 32, 256, localization);

    return expect(gameMessage.resolved()
                      && gameMessage.messageVector.pair.tableSelector == 0
                      && gameMessage.messageVector.pair.resourceKey == 0
                      && gameMessage.localizedText.value ==
                          std::optional<std::string_view>{"Game line"},
                  "Free Map 32 message index 0 resolves (Game,0) to its localized value")
        && expect(commonMessage.resolved()
                      && commonMessage.messageVector.pair.tableSelector == 1
                      && commonMessage.messageVector.pair.resourceKey == 4
                      && commonMessage.localizedText.value ==
                          std::optional<std::string_view>{"Shared line"},
                  "Free Map 32 message index 15 resolves (CommonSentence,4)")
        && expect(storyMessage.status ==
                      resources::EventTextStringLookupStatus::resolved
                      && storyMessage.value ==
                          std::optional<std::string_view>{"Story line"},
                  "the confirmed selector-2 StoryTxt table family resolves independently")
        && expect(missingKey.messageVector.status ==
                      events::EventMessageVectorStatus::resolved
                      && missingKey.localizedText.status ==
                          resources::EventTextStringLookupStatus::key_not_found,
                  "missing localization keys stay distinct from missing message-vector entries")
        && expect(noMessage.messageVector.status ==
                      events::EventMessageVectorStatus::no_message
                      && noMessage.localizedText.status ==
                          resources::EventTextStringLookupStatus::not_requested,
                  "default Event::Data vector entries remain explicit no-message results")
        && expect(freeMessage.resolved()
                      && freeMessage.messageVector.pair.tableSelector == 3
                      && freeMessage.messageVector.pair.resourceKey == 0
                      && freeMessage.localizedText.value ==
                          std::optional<std::string_view>{"Free text"},
                  "Free Map 32 message index 110 resolves selector 3 to FreeTxt31 resource key 0")
        && expect(tutorialMessage.value ==
                          std::optional<std::string_view>{"Tutorial"}
                      && epilogueMessage.value ==
                          std::optional<std::string_view>{"Epilogue"},
                  "selectors 4 and 5 resolve the Tutorial and Epilogue tables")
        && expect(unsupportedTable.status ==
                      resources::EventTextStringLookupStatus::unsupported_table_selector,
                  "native table selectors above 5 remain explicit unsupported results")
        && expect(unsupportedMap.messageVector.status ==
                      events::EventMessageVectorStatus::unsupported_creator_vector,
                  "map 31 does not borrow the reconstructed map-32 message vector")
        && expect(outOfRange.messageVector.status ==
                      events::EventMessageVectorStatus::index_out_of_range,
                  "message indices outside the native 256-entry vector are rejected");
}

bool testScriptEventTextRuntimeResolvesItsCurrentLocalizedMessage() {
    resources::EventTextLocalizationCatalog localization;
    (void)localization.loadCommonSentenceBytes(
        oneStringBinaryPlist("4", "Current text"));

    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    runtime.addEventText({{{0, 15, -1, 0}}});

    const auto current = runtime.resolveCurrentMessage(localization);
    const auto missingRecord = runtime.resolveMessageAt(1, localization);
    return expect(current.has_value() && current->resolved()
                      && current->localizedText.value ==
                          std::optional<std::string_view>{"Current text"},
                  "ScriptEventTextRuntime resolves the appended current record through the loaded resource catalog")
        && expect(!missingRecord.has_value(),
                  "message localization rejects a record index outside the owned EventData vector");
}

bool testEventTextSpeakerNamesResolveFromNativeCharaStrings() {
    resources::EventTextLocalizationCatalog localization;
    const auto loaded = localization.loadCharaBytes(
        oneStringBinaryPlist("0", "Alan"));
    const auto alan = localization.lookupSpeakerName(0);
    const auto noName = localization.lookupSpeakerName(-1);
    const auto missing = localization.lookupSpeakerName(1);
    const auto unavailable = localization.lookupSpeakerName(std::nullopt);

    return expect(loaded == resources::EventTextTableLoadStatus::loaded
                      && localization.loadReport().charaLoaded(),
                  "native Chara.strings dictionary loads independently")
        && expect(static_cast<bool>(alan)
                      && alan.nameId == 0
                      && alan.value == std::optional<std::string_view>{"Alan"},
                  "EventText name ID 0 resolves through the native Chara.strings key")
        && expect(noName.status ==
                      resources::EventTextSpeakerLookupStatus::no_name,
                  "native negative name ID remains a no-speaker page")
        && expect(missing.status ==
                      resources::EventTextSpeakerLookupStatus::key_not_found
                      && missing.nameId == 1,
                  "unmapped speaker name IDs are not replaced with guessed labels")
        && expect(unavailable.status ==
                      resources::EventTextSpeakerLookupStatus::name_id_unavailable,
                  "missing EventData name resolution stays distinct from a native no-name sentinel");
}

bool testScriptEventTextCurrentNameIdDrivesNativeSpeakerLookup() {
    resources::EventTextLocalizationCatalog localization;
    (void)localization.loadCharaBytes(
        oneStringBinaryPlist("0", "Alan"));

    script::ScriptEventTextRuntime runtime;
    runtime.show(1, 32);
    // For Free Map map32 the registered (mode 1,map32) vector entry1 is
    // name ID 0. field1=1 does not trigger a later map-specific override.
    runtime.addEventText({{{0, 1, 1, 0}}});

    const auto resolution = runtime.resolveCurrentNameId();
    const auto speaker = localization.lookupSpeakerName(
        resolution.has_value() ? resolution->finalNameId : std::nullopt);
    return expect(resolution.has_value()
                      && resolution->finalNameId == std::optional<std::int32_t>{0},
                  "current EventData record derives the native Free Map 32 speaker name ID")
        && expect(static_cast<bool>(speaker)
                      && speaker.value == std::optional<std::string_view>{"Alan"},
                  "the derived final name ID selects its Chara.strings speaker label");
}

bool writeBinaryPlist(
    const std::filesystem::path& path,
    const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary);
    if (!output) return false;
    for (const std::uint8_t byte : bytes) {
        output.put(static_cast<char>(byte));
    }
    return output.good();
}

bool testEventTextLocalizationLoadsEnglishLprojFiles() {
    const auto directory =
        std::filesystem::temp_directory_path() /
        "hnr_event_text_localization_regression";
    std::error_code error;
    std::filesystem::remove_all(directory, error);
    error.clear();
    std::filesystem::create_directories(directory, error);
    if (error) {
        return expect(false, "temporary English.lproj fixture directory is created");
    }

    const bool filesWritten =
        writeBinaryPlist(directory / "Game.strings",
                         oneStringBinaryPlist("0", "Game text"))
        && writeBinaryPlist(directory / "CommonSentence.strings",
                            oneStringBinaryPlist("4", "Common text"))
        && writeBinaryPlist(directory / "StoryTxt32.strings",
                            oneStringBinaryPlist("7", "Story text"))
        && writeBinaryPlist(directory / "FreeTxt31.strings",
                            oneStringBinaryPlist("0", "Free text"))
        && writeBinaryPlist(directory / "Tutorial.strings",
                            oneStringBinaryPlist("4", "Tutorial"))
        && writeBinaryPlist(directory / "Epilogue.strings",
                            oneStringBinaryPlist("2", "Epilogue"))
        && writeBinaryPlist(directory / "Chara.strings",
                            oneStringBinaryPlist("0", "Alan"));
    if (!filesWritten) {
        std::filesystem::remove_all(directory, error);
        return expect(false, "three English.lproj binary-plist fixtures are written");
    }

    resources::EventTextLocalizationCatalog localization;
    const auto report = localization.loadEnglishDirectory(directory, 32);
    const auto game = localization.lookup(0, 0);
    const auto common = localization.lookup(1, 4);
    const auto story = localization.lookup(2, 7);
    const auto freeText = localization.lookup(3, 0);
    const auto tutorial = localization.lookup(4, 4);
    const auto epilogue = localization.lookup(5, 2);
    const auto alan = localization.lookupSpeakerName(0);
    std::filesystem::remove_all(directory, error);

    return expect(report.gameLoaded() && report.commonSentenceLoaded()
                      && report.storyText ==
                          resources::EventTextTableLoadStatus::loaded
                      && report.freeTextLoaded()
                      && report.tutorialLoaded()
                      && report.epilogueLoaded()
                      && report.charaLoaded(),
                  "catalog loads Game, CommonSentence and map-specific StoryTxt32 from English.lproj")
        && expect(game.value == std::optional<std::string_view>{"Game text"}
                      && common.value == std::optional<std::string_view>{"Common text"}
                      && story.value == std::optional<std::string_view>{"Story text"}
                      && freeText.value == std::optional<std::string_view>{"Free text"}
                      && tutorial.value == std::optional<std::string_view>{"Tutorial"}
                      && epilogue.value == std::optional<std::string_view>{"Epilogue"}
                      && alan.value == std::optional<std::string_view>{"Alan"},
                  "file-backed lookups return the exact strings from their three native table families");
}

} // namespace

int main() {
    const bool passed =
        testNativeEventTextAnimationFadesThreeLineScalarsAndBobsEveryEightUpdates()
        && testEventTextPointerGestureMirrorsNativeButtonDownCancelUp()
        && testNativeEventTextSeekBarOpensClosesAndAutoHides()
        && testNativeEventTextSeekBarUsesSliderPositionToSelectRecord()
        && testNativeEventTextPageQueueGroupsThreeNSStringLines()
        && testNativeEventTextPageQueuePreservesCRLFBlankLines()
        && testNativeEventTextPageQueueMatchesNSStringTrailingLineRules()
        && testNativeEventTextPageQueueRecognizesUnicodeLineTerminators()
        && testNativeEventTextPageTransitionUsesNativeEightFrameStepAndMinusEightyGate()
        && testShowStoresModeAndMapWithoutClearingRecords()
        && testShowInvalidatesNameCacheOnlyWhenMapIndexChanges()
        && testAddAppendsFourRawWordsAndRunsChangeOnBack()
        && testEventTextSkipAdvancesOneExistingRecordAndKeepsVectorStable()
        && testTouchSeekBarSelectsWithoutMutatingOrResizingVector()
        && testTouchSeekBarRejectsInvalidIndexWithoutMutation()
        && testEndClearsLogicalSizeButRetainsCapacityCursorAndCache()
        && testEventTextRuntimeImplementsInjectedTextCommandSink()
        && testSkipableFlagIsOwnedAndSnapshotRestored()
        && testEventTextResolvesCurrentNameIdAndMapOverride()
        && testEventTextCurrentResolutionTracksSeekBarSelection()
        && testEventTextPreservesUnregisteredNetworkNameIdKey()
        && testEventTextNegativeField2ReturnsNoNameBeforeDictionaryLookup()
        && testEventTextNameIdResolutionRequiresCurrentOwnedRecordAndModeMap()
        && testEventTextResolvesLowNameFaceCoordinatesWithSignedDelta()
        && testEventTextFaceCoordinatesUsePostOverrideNameId()
        && testEventTextFaceCoordinatesFollowSeekBarCurrentRecord()
        && testEventTextFaceResolutionDistinguishesNoNameFromMissingKey()
        && testEventTextMessageVectorResolvesThroughEnglishTables()
        && testScriptEventTextRuntimeResolvesItsCurrentLocalizedMessage()
        && testEventTextSpeakerNamesResolveFromNativeCharaStrings()
        && testScriptEventTextCurrentNameIdDrivesNativeSpeakerLookup()
        && testEventTextLocalizationLoadsEnglishLprojFiles()
        && testItemLocalizationUsesFullNameIdAndModuloTenDescriptionTemplate()
        && testItemLocalizationDoesNotPresentUnsubstitutedNativeMacros();
    if (!passed) return 1;
    std::cout << "[PASS] 35 Script EventText scalar fade, seek-bar, skip, page, speaker and ItemGet localization tests\n";
}

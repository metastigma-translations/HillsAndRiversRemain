#include "../../core/resources/native_audio_volume.hpp"

#include <iostream>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
    }
    return condition;
}

} // namespace

int main() {
    using namespace hills_and_rivers::resources;

    bool ok = true;
    ok = expect(
        kNativeConfigArtworkDrawWidth == kNativeConfigCanvasWidth,
        "sound_face keeps its native logical width") && ok;
    ok = expect(
        kNativeConfigArtworkDrawHeight == 480.0F &&
            kNativeConfigArtworkDrawHeight > kNativeConfigCanvasHeight,
        "square sound_face artwork is not vertically compressed into 320 units") && ok;
    ok = expect(
        kNativeConfigSwitchOffLabelAtlasX == 102.0F,
        "the full OFF label is selected from its atlas origin") && ok;
    ok = expect(
        kNativeConfigBgmSwitchY < kNativeConfigSeSwitchY &&
            kNativeConfigSeSwitchY < kNativeConfigOrientationSwitchY,
        "switches retain the native BGM, SE, orientation order") && ok;

    return ok ? 0 : 1;
}

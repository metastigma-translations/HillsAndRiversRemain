# Native ItemEffect YAS and PNG selector catalog

Status: **Confirmed for ARMv7**. The selector/name table is recovered from the original app's ARMv7 ItemEffect::getAnimationFileName(int) and ItemEffect::getTexture(int) implementations and cross-checked against the texture-name slots referenced by the corresponding original YAS files.

ItemEffect::play(selector, mode) uses the first argument to select both the YAS clip and its PNG texture. The second argument is the YAS playback mode: 0 holds the last frame, 1 plays once and hides, and 2 loops.

| Selector | Native YAS | Texture atlas |
|---:|---|---|
| 0 | e_hors_001.yas | effect_002.png |
| 1 | e_cast_001.yas | effect_004.png |
| 2 | e_atta_001.yas | effect_001.png |
| 3 | e_defe_001.yas | effect_002.png |
| 4 | e_stin_001.yas | effect_002.png |
| 5 | e_bloc_001.yas | effect_003.png |
| 6 | e_jiin_001.yas | effect_003.png |
| 8 | e_sodo_001.yas | effect_001.png |
| 9 | e_merc_001.yas | effect_003.png |
| 10 | e_stco_001.yas | effect_002.png |
| 11 | e_bloc_002.yas | effect_003.png |
| 12 | e_jiwa_001.yas | effect_003.png |
| 13 | e_jien_001.yas | effect_003.png |

Selector 7 is absent from the native switch and must not be assigned a fabricated resource.

The original YAS texture-name tables confirm that e_hors_001, e_defe_001, e_stin_001 and e_stco_001 reference effect_002.png; e_cast_001 references effect_004.png; and e_jiin_001, e_jiwa_001 and e_jien_001 reference effect_003.png.

The SDL Free Map Teleporter phases use native selectors 6, 12 and 13. Consequently the inbound animation is e_jiin_001.yas, not e_sodo_001.yas; the move and outbound clips remain e_jiwa_001.yas and e_jien_001.yas. This corrects the inbound YAS selection while keeping the generic YAS frame draw plan: source crop, signed U/V flip, destination geometry and modulation are read from each native YAS texture record.

Implementation:
- core/resources/native_item_effect_asset_catalog.hpp stores the confirmed selector table and a YAS/atlas consistency check.
- platform/sdl3/free_map_view_host.hpp obtains Teleporter clip names from selectors 6, 12 and 13 rather than duplicating guessed string literals.
- tests/cpp/test_native_item_effect_asset_catalog.cpp checks all 13 valid selectors, missing selector 7, and atlas mismatch rejection.
- The Windows SDL3 workflow explicitly builds and runs this regression target.

This catalog does not claim that every ItemEffect category is already connected to the live SDL process/render loop. In particular, the original Hold and Shield visual-position collection and their separate ItemEffect lifecycle still need an engine-owned presentation handoff before they can be rendered without inventing state.

# Gameplay overview — canonical project model

> **Source and authority:** this is the project owner's high-level description of the game. Treat it as the canonical explanation of what the game is and how its strategic layer works. It is intentionally kept separate from machine-code findings: native traces should validate implementation details, not replace this game model with a generic genre assumption.

## What kind of game this is

**Hills and Rivers Remain is a tower-defense-style strategy game with a JRPG story.** Its strategic layer is about controlling a connected map of bases, moving troops between them, and taking territory. Do not model it as a conventional tower-defense game with buildable towers shooting automatically advancing waves unless direct evidence from this game proves such a mechanic.

## The map and its bases

- The map is made up of many small house-like bases/nodes.
- Roads or paths connect the bases. These connections determine where armies can travel.
- A base can already contain a garrison before a player captures it. For example, a neutral base may start with five neutral soldiers.
- The player and opponents send a chosen/available number of soldiers from one base toward another base along the connecting roads.

## Meeting and taking a base

- Armies travelling between bases meet at the destination base.
- The side with the larger number of soldiers wins the encounter at that base.
- The defeated/defended base changes ownership to the winner.
- The precise tie rule and every low-level casualty/settlement detail must be recovered from native code; do not invent them from genre conventions.

The native code model already has the corresponding concepts: BASE_DATA records represent map bases, directional neighbor links describe road connections, ARMY_DATA records represent travelling detachments, and arrival at a hostile base passes through SetBattle and the battle-resolution path. Those implementation facts are documented separately in MAP_RECORD_NOTES.md, ARMY_DATA_NOTES.md, and BATTLE_RESOLUTION_NOTES.md.

## Progression and stronger bases

As control of the map develops, bases become more advanced:
- movement between bases becomes faster;
- bases produce more soldiers;
- the available/used attacking troop types progress, with cavalry replacing infantry;
- bases and the strategic options associated with them become stronger.

Treat these as game-level progression effects. Exact thresholds, per-base parameters, unit statistics, and the code paths that change them require evidence from the original data/code and must not be guessed.

## Special map objects and effects

The map also contains scenario-specific objects and effects, including:
- bridges that can open and close;
- gold veins;
- other scripted or visual map effects.

These can affect or decorate the strategic map and its scenarios. Their exact interaction with movement, ownership, production, or combat must be established individually; do not assume every effect is purely cosmetic or, conversely, that every visual effect changes gameplay.

## Modeling rules for future analysis

1. Think in terms of **bases/nodes, road connections, garrisons, travelling armies, arrival, battle, and ownership transfer**.
2. Keep the JRPG story and scenario scripting in view; the strategic map is one part of the game, not the entire product.
3. Do not import generic tower-defense, RTS, or 4X mechanics that have not been observed in this title. In particular, do not invent buildable defensive towers, automatic enemy waves, HP/DPS combat, upgrade trees, or hidden economy rules.
4. Use the user's description for the high-level game model. Use ARMv6/ARMv7 control flow, resource records, and reproducible tests for exact formulas, thresholds, update cadence, and edge cases.
5. Label unknowns as unknowns. A missing detail is a task for reverse-engineering, not an invitation to fill it with a plausible-sounding mechanic.

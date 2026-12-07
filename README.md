# Space Trader for PocketBook Era Color

A touch-screen port of the Palm OS game Space Trader 1.2.2 for the PocketBook Era Color (7" Kaleido 3 color e-ink, 1264x1680).

- Original game by Pieter Spronck, Copyright (C) 2000-2002 Pieter Spronck (GNU GPL v2 or later)
- Additional coding by Sam Anderson and Samuel Goldstein
- Based on Dope Wars by Matt Lee
- The original pictures (Alexander Lawrence) are NOT used; ships and scenes are drawn in code.

This is an unofficial personal port. The core keeps the original rules and numbers (galaxy generation, prices, skills, encounters, combat, quests, scoring); quest and news wording is new. Licensed under the GPL v2 or later like the original; see `orig/` (not committed) for the original source.

## Layout
- `core/`: portable C++11 rules (no UI) with unit tests and a random-playthrough fuzz test (`core/test.sh`, Docker, ASan/UBSan).
- `ui/`: thin InkView UI (`main.cpp`). Build with `ui/build.sh` in Docker (SDK B300-6.8 volume at /BUILD, project at /src). Copy `ui/spacetrader.app` to the reader's `applications` folder.

## Left out vs. the original
Cheat options, galaxy "track system" and short-range chart screen (one star chart with fuel range shown), jettison cargo in space, sound, the in-game pictures.

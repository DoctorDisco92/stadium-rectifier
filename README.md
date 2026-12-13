# Stadium Drive (by Homebrew)
High-gain stadium-rock effect for Akai MPC. Original DSP; not affiliated with or modelled from
measurements of any commercial product.

Build (needs Python 3.9+), from the SDK folder:

    python tools/build.py "plugins/Stadium Drive"

Copy `build/Homebrew - VST - Stadium Drive/` into `VST2 Plugins` on a USB drive or SD card.
Requires MPC OS 3.10.1+ with Preferences > Enhancements (Beta) > Enable Enhancements and
External Plugin Support turned on.

v2: adds a strobe tuner (TUNER page; mutes output while on) and a Halo-style delay mode. The screen
layout lives in skins/. Original approximation, not a copy of any pedal.

Tested on an Akai MPC (2.0.0, original skin): the plugin loads and the strobe tuner redraws live. The diamond-plate skin in 2.0.2 has not been checked on hardware yet.

Skins: the active skin is a diamond-plate steel panel with red knobs (`skins/TUI.json`). The original look is kept as `skins/Classic.json`; copy it over `TUI.json` to switch back.

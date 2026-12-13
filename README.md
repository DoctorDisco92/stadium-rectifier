# Stadium Rectifier (by Homebrew)
High-gain stadium-rock effect for Akai MPC. Original DSP; not affiliated with or modelled from
measurements of any commercial product.

Build (needs Python 3.9+), from the SDK folder:

    python tools/build.py "plugins/Stadium Rectifier"

Copy `build/Homebrew - VST - Stadium Rectifier/` into `VST2 Plugins` on a USB drive or SD card.
Requires MPC OS 3.10.1+ with Preferences > Enhancements (Beta) > Enable Enhancements and
External Plugin Support turned on.

v2: adds a strobe tuner (TUNER page; mutes output while on) and a Halo-style delay mode. The screen
layout lives in skins/. Original approximation, not a copy of any pedal.

Tested on an Akai MPC: the plugin loads, the AmpHead skin displays correctly and the strobe tuner redraws live.

Skins: `skins/AmpHead.json` is an original amp-head look (charcoal panel, brass knobs, amber
indicators). Regenerate its images with `python3 tools/make_amp_skin.py`.

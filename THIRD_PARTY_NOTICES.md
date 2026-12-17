# Third-party notices

The official D2RLoader PluginSDK 0.5.0 is used under MIT. Its unmodified vendored headers, exact-hash pin and license are under `third_party/PluginSDK`; `SDK-LICENSE.txt` retains the notice. The quality dropdown follows the SDK's MIT-licensed example.

toml++ 3.4.0, copyright Mark Gillard, is used under MIT. Its header and notice are retained in `third_party/toml.hpp` and `third_party/TOMLPLUSPLUS-LICENSE.txt`.

nlohmann JSON 3.12.0, copyright 2013–2025 Niels Lohmann, is used by native first-run setup under MIT. Its unmodified single header and license are retained in `third_party/nlohmann/`; CMake verifies header SHA-256 `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`. The runtime package includes `NLOHMANN_JSON_LICENSE.txt`. Filesystem/merge primitives were adapted from MadMike's MIT-licensed Charge Replenishment source and independently validated for this plugin's data and lifecycle.

Native format research was compared with D2MOO's MIT-licensed `ItemsMagic.cpp`, Wild Healer's D2R-Tools and the RuffnecKk native-plugin sources. None of their implementation is compiled into this DLL. Their older offsets were not treated as current compatibility proof; the accessed layout is checked against current native witnesses and active tables.

The default appearance references Blizzard's installed Dark Wanderer meshes, textures, skeleton and animations. Owned NPC/enemy descriptors and edited animation/timeline definitions isolate the Curator and remove inherited music/vocal/ambient effects while retaining footsteps. Original game resources remain unchanged. The Salvage background includes a game-derived grid reference to preserve native geometry. Blizzard's original game/UI/character asset rights are not granted by MIT, and an installed game is required.

Salvage background/cursor artwork was edited/generated with image_gen. Editable source PNGs and prompts remain under `resources/`; generators compile native HD/lowend sprites. The cursor's extracted visual reference is not redistributed.

Creator bundles CPython 3.13 and Tcl/Tk 8.6 using PyInstaller 6.19.0. Their notices are retained under the bundled `licenses` directory. PyInstaller's bootloader distribution exception permits the resulting program to retain its own license; no PyInstaller modifications are included. See https://pyinstaller.org/en/stable/license.html. Pillow 12.2.0 is a build-time dependency under its retained upstream license; its library is not a native DLL runtime requirement.

Market's researched/model economy is authored by MadMike under MIT. The base-game-only database and per-record factual-source evidence are included in source; original game data and third-party factual sources retain their respective rights. Prices are estimates, not live third-party quotes. Market uses native item art and widget conventions from the installed game. No other inventory-page plugin's source, state or artwork is distributed or required.

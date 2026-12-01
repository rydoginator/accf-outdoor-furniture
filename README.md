# Animal Crossing: City Folk Outdoor Furniture

**Development version: v0.01. Experimental.** This mod allows placing furniture outdoors in Animal Crossing: City Folk and adds outdoor rendering, collision, movement, and selected interactions. The long-term goal is vanilla indoor furniture behavior outdoors. The current patch does not meet that goal yet.

## Features

- Place furniture anywhere outdoors where space permits.
- Push, pull, rotate, and pick up placed furniture.
- Sit on chairs and sofas.
- Lie down, roll across, and exit beds.
- Open dressers, wardrobes, and other storage furniture.
- Turn televisions and other electronic furniture on and off.
- Play music through stereos.
- Interact with musical instruments and gyroids.
- Activate animated furniture, toys, and decorative objects.
- Display fish, bugs, fossils, clothing, and accessories.
- Display custom designs on easels, shirts, hats, and umbrellas.
- Save outdoor furniture placements between gameplay sessions.
- Place furniture across all 25 playable acres without a fixed furniture placement limit.

These features are implemented to varying degrees. Placement, movement, chairs, stereos, and other core features have worked in earlier private builds, but recent changes still need gameplay testing. A successful build does not mean every furniture item works correctly.

## Compatibility

| Platform | Compatibility |
|---|---|
| NTSC-U (RUUE01, Revision 0) | Supported |
| NTSC-U (Revision 1) | Unsupported |
| PAL | Unsupported |
| NTSC-J | Unsupported |
| NTSC-K | Unsupported |
| Dolphin Emulator | Development platform |
| Nintendo Wii | Untested |
| Multiplayer | Untested |

Back up your town before using this mod.

The exact Dolphin version used for earlier tests was not recorded. Start the game from a fresh boot after updating the patch; save states from an older build may contain incompatible code or memory.

## Furniture Compatibility

Furniture behavior varies depending on the item. Many interactions use the game's original furniture actors, while others require changes to work outside the player's house.

| Furniture type | Available interactions |
|---|---|
| Standard furniture | Placement, movement, rotation, pickup |
| Tables | Placement, movement, rotation |
| Chairs | Sitting, standing, seat animations, seat sounds |
| Sofas | Sitting, standing, seat animations, seat sounds |
| Beds | Lying down, rolling, getting up, bed sounds |
| Dressers | Opening, closing, storage access, opening/closing sounds |
| Wardrobes | Opening, closing, storage access, opening/closing sounds |
| Armoires | Opening, closing, storage access, opening/closing sounds |
| Closets | Storage access; no native chest opening/closing pose |
| Coolers | Storage access; no native chest opening/closing pose |
| Televisions | Power, picture, audio |
| Stereos | Song selection, playback, stopping music |
| Musical instruments | Interaction and sound |
| Gyroids | Animation, sound, on/off |
| Music boxes | Animation and music |
| Clocks | Animation, time synchronization, chimes |
| Cuckoo clocks | Animation and chimes |
| Lamps | On/off interaction |
| Computers | Screen animation and interaction |
| Fireplaces | Fire animation and sound |
| Torches | Fire animation and sound |
| Water furniture | Water animation |
| Toilets | Flushing and animation |
| Punching bags | Interaction animation |
| Toys | Item-specific animations |
| Spinning furniture | Rotation and animation |
| Cannons | Projectile animation |
| Carts | Item-specific interactions |
| Piggy banks | Item-specific interactions |
| Metronomes | Animation and sound |
| Balloons | Display and animation |
| Pinwheels | Display and animation |
| Wheat fields | Animation and walk-through collision |
| Bamboo grass | Display |
| ABD machines | Banking menus |
| Fish | Outdoor display |
| Bugs | Outdoor display |
| Singing insects | Display and sound |
| Fossils | Outdoor display |
| Artwork | Outdoor display |
| Clothing | Mannequin display |
| Hats and accessories | Outdoor display |
| Umbrellas | Outdoor display |
| Flowers | Outdoor display |
| Custom designs | Easel, clothing, hat, and umbrella displays |

Not every interaction listed above works consistently yet. Furniture that depends on indoor menus, room-specific behavior, or additional resources may behave differently outdoors.

The [furniture catalog](qc/catalog.json) and QC portal contain the detailed implementation and test status. The latest submitted session reported bed alignment, storage and stereo menu issues, TV/VCR interaction failures, and darker TV models. Fixes made since that session are awaiting gameplay QC.

## Installation

This mod is distributed as a Riivolution patch. No modified game ISO is required.

1. Download and extract the release ZIP.
2. Copy the Riivolution XML and its accompanying patch files into your Riivolution directory.
3. Launch Animal Crossing: City Folk through Riivolution.
4. Set **Outdoor Furniture** to **Enabled**.
5. Start the game.

### Dolphin Emulator

The default Riivolution directory is:

```text
Documents/Dolphin Emulator/Load/Riivolution/
```

Right-click Animal Crossing: City Folk in Dolphin and select **Start with Riivolution Patches**.

Select the Outdoor Furniture patch, enable it, and launch the game.

### Controls

The mod uses the original game controls. No additional button combinations are required.

Furniture can be placed through the inventory menu and interacted with using the same controls normally used indoors.

Pickup uses the indoor furniture direction and reach checks, adapted for outdoor positions. Furniture that you can walk through cannot be grabbed, pushed, pulled, or rotated with A, but it can still be picked up with Y. Placed furniture does not show the overhead dropped-item name bubble; ordinary dropped items still do.

## How It Works

### Furniture placement

The mod adds an outdoor furniture placement option to the inventory menu. It checks the surrounding tiles for available space before placing an item, accounting for the furniture's dimensions and nearby objects.

Placed furniture behaves separately from ordinary dropped items. Dropped items continue to appear as leaves or their original ground models.

Furniture also respects its original footprint, rotation, and collision properties. Items such as wheat fields retain their walk-through behavior.

New furniture starts facing the player using the game's indoor placement calculation. Collision checks use the rotated footprint and try the native rotation order when the first orientation does not fit. Existing furniture keeps its saved rotation.

The "not enough space" message can mean that no nearby position fits, or that the mod cannot safely allocate the memory it needs. The memory check leaves 512 KiB free for other game work and checks for a large enough continuous block. Reaching the 64 native furniture slots alone does not prevent placement.

Placement keeps the game's flying-item sequence, followed by the original appearance animation when a native actor is ready. Pickup uses the original player pickup sequence and native furniture shrink animation. Furniture without an actor uses a simpler grow/shrink animation. Visual timing and effects still need gameplay testing.

### Furniture actors

Animal Crossing: City Folk uses furniture actors to control animations, sounds, interactions, and other item-specific behavior.

The mod extends the original furniture manager to support actors outdoors. Whenever possible, furniture uses its original actor rather than recreating its behavior from scratch.

This provides the original animations, models, sounds, and interactions for supported furniture. Some actors still need outdoor adapters or additional resources, so using the original actor does not guarantee that every behavior works.

Some furniture, including chairs, beds, televisions, stereos, and storage furniture, requires additional handling because its original behavior depends on the player being indoors.

### Rendering and performance

Furniture loads and unloads dynamically based on the player's surroundings and the camera's visible area.

The mod supports up to 64 reserved native furniture slots at a time. Actors being created or removed count toward that limit until they finish. This is an active actor limit, not a furniture placement limit.

Furniture outside that limit can still render using its static model, maintain collision, and be moved or picked up. Its native actor becomes available as other furniture unloads.

The furniture manager prioritizes:

- Furniture currently being interacted with.
- Furniture near or touching the player.
- Furniture near the center of the screen.
- Other visible furniture.

Furniture remains visible across acre boundaries. Models also follow the game's outdoor world curvature.

Identical furniture can share model resources, reducing memory usage when multiple copies of the same item are placed.

Under heavy memory pressure, furniture farther from the center of the screen may temporarily unload until sufficient memory becomes available.

### Sound

Furniture uses the game's original sound archive for instrument sounds, gyroids, switches, animations, and other interactions.

Sound resources load as needed.

Nearby furniture can produce its own sounds, while unused sound resources are released to reduce memory consumption.

Stereo playback uses a separate system from ordinary furniture sounds.

Nearby stereos synchronize playback, with volume based on distance. They do not play multiple independent songs at once.

### Saving

Outdoor furniture is saved in a separate file:

```text
fg_furniture.dat
```

This file stores outdoor furniture placements, item references, positions, rotations, and supported interaction states.

Rotation is stored in each placed item's ID, separately from the limited interaction-state records. Older saved rotation records are read and converted automatically. New placement, movement, and rotation update the stored orientation.

Existing placed furniture and gyroids are migrated to this file during the next successful save.

Ordinary dropped items, buried items, and custom design pattern data remain in the original town save. Placed design displays are recorded in `fg_furniture.dat`.

Outdoor furniture is excluded from the town's ordinary dropped-item assessment while the mod is enabled.

If an ordinary item occupies a previously saved furniture location, the ordinary item takes priority. The furniture placement remains stored until the location becomes available.

Keep `fg_furniture.dat` with the matching town save when backing up or restoring your town. Saving every furniture-specific setting across a complete restart has not been verified.

## Current Limitations

- A maximum of 64 native furniture slots can be reserved simultaneously, including actors being created or removed.
- Furniture without an active actor may temporarily lack animations, sounds, or specialized interactions.
- Up to 128 meaningful furniture interaction-state records can be persisted. Stored rotations do not use up those records.
- Gyroids are limited to eight simultaneous sound voices.
- Stereo playback currently uses a single playback voice.
- Tabletop furniture placement is incomplete.
- Some furniture effects, lighting, and animations may not work outdoors.
- Some furniture sounds may be missing or inconsistent.
- Television screen brightness may differ from indoor televisions.
- Bed positioning and rolling may have alignment issues.
- Some storage and stereo menu transitions may be inconsistent.
- Native placement and pickup transitions are implemented but need gameplay QC. Furniture without an actor uses simpler animations.
- Custom design displays may differ from their indoor counterparts.
- Model-only accessory stands and certain hat displays are incomplete.
- Furniture that depends on indoor-only menus or room-specific behavior may not function.
- Large concentrations of unique furniture may exceed the game's available memory.

## Build from Source

### Requirements

- Python 3
- Clang with PowerPC target support
- LLVM objcopy
- LLVM linker (`ld.lld`)
- `readelf`
- A host C compiler for `--all` or `--test-only`
- An original NTSC-U Revision 0 `main.dol`
- The original `rels/` directory

Game files must be supplied separately.

### Building

Initialize the decompilation submodule:

```bash
git submodule update --init --recursive
```

Build the project from the repository root:

```bash
python build.py
```

The generated Riivolution XML and its required `patch/` files are placed in `dist/`. A small `build-info.json` records the build ID and file checksums for the installer. A normal build checks the original binaries and reconstructs the overlay, but does not run the regression suite, create a release ZIP, or update QC.

To keep the original full build workflow:

```bash
python build.py --all
```

This also runs the automated tests, updates the QC catalog and revision, includes the README, and creates the release ZIP.

To build the patch and update QC without the full release workflow:

```bash
python build.py --qc
```

QC files and personal test results are not included in the Riivolution patch package.

Local builds use the following naming format:

```text
dist/
└── ACCF_OutdoorFurniture_v0.01-local-<build-id>/
```

The public version is defined in the `VERSION` file. Local builds receive a unique build ID without changing the public version.

The build ID is an eight-character hash of the UTC build time. Private builds keep the public version at **0.01** until a public version change is authorized.

Local source builds may differ from the distributed release depending on the compiler version.

To build the XML and patch files with public release names:

```bash
python build.py --public
```

This creates `dist/ACCF_OutdoorFurniture_v0.01/`. The Riivolution option, XML filename, package name, and optional QC build label omit the hash. Internal patch filenames and build metadata keep it so builds can still be identified. This option does not publish anything or change `VERSION`; running it again replaces the public package in that output directory.

For a public release ZIP with the full checks and QC updates, use:

```bash
python build.py --all --public
```

### Build Options

| Argument | Description |
|---|---|
| `--dol` | Path to the original executable |
| `--rels` | Path to the original REL directory |
| `--output` | Output directory |
| `--clang` | Clang executable |
| `--llvm-objcopy` | LLVM objcopy executable |
| `--ld-lld` | LLVM linker executable |
| `--readelf` | Readelf executable |
| `--cc` | Host C compiler |
| `--test-only` | Run original-binary checks and host tests without producing a package |
| `--qc` | Generate/check the QC catalog and register the build in the local portal |
| `--all` | Run the original full workflow, including tests, QC, README and release ZIP |
| `--clean` | Accepted for fresh builds; currently keeps previous output packages |
| `--public` | Build a package with hash-free public names and labels |

Every build compiles into a fresh temporary directory. `--clean` is accepted, but it currently does not remove existing packages from `dist/`.

To run the original-binary checks and host tests:

```bash
python build.py --test-only
```

Project tests and binary validators are in `tests/`. `--all` also tests packaging and installation, and runs packaged PowerPC tests when Unicorn is available. The build reports when those optional tests are skipped. Automated tests do not replace gameplay QC.

### Installing a Local Build

Run:

```bash
python install.py
```

The installer copies the latest local build into Dolphin's Riivolution directory and disables older versions of this mod.

It finds builds from their metadata in `dist/`, so a normal XML-only build can be installed without a QC entry or release ZIP.

To choose a different destination:

```powershell
python install.py --destination "D:\Dolphin\Load\Riivolution"
```

The destination directory must already exist. The installer uses a nested `riivolution/` folder if one is present, checks the copied patch files, and backs up the previous XML. Other mods are left alone.

Use `--dry-run` to preview the installation, or `--package` to choose a specific extracted build directory. After installing, select the current Outdoor Furniture option and start from a fresh boot.

## Testing and Bug Reports

Start the local QC portal from the repository root:

```bash
python build.py --qc
node qc/server.js
```

Open [http://127.0.0.1:8765/](http://127.0.0.1:8765/). Node starts the Python database backend automatically; no npm packages are required.

The portal provides the furniture checklist and records results against the version and build ID. Include what you expected, what happened, and how to reproduce it. Record the Dolphin version or Wii hardware used. Leave cases you have not tested marked untested.

Submissions are stored locally in `qc/data/qc.sqlite3`. Keep personal saves, save states, screenshots, and memory dumps private unless you have checked their contents before sharing.

The generated catalogs cover all 65 native furniture behavior identifiers, 152 sound profiles, and the item metadata available in this workspace. They describe implementation coverage separately from gameplay results. Some behaviors remain partial or uninvestigated.

The native actor mapping is generated below from the same [catalog](qc/catalog.json) used by the portal. Its experimental status describes source integration, not a gameplay pass.

## Contributing

Keep changes focused and preserve existing controls and working behavior. Use the linked `cf-decomp` source and original binaries to check native functions, then run the relevant automated tests and record gameplay results in the portal.

Do not include Nintendo executables, REL files, game assets, personal saves, or generated diagnostic files in source contributions. Supply original game files locally when building.

# AI Disclaimer

AI assistance was used in R&D but was not the sole driver of this project.

## Credits

The [ACreTeam cf-decomp project](https://github.com/ACreTeam/cf-decomp) provides the decompiled game source used to investigate native furniture behavior. It is included as a Git submodule. Nintendo game files are not included with this mod.

<!-- native-catalog:start -->
<details><summary>Native behavior dispatch catalog</summary>

| Function | Actor | Profile | Outdoor coverage |
|---|---|---|---|
| 0x00 FTR_FUNC_NONE | daFTR_c | 0x21 | existing adapter or context guard |
| 0x01 FTR_FUNC_PLAIN | daFtrLp_c | 0x22 | experimental |
| 0x02 FTR_FUNC_INSECT | daFtrLp_c | 0x22 | experimental |
| 0x03 FTR_FUNC_TOY | daFtrTrg_c | 0x23 | experimental |
| 0x04 FTR_FUNC_PUNCHING_BAG | daFtrTrg_c | 0x23 | experimental |
| 0x05 FTR_FUNC_SWITCH | daFtrSw_c | 0x24 | experimental |
| 0x06 FTR_FUNC_SPINNER | daFtrSw2_c | 0x25 | experimental |
| 0x07 FTR_FUNC_FLIP | daFtrFlp_c | 0x26 | experimental |
| 0x08 FTR_FUNC_TWO_WAY | daFtr2W_c | 0x27 | experimental |
| 0x09 FTR_FUNC_FLIP_LOOP | daFtrFsw_c | 0x28 | experimental |
| 0x0a FTR_FUNC_FIRE_WATER | daFtrFaw_c | 0x32 | experimental |
| 0x0b FTR_FUNC_TOILET | daFtrFaw_c | 0x32 | experimental |
| 0x0c FTR_FUNC_COMPUTER | daFtrMonitor_c | 0x40 | experimental |
| 0x0d FTR_FUNC_SOFA | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x0e FTR_FUNC_SOFA_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x0f FTR_FUNC_SOFA_SEAT_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x10 FTR_FUNC_CHAIR | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x11 FTR_FUNC_CHAIR_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x12 FTR_FUNC_CHAIR_SEAT_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x13 FTR_FUNC_BED | daFtrBed_c | 0x2a | existing adapter or context guard |
| 0x14 FTR_FUNC_BED_ANIM | daFtrBed_c | 0x2a | existing adapter or context guard |
| 0x15 FTR_FUNC_BED_SEAT_ANIM | daFtrBed_c | 0x2a | existing adapter or context guard |
| 0x16 FTR_FUNC_DRESSER | daFtrChest_c | 0x2b | experimental |
| 0x17 FTR_FUNC_WARDROBE | daFtrChest_c | 0x2b | experimental |
| 0x18 FTR_FUNC_ARMOIRE | daFtrChest_c | 0x2b | experimental |
| 0x19 FTR_FUNC_CLOSET | daFtrChest_c | 0x2b | experimental |
| 0x1a FTR_FUNC_COOLER | daFtrChest_c | 0x2b | experimental |
| 0x1b FTR_FUNC_CLOCK_CHIME | daFtrClock_c | 0x2c | experimental |
| 0x1c FTR_FUNC_CLOCK_SYNC | daFtrClock_c | 0x2c | experimental |
| 0x1d FTR_FUNC_CLOCK_ANIM | daFtrClock_c | 0x2c | experimental |
| 0x1e FTR_FUNC_AUDIO_UNUSED | daFtrAudio_c | 0x2d | existing adapter or context guard |
| 0x1f FTR_FUNC_AUDIO | daFtrAudio_c | 0x2d | existing adapter or context guard |
| 0x20 FTR_FUNC_AUDIO_ON_OFF_ANIM | daFtrAudio_c | 0x2d | existing adapter or context guard |
| 0x21 FTR_FUNC_TV | daFtrTv_c | 0x2e | existing adapter or context guard |
| 0x22 FTR_FUNC_TV_VCR | daFtrTvF_c | 0x2f | existing adapter or context guard |
| 0x23 FTR_FUNC_CART | daFtrPcart_c | 0x30 | experimental |
| 0x24 FTR_FUNC_CART_SIDE | daFtrPcart_c | 0x30 | experimental |
| 0x25 FTR_FUNC_GYROID | daFtrHnw_c | 0x31 | experimental |
| 0x26 FTR_FUNC_CATALOG | daFtrCatalogCW_c | 0x3b | existing adapter or context guard |
| 0x27 FTR_FUNC_MANNEQUIN | daFtrCloth_c | 0x34 | experimental |
| 0x28 FTR_FUNC_MY_DESIGN | daFtrMyobj_c | 0x35 | experimental |
| 0x29 FTR_FUNC_ABLE_DESIGN | daFtrTaobj_c | 0x36 | experimental |
| 0x2a FTR_FUNC_ACCESSORY | daFtrAcc_c | 0x3c | experimental |
| 0x2b FTR_FUNC_UMBRELLA | daFtrUmb_c | 0x3d | experimental |
| 0x2c FTR_FUNC_FLOWER | daFtrFlower_c | 0x43 | experimental |
| 0x2d FTR_FUNC_INSTRUMENT | daFtrInstrument_c | 0x38 | experimental |
| 0x2e FTR_FUNC_COMPASS | daFtrCmps_c | 0x37 | experimental |
| 0x2f FTR_FUNC_PIGGY_BANK | daFtrBk_c | 0x39 | experimental |
| 0x30 FTR_FUNC_METRONOME | daFtrMetro_c | 0x3a | experimental |
| 0x31 FTR_FUNC_PHONE | daFtrTel_c | 0x42 | existing adapter or context guard |
| 0x32 FTR_FUNC_SINGING_INSECT | daFtrCicada_c | 0x41 | experimental |
| 0x33 FTR_FUNC_CANNON | daFtrKiller_c | 0x33 | experimental |
| 0x34 FTR_FUNC_BALLOON | daFtrBalloon_c | 0x3e | experimental |
| 0x35 FTR_FUNC_PINWHEEL | daFtrWindmill_c | 0x3f | experimental |
| 0x36 FTR_FUNC_RIGHTY_DESK | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x37 FTR_FUNC_RIGHTY_DESK_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x38 FTR_FUNC_RIGHTY_DESK_SEAT_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x39 FTR_FUNC_LEFTY_DESK | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x3a FTR_FUNC_LEFTY_DESK_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x3b FTR_FUNC_LEFTY_DESK_SEAT_ANIM | daFtrChair_c | 0x29 | existing adapter or context guard |
| 0x3c FTR_FUNC_ATM | daFtrAtm_c | 0x44 | experimental |
| 0x3d FTR_FUNC_WHEAT_FIELD | daFtrBarley_c | 0x45 | experimental |
| 0x3e FTR_FUNC_BAMBOO_GRASS | daFtrTel_c | 0x42 | existing adapter or context guard |
| 0x3f FTR_FUNC_ROLLER | daFtrRoller_c | 0x46 | experimental |
| 0x40 FTR_FUNC_CLOCK_CUCKOO | daFtrClock_c | 0x2c | experimental |

</details>
<!-- native-catalog:end -->

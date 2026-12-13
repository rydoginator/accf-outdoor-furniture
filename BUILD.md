# Building Outdoor Furniture

Run these commands from the repository root, not from `src/`.

## Prerequisites

- Python 3, Clang with PowerPC target support, llvm-objcopy, ld.lld, and readelf on PATH.
- Keep `src/`, `VERSION`, `README.md`, `tests/`, `qc/`, and optionally `cf-decomp/` in the repository.

## Supported revisions

USA Rev 0/1, PAL Rev 0/1, Japan Rev 1/2, and Korea Rev 1 are supported. Japan and Korea have been gameplay-tested by the maintainer. Each new build may still require regression testing.

Riivolution supplies its own Disabled choice; the generated XML lists only Enabled (default). Rebuild and reinstall to replace old manifests.

## Normal builds

```powershell
python build.py --region RUUE01
python build.py --all-regions
python build.py --all-regions --public
```

Normal packages go to `dist/`. Install the newest combined build using `python install.py`.
The existing regional MEM1 limits still apply; `--all-regions` can fail for revisions that exceed their reserved space.

## Diagnostic build

```powershell
python build.py --all-regions --debug
python install.py --debug

# Or compile one specific revision:
python build.py --debug --region RUUK01_01
```

`--debug` works with all seven regional profiles (USA Rev 0/1, PAL Rev 0/1, Japan Rev 1/2, Korea Rev 1). Without `--all-regions` or an explicit `--region`, it defaults to USA Rev 0. It cannot be combined with `--public` or `--test-only`. Debug packages go to `dist-debug/` by default and are marked `-debug` in their names and `debug diagnostics` in Riivolution. `python install.py --debug` selects the newest combined debug ZIP. You can also extract its `riivolution/` and `outfurn/` directories together into the SD root or Dolphin's `Load/Riivolution` directory. Back up the previous mod and boot fresh, not from an older savestate. `python install.py` without `--debug` still selects only normal combined packages.

The top-left native-font overlay shows field heap free/used/largest block (KiB; used includes allocator overhead), active/registered actors, total registered processes, outdoor model cache current/peak slots and cumulative allocation failures, native furniture actor reservations/peak, AX serviced audio voices, BGM and furniture song IDs (hex; zero if no handle), TV/instrument/music box flags and active gyroid voices, player self-click target/padding, native ray winner and last confirmation type, min/max curved world coordinates multiplied by 100, and grab/rest state. It appears during outdoor updates after the furniture cache has been initialized. Self box 0 means the additional target is inactive. Stand near and face furniture with empty hands; hold D-pad Up or Down to change the player-centered interaction box padding by one unit every six eligible updates (0–40; starts at 16). Width/depth are 32 + 2*padding; height is 32 + padding. The red box draws its real registered triangles. Native TYPE_PLAYER hit results trigger the existing tap/hold path; Ray 0=no hit, 1=self, 2=furniture, 3=other; Confirm 0=unclassified, 1=button, 2=furniture ray, 3=self ray. The ordinary furniture pointer box remains at its normal padding. The native player collision cylinder, physical furniture collision and saved data are untouched. This box supplements the native cylinder in normal and debug builds; normal builds use a fixed 16-unit pad (64 × 64 × 48 before curvature). At zero debug padding it is still a box rather than the cylinder.

The AX count is a hardware voice workload, not a count or list of individual logical sounds. Field heap is the allocator used for outdoor furniture, not the entire Wii RAM. Debug rendering and input must still be checked in gameplay. The diagnostic-only MEM1 ceiling is 8 KiB higher than each region's normal ceiling to accommodate the debug code and regional startup guard. Startup reserves the actual aligned payload end, not the whole ceiling. Normal release limits are unchanged. Debug GX, font, callback, and engine global operands use the existing regional address resolver.

For legacy users who previously set `$env:OF_POINTER_DEBUG = "1"`, remove it before normal builds (`Remove-Item Env:OF_POINTER_DEBUG -ErrorAction SilentlyContinue`). No environment variable is necessary with `--debug`.

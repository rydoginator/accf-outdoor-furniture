# Regional compatibility

With a cf-decomp checkout present, the builder binds native references by section, symbol name and offset. Experimental builds also derive the DOL layout from the split map. Conflicting profiles stop the build. Without the checkout, the builder uses the shipped bindings. Both local and public builds compile from source with no game binaries or decompilation checkout. Select PAL Rev 0 with `python build.py --region RUUP01` or NTSC-U Rev 0 with `python build.py`. The existing installer accepts either package.

| Revision | Package verification | Gameplay |
| --- | --- | --- |
| RUUE01 Rev 0 | Local and public builds, reconstructed overlay, installer, native reference and host tests | Regional build untested |
| RUUP01 Rev 0 | Local and public builds, reconstructed overlay, installer, DOL and actor REL checks | Regional build untested |
| RUUE01 Rev 1, RUUP01 Rev 1, RUUJ01 Rev 1 and Rev 2 | Map-derived experimental packages. Startup guard tested with synthetic memory. Original executables unavailable for verification. | Untested |
| RUUK01 Rev 1 | Untested and unsupported. Build with `python build.py --region RUUK01_01`. | Untested |

The builder chooses a page-aligned bootstrap base above the stack, the initial arena floor, the loaded sections and BSS. The NTSC-U base is 0x80766000. The PAL base is 0x80769000. The arena guard reserves the payload through its final aligned byte. Both profiles retain the existing address reservations for sound, persistent mod state and the two large code blocks.

The compiler applies regional native address mappings to its temporary C and assembly sources. The mappings include native globals and high/low address pairs. The package uses cached results for 24 gameplay hooks, 183 native functions and the two arena references. Optional DOL verification repeats the instruction searches on the supplied executable.

The actor bridge locates entry and call patches in the linked REL's executable section using unique instruction sequences. Its anchors exclude words modified by the native REL linker. Other player and menu paths still use offsets in known module layouts. The eight inspected REL modules used by these paths have identical unlinked text in the two supplied revisions.

Use `python build.py --test-only` with NTSC-U developer references, or `python build.py --region RUUP01 --test-only` with PAL references. To independently reconstruct and check a particular build, run `python tests/test_regional_package.py <package-directory> <original.dol> <rels-directory>`.

For example, `python build.py --region RUUJ01_02` selects Japanese revision 2. The four experimental packages intercept the initial arena call. Their bootstrap checks native entry instructions, stack setup and all displaced hook instructions before writing the first gameplay branch. On a check failure it calls the arena setter with the original request. These checks run after the loader has mapped the added DOL section. Boot on the target revision remains unverified.

The Korean Rev 1 package uses the offset within each matching regional DOL symbol to infer the hook location. The design menu placement entry moves from text offset 0x2544 to 0x254C. The furniture actor collision helper moves from 0x5980 to 0x59A8. The build uses each REL's mapped text length and passes zero for the two additional menu text arguments, matching the Korean defaults in cf-decomp. The mapped arena floor is 0x80780D00. The bootstrap starts at 0x80781000 and mod-owned tables, code and buffers move together by 0x20000 from their US locations.

These inferences assume corresponding instructions remain at the same displacement inside each matched function. An instruction inserted before a hook can invalidate that assumption. The bootstrap checks displaced instructions and native entry patterns at startup. Korean DOL contents, REL contents, object layouts, boot and gameplay have not been verified against a Korean game image. The package is untested and unsupported.

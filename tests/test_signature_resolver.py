"""Exercise bounded PPC signature matching without game binaries."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

HARNESS = r'''
#include <stdio.h>
#include <string.h>
#include "signature_resolver.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static void put32(unsigned char *p, unsigned v) {
    p[0]=(unsigned char)(v>>24);p[1]=(unsigned char)(v>>16);
    p[2]=(unsigned char)(v>>8);p[3]=(unsigned char)v;
}

int main(void) {
    unsigned char code[112];
    unsigned char dol[0x120];
    RFExecutableSection section, sections[RF_DOL_TEXT_SECTIONS];
    RFResolveResult result;
    RFResolvedCache cache;
    unsigned count=0,target=0,value=0,address=0;
    memset(code,0,sizeof(code));memset(dol,0,sizeof(dol));memset(&cache,0,sizeof(cache));
    section.data=code;section.address=0x80004000u;section.size=sizeof(code);
    section.generation=1;section.kind=RF_SECTION_REL;

    /* Branch displacement changes, but the opcode and link bits still match. */
    put32(code+8,0x28030044u);put32(code+12,0x40800110u);
    put32(code+16,0x3c808048u);put32(code+20,0x38000020u);
    put32(code+24,0x3884a4b8u);put32(code+28,0x7c6418aeu);
    put32(code+32,0x28030040u);put32(code+36,0x41810008u);
    put32(code+40,0x7c601b78u);put32(code+44,0x7c030378u);
    put32(code+48,0x4e800020u);
    CHECK(rf_resolve_section(&section,&rf_signature_scene_param_a,&result));
    CHECK(result.address==section.address+8u && result.candidates==1u);
    put32(code+52,0x48000010u);
    result.match_address=section.address+52u;result.address=result.match_address;result.candidates=1u;
    CHECK(rf_resolve_branch(&section,&result,0u,&section,1u,&target));
    CHECK(target==section.address+68u);

    /* A second equally strong location is ambiguous and must not resolve. */
    memcpy(code+56,code+8,44);
    CHECK(!rf_resolve_section(&section,&rf_signature_scene_param_a,&result));
    CHECK(result.candidates==2u);

    CHECK(rf_branch_target(0x80001000u,0x48000021u,&target));
    CHECK(target==0x80001020u);
    CHECK(rf_branch_target(0x80001000u,0x4bffffe1u,&target));
    CHECK(target==0x80000fe0u);
    CHECK(!rf_branch_target(0x80001000u,0x60000000u,&target));

    CHECK(rf_reconstruct_lis_pair(0x3c608048u,0x38639d78u,&value));
    CHECK(value==0x80479d78u);
    CHECK(rf_reconstruct_lis_pair(0x3c608048u,0x60639d78u,&value));
    CHECK(value==0x80489d78u);
    CHECK(!rf_reconstruct_lis_pair(0x3c608048u,0x38649d78u,&value));
    CHECK(rf_validate_global(0x80479d78u,0x80400000u,0x80500000u,4u));
    CHECK(!rf_validate_global(0x80479d79u,0x80400000u,0x80500000u,4u));

    CHECK(rf_address_in_sections(0x8000406cu,&section,1u));
    CHECK(!rf_address_in_sections(0x80004070u,&section,1u));
    CHECK(rf_resolve_branch(&section,&result,4u,&section,1u,&target)==0);

    /* Parse only bounded, aligned DOL text sections, not arbitrary memory. */
    put32(dol+0,0x100u);put32(dol+0x48,0x80004000u);put32(dol+0x90,16u);
    CHECK(rf_dol_text_sections(dol,sizeof(dol),sections,&count));
    CHECK(count==1u && sections[0].address==0x80004000u && sections[0].size==16u);
    CHECK(!rf_dol_text_sections(dol,0x108u,sections,&count));
    put32(dol+0,0x101u);
    CHECK(!rf_dol_text_sections(dol,sizeof(dol),sections,&count));

    section.generation=1;rf_cache_put(&cache,7u,&section,0x80004008u);
    CHECK(rf_cache_get(&cache,7u,&section,&address) && address==0x80004008u);
    section.kind=RF_SECTION_DOL;
    CHECK(!rf_cache_get(&cache,7u,&section,&address));
    section.generation=2;
    CHECK(!rf_cache_get(&cache,7u,&section,&address));
    rf_cache_invalidate(&cache,section.address,section.generation);
    CHECK(!rf_cache_get(&cache,7u,&section,&address));

    puts("PASS: bounded DOL sections, masked PPC signatures, ambiguity rejection, validated branch targets, signed/unsigned globals and type/generation-safe REL cache");
    return 0;
}
'''


def main():
    compiler = shlex.split(os.environ.get('CC', 'cc'))
    with tempfile.TemporaryDirectory(prefix='accf-signature-') as temp:
        source = Path(temp) / 'resolver_test.c'
        executable = Path(temp) / 'resolver_test.exe'
        source.write_text(HARNESS, encoding='utf-8')
        subprocess.run(compiler + ['-std=c99', '-I', str(ROOT / 'src'), str(source), '-o', str(executable)], check=True)
        subprocess.run([str(executable)], check=True)


if __name__ == '__main__':
    main()

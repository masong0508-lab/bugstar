#!/usr/bin/env python3
"""Exercise the shared terrain generator, then count terrace evaluations with gcov."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
planet, game, main, town, assets = [
    (ROOT / f).read_text() for f in ("planet.inc", "game.inc", "main.c", "town.inc", "assets.h")
]


def between(source, first, stop):
    start = source.index(first)
    return source[start:source.index(stop, start)]


def function(source, signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


prefix = r"""
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;
#define EW
""" + between(planet, "#define TW ", "enum { O_DOOR") + between(
    game, "typedef struct { u8 style,", "static const char *const pc_name"
) + between(game, "enum { MW_GLITCH", "#define NTRAIT") + r"""
static u8 wlv[NMW];
#define WL(m) wlv[m]
static struct { u8 pre[8], map[TW*TW], post[8]; } guarded;
#define hmap guarded.map
static u8 hfine[HW*HW] __attribute__((aligned(4))), cmap[HW*HW];
static u32 wseed;
static int water_lv=70, endless, cur_sys, cur_pl, cur_moon, zone;
static int city_r, city_cx, city_cy, city_L, city_on;
static struct { int kind, eco; } sys[32];
"""

dependencies = "\n".join([
    between(main, "#define NCW0 ", "static u32 relic_bits").replace(" __attribute__((section(\".ewram\")))", ""),
    function(main, "static u32 hmix(u32 h){"),
    between(main, "static u32 gal_fold(void){", "static u32 hmix(u32 h){"),
    function(main, "static int isqrt("),
    between(assets, "static const short sin_tab[", "\n};") + "\n};",
    function(main, "static int sinx("), function(main, "static int cosx("),
    function(game, "static int wr("), function(game, "static int hellw(void){"),
    between(town, "static u32 hsh(", "static void city_people("),
    re.search(r"static const u8 bay4\[16\]=\{[^}]+\};", planet).group(),
    between(planet, "static inline __attribute__((always_inline)) int hell_paint(", "static void gen_terrain("),
])
generator = function(planet, "static void gen_terrain(")
if "static void land_height_laws(" not in dependencies:
    # Also exercise the unmodified generator when replaying the pre-change budget.
    old = between(generator, "    if(WL(MW_SPIKES) ||", "    city_flatten();")
    standalone = "static void land_height_laws(u8 *lookup){ (void)lookup;\n" + old + "}"
    dependencies += standalone

checks = r"""
static u8 lookup[258];

/* Per-cell oracle for the original three byte-array passes. */
static u8 legacy(u8 value){
    int strength = WL(MW_SPIKES);
    if (!strength && wd.cls == PC_OBSIDIAN) strength = 10;
    if (strength) {
        int threshold = 175 - 2 * strength;
        if (value > threshold) value = 255;
        else if (value > threshold - 30) value = (u8)(255 - (threshold - value) * 8);
        else value /= 8;
    }
    if (WL(MW_TERRACES)) {
        int step = 6 + 2 * WL(MW_TERRACES);
        value -= value % step;
    }
    if (wd.cliffs && value > 120 && value < 150) value = value < 135 ? 120 : 150;
    return value;
}
static void parity(void){
    unsigned configurations = 0;
    memset(&guarded, 0xaf, sizeof guarded);
    memset(lookup, 0xab, sizeof lookup);
    for(int spike=0;spike<=25;spike++) for(int terr=0;terr<=25;terr++)
    for(int obsidian=0;obsidian<2;obsidian++) for(int cliffs=0;cliffs<2;cliffs++) {
        WL(MW_SPIKES)=spike; WL(MW_TERRACES)=terr;
        wd.cls=obsidian?PC_OBSIDIAN:PC_TEMPERATE; wd.cliffs=cliffs;
        u8 expected[256], scratch_before[256];
        for(int h=0;h<256;h++) expected[h]=legacy(h);
        for(int i=0;i<TW*TW;i++) hmap[i]=(u8)(i+configurations);
        memcpy(scratch_before,lookup+1,256);
        land_height_laws(lookup+1);
        for(int i=0;i<TW*TW;i++) assert(hmap[i]==expected[(u8)(i+configurations)]);
        if(!terr) assert(!memcmp(scratch_before,lookup+1,256));
        assert(lookup[0]==0xab && lookup[257]==0xab);
        for(int i=0;i<8;i++) assert(guarded.pre[i]==0xaf && guarded.post[i]==0xaf);
        configurations++;
    }
    printf("Terrain laws: %u configurations, %u exact tested heights\n",configurations,configurations*256);
}
static uint64_t hash_bytes(const u8 *p,size_t count){
    uint64_t h=UINT64_C(14695981039346656037);
    while(count--) h=(h ^ *p++)*UINT64_C(1099511628211);
    return h;
}
struct WorldCase {u32 seed; int cls,style,spikes,terraces,cliffs,city,far;};
static const struct WorldCase worlds[]={
    {13,PC_TEMPERATE,0,0,0,0,0,0}, {0x10203040,PC_DEATH,4,9,17,1,1,1},
    {0xe481ad13,PC_INFERNO,5,0,25,1,0,0}, {0xc0ffee,PC_OBSIDIAN,6,0,3,0,1,1},
    {0x1a2b3c4d,PC_OBSIDIAN,6,1,0,1,0,0}, {0x87654321,PC_ECUMENOPOLIS,7,25,1,1,1,0},
    {0x12345678,PC_MEADOW,7,0,0,1,1,0}, {0xa85a1e19,PC_ICE,4,0,1,0,0,1}
};
/* Hashes of complete hmap, hfine and cmap plus the RNG after generation, captured
   with the old per-cell transforms. Both usual and address-derived octaves run. */
static void seeded(void){
    for(unsigned i=0;i<sizeof worlds/sizeof worlds[0];i++){
        const struct WorldCase *w=&worlds[i];
        memset(&wd,0,sizeof wd); memset(wlv,0,sizeof wlv);
        wd.cls=w->cls; wd.style=w->style; wd.tseed=w->seed; wd.rough=3;
        wd.city=w->city; wd.csize=2; wd.cliffs=w->cliffs; wd.sand=wd.snow=wd.twotone=1; wd.snowl=150;
        WL(MW_TERRACES)=w->terraces; WL(MW_SPIKES)=w->spikes;
        endless=w->far; cur_sys=7; cur_pl=3; cur_moon=1; clus[5]=0x1273645; sys[7].kind=6;
        gen_terrain(w->seed);
        printf("seed %08x: %016llx %016llx %016llx %08x\n",w->seed,
               (unsigned long long)hash_bytes(hmap,sizeof hmap),(unsigned long long)hash_bytes(hfine,sizeof hfine),
               (unsigned long long)hash_bytes(cmap,sizeof cmap),wseed);
    }
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"budget")){
        WL(MW_TERRACES)=17; gen_terrain(13); return 0;
    }
    parity(); seeded(); return 0;
}
"""

GOLDEN = """
f12dd98c70150100 3a52934bac56465a 2738d2ce6ce8cf11 c5635b3d
a1861e79dee324e4 157e18c97581c61b 0d96e976d7ec14ce 1108762a
20de9c2f7e7e0161 e309f050efc5e88d a666411b09b7aa71 24a8cb58
0a5d5eea97c050e3 cd4d90e86dc93440 6d2a665048f9bf08 8d963b1c
5d5e22c7bb461c3a 99368554b3ce0155 a08c37b50a58c08a a9b9677d
8b14f10753ae86a0 99d6bcb5dd3c3fe6 08e6a5ebbf0fb034 af2223b6
7947625b4620866f 70b4f37931602165 3e0e5cfabc05597a 104c3a26
dbef3d116028faa7 21a6c9cfa42dc60c 3ffec62abe3125a3 1a510fb5
""".strip().splitlines()


def run(*args, cwd, **kwargs):
    return subprocess.run(args, cwd=cwd, check=True, text=True, **kwargs)


with tempfile.TemporaryDirectory(prefix="bugstar-terrain-") as directory:
    tmp = Path(directory)
    code = prefix + dependencies + "\n" + generator + "\n" + checks
    # Isolate the division statement on one source line for gcov even in the
    # original generator, whose loop and body were written on the same line.
    division = re.compile(r"\b(\w+\[i\]\s*=\s*\(\w+\[i\]\s*/\s*\w+\)\s*\*\s*\w+;)")
    code = division.sub(r"\n\1\n",code)
    (tmp/"terrain.c").write_text(code)
    run("gcc","-std=c11","-O1","-fno-strict-aliasing","-fsanitize=address,undefined",
        "-fno-sanitize-recover=all","-fno-pie","-no-pie","terrain.c","-o","parity",cwd=tmp)
    # The fixture allocates no heap memory. Disable ptrace-incompatible leak
    # detection while retaining ASan bounds and UBSan checks.
    env = os.environ.copy()
    env["ASAN_OPTIONS"] = env.get("ASAN_OPTIONS", "") + ":detect_leaks=0"
    output = run("./parity",cwd=tmp,stdout=subprocess.PIPE,env=env).stdout
    print(output,end="")
    seeds = [line.split(": ",1)[1] for line in output.splitlines() if line.startswith("seed ")]
    assert len(seeds) == len(GOLDEN), "Missing seeded terrain fixtures"
    for got, want in zip(seeds, GOLDEN):
        assert got == want, f"Seeded hmap, hfine, cmap or RNG changed: {got} (expected {want})"
    run("gcc","-std=c11","-O0","--coverage","terrain.c","-o","terrain",cwd=tmp)
    run("./terrain","budget",cwd=tmp)
    run("gcov","terrain.c",cwd=tmp,stdout=subprocess.DEVNULL)
    counts = [int(line.split(":",1)[0]) for line in (tmp/"terrain.c.gcov").read_text().splitlines()
              if division.search(line) and line.split(":",1)[0].strip().isdigit()]
    assert counts and 0<sum(counts)<=256, f"Terrace evaluations for one map: {sum(counts)} (budget 256)"
    print(f"Terrace evaluations for one 16,384-cell map: {sum(counts)}")

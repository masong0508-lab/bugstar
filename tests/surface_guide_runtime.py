#!/usr/bin/env python3
"""Exercise the real shared surface navigation, not a replacement simulation."""
from pathlib import Path
import re
import subprocess
import tempfile

src=(Path(__file__).resolve().parents[1]/"planet.inc").read_text()
def extract(mark):
    a=src.index(mark); b=src.index("{",a)+1; depth=1
    while depth:
        depth+=(src[b]=="{")-(src[b]=="}"); b+=1
    return src[a:b]

prefix=r"""
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef int32_t s32;typedef uint32_t u32;
#define TW 128
#define NPO 160
#define NORE 12
enum{O_DOOR,O_SHIP,O_CAGE,O_SLUG,O_PLANT,O_TREE,O_ROCK,O_WEB,O_FLOWER,O_BASE,O_MARKET,O_CANTINA,O_OFFICE,O_RACE,O_HOME,O_LOCAL,O_FOSSIL,O_RUIN,O_BEETLE,O_CRIT,O_SHRINE,O_BEACON};
typedef struct{int kind,alive;s32 x,y;int hp,var;} PObj; static PObj po[NPO]; static int frames,scanner,ore_calls;static s32 ppx,ppy;static const struct{int tier;}ore_def[]={{1},{2},{3}};
#define TL_SCANNER 0
#define LOCAL_VISITED 0x80u
static int pq_type,pq_done,pq_need=1,pq_ore,ore_n[NORE],tool;
static int ore_need_tool(int o){return o==2?2:1;}
static int ore_tool_eff(void){return tool;}
static int holding(int tool){(void)tool;return scanner;}
static int ore_of(s32 x,s32 y){(void)y;ore_calls++;int v=(x>>16)&3;return v==3?-1:v;}
"""
checks=r"""
int main(void){
    assert(surface_guide_range(0,0)==0);
    assert(surface_guide_range(0x10000,-0x10000)==2);
    assert(surface_guide_range(-0x8000,0x8001)==2);
    assert(surface_guide_range(-64*65536,-64*65536)==128);

    po[0]=(PObj){O_SHIP,1,0,0}; po[1]=(PObj){O_DOOR,1,0,0};
    po[2]=(PObj){O_CAGE,1,10<<16,0}; po[3]=(PObj){O_CAGE,1,127<<16,0};
    po[4]=(PObj){O_BASE,1,4<<16,0};po[5]=(PObj){O_SHRINE,1,5<<16,0};
    po[6]=(PObj){O_ROCK,1,2<<16,0};po[7]=(PObj){O_ROCK,1,126<<16,0};po[8]=(PObj){O_ROCK,1,1<<16,0};
    assert(surface_guide_target(0)==1&&surface_guide_target(1)==0&&surface_guide_target(2)==8);
    assert(surface_guide_next(2,-1)==1&&surface_guide_next(1,-1)==0);
    assert(surface_guide_next(0,-1)==6); /* skip invalid job, wrap to shrine */
    assert(surface_guide_next(6,-1)==5&&surface_guide_next(5,-1)==4);
    assert(surface_guide_arrow_visible(1,0,0x20000,0)); /* in the old blind ring */
    assert(surface_guide_arrow_visible(1,0,0x08000,0)); /* another A target is closer */
    assert(!surface_guide_arrow_visible(1,1,0x08000,0)); /* hands over to exact A hint */
    assert(!surface_guide_arrow_visible(1,-1,0,0));
    assert(!surface_guide_arrow_visible(1,0,0x30000,1)); /* race uses its original handoff */
    assert(surface_guide_arrow_visible(1,0,0x30001,1));
    assert(surface_guide_target(4)==3);assert(surface_guide_target(5)==4);assert(surface_guide_target(6)==5);
    assert(surface_guide_next(2,1)==4);scanner=1;assert(surface_guide_next(2,1)==3);assert(surface_guide_target(3)==6);
    int n=ore_calls;for(int i=0;i<63;i++){frames=i;assert(scan_target()==6);}assert(ore_calls-n==63);
    frames=64;assert(scan_target()==6);po[6].alive=0;assert(scan_target()==7);po[7].kind=O_PLANT;assert(scan_target()==8);po[8].alive=0;assert(scan_target()==-1);
    n=ore_calls;for(int i=0;i<1000;i++)assert(scan_target()==-1);assert(ore_calls==n);
    po[6].alive=1;po[6].x=3<<16;frames=128;assert(scan_target()==-1);po[6].x=2<<16;frames=192;assert(scan_target()==6);frames=0;assert(scan_target()==6);
    po[3].alive=0;assert(surface_guide_target(4)==2);po[2].alive=0;assert(surface_guide_target(4)==-1&&surface_guide_next(3,1)==5);po[4].alive=0;po[5].alive=0;assert(surface_guide_next(3,1)==0);scanner=0;assert(surface_guide_target(3)==-1&&surface_guide_next(2,1)==0);
    scan_i=NPO+1;scan_t=frames;assert(scan_target()==6);
    po[0].alive=0;po[1].alive=0;po[6].alive=0;
    assert(surface_guide_target(0)==-1&&surface_guide_target(1)==-1&&surface_guide_target(2)==-1);
    memset(po,0,sizeof po);ppx=ppy=0;
    po[0]=(PObj){.kind=O_LOCAL,.alive=1,.x=1<<16,.var=LOCAL_VISITED};
    po[1]=(PObj){.kind=O_LOCAL,.alive=1,.x=2<<16};
    po[2]=(PObj){.kind=O_CRIT,.alive=1,.x=1<<16,.var=1};
    po[3]=(PObj){.kind=O_CRIT,.alive=1,.x=3<<16};
    po[4]=(PObj){.kind=O_CAGE,.alive=1,.x=127<<16};
    po[5]=(PObj){.kind=O_SHRINE,.alive=1,.x=5<<16};
    po[6]=(PObj){.kind=O_ROCK,.alive=1,.x=2<<16};
    po[7]=(PObj){.kind=O_TREE,.alive=1,.x=4<<16};
    po[8]=(PObj){.kind=O_OFFICE,.alive=1,.x=8<<16};
    po[9]=(PObj){.kind=O_ROCK,.alive=1,.x=1<<16};
    pq_type=5;assert(surface_guide_target(7)==1);po[1].var=LOCAL_VISITED;assert(surface_guide_target(7)==-1);
    pq_type=6;assert(surface_guide_target(7)==3);
    pq_type=11;assert(surface_guide_target(7)==4);assert(surface_guide_next(6,1)==7);
    po[4].alive=0;assert(surface_guide_target(7)==-1);
    pq_type=12;assert(surface_guide_target(7)==5);pq_done=1;assert(surface_guide_target(7)==-1);pq_done=0;
    pq_type=7;tool=0;assert(surface_guide_target(7)==7);tool=2;assert(surface_guide_target(7)==9);
    pq_type=10;pq_ore=2;pq_need=2;tool=1;assert(surface_guide_target(7)==-1);tool=2;assert(surface_guide_target(7)==6);
    ore_n[2]=2;assert(surface_guide_target(7)==8);ore_n[2]=1;assert(surface_guide_target(7)==6);
    pq_done=1;assert(surface_guide_target(7)==-1);pq_done=0;
    memset(po,0,sizeof po);pq_need=1;
    po[0]=(PObj){.kind=O_SLUG,.alive=1,.x=1<<16};
    po[1]=(PObj){.kind=O_BEETLE,.alive=1,.x=2<<16};
    po[2]=(PObj){.kind=O_FOSSIL,.alive=1,.x=3<<16,.hp=0};
    po[3]=(PObj){.kind=O_FOSSIL,.alive=1,.x=4<<16,.hp=1};
    po[4]=(PObj){.kind=O_RACE,.alive=1,.x=5<<16};
    po[5]=(PObj){.kind=O_PLANT,.alive=1,.x=6<<16};
    pq_type=1;assert(surface_guide_target(7)==0);
    pq_type=2;assert(surface_guide_target(7)==1);
    pq_type=3;assert(surface_guide_target(7)==3);
    pq_type=4;assert(surface_guide_target(7)==4);
    pq_type=8;assert(surface_guide_target(7)==4);
    pq_type=9;assert(surface_guide_target(7)==5);
    pq_type=10;pq_ore=NORE;assert(surface_guide_target(7)==-1);
    pq_type=13;assert(surface_guide_target(7)==-1);
    pq_type=1;pq_need=0;assert(surface_guide_target(7)==-1);
    puts("Surface guide: eight modes, all twelve contract types, scanner bounds, invalid state and delivery return PASS");
}
"""
state=re.search(r"static int scan_i=-1, scan_t=-1;",src).group()
assert "ore_nav_reset(void){scan_i=scan_t=-1;" in src
assert "arrow_ship=surface_guide_next(arrow_ship," in src
assert "target=surface_guide_target(arrow_ship)" in src
assert "if(opt_arrow && target>=0)" in src
with tempfile.TemporaryDirectory() as td:
    c=Path(td)/"guide.c";exe=Path(td)/"guide"
    c.write_text(prefix+state+"\n"+"\n".join(extract(m) for m in ("static s32 wrapd(","static int scan_vein(","static int scan_target(","static int surface_nearest(","static int surface_job_match(","static int surface_job_target(","static int surface_guide_target(","static int surface_guide_next(","static int surface_guide_arrow_visible(","static int surface_guide_range("))+checks)
    subprocess.run(["cc","-std=c11","-O1","-Wall","-Wextra","-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-pie","-no-pie",str(c),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

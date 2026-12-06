#!/usr/bin/env python3
"""Verify actual local job availability and cached ore selection."""
from pathlib import Path
import re, tempfile, subprocess
root=Path(__file__).resolve().parents[1]
town=(root/"town.inc").read_text()
ore=(root/"ore.inc").read_text()
planet=(root/"planet.inc").read_text()
def func(src,mark):
    a=src.index(mark);b=src.index("{",a)+1;depth=1
    while depth:
        depth+=(src[b]=="{")-(src[b]=="}");b+=1
    return src[a:b]
prefix=r"""
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;typedef uint32_t u32;typedef uint16_t u16;typedef int32_t s32;
#define NORE 12
#define NPO 160
enum {O_DOOR,O_SHIP,O_CAGE,O_SLUG,O_PLANT,O_TREE,O_ROCK,O_WEB,O_FLOWER,O_BASE,O_MARKET,O_CANTINA,O_OFFICE,O_RACE,O_HOME,O_LOCAL,O_FOSSIL,O_RUIN,O_BEETLE,O_CRIT,O_SHRINE};
typedef struct {const char *name;u8 tier,hard;u16 price;} OreDef;
typedef struct {s32 x,y;u8 kind,alive,hp,var;} PObj;
static PObj po[NPO];
static u8 pb_count[13],pb_choices[12],pb_ore;
static u16 ore_n[NORE];
static int tool;
static int ore_tool_eff(void){return tool;}
static int ore_of(s32 x,s32 y){(void)y;return x;}
static int ore_need_tool(int o){return o<6?1:2;}
static u8 ore_candidates[2][NORE],ore_candidate_n[2];
static int ore_cache_hab=-1,ore_cache_tier=-1;
"""
tables="\n".join(re.search(p,ore,re.S).group() for p in (r"static const OreDef ore_def\[NORE\]=\{.*?\};",r"static const u8 ore_hab\[NORE\]=\{.*?\};"))
cases=r"""
static int original(int hab,int maxt,u32 h){
    int cand[NORE],n=0;
    for(int i=4;i<NORE;i++)if((ore_hab[i]&hab)&&ore_def[i].tier<=maxt&&(ore_hab[i]!=32||(h&7)==0))cand[n++]=i;
    return n?cand[(h>>8)%n]:4;
}
int main(void){
    assert(local_offer_prepare()==0);
    po[0]=(PObj){.kind=O_SLUG,.alive=1};
    po[1]=(PObj){.kind=O_BEETLE,.alive=0};
    po[2]=(PObj){.kind=O_RACE,.alive=1};
    po[3]=(PObj){.kind=O_ROCK,.alive=1,.x=6};
    po[4]=(PObj){.kind=O_CRIT,.alive=1,.var=1};
    po[5]=(PObj){.kind=O_CRIT,.alive=1,.var=0};
    assert(local_offer_prepare()==4);
    assert(pb_count[1]==1&&pb_count[2]==0&&pb_count[4]==1&&pb_count[8]==1&&pb_count[6]==1&&pb_count[7]==0&&pb_count[10]==0);
    tool=2;assert(local_offer_prepare()==6&&pb_count[7]==1&&pb_count[10]==1&&pb_ore==6);
    ore_n[9]=5;assert(local_offer_prepare()==6&&pb_count[10]==5&&pb_ore==9);
    for(int t=1;t<=12;t++)for(int n=0;n<=160;n++)for(int extra=0;extra<=2;extra++){
        int v=local_offer_need(t,n,extra);assert(v>=0&&v<=n&&(!n||v>0));
    }
    memset(po,0,sizeof po);memset(ore_n,0,sizeof ore_n);
    for(int i=0;i<NPO;i++)po[i]=(PObj){.kind=O_PLANT,.alive=1};
    assert(local_offer_prepare()==1&&pb_count[9]==NPO&&pb_choices[0]==9);
    po[0]=(PObj){.kind=O_CAGE,.alive=1};po[1]=(PObj){.kind=O_CAGE,.alive=1};po[2]=(PObj){.kind=O_SHRINE,.alive=1};po[3]=(PObj){.kind=O_SHRINE,.alive=0};
    assert(local_offer_prepare()==3&&pb_count[11]==2&&pb_count[12]==1&&pb_choices[1]==11&&pb_choices[2]==12);
    assert(local_offer_need(11,1,2)==1&&local_offer_need(11,2,0)==2&&local_offer_need(12,1,0)==1);
    po[0].alive=po[1].alive=po[2].alive=0;assert(local_offer_prepare()==1&&pb_count[11]==0&&pb_count[12]==0);
    unsigned checks=0;
    for(int hab=0;hab<64;hab++)for(int tier=0;tier<=6;tier++)for(u32 i=0;i<4096;i++){
        u32 h=i*2654435761u+hab*17u;
        assert(ore_pick_cached(hab,tier,h)==original(hab,tier,h));checks++;
    }
    for(u32 i=0;i<10000;i++){
        int hab=i&63,tier=i%7;u32 h=i*2246822519u;
        assert(ore_pick_cached(hab,tier,h)==original(hab,tier,h));checks++;
    }
    printf("Local work availability and %u exact cached ore selections PASS\n",checks);
}
"""
assert "if(!o->alive)continue;" in func(town,"static int local_offer_prepare(")
assert "if(list_pick(pg,\"CHOOSE LOCAL WORK\"" in town
assert "ctim[best]=0" in planet and "ore_nav_reset();" in planet
assert "free_bug(rndi(8)<2?BUG_PILL:rndi(6)); job_event_credit(11);" in planet
assert "relic_found(); job_event_credit(12);" in planet
assert "if(job_deliver()) return;" in town
assert "job_event_credit(kart_on?8:4)" in town
kart=(root/"kart2.inc").read_text()
assert "if(me==1 && rc[0].fin && !rc[0].out && pq_type==8 && !pq_done){ kart_won=1; job_event_credit(8); }" in kart
with tempfile.TemporaryDirectory() as td:
    c=Path(td)/"test.c";exe=Path(td)/"test"
    c.write_text(prefix+tables+"\n"+"\n".join(func(town,x) for x in ("static void local_offer_count(","static int local_offer_need(","static int local_offer_prepare("))+"\n"+func(ore,"static int ore_pick_cached(")+cases)
    subprocess.run(["cc","-std=c11","-O2","-Wall","-Wextra","-Werror","-fsanitize=undefined","-fno-sanitize-recover=all",str(c),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

# Exercise actual completion and delivery helpers independently of menu drawing.
payout_prefix=r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8;
#define NORE 12
static int pq_type,pq_done,pq_have,pq_need,pq_gold,race_best,kart_won,ore_n[NORE];
static u8 pq_ore;
static int gold,fame,st_uniq,saves,xp,checks,refuse;
static int dlv(void){return 1;}
static void gain_xp(int n){xp+=n;}
static void ach_check(void){checks++;}
static void show_msg(const char *b){assert(strlen(b)<40);}
static void sfx(int n){(void)n;}
static void save_game(void){saves++;}
static void txt_copy(char *b,size_t n,const char *s){snprintf(b,n,"%s",s);}
static void txt_append(char *b,size_t n,const char *s){snprintf(b+strlen(b),n-strlen(b),"%s",s);}
static void txt_number(char *b,size_t n,int v){snprintf(b+strlen(b),n-strlen(b),"%d",v);}
static int ore_take(int o,int n){if(refuse||o<0||o>=NORE||n<0||ore_n[o]<n)return 0;ore_n[o]-=n;return 1;}
"""
payout_cases=r"""
int main(void){
    pq_type=10;pq_ore=6;pq_need=3;pq_gold=125;pq_have=99;ore_n[6]=2;
    job_tick();assert(!pq_done&&!gold&&!saves);assert(!job_deliver()&&pq_have==2);
    ore_n[6]=5;job_tick();assert(!pq_done&&!gold&&ore_n[6]==5);refuse=1;
    assert(!job_deliver()&&!pq_done&&ore_n[6]==5&&!saves);refuse=0;
    assert(job_deliver()&&pq_done&&gold==125&&ore_n[6]==2&&saves==1);
    assert(!job_deliver());job_tick();assert(gold==125&&saves==1&&ore_n[6]==2);
    pq_type=11;pq_done=0;pq_have=0;pq_need=2;pq_gold=30;
    job_event_credit(12);assert(!pq_have);job_event_credit(11);assert(pq_have==1&&!pq_done);
    job_event_credit(11);job_event_credit(11);assert(pq_done&&pq_have==2&&gold==155&&saves==2);
    pq_type=12;pq_done=0;pq_need=1;pq_have=0;pq_gold=40;job_event_credit(12);job_event_credit(12);
    assert(pq_done&&pq_have==1&&gold==195&&saves==3&&fame==24&&st_uniq==3&&checks==3&&xp==39);
    pq_type=4;pq_done=0;pq_have=0;pq_need=1;pq_gold=10;race_best=1;kart_won=1;
    job_tick();assert(!pq_done&&gold==195);job_event_credit(8);assert(!pq_done&&!pq_have);
    job_event_credit(4);job_event_credit(4);assert(pq_done&&gold==205);
    pq_type=8;pq_done=0;pq_have=0;pq_gold=11;job_tick();assert(!pq_done);
    job_event_credit(4);assert(!pq_done);job_event_credit(8);job_event_credit(8);assert(pq_done&&gold==216);
    assert(race_best==1&&kart_won==1&&saves==5);
    puts("Delivery consumption, one-time rescue/shrine rewards and original race completion PASS");
}
"""
with tempfile.TemporaryDirectory() as td:
    c=Path(td)/"payout.c";exe=Path(td)/"payout"
    c.write_text(payout_prefix+"\n".join(func(town,x) for x in ("static void job_finish(","static void job_tick(","static int job_deliver(","static void job_event_credit("))+payout_cases)
    subprocess.run(["cc","-std=c11","-O1","-Wall","-Wextra","-Werror","-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-pie","-no-pie",str(c),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

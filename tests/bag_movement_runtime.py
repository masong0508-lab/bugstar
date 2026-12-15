"""Run the retail bag and movement code with a metered map and no hardware."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
main, game, dungeon = [(root / name).read_text() for name in ("main.c", "game.inc", "dungeon.inc")]

ui = (root / "ui.inc").read_text()

def function(source, signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]

def definitions(source, pattern):
    return "\n".join(re.findall(pattern, source, re.M)) + "\n"

code = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef int32_t s32;
typedef uint32_t u32;
typedef int64_t s64;
typedef uint64_t u64;
"""
code += definitions(game, r'^(?:enum \{ (?:R_NORMAL|IT_NONE|BE_FOOD|SE_STUN).*|typedef struct .* Gear;|#define BAGMAX .*)$')
code += definitions(main, r'^#define (?:S64_MAX|PRAD|PBOX|DBG_EDGE).*')
code += definitions(dungeon, r'^#define MW .*')
code += r"""
static Gear bag[BAGMAX];
static int bag_n,bag_sel,food,scene,depth_no,portal_depth,escape_flag,call_flag,blast_flag;
static s64 hearts,maxh,mp,maxmp,st_str;
static int berry_map[8],berry_known[8],seed_map[6],seed_known[6],spell_known[64],spell_sel;
static int speed_t,sight,dizzy_t,strong_t,stun_t;
static const char *berry_col[8]={"RED"},*seed_look[6]={"TINY"},*gem_name[4]={"A","B","C","D"},*gem_use[4]={"A","B","C","D"};
static struct {const char *name;} spell_def[64];
enum { SP_CORE=4, XO_MOVE, D_FLOOR, D_WALL, D_PILLAR, D_LOCK };
static int hud, xp;
static char message[64];
static void say(const char *s){strcpy(message,s);}
static void hud_now(void){hud++;}
static void earn(int n){(void)n;}
static void gain_xp(int n){xp+=n;}
static void equip(int n){(void)n;}
static int feed_pet(int n){(void)n;return 0;}
static void recalc(void){}
#define scpy strcpy
#define scat strcat
"""
for src, sig in [(main, "static s64 sadd("), (main, "static s64 sdiv("),
                 (game, "static void txt_append("), (game, "static void txt_number("),
                 (game, "static void hud_bag_label("), (game, "static void drop_at("), (game, "static void eat("),
                 (game, "static void use_index(")]:
    code += function(src,sig) + "\n"
code += r"""
static s64 gold;
static int pet_away_t,pet_sold_g,bz_bbn;
static Gear bz_bb[6];
"""
for src, sig in [(game,"static s64 saved_gold("),(game,"static int is_gear("),
                 (ui,"static void bz_push(const Gear *g){"),(ui,"static int bulk_eligible("),(ui,"static void bulk_remove(")]:
    code += function(src,sig) + "\n"
code += r"""
static void bulk(void){
    Gear before[BAGMAX],expected[BAGMAX],back[6];
    const u8 kind[]={IT_THORN,IT_GEM,IT_POTION,IT_CHARM,IT_FISH,IT_SHELL,IT_CRUMB};
    unsigned count=0;
    for(int buddy=0;buddy<=1;buddy++)for(int n=1;n<=BAGMAX;n++)for(int cursor=0;cursor<n;cursor++){
        bag_sel=cursor;bag_n=n;bz_bbn=0;
        for(int i=0;i<n;i++)bag[i]=(Gear){kind[(i+n)%7],(i+n)%8,(i+n/2)%4,0,0,i};
        memcpy(before,bag,sizeof bag);
        for(int i=0;i<bag_n;){
            Gear g=bag[i];
            int gear=g.it==IT_SHELL||g.it==IT_THORN||g.it==IT_CHARM;
            int remove=buddy?((gear && g.rar!=R_UNIQUE)||g.it==IT_GEM||(g.it==IT_FISH&&g.sub==4)):(gear&&g.rar==R_NORMAL);
            if(!remove){i++;continue;}
            if(!buddy)bz_push(&g);
            drop_at(i);
        }
        int at=bag_sel,len=bag_n,bb=bz_bbn;
        memcpy(expected,bag,sizeof bag);memcpy(back,bz_bb,sizeof back);
        bag_sel=cursor;bag_n=n;bz_bbn=0;memcpy(bag,before,sizeof bag);
        bulk_remove(buddy);
        assert(len==bag_n && at==bag_sel && bb==bz_bbn);
        assert(!memcmp(expected,bag,len*sizeof(Gear)) && !memcmp(back,bz_bb,bb*sizeof(Gear)));
        count++;
    }
    gold=31;pet_sold_g=121;pet_away_t=900;
    assert(saved_gold()==152 && saved_gold()==152 && gold==31);
    pet_away_t=0;assert(saved_gold()==31);
    gold=INT64_MAX-1;pet_away_t=1;assert(saved_gold()==INT64_MAX);
    printf("%u bulk sales, buyback, quick slots and pending payouts PASS\n",count);
}
static void items(void){
    for(int i=0;i<BAGMAX;i++){
        char label[26],prefix[12];snprintf(prefix,sizeof prefix,"%d ",i+1);
        hud_bag_label(label,i,"BLESSED CRYSTAL SHELL OF THE FOX");
        assert(strlen(label)==25 && !strncmp(label,prefix,strlen(prefix)));
    }
    maxh=100; maxmp=43;
    for(int k=0;k<5;k++){
        Gear g[]={{IT_POTION,0},{IT_POTION,1},{IT_CRUMB,0},{IT_GEM,0},{IT_GEM,2}};
        bag[0]=g[k]; bag_n=1;bag_sel=0;hud=0;message[0]=0;
        hearts=maxh;mp=maxmp;food=100;
        use_index(0);
        assert(bag_n==1 && bag_sel==0 && !hud && strstr(message,"FULL"));
        hearts--;mp--;food--;use_index(0);
        assert(!bag_n && !bag_sel && hud==1);
        assert((k==0||k==3)?hearts==maxh:k==1?mp==maxmp:food==100);
    }
    maxh=INT64_MAX;hearts=maxh-1;bag_n=1;bag[0]=(Gear){IT_POTION,0};
    use_index(0);assert(!bag_n && hearts==maxh);
    bag_n=1;bag[0]=(Gear){IT_BERRY,0};berry_map[0]=BE_HEAL;use_index(0);
    assert(berry_known[0] && !bag_n);
    bag_n=1;bag[0]=(Gear){IT_GEM,1};use_index(0);assert(xp==20 && !bag_n);
    for(int n=1;n<=BAGMAX;n++)for(int s=0;s<n;s++)for(int i=0;i<n;i++){
        bag_n=n;bag_sel=s;for(int j=0;j<n;j++)bag[j].sub=j;
        drop_at(i);
        assert(bag_n==n-1 && bag_sel>=0 && (bag_n?bag_sel<bag_n:bag_sel==0));
        if(s!=i)assert(bag[bag_sel].sub==s);
    }
    puts("Full and partial restores, item identification and all bag positions PASS");
}
static unsigned reads;
static u8 dmap[MW*MW];
static int pknock_t,dbg_noclip,dodge_t,moved_real,bumps;
static s32 px_,py_,pvx,pvy;
static int xo_v(int i){(void)i;return 100;}
static void thump(int big){bumps+=big+1;}
"""
code += function(dungeon,"static int solid(").replace("int t=dmap[","reads++; int t=dmap[") + "\n"
code += function(main,"static s32 iabs(") + "\n"
code += function(main,"static int box_solid(") + "\n"
code += function(main,"static void player_move(") + "\n"
code += r"""
static int original(int x,int y,int r){
    return solid(x-r,y-r)||solid(x+r,y-r)||solid(x-r,y+r)||solid(x+r,y+r);
}
static void movement(void){
    unsigned old=0,now=0,count=0;
    int radii[]={0x1000,0x1400,0x1800,PRAD,0x3400,0x7fff,0x9fff};
    for(int map=0;map<3;map++){
        for(int i=0;i<MW*MW;i++)dmap[i]=map==0?D_FLOOR:((i*83+i/7+map)%11<map*2?D_WALL+i%3:D_FLOOR);
        for(int x=-65536;x<=(MW+1)*65536;x+=4096)
        for(int y=-65536;y<=(MW+1)*65536;y+=8192)
        for(unsigned j=0;j<sizeof radii/sizeof *radii;j++){
            int r=radii[j];reads=0;int expected=original(x,y,r);old+=reads;
            reads=0;assert(box_solid(x,y,r)==expected);now+=reads;count++;
        }
    }
    assert(now<old);
    memset(dmap,D_FLOOR,sizeof dmap);px_=py_=0x58000;moved_real=1;reads=0;
    player_move(0,0);assert(!moved_real && !reads);
    player_move(0x1000,0);assert(moved_real && px_==0x58400 && py_==0x58000 && reads<=2);
    dmap[5*MW+6]=D_LOCK;px_=0x5cfff;pvx=0x1000;
    player_move(0x1000,0x1000);assert(!pvx && px_==0x5cfff && moved_real && bumps==1);
    dbg_noclip=1;player_move(0x1000,0);assert(px_>0x5cfff);
    printf("%u collision comparisons PASS, map reads %u -> %u\n",count,old,now);
}
int main(void){movement();items();bulk();}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "bag_movement"
    subprocess.run(["cc","-x","c","-std=c11","-O1","-fsanitize=address,undefined",
                    "-fno-sanitize-recover=all","-o",exe,"-"],input=code,text=True,check=True,timeout=90)
    subprocess.run([exe],check=True,timeout=60)

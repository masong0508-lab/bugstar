"""Exercise real bag input and the surface star iterator without GBA hardware."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]

def extract(file, start, end):
    source = (root / file).read_text()
    at = source.index(start)
    return source[at:source.index(end, at)]

code = """
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { K_SEL=1, K_L=2, K_R=4, K_UP=8, K_DOWN=16, K_B=32, NSPELL=4 };
static int held, hit, bag_n=3, bag_sel, scene, cast_flag=-1, spell_sel, uses;
#define HELD(k) (held&(k))
#define HIT(k) (hit&(k))
#define scpy strcpy
#define scat strcat
static struct {const char *name;} spell_def[NSPELL]={{"Fire"},{"Spark"},{"Heal"},{"Shield"}};
static void say(const char *s){(void)s;}
static void hud_now(void){}
static int spell_ok(int k){ return k!=2; }
static void use_item(void){uses++;}
"""
code += extract("game.inc", "enum { BAG_SURFACE_COMBO", "\n}\n") + "\n}\n"
code += extract("planet.inc", "static inline int surface_star_wrap", "IWRAM static void render_planet")
code += """
static void tick(int h,int p,int bypass){held=h;hit=p;bag_input(bypass);}
int main(void){
    tick(K_SEL|K_DOWN,K_SEL|K_DOWN,BAG_SURFACE_TOOL); assert(bag_sel==0);
    tick(0,0,0); assert(cast_flag<0);
    tick(K_R,K_R,BAG_SURFACE_STRAFE); assert(bag_sel==0);
    tick(K_L,K_L,BAG_SURFACE_STRAFE); assert(bag_sel==0);
    tick(K_R,K_R,0); assert(bag_sel==1);
    tick(K_SEL|K_UP,K_SEL|K_UP,BAG_SURFACE_STRAFE); assert(bag_sel==0);
    tick(0,0,BAG_SURFACE_STRAFE); assert(cast_flag<0);
    tick(K_SEL,K_SEL,0); tick(0,0,0); assert(cast_flag==spell_sel);
    cast_flag=-1; scene=1;
    tick(K_SEL|K_R,K_SEL|K_R,0); assert(spell_sel==1);
    tick(0,0,0); assert(cast_flag<0);
    tick(K_B,K_B,0); assert(uses==1);
    for(int heading=0; heading<1024; heading++){
        int hor=(heading*536)>>10, x=surface_star_x(hor), y=5;
        for(int k=0;k<88;k++){
            assert(x==(((k*83+17-hor)%536)+536)%536);
            assert(y==(k*31+5)%50);
            x=surface_star_wrap(x+83,536); y=surface_star_wrap(y+31,50);
        }
    }
    puts("90,112 star positions and eight control cases passed");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / "surface.c"
    binary = Path(tmp) / "surface"
    source.write_text(code)
    subprocess.run(["cc", "-std=c99", "-O2", "-Wall", "-Werror", str(source), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

"""Validate real command mappings and non-mutating quick-potion selection."""
import subprocess
import tempfile
from pathlib import Path
src=(Path(__file__).resolve().parents[1]/"planet.inc").read_text()
detail=src[src.index("enum { CMD_RESUME"):src.index("static void command_row")]
prefix="""
#include <assert.h>
typedef unsigned char u8;
#define NSPELL 12
#define IT_POTION 7
static struct {int it,sub;} bag[8];
static int bag_n;
"""
cases="""
int main(void){
    assert(cmd_surface[0]==CMD_RESUME&&cmd_dungeon[0]==CMD_RESUME);
    assert(cmd_surface[1]==CMD_HEAL&&cmd_dungeon[1]==CMD_HEAL);
    assert(cmd_surface[2]==CMD_BAG&&cmd_dungeon[2]==CMD_BAG);
    assert(cmd_surface[3]==CMD_CAMERA&&cmd_dungeon[3]==CMD_CAST);
    assert(cmd_surface[4]==CMD_GUIDE&&cmd_dungeon[4]==CMD_SPELL);
    assert(cmd_surface[5]==CMD_FULL&&cmd_dungeon[5]==CMD_FULL);
    assert(cmd_surface[6]==CMD_HELP&&cmd_dungeon[6]==CMD_HELP);
    assert(command_health_slot()==-1);
    bag_n=3;bag[0].it=3;bag[1].it=IT_POTION;bag[1].sub=1;bag[2].it=IT_POTION;
    assert(command_health_slot()==2 && bag[1].sub==1 && bag_n==3);
}
"""
with tempfile.TemporaryDirectory() as temp:
    d=Path(temp);p=d/"controls.c";exe=d/"controls";p.write_text(prefix+detail+cases)
    subprocess.run(["cc",p,"-o",exe],check=True)
    subprocess.run([exe],check=True)
print("Surface/dungeon commands and health potion routing PASS")

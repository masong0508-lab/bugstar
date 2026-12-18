"""Test all state branches in the stock-campaign objective caption."""
from pathlib import Path
import tempfile
import subprocess
source = (Path(__file__).resolve().parents[1] / "main.c").read_text()
body = source[source.index("static const char *dungeon_objective("):source.index("static void dungeon_objective_chip(")]
with tempfile.TemporaryDirectory() as d:
    path = Path(d) / "dungeon.c"
    exe = Path(d) / "dungeon"
    path.write_text("#include <assert.h>\n#include <string.h>\n"+body+r'''
int main(void){
 assert(!strcmp(dungeon_objective(0,0,0),"FIND DOWN STAIRS"));
 assert(!strcmp(dungeon_objective(0,0,1),"STAIRS FOUND"));
 assert(!strcmp(dungeon_objective(1,1,1),"DEFEAT THE BOSS"));
 assert(!strcmp(dungeon_objective(1,0,0),"RETURN: STAIRS UP"));
}
''')
    subprocess.run(["cc",str(path),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    print("Dungeon: explore, stair discovery, boss and return objectives PASS")

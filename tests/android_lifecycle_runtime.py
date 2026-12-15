#!/usr/bin/env python3
"""Run the production Android quit path on a real pthread and real SRAM file."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
hw = (root / "pc/pc_hw.c").read_text()
main = (root / "pc/pc_main.c").read_text()


def function(source, marker):
    start = source.index(marker)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


thread_start = main.index("static int g_open_win, g_thread_rc;")
thread_end = main.index("\n#endif\n\nint main(", thread_start)
prefix = r"""
#define _POSIX_C_SOURCE 200809L
#define PC_ANDROID 1
#define PC_SDL 1
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
static unsigned char cartridge[32768];
#define SRAMB ((uintptr_t)cartridge)
static const char *g_sav;
static uint64_t g_saved_hash;
static int g_argc; static char **g_argv;
static int quits,opened,closed,returned,crash_ready,crash_finished,fail_open,fatal;
static int exit_entered;
static _Thread_local int driver_tls_ready;
static pthread_t owner;
static uint64_t pc_hash_sram(void) { return cartridge[0]; }
static void check_save(void) {
    FILE *f=fopen(g_sav,"rb");assert(f);
    for(unsigned i=0;i<sizeof cartridge;i++)assert(fgetc(f)==0x5a);
    assert(fgetc(f)==EOF);assert(fclose(f)==0);
}
static int plat_open(int argc,char **argv) {
    (void)argc;(void)argv;opened++;owner=pthread_self();driver_tls_ready=1;return fail_open;
}
static void plat_close(void) {
    assert(pthread_equal(owner,pthread_self()));
    assert(driver_tls_ready); /* GLES may no longer be called after bionic's C++ TLS teardown. */
    if(quits)check_save(); /* Quit must flush before releasing the platform. */
    closed++;
}
static void pc_crash_thread_init(void) { crash_ready++; }
static void pc_crash_thread_finish(void) { crash_finished++; }
static const char *SDL_GetError(void) { return "unused"; }
static void win_fatal(const char *text) { (void)text;fatal++; }
/* Android 15 pthread_exit finalizes C++ thread_local objects BEFORE invoking
   pthread cleanup handlers. Model that boundary, then use a real pthread exit. */
static _Noreturn void android_pthread_exit(void *value) {
    driver_tls_ready=0;exit_entered++;
    pthread_exit(value);
}
#define pthread_exit android_pthread_exit
void pc_game_thread_finish(void);
void pc_quit_now(void);
static void game_entry(void) {
    if(quits)pc_quit_now();
    returned++;
}
"""
cases = r"""
int main(int argc,char **argv) {
    assert(argc==2);g_sav=argv[1];memset(cartridge,0x5a,sizeof cartridge);
    g_open_win=1;quits=1;
    pthread_t thread;
    assert(pthread_create(&thread,0,game_thread,0)==0);
    assert(pthread_join(thread,0)==0);
    assert(opened==1&&closed==1&&returned==0&&crash_ready==1&&crash_finished==1&&exit_entered==1&&!g_thread_rc&&!fatal);
    check_save();
    /* A normal game return must still close exactly once on its owner thread. */
    quits=0;opened=closed=returned=crash_ready=crash_finished=exit_entered=0;
    assert(pthread_create(&thread,0,game_thread,0)==0);
    assert(pthread_join(thread,0)==0);
    assert(opened==1&&closed==1&&returned==1&&crash_ready==1&&crash_finished==1&&!exit_entered&&!g_thread_rc&&!fatal);
    check_save();
    fail_open=1;opened=closed=returned=crash_ready=crash_finished=0;
    assert(pthread_create(&thread,0,game_thread,0)==0);
    assert(pthread_join(thread,0)==0);
    assert(opened==1&&closed==1&&returned==0&&crash_ready==1&&crash_finished==1&&!exit_entered&&g_thread_rc==2&&fatal==1);
    puts("Android lifecycle: quit saved 32768 bytes, closed before driver TLS teardown on the game thread, joined and returned; normal return closed once PASS");
}
"""

with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    source, executable = path / "lifecycle.c", path / "lifecycle"
    source.write_text(prefix + "\n".join([
        function(hw, "static int save_write("),
        function(hw, "void pc_save_flush("),
        function(hw, "void pc_hw_finish("),
        function(hw, "void pc_quit_now("),
        main[thread_start:thread_end],
    ]) + cases)
    subprocess.run([
        # Exercise thread/cleanup behavior without GCC's optimized glibc
        # pthread_cleanup_push macro producing a spurious -Wclobbered error.
        "cc", "-std=c11", "-O0", "-Wall", "-Wextra", "-Werror", "-pthread",
        "-fsanitize=undefined", "-fno-sanitize-recover=all", str(source),
        "-o", str(executable),
    ], check=True)
    result = subprocess.run([str(executable), str(path / "cartridge.sav")],
                            check=False, capture_output=True, text=True, timeout=10)
    assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
    assert "normal return closed once PASS" in result.stdout, (
        "Android quit ended the process instead of returning through its game thread",
        result.stdout, result.stderr,
    )
    print(result.stdout, end="")

# Re-entering the actual game must release mode gates left by an interrupted
# title menu / Kart World / Mode 7 race before a new IRQ or save can run.
game = (root / "main.c").read_text()
sound = (root / "sound.inc").read_text()
music_types = sound[sound.index("typedef struct { u32 seed;"):sound.index("static void mus_gather(")]
game_prefix = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;typedef uint16_t u16;typedef uint8_t u8;typedef int8_t s8;
static u16 video[2],gpio;
#define IWRAM_DATA /* Desktop and Android use the default data section. */
#define VRAM video
#define GP_DATA gpio
static volatile u16 *page;
static int keys,keys_old,in_game,in_menu,sys_req,scene,hud_pend,hud_stale,hdma_on,page_back,frames;
static int auto_run,tapU_t,run_stuck,run_hint,m7_on,m7_arm,m7_armed,m7_want,m7_strip;
static int kr_mode,kart_on,kt_painted,nkslot,nkhid,nrc,ks_state,kloop_on,nkl;
static int kw_mode,kw_quit,mw_force,kart_req,forge_on,hum_req,launch_flag,enter_dungeon_flag;
static int scr_black,kg_fadein,film_mode,fx_pw,rum_ready,rum_len,rum_hold,rum_acc,rum_on;
static struct {int go;} dbg;
"""
game_cases = r"""
int main(void){
    for(int attempt=0;attempt<3;attempt++){
        keys=keys_old=0x3ff;in_game=sys_req=scene=1;in_menu=0x10001;
        hud_pend=hud_stale=hdma_on=page_back=1;page=video+1;frames=vbl_count=12000;
        auto_run=tapU_t=run_stuck=run_hint=1;m7_on=m7_arm=m7_armed=m7_want=1;m7_strip=80;
        kr_mode=kart_on=kt_painted=nkslot=nkhid=ks_state=kloop_on=nkl=1;nrc=12;
        kw_mode=kw_quit=mw_force=kart_req=forge_on=1;
        hum_req=launch_flag=enter_dungeon_flag=scr_black=kg_fadein=film_mode=dbg.go=1;
        memset(&mus,0xa5,sizeof mus);mus_track=6;mus_step=mus_t=mus_hold1=mus_hold4=mus_fight=fx_pw=1;
        rum_ready=rum_len=rum_hold=rum_acc=rum_on=gpio=1;
        android_game_session_reset();
        assert(!kw_mode&&!forge_on); /* do_save's early-return gates released */
        assert(!m7_on&&!m7_arm&&!m7_armed&&!m7_want&&m7_strip==160);
        assert(!in_menu&&!in_game&&!film_mode&&!dbg.go&&!hud_pend&&!hud_stale&&!hdma_on);
        assert(!keys&&!keys_old&&!sys_req&&!scene&&!frames&&!vbl_count&&page==VRAM&&!page_back);
        assert(!auto_run&&!tapU_t&&!run_stuck&&!run_hint);
        assert(!kr_mode&&!kart_on&&!kt_painted&&!nkslot&&!nkhid&&nrc==1&&!ks_state&&!kloop_on&&!nkl);
        assert(!kw_quit&&!mw_force&&!kart_req&&!hum_req&&!launch_flag&&!enter_dungeon_flag&&!scr_black&&!kg_fadein);
        assert(mus_track==-1&&!mus_step&&!mus_t&&!mus_hold1&&!mus_hold4&&!mus_fight&&!fx_pw);
        const unsigned char *m=(const unsigned char*)&mus;for(unsigned i=0;i<sizeof mus;i++)assert(!m[i]);
        assert(!rum_ready&&!rum_len&&!rum_hold&&!rum_acc&&!rum_on&&!gpio);
    }
    puts("Android game restart: interrupted menu/race save gates, Mode7 IRQ, input and sound state cleared on three entries PASS");
}
"""
reset = function(game, "static void android_game_session_reset(void){")
entry = function(game, "int main(void){")
assert entry.index("android_game_session_reset();") < entry.index("BLACKOUT();")
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    source, executable = path / "game_restart.c", path / "game_restart"
    source.write_text(game_prefix + music_types + "\n".join([
        function((root / "m7.inc").read_text(), "static void m7_end(void){"),
        function((root / "kart.inc").read_text(), "static void kart_reset(void){"),
        function((root / "rumble.inc").read_text(), "static void rumble_stop(void){"),
        reset,
    ]) + game_cases)
    subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=undefined", "-fno-sanitize-recover=all",
                    str(source), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)

# A configuration teardown writes settings even when the first-run tutorial has
# not been acknowledged. Exercise the real front-end entry through cfg_load,
# with an existing settings file, rather than inferring completion from that file.
sdl = (root / "pc/platform/pc_sdl.c").read_text()
startup = sdl[sdl.index("int plat_open(int argc, char **argv){"):
              sdl.index("    int force_fs=-1; const char *drv=NULL;")]
startup_prefix = r"""
#define PC_ANDROID 1
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static int platform_ready,android_instance,boot_logged,menu_render_logged;
static int menu_open,menu_page,menu_sel,menu_wait,menu_slot;
static int g_bg,g_app_save,g_app_resume,g_pace_reset,g_paused_focus;
static int g_first_run,g_help_first,g_size_arg,g_quiet,g_touch,g_thide,g_no_audio,g_fast;
static unsigned char kst[512];static int g_lastkeys;
static int ted_on,ted_sel,tm_page,tm_info_first,pad_report_visible;
static int dw_,dh_,shot_pending,saved_at,fps_n,present_n,fps_show,tick_show,a_acc;
static char toast[80];static int toast_until,g_low_ram,g_mem_pressure;
static struct {unsigned count,slow;int level;} g_governor;
static const char *g_cfgpath;
static int saved_setting;
static void pc_mp_reset_session(void) {}
static void touch_release_all(void) {}
static int pc_mouse_x,pc_mouse_y,pc_mouse_b,pc_mouse_wheel;
static uint16_t pending_keys,pending_mouse,blocked_keys;
static void cfg_defaults(void) { saved_setting=0; }
static void cfg_load(void) { saved_setting=7; }
"""
startup_cases = r"""
int main(int argc,char **argv){
    assert(argc==2);g_cfgpath=argv[1];
    FILE *f=fopen(g_cfgpath,"w");assert(f);fputs("settings saved on pause\n",f);assert(fclose(f)==0);
    /* Restart before the scheduled first tutorial draw. */
    g_first_run=1;g_help_first=0;
    blocked_keys=pending_keys=pending_mouse=1023;pc_mouse_b=3;pc_mouse_wheel=2;kst[1]=1;
    plat_open(0,0);assert(g_first_run==1&&!g_help_first&&saved_setting==7);
    assert(pc_mouse_x==-1 && pc_mouse_y==-1 && !pc_mouse_b && !pc_mouse_wheel);
    assert(!blocked_keys && !pending_keys && !pending_mouse && !kst[1]);
    /* Restart while the unacknowledged tutorial is visible, more than once. */
    for(int i=0;i<2;i++){
        g_first_run=0;g_help_first=1;
        plat_open(0,0);assert(g_first_run==1&&!g_help_first&&saved_setting==7);
    }
    /* A real PLAY acknowledgement clears both flags: do not show it again. */
    g_first_run=g_help_first=0;
    plat_open(0,0);assert(!g_first_run&&!g_help_first&&saved_setting==7);
    assert(unlink(g_cfgpath)==0);
    plat_open(0,0);assert(g_first_run==1&&!g_help_first);
    puts("Android tutorial restart: pending/visible help survives saved settings; acknowledged help stays dismissed PASS");
}
"""
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    source, executable = path / "tutorial_restart.c", path / "tutorial_restart"
    source.write_text(startup_prefix + function(sdl, "static void pointer_reset(void){")
                      + function(sdl, "static void input_reset(void){") + startup + "return 0;\n}\n" + startup_cases)
    subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-fsanitize=undefined", "-fno-sanitize-recover=all",
                    str(source), "-o", str(executable)], check=True)
    result = subprocess.run([str(executable), str(path / "settings.cfg")],
                            capture_output=True, text=True, timeout=10)
    assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
    print(result.stdout, end="")

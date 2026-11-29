#!/usr/bin/env python3
"""Exercise real Activity overrides against SDL2's joined finish callback."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "pc/android/app/src/main/java/org/bugstar/app/BugstarActivity.java").read_text()


def method(marker):
    # With no override, the fixture inherits the real baseline SDL behavior.
    if marker not in source:
        return ""
    start = source.index(marker)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


field = re.search(r"private volatile boolean configurationTeardown;", source)
prefix = r"""
class Intent {
    private final String action;
    Intent(String action) { this.action = action; }
    String getAction() { return action; }
}
class ApplicationInfo {
    static final int FLAG_DEBUGGABLE = 2;
    int flags;
}
class Log { static int i(String tag, String message) { return 0; } }
class SDLActivity {
    boolean changing;
    boolean lostJoin;
    volatile boolean nativeEnded;
    int finishes, destroys, recreates, intents;
    protected static Thread mSDLThread;
    private final java.util.concurrent.CountDownLatch quit = new java.util.concurrent.CountDownLatch(1);
    final ApplicationInfo app = new ApplicationInfo();
    boolean isChangingConfigurations() { return changing; }
    ApplicationInfo getApplicationInfo() { return app; }
    public void finish() { finishes++; }
    public void recreate() { recreates++; }
    protected void onNewIntent(Intent intent) { intents++; }
    void startNative(boolean clearBeforeJoin) {
        lostJoin = clearBeforeJoin;
        mSDLThread = new Thread(() -> {
            try { quit.await(); if (lostJoin) Thread.sleep(30); }
            catch (InterruptedException e) { throw new AssertionError(e); }
            finish();nativeEnded = true;
        });
        mSDLThread.start();
    }
    protected void onDestroy() {
        // SDL2 sends quit and reads its mutable static again for join. Model
        // both a successful join and that reference being cleared too early.
        Thread nativeMain = mSDLThread;
        quit.countDown();
        if (!lostJoin) {
            try { nativeMain.join(); } catch (InterruptedException e) { throw new AssertionError(e); }
        }
        mSDLThread = null;
        destroys++;
    }
}
public class ActivityRuntime extends SDLActivity {
"""
cases = r"""
    private static void check(boolean value, String message) {
        if (!value) throw new AssertionError(message);
    }
    public static void main(String[] args) {
        ActivityRuntime replacement = new ActivityRuntime();
        replacement.changing = true;
        replacement.startNative(false);
        replacement.onDestroy();
        check(replacement.finishes == 0 && replacement.destroys == 1,
              "configuration teardown finished the replacement Activity");
        ActivityRuntime race = new ActivityRuntime();
        race.changing = true;
        race.startNative(true);
        race.onDestroy();
        check(race.nativeEnded && race.finishes == 0 && race.destroys == 1,
              "teardown returned while the old SDL callback could target a new Activity");
        ActivityRuntime quit = new ActivityRuntime();
        quit.startNative(false);
        quit.onDestroy();
        check(quit.finishes == 1 && quit.destroys == 1, "normal shutdown must finish");
        ActivityRuntime returned = new ActivityRuntime();
        returned.finish();
        check(returned.finishes == 1, "normal native return must finish");
        Intent request = new Intent("org.bugstar.app.RECREATE_FOR_TEST");
        ActivityRuntime release = new ActivityRuntime();
        release.onNewIntent(request);
        check(release.recreates == 0 && release.intents == 1, "release accepted debug recreation");
        ActivityRuntime debug = new ActivityRuntime();
        debug.app.flags = ApplicationInfo.FLAG_DEBUGGABLE;
        debug.onNewIntent(new Intent("android.intent.action.MAIN"));
        debug.onNewIntent(null);
        check(debug.recreates == 0 && debug.intents == 2, "ordinary intent recreated Activity");
        debug.onNewIntent(request);
        debug.onNewIntent(request);
        check(debug.recreates == 2 && debug.intents == 4, "debug request did not call real recreate API");
        System.out.println("Android Activity: joined finish preserves configuration replacement; normal quit/return finish; recreation request is debug-only PASS");
    }
}
"""
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    java = prefix + (field.group() if field else "") + "\n" + "\n".join([
        method("public void finish()"),
        method("protected void onDestroy()"),
        method("protected void onNewIntent(Intent intent)"),
    ]) + cases
    (path / "ActivityRuntime.java").write_text(java)
    subprocess.run(["javac", "ActivityRuntime.java"], cwd=path, check=True)
    subprocess.run(["java", "ActivityRuntime"], cwd=path, check=True, timeout=10)

# Exercise the actual smoke-navigation loop at its adb/log boundary. An input
# dropped during replacement must use the new geometry, while an unchanged
# instance with stale action logs must fail instead of being blindly retried.
smoke = (root / "tests/android_emulator_smoke.sh").read_text()


def shell_function(name):
    start = smoke.index(name + "() {\n")
    end = smoke.index("\n}\n", start) + 3
    return smoke[start:end]


shell_fixture = r"""
scenario=$1
printf 1 > instance
: > taps; : > reopens; : > ui
sleep() { :; }
wait_log() { printf 'first rendered game frame instance=%s\n' "$(cat instance)"; }
current_log() { cat ui; }
open_main_menu() {
    [[ $1 == 0 ]]
    printf '%s\n' "$(cat instance)" >> reopens
    printf 'touch menu page=0 w=360 h=640 header=40 row=50 instance=%s\n' "$(cat instance)"
}
tap_drawable() {
    local id
    id=$(cat instance)
    printf '%s %s %s %s %s\n' "$id" "$1" "$2" "$3" "$4" >> taps
    if [[ $scenario == replacement && $id == 1 ]]; then
        printf 2 > instance
        return
    fi
    if [[ $scenario == stale ]]; then id=0; fi
    printf 'touch menu action page=0 hit=1 instance=%s\ntouch menu page=1 instance=%s\n' "$id" "$id" > ui
}
navigate_video 'touch menu page=0 w=320 h=568 header=28 row=40 instance=1'
"""
script = "set -euo pipefail\n" + shell_function("field") + "\n" + shell_function("navigate_video") + shell_fixture
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    for scenario in ("ordinary", "replacement", "stale"):
        result = subprocess.run(["bash", "-c", script, "smoke-fixture", scenario],
                                cwd=path, capture_output=True, text=True, timeout=10)
        taps = (path / "taps").read_text().splitlines()
        reopens = (path / "reopens").read_text().splitlines()
        if scenario == "stale":
            assert result.returncode != 0 and not reopens and len(taps) == 1, result
        elif scenario == "replacement":
            assert result.returncode == 0, result.stderr
            assert reopens == ["2"] and taps == ["1 160 88 320 568", "2 180 115 360 640"]
            assert "hit=1 instance=2" in result.stdout and "page=1 instance=2" in result.stdout
        else:
            assert result.returncode == 0 and not reopens and taps == ["1 160 88 320 568"], result
    print("Android smoke: genuine action/page acknowledgement, changed-instance geometry retry and stale-log rejection PASS")

# Use the production PID/instance log filters and tutorial handshake. Model
# Android dropping a tap, or accepting it just before replacing the Activity.
tutorial_fixture = r"""
scenario=$1
printf 2000 > pid;printf 1 > instance;printf 1 > active
: > taps;: > help_reads;: > reveals;: > forbidden
cat > logs <<'EOF'
I/BUGSTAR_BOOT( 2000): first rendered game frame instance=1
I/BUGSTAR_PAD( 2000): mode w=320 h=568 x=115 y=521 epoch=7 instance=1
I/BUGSTAR_UI( 2000): touch menu page=7 w=320 h=568 footer=36 instance=1
I/BUGSTAR_UI( 2000): touch menu action page=7 hit=-3 instance=1
EOF
sleep() { :; }
app_pid() { cat pid; }
adb() {
    if [[ $1 == logcat ]];then cat logs;else printf '%s\n' "$*" >> forbidden;return 98;fi
}
foreground() { [[ $(cat active) == 1 ]]; }
reveal_pad() { cat instance >> reveals; }
wait_log() {
    if [[ $1 == BUGSTAR_UI ]];then printf '%s\n' "$*" >> help_reads;fi
    wait_log_impl "$@"
}
replace_activity() {
    local next=$1 help=$2
    printf '%s' "$next" > instance
    printf 'I/BUGSTAR_BOOT( 2000): first rendered game frame instance=%s\n' "$next" >> logs
    if [[ $scenario != wrong_pad_instance ]];then
        printf 'I/BUGSTAR_PAD( 2000): mode w=360 h=640 x=130 y=580 epoch=%s instance=%s\n' "$((7+next))" "$next" >> logs
    fi
    if ((help));then
        printf 'I/BUGSTAR_UI( 2000): touch menu page=7 w=360 h=640 footer=40 instance=%s\n' "$next" >> logs
    fi
}
tap_drawable() {
    local id
    id=$(cat instance)
    printf '%s %s %s %s %s\n' "$id" "$1" "$2" "$3" "$4" >> taps
    case "$scenario:$id" in
        replacement:1) replace_activity 2 1;return;;
        missing_help:1) replace_activity 2 0;return;;
        changing:*) replace_activity "$((id+1))" 1;return;;
        stale:*) return;;
        lost_process:*) printf 3000 > pid;return;;
        wrong_instance:*)
            printf 'I/BUGSTAR_UI( 2000): touch menu action page=7 hit=-3 instance=2\n' >> logs
            printf 'I/BUGSTAR_UI( 3000): touch menu action page=7 hit=-3 instance=1\n' >> logs
            return;;
    esac
    printf 'I/BUGSTAR_UI( 2000): touch menu action page=7 hit=-3 instance=%s\n' "$id" >> logs
    if [[ $scenario == acknowledged_replacement || $scenario == wrong_pad_instance ]];then
        replace_activity 2 0
        if [[ $scenario == wrong_pad_instance ]];then
            printf 'I/BUGSTAR_PAD( 2000): mode w=320 h=568 x=115 y=521 epoch=99 instance=1\n' >> logs
        fi
        return
    fi
    if [[ $scenario != stale_pad ]];then
        printf 'I/BUGSTAR_PAD( 2000): mode w=320 h=568 x=115 y=521 epoch=%s instance=%s\n' "$((8+id))" "$id" >> logs
    fi
    if [[ $scenario == background ]];then printf 0 > active;fi
}
epoch=$(dismiss_tutorial 'touch menu page=7 w=320 h=568 footer=36 instance=1')
printf 'before_play_epoch=%s\n' "$epoch"
"""
tutorial_script = "set -euo pipefail\n" + "\n".join([
    shell_function("field"), shell_function("current_log"), shell_function("instance_log"),
    shell_function("wait_log").replace("wait_log()", "wait_log_impl()", 1),
    shell_function("fresh_pad_after"), shell_function("dismiss_tutorial"),
]) + tutorial_fixture
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    for scenario in ("ordinary", "replacement", "acknowledged_replacement", "stale",
                     "wrong_instance", "missing_help", "lost_process", "stale_pad",
                     "wrong_pad_instance", "background", "changing"):
        result = subprocess.run(["bash", "-c", tutorial_script, "tutorial-fixture", scenario],
                                cwd=path, capture_output=True, text=True, timeout=20)
        taps = (path / "taps").read_text().splitlines()
        help_reads = (path / "help_reads").read_text().splitlines()
        assert not (path / "forbidden").read_text(), "navigation tried to rescue/relaunch the Activity"
        if scenario == "replacement":
            assert result.returncode == 0, result.stderr
            assert taps == ["1 160 550 320 568", "2 180 620 360 640"] and len(help_reads) == 1
            assert "before_play_epoch=9" in result.stdout
            assert "hit=-3 instance=2" in result.stderr and "epoch=10 instance=2" in result.stderr
        elif scenario == "acknowledged_replacement":
            assert result.returncode == 0 and not help_reads and len(taps) == 1, result.stderr
            assert "before_play_epoch=7" in result.stdout
            assert "hit=-3 instance=1" in result.stderr and "epoch=9 instance=2" in result.stderr
        elif scenario == "ordinary":
            assert result.returncode == 0 and not help_reads and taps == ["1 160 550 320 568"], result.stderr
            assert "before_play_epoch=7" in result.stdout and "epoch=9 instance=1" in result.stderr
        else:
            assert result.returncode != 0, (scenario, result)
            assert len(taps) == (4 if scenario == "changing" else 1), (scenario, taps)
            if scenario not in ("missing_help", "changing"):
                assert not help_reads, (scenario, help_reads)
    print("Android tutorial smoke: dropped/acknowledged replacement, new geometry, fresh live pad, stale evidence and no-rescue rejection PASS")

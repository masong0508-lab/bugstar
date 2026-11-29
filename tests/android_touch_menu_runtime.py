#!/usr/bin/env python3
"""Run production touch-menu hit testing and pad visibility on PC and Android."""
from pathlib import Path
import subprocess,tempfile
s=(Path(__file__).resolve().parents[1]/"pc/platform/pc_sdl.c").read_text()
a=s.index("typedef struct { int gs, margin, header, footer, row, rows; } TouchMenuGeo;")
b=s.index("static void menu_key(",a)
assert "if(g_touch){ touch_menu_draw(); return; }" in s
assert "if(fr<0||e->type!=SDL_FINGERDOWN)" in s
assert "touch_menu_input((int)(e->tfinger.x*dw_)" in s
def func(mark):
    start=s.index(mark); end=s.index("{",start)+1; depth=1
    while depth:
        depth+=(s[end]=="{")-(s[end]=="}");end+=1
    return s[start:end]
cases=r"""
#include <assert.h>
#include <stdio.h>
int main(void){
  int sz[][2]={{160,100},{240,160},{320,240},{240,320},{320,568},{360,640},{720,1600},{1080,2400},{2400,1080},{1200,1201},{3840,2160}};
  unsigned checks=0;
  for(unsigned i=0;i<sizeof sz/sizeof sz[0];i++)for(int z=0;z<3;z++){
    int w=sz[i][0],h=sz[i][1];TouchMenuGeo g=touch_menu_geometry(w,h,z);
    assert(g.gs>=1&&g.rows>=1&&g.row>0);
    assert(g.header+g.rows*g.row+g.footer<=h);
    for(int total=1;total<=24;total++)for(int first=0;first<total;first+=g.rows){
      assert(touch_menu_hit(g,w,h,first,total,w/2,h-1)==TM_BACK);
      assert(touch_menu_hit(g,w,h,first,total,0,h-1)==TM_PREV);
      assert(touch_menu_hit(g,w,h,first,total,w-1,h-1)==TM_NEXT);
      assert(touch_menu_hit(g,w,h,first,total,w/2,0)==TM_NONE);
      for(int j=0;j<g.rows;j++){
        int y=g.header+j*g.row+g.row/2;
        int want=first+j<total?first+j:TM_NONE;
        assert(touch_menu_hit(g,w,h,first,total,w/2,y)==want);
        checks++;
      }
    }
  }
  printf("Touch menu: %u row-hit checks, 33 display/text profiles PASS\n",checks);
}
"""
draw_prefix=r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static int ted_on,menu_open,g_touch=1,g_thide,g_bg,g_paused_focus;
static unsigned samples,draws;
static uint32_t tg_state(uint16_t *d){samples++;*d=0x50;return 0x124;}
static void tl_draw(uint32_t el,uint16_t d,int sel,int edit){
    assert(el==0x124&&d==0x50&&sel==-1&&edit==0);draws++;
}
#ifdef PC_ANDROID
enum { TC_SEL,TC_MENU,TC_N,ANDROID_LOG_INFO=4 };
typedef struct {int cx,cy,r;} TGeo;
static TGeo geometry[TC_N]={{60,100,10},{140,20,10}};
static int dw_=240,dh_=160,g_t6,pad_report_visible;
static unsigned pad_report_epoch,reports,android_instance=1;
static void tl_geo(TGeo *g){memcpy(g,geometry,sizeof geometry);}
static int __android_log_print(int level,const char *tag,const char *fmt,...){
    char line[160];int w,h,x,y;unsigned epoch;
    va_list ap;va_start(ap,fmt);vsnprintf(line,sizeof line,fmt,ap);va_end(ap);
    assert(level==ANDROID_LOG_INFO&&!strcmp(tag,"BUGSTAR_PAD"));
    assert(sscanf(line,"mode w=%d h=%d x=%d y=%d epoch=%u",&w,&h,&x,&y,&epoch)==5);
    assert(w==dw_&&h==dh_&&x==geometry[g_t6?TC_SEL:TC_MENU].cx);
    assert(y==geometry[g_t6?TC_SEL:TC_MENU].cy&&epoch==reports+1);
    reports++;return 0;
}
#endif
"""
draw_cases=r"""
static void flags(unsigned mask){
    ted_on=!!(mask&1);menu_open=!!(mask&2);g_touch=!(mask&4);
    g_thide=!!(mask&8);g_bg=!!(mask&16);g_paused_focus=!!(mask&32);
}
int main(void){
    for(unsigned mask=0;mask<64;mask++){
        flags(0);touch_draw();
        unsigned before=draws;
#ifdef PC_ANDROID
        unsigned logged=reports;assert(pad_report_visible);
#endif
        flags(mask);touch_draw();
        assert(draws==before+(mask==0)&&samples==draws);
#ifdef PC_ANDROID
        assert(reports==logged&&pad_report_visible==(mask==0));
#endif
        flags(0);touch_draw();
        assert(draws==before+(mask==0)+1&&samples==draws);
#ifdef PC_ANDROID
        assert(pad_report_visible&&reports==logged+(mask!=0));
#endif
    }
#ifdef PC_ANDROID
    unsigned logged=reports;
    touch_draw();assert(reports==logged); /* same visible geometry: no spam */
    dw_++;touch_draw();assert(reports==++logged);
    dh_++;touch_draw();assert(reports==++logged);
    geometry[TC_MENU].cx++;touch_draw();assert(reports==++logged);
    geometry[TC_MENU].cy++;touch_draw();assert(reports==++logged);
    g_t6=1;touch_draw();assert(reports==++logged); /* MODE replaces MENU */
    touch_draw();assert(reports==logged);
    puts("Android pad: 64 visibility states, resume, resize and both pad layouts PASS");
#else
    puts("PC pad: 64 visibility states and input/draw forwarding PASS");
#endif
}
"""
with tempfile.TemporaryDirectory() as td:
    c=Path(td)/"menu.c"; exe=Path(td)/"menu"
    c.write_text(s[a:b]+cases)
    subprocess.run(["cc","-std=c11","-O1","-fsanitize=undefined","-fno-sanitize-recover=all",str(c),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
    c=Path(td)/"draw.c"
    c.write_text(draw_prefix+func("static int tg_on(void){")+"\n"+
                 func("static void touch_draw(void){")+draw_cases)
    for defines in ([],["-DPC_ANDROID"]):
        subprocess.run(["cc","-std=c11","-O1","-Wall","-Wextra","-Werror",
                        "-fsanitize=undefined","-fno-sanitize-recover=all",
                        *defines,str(c),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)

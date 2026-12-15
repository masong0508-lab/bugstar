// pc_sdl.c: the window front end of BUGSTAR PC (SDL2). Everything the player sees and touches comes through here:
//   window (resizable, fullscreen, high-DPI, vsync, icon), the picture at the window's real size, keyboard and gamepad (rebindable),
//   sound (the GBA sound chip synth in pc_psg.c -> SDL audio), the per-OS save folder, an options screen, screenshots, rumble.
// The game itself (the C code from the GBA) does not know any of this. It still thinks it is a GBA; pc_hw.c calls plat_frame() once per game frame (60 a second).
#define _GNU_SOURCE
#include <SDL.h>
#ifdef PC_ANDROID
#include <android/log.h>
#include <unistd.h>
#include <jni.h>
#include <errno.h>
#include <SDL_system.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "pc_plat.h"
#include "pc_net.h"
extern int pc_mouse_x, pc_mouse_y, pc_mouse_b, pc_mouse_wheel;
extern void sg_cache_set_cap_mb(int mb);
extern void sg_cache_trim(void);      // pc_sprgen.c: give the sprite cache back (Android low memory)

extern int pc_vid3d, pc_ships_mode, pc_armada_n, pc_quality; extern int pc_q_auto(void), pc_q_cur(void);
int pc_motor(void);                 // pc_hw.c: is the (cartridge) rumble motor on right now
int pc_script_keys(uint16_t *k);    // pc_hw.c: keys from a --script file, if one was given (for tests)
long pc_frames(void);

#define NB 10
static const char *bname[NB]={"A","B","SELECT","START","RIGHT","LEFT","UP","DOWN","R","L"};
// ------------------------------------------------------------------------------------------------ settings
typedef struct {
    int ships, armada, textsize, contrast, mouse, video3d, quality, fullscreen, scale_mode, vsync, show_fps, volume, mute, pause_unfocus, rumble, deadzone, max_mp;
    int kb[NB][2]; int pad[NB]; int win_w, win_h;
    int mobile_mode, pad_style; // AUTO / BATTERY / FULL and AUTO / SIMPLE / DETAILED
} Cfg;
enum { SM_CRISP, SM_SMOOTH, SM_COUNT };
static Cfg C;
static char g_pref[1024], g_cfgpath[1100], g_savepath[1100], g_shotdir[1100];
static int g_a38;      // patch 38: set when the settings file already carries the Android marker
// the touch pad (Mega Drive style): layout data (landscape [0] and portrait [1] each keep their own), saved in settings.ini as gl0_*/gl1_* and the touch lines
enum { TC_DPAD, TC_A, TC_B, TC_L, TC_R, TC_SEL, TC_STA, TC_MENU, TC_C, TC_X, TC_Y, TC_Z, TC_N };
typedef struct { int set, x, y, s; } TPos;      // set: the player moved it; x,y: centre in 1/1000 of the window width/height; s: size in percent (0 = 100)
static TPos g_tl[2][TC_N]; static int g_talpha=80, g_t6=1, g_thaptic=1, g_tsnap;      // opacity in percent; 1 = the 6 button pad (0 = 3 button); haptics on
#ifdef PC_ANDROID
static unsigned pad_report_epoch;
static int pad_report_visible;
static unsigned android_instance;
static int boot_logged,menu_render_logged;
#endif
static int g_touch, g_thide;      // g_touch: the pad exists (1 Android, 2 PC preview with --touch); g_thide: a keyboard or gamepad was used, the pad is hidden until the next touch
static const char *const tl_key[TC_N]={"dpad","a","b","l","r","sel","sta","menu","c","x","y","z"};
static void tl_save(FILE *f){
    if(!g_touch) return;
    fprintf(f,"talpha=%d\nt6=%d\nthaptic=%d\ntsnap=%d\n",g_talpha,g_t6,g_thaptic,g_tsnap);
    for(int o=0;o<2;o++) for(int i=0;i<TC_N;i++){ TPos *p=&g_tl[o][i]; if(p->set||p->s) fprintf(f,"gl%d_%s=%d,%d,%d\n",o,tl_key[i],p->set?p->x:-1,p->set?p->y:-1,p->s?p->s:100); }
}
static int tl_parse(const char *k, const char *v){
    if(!strcmp(k,"talpha")){ int a=atoi(v); g_talpha=a<5?5:a>100?100:a; return 1; }
    if(!strcmp(k,"t6")){ g_t6=atoi(v)?1:0; return 1; }
    if(!strcmp(k,"tsnap")){ g_tsnap=atoi(v)?1:0; return 1; }
    if(!strcmp(k,"thaptic")){ g_thaptic=atoi(v)?1:0; return 1; }
    if(k[0]=='g'&&k[1]=='l'&&(k[2]=='0'||k[2]=='1')&&k[3]=='_'){ int o=k[2]-'0';
        for(int i=0;i<TC_N;i++) if(!strcmp(k+4,tl_key[i])){ int x,y,s; if(sscanf(v,"%d,%d,%d",&x,&y,&s)==3){ TPos *p=&g_tl[o][i]; p->set=(x>=0&&y>=0); p->x=x<0?0:x>1000?1000:x; p->y=y<0?0:y>1000?1000:y; p->s=s<30?30:s>300?300:s; } return 1; } }
    return 0;
}
static void cfg_defaults(void){
    memset(&C,0,sizeof C);
    C.mouse=1; C.ships=1; C.armada=1; C.quality=0; C.fullscreen=0; C.scale_mode=SM_CRISP; C.vsync=1; C.show_fps=0; C.volume=80; C.mute=0; C.pause_unfocus=1; C.rumble=1; C.deadzone=30; C.max_mp=0;
    C.win_w=960; C.win_h=640;
#ifdef PC_ANDROID
    C.video3d=2;      // patch 38: phones start on CLASSIC (GBA) 3D views; the native renderer is too heavy for them
#endif
    static const int kb[NB][2]={{SDL_SCANCODE_X,SDL_SCANCODE_SPACE},{SDL_SCANCODE_Z,SDL_SCANCODE_K},{SDL_SCANCODE_BACKSPACE,SDL_SCANCODE_TAB},{SDL_SCANCODE_RETURN,SDL_SCANCODE_KP_ENTER},
        {SDL_SCANCODE_RIGHT,SDL_SCANCODE_D},{SDL_SCANCODE_LEFT,SDL_SCANCODE_A},{SDL_SCANCODE_UP,SDL_SCANCODE_W},{SDL_SCANCODE_DOWN,SDL_SCANCODE_S},
        {SDL_SCANCODE_E,SDL_SCANCODE_PAGEDOWN},{SDL_SCANCODE_Q,SDL_SCANCODE_PAGEUP}};
    memcpy(C.kb,kb,sizeof kb);
    static const int pad[NB]={SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START,
        SDL_CONTROLLER_BUTTON_DPAD_RIGHT,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
        SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_LEFTSHOULDER};
    memcpy(C.pad,pad,sizeof pad);
}
#ifdef PC_ANDROID
static int cfg_finish(FILE *f,const char *tmp,const char *dest){
    int ok=!ferror(f)&&fflush(f)==0;
    if(ok&&fsync(fileno(f))!=0)ok=0;
    if(fclose(f)!=0)ok=0;
    if(ok&&rename(tmp,dest)==0)return 1;
    remove(tmp);return 0;
}
#endif
static void cfg_save(void){
#ifdef PC_ANDROID
    char tmp[1200];int n=snprintf(tmp,sizeof tmp,"%s.tmp",g_cfgpath);
    if(n<0||(size_t)n>=sizeof tmp)return;
    FILE *f=fopen(tmp,"w");if(!f)return;
#else
    FILE *f=fopen(g_cfgpath,"w"); if(!f) return;
#endif
    fprintf(f,"# BUGSTAR PC settings (edit in the game: press Esc). scale_mode: 0 crisp, 1 smooth\n");
    tl_save(f);
    fprintf(f,"mobile_mode=%d\npad_style=%d\n",C.mobile_mode,C.pad_style);
#ifdef PC_ANDROID
    fprintf(f,"android38=1\n");      // patch 38
#endif
    fprintf(f,"ships=%d\narmada=%d\ntextsize=%d\ncontrast=%d\nmouse=%d\nvideo3d=%d\nquality=%d\nfullscreen=%d\nscale_mode=%d\nvsync=%d\nshow_fps=%d\nvolume=%d\nmute=%d\npause_unfocus=%d\nrumble=%d\ndeadzone=%d\nmax_mp=%d\nwin_w=%d\nwin_h=%d\n",
        C.ships,C.armada,C.textsize,C.contrast,C.mouse,C.video3d,C.quality,C.fullscreen,C.scale_mode,C.vsync,C.show_fps,C.volume,C.mute,C.pause_unfocus,C.rumble,C.deadzone,C.max_mp,C.win_w,C.win_h);
    for(int i=0;i<NB;i++){ fprintf(f,"key_%s=%s,%s\n",bname[i],C.kb[i][0]?SDL_GetScancodeName(C.kb[i][0]):"",C.kb[i][1]?SDL_GetScancodeName(C.kb[i][1]):"");
        fprintf(f,"pad_%s=%s\n",bname[i],SDL_GameControllerGetStringForButton(C.pad[i])?SDL_GameControllerGetStringForButton(C.pad[i]):""); }
#ifdef PC_ANDROID
    if(!cfg_finish(f,tmp,g_cfgpath))fprintf(stderr,"settings write failed; prior settings retained\n");
#else
    fclose(f);
#endif
}
static void cfg_load(void){
    FILE *f=fopen(g_cfgpath,"r"); if(!f) return; char ln[256];
    while(fgets(ln,sizeof ln,f)){
        char *e=strchr(ln,'='); if(!e||ln[0]=='#') continue; *e++=0; size_t n=strlen(e); while(n&&(e[n-1]=='\n'||e[n-1]=='\r')) e[--n]=0;
        if(!strcmp(ln,"android38")){ g_a38=1; continue; }      // patch 38
        if(tl_parse(ln,e)) continue;
        int v=atoi(e);
        #define I(nm,fld,lo,hi) if(!strcmp(ln,nm)){ C.fld = v<lo?lo:v>hi?hi:v; continue; }
        I("ships",ships,0,2) I("armada",armada,0,3) I("textsize",textsize,0,2) I("contrast",contrast,0,1) I("mouse",mouse,0,1) I("video3d",video3d,0,3) I("quality",quality,0,3) I("fullscreen",fullscreen,0,1) I("scale_mode",scale_mode,0,SM_COUNT-1) I("vsync",vsync,0,1) I("show_fps",show_fps,0,1) I("volume",volume,0,100) I("mute",mute,0,1)
        I("mobile_mode",mobile_mode,0,2) I("pad_style",pad_style,0,2)
        I("pause_unfocus",pause_unfocus,0,1) I("rumble",rumble,0,1) I("deadzone",deadzone,5,80) I("max_mp",max_mp,0,40) I("win_w",win_w,240,16384) I("win_h",win_h,160,16384)
        if(!strncmp(ln,"key_",4)){ for(int i=0;i<NB;i++) if(!strcmp(ln+4,bname[i])){ char *c=strchr(e,','); char a[64]="",b[64]=""; if(c){ *c=0; snprintf(b,sizeof b,"%s",c+1); } snprintf(a,sizeof a,"%s",e);
                C.kb[i][0]=a[0]?SDL_GetScancodeFromName(a):0; C.kb[i][1]=b[0]?SDL_GetScancodeFromName(b):0; } }
        if(!strncmp(ln,"pad_",4)){ for(int i=0;i<NB;i++) if(!strcmp(ln+4,bname[i])){ int b=SDL_GameControllerGetButtonFromString(e); if(b!=SDL_CONTROLLER_BUTTON_INVALID) C.pad[i]=b; } }
    }
    fclose(f);
#ifdef PC_ANDROID
    if(!g_a38) C.video3d=2;      // patch 38: once, for a settings file saved before this patch: back to CLASSIC (you can switch it again in VIDEO > 3D VIEWS)
#endif
}
// ------------------------------------------------------------------------------------------------ state
static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex, *fonttex;
static int tex_w, tex_h, tex_linear; static uint32_t *pix; static size_t pix_cap;
static int shot_pending;
static int menu_open, menu_page, menu_sel, menu_wait;      // menu_wait: 1 = waiting for a key to bind, 2 = for a pad button
static int menu_slot;                                      // which key slot (0/1) a bind goes into
static uint64_t t_freq; static double fps_show,tick_show; static int fps_n,present_n; static uint64_t fps_t0;      // (pacing state: see 'the frame' below)
static char toast[80]; static uint64_t toast_until;
static SDL_GameController *pad; static int pad_rumble_ok;
static SDL_AudioDeviceID adev; static const char *g_autoshot_path; static long g_autoshot_frame=-1; static int g_headless_audio;
static int g_no_audio; static int dw_, dh_;                // drawable size in real pixels
static long g_stop_after=-1; static const char *g_wav_path; static FILE *g_wav; static long g_wav_n;
static int g_paused_focus, g_fast;
static volatile int g_bg, g_app_save, g_app_resume, g_pace_reset;      // app in the background / save wanted / back in the foreground / start a fresh clock

static int g_first_run, g_size_arg, g_help_first, g_quiet;
static int platform_ready;
static long saved_at;
static void say_toast_ms(const char *s,int ms){ snprintf(toast,sizeof toast,"%s",s); toast_until=SDL_GetTicks64()+ms; }
static void say_toast(const char *s){ say_toast_ms(s,2000); }

// ------------------------------------------------------------------------------------------------ PNG (stored, no compression library needed)
static uint32_t crc_t[256]; static void crc_init(void){ for(uint32_t n=0;n<256;n++){ uint32_t c=n; for(int k=0;k<8;k++) c=c&1?0xEDB88320u^(c>>1):c>>1; crc_t[n]=c; } }
static uint32_t crc_upd(uint32_t c,const uint8_t*b,size_t n){ for(size_t i=0;i<n;i++) c=crc_t[(c^b[i])&255]^(c>>8); return c; }
static void be32(uint8_t*p,uint32_t v){ p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v; }
static void chunk(FILE*f,const char*t,const uint8_t*d,uint32_t n){ uint8_t h[8]; be32(h,n); memcpy(h+4,t,4); fwrite(h,1,8,f);
    uint32_t c=crc_upd(0xFFFFFFFFu,(uint8_t*)t,4); if(n){ fwrite(d,1,n,f); c=crc_upd(c,d,n); } uint8_t e[4]; be32(e,~c); fwrite(e,1,4,f); }
static int png_write(const char *path, const uint32_t *px, int w, int h, int alpha);
int plat_write_png(const char *path, const uint32_t *xrgb, int w, int h){ return png_write(path,xrgb,w,h,0); }
int plat_write_png_rgba(const char *path, const uint32_t *argb, int w, int h){ return png_write(path,argb,w,h,1); }
// Bounded-memory PNG encoder. A single zlib stream spans multiple IDAT
// chunks. Stored DEFLATE blocks need only 32 KiB, regardless of screen size.
static int png_write(const char *path, const uint32_t *xrgb, int w, int h, int alpha){
    if(!path||!xrgb||w<=0||h<=0)return 0;
    if((size_t)w>SIZE_MAX/sizeof(*xrgb)/(size_t)h)return 0;
    int bpp=alpha?4:3;
    if((size_t)w>(SIZE_MAX-1)/(size_t)bpp)return 0;
    size_t rowb=(size_t)w*bpp+1;
    if((size_t)h>SIZE_MAX/rowb)return 0;
    size_t left=rowb*(size_t)h;
    if(!crc_t[1])crc_init();
    FILE *f=fopen(path,"wb");if(!f)return 0;
    static const uint8_t sig[8]={137,80,78,71,13,10,26,10};
    fwrite(sig,1,8,f);
    uint8_t ih[13];be32(ih,w);be32(ih+4,h);ih[8]=8;ih[9]=alpha?6:2;ih[10]=ih[11]=ih[12]=0;
    chunk(f,"IHDR",ih,13);
    const uint8_t zh[2]={0x78,0x01};chunk(f,"IDAT",zh,2);
    uint8_t block[32768+5];uint32_t a=1,b=0;
    size_t col=0,at=0;int channel=0;
    static const unsigned shift[4]={16,8,0,24};
    while(left&&!ferror(f)){
        unsigned n=left>32768?32768:(unsigned)left;
        block[0]=n==left;block[1]=(uint8_t)n;block[2]=(uint8_t)(n>>8);
        unsigned inv=n^65535u;block[3]=(uint8_t)inv;block[4]=(uint8_t)(inv>>8);
        for(unsigned i=0;i<n;i++){
            uint8_t v=0;
            if(col){v=(uint8_t)(xrgb[at]>>shift[channel]);
                if(++channel==bpp){channel=0;at++;}
            }
            if(++col==rowb)col=0;
            block[5+i]=v;
            a+=v;if(a>=65521)a-=65521;
            b+=a;if(b>=65521)b-=65521;
        }
        chunk(f,"IDAT",block,n+5);left-=n;
    }
    uint8_t adler[4];be32(adler,(b<<16)|a);
    if(!left&&!ferror(f)){chunk(f,"IDAT",adler,4);chunk(f,"IEND",0,0);}
    int ok=!left&&!ferror(f)&&fflush(f)==0;
    if(fclose(f)!=0)ok=0;
    return ok;
}

#ifdef PC_ANDROID
// Export format: 8-byte identifier, big-endian CRC32, exact 32 KiB SRAM.
// The picker never writes the live save. Apply a verified staged export
// before the game's normal SRAM initialization on the next fresh process.
#define TRANSFER_SIZE 32768
static int transfer_decode(FILE *f,uint8_t *out){
    const uint8_t magic[8]={'B','G','S','T','A','R','1','\n'};
    uint8_t head[12];
    if(fread(head,1,sizeof head,f)!=sizeof head||memcmp(head,magic,8))return 0;
    if(fread(out,1,TRANSFER_SIZE,f)!=TRANSFER_SIZE||fgetc(f)!=EOF||ferror(f))return 0;
    uint32_t want=((uint32_t)head[8]<<24)|((uint32_t)head[9]<<16)|((uint32_t)head[10]<<8)|head[11];
    if(!crc_t[1])crc_init();
    return (crc_upd(0xffffffffu,out,TRANSFER_SIZE)^0xffffffffu)==want;
}
static int transfer_finish(FILE *f,const char *tmp,const char *dest,int ok){
    if(ferror(f)||fflush(f)!=0)ok=0;
    if(ok&&fsync(fileno(f))!=0)ok=0;
    if(fclose(f)!=0)ok=0;
    if(ok&&rename(tmp,dest)==0)return 1;
    remove(tmp);return 0;
}
static int transfer_backup(const char *save,const char *tmp,const char *backup){
    FILE *in=fopen(save,"rb");
    if(!in)return errno==ENOENT;
    FILE *out=fopen(tmp,"wb");if(!out){fclose(in);return 0;}
    uint8_t buf[4096];size_t n;int ok=1;
    while((n=fread(buf,1,sizeof buf,in))!=0)if(fwrite(buf,1,n,out)!=n){ok=0;break;}
    if(ferror(in))ok=0;
    fclose(in);
    return transfer_finish(out,tmp,backup,ok);
}
static int transfer_apply(const char *save){
    char stage[1200],used[1200],candidate[1200],bak[1200],btmp[1200];
    if(strlen(save)>sizeof stage-32)return -1;
    snprintf(stage,sizeof stage,"%s.restore",save);
    snprintf(used,sizeof used,"%s.restore.used",save);
    snprintf(candidate,sizeof candidate,"%s.restore.new",save);
    snprintf(bak,sizeof bak,"%s.before-import",save);
    snprintf(btmp,sizeof btmp,"%s.before-import.tmp",save);
    FILE *f=fopen(stage,"rb");if(!f)return errno==ENOENT?0:-1;
    uint8_t *raw=malloc(TRANSFER_SIZE);
    int ok=raw&&transfer_decode(f,raw);fclose(f);
    if(!ok){free(raw);return -1;}
    // Keep the complete previous file, including unusual legacy sizes.
    if(!transfer_backup(save,btmp,bak)){free(raw);return -1;}
    f=fopen(candidate,"wb");if(!f){free(raw);return -1;}
    ok=fwrite(raw,1,TRANSFER_SIZE,f)==TRANSFER_SIZE;free(raw);
    if(!ok||ferror(f)||fflush(f)!=0||fsync(fileno(f))!=0)ok=0;
    if(fclose(f)!=0)ok=0;
    if(!ok){remove(candidate);return -1;}
    // Consume the pending marker BEFORE replacing the live save. A crash
    // during this small interval leaves the original and staged copy intact,
    // never repeatedly overwrites new progress on every launch.
    if(rename(stage,used)!=0){remove(candidate);return -1;}
    if(rename(candidate,save)!=0){remove(candidate);rename(used,stage);return -1;}
    remove(used);
    return 1;
}
// Recovery files may be larger than raw cartridge SRAM (legacy padding).
// Read exactly the cartridge region and never modify the recovery copy.
static int transfer_recovery_read(const char *save,uint8_t *raw){
    char path[1200];int n=snprintf(path,sizeof path,"%s.before-import",save);
    if(n<0||(size_t)n>=sizeof path)return 0;
    FILE *f=fopen(path,"rb");if(!f)return 0;
    int ok=fread(raw,1,TRANSFER_SIZE,f)==TRANSFER_SIZE&&!ferror(f);
    fclose(f);return ok;
}
static int transfer_result;
static void android_save_picker(int mode){
    // 0: current SRAM, 1: restore, 2: export the previous recovery copy.
    int importing=mode==1;
    JNIEnv *env=(JNIEnv*)SDL_AndroidGetJNIEnv();
    if(!env){say_toast("FILE PICKER UNAVAILABLE");return;}
    jobject activity=(jobject)SDL_AndroidGetActivity();
    if(!activity){say_toast("FILE PICKER UNAVAILABLE");return;}
    jclass cls=(*env)->GetObjectClass(env,activity);
    jmethodID method=cls?(*env)->GetMethodID(env,cls,"beginSaveTransfer","(ILjava/lang/String;[B)V"):0;
    jstring path=0;jbyteArray data=0;uint8_t *recovery=0;
    int available=1;
    if(mode==2){
        recovery=malloc(TRANSFER_SIZE);
        available=recovery&&transfer_recovery_read(g_savepath,recovery);
    }
    if(method&&available){
        path=(*env)->NewStringUTF(env,g_savepath);
        if(!importing&&path&&!(*env)->ExceptionCheck(env)){
            data=(*env)->NewByteArray(env,TRANSFER_SIZE);
            if(data)(*env)->SetByteArrayRegion(env,data,0,TRANSFER_SIZE,
                mode==2?(const jbyte*)recovery:(const jbyte*)(uintptr_t)GBAA(0x0E000000u));
        }
        if(path&&(importing||data)&&!(*env)->ExceptionCheck(env))
            (*env)->CallVoidMethod(env,activity,method,(jint)mode,path,data);
    }
    if(!method||!path||(!importing&&!data)||(*env)->ExceptionCheck(env)){
        if((*env)->ExceptionCheck(env))(*env)->ExceptionClear(env);
        say_toast(!available?"NO COMPLETE RECOVERY COPY":"FILE PICKER UNAVAILABLE");
    }
    free(recovery);
    if(data)(*env)->DeleteLocalRef(env,data);
    if(path)(*env)->DeleteLocalRef(env,path);
    if(cls)(*env)->DeleteLocalRef(env,cls);
    (*env)->DeleteLocalRef(env,activity);
}
#endif
// ------------------------------------------------------------------------------------------------ audio
#define RING 16384
#define AUDIO_TARGET 1200
#define AUDIO_TRIM 8
#define AUDIO_HIGH 4000
static int16_t ring[RING*2];static volatile unsigned rd_i,wr_i;
static unsigned long underruns;
static int audio_suspended=1;
static uint64_t a_acc;
static unsigned long a_skips,a_pads;
// Keep synthesis at exactly the emulated frame rate. Clock correction is
// applied solely to the speaker queue, not to the PSG or recorded WAV.
static int audio_tick_samples(uint64_t *acc){
    *acc+=(uint64_t)PC_AUDIO_RATE*280896u;
    int n=(int)(*acc>>24);*acc&=0xffffffu;return n;
}
static int audio_queue_samples(int nominal,unsigned fill){
    if(fill>AUDIO_HIGH)return 0;
    int adj=(AUDIO_TARGET-(int)fill)/48;
    if(adj>AUDIO_TRIM)adj=AUDIO_TRIM;
    if(adj<-AUDIO_TRIM)adj=-AUDIO_TRIM;
    int n=nominal+adj+(fill<96?64:0);
    if(n<0)n=0;
    if((unsigned)n>RING-fill)n=(int)(RING-fill);
    return n;
}
// One phase accumulator serves both channels. The common no-correction
// path copies contiguous samples, splitting only at the end of the ring.
static void audio_enqueue(int16_t *out,unsigned w,const int16_t *src,int nominal,int count){
    if(count<=0||nominal<=0)return;
    unsigned at=w%RING;
    if(count==nominal){
        unsigned head=(unsigned)count<RING-at?(unsigned)count:RING-at;
        memcpy(out+2*at,src,head*2*sizeof(*out));
        if(head<(unsigned)count)memcpy(out,src+2*head,(count-head)*2*sizeof(*out));
        return;
    }
    int lo=0,frac=0;
    for(int i=0;i<count;i++){
        int hi=lo+1<nominal?lo+1:lo;
        for(int ch=0;ch<2;ch++){
            int a=src[lo*2+ch],b=src[hi*2+ch];
            out[at*2+ch]=(int16_t)(a+(b-a)*frac/count);
        }
        frac+=nominal;
        while(frac>=count){frac-=count;lo++;}
        if(++at==RING)at=0;
    }
}
static unsigned ring_fill(void){return __atomic_load_n(&wr_i,__ATOMIC_ACQUIRE)-__atomic_load_n(&rd_i,__ATOMIC_ACQUIRE);}
static unsigned long audio_underruns(void){return __atomic_load_n(&underruns,__ATOMIC_RELAXED);}
static void audio_cb(void *u,Uint8 *stream,int len){
    (void)u;
    if(len<=0)return;
    unsigned n=(unsigned)len/4;
    unsigned r=__atomic_load_n(&rd_i,__ATOMIC_RELAXED),w=__atomic_load_n(&wr_i,__ATOMIC_ACQUIRE);
    unsigned take=w-r<n?w-r:n,miss=n-take;
    unsigned at=r%RING,head=take<RING-at?take:RING-at;
    if(head)memcpy(stream,ring+at*2,head*4);
    if(take>head)memcpy(stream+head*4,ring,(take-head)*4);
    if(take*4<(unsigned)len)memset(stream+take*4,0,len-take*4);
    r+=take;
    if(miss)__atomic_fetch_add(&underruns,miss,__ATOMIC_RELAXED);
    __atomic_store_n(&rd_i,r,__ATOMIC_RELEASE);
}
static void audio_suspend(void){
    if(!adev||audio_suspended)return;
    SDL_PauseAudioDevice(adev,1);audio_suspended=1;
}
static void audio_resume(void){
    if(!adev||!audio_suspended)return;
    // Device starts paused. Reset the queue under the callback lock, then
    // prime 512 silent frames (10.7 ms at 48 kHz) to avoid stale audio.
    SDL_LockAudioDevice(adev);
    memset(ring,0,512*2*sizeof(*ring));
    __atomic_store_n(&rd_i,0,__ATOMIC_RELEASE);
    __atomic_store_n(&wr_i,512,__ATOMIC_RELEASE);
    SDL_UnlockAudioDevice(adev);
    audio_suspended=0;SDL_PauseAudioDevice(adev,0);
}
static void audio_open(void){
    if(g_no_audio)return;
    SDL_AudioSpec want;SDL_zero(want);want.freq=PC_AUDIO_RATE;want.format=AUDIO_S16SYS;want.channels=2;want.samples=512;want.callback=audio_cb;
    SDL_AudioSpec got;adev=SDL_OpenAudioDevice(NULL,0,&want,&got,0);
    if(!adev){fprintf(stderr,"audio: %s (the game runs without sound)\n",SDL_GetError());return;}
    if(got.freq!=PC_AUDIO_RATE||got.channels!=2||got.format!=AUDIO_S16SYS){fprintf(stderr,"audio: unexpected format\n");SDL_CloseAudioDevice(adev);adev=0;return;}
    audio_suspended=1;audio_resume();
}
static void audio_frame(void){
    unsigned fill=ring_fill();
    if(menu_open||g_paused_focus||g_bg)return;
    {static long dbg=0;static int mn=1<<30,mx=0;if(getenv("BUGSTAR_AUDLOG")){if((int)fill<mn)mn=(int)fill;if((int)fill>mx)mx=(int)fill;if(++dbg%100==0){fprintf(stderr,"audfill min %d max %d underruns %lu pads %lu\n",mn,mx,audio_underruns(),a_pads);mn=1<<30;mx=0;}}}
    int nominal=audio_tick_samples(&a_acc);
    static int16_t buf[2*1024];
    if(nominal<=0||nominal>1024)return;
    // Always advance the synth, even when the output device is absent,
    // stalled, muted or its queue is full.
    pc_psg_render(buf,nominal);
    if(C.mute)memset(buf,0,(size_t)nominal*4);
    else if(C.volume<100){int gain=C.volume*C.volume*256/10000;for(int i=0;i<nominal*2;i++)buf[i]=(int16_t)((buf[i]*gain)>>8);}
    if(adev&&!audio_suspended){
        int n=audio_queue_samples(nominal,fill);
        if(!n)a_skips++;else if(fill<96)a_pads++;
        unsigned w=__atomic_load_n(&wr_i,__ATOMIC_RELAXED);
        audio_enqueue(ring,w,buf,nominal,n);
        w+=(unsigned)n;
        __atomic_store_n(&wr_i,w,__ATOMIC_RELEASE);
    }
    if(g_wav){fwrite(buf,4,nominal,g_wav);g_wav_n+=nominal;}
}
static void wav_close(void){
    if(!g_wav) return; uint32_t dl=(uint32_t)(g_wav_n*4), v; fseek(g_wav,0,SEEK_SET); fwrite("RIFF",1,4,g_wav); v=36+dl; fwrite(&v,4,1,g_wav); fwrite("WAVEfmt ",1,8,g_wav); v=16; fwrite(&v,4,1,g_wav);
    uint16_t s=1; fwrite(&s,2,1,g_wav); s=2; fwrite(&s,2,1,g_wav); v=PC_AUDIO_RATE; fwrite(&v,4,1,g_wav); v=PC_AUDIO_RATE*4; fwrite(&v,4,1,g_wav); s=4; fwrite(&s,2,1,g_wav); s=16; fwrite(&s,2,1,g_wav);
    fwrite("data",1,4,g_wav); fwrite(&dl,4,1,g_wav); fclose(g_wav); g_wav=0;
}
// ------------------------------------------------------------------------------------------------ window and picture
void plat_icon_pixels(uint32_t *p, int S){        // the icon: a yellow star over a dark disc, a green bug in front. Drawn from shapes, so any size works.
    for(int y=0;y<S;y++) for(int x=0;x<S;x++){
        double dx=(x+0.5)*64.0/S-32, dy=(y+0.5)*64.0/S-32, r=sqrt(dx*dx+dy*dy); uint32_t c=0;
        if(r<30){ c=0xFF141B3C; if(r>27.5) c=0xFF2C3A7A; }
        double ang=atan2(dy,dx)+M_PI/2; double seg=2*M_PI/5; double k=ang-seg*floor(ang/seg+0.5); double a2=fabs(k);   // angle from the nearest star tip
        double radial=26.0-15.0*(a2/(seg/2)); if(r<radial && r<28) c=0xFFFFD23C;
        double bx=dx, by=dy+6;                                    // the bug: body, wing split, head, eyes, legs
        if((bx*bx)/110+(by*by)/190<1) c=0xFF3DB04A;
        if((bx*bx)/110+(by*by)/190<1 && fabs(bx)<0.9) c=0xFF1F7A30;
        double hy=dy+19; if(dx*dx+hy*hy<30) c=0xFF2A8A38;
        for(int l=-1;l<=1;l++){ double ly=by-l*7; if(fabs(ly)<1.2 && fabs(bx)>9 && fabs(bx)<17) c=0xFF1F7A30; }
        if(dx*dx+hy*hy<30 && fabs(dx)>2 && fabs(dx)<4.5 && fabs(hy+1)<1.6) c=0xFFFFFFFF;
        p[y*S+x]=c; }
}
static void make_icon(void){
    const int S=64; SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,S,S,32,SDL_PIXELFORMAT_ARGB8888); if(!s) return;
    plat_icon_pixels(s->pixels,S); SDL_SetWindowIcon(win,s); SDL_FreeSurface(s);
}
static int tex_ensure(int w, int h, int linear){
    if(w<240 || h<160 || (size_t)w>SIZE_MAX/(size_t)h/sizeof(uint32_t)) return 0;
    size_t need=(size_t)w*h;
    if(need>pix_cap){
        uint32_t *next=(uint32_t*)realloc(pix,need*sizeof(uint32_t));
        if(!next){ fprintf(stderr,"video: pixel buffer allocation failed (%dx%d)\n",w,h); return 0; }
        pix=next; pix_cap=need;
    }
    if(tex && tex_w==w && tex_h==h && tex_linear==linear) return 1;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, linear?"linear":"nearest");
    SDL_Texture *next=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
    if(!next){ fprintf(stderr,"video: texture allocation failed (%dx%d): %s\n",w,h,SDL_GetError()); return 0; }
    if(tex) SDL_DestroyTexture(tex);
    tex=next; tex_w=w; tex_h=h; tex_linear=linear; return 1;
}
// The mobile budget is independent of game simulation speed. Even FULL
// honors the hard memory ceilings on 32-bit / low-RAM devices.
typedef struct { int battery, pixels, divisor, simple; } MobileBudget;
static MobileBudget mobile_budget(int mode,int low,int pressure,int padstyle,int maxmp){
    MobileBudget b;
    b.battery=pressure||mode==1||(mode==0&&low);
    b.pixels=b.battery?38400:low?153600:maxmp>0?650000:450000;
    b.divisor=b.battery?2:1;
    b.simple=pressure||padstyle==1||(padstyle==0&&b.battery);
    return b;
}
// AUTO is deliberately conservative: a sustained slow rendering window
// lowers resolution first, then enables the battery profile. No automatic
// up/down oscillation; changing the user's mode resets the session governor.
typedef struct { unsigned count,slow; int level; } MobileGovernor;
static int mobile_governor_sample(MobileGovernor *g,int eligible,double ms){
    if(!eligible || !(ms>=0.0 && ms<1000.0)){
        g->count=g->slow=0;return 0;
    }
    if(g->level>=2)return 0;
    g->count++;
    if(ms>=13.5)g->slow++;
    if(g->count<60)return 0;
    int lower=g->slow>=30;
    g->count=g->slow=0;
    if(lower){g->level++;return 1;}
    return 0;
}
static MobileBudget mobile_auto_budget(MobileBudget b,int mode,int low,int pressure,int style,int level){
    if(mode!=0||b.battery)return b;
    if(level>=2)return mobile_budget(1,low,pressure,style,0);
    if(level==1&&b.pixels>153600)b.pixels=153600;
    return b;
}
#ifdef PC_ANDROID
static int g_low_ram,g_mem_pressure; // session-only; do not rewrite preferences
static MobileGovernor g_governor;
static MobileBudget current_budget(void){
    MobileBudget b=mobile_budget(C.mobile_mode,g_low_ram,g_mem_pressure,C.pad_style,C.max_mp);
    return mobile_auto_budget(b,C.mobile_mode,g_low_ram,g_mem_pressure,C.pad_style,g_governor.level);
}
static int cap_pixels(void){return current_budget().pixels;}
#else
static int cap_pixels(void){
    int want=C.max_mp ? C.max_mp*1000000 : 2400000;
    return want>8300000 ? 8300000 : want; // permits near-4K on PC without 40MP out-of-memory crashes
}
#endif
static void present_game(int with_overlay);
static void touch_draw(void);          // patch 30.1: defined further down (clang refuses an implicit declaration)
static void frame_geometry(int *W, int *H, SDL_Rect *dst, int *linear, int *smooth){
    int dw=dw_>0?dw_:1, dh=dh_>0?dh_:1, area=dh;
    // A tall portrait screen has room for the game ABOVE the default touch
    // controls. Square/foldable windows keep the original overlay layout.
    if(g_touch && !g_thide && dh>dw){
        int u=dw/7; if(u<12)u=12;
        int spare=dh-6*u;
        if(spare>=dw*2/3 && spare>=160) area=spare;
    }
    int cap=cap_pixels();
    if(C.scale_mode==SM_CRISP && dw>=240 && area>=160){
        int k=dw/240<area/160?dw/240:area/160;
        int r=k; while(r>1 && ((k%r)!=0 || (long)r*r*38400>cap)) r--;
        *W=240*r; *H=160*r; dst->w=240*k; dst->h=160*k; *linear=0; *smooth=0;
    } else {
        double s=fmin(dw/240.0,area/160.0); int w=(int)lround(240*s), h=(int)lround(160*s);
        if(w<1)w=1; if(h<1)h=1; if(w>dw)w=dw; if(h>area)h=area;
        dst->w=w; dst->h=h; *smooth=1; *linear=0;
        if(w<240 || h<160){ *W=240; *H=160; *linear=1; }
        else if((double)w*h>cap){ double f=sqrt((double)cap/((double)w*h)); *W=(int)(w*f)&~1; *H=(int)(h*f)&~1; if(*W<240)*W=240; if(*H<160)*H=160; *linear=1; }
        else { *W=w; *H=h; }
    }
    dst->x=(dw-dst->w)/2; dst->y=(area-dst->h)/2;
}
// ---- font / text overlay
static void font_init(void){
    const int cw=4, ch=6; SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,cw*16,ch*8,32,SDL_PIXELFORMAT_ARGB8888); if(!s) return; SDL_FillRect(s,0,0);
    uint32_t *p=s->pixels;
    for(int c=32;c<128;c++){ uint16_t g=pc_font_glyph(c); int cx=(c&15)*cw, cy=(c>>4)*ch; for(int k=0;k<15;k++) if(g&(1<<(14-k))) p[(cy+k/3)*(cw*16)+cx+k%3]=0xFFFFFFFF; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest"); fonttex=SDL_CreateTextureFromSurface(ren,s); if(fonttex) SDL_SetTextureBlendMode(fonttex,SDL_BLENDMODE_BLEND); SDL_FreeSurface(s);
}
static int gs_;                                                  // glyph scale in real pixels
static int text_w(const char *s){ return (int)strlen(s)*4*gs_; }
static void text_at(int x, int y, const char *s, uint32_t col){
    if(!fonttex) return; SDL_SetTextureColorMod(fonttex,(col>>16)&255,(col>>8)&255,col&255);
    for(;*s;s++){ int c=(unsigned char)*s; if(c>='a'&&c<='z') c-=32; if(c<32||c>127) c='?'; SDL_Rect a={(c&15)*4,(c>>4)*6,4,6}, b={x,y,4*gs_,6*gs_}; if(c!=' ') SDL_RenderCopy(ren,fonttex,&a,&b); x+=4*gs_; }
}
static void rect_fill(int x,int y,int w,int h,uint32_t col,int a){ SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren,(col>>16)&255,(col>>8)&255,col&255,a); SDL_Rect r={x,y,w,h}; SDL_RenderFillRect(ren,&r); }

// ---- the options screen
enum { P_MAIN, P_VIDEO, P_AUDIO, P_CONTROLS, P_PAD, P_ABOUT, P_ACCESS, P_HELP, P_TOUCH, P_TLEGEND, P_LAN, P_LANHELP, P_COUNT };
typedef struct { int kind; const char *label; int *val; int lo, hi, step; const char *const *names; int action; } Item;   // kind 0 action, 1 choice/toggle, 2 slider
enum { A_RESUME=1, A_VIDEO, A_AUDIO, A_CONTROLS, A_PAD, A_ABOUT, A_QUIT, A_BACK, A_FULLSCREEN, A_VSYNC, A_RESETKEYS, A_RESETPAD, A_WINSIZE, A_SHOT, A_MAINBACK, A_ACCESS, A_TOUCHEDIT, A_HELP, A_TOUCH, A_TLEGEND, A_TRESET, A_LAN, A_LAN_IP, A_LAN_HOST, A_LAN_JOIN, A_LAN_READY, A_LAN_LEAVE, A_LANHELP, A_MOBILE_MODE, A_SAVE_EXPORT, A_SAVE_IMPORT, A_SAVE_RECOVERY, A_REBIND=1000 };
static const char *const onoff[]={"OFF","ON"}; static const char *const scalenames[]={"CRISP (WHOLE NUMBERS)","SMOOTH (FITS THE WINDOW)"};
static const char *const tsnames[]={"NORMAL","LARGE","HUGE"}; static const char *const hcnames[]={"OFF","ON"};
static const char *const shnames[]={"CLASSIC (GBA)","NATIVE","ULTRA"}; static const char *const arnames[]={"OFF","500 SHIPS","2,000 SHIPS","10,000 SHIPS"};
static const char *const v3names[]={"AUTO","NATIVE (SMOOTH)","CLASSIC (GBA)","ULTRA (BLOOM)"}; static const char *const qnames[]={"AUTO (ADAPTS TO SPEED)","LOW (FASTEST)","MEDIUM","HIGH (FULL DETAIL)"};
static const char *const mpnames[]={"AUTO","1 MEGAPIXEL","2","3","4","6","8"}; static int mp_choice;
static const char *const t6names[]={"3 BUTTON PAD","6 BUTTON PAD"};
static const char *const padstyles[]={"AUTO","SIMPLE (LOW MEMORY)","DETAILED"};
#ifdef PC_ANDROID
static const char *const mobilemodes[]={"AUTO","BATTERY / LOW SPEC","FULL DETAIL"};
#endif
/* Optional LAN control: no shell, discovery, NAT or background threads. */
static int lan_ui_coop=1, lan_ui_port=0, lan_ip_edit;
static char lan_ui_ip[24]="127.0.0.1";
static const char *const lan_modes[]={"SPARRING","3-WAVE CO-OP"};
static const char *const lan_ports[]={"33777","33778","33779"};
static unsigned lan_port_num(void){return 33777u+(unsigned)lan_ui_port;}
static int lan_valid_ip(const char *ip){
    int count=0;
    if(!ip || !*ip)return 0;
    while(*ip){
        unsigned v=0,n=0;
        while(*ip>='0' && *ip<='9'){
            if(++n>3)return 0;
            v=v*10u+(unsigned)(*ip++-'0');
        }
        if(!n || v>255u)return 0;
        if(++count==4)return !*ip;
        if(*ip++!='.')return 0;
    }
    return 0;
}
static void lan_text(const char *src){
    if(!lan_ip_edit || !src)return;
    size_t len=strlen(lan_ui_ip);
    while(*src && len<sizeof(lan_ui_ip)-1){
        unsigned char c=(unsigned char)*src++;
        if((c>='0'&&c<='9')||c=='.')lan_ui_ip[len++]=(char)c;
    }
    lan_ui_ip[len]=0;
}
static int mp_val(int i){ static const int v[]={0,1,2,3,4,6,8}; return v[i]; }
static uint32_t ted_ovm; static int ted_on; static void ted_open(void); static void ted_draw(void); static void ted_key(SDL_Keycode k);      // the touch pad layout editor
static void menu_build(Item *it, int *n){
    int k=0;
    switch(menu_page){
    case P_MAIN: it[k++]=(Item){0,"RESUME",0,0,0,0,0,A_RESUME}; it[k++]=(Item){0,"VIDEO",0,0,0,0,0,A_VIDEO}; it[k++]=(Item){0,"AUDIO",0,0,0,0,0,A_AUDIO}; it[k++]=(Item){0,"ACCESSIBILITY AND MOUSE",0,0,0,0,0,A_ACCESS};
        it[k++]=(Item){0,"KEYBOARD",0,0,0,0,0,A_CONTROLS}; it[k++]=(Item){0,"GAMEPAD",0,0,0,0,0,A_PAD}; if(g_touch) it[k++]=(Item){0,"TOUCH PAD",0,0,0,0,0,A_TOUCH}; it[k++]=(Item){0,"MULTIPLAYER LAN",0,0,0,0,0,A_LAN}; it[k++]=(Item){0,"SCREENSHOT",0,0,0,0,0,A_SHOT};
        it[k++]=(Item){0,"HOW TO PLAY",0,0,0,0,0,A_HELP}; it[k++]=(Item){0,"ABOUT AND FOLDERS",0,0,0,0,0,A_ABOUT};
#ifdef PC_ANDROID
        it[k++]=(Item){0,"EXPORT CARTRIDGE SAVE",0,0,0,0,0,A_SAVE_EXPORT};
        it[k++]=(Item){0,"RESTORE CARTRIDGE SAVE",0,0,0,0,0,A_SAVE_IMPORT};
        it[k++]=(Item){0,"EXPORT PREVIOUS SAVE",0,0,0,0,0,A_SAVE_RECOVERY};
#endif
        it[k++]=(Item){0,"QUIT GAME",0,0,0,0,0,A_QUIT}; break;
    case P_VIDEO:
#ifdef PC_ANDROID
        it[k++]=(Item){1,"PHONE PERFORMANCE",&C.mobile_mode,0,2,1,mobilemodes,A_MOBILE_MODE};
#endif
        it[k++]=(Item){1,"FULLSCREEN",&C.fullscreen,0,1,1,onoff,A_FULLSCREEN}; it[k++]=(Item){1,"SCALING",&C.scale_mode,0,SM_COUNT-1,1,scalenames,0}; it[k++]=(Item){1,"3D VIEWS",&C.video3d,0,3,1,v3names,0}; it[k++]=(Item){1,"QUALITY",&C.quality,0,3,1,qnames,0}; it[k++]=(Item){1,"SHIPS",&C.ships,0,2,1,shnames,0}; it[k++]=(Item){1,"FAR BATTLE",&C.armada,0,3,1,arnames,0};
        it[k++]=(Item){1,"VSYNC",&C.vsync,0,1,1,onoff,A_VSYNC}; it[k++]=(Item){1,"MAX DRAW SIZE",&mp_choice,0,6,1,mpnames,0}; it[k++]=(Item){1,"SHOW FRAME RATE",&C.show_fps,0,1,1,onoff,0};
        it[k++]=(Item){1,"PAUSE WHEN UNFOCUSED",&C.pause_unfocus,0,1,1,onoff,0}; it[k++]=(Item){0,"WINDOW SIZE: NEXT",0,0,0,0,0,A_WINSIZE}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_ACCESS: it[k++]=(Item){1,"MENU TEXT SIZE",&C.textsize,0,2,1,tsnames,0}; it[k++]=(Item){1,"HIGH CONTRAST",&C.contrast,0,1,1,hcnames,0}; it[k++]=(Item){1,"MOUSE PLAYS THE GAME",&C.mouse,0,1,1,onoff,0}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_AUDIO: it[k++]=(Item){2,"VOLUME",&C.volume,0,100,5,0,0}; it[k++]=(Item){1,"MUTE",&C.mute,0,1,1,onoff,0}; it[k++]=(Item){1,"RUMBLE (GAMEPAD)",&C.rumble,0,1,1,onoff,0}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_CONTROLS: for(int i=0;i<NB;i++) it[k++]=(Item){0,bname[i],0,0,0,0,0,A_REBIND+i}; it[k++]=(Item){0,"RESET KEYS",0,0,0,0,0,A_RESETKEYS}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_PAD: for(int i=0;i<NB;i++) it[k++]=(Item){0,bname[i],0,0,0,0,0,A_REBIND+i}; it[k++]=(Item){2,"STICK DEAD ZONE",&C.deadzone,5,80,5,0,0}; it[k++]=(Item){0,"RESET PAD",0,0,0,0,0,A_RESETPAD}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_TOUCH: it[k++]=(Item){1,"PAD STYLE",&C.pad_style,0,2,1,padstyles,0}; it[k++]=(Item){1,"PAD BUTTONS",&g_t6,0,1,1,t6names,0}; it[k++]=(Item){2,"OPACITY",&g_talpha,10,100,5,0,0}; it[k++]=(Item){1,"HAPTICS",&g_thaptic,0,1,1,onoff,0};
        it[k++]=(Item){0,"MOVE AND RESIZE BUTTONS",0,0,0,0,0,A_TOUCHEDIT}; it[k++]=(Item){0,"BUTTON LEGEND",0,0,0,0,0,A_TLEGEND}; it[k++]=(Item){0,"RESET LAYOUT",0,0,0,0,0,A_TRESET}; it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    case P_LAN:
        it[k++]=(Item){1,"GAME MODE",&lan_ui_coop,0,1,1,lan_modes,0};
        it[k++]=(Item){1,"NETWORK PORT",&lan_ui_port,0,2,1,lan_ports,0};
        it[k++]=(Item){0,"HOST IP ADDRESS",0,0,0,0,0,A_LAN_IP};
        it[k++]=(Item){0,"CREATE GAME",0,0,0,0,0,A_LAN_HOST};
        it[k++]=(Item){0,"JOIN FRIEND",0,0,0,0,0,A_LAN_JOIN};
        it[k++]=(Item){0,pc_mp_local_ready()?"NOT READY ANYMORE":"I AM READY",0,0,0,0,0,A_LAN_READY};
        it[k++]=(Item){0,"DISCONNECT",0,0,0,0,0,A_LAN_LEAVE};
        it[k++]=(Item){0,"HOW THE CO-OP MISSION WORKS",0,0,0,0,0,A_LANHELP};
        it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK};break;
    case P_ABOUT: case P_HELP: case P_TLEGEND: case P_LANHELP: it[k++]=(Item){0,"BACK",0,0,0,0,0,A_MAINBACK}; break;
    }
    *n=k;
}
static void apply_video(void);
static void toggle_fullscreen(void){ C.fullscreen=!C.fullscreen; apply_video(); }
static void apply_video(void){
    if(!win) return;
    SDL_SetWindowFullscreen(win, C.fullscreen? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if(!C.fullscreen) SDL_SetWindowSize(win,C.win_w,C.win_h);
    SDL_RenderSetVSync(ren,C.vsync); SDL_ShowCursor(C.fullscreen?SDL_DISABLE:SDL_ENABLE);
}
static void key_name_of(int i, char *o, size_t n){ const char *a=C.kb[i][0]?SDL_GetScancodeName(C.kb[i][0]):"-", *b=C.kb[i][1]?SDL_GetScancodeName(C.kb[i][1]):"-"; snprintf(o,n,"%s  /  %s",a,b); }
static void pad_name_of(int i, char *o, size_t n){ const char *a=SDL_GameControllerGetStringForButton(C.pad[i]); snprintf(o,n,"%s",a?a:"-"); }
static void menu_do(int act){
    int idx=act>=A_REBIND?act-A_REBIND:0; if(act>=A_REBIND) act=A_REBIND;
    switch(act){
    case A_RESUME: menu_open=0; cfg_save(); break;
#ifdef PC_ANDROID
    case A_SAVE_EXPORT: pc_save_flush(1);android_save_picker(0);break;
    case A_SAVE_IMPORT: pc_save_flush(1);android_save_picker(1);break;
    case A_SAVE_RECOVERY: android_save_picker(2);break;
    case A_MOBILE_MODE:
        g_governor=(MobileGovernor){0};
        say_toast(C.mobile_mode==0?"AUTO PERFORMANCE RESET":C.mobile_mode==1?"BATTERY PROFILE":"FULL DETAIL PROFILE");
        break;
#endif
    case A_LAN: menu_page=P_LAN;menu_sel=0;break;
    case A_LANHELP: menu_page=P_LANHELP;menu_sel=0;break;
    case A_LAN_IP: lan_ip_edit=1;SDL_StartTextInput();say_toast("TYPE FRIEND'S HOST IP - ENTER TO FINISH");break;
    case A_LAN_HOST: case A_LAN_JOIN:{
        if(pc_mp_role()){say_toast("LEAVE CURRENT LAN MATCH FIRST");break;}
        if(act==A_LAN_JOIN && !lan_valid_ip(lan_ui_ip)){
            say_toast("INVALID IPv4 ADDRESS");break;
        }
        int ok=act==A_LAN_HOST?pc_mp_host((uint16_t)lan_port_num()):
               pc_mp_join(lan_ui_ip,(uint16_t)lan_port_num());
        if(ok){pc_mp_set_coop(lan_ui_coop);
            say_toast(act==A_LAN_HOST?"GAME CREATED - SELECT I AM READY":"CONNECTING TO FRIEND - SELECT I AM READY");
        }else say_toast("LAN SOCKET FAILED - CHECK ADDRESS/PORT");
        break;
    }
    case A_LAN_READY:
        if(!pc_mp_role()){say_toast("CREATE OR JOIN A GAME FIRST");break;}
        pc_mp_set_ready(!pc_mp_local_ready());
        say_toast(pc_mp_local_ready()?"YOU ARE READY - WAIT FOR FRIEND":
                                 "YOU ARE NOT READY - MISSION PAUSED");
        break;
    case A_LAN_LEAVE: pc_mp_close();say_toast("DISCONNECTED - SINGLE PLAYER RESUMED");break;
    case A_VIDEO: menu_page=P_VIDEO; menu_sel=0; break; case A_AUDIO: menu_page=P_AUDIO; menu_sel=0; break; case A_ACCESS: menu_page=P_ACCESS; menu_sel=0; break;
    case A_CONTROLS: menu_page=P_CONTROLS; menu_sel=0; break; case A_PAD: menu_page=P_PAD; menu_sel=0; break; case A_ABOUT: menu_page=P_ABOUT; menu_sel=0; break; case A_HELP: menu_page=P_HELP; menu_sel=0; break;
    case A_MAINBACK:
        if(menu_page==P_TLEGEND)menu_page=P_TOUCH;
        else if(menu_page==P_LANHELP)menu_page=P_LAN;
        else menu_page=P_MAIN;
        menu_sel=0;cfg_save();break;
    case A_TOUCH: menu_page=P_TOUCH; menu_sel=0; break; case A_TLEGEND: menu_page=P_TLEGEND; menu_sel=0; break; case A_TOUCHEDIT: ted_open(); break;
    case A_TRESET: memset(g_tl,0,sizeof g_tl); g_talpha=80; say_toast("TOUCH PAD RESET"); break;
    case A_QUIT: cfg_save(); pc_quit_now(); break;
    case A_FULLSCREEN: apply_video(); break;
    case A_VSYNC: SDL_RenderSetVSync(ren,C.vsync); break;
    case A_WINSIZE: { static const int sz[][2]={{720,480},{960,640},{1200,800},{1440,960},{1920,1280}}; int cur=0; for(int i=0;i<5;i++) if(C.win_w==sz[i][0]) cur=i; cur=(cur+1)%5; C.win_w=sz[cur][0]; C.win_h=sz[cur][1];
        if(C.fullscreen){ C.fullscreen=0; } apply_video(); } break;
    case A_RESETKEYS: { Cfg d; Cfg s=C; cfg_defaults(); d=C; C=s; memcpy(C.kb,d.kb,sizeof C.kb); say_toast("KEYS RESET"); } break;
    case A_RESETPAD: { Cfg d; Cfg s=C; cfg_defaults(); d=C; C=s; memcpy(C.pad,d.pad,sizeof C.pad); say_toast("PAD RESET"); } break;
    case A_SHOT: menu_open=0; shot_pending=1; break;
    case A_REBIND: menu_wait = menu_page==P_PAD ? 2 : 1; menu_sel=idx; break;
    }
}
static int simple_pad(void);
static const char *const *help_lines(void){       // (each line fits the narrowest panel: 32 letters)
    static const char *const lg[]={"MEGA PAD         GBA","D-PAD            D-PAD","B                A (OK)","A                B (BACK)","C                A (OK)","X                L","Y                R","Z                SELECT","START            START","MODE             OPTIONS","","3 BUTTON PAD: L R AT THE TOP,","MODE = SELECT, MENU AT THE TOP",0};
    static const char *const tp[]={"WELCOME TO BUGSTAR!","TAP PLAY BELOW TO BEGIN.","D-PAD: MOVE AND TURN","B OR C: ACTION / CONFIRM","A: USE ITEM / BACK","X AND Y: L AND R","Z: SELECT (SPELLS / CAMERA)","START: GAME MENU","MODE: PHONE OPTIONS","","TAP A SETTING TO CHANGE IT.","LEFT HALF DECREASES; RIGHT INCREASES.","PREV / NEXT SHOW MORE SETTINGS.","TOUCH PAD: MOVE OR RESIZE BUTTONS.","SIMPLE PAD USES GAME BUTTON NAMES.","VIDEO: BATTERY MODE FOR SLOW PHONES.","THE GAME SAVES BY ITSELF.",0};
    static const char *const ln[]={"ARROWS OR WASD: MOVE AND TURN","X OR SPACE: A     Z OR K: B","Q: L      E: R","ENTER: START   BACKSPACE: SELECT","","ESC: THIS MENU   F11: FULLSCREEN","F12: SCREENSHOT   F3: FPS","","VIDEO > 3D VIEWS: CLASSIC IS THE","GBA LOOK - NATIVE AND ULTRA ARE","SHARP AT ANY WINDOW SIZE","A GAMEPAD WORKS: BACK+START=MENU",0};
    static const char *const simple_help[]={"WELCOME TO BUGSTAR!","TAP PLAY BELOW TO BEGIN.","D-PAD: MOVE AND TURN","A: ACTION / CONFIRM","B: USE ITEM / BACK","L AND R: SHOULDER BUTTONS","SEL: SPELLS / CAMERA","START: GAME MENU","MODE OR MENU: PHONE OPTIONS","","TAP SETTINGS TO CHANGE THEM.","LEFT HALF DECREASES; RIGHT INCREASES.","PREV / NEXT SHOW MORE SETTINGS.","TOUCH PAD: MOVE OR RESIZE BUTTONS.","VIDEO: BATTERY MODE FOR SLOW PHONES.","THE GAME SAVES BY ITSELF.",0};
    static const char *const simple_legend[]={"SIMPLE PAD = GAME BUTTON NAMES","D-PAD: MOVE / STEER","A: ACTION / CONFIRM","B: USE ITEM / BACK","L AND R: SHOULDER BUTTONS","SEL: SELECT","START: GAME MENU","MODE OR MENU: PHONE OPTIONS","BUTTONS CAN BE MOVED OR RESIZED.",0};
    static const char *const ml[]={
        "CREATE GAME ON ONE DEVICE",
        "JOIN FRIEND ON THE OTHER",
        "USE THE SAME STAR IN 3D SPACE",
        "BOTH PLAYERS CHOOSE I AM READY",
        "",
        "CO-OP: DEFEAT THE RAIDER",
        "WAVES 2-3 ALSO HAVE A DRONE",
        "LASER HITS = SUCCESSFUL SHOTS",
        "P1/P2 HEALTH = MISSION ONLY",
        "SHIELD/HULL = YOUR REAL SHIP",
        "FINISH THREE WAVES TO WIN",0
    };
    if(menu_page==P_LANHELP)return ml;
    if(menu_page==P_TLEGEND) return g_touch&&simple_pad()?simple_legend:lg;
    if(g_touch) return simple_pad()?simple_help:tp;
    return ln; }
static int m_x0, m_pw, m_lh, m_y1, m_n, m_gs;
// Touch-first options: use the actual window, not a scaled desktop panel.
typedef struct { int gs, margin, header, footer, row, rows; } TouchMenuGeo;
static TouchMenuGeo touch_menu_geometry(int w,int h,int size){
    TouchMenuGeo g;
    int m=w<h?w:h;
    int gs=m/(size==2?105:size==1?125:160);
    if(gs<1)gs=1;if(gs>12)gs=12;
    int max=w/128;if(max<1)max=1;if(gs>max)gs=max;
    g.gs=gs;g.margin=2*gs;
    g.header=14*gs;g.footer=18*gs;g.row=20*gs;
    if(g.header+g.footer+g.row>h){
        g.header=h/5;g.footer=h/4;g.row=h-g.header-g.footer;
        if(g.row<1)g.row=1;
    }
    g.rows=(h-g.header-g.footer)/g.row;
    if(g.rows<1)g.rows=1;
    return g;
}
enum { TM_NONE=-1,TM_PREV=-2,TM_BACK=-3,TM_NEXT=-4 };
static int touch_menu_hit(TouchMenuGeo g,int w,int h,int first,int total,int x,int y){
    if(x<0||y<0||x>=w||y>=h)return TM_NONE;
    if(y>=h-g.footer){
        if(x<w/3)return TM_PREV;
        if(x>=w-w/3)return TM_NEXT;
        return TM_BACK;
    }
    if(y<g.header||x<g.margin||x>=w-g.margin)return TM_NONE;
    int row=(y-g.header)/g.row;
    return row<g.rows&&first+row<total?first+row:TM_NONE;
}
static void menu_key(SDL_Keycode k, SDL_Scancode sc);
static int tm_page=-1,tm_info_first,tm_first,tm_total,tm_is_info,tm_w,tm_h;
static TouchMenuGeo tm_geo;
static void tm_fit(int x,int y,int w,const char *s,uint32_t color){
    char b[160];int n=w/(4*gs_);if(n<=0)return;
    if(n>159)n=159;
    snprintf(b,sizeof b,"%.*s",n,s);text_at(x,y,b,color);
}
static void touch_menu_draw(void){
    int w=dw_,h=dh_;
    if(w<=0||h<=0)return;
    Item it[24];int n;menu_build(it,&n);
    static const char *const title[]={"BUGSTAR OPTIONS","VIDEO","AUDIO","KEYBOARD","GAMEPAD","ABOUT","ACCESSIBILITY","HOW TO PLAY","TOUCH PAD","BUTTON LEGEND","MULTIPLAYER LAN","MULTIPLAYER GUIDE"};
    static const char *const about[]={"BUGSTAR","NATIVE GAME AND GBA CAMPAIGN","SAVES AND SETTINGS ARE IN","THE APP'S PRIVATE DATA FOLDER.","GAMEPAD: BACK + START = MENU",0};
    if(tm_page!=menu_page){tm_info_first=0;tm_page=menu_page;}
    tm_geo=touch_menu_geometry(w,h,C.textsize);tm_w=w;tm_h=h;gs_=tm_geo.gs;
    int m=tm_geo.margin,rh=tm_geo.row,rows=tm_geo.rows,head=tm_geo.header,foot=tm_geo.footer;
    const char *const *ln=menu_page==P_ABOUT?about:help_lines();
    tm_is_info=menu_page==P_HELP||menu_page==P_TLEGEND||menu_page==P_ABOUT||menu_page==P_LANHELP;
    // Wrap help text at words to keep readable lines on narrow windows.
    char info[64][80];int ni=0,limit=(w-4*m)/(4*gs_);
    if(limit<1)limit=1;if(limit>79)limit=79;
    if(tm_is_info)for(int j=0;ln[j]&&ni<64;j++){
        const char *p=ln[j];if(!*p){info[ni++][0]=0;continue;}
        while(*p&&ni<64){int z=(int)strlen(p);if(z>limit){z=limit;while(z>1&&p[z]!=' ')z--;if(z<=1)z=limit;}
            memcpy(info[ni],p,z);info[ni++][z]=0;p+=z;while(*p==' ')p++;}
    }
    tm_total=tm_is_info?ni:n;
    int *pos=tm_is_info?&tm_info_first:&menu_sel;
    if(*pos<0)*pos=0;if(*pos>=tm_total)*pos=tm_total?tm_total-1:0;
    tm_first=(*pos/rows)*rows;
    rect_fill(0,0,w,h,0x080D20,255); // the touch menu is opaque
    rect_fill(0,0,w,head,0x152342,255);
    tm_fit(m,m,w-2*m,title[menu_page],0xFFD23C);
    if(menu_page==P_LAN){
        const char *st=pc_mp_reconnecting()?"RECONNECTING":
            pc_mp_both_confirmed()?"BOTH READY":
            pc_mp_peer_ready()?"FRIEND READY":
            pc_mp_connected()?"CONNECTED":pc_mp_role()?"WAITING":"OFFLINE";
        tm_fit(w/2,m,w/2-m,st,0xA0FFB0);
    }
    for(int i=tm_first;i<tm_total&&i<tm_first+rows;i++){
        int y=head+(i-tm_first)*rh;
        if(tm_is_info){tm_fit(2*m,y+rh/2-3*gs_,w-4*m,info[i],0xE8EEFF);continue;}
        uint32_t bg=i==menu_sel?0x304D89:((i&1)?0x182642:0x202F50);
        rect_fill(m,y+gs_,w-2*m,rh-2*gs_,bg,255);
        tm_fit(2*m,y+2*gs_,w-4*m,it[i].label,0xFFFFFF);
        char b[120]="";
        if(it[i].kind==1)snprintf(b,sizeof b,"%s",it[i].names[*it[i].val]);
        else if(it[i].kind==2)snprintf(b,sizeof b,"%d",*it[i].val);
        else if(it[i].action==A_LAN_IP)snprintf(b,sizeof b,"%s%s",lan_ui_ip,lan_ip_edit?" [EDIT]":"");
        else if(it[i].action>=A_REBIND){int bi=it[i].action-A_REBIND;if(menu_wait&&menu_sel==i)snprintf(b,sizeof b,"PRESS %s",menu_wait==1?"A KEY":"A BUTTON");else if(menu_page==P_CONTROLS)key_name_of(bi,b,sizeof b);else pad_name_of(bi,b,sizeof b);}
#ifdef PC_ANDROID
        if(it[i].kind==1&&it[i].val==&C.mobile_mode&&C.mobile_mode==0)
            snprintf(b,sizeof b,"%s",current_budget().battery?"AUTO: BATTERY":g_governor.level==1?"AUTO: REDUCED":"AUTO: NORMAL");
#endif
        if(it[i].kind){tm_fit(2*m,y+11*gs_,4*gs_,"<",0xFFD23C);tm_fit(w-4*m,y+11*gs_,4*gs_,">",0xFFD23C);
            tm_fit(5*m,y+11*gs_,w-10*m,b,0xD7E3FF);}
        else if(b[0])tm_fit(2*m,y+11*gs_,w-4*m,b,0xD7E3FF);
        else tm_fit(w-4*m,y+rh/2-3*gs_,4*gs_,">",0xFFD23C);
    }
    int fy=h-foot,third=w/3;
    const char *keys[3]={"PREV",g_help_first&&menu_page==P_HELP?"PLAY":menu_page==P_MAIN?"RESUME":"BACK","NEXT"};
    for(int i=0;i<3;i++){
        int x=i*third,ww=i==2?w-x:third;
        int enabled=i==1||(i==0?tm_first>0:tm_first+rows<tm_total);
        rect_fill(x+gs_,fy+gs_,ww-2*gs_,foot-2*gs_,i==1?0x30684D:0x253858,255);
        int tw=text_w(keys[i]);tm_fit(x+(ww>tw?(ww-tw)/2:gs_),fy+(foot-6*gs_)/2,ww-gs_,keys[i],enabled?0xFFFFFF:0x7788A0);
    }
#ifdef PC_ANDROID
    {static unsigned instance;static int page=-1,lw,lh,lf=-1,lr=-1;if(instance!=android_instance||page!=menu_page||lw!=w||lh!=h||lf!=tm_first||lr!=rows){
      instance=android_instance;
      page=menu_page;lw=w;lh=h;lf=tm_first;lr=rows;
      __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_UI","touch menu page=%d w=%d h=%d header=%d row=%d footer=%d first=%d rows=%d instance=%u",page,w,h,head,rh,foot,tm_first,rows,android_instance);}}
#endif
}
static void touch_menu_input(int x,int y){
    // The last rendered menu is authoritative, especially during rotation.
    if(tm_page!=menu_page||tm_w!=dw_||tm_h!=dh_)return;
    int hit=touch_menu_hit(tm_geo,tm_w,tm_h,tm_first,tm_total,x,y);
    if(hit==TM_NONE)return;
#ifdef PC_ANDROID
    __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_UI","touch menu action page=%d hit=%d instance=%u",menu_page,hit,android_instance);
#endif
    if(hit==TM_BACK){
        if(menu_wait){menu_wait=0;return;}
        menu_key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE);return;
    }
    if(menu_wait||lan_ip_edit)return;
    if(hit==TM_PREV||hit==TM_NEXT){
        int next=tm_first+(hit==TM_NEXT?tm_geo.rows:-tm_geo.rows);
        if(next>=0&&next<tm_total){if(tm_is_info)tm_info_first=next;else menu_sel=next;}
        return;
    }
    if(tm_is_info)return;
    Item it[24];int n;menu_build(it,&n);
    if(hit<0||hit>=n)return;menu_sel=hit;
    if(it[hit].kind)menu_key(x<tm_w/2?SDLK_LEFT:SDLK_RIGHT,0);
    else menu_key(SDLK_RETURN,0);
}
static void menu_draw(void){
    if(ted_on){ ted_draw(); return; }
    if(g_touch){ touch_menu_draw(); return; }
    int dw=dw_, dh=dh_; gs_=(dw<dh?dw:dh)/140;      /* patch 39: portrait sizes the text by the narrow side */ if(gs_<2) gs_=2; if(gs_>12) gs_=12; if(C.textsize){ int g2=(dw<dh?dw:dh)/(C.textsize==1?100:75); if(g2>gs_) gs_=g2; if(gs_>16) gs_=16; }
    int hc=C.contrast; rect_fill(0,0,dw,dh,0x000000,hc?200:150);
    static const char *const titles[]={"BUGSTAR PC","VIDEO","AUDIO","KEYBOARD","GAMEPAD","ABOUT","ACCESSIBILITY","HOW TO PLAY","TOUCH PAD","BUTTON LEGEND","MULTIPLAYER LAN","MULTIPLAYER GUIDE"};
    Item it[24]; int n; menu_build(it,&n);
    /* Keep ALL menu items and Ready/connection explanations on screen
     * even on narrow Android portrait and large-text accessibility modes.
     * Scale the UI font only as far as needed; never crop invisible controls.
     * No allocations or extra frames are introduced by this small loop. */
    int lh,ph,pw;
    do {
        lh=9*gs_;
        ph=(n+3)*lh+2*gs_*4;
        if(menu_page==P_LAN)ph+=4*lh;
        if(menu_page==P_ABOUT)ph=14*lh;
        if(menu_page==P_HELP||menu_page==P_TLEGEND||menu_page==P_LANHELP){
            int nl=0;while(help_lines()[nl])nl++;
            ph=(nl+5)*lh;
        }
        if(ph<=dh-4 || gs_<=1)break;
        gs_--;
    } while(1);
    pw=text_w(C.textsize?"MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM":
             "MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM");
    if(pw>dw-4*gs_)pw=dw-4*gs_;
    int x0=(dw-pw)/2, y0=(dh-ph)/2; rect_fill(x0,y0,pw,ph,hc?0x000000:0x0B1030,hc?255:235); rect_fill(x0,y0,pw,gs_,0xFFD23C,255); rect_fill(x0,y0+ph-gs_,pw,gs_,0xFFD23C,255);
    text_at(x0+4*gs_,y0+3*gs_,titles[menu_page],0xFFD23C);
    int y=y0+3*gs_+lh*3/2; m_x0=x0; m_pw=pw; m_lh=lh; m_y1=y; m_n=(menu_page==P_ABOUT||menu_page==P_HELP||menu_page==P_TLEGEND||menu_page==P_LANHELP)?0:n; m_gs=gs_;
    if(menu_page==P_HELP||menu_page==P_TLEGEND||menu_page==P_LANHELP){       // the short tutorial: shown by itself on the first start, and under HOW TO PLAY in the options
        char b[200]; const char *const *ln=help_lines();
        for(int i=0;ln[i];i++){ snprintf(b,sizeof b,"%s",ln[i]); int maxc=(pw-8*gs_)/(4*gs_); if((int)strlen(b)>maxc){ b[maxc]=0; } text_at(x0+4*gs_,y,b,0xCCD4FF); y+=lh; }
        y+=lh/2; text_at(x0+4*gs_,y,"> OK (ENTER OR A)",0xFFFFFF); return; }
    if(menu_page==P_ABOUT){
        char b[1200]; const char *ln[]={"BUGSTAR FOR PC","THE GAME'S OWN GBA CODE RUNS AS NATIVE PC CODE.","","SAVES AND SETTINGS ARE IN:",g_pref,"","KEYS: F11 FULLSCREEN   F12 SCREENSHOT","F3 FPS   ESC THIS MENU","GAMEPAD: BACK+START OPENS THE MENU",0};
        for(int i=0;ln[i];i++){ snprintf(b,sizeof b,"%s",ln[i]); int maxc=(pw-8*gs_)/(4*gs_); if((int)strlen(b)>maxc){ b[maxc]=0; } text_at(x0+4*gs_,y,b,0xCCD4FF); y+=lh; }
        y+=lh; it[0].label="BACK"; text_at(x0+4*gs_,y,"> BACK",0xFFFFFF); return; }
    for(int i=0;i<n;i++){
        uint32_t col = i==menu_sel ? (hc?0x000000:0xFFFFFF) : (hc?0xFFFFFF:0xA8B4F0); char b[120]="";
        if(i==menu_sel) rect_fill(x0+2*gs_,y-gs_,pw-4*gs_,lh,hc?0xFFE000:0x2A3A9A,255);
        text_at(x0+4*gs_,y,it[i].label,col);
        if(it[i].kind==1) snprintf(b,sizeof b,"< %s >",it[i].names[*it[i].val - (it[i].val==&mp_choice?0:0)]);
        else if(it[i].kind==2) snprintf(b,sizeof b,"< %d >",*it[i].val);
        else if(it[i].action>=A_REBIND){ int bi=it[i].action-A_REBIND; if(menu_wait && menu_sel==i) snprintf(b,sizeof b,"%s",menu_wait==1?"PRESS A KEY (ESC CANCELS)":"PRESS A BUTTON"); else if(menu_page==P_CONTROLS) key_name_of(bi,b,sizeof b); else pad_name_of(bi,b,sizeof b); }
        if(b[0]) text_at(x0+pw-4*gs_-text_w(b),y,b,i==menu_sel?(hc?0x000000:0xFFD23C):(hc?0xFFFF60:0xE8D890));
        y+=lh;
    }
    if(menu_page==P_CONTROLS){ text_at(x0+4*gs_,y0+ph-lh-gs_,"ENTER REBINDS THE FIRST KEY   RIGHT: THE SECOND",0x8890C8); }
    if(menu_page==P_PAD){ text_at(x0+4*gs_,y0+ph-lh-gs_,"ENTER THEN PRESS A BUTTON ON THE PAD",0x8890C8); }
    if(menu_page==P_LAN){
        char msg[90];int role=pc_mp_role();
        snprintf(msg,sizeof msg,"FRIEND'S HOST IP: %s%s",lan_ui_ip,lan_ip_edit?"  [EDIT]":"");
        text_at(x0+4*gs_,y0+ph-4*lh,msg,0xFFD23C);
        snprintf(msg,sizeof msg,"%s  %s  PORT %u",
                 role==1?"YOU ARE HOST":role==2?"YOU JOINED":"NOT CONNECTED",
                 pc_mp_reconnecting()?"RECONNECTING":
                 pc_mp_both_confirmed()?"BOTH READY":
                 pc_mp_connected()?"FRIEND CONNECTED":
                 role?"WAITING FOR FRIEND":"",lan_port_num());
        text_at(x0+4*gs_,y0+ph-3*lh,msg,0xA0FFB0);
        snprintf(msg,sizeof msg,"YOU: %s   FRIEND: %s",
                 pc_mp_local_ready()?"READY":"NOT READY",
                 pc_mp_peer_ready()?"READY":"NOT READY");
        text_at(x0+4*gs_,y0+ph-2*lh,msg,0xCBD5FF);
        text_at(x0+4*gs_,y0+ph-lh,
                role && !pc_mp_space_ready()?"ENTER SPACE FLIGHT ON BOTH DEVICES":
                pc_mp_both_confirmed()?"BOTH READY - CLOSE MENU TO PLAY":
                "FRIEND MUST JOIN AND CONFIRM READY",0xE8D890);
    }
}
static void menu_key(SDL_Keycode k, SDL_Scancode sc){
    if(ted_on){ ted_key(k); return; }
    if(lan_ip_edit){
        if(k==SDLK_BACKSPACE){size_t n=strlen(lan_ui_ip);if(n)lan_ui_ip[n-1]=0;}
        else if(k==SDLK_ESCAPE||k==SDLK_AC_BACK||k==SDLK_RETURN||k==SDLK_KP_ENTER){
            lan_ip_edit=0;SDL_StopTextInput();
            if(!lan_valid_ip(lan_ui_ip))say_toast("ENTER A NUMERIC IPv4 ADDRESS");
        }
        return;
    }
    if(menu_wait==1){ if(sc==SDL_SCANCODE_ESCAPE){ menu_wait=0; return; } Item it[24]; int n; menu_build(it,&n); int bi=it[menu_sel].action-A_REBIND; if(bi>=0&&bi<NB){ C.kb[bi][menu_slot]=sc; } menu_wait=0; menu_slot=0; return; }
    if(menu_wait==2) return;
    Item it[24]; int n; menu_build(it,&n);
    if(g_help_first && menu_page==P_HELP && (k==SDLK_ESCAPE||k==SDLK_F1||k==SDLK_RETURN||k==SDLK_KP_ENTER||k==SDLK_SPACE)){ g_help_first=0; menu_open=0; cfg_save(); return; }      // the first-start tutorial: any of these starts the game
    if(k==SDLK_ESCAPE||k==SDLK_F1){
        if(menu_page==P_MAIN)menu_open=0;
        else menu_page=menu_page==P_LANHELP?P_LAN:P_MAIN;
        menu_sel=0;cfg_save();return;
    }
    if(k==SDLK_UP){ menu_sel=(menu_sel+n-1)%n; return; } if(k==SDLK_DOWN){ menu_sel=(menu_sel+1)%n; return; }
    Item *s=&it[menu_sel];
    if(k==SDLK_LEFT||k==SDLK_RIGHT){ int d=k==SDLK_LEFT?-1:1;
        if(s->kind==1||s->kind==2){ int v=*s->val+d*s->step; if(v<s->lo) v=s->lo; if(v>s->hi) v=s->hi; if(s->kind==1&&s->hi>s->lo) { v=*s->val+d; if(v<s->lo) v=s->hi; if(v>s->hi) v=s->lo; }
            *s->val=v; if(s->val==&mp_choice) C.max_mp=mp_val(mp_choice); if(s->action) menu_do(s->action); return; }
        if(s->kind==0 && s->action>=A_REBIND && menu_page==P_CONTROLS && d>0){ menu_slot=1; menu_do(s->action); } return; }
    if(k==SDLK_RETURN||k==SDLK_KP_ENTER||k==SDLK_SPACE){
        if(s->kind==1){ int v=*s->val+1; if(v>s->hi) v=s->lo; *s->val=v; if(s->val==&mp_choice) C.max_mp=mp_val(mp_choice); if(s->action) menu_do(s->action); }
        else if(s->kind==0){ if(s->action>=A_REBIND) menu_slot=0; menu_do(s->action); } }
}
static void menu_pad(int btn){
    if(menu_wait==2){ Item it[24]; int n; menu_build(it,&n); int bi=it[menu_sel].action-A_REBIND; if(bi>=0&&bi<NB && btn!=SDL_CONTROLLER_BUTTON_GUIDE) C.pad[bi]=btn; menu_wait=0; return; }
    switch(btn){ case SDL_CONTROLLER_BUTTON_DPAD_UP: menu_key(SDLK_UP,0); break; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: menu_key(SDLK_DOWN,0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: menu_key(SDLK_LEFT,0); break; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: menu_key(SDLK_RIGHT,0); break;
        case SDL_CONTROLLER_BUTTON_A: menu_key(SDLK_RETURN,0); break; case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_START: case SDL_CONTROLLER_BUTTON_BACK: menu_key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE); break; }
}
// ---- one picture
static void sim_vsync(void);          // test hook, defined with the pacing below
// Opaque phone menus do not need a game texture or 3D compositor.
// Keep full rendering for the layout editor, game-only screenshots, and PC.
static int mobile_menu_only(int overlay,int touch,int open,int edit,int capture){
    return overlay&&touch&&open&&!edit&&!capture;
}
// Keep polling input while a static mobile menu cools down. A tap, resize,
// app transition or controller action bypasses the idle timer immediately.
static int mobile_menu_due(uint64_t now,uint64_t *next,uint64_t *active_until,int wake){
    if(wake||!*next)*active_until=now+1200;
    if(!wake&&*next&&now<*next)return 0;
    *next=now+(now<*active_until?33:125);
    return 1;
}
static void present_game(int with_overlay){
    if(SDL_GetRendererOutputSize(ren,&dw_,&dh_)!=0 || dw_<=0 || dh_<=0) return;
    int ui_only=0;
#ifdef PC_ANDROID
    ui_only=mobile_menu_only(with_overlay,g_touch,menu_open,ted_on,shot_pending);
    uint64_t render_begin=SDL_GetPerformanceCounter();
    int governor_eligible=!ui_only&&!menu_open&&!g_paused_focus&&!g_bg&&!g_fast&&!shot_pending&&g_autoshot_frame<0&&C.mobile_mode==0&&!g_low_ram&&!g_mem_pressure&&pc_frames()>120;
#endif
    int W=0,H=0,linear=0,smooth=0; SDL_Rect dst;
    if(!ui_only){
    frame_geometry(&W,&H,&dst,&linear,&smooth);
    if(!tex_ensure(W,H,linear)){
        // Keep the game playable at the original GBA resolution if a large
        // texture cannot be created (Android app resumes / GPU memory pressure).
        W=240; H=160; linear=1; smooth=1;
        if(!tex_ensure(W,H,linear)) return;
    }
    pc_vid3d=C.video3d; pc_quality=C.quality;
#ifdef PC_ANDROID
    if(current_budget().battery){pc_vid3d=2;pc_quality=1;}
#endif
    pc_compose_native(pix,W,H,smooth);
    if(C.contrast){ for(size_t i=0,n=(size_t)W*H;i<n;i++){ uint32_t c=pix[i]; int r=c>>16&255,g=c>>8&255,b=c&255; int m=(r+g+b)/3; r=m+(r-m)*3/2; g=m+(g-m)*3/2; b=m+(b-m)*3/2;
            r=(r-128)*3/2+128; g=(g-128)*3/2+128; b=(b-128)*3/2+128; r=r<0?0:r>255?255:r; g=g<0?0:g>255?255:g; b=b<0?0:b>255?255:b; pix[i]=(uint32_t)r<<16|(uint32_t)g<<8|(uint32_t)b; } }
    if(SDL_UpdateTexture(tex,NULL,pix,W*4)!=0){
        // A lost Android EGL context may invalidate this texture despite the
        // renderer still existing. Recreate it cleanly on the next frame.
        fprintf(stderr,"video: texture upload failed: %s\n",SDL_GetError());
        SDL_DestroyTexture(tex); tex=0; tex_w=tex_h=0; return;
    }
    SDL_SetRenderDrawColor(ren,0,0,0,255); SDL_RenderClear(ren);
    SDL_RenderCopy(ren,tex,NULL,&dst);
    }else{
        // Do not allocate, upload, or compose a hidden game image.
        SDL_SetRenderDrawColor(ren,8,13,32,255);SDL_RenderClear(ren);
    }
#ifdef PC_ANDROID
    if(ui_only&&!menu_render_logged)__android_log_print(ANDROID_LOG_INFO,"BUGSTAR_RENDER","opaque menu: game composition bypassed");menu_render_logged=ui_only;
#endif
    gs_=dh_/180; if(gs_<2) gs_=2; if(gs_>10) gs_=10;
    if(with_overlay){
        if(C.show_fps&&!ui_only){ char b[100]; static const char *const qn[]={"","LOW","MEDIUM","HIGH"}; char qb[24]=""; if(pc_q_auto()) snprintf(qb,sizeof qb,"  AUTO %s",qn[pc_q_cur()&3]); snprintf(b,sizeof b,"FRAME RATE: %.0f FRAMES/SEC  %.0f TICKS/SEC  %dX%d%s",fps_show,tick_show,W,H,qb); rect_fill(gs_,gs_,text_w(b)+2*gs_,8*gs_,0,160); text_at(2*gs_,2*gs_,b,0x60FF80); }
        if(menu_open) menu_draw();
        // In an opaque menu, keep feedback visible above the footer.
        if(toast[0] && SDL_GetTicks64()<toast_until){
            int save_gs=gs_;
            if(menu_open&&g_touch&&!ted_on)gs_=tm_geo.gs;
            int w=text_w(toast)+6*gs_, y=dh_-12*gs_;
            if(menu_open&&g_touch&&!ted_on)y=tm_geo.header;
            if(w>dw_)w=dw_;
            rect_fill((dw_-w)/2,y,w,9*gs_,0,230);
            if(menu_open&&g_touch&&!ted_on)tm_fit((dw_-w)/2+3*gs_,y+gs_*3/2,w-6*gs_,toast,0xFFFFFF);
            else text_at((dw_-w)/2+3*gs_,y+gs_*3/2,toast,0xFFFFFF);
            gs_=save_gs;
        }
        touch_draw();
        if(g_paused_focus && !menu_open){ rect_fill(0,0,dw_,dh_,0,120); gs_*=2; const char *s="PAUSED"; text_at((dw_-text_w(s))/2,dh_/2-3*gs_,s,0xFFFFFF); }
    }
    /* Live two-instance co-op acceptance: capture the ACTUAL rendered victory
     * on each SDL peer the first time its authoritative mission clears. */
    { static int clear_shot_done;
      static unsigned victory_presents;
      /* 3 displayed frames after a real 3D overlay draw, not merely a UDP
       * state transition; the display buffer may lag the simulation. */
      if(!pc_mp_coop_complete())victory_presents=0;
      else if(victory_presents<3u)victory_presents++;
      if(!clear_shot_done && victory_presents>=3u){
        const char *p=getenv("BUGSTAR_LAN_CLEAR_SHOT");
        if(p && *p){
            SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,dw_,dh_,32,SDL_PIXELFORMAT_ARGB8888);
            if(s && SDL_RenderReadPixels(ren,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0 &&
               plat_write_png(p,s->pixels,dw_,dh_))
                fprintf(stderr,"lan: graphical mission complete -> %s\n",p);
            if(s)SDL_FreeSurface(s);
            clear_shot_done=1;
        }
      }
    }
    if(shot_pending){
        shot_pending=0;char p[1200],ts[64]="capture";time_t t=time(0);struct tm *tm=localtime(&t);
        if(tm)strftime(ts,sizeof ts,"%Y%m%d_%H%M%S",tm);
        static unsigned serial;int n=snprintf(p,sizeof p,"%sbugstar_%s_%llu_%u.png",g_shotdir,ts,(unsigned long long)SDL_GetTicks64(),++serial);
        if(n>0&&(size_t)n<sizeof p&&plat_write_png(p,pix,W,H)){
            say_toast("SCREENSHOT SAVED");fprintf(stderr,"SAVED %s\n",p);
#ifdef PC_ANDROID
            __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_CAPTURE","game screenshot saved %dx%d",W,H);
#endif
        }else{say_toast("SCREENSHOT FAILED - CHECK STORAGE");fprintf(stderr,"screenshot write failed\n");}
    }
    if(g_autoshot_path && g_autoshot_frame>=0 && pc_frames()>=g_autoshot_frame){
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,dw_,dh_,32,SDL_PIXELFORMAT_ARGB8888);
        if(s && SDL_RenderReadPixels(ren,NULL,SDL_PIXELFORMAT_ARGB8888,s->pixels,s->pitch)==0 && plat_write_png(g_autoshot_path,s->pixels,dw_,dh_)){ fprintf(stderr,"window shot %dx%d (draw %dx%d) -> %s\n",dw_,dh_,W,H,g_autoshot_path); }
        else fprintf(stderr,"window screenshot failed: %s\n",g_autoshot_path);
        if(s) SDL_FreeSurface(s); g_autoshot_frame=-1; g_autoshot_path=0; if(g_stop_after>=0 && (menu_open || pc_frames()>=g_stop_after)) pc_quit_now(); }
#ifdef PC_ANDROID
    // Measure rendering work only, before the potentially blocking VSync.
    // Do not classify launch, screenshots or menus as gameplay.
    if(t_freq&&mobile_governor_sample(&g_governor,governor_eligible,
        (SDL_GetPerformanceCounter()-render_begin)*1000.0/(double)t_freq)){
        const char *notice=g_governor.level==1?"AUTO: REDUCED DRAW SIZE":"AUTO: BATTERY PROFILE";
        say_toast_ms(notice,3500);
        __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_PERF","auto render level %d",g_governor.level);
    }
#endif
    SDL_RenderPresent(ren);
    if(!menu_open&&!g_paused_focus&&!g_bg)present_n++;
#ifdef PC_ANDROID
    if(!boot_logged&&!ui_only){ boot_logged=1; __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_BOOT","first rendered game frame %dx%d instance=%u",W,H,android_instance); }
#endif
    sim_vsync();
}
// ------------------------------------------------------------------------------------------------ input
static void pad_open(void){
    if(pad) return;
    for(int i=0;i<SDL_NumJoysticks();i++) if(SDL_IsGameController(i)){ pad=SDL_GameControllerOpen(i); if(pad){ pad_rumble_ok=SDL_GameControllerHasRumble(pad); fprintf(stderr,"gamepad: %s\n",SDL_GameControllerName(pad)); say_toast("GAMEPAD CONNECTED"); break; } }
}
static uint8_t kst[512]; static uint16_t g_lastkeys;

// ---- the on-screen touch pad: a Mega Drive style pad (drawn in pc_tpad.inc). Fingers are tracked here; read_keys ORs touch_keys() in; touch-to-mouse is switched off (hint in plat_open).
//   It is on for Android, and on the PC with --touch (a preview). It hides itself when a keyboard key or a gamepad button is used and comes back at the next touch (not with --touch).
//   MAPPING (the legend is in OPTIONS > TOUCH PAD > BUTTON LEGEND): pad B = GBA A, pad A = GBA B, pad C = GBA A, X = L, Y = R, Z = SELECT, START = START, MODE = the options menu.
//   3 BUTTON pad: no X Y Z; L and R are slim buttons at the top, MODE = SELECT, MENU is a small button at the top.
static void open_menu(void);
typedef struct { SDL_FingerID id; float x, y; int on; } TFing;
static TFing tfing[10];
static uint16_t touch_pending; // gameplay edges between consecutive input samples
static void touch_latch(uint16_t m){touch_pending|=m&0x03ff;}
static uint16_t touch_consume(uint16_t held){
    uint16_t m=(held|touch_pending)&0x03ff;
    touch_pending=0;
    // Simultaneous opposite directions cancel, including very short taps.
    if((m&0x30)==0x30)m&=~0x30;
    if((m&0xc0)==0xc0)m&=~0xc0;
    return m;
}
static void touch_release_all(void);
typedef struct { int cx, cy, r; } TGeo;      // centre and radius in pixels (the pad: the radius of its touch area)
static const int tl_base[TC_N]={140,52,52,50,50,36,36,36,52,40,40,40};           // radius in 1/100 of a unit
static const char *const tl_nm[TC_N]={"D-PAD","B","A","L","R","MODE","START","MENU","C","X","Y","Z"};
#include "pc_tpad.inc"
static int tl_o(void){ return dw_>=dh_ ? 0 : 1; }        // 0 landscape, 1 portrait
static int t_u(void){ int m=dw_<dh_?dw_:dh_; int u=tl_o()?m/7:m/6; return u<12?12:u; }
static int tg_on(void){ return g_touch && !g_thide; }
static int tg_vis(int i){ if(ted_on) return 1; if(i==TC_L||i==TC_R||i==TC_MENU) return !g_t6; if(i==TC_X||i==TC_Y||i==TC_Z) return g_t6; return 1; }
static int tg_kind(int i){ return i==TC_DPAD?0 : (i==TC_A||i==TC_B||i==TC_C||i==TC_X||i==TC_Y||i==TC_Z)?1 : 2; }       // 0 D-pad, 1 round button, 2 pill
static uint16_t tg_bits(int i){ switch(i){ case TC_A: case TC_C: return 1<<0; case TC_B: return 1<<1; case TC_X: case TC_L: return 1<<9; case TC_Y: case TC_R: return 1<<8; case TC_Z: return 1<<2;
    case TC_SEL: return g_t6 ? (1<<15) : (1<<2); case TC_STA: return 1<<3; case TC_MENU: return 1<<15; } return 0; }       // GBA key bits; bit 15 = the options menu
static void tl_default(int o, int i, int *x, int *y){
    int u=t_u(), w=dw_, h=dh_; int fx, fy;
    if(!o){ fx=w-u*305/100; fy=h-u*170/100;
        switch(i){
        case TC_DPAD: *x=u*205/100; *y=h-u*215/100; break;
        case TC_A: *x=fx; *y=fy; break;                         case TC_B: *x=fx-u*160/100; *y=fy+u*24/100; break;      case TC_C: *x=fx+u*160/100; *y=fy-u*24/100; break;
        case TC_X: *x=fx-u*155/100; *y=fy-u*111/100; break;     case TC_Y: *x=fx+u*5/100; *y=fy-u*135/100; break;        case TC_Z: *x=fx+u*165/100; *y=fy-u*159/100; break;
        case TC_SEL: *x=w*43/100-u*90/100; *y=h-u*55/100; break; case TC_STA: *x=w*43/100+u*90/100; *y=h-u*55/100; break;
        case TC_L: *x=u*13/10; *y=u*6/10; break;                case TC_R: *x=w-u*13/10; *y=u*6/10; break;               default: *x=w/2; *y=u/2; break; } }
    else { fx=w-u*195/100; fy=h-u*330/100;
        switch(i){
        case TC_DPAD: *x=u*160/100; *y=h-u*340/100; break;
        case TC_A: *x=fx; *y=fy; break;                         case TC_B: *x=fx-u*112/100; *y=fy+u*19/100; break;      case TC_C: *x=fx+u*112/100; *y=fy-u*19/100; break;
        case TC_X: *x=fx-u*108/100; *y=fy-u*118/100; break;     case TC_Y: *x=fx+u*4/100; *y=fy-u*134/100; break;        case TC_Z: *x=fx+u*116/100; *y=fy-u*150/100; break;
        case TC_SEL: *x=w/2-u*100/100; *y=h-u*105/100; break;   case TC_STA: *x=w/2+u*100/100; *y=h-u*105/100; break;
        case TC_L: *x=u*11/10; *y=h-u*58/10; break;             case TC_R: *x=w-u*11/10; *y=h-u*58/10; break;            default: *x=w/2; *y=u/2; break; } }
}
static void tg_ext_r(int i, int r, int *hw, int *hh){      // half size of what is drawn (and where a finger counts) for a button of radius r
    int k=tg_kind(i);
    if(k==0){ *hw=*hh=(int)(r*0.92f*1.30f); } else if(k==1){ *hw=*hh=(int)(r*1.17f); } else { *hw=(int)(r*1.55f+r*0.2f); *hh=(int)(r*0.6f+r*0.2f); } }
static void tl_geo(TGeo *g){
    int o=tl_o(), u=t_u(), sc=o?88:100;
    for(int i=0;i<TC_N;i++){ TPos *p=&g_tl[o][i]; int x,y;
        if(p->set){ x=(int)((long)p->x*dw_/1000); y=(int)((long)p->y*dh_/1000); } else tl_default(o,i,&x,&y);
        int s=p->s?p->s:100; int k=(i==TC_DPAD?(o?90:100):sc); g[i].r=(int)((long)u*tl_base[i]/100*s/100*k/100);
        { int hw,hh; if(g[i].r<1)g[i].r=1; tg_ext_r(i,g[i].r,&hw,&hh);
          // A saved oversized layout must still be reachable in split-screen.
          int limit=dw_<dh_?dw_:dh_; if(limit<1)limit=1;
          if(hw*2>dw_ || hh*2>dh_){ int nr=limit/4; if(nr<1)nr=1; if(g[i].r>nr)g[i].r=nr; tg_ext_r(i,g[i].r,&hw,&hh); }
          if(2*hw<=dw_){ if(x<hw)x=hw; if(x>dw_-hw)x=dw_-hw; }else x=dw_/2;
          if(2*hh<=dh_){ if(y<hh)y=hh; if(y>dh_-hh)y=dh_-hh; }else y=dh_/2; }      // a button never leaves the screen
        g[i].cx=x; g[i].cy=y; }
}
static void tg_ext(const TGeo *g, int i, int *hw, int *hh){ tg_ext_r(i,g[i].r,hw,hh); }
static int tg_pick(const TGeo *g, int px, int py){       // the round button or pill under a finger (the nearest one), or -1
    int best=-1; float bs=1e30f;
    for(int i=1;i<TC_N;i++){ if(!tg_vis(i)) continue; float dx=(float)(px-g[i].cx), dy=(float)(py-g[i].cy), r=(float)g[i].r, sc;
        if(tg_kind(i)==1){ if(dx*dx+dy*dy>=r*1.32f*r*1.32f) continue; sc=(dx*dx+dy*dy)/(r*r); }
        else { float hw=r*1.55f+r*0.45f, hh=r*0.575f+r*0.5f; if(fabsf(dx)>hw||fabsf(dy)>hh) continue; sc=(dx*dx)/(r*1.55f*r*1.55f)+(dy*dy)/(r*0.575f*r*0.575f); }
        if(sc<bs){ bs=sc; best=i; } }
    return best; }
static uint32_t tg_state(uint16_t *dirs){       // every finger: the bit mask of the pressed buttons (1<<TC_...) and the D-pad directions as GBA key bits
    int first=0;
    while(first<10 && !tfing[first].on)first++;
    if(first==10){ *dirs=0; return 0; }
    TGeo g[TC_N]; tl_geo(g); uint32_t el=0; uint16_t dm=0;
    for(int f=first;f<10;f++){ if(!tfing[f].on) continue; int px=(int)(tfing[f].x*dw_), py=(int)(tfing[f].y*dh_);
        int dx=px-g[TC_DPAD].cx, dy=py-g[TC_DPAD].cy, R=g[TC_DPAD].r, dz=R/6;
        if((long)dx*dx+(long)dy*dy < (long)R*R && (abs(dx)>dz || abs(dy)>dz)){
            if(abs(dx)*10 > abs(dy)*4) dm|= dx>0 ? 1<<4 : 1<<5;
            if(abs(dy)*10 > abs(dx)*4) dm|= dy>0 ? 1<<7 : 1<<6; }
        else { int b=tg_pick(g,px,py); if(b>=0) el|=1u<<b; } }
    *dirs=dm; return el; }
static uint16_t tg_keys(uint32_t el, uint16_t dirs){ uint16_t m=dirs; for(int i=1;i<TC_N;i++) if(el>>i&1) m|=tg_bits(i); return m; }
static uint16_t t_hit(int px, int py){        // what one finger at (px,py) presses: GBA key bits, plus bit 15 = the options menu
    TGeo g[TC_N]; tl_geo(g); uint16_t m=0;
    int dx=px-g[TC_DPAD].cx, dy=py-g[TC_DPAD].cy, R=g[TC_DPAD].r, dz=R/6;
    if((long)dx*dx+(long)dy*dy < (long)R*R && (abs(dx)>dz || abs(dy)>dz)){
        if(abs(dx)*10 > abs(dy)*4) m|= dx>0 ? 1<<4 : 1<<5;
        if(abs(dy)*10 > abs(dx)*4) m|= dy>0 ? 1<<7 : 1<<6; }
    else { int b=tg_pick(g,px,py); if(b>=0) m|=tg_bits(b); }
    return m; }
#ifdef PC_ANDROID
static SDL_Haptic *t_hap; static int t_hap_try;
static void t_buzz(void){ if(!g_thaptic) return; if(!t_hap_try){ t_hap_try=1; if(SDL_InitSubSystem(SDL_INIT_HAPTIC)==0 && SDL_NumHaptics()>0){ t_hap=SDL_HapticOpen(0); if(t_hap && SDL_HapticRumbleInit(t_hap)!=0){ SDL_HapticClose(t_hap); t_hap=0; } } }
    if(t_hap) SDL_HapticRumblePlay(t_hap,0.5f,22); }
#else
static void t_buzz(void){}
#endif
static uint16_t touch_keys(void){
    static uint32_t pe; static uint16_t pd;
    if(ted_on||menu_open||g_bg||!tg_on()){pe=0;pd=0;touch_pending=0;return 0;}
    uint16_t d;uint32_t el=tg_state(&d);
    if((el&~pe)||(d&~pd)||touch_pending)t_buzz();
    pe=el;pd=d;
    return touch_consume(tg_keys(el,d));
}
static void ted_touch(const SDL_Event *e);
static void touch_event(const SDL_Event *e){
    // A surface can temporarily be 0x0 during rotation or backgrounding.
    // The editor must obey this guard too (it divides by drawable size).
    if(!g_touch||g_bg||dw_<=0||dh_<=0)return;
    if(g_paused_focus){touch_release_all();return;}
#ifdef PC_ANDROID
    // SDL can report a changed surface before its size event is dequeued.
    // Discard touches against old drawable dimensions until the next draw.
    int actual_w,actual_h;
    if(SDL_GetRendererOutputSize(ren,&actual_w,&actual_h)!=0||actual_w!=dw_||actual_h!=dh_){
        touch_release_all();pad_report_visible=0;return;
    }
#endif
    if(e->type==SDL_FINGERDOWN) g_thide=0;      // a finger brings the pad back
    if(ted_on){ ted_touch(e); return; }
    if(g_thide||g_bg||dw_<=0||dh_<=0) return;
    if(menu_open){ touch_release_all(); if(e->type==SDL_FINGERDOWN)touch_menu_input((int)(e->tfinger.x*dw_),(int)(e->tfinger.y*dh_));return; }
    int k=-1, fr=-1; for(int i=0;i<10;i++){ if(tfing[i].on && tfing[i].id==e->tfinger.fingerId) k=i; if(!tfing[i].on && fr<0) fr=i; }
    if(e->type==SDL_FINGERUP){ if(k>=0) tfing[k].on=0; return; }
    if(k<0){ if(fr<0||e->type!=SDL_FINGERDOWN) return; k=fr; tfing[k].id=e->tfinger.fingerId; tfing[k].on=1; }
    tfing[k].x=e->tfinger.x; tfing[k].y=e->tfinger.y;
    if(e->type!=SDL_FINGERDOWN) return;
    uint16_t m=t_hit((int)(e->tfinger.x*dw_),(int)(e->tfinger.y*dh_));
    if(m&(1<<15)){ touch_release_all();open_menu();return; }
    // A DOWN followed by UP before the next game tick must still count
    // once. Held fingers continue to use the live multitouch state.
    touch_latch(m);
}
static void tl_outline(int x, int y, int w, int h, int t, uint32_t col){ rect_fill(x,y,w,t,col,255); rect_fill(x,y+h-t,w,t,col,255); rect_fill(x,y,t,h,col,255); rect_fill(x+w-t,y,t,h,col,255); }
// Primitive pad shares the exact layout/hit areas with the detailed pad.
// No per-button textures, CPU shading loops, or allocations are required.
static int simple_pad(void){
    if(tg_failed)return 1;
#ifdef PC_ANDROID
    if(current_budget().simple)return 1;
#endif
    return C.pad_style==1;
}
static void simple_pad_draw(const TGeo *g,uint32_t el,uint16_t dirs,int a){
    int saved=gs_;
    int r=g[0].r,cx=g[0].cx,cy=g[0].cy,b=r/3;
    if(b<1)b=1;
    rect_fill(cx-b,cy-r,2*b,2*r,0x26354E,a);
    rect_fill(cx-r,cy-b,2*r,2*b,0x26354E,a);
    static const int dx[4]={0,0,-1,1},dy[4]={-1,1,0,0},bits[4]={1<<6,1<<7,1<<5,1<<4};
    static const char *const names[4]={"^","V","<",">"};
    gs_=b/4;if(gs_<1)gs_=1;
    for(int j=0;j<4;j++){
        int x=cx+dx[j]*(r-b),y=cy+dy[j]*(r-b);
        if(dirs&bits[j])rect_fill(x-b,y-b,2*b,2*b,0x469ECA,a);
        text_at(x-text_w(names[j])/2,y-3*gs_,names[j],0xFFFFFF);
    }
    for(int i=1;i<TC_N;i++)if(tg_vis(i)){
        int hw,hh;tg_ext(g,i,&hw,&hh);if(hw<1)hw=1;if(hh<1)hh=1;
        int x=g[i].cx,y=g[i].cy,pr=(el>>i)&1;
        rect_fill(x-hw,y-hh,2*hw,2*hh,pr?0x427FB5:0x26354E,a);
        // Use conventional game-action labels rather than the Mega Pad's
        // reversed A/B legend, with the underlying input mapping unchanged.
        static const char *const lab[TC_N]={"","A","B","L","R","MODE","START","MENU","A","L","R","SEL"};
        const char *name=(i==TC_SEL&&!g_t6)?"SEL":lab[i];
        int len=(int)strlen(name);gs_=hh/4;int fit=(2*hw)/(4*len);
        if(gs_>fit)gs_=fit;if(gs_<1)gs_=1;
        text_at(x-text_w(name)/2,y-3*gs_,name,0xFFFFFF);
    }
    gs_=saved;
}
static void tl_draw(uint32_t el, uint16_t dirs, int sel, int edit){        // edit: brighter (the editor shows every button even at a low opacity) and the picked one is outlined
    TGeo g[TC_N]; tl_geo(g); int a=g_talpha*255/100; if(edit&&a<170) a=170; int ap=a*5/4; if(ap>255) ap=255;
    if(simple_pad()){simple_pad_draw(g,el,dirs,a);goto outlines;}
    tg_stamp++; int u=t_u();
    // the plate under the round buttons
    { int x0=1<<30,y0=1<<30,x1=-(1<<30),y1=-(1<<30); for(int i=1;i<TC_N;i++) if(tg_kind(i)==1 && tg_vis(i)){ int hw,hh; tg_ext(g,i,&hw,&hh); if(g[i].cx-hw<x0) x0=g[i].cx-hw; if(g[i].cy-hh<y0) y0=g[i].cy-hh; if(g[i].cx+hw>x1) x1=g[i].cx+hw; if(g[i].cy+hh>y1) y1=g[i].cy+hh; }
        if(x1>x0){ int pad=g[TC_A].r*40/100; int vw=x1-x0+2*pad, vh=y1-y0+2*pad; vw=(vw+23)/24*24; vh=(vh+23)/24*24; int th=(int)(vh/0.776f), tw=(int)(vw+0.224f*th); tw=(tw+7)/8*8; th=(th+7)/8*8;
            tg_blit(tg_get(TG_PLATE,0,0,tw,th,0),(x0+x1)/2,(y0+y1)/2,tw,th,a); } }
    // the D-pad
    { int Rv=(int)(g[TC_DPAD].r*0.92f), S=(int)(Rv*2.9f); S+=S&1; tg_blit(tg_get(TG_DPAD,0,0,S,S,0),g[TC_DPAD].cx,g[TC_DPAD].cy,S,S,a);
        static const struct { int bit, dir; } D[4]={{1<<6,0},{1<<7,1},{1<<5,2},{1<<4,3}};
        for(int k=0;k<4;k++) if(dirs&D[k].bit) tg_blit(tg_get(TG_ARM,D[k].dir,0,S,S,0),g[TC_DPAD].cx,g[TC_DPAD].cy,S,S,ap); }
    // the word mark and the stripe, centred above START and MODE
    { int hp=u*60/100; int lw=(int)(hp*3.95f); int cx=(g[TC_SEL].cx+g[TC_STA].cx)/2; int top=g[TC_SEL].cy<g[TC_STA].cy?g[TC_SEL].cy:g[TC_STA].cy; int cy=top-(int)(g[TC_STA].r*0.575f)-hp/2-u*8/100;
        tg_blit(tg_get(TG_LOGO,0,0,lw,hp,0),cx,cy,lw,hp,a); }
    // the pills and the round buttons
    for(int i=1;i<TC_N;i++){ if(!tg_vis(i)) continue; int pr=(el>>i)&1; int r=g[i].r;
        if(tg_kind(i)==1){ int S=(int)(r*2.6f+0.5f); S+=S&1; tg_blit(tg_get(TG_DISC,i,pr,S,S,0),g[i].cx,g[i].cy,S,S,pr?ap:a); }
        else { int hp=(int)(r*1.15f+0.5f), pw=(int)(r*3.1f+0.5f), w=pw+hp, h=(int)(hp*2.1f+0.5f); w+=w&1; h+=h&1; tg_blit(tg_get(TG_PILL,i,pr,w,h,hp),g[i].cx,g[i].cy,w,h,pr?ap:a); } }
    // If any decorative allocation failed, show all controls immediately
    // rather than leaving a button invisible until the next frame.
    if(tg_failed)simple_pad_draw(g,el,dirs,a);
outlines:
    if(edit){ int hw,hh; for(int i=0;i<TC_N;i++){ if(!tg_vis(i)) continue; tg_ext(g,i,&hw,&hh); int ov=(ted_ovm>>i)&1; tl_outline(g[i].cx-hw,g[i].cy-hh,2*hw,2*hh,ov?2:1,ov?0xFF4040:0x8890C8); } }
    if(sel>=0 && sel<TC_N){ int hw,hh; tg_ext(g,sel,&hw,&hh); int t=t_u()/40; if(t<2) t=2; tl_outline(g[sel].cx-hw-t,g[sel].cy-hh-t,2*hw+2*t,2*hh+2*t,t,0xFFD23C); }
}
static void touch_draw(void){
    if(ted_on||menu_open||!tg_on()||g_bg||g_paused_focus){
#ifdef PC_ANDROID
        pad_report_visible=0;
#endif
        return;
    }
    uint16_t d; uint32_t el=tg_state(&d); tl_draw(el,d,-1,0);
#ifdef PC_ANDROID
    // Log only when the actual options-button geometry changes. No input or
    // personal information is recorded. CI uses this to send genuine taps.
    static int lw,lh,lx=-1,ly=-1;
    TGeo g[TC_N];tl_geo(g);int i=g_t6?TC_SEL:TC_MENU;
    if(!pad_report_visible||lw!=dw_||lh!=dh_||lx!=g[i].cx||ly!=g[i].cy){
        pad_report_visible=1;lw=dw_;lh=dh_;lx=g[i].cx;ly=g[i].cy;
        __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_PAD","mode w=%d h=%d x=%d y=%d epoch=%u instance=%u",lw,lh,lx,ly,++pad_report_epoch,android_instance);
    }
#endif
}

// ---- the layout editor. EVERY button is on its own: tap one to pick it (yellow outline), drag it to move, pinch with a second finger (or the - + buttons) to resize THAT button only,
//      the arrows nudge it a little. Opacity is shared. Landscape and portrait are separate layouts. SNAP puts the centres on a grid. A button cannot leave the screen; buttons that
//      overlap are outlined in red and named in the panel. All twelve buttons show in the editor (the 3 button and the 6 button pad), so each can be placed whichever pad is on.
static int ted_sel=-1, ted_drag=-1, ted_ox, ted_oy, ted_py=-1; static SDL_FingerID ted_fid;
static int ted_pinch, ted_ax, ted_ay, ted_bx, ted_by, ted_s0; static float ted_d0; static SDL_FingerID ted_pf;
static void touch_release_all(void){
    memset(tfing,0,sizeof tfing);touch_pending=0;
    ted_drag=-1;ted_pinch=0;
}
enum { TA_SMALLER=1, TA_BIGGER, TA_LESS, TA_MORE, TA_RESETONE, TA_RESETALL, TA_DONE, TA_NL, TA_NU, TA_ND, TA_NR, TA_SNAP };
typedef struct { int x, y, w, h, act; const char *t; } TedB;
typedef struct { int x, y, w, h, gs, n; TedB b[14]; } TedP;
static int ted_hits(const TGeo *g, int x, int y, int w, int h, int i){ int hw,hh; tg_ext(g-i,i,&hw,&hh); return g->cx+hw>x && g->cx-hw<x+w && g->cy+hh>y && g->cy-hh<y+h; }
static uint32_t ted_overlaps(const TGeo *g){      // the buttons that overlap another one (bit per TC_ number)
    uint32_t m=0; for(int i=0;i<TC_N;i++) for(int j=i+1;j<TC_N;j++){ int aw,ah,bw,bh; tg_ext(g,i,&aw,&ah); tg_ext(g,j,&bw,&bh); aw=aw*9/10; ah=ah*9/10; bw=bw*9/10; bh=bh*9/10;
        if(abs(g[i].cx-g[j].cx)<aw+bw && abs(g[i].cy-g[j].cy)<ah+bh){ m|=(1u<<i)|(1u<<j); } }
    return m; }
static int ted_grid(void){ int g=t_u()/4; return g<4?4:g; }
static void ted_panel(TedP *p, const TGeo *g){
    // The full panel needs 108 glyph units horizontally and 90 vertically.
    // On tiny split-screen surfaces offer a safe exit instead of offscreen
    // editor buttons. Normal phone windows keep all editing commands.
    if(dw_<108||dh_<90){
        int w=dw_>0?dw_:1,h=dh_>0?dh_:1;
        int bh=h<32?h:32;
        *p=(TedP){.x=0,.y=h-bh,.w=w,.h=bh,.gs=1,.n=1,
            .b={{0,h-bh,w,bh,TA_DONE,"DONE"}}};
        return;
    }
    int m=dw_<dh_?dw_:dh_,gs=m/150;
    if(gs<1)gs=1;if(gs>8)gs=8;
    if(gs>dw_/108)gs=dw_/108;
    if(gs>dh_/90)gs=dh_/90;
    int pw=100*gs,rh=12*gs,ph=7*rh+2*gs,px=(dw_-pw)/2;
    int lo=2*gs, hi=dh_-ph-2*gs; if(hi<lo) hi=lo;
    int pref = tl_o()==0 ? (dh_-ph)/2 : dh_/12; if(pref<lo) pref=lo; if(pref>hi) pref=hi;
    int best=-1; int64_t bestc=INT64_MAX; // long is 32-bit on ARMv7/x86
    if(ted_py>=lo && ted_py<=hi){ int64_t c=0; for(int i=0;i<TC_N;i++) if(ted_hits(&g[i],px,ted_py,pw,ph,i)) c+= i==ted_sel?1000:1; if(c==0) best=ted_py; }
    if(best<0){ for(int y=lo;y<=hi;y+=gs*2){ int64_t c=0; for(int i=0;i<TC_N;i++) if(ted_hits(&g[i],px,y,pw,ph,i)) c+= i==ted_sel?1000:1; c=c*100000+(y>=pref?y-pref:pref-y); if(c<bestc){ bestc=c; best=y; } } }
    if(best<0) best=pref; ted_py=best;
    p->x=px; p->y=best; p->w=pw; p->h=ph; p->gs=gs; int n=0, y0=best+gs+rh*2;
    int bw=10*gs, bx2=px+pw-2*gs-bw, bx1=bx2-bw-20*gs;       // [ - ] value [ + ] at the right of a row
    p->b[n++]=(TedB){bx1,y0+gs,bw,rh-2*gs,TA_SMALLER,"-"}; p->b[n++]=(TedB){bx2,y0+gs,bw,rh-2*gs,TA_BIGGER,"+"};
    { int nb=9*gs, x=px+pw-2*gs-4*nb-3*gs; static const int ac[4]={TA_NL,TA_NU,TA_ND,TA_NR}; static const char *const al[4]={"<","^","V",">"};       // nudge arrows
      for(int k=0;k<4;k++) p->b[n++]=(TedB){x+k*(nb+gs),y0+rh+gs,nb,rh-2*gs,ac[k],al[k]}; }
    p->b[n++]=(TedB){bx1,y0+rh*2+gs,bw,rh-2*gs,TA_LESS,"-"}; p->b[n++]=(TedB){bx2,y0+rh*2+gs,bw,rh-2*gs,TA_MORE,"+"};
    int hw=(pw-6*gs)/2;
    p->b[n++]=(TedB){px+2*gs,y0+rh*3+gs,hw,rh-2*gs,TA_SNAP,g_tsnap?"SNAP: ON":"SNAP: OFF"}; p->b[n++]=(TedB){px+4*gs+hw,y0+rh*3+gs,hw,rh-2*gs,TA_RESETONE,"RESET THIS"};
    p->b[n++]=(TedB){px+2*gs,y0+rh*4+gs,hw,rh-2*gs,TA_RESETALL,"RESET ALL"}; p->b[n++]=(TedB){px+4*gs+hw,y0+rh*4+gs,hw,rh-2*gs,TA_DONE,"DONE"}; p->n=n;
}
static void ted_pin(int i){ TPos *p=&g_tl[tl_o()][i]; if(p->set) return; TGeo g[TC_N]; tl_geo(g); p->x=g[i].cx*1000/dw_; p->y=g[i].cy*1000/dh_; p->set=1; if(!p->s) p->s=100; }
static void ted_put(int i, int cx, int cy){      // put button i's centre at (cx,cy): snapped to the grid if SNAP is on, and kept on the screen
    TGeo g[TC_N]; tl_geo(g); int rx, ry; tg_ext(g,i,&rx,&ry);
    if(g_tsnap){ int gr=ted_grid(); cx=(cx+gr/2)/gr*gr; cy=(cy+gr/2)/gr*gr; }
    if(2*rx<dw_){ if(cx<rx) cx=rx; if(cx>dw_-rx) cx=dw_-rx; } else cx=dw_/2; if(2*ry<dh_){ if(cy<ry) cy=ry; if(cy>dh_-ry) cy=dh_-ry; } else cy=dh_/2;
    TPos *p=&g_tl[tl_o()][i]; p->set=1; p->x=cx*1000/dw_; p->y=cy*1000/dh_; if(!p->s) p->s=100; }
static void ted_clamp(int i){ TGeo g[TC_N]; tl_geo(g); ted_put(i,g[i].cx,g[i].cy); }
static void ted_setsize(int i, int s){ TPos *p=&g_tl[tl_o()][i]; ted_pin(i); p->s=s<30?30:s>300?300:s; ted_clamp(i); }
static void ted_open(void){ touch_release_all(); ted_on=1; ted_sel=-1; ted_drag=-1; ted_pinch=0; ted_py=-1; say_toast("DRAG THE BUTTONS"); }
static void ted_close(void){ ted_on=0; ted_sel=-1; ted_drag=-1; ted_pinch=0; cfg_save(); say_toast("TOUCH PAD SAVED"); }
static void ted_key(SDL_Keycode k){ if(k==SDLK_ESCAPE||k==SDLK_AC_BACK) ted_close(); }
static void ted_act(int act){
    int o=tl_o(); TPos *p = ted_sel>=0 ? &g_tl[o][ted_sel] : 0;
    switch(act){
    case TA_SMALLER: case TA_BIGGER: if(p) ted_setsize(ted_sel,(p->s?p->s:100)+(act==TA_BIGGER?5:-5)); break;
    case TA_NL: case TA_NU: case TA_ND: case TA_NR: if(p){ TGeo g[TC_N]; tl_geo(g); int st=g_tsnap?ted_grid():(t_u()/30<2?2:t_u()/30); int dx=act==TA_NL?-st:act==TA_NR?st:0, dy=act==TA_NU?-st:act==TA_ND?st:0; ted_put(ted_sel,g[ted_sel].cx+dx,g[ted_sel].cy+dy); } break;
    case TA_LESS: case TA_MORE: { int a=g_talpha+(act==TA_MORE?5:-5); g_talpha=a<5?5:a>100?100:a; } break;
    case TA_SNAP: g_tsnap=!g_tsnap; break;
    case TA_RESETONE: if(p) memset(p,0,sizeof *p); break;
    case TA_RESETALL: memset(g_tl[o],0,sizeof g_tl[o]); g_talpha=80; ted_sel=-1; break;
    case TA_DONE: ted_close(); break; }
}
static void ted_pinch_apply(void){ float dx=(float)(ted_ax-ted_bx), dy=(float)(ted_ay-ted_by); float d=sqrtf(dx*dx+dy*dy); if(d<1) d=1; if(ted_sel>=0) ted_setsize(ted_sel,(int)(ted_s0*d/ted_d0+0.5f)); }
static void ted_touch(const SDL_Event *e){
    int x=(int)(e->tfinger.x*dw_), y=(int)(e->tfinger.y*dh_); TGeo g[TC_N]; tl_geo(g); SDL_FingerID id=e->tfinger.fingerId;
    if(e->type==SDL_FINGERUP){ if(ted_pinch && id==ted_pf) ted_pinch=0; if(ted_drag>=0 && id==ted_fid){ ted_drag=-1; ted_pinch=0; } return; }
    if(e->type==SDL_FINGERMOTION){
        if(ted_drag>=0 && id==ted_fid){ ted_ax=x; ted_ay=y; if(ted_pinch) ted_pinch_apply(); else ted_put(ted_drag,x+ted_ox,y+ted_oy); }
        else if(ted_pinch && id==ted_pf){ ted_bx=x; ted_by=y; ted_pinch_apply(); }
        return; }
    if(e->type!=SDL_FINGERDOWN) return;
    if(ted_drag>=0){ if(!ted_pinch && id!=ted_fid && ted_sel>=0){ ted_pinch=1; ted_pf=id; ted_bx=x; ted_by=y; float dx=(float)(ted_ax-x), dy=(float)(ted_ay-y); ted_d0=sqrtf(dx*dx+dy*dy); if(ted_d0<20) ted_d0=20; ted_s0=g_tl[tl_o()][ted_sel].s?g_tl[tl_o()][ted_sel].s:100; } return; }
    TedP pn; ted_panel(&pn,g);
    if(pn.n==1){if(x>=pn.x&&x<pn.x+pn.w&&y>=pn.y&&y<pn.y+pn.h)ted_act(TA_DONE);return;}
    if(x>=pn.x && x<pn.x+pn.w && y>=pn.y && y<pn.y+pn.h){ for(int i=0;i<pn.n;i++){ TedB *b=&pn.b[i]; if(x>=b->x && x<b->x+b->w && y>=b->y && y<b->y+b->h){ ted_act(b->act); break; } } return; }
    int hit=tg_pick(g,x,y);
    if(hit<0){ long ex=x-g[0].cx, ey=y-g[0].cy; if(ex*ex+ey*ey<(long)g[0].r*g[0].r) hit=0; }
    if(hit>=0){ ted_sel=hit; ted_drag=hit; ted_fid=id; ted_ox=g[hit].cx-x; ted_oy=g[hit].cy-y; ted_ax=x; ted_ay=y; ted_pinch=0; ted_pin(hit); }
}
static void ted_draw(void){
    TGeo g[TC_N]; tl_geo(g); TedP pn; ted_panel(&pn,g); int gs=pn.gs, saved=gs_; ted_ovm=ted_overlaps(g);
    rect_fill(0,0,dw_,dh_,0x000000,120);
    if(pn.n==1){
        gs_=1;
        tm_fit(2,2,dw_-4,"ENLARGE WINDOW TO EDIT",0xFFFFFF);
        rect_fill(pn.x,pn.y,pn.w,pn.h,0x2E8B3A,255);
        tm_fit(pn.w>16?(pn.w-16)/2:0,pn.y+(pn.h-6)/2,pn.w,"DONE",0xFFFFFF);
        gs_=saved;return;
    }
    if(g_tsnap){ int gr=ted_grid(); for(int xx=gr;xx<dw_;xx+=gr) rect_fill(xx,0,1,dh_,0x8890C8,28); for(int yy=gr;yy<dh_;yy+=gr) rect_fill(0,yy,dw_,1,0x8890C8,28); }
    tl_draw(0,0,ted_sel,1);
    gs_=gs; rect_fill(pn.x,pn.y,pn.w,pn.h,0x0B1030,242); rect_fill(pn.x,pn.y,pn.w,gs,0xFFD23C,255); rect_fill(pn.x,pn.y+pn.h-gs,pn.w,gs,0xFFD23C,255);
    int rh=12*gs, y=pn.y+gs; char b[64]; int land=tl_o()==0;
    tm_fit(pn.x+2*gs,y+rh/2-3*gs,pn.w-4*gs,land?"TOUCH PAD: LANDSCAPE":"TOUCH PAD: PORTRAIT",0xFFD23C); y+=rh;
    if(ted_sel>=0 && (ted_ovm>>ted_sel&1)){ int n=0; snprintf(b,sizeof b,"OVERLAPS:"); for(int j=0;j<TC_N && n<3;j++) if(j!=ted_sel){ int aw,ah,bw,bh; tg_ext(g,ted_sel,&aw,&ah); tg_ext(g,j,&bw,&bh); aw=aw*9/10; ah=ah*9/10; bw=bw*9/10; bh=bh*9/10;
            if(abs(g[ted_sel].cx-g[j].cx)<aw+bw && abs(g[ted_sel].cy-g[j].cy)<ah+bh){ size_t l=strlen(b); snprintf(b+l,sizeof b-l," %s",tl_nm[j]); n++; } }
        tm_fit(pn.x+2*gs,y+rh/2-3*gs,pn.w-4*gs,b,0xFF6060); }
    else tm_fit(pn.x+2*gs,y+rh/2-3*gs,pn.w-4*gs,"DRAG MOVE  PINCH SIZE",0xA8B4F0);
    y+=rh;
    snprintf(b,sizeof b,"SIZE: %s",ted_sel>=0?tl_nm[ted_sel]:"NONE"); text_at(pn.x+2*gs,y+rh/2-3*gs,b,ted_sel>=0?0xFFFFFF:0x8890C8);
    int ssz=ted_sel>=0?(g_tl[tl_o()][ted_sel].s?g_tl[tl_o()][ted_sel].s:100):0;
    if(ted_sel>=0){ snprintf(b,sizeof b,"%d%%",ssz); text_at(pn.b[0].x+pn.b[0].w+(pn.b[1].x-pn.b[0].x-pn.b[0].w-text_w(b))/2,y+rh/2-3*gs,b,0xFFFFFF); } y+=rh;
    text_at(pn.x+2*gs,y+rh/2-3*gs,"NUDGE",ted_sel>=0?0xFFFFFF:0x8890C8); y+=rh;
    text_at(pn.x+2*gs,y+rh/2-3*gs,"OPACITY",0xFFFFFF); snprintf(b,sizeof b,"%d%%",g_talpha); text_at(pn.b[6].x+pn.b[6].w+(pn.b[7].x-pn.b[6].x-pn.b[6].w-text_w(b))/2,y+rh/2-3*gs,b,0xFFFFFF);
    for(int i=0;i<pn.n;i++){ TedB *t=&pn.b[i]; int dis=(ted_sel<0 && (t->act==TA_SMALLER||t->act==TA_BIGGER||t->act==TA_RESETONE||(t->act>=TA_NL&&t->act<=TA_NR)));
        rect_fill(t->x,t->y,t->w,t->h,dis?0x252C50:(t->act==TA_DONE?0x2E8B3A:(t->act==TA_SNAP&&g_tsnap)?0x2E7A8B:0x2A3A9A),255); text_at(t->x+(t->w-text_w(t->t))/2,t->y+(t->h-6*gs)/2,t->t,dis?0x6E78A8:0xFFFFFF); }
    gs_=saved; }
static int bounded_key_down(int c,int count,const uint8_t *keys,const uint8_t *cached){
    if(c<=0)return 0;
    return (keys&&c<count&&keys[c])||(cached&&c<512&&cached[c]);
}
// Keyboard, controller and mouse presses can start and end between two
// gameplay samples, especially after a long frame. Deliver each tap once.
static uint16_t pending_keys, pending_mouse, blocked_keys;
static void pointer_reset(void){
    pc_mouse_x=pc_mouse_y=-1;
    pc_mouse_b=pc_mouse_wheel=0;
    pending_mouse=0;
}
static void input_reset(void){
    memset(kst,0,sizeof kst);
    pointer_reset();touch_release_all();
    pending_keys=blocked_keys=0;
}
static int scale_pointer(int x,int logical,int drawable){
    if(logical<=0 || drawable<=0 || x<0 || x>=logical)return -1;
    return (int)((int64_t)x*drawable/logical);
}
static uint16_t sample_actions(uint16_t held){
    blocked_keys&=held;
    uint16_t down=(held&~blocked_keys)|pending_keys;
    pending_keys=0;
    return down;
}
static uint16_t physical_keys(void){
    uint16_t down=0;int nk=0;const Uint8 *ks=SDL_GetKeyboardState(&nk);
    for(int b=0;b<NB;b++)for(int sl=0;sl<2;sl++)
        if(bounded_key_down(C.kb[b][sl],nk,ks,kst))down|=1<<b;
    if(pad){
        for(int b=0;b<NB;b++) if(SDL_GameControllerGetButton(pad,C.pad[b])) down|=1<<b;
        int dz=C.deadzone*32767/100; int lx=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX), ly=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTY);
        if(lx>dz) down|=1<<4; if(lx<-dz) down|=1<<5; if(ly<-dz) down|=1<<6; if(ly>dz) down|=1<<7;
        if(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>16000) down|=1<<8; if(SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>16000) down|=1<<9;
    }
    return down;
}
static uint16_t read_keys(void){
    uint16_t down=sample_actions(physical_keys())|pending_mouse; pending_mouse=0;
    if(C.mouse && !menu_open && pc_mouse_x>=0){ if(pc_mouse_b&1) down|=1; if(pc_mouse_b&2) down|=2; }
    if(C.mouse && !menu_open && pc_mouse_wheel){ if(pc_mouse_wheel>0){ down|=1<<6; pc_mouse_wheel--; } else { down|=1<<7; pc_mouse_wheel++; } }
    down|=touch_keys();
    if((down&(1<<4))&&(down&(1<<5))) down&=~((1<<4)|(1<<5)); if((down&(1<<6))&&(down&(1<<7))) down&=~((1<<6)|(1<<7));
    return down;
}
static void rumble_frame(void){
    static int hist[8], hi; if(!pad||!pad_rumble_ok||!C.rumble){ return; }
    hist[hi++&7]=pc_motor(); int s=0; for(int i=0;i<8;i++) s+=hist[i];
    if(s>0 && !menu_open){ int lo=s*8000, hi2=s*5000; if(lo>65535)lo=65535; SDL_GameControllerRumble(pad,(Uint16)lo,(Uint16)hi2,60); }
}
// ---- the app's life cycle (Android: home button, another app, screen off; also SDL_APP_TERMINATING). In the background the game does not step and makes no sound; coming back
// starts a fresh clock (g_pace_reset): the minutes it was away are not played catch-up. The save is flushed on the game's own thread (g_app_save, in pump_events).
static void touch_release_all(void);
static void app_background(void){ pc_mp_suspend(); g_bg=1; g_app_save=1; input_reset(); audio_suspend();
#ifdef PC_ANDROID
    __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_LIFE","background pause instance=%u",android_instance);
#endif
}
static void app_foreground(void){
    if(!g_bg && !g_app_resume) return;
    g_bg=0; g_app_resume=0; g_pace_reset=1; input_reset();
#ifdef PC_ANDROID
    pad_report_visible=0;
    __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_LIFE","foreground resume instance=%u",android_instance);
#endif
    // The paused-loop exit resumes audio after all pause causes clear.
}
static int SDLCALL app_watch(void *u, SDL_Event *e){        // called at once on SDL's own thread (the game thread may already be asleep inside SDL): only sets flags
    (void)u;
    if(e->type==SDL_APP_WILLENTERBACKGROUND || e->type==SDL_APP_DIDENTERBACKGROUND || e->type==SDL_APP_TERMINATING){ g_bg=1; g_app_save=1; }
    else if(e->type==SDL_APP_DIDENTERFOREGROUND || e->type==SDL_APP_WILLENTERFOREGROUND){ g_app_resume=1; }
    return 1;
}
static void open_menu(void){ input_reset();tm_page=-1;menu_open=1; menu_page=P_MAIN; menu_sel=0; menu_wait=0; mp_choice=0; for(int i=0;i<7;i++) if(mp_val(i)==C.max_mp) mp_choice=i; }
static void inject_step(void);
static int pump_events(void){
    SDL_Event e; int wake=0; inject_step();
    if(g_app_save){ g_app_save=0; pc_save_flush(1); cfg_save(); }          // the app is going to the background (Android): the save is on disk before the system may kill the process
    while(SDL_PollEvent(&e)){
        if(e.type!=SDL_CONTROLLERAXISMOTION && e.type!=SDL_JOYAXISMOTION && e.type!=SDL_SENSORUPDATE)wake=1;
        switch(e.type){
        case SDL_QUIT: cfg_save(); pc_quit_now(); break;
        case SDL_DISPLAYEVENT: g_pace_reset=1; break;                 // the monitor changed (refresh rate, plugged in/out): the game's clock does not care
        case SDL_APP_WILLENTERBACKGROUND: case SDL_APP_DIDENTERBACKGROUND: case SDL_APP_TERMINATING: app_background(); break;
        case SDL_APP_WILLENTERFOREGROUND: case SDL_APP_DIDENTERFOREGROUND: app_foreground(); break;
        case SDL_APP_LOWMEMORY:
#ifdef PC_ANDROID
            g_low_ram=1; g_mem_pressure=1; sg_cache_set_cap_mb(4);
            // Release the existing large textures, not just future allocations.
            tg_flush(); if(tex){SDL_DestroyTexture(tex);tex=0;tex_w=tex_h=0;}
            free(pix);pix=0;pix_cap=0;
#endif
            sg_cache_trim(); pc_save_flush(0); fprintf(stderr,"low memory: sprite cache emptied\n"); break;      // Android: the system asks apps to give memory back (BugstarActivity.onTrimMemory sends this too)
        case SDL_WINDOWEVENT:
            g_pace_reset=1;      // any window event (move, size, minimise, restore, focus): the next frame starts a fresh clock, no burst of catch-up frames
            if(e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED && !C.fullscreen && !(SDL_GetWindowFlags(win)&SDL_WINDOW_MINIMIZED)){ int w,h; SDL_GetWindowSize(win,&w,&h); if(w>=240&&h>=160){ C.win_w=w; C.win_h=h; } }
            if(e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED){
                pointer_reset();touch_release_all();tm_page=-1;
                int w,h;if(SDL_GetRendererOutputSize(ren,&w,&h)==0&&w>0&&h>0){dw_=w;dh_=h;}
                else {dw_=dh_=0;}
            }
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST)input_reset();
            if(e.window.event==SDL_WINDOWEVENT_LEAVE)pointer_reset();
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST && C.pause_unfocus) g_paused_focus=1;
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) g_paused_focus=0;
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            if(g_bg||g_paused_focus)break;
            int w,h;SDL_GetWindowSize(win,&w,&h);
            int ex=scale_pointer(e.type==SDL_MOUSEMOTION?e.motion.x:e.button.x,w,dw_);
            int ey=scale_pointer(e.type==SDL_MOUSEMOTION?e.motion.y:e.button.y,h,dh_);
            if(ex<0||ey<0){pointer_reset();break;}
            if(menu_open && g_touch){
                // Desktop touch preview also accepts a mouse, scaled to drawable pixels.
                // Android uses genuine finger events (touch-to-mouse is disabled).
                if(g_touch==2 && !ted_on && e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT){
                    touch_menu_input(ex,ey);
                }
                break;
            }
            if(menu_open && !menu_wait){
                int hit = m_lh>0 && ex>=m_x0 && ex<m_x0+m_pw ? (ey-(m_y1-m_gs))/m_lh : -1; if(ey<m_y1-m_gs) hit=-1; if(hit>=m_n) hit=-1;
                if(e.type==SDL_MOUSEMOTION){ if(hit>=0) menu_sel=hit; }
                else if(e.type==SDL_MOUSEBUTTONDOWN){
                    if(e.button.button==SDL_BUTTON_RIGHT) menu_key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE);
                    else if(e.button.button==SDL_BUTTON_LEFT){ if(menu_page==P_ABOUT||menu_page==P_HELP||menu_page==P_TLEGEND||menu_page==P_LANHELP) menu_key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE);
                        else if(hit>=0){ menu_sel=hit; Item it[24]; int n; menu_build(it,&n); if(hit>=n){menu_sel=0;break;} Item *q=&it[hit];
                            if(q->kind==0) menu_key(SDLK_RETURN,0); else if(ex < m_x0+m_pw/2 + (q->kind==2?0:m_pw/4)) menu_key(SDLK_LEFT,0); else menu_key(SDLK_RIGHT,0); } } }
                break; }
            if(menu_open) break;
            int W,H,linear,smooth;SDL_Rect dst;frame_geometry(&W,&H,&dst,&linear,&smooth);
            pc_mouse_x=scale_pointer(ex-dst.x,dst.w,240);
            pc_mouse_y=scale_pointer(ey-dst.y,dst.h,160);
            if(pc_mouse_x<0||pc_mouse_y<0){pc_mouse_x=pc_mouse_y=-1;pc_mouse_b=0;break;}
            if(e.type!=SDL_MOUSEMOTION){
                int bit=e.button.button==SDL_BUTTON_LEFT?1:e.button.button==SDL_BUTTON_RIGHT?2:0;
                if(e.type==SDL_MOUSEBUTTONDOWN){ pc_mouse_b|=bit; if(C.mouse)pending_mouse|=bit; }
                else pc_mouse_b&=~bit;
            }
            break;
        }
        case SDL_MOUSEWHEEL: {
            if(g_bg||g_paused_focus)break;
            int64_t delta=e.wheel.y;
            if(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED)delta=-delta;
            if(menu_open){ if(delta>0) menu_key(SDLK_UP,0); else if(delta<0) menu_key(SDLK_DOWN,0); }
            else { delta+=pc_mouse_wheel; pc_mouse_wheel=delta>16?16:delta<-16?-16:(int)delta; }
            break;
        }
        case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP: touch_event(&e); break;
        case SDL_RENDER_DEVICE_RESET: case SDL_RENDER_TARGETS_RESET:
            tg_flush();  // rebuild the game texture as well as touch graphics after Android EGL loss
            if(tex){ SDL_DestroyTexture(tex); tex=0; tex_w=tex_h=0; }
            if(fonttex){ SDL_DestroyTexture(fonttex); fonttex=0; } font_init();
            g_pace_reset=1;
            break;
        case SDL_CONTROLLERDEVICEADDED: pad_open(); break;
        case SDL_CONTROLLERDEVICEREMOVED: if(pad && e.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))){ SDL_GameControllerClose(pad); pad=0; say_toast("GAMEPAD REMOVED"); pad_open(); if(g_touch==1&&!pad){g_thide=0;touch_release_all();} } break;
        case SDL_CONTROLLERBUTTONDOWN:
            if(g_bg||g_paused_focus||!pad||e.cbutton.which!=SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)))break;
            if(g_touch==1){g_thide=1;touch_release_all();}      // a gamepad button: the on-screen pad goes away until the next touch
            if(menu_open){menu_pad(e.cbutton.button);if(!menu_open)blocked_keys=physical_keys();}
            else if(e.cbutton.button==SDL_CONTROLLER_BUTTON_GUIDE) open_menu();
            else if((e.cbutton.button==SDL_CONTROLLER_BUTTON_START && SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_BACK)) || (e.cbutton.button==SDL_CONTROLLER_BUTTON_BACK && SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_START))) open_menu();
            else for(int i=0;i<NB;i++)if(C.pad[i]==e.cbutton.button)pending_keys|=1u<<i;
            break;
        case SDL_TEXTINPUT: if(menu_open && menu_page==P_LAN && lan_ip_edit)lan_text(e.text.text);break;
        case SDL_KEYUP: if((unsigned)e.key.keysym.scancode<sizeof kst) kst[e.key.keysym.scancode]=0; break;
        case SDL_KEYDOWN:
            if(g_bg||g_paused_focus)break;
            if(g_touch==1 && e.key.keysym.sym!=SDLK_AC_BACK && e.key.keysym.sym!=SDLK_MENU && !menu_open){g_thide=1;touch_release_all();}      // a real keyboard: the on-screen pad goes away until the next touch
            if((unsigned)e.key.keysym.scancode<sizeof kst) kst[e.key.keysym.scancode]=1;
            if(e.key.repeat && !menu_open) break;
            if(e.key.keysym.sym==SDLK_F11 || (e.key.keysym.sym==SDLK_RETURN && (e.key.keysym.mod&KMOD_ALT))){ toggle_fullscreen(); blocked_keys=physical_keys(); break; }
            if(e.key.keysym.sym==SDLK_F12){ shot_pending=1; break; }
            if(e.key.keysym.sym==SDLK_F3){ C.show_fps=!C.show_fps; break; }
            if(menu_open){ if(e.key.keysym.sym==SDLK_AC_BACK) menu_key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE); else menu_key(e.key.keysym.sym,e.key.keysym.scancode); if(!menu_open)blocked_keys=physical_keys(); break; }
            if(e.key.keysym.sym==SDLK_ESCAPE || e.key.keysym.sym==SDLK_F1 || e.key.keysym.sym==SDLK_AC_BACK){ open_menu(); break; }
            if(e.key.keysym.scancode!=SDL_SCANCODE_UNKNOWN)
                for(int i=0;i<NB;i++)if(C.kb[i][0]==e.key.keysym.scancode||C.kb[i][1]==e.key.keysym.scancode)pending_keys|=1u<<i;
            break;
        }
    }
    return wake;
}


// ---- test hook (BUGSTAR_EVENTS=file): events pushed into SDL's own queue (dummy video driver works), to test keyboard, mouse, gamepad, Esc options, F11, F12, rebinding.
//   each line: "<pumps to wait> <command>"; commands: key down|up NAME | pad attach | pad button NAME 0|1 | pad axis NAME VALUE | mouse X Y | click L|R 0|1 | wheel N | dump | quit
static FILE *inj_f; static int inj_wait=-1, inj_mx, inj_my; static char inj_cmd[200]; static int inj_vid=-1; static int inj_init;
static void inj_dump(void){ fprintf(stderr,"EV dump: menu=%d page=%d sel=%d wait=%d fs=%d keys=%03x mouse=%d,%d b=%d pad=%s vol=%d shots=%d kb_A=%s/%s pad_A=%s lan_role=%d lan_connected=%d lan_coop=%d lan_ready=%d lan_peer_ready=%d lan_live=%d\n",menu_open,menu_page,menu_sel,menu_wait,C.fullscreen,g_lastkeys,pc_mouse_x,pc_mouse_y,pc_mouse_b,pad?"yes":"no",C.volume,
    (int)(shot_pending),C.kb[0][0]?SDL_GetScancodeName(C.kb[0][0]):"-",C.kb[0][1]?SDL_GetScancodeName(C.kb[0][1]):"-",SDL_GameControllerGetStringForButton(C.pad[0]),pc_mp_role(),pc_mp_connected(),pc_mp_coop_mode(),pc_mp_local_ready(),pc_mp_peer_ready(),pc_mp_match_ready()); }
static void inject_step(void){
    if(!inj_init){ inj_init=1; const char *e=getenv("BUGSTAR_EVENTS"); if(e&&*e) inj_f=fopen(e,"r"); }
    if(!inj_f) return;
    if(inj_wait<0){ char ln[200]; if(!fgets(ln,sizeof ln,inj_f)){ fclose(inj_f); inj_f=0; return; } if(ln[0]=='#'||ln[0]=='\n'){ inj_wait=0; snprintf(inj_cmd,sizeof inj_cmd,"nop"); return; } int w=0,n=0; if(sscanf(ln,"%d %n",&w,&n)<1){ inj_wait=0; snprintf(inj_cmd,sizeof inj_cmd,"nop"); return; } inj_wait=w; snprintf(inj_cmd,sizeof inj_cmd,"%s",ln+n); }
    if(inj_wait>0){ inj_wait--; return; }
    inj_wait=-1; char a[64]="",b[64]="",c[64]=""; int x=0,y=0,k; SDL_Event e; SDL_zero(e);
    if(sscanf(inj_cmd,"key %63s %63s",a,b)==2){ SDL_Scancode sc=SDL_GetScancodeFromName(b); if(sc==SDL_SCANCODE_UNKNOWN){ fprintf(stderr,"EV bad key %s\n",b); return; } e.type=!strcmp(a,"down")?SDL_KEYDOWN:SDL_KEYUP; e.key.keysym.scancode=sc; e.key.keysym.sym=SDL_GetKeyFromScancode(sc); e.key.state=e.type==SDL_KEYDOWN; SDL_PushEvent(&e); }
    else if(sscanf(inj_cmd,"tap %63s",a)==1){
        e.key.keysym.scancode=SDL_GetScancodeFromName(a);e.key.keysym.sym=SDL_GetKeyFromScancode(e.key.keysym.scancode);
        e.type=SDL_KEYDOWN;SDL_PushEvent(&e);e.type=SDL_KEYUP;SDL_PushEvent(&e);
    }
    else if(sscanf(inj_cmd,"focus %d",&x)==1){
        e.type=SDL_WINDOWEVENT;e.window.event=x?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;SDL_PushEvent(&e);
    }
    else if(!strncmp(inj_cmd,"pad attach",10)){
        #if SDL_VERSION_ATLEAST(2,0,16)
        SDL_VirtualJoystickDesc d; SDL_zero(d); d.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION; d.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER; d.naxes=SDL_CONTROLLER_AXIS_MAX; d.nbuttons=SDL_CONTROLLER_BUTTON_MAX; d.name="BUGSTAR TEST PAD";
        inj_vid=SDL_JoystickAttachVirtualEx(&d); fprintf(stderr,"EV pad attach -> %d\n",inj_vid); if(inj_vid>=0) SDL_JoystickOpen(inj_vid);
        #endif
    }
    else if(sscanf(inj_cmd,"pad button %63s %d",a,&k)==2){ SDL_Joystick *j=inj_vid>=0?SDL_JoystickFromInstanceID(SDL_JoystickGetDeviceInstanceID(inj_vid)):0; int bt=SDL_GameControllerGetButtonFromString(a); if(j&&bt>=0) SDL_JoystickSetVirtualButton(j,bt,k); else fprintf(stderr,"EV pad button failed %s\n",a); }
    else if(sscanf(inj_cmd,"pad axis %63s %d",a,&k)==2){ SDL_Joystick *j=inj_vid>=0?SDL_JoystickFromInstanceID(SDL_JoystickGetDeviceInstanceID(inj_vid)):0; int ax=SDL_GameControllerGetAxisFromString(a); if(j&&ax>=0) SDL_JoystickSetVirtualAxis(j,ax,k); else fprintf(stderr,"EV pad axis failed %s\n",a); }
    else if(sscanf(inj_cmd,"mouse %d %d",&x,&y)==2){ inj_mx=x; inj_my=y; e.type=SDL_MOUSEMOTION; e.motion.x=x; e.motion.y=y; SDL_PushEvent(&e); }
    else if(sscanf(inj_cmd,"click %63s %d",a,&k)==2){ e.type=k?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP; e.button.button=a[0]=='R'?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT; e.button.x=inj_mx; e.button.y=inj_my; e.button.state=k; SDL_PushEvent(&e); }
    else if(sscanf(inj_cmd,"finger %63s %d %d %d",a,&k,&x,&y)==4){ e.type=!strcmp(a,"down")?SDL_FINGERDOWN:!strcmp(a,"up")?SDL_FINGERUP:SDL_FINGERMOTION; e.tfinger.fingerId=k; e.tfinger.x=x/1000.f; e.tfinger.y=y/1000.f; SDL_PushEvent(&e); }      // x,y in 1/1000 of the window
    else if(!strncmp(inj_cmd,"text ",5)){ e.type=SDL_TEXTINPUT;
        snprintf(e.text.text,sizeof e.text.text,"%s",inj_cmd+5);
        size_t n=strlen(e.text.text);
        while(n&&(e.text.text[n-1]=='\n'||e.text.text[n-1]==' '))
            e.text.text[--n]=0;
        SDL_PushEvent(&e);
    }
    else if(!strncmp(inj_cmd,"shot ",5)){ static char sp[600]; snprintf(sp,sizeof sp,"%s",inj_cmd+5); size_t n=strlen(sp); while(n&&(sp[n-1]=='\n'||sp[n-1]==' ')) sp[--n]=0; g_autoshot_path=sp; g_autoshot_frame=0; }      // take a window shot at the next frame
    else if(sscanf(inj_cmd,"wheel %d",&k)==1){ e.type=SDL_MOUSEWHEEL; e.wheel.y=k; SDL_PushEvent(&e); }
    else if(!strncmp(inj_cmd,"wait-lan-ready",14)){
        if(!pc_mp_both_confirmed())inj_wait=0;
    }
    else if(!strncmp(inj_cmd,"wait-lan-live",13)){
        if(!pc_mp_match_ready())inj_wait=0;
    }
    else if(!strncmp(inj_cmd,"dump",4)) inj_dump();
    else if(!strncmp(inj_cmd,"quit",4)){ pc_quit_now(); }
    (void)b; (void)c;
}
// ---- test hook (BUGSTAR_FAKEPAD=1): a virtual gamepad that is plugged in, pressed, unplugged and plugged in again, to test hot-plug, reading and rebinding without hardware
static int fake_id=-1, fake_idx=-1;
static void fakepad_frame(long fr){
    static int on=-2; if(on==-2){ const char *e=getenv("BUGSTAR_FAKEPAD"); on=e&&*e&&*e!='0'; } if(!on) return;
    #if SDL_VERSION_ATLEAST(2,0,16)
    SDL_VirtualJoystickDesc d; SDL_zero(d); d.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION; d.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER; d.naxes=SDL_CONTROLLER_AXIS_MAX; d.nbuttons=SDL_CONTROLLER_BUTTON_MAX; d.name="BUGSTAR FAKE PAD";
    SDL_Joystick *j = fake_id>=0 ? SDL_JoystickFromInstanceID(fake_id) : 0;
    if(fr==20||fr==200){ int i=SDL_JoystickAttachVirtualEx(&d); fprintf(stderr,"fakepad: attach -> device %d at frame %ld\n",i,fr); if(i>=0){ SDL_Joystick *jj=SDL_JoystickOpen(i); fake_id=SDL_JoystickInstanceID(jj); fake_idx=i; } }
    if(j){ if(fr==60) SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_A,1); if(fr==70) SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_A,0);
           if(fr==80) SDL_JoystickSetVirtualAxis(j,SDL_CONTROLLER_AXIS_LEFTX,32000); if(fr==90) SDL_JoystickSetVirtualAxis(j,SDL_CONTROLLER_AXIS_LEFTX,0);
           if(fr==110) SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_X,1); if(fr==120) SDL_JoystickSetVirtualButton(j,SDL_CONTROLLER_BUTTON_X,0); }
    if(fr==150 && j){ SDL_JoystickDetachVirtual(fake_idx); fprintf(stderr,"fakepad: detach at frame %ld\n",fr); fake_id=-1; }
    #endif
}
// ------------------------------------------------------------------------------------------------ the frame (patch 43: GBA-exact pacing)
// The emulated GBA advances at 16777216 / 280896 Hz. Each VBlank waits until
// its next scheduled boundary. Rendering, input and audio consume that
// budget. Timing jitter is bounded, and a long stall starts a fresh clock.
#define GBA_FRAME_SECONDS (280896.0/16777216.0)
#define PACE_MAX_LAG 4
static double g_due, g_slack_ms; static unsigned long g_resyncs, g_catchups, g_waits;
static inline double now_ticks(void){ return (double)SDL_GetPerformanceCounter(); }
static inline void cpu_relax(void){
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("pause");
#elif defined(__aarch64__) || defined(__arm__)
    __asm__ __volatile__("yield");
#endif
}
static double pace_period(void){          // fixed GBA speed by default, even if a PC-only Universe Law was saved
    // Parity lock prevents a loaded save's high GAME SPEED setting from silently
    // racing ahead on PC and Android. Opt in explicitly to the old experimental law.
    int tp=100;
    const char *e=getenv("BUGSTAR_ALLOW_SPEED_LAW");
    if(e && e[0]=='1' && !e[1]){
        extern int pc_time_pct;
        tp=pc_time_pct<10?10:pc_time_pct>2000?2000:pc_time_pct;
    }
    return (double)t_freq*GBA_FRAME_SECONDS*100.0/(double)tp;
}
static void wait_until(double due){        // sleep while there is plenty of time (SDL_Delay is 1 ms coarse, or 15 ms on an old Windows timer), spin the last g_slack_ms
    for(;;){
        double ms=(due-now_ticks())*1000.0/(double)t_freq; if(ms<=0) return;
        if(ms>g_slack_ms+0.5){
            double a=now_ticks(); Uint32 d=(Uint32)(ms-g_slack_ms); if(d<1) d=1; SDL_Delay(d);
            double over=(now_ticks()-a)*1000.0/(double)t_freq-(double)d;      // how late the sleep woke up: keep that much in reserve for the spin
            if(over>g_slack_ms-0.4){ g_slack_ms=over+0.6; if(g_slack_ms>8.0) g_slack_ms=8.0; } else if(g_slack_ms>1.0) g_slack_ms-=0.01;
        } else cpu_relax();
    }
}
static void sim_vsync(void){               // test hook BUGSTAR_SIMVSYNC=<hz>: when vsync is on, the picture's show waits for the next tick of a pretend monitor (tests/speed.sh: 144 Hz)
    static double hz=-1, t0; if(hz<0){ const char *e=getenv("BUGSTAR_SIMVSYNC"); hz=e?atof(e):0; t0=now_ticks(); }
    if(hz>0 && C.vsync){ double per=(double)t_freq/hz; double k=floor((now_ticks()-t0)/per)+1; wait_until(t0+k*per); }
}
static void sim_stall(long fr){            // test hook BUGSTAR_SIM_STALL=frame:ms,frame:ms: the window's thread stops for a while (a drag of the title bar, a minimise)
    static int init, n, at[8], ms[8]; if(!init){ init=1; const char *e=getenv("BUGSTAR_SIM_STALL"); while(e&&*e&&n<8){ int a=0,m=0,k=0; if(sscanf(e,"%d:%d%n",&a,&m,&k)<2) break; at[n]=a; ms[n]=m; n++; e+=k; if(*e==',') e++; } }
    for(int i=0;i<n;i++) if(at[i]==fr) SDL_Delay((Uint32)ms[i]);
}
static void pace_stats(void){ if(getenv("BUGSTAR_PACELOG")) fprintf(stderr,"pace: frames %ld resyncs %lu catchups %lu waits %lu audio skips %lu pads %lu slack %.2f ms underruns %lu\n",pc_frames(),g_resyncs,g_catchups,g_waits,a_skips,a_pads,g_slack_ms,audio_underruns()); }
/* Keep a fractional GBA-frame schedule, but never repay a stalled frame
 * all at once. A quarter-period jitter allowance leaves at least 12.56 ms
 * between consecutive normal-speed VBlanks even if a thread wakes late. */
static int g_frame_late;
void plat_wait_vblank(void){
    static double last_boundary;
    double now=now_ticks(), period=pace_period(), due=g_due+period;
    double earliest=last_boundary+0.75*period;
    if(due<earliest)due=earliest;
    g_frame_late=0;
    if(!g_fast){
        if(now<due){g_waits++;wait_until(due);}
        else{
            g_catchups++;
            g_frame_late=now-due>period;
            if(now-due>PACE_MAX_LAG*period)g_resyncs++;
        }
    }
    last_boundary=now_ticks();
    g_due=g_fast || last_boundary-due>period ? last_boundary : due;
}
void plat_frame(void){
    long fr=pc_frames(); { static const int an[4]={0,500,2000,10000};
        int ships=C.ships,armada=an[C.armada];
#ifdef PC_ANDROID
        if(current_budget().battery){ships=0;armada=0;pc_vid3d=2;pc_quality=1;}
        else {pc_vid3d=C.video3d;pc_quality=C.quality;}
#endif
        if(!getenv("PC_SHIPS")) pc_ships_mode=ships; if(!getenv("PC_ARMADA")) pc_armada_n=armada;
    }
    audio_frame();
    int draw=g_fast ? (fr&15)==0 : (!g_frame_late || (fr&7)==0);
#ifdef PC_ANDROID
    // Only presentation is skipped. Input, audio, timers and world ticks
    // still execute once per fixed GBA frame. Menus always remain responsive.
    if(!g_fast && current_budget().divisor==2 && (fr&1) && !shot_pending)draw=0;
#endif
    if(draw||shot_pending)present_game(1);
    fps_n++; { uint64_t n=SDL_GetPerformanceCounter(); if(n-fps_t0>=t_freq){ tick_show=fps_n*(double)t_freq/(double)(n-fps_t0); fps_show=present_n*(double)t_freq/(double)(n-fps_t0); fps_n=present_n=0; fps_t0=n; } }
    sim_stall(fr);
    pc_mp_frame((uint32_t)fr);   // nonblocking LAN ship snapshots; no effect without --lan-host/join
    pump_events();
    int was_paused=0;
#ifdef PC_ANDROID
    uint64_t next_menu_draw=0,menu_active_until=0;
    int menu_wake=1;
#endif
    while(menu_open || g_paused_focus || g_bg){                // paused: game simulation does not step
        was_paused=1; audio_suspend(); uint64_t t0=SDL_GetPerformanceCounter();
        if(!g_bg)pc_mp_lobby_pump();
#ifdef PC_ANDROID
        int idle_menu=!g_bg&&mobile_menu_only(1,g_touch,menu_open,ted_on,shot_pending);
        if(!idle_menu)next_menu_draw=0;
        if(!g_bg&&(!idle_menu||mobile_menu_due(SDL_GetTicks64(),&next_menu_draw,&menu_active_until,menu_wake)))present_game(1);
#else
        if(!g_bg) present_game(1);
#endif
#ifdef PC_ANDROID
        menu_wake=pump_events();
#else
        pump_events();
#endif
        if(g_bg) SDL_Delay(50);
#ifdef PC_ANDROID
        else if(idle_menu) SDL_Delay(8); // poll inputs frequently, redraw separately
#endif
        else if(!C.vsync) SDL_Delay(16);
        else if(SDL_GetPerformanceCounter()-t0<t_freq/200) SDL_Delay(8);
        if(!menu_open && !g_paused_focus && !g_bg) break;
        // Paused menus do not advance PSG time or refill the audio ring.
    }
    if(was_paused&&!g_bg)audio_resume();
    if(was_paused || g_pace_reset || g_app_resume){ g_pace_reset=0; g_app_resume=0; g_due=now_ticks(); if(was_paused){fps_n=present_n=0;fps_t0=SDL_GetPerformanceCounter();
#ifdef PC_ANDROID
        g_governor.count=g_governor.slow=0;
#endif
        } }      // a pause, a window move/resize/minimise, a monitor change: a fresh clock, no catch-up burst
    if(getenv("BUGSTAR_TOUCHEDIT") && fr==30 && g_touch && !ted_on){ open_menu(); ted_open(); }      // test hook: open the touch pad layout editor
    { const char *mp=getenv("BUGSTAR_MENU");
      if(mp && !menu_open){
          const char *when=getenv("BUGSTAR_MENU_FRAME");
          long at=when?atol(when):30;
          if(fr==at){ open_menu(); menu_page=atoi(mp);
              if(getenv("BUGSTAR_MENUSEL")) menu_sel=atoi(getenv("BUGSTAR_MENUSEL")); }
      }
    }   // (test hook: configurable frame so live flight can initialize before pausing)
    if(g_first_run && fr==45){ g_first_run=0;
        if(g_quiet) say_toast_ms("ARROWS/WASD MOVE  X/SPACE=A  Z/K=B  ENTER=START  ESC=OPTIONS",9000);
        else { open_menu(); menu_page=P_HELP; menu_sel=0; g_help_first=1; } }
    uint16_t k; fakepad_frame(fr);
    if(pc_script_keys(&k)) pc_set_keys(k); else { k=read_keys(); pc_set_keys(k); if(getenv("BUGSTAR_FAKEPAD") && k) fprintf(stderr,"fakepad: frame %ld keys=%03x pad=%s\n",fr,k,pad?SDL_GameControllerName(pad):"none"); }
    g_lastkeys=k; rumble_frame();
    if(fr-saved_at>=120){ saved_at=fr; pc_save_flush(0); }
    if(g_stop_after>=0 && fr>=g_stop_after && !(g_autoshot_path && g_autoshot_frame>=0)){ pace_stats(); pc_quit_now(); }   // (a screenshot still waiting is taken first)
}
void plat_close(void){
    SDL_DelEventWatch(app_watch,NULL);
    pc_mp_close();pc_save_flush(1);if(platform_ready)cfg_save();wav_close();
    if(adev){SDL_CloseAudioDevice(adev);adev=0;}audio_suspended=1;
#ifdef PC_ANDROID
    if(t_hap){SDL_HapticClose(t_hap);t_hap=0;}t_hap_try=0;
#endif
    if(pad){SDL_GameControllerClose(pad);pad=0;}pad_rumble_ok=0;
    tg_flush();
    if(tex){SDL_DestroyTexture(tex);tex=0;}tex_w=tex_h=tex_linear=0;
    if(fonttex){SDL_DestroyTexture(fonttex);fonttex=0;}
    free(pix);pix=0;pix_cap=0;
    if(ren){SDL_DestroyRenderer(ren);ren=0;}
    if(win){SDL_DestroyWindow(win);win=0;}
    SDL_Quit();platform_ready=0;
#ifdef PC_ANDROID
    __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_LIFE","native resources closed instance=%u",android_instance);
#endif
}

// ------------------------------------------------------------------------------------------------ start-up
#ifdef _WIN32
extern int __stdcall CreateDirectoryA(const char *, void *);
static void pc_mkdir_p(const char *path){ char t[1300]; size_t n=strlen(path); if(n>=sizeof t) return; memcpy(t,path,n+1);
    for(size_t i=1;i<=n;i++){ if(t[i]=='/'||t[i]=='\\'||t[i]==0){ char c=t[i]; t[i]=0; if(i>2||t[1]!=':') CreateDirectoryA(t,0); t[i]=c; if(!c) break; } } }
#else
#include <sys/stat.h>
static void pc_mkdir_p(const char *path){
    if(!path||!*path||strlen(path)>=1300)return;
    char b[1300]; snprintf(b,sizeof b,"%s",path);
    for(char *q=b+1; *q; q++) if(*q=='/'){ *q=0; mkdir(b,0775); *q='/'; }
    mkdir(b,0775); }
#endif
const char *plat_save_path(void){ return g_savepath; }
int plat_paths(int argc, char **argv){            // finds the folders; call before the fake GBA starts (it loads the save)
    for(int i=1;i+1<argc;i++) if(!strcmp(argv[i],"--icon-png")){ int S=256; uint32_t *p=malloc((size_t)S*S*4); if(!p)exit(1); plat_icon_pixels(p,S); for(size_t k=0;k<(size_t)S*S;k++) if(!(p[k]>>24)) p[k]=0; int ok=plat_write_png_rgba(argv[i+1],p,S,S); free(p); exit(ok?0:1); }
    const char *data=NULL; int portable=0;
    for(int i=1;i<argc;i++){ if(!strcmp(argv[i],"--data")&&i+1<argc) data=argv[++i]; else if(!strcmp(argv[i],"--portable")) portable=1; }
    char *pp=NULL;
    if(data && *data){ snprintf(g_pref,sizeof g_pref,"%s%s",data, (data[strlen(data)-1]=='/'||data[strlen(data)-1]=='\\')?"":"/"); }
    else {
        if(!portable){ char *bp=SDL_GetBasePath(); if(bp){ char t[1200]; snprintf(t,sizeof t,"%sportable.txt",bp); FILE *f=fopen(t,"r"); if(f){ fclose(f); portable=1; snprintf(g_pref,sizeof g_pref,"%sdata/",bp); } SDL_free(bp); } }
        else { char *bp=SDL_GetBasePath(); snprintf(g_pref,sizeof g_pref,"%sdata/",bp?bp:"./"); if(bp) SDL_free(bp); }
        if(!portable){ pp=SDL_GetPrefPath(NULL,"BUGSTAR"); if(!pp) pp=SDL_GetPrefPath("BUGSTAR","BUGSTAR"); snprintf(g_pref,sizeof g_pref,"%s",pp?pp:"./"); }
    }
    if(pp) SDL_free(pp);
    // Create directories directly, including portable paths with apostrophes.
    pc_mkdir_p(g_pref);
    { char d[1300]; snprintf(d,sizeof d,"%sscreenshots",g_pref); pc_mkdir_p(d); }
    snprintf(g_savepath,sizeof g_savepath,"%sbugstar.sav",g_pref); snprintf(g_cfgpath,sizeof g_cfgpath,"%ssettings.ini",g_pref); snprintf(g_shotdir,sizeof g_shotdir,"%sscreenshots/",g_pref);
#ifdef PC_ANDROID
    __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_SAVE","cartridge path=%s",g_savepath);
    transfer_result=transfer_apply(g_savepath);
    if(transfer_result) __android_log_print(ANDROID_LOG_INFO,"BUGSTAR_SAVE","restore result=%d",transfer_result);
#endif
    return 0;
}
int plat_open(int argc, char **argv){
    platform_ready=0;
    pc_mp_reset_session();
#ifdef PC_ANDROID
    // Pause/teardown saves settings before PLAY may have been acknowledged.
    // Keep that pending tutorial across this process's Activity replacement.
    int tutorial_pending=g_first_run||g_help_first;
    // onDestroy joins the previous game thread before the next SDL_main.
    // Preferences are reloaded below; no UI/input/lifecycle latch is reused.
    android_instance++;boot_logged=menu_render_logged=0;
    menu_open=menu_page=menu_sel=menu_wait=menu_slot=0;
    g_bg=g_app_save=g_app_resume=g_pace_reset=0;g_paused_focus=0;
    g_first_run=g_help_first=g_size_arg=g_quiet=0;
    g_touch=1;g_thide=0;g_no_audio=0;g_fast=0;
    input_reset();g_lastkeys=0;
    ted_on=0;ted_sel=-1;tm_page=-1;tm_info_first=0;pad_report_visible=0;
    dw_=dh_=0;shot_pending=0;toast[0]=0;toast_until=0;saved_at=0;
    fps_n=present_n=0;fps_show=tick_show=0;a_acc=0;
    g_low_ram=g_mem_pressure=0;memset(&g_governor,0,sizeof g_governor);
#endif
    cfg_defaults(); { FILE *tf=fopen(g_cfgpath,"r"); if(tf) fclose(tf); else g_first_run=1; } cfg_load();
#ifdef PC_ANDROID
    if(tutorial_pending)g_first_run=1;
#endif
    int force_fs=-1; const char *drv=NULL;
    int lan_host=0,lan_coop=0; const char *lan_join_ip=NULL; unsigned lan_port=33777;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--fullscreen")) force_fs=1; else if(!strcmp(argv[i],"--windowed")) force_fs=0;
        else if(!strcmp(argv[i],"--size")&&i+2<argc){ C.win_w=atoi(argv[i+1]); C.win_h=atoi(argv[i+2]); i+=2; g_size_arg=1; }
        else if(!strcmp(argv[i],"--scale-mode")&&i+1<argc) C.scale_mode=atoi(argv[++i])?SM_SMOOTH:SM_CRISP;
        else if(!strcmp(argv[i],"--no-vsync")) C.vsync=0; else if(!strcmp(argv[i],"--no-audio")) g_no_audio=1;
        else if(!strcmp(argv[i],"--video-driver")&&i+1<argc) drv=argv[++i];
        else if(!strcmp(argv[i],"--auto-shot")&&i+2<argc){ g_autoshot_frame=atol(argv[i+1]); g_autoshot_path=argv[i+2]; i+=2; }
        else if(!strcmp(argv[i],"--stop-after")&&i+1<argc) g_stop_after=atol(argv[++i]);
        else if(!strcmp(argv[i],"--wav")&&i+1<argc){ g_wav_path=argv[++i]; }
        else if(!strcmp(argv[i],"--fast")) g_fast=1;
        else if(!strcmp(argv[i],"--lan-host")) lan_host=1;
        else if(!strcmp(argv[i],"--lan-coop")) lan_coop=1;
        else if(!strcmp(argv[i],"--lan-join")&&i+1<argc) lan_join_ip=argv[++i];
        else if(!strcmp(argv[i],"--lan-port")&&i+1<argc){ int p=atoi(argv[++i]); if(p>=1024 && p<=65535) lan_port=(unsigned)p; }
        else if(!strcmp(argv[i],"--touch")) g_touch=2;      // preview the on-screen touch pad in the PC window (it stays up, whatever keys are pressed)
        else if(!strcmp(argv[i],"--touch-6")&&i+1<argc) g_t6=atoi(argv[++i])?1:0;
    }
    if(force_fs>=0) C.fullscreen=force_fs;
    if(C.win_w<240) C.win_w=960; if(C.win_h<160) C.win_h=640;
    if(drv) SDL_setenv("SDL_VIDEODRIVER",drv,1);
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS,"permonitorv2"); SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING,"0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1"); SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER,"0");
    SDL_SetHint(SDL_HINT_APP_NAME,"BUGSTAR");
    SDL_SetHint(SDL_HINT_TIMER_RESOLUTION,"1");      // patch 43: Windows: a 1 ms timer (not 15.6 ms), so the frame waits are even (SDL then calls timeBeginPeriod(1))
#ifdef PC_ANDROID
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0"); SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS,"0");   // the touch pad replaces touch-as-mouse
#endif
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER)!=0){
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER)!=0){ fprintf(stderr,"SDL: %s\n",SDL_GetError()); return 1; } g_no_audio=1; }
#ifdef PC_ANDROID
    { int ram=SDL_GetSystemRAM(); g_low_ram=sizeof(void*)==4 || (ram>0 && ram<=2048);
      if(g_low_ram){ sg_cache_set_cap_mb(4); if(g_first_run){ C.ships=0; C.armada=0; C.quality=1; } }
      fprintf(stderr,"Android RAM %d MiB, %u-bit, low memory profile %d\n",ram,(unsigned)(sizeof(void*)*8),g_low_ram); }
#endif
    { const char *vd=SDL_GetCurrentVideoDriver(); g_quiet=getenv("BUGSTAR_EVENTS")||getenv("BUGSTAR_MENU")||getenv("BUGSTAR_FAKEPAD")||getenv("BUGSTAR_NOHELP")||g_stop_after>=0||(vd&&(!strcmp(vd,"dummy")||!strcmp(vd,"offscreen"))); }      // a test run (events, a dummy screen, a fixed length): no tutorial, the window keeps the size it was given
    if(g_first_run && !g_quiet && !g_size_arg && !C.fullscreen){      // first start: the biggest of the usual sizes (3x to 8x the GBA's 240 x 160) that fits the desktop with room for the title bar
        SDL_Rect r; if(SDL_GetDisplayUsableBounds(0,&r)==0 && r.w>0){ static const int sz[][2]={{720,480},{960,640},{1200,800},{1440,960},{1920,1280}}; int best=0; for(int i=0;i<5;i++) if(sz[i][0]<=r.w*9/10 && sz[i][1]<=r.h*88/100) best=i; C.win_w=sz[best][0]; C.win_h=sz[best][1]; } }
    win=SDL_CreateWindow("BUGSTAR   ARROWS/WASD MOVE   X/SPACE=A   Z/K=B   ENTER=START   ESC=OPTIONS",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,C.win_w,C.win_h,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI|(C.fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0));
    if(!win){ fprintf(stderr,"window: %s\n",SDL_GetError()); return 1; }
    SDL_SetWindowMinimumSize(win,240,160);
    ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|(C.vsync?SDL_RENDERER_PRESENTVSYNC:0));
#ifdef PC_ANDROID
    if(!ren && C.vsync) ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
#endif
    if(!ren){ fprintf(stderr,"no accelerated renderer (%s): using the software one\n",SDL_GetError()); ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
#ifdef PC_ANDROID
      g_low_ram=1; sg_cache_set_cap_mb(4);
#endif
    }
    if(!ren){ fprintf(stderr,"renderer: %s\n",SDL_GetError()); return 1; }
    { SDL_RendererInfo ri; if(SDL_GetRendererInfo(ren,&ri)==0) fprintf(stderr,"video: %s renderer, driver %s\n",ri.name,SDL_GetCurrentVideoDriver()); }
    make_icon(); font_init();
#ifdef PC_ANDROID
    if(transfer_result>0)say_toast_ms("CARTRIDGE SAVE RESTORED",6000);
    else if(transfer_result<0)say_toast_ms("RESTORE FAILED - OLD SAVE KEPT",6000);
#endif
    SDL_ShowCursor(C.fullscreen?SDL_DISABLE:SDL_ENABLE);
    pad_open();
    if(g_touch==1 && pad) g_thide=1;      // a gamepad is plugged in: no on-screen pad until a finger touches the screen
    { const char *td=getenv("BUGSTAR_TOUCHDEMO"); if(td&&*td&&g_touch){ int n=0; float x,y; int c; while(n<10 && sscanf(td,"%f,%f%n",&x,&y,&c)==2){ tfing[n].id=100+n; tfing[n].on=1; tfing[n].x=x/1000.f; tfing[n].y=y/1000.f; n++; td+=c; if(*td==';') td++; else break; } } }      // test hook: fingers held down at x,y (in 1/1000 of the window), "x,y;x,y"
    // Initialize a real monotonic frequency before the first gameplay frame.
    // The previous line accidentally commented out these assignments, leaving
    // t_freq == 0 and the fixed-step limiter unable to wait on PC/Android.
    t_freq=SDL_GetPerformanceFrequency();
    fps_t0=SDL_GetPerformanceCounter();
    g_due=(double)fps_t0;
#ifdef _WIN32
    g_slack_ms=2.0;
#else
    g_slack_ms=1.2;
#endif
    SDL_AddEventWatch(app_watch,NULL);      // the app's life cycle events arrive at once, even while the game thread sleeps inside SDL (Android in the background)
    if(g_wav_path){ g_wav=fopen(g_wav_path,"wb"); if(g_wav){ uint8_t h[44]={0}; fwrite(h,1,44,g_wav); } }
    audio_open();
    if(lan_host || lan_join_ip){
        if(lan_host && lan_join_ip) fprintf(stderr,"lan: specify host OR join, not both\n");
        else { int ok=lan_host ? pc_mp_host((uint16_t)lan_port) : pc_mp_join(lan_join_ip,(uint16_t)lan_port);
            if(ok){pc_mp_set_coop(lan_coop);pc_mp_set_ready(1);} /* CLI intentionally auto-readies */
            fprintf(stderr,"lan: %s %s port %u (%s); %s, campaign saves and rewards remain solo\n",
                    lan_host?"HOST":"JOIN",lan_host?"0.0.0.0":lan_join_ip,lan_port,ok?"ready":"FAILED",lan_coop?"shared raider co-op":"space sparring");
            if(ok) say_toast_ms(lan_coop?"LAN CO-OP: SHARED RAIDER":"LAN SPACE: TWO-PLAYER SPARRING",5000);
        }
    }
    {static int registered;if(!registered){atexit(wav_close);registered=1;}}
    platform_ready=1;
    return 0;
}

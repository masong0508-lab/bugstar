// ================================================================= THE RPG: zones, stats, gear, magic, pet, quests
// zone 0..5: The Garden .. The Anthill. Zone z has (z+3)*3 dungeon floors; the last one has a boss.
static s64 maxh=30; static int zone=0, zone_cleared=0, food=100, bugs_freed=0, scene=0;
static s64 level, xp;
static void ach_check(void);
static void coil_reset(void);
static void scpy(char *d, const char *s); static void scat(char *d, const char *s); static void gain_xp(int n); static s64 xp_next(void);
static void hud_now(void); static void say(const char *s); static void show_msg(const char *s); static void sfx(int n);
static int have_bug[6];
enum { BUG_PILL, BUG_LADY, BUG_FIRE, BUG_BEE, BUG_CRICKET, BUG_ANT };
static const char *const friend_name[6]={"PILL BUG","LADYBUG","FIREFLY","BEE","CRICKET","RUNAWAY ANT"};
static const char *const bug_power[6]={"+10 GOLD","+5 HEALTH","LIGHTS THE DARK","STINGS ATTACKERS","FASTER LEGS","POINTS TO STAIRS"};
// ---- endless galaxy (after the Ant King)
static int kw_mode=0, mw_force=0;                                 // Kart World (kart3.inc), and it asking for weird or hell worlds
static int endless=0, world_no=0, best_depth=0, w_dlv=6; static int hellw(void), hell_tier(void); static s64 loot=0; static u32 galaxy_seed=1;
#define UW 8                                                       // the universe number is 8 words = 256 bits
static u32 uni_w[UW]={1};   // the universe number, 256 bits, low word first (see save.inc)
static u32 gsk(u32 k){ int top=UW-1; while(top>3 && !uni_w[top]) top--; if(!(uni_w[1]|uni_w[2]|uni_w[3]|uni_w[4]|uni_w[5]|uni_w[6]|uni_w[7])) return uni_w[0];
    u32 h=k*0x9E3779B1u^0x7F4A7C15u; for(int i=top;i>=0;i--) h=hmix(uni_w[i]^h); return h; }   // what each generator mixes: all 256 bits, a different mix for each use (k), so two universes never make the same world. Universes below 2^128 mix exactly as before, and the old 32-bit ones give back their own number
// ---- the grind: zone tiers, counters, achievements, Buddy's level (saved in their own block, see save.inc)
static u8 tiers[12];                                 // 0..5 normal tiers per zone, 6..11 the Insane-sect tiers
#define TZ (zone+(opt_diff==5?6:0))
// (the difficulty numbers: damage, hunger, gold and the rest are in main.c, DPV(), and can be changed in the options)
#define HP_MAX 5                 // hull plates you can fit (void bar + 2 plating each, at the smelter): every plate takes 3% off the damage the ship takes
static u8 hull_plates;           // saved in the smelter block (its spare byte), see ore.inc
#define SP_MAX 3                 // engine tunes, laser lenses and shield cells you can fit (smelter, SHIP PARTS): each is one step
static u8 sp_n[3];               // fitted: 0 engine tunes (+thrust), 1 laser lenses (+laser damage), 2 shield cells (+10 shield each); saved in the mining-log block's spare bytes, see ore.inc
// ---- SHIP POINTS: earned by shooting ships down (1), winning a fleet battle (10) and every level you gain (1); spent in the hangar's LEVEL tab
// on seven ship stats. Each stat has a top rank, so the ship never breaks the game however many points pile up. Saved in their own block (ore.inc).
enum { SK_SPEED, SK_TURN, SK_ARMOUR, SK_LASER, SK_SHIELD, SK_HOLD, SK_FUEL, NSK };
static u32 ship_pts; static u16 ship_rk[NSK];
static const u16 ship_rk_cap[NSK]={40,40,40,999,999,200,200};
static void ship_pts_add(s64 n){ if(n<=0) return; u64 v=(u64)ship_pts+(u64)n; ship_pts = v>4000000000u ? 4000000000u : (u32)v; }
static u32 ship_lv(void){ u32 s=1; for(int i=0;i<NSK;i++) s+=ship_rk[i]; return s; }
// how many points a spend of one step moves: step 0 is MAX (all it can take), else 100, 50, 5 or 1
static const u8 pt_steps[5]={0,100,50,5,1}; static const char *const pt_step_nm[5]={"MAX","100","50","5","1"};
static s64 pt_amount(int step, s64 have, s64 room){ s64 n = pt_steps[step] ? pt_steps[step] : have; if(n>have) n=have; if(n>room) n=room; return n<0?0:n; }
static int shield_max(void){ return 20+shield_lv*20+sp_n[2]*10+ship_rk[SK_SHIELD]*5; }
static u32 ml_total; static u16 ml_n[8];      // the mining log: ore pieces mined in all, and per ore (4..11); saved in a block of its own (ore.inc)
static int st_kills[11], st_fish, st_barrels, st_mined, st_dodges, st_planets, st_uniq, st_tiers, st_floors;
static u32 ach_done;                                 // one bit per achievement
static int pet_xp, pet_lv;
// ---- the drone outposts and Bolt's memory: one bit per star system with its outpost destroyed, how many data cores you hold
static u32 base_mask; static int data_cores, outposts_done, base_mode;   // base_mode: 1 while you are inside an outpost
static int tier_lock=-1;                                                           // the tier this dungeon run started at: beating the boss must not change the floor count under your feet
static int tier_now(void){ if(scene==1 && tier_lock>=0) return tier_lock; return (!endless && zone_cleared) ? tiers[TZ]+1 : 0; }     // 0 on a first run, 1+ when you go back down a cleared zone
static int dlv(void){ int d = endless ? w_dlv + (hellw() ? 2+hell_tier()/2 : 0) : zone + tier_now()*2; return d>30?30:d; }
static int zone_floors(void){ if(endless) return 9999; { int f=((zone+3)*(opt_diff==5?54:3)+tier_now()*3)*xo_v(XO_FLOORS)/100; return f<1 ? 1 : f; } }
static int gold_find=100;
// ---- FLOOR EVENTS: most dungeon floors roll one, with a twist or a goal
enum { FE_NONE, FE_VAULT, FE_NEST, FE_ELITE, FE_DARK, FE_SPEED, FE_CURSED, FE_RUSH, FE_BLESSED, FE_AMBUSH, FE_QUIET, NFE, FE_GAS, FE_CAVE };      // FE_GAS and FE_CAVE are mine-only: they sit after NFE so the random roll never picks them
static int mh_t=0;                                                                   // the mine hazard timer
static int mine_cell=-1, mine_n=0;                                                    // partial digging on the current floor only
// NFE is a sentinel, not a playable floor event. Explicit indices also cover mine-only events.
static const char *const fe_name[FE_CAVE+1]={
    [FE_NONE]="",[FE_VAULT]="TREASURE VAULT",[FE_NEST]="MONSTER NEST",[FE_ELITE]="ELITE HUNT",
    [FE_DARK]="DARK FLOOR",[FE_SPEED]="SPEED RUN",[FE_CURSED]="CURSED FLOOR",[FE_RUSH]="GOLD RUSH",
    [FE_BLESSED]="BLESSED SHRINE",[FE_AMBUSH]="AMBUSH",[FE_QUIET]="QUIET FLOOR",[NFE]="",
    [FE_GAS]="TOXIC GAS",[FE_CAVE]="CAVE-IN RISK"
};
static const char *floor_event_name(int ev){ return ev>=0 && ev<=FE_CAVE ? fe_name[ev] : ""; }
static const char *const fe_what[NFE]={"","CHESTS EVERYWHERE. SO ARE THE GUARDS","EXTRA MONSTERS. EXTRA GOLD","SLAY THE ELITES FOR A BIG REWARD","LESS LIGHT. DOUBLE LOOT","REACH THE STAIRS IN 60 SECONDS",
    "TOUGHER MONSTERS. BETTER LOOT","GOLD, GOLD, GOLD","A SHRINE BLESSES YOU","THEY ARE WAITING AT THE STAIRS","NOTHING HERE WANTS TO FIGHT. BREATHE"};
static int fl_ev=0, fl_need=0, fl_have=0, fl_bonus=100, fl_done=0; static u32 fl_end=0;
static int goldx(void){ static const u8 m[3]={1,2,5}; return m[opt_goldm%3]*(opt_baby?2:1)*xo_v(XO_GOLD); }      // OPTIONS: gold multiplier (BABY MODE doubles it)
static int xpx(void){ static const u8 m[3]={1,2,5}; return m[opt_xpm%3]*(opt_baby?2:1)*xo_v(XO_XP); }
static void earn(int g){ s64 v=sdiv((s64)g*gold_find*goldx(),100); if(hellw()) v=sdiv(v*(100+hell_tier()*15),100); if(fl_bonus!=100) v=sdiv(v*fl_bonus,100); if(endless && scene==1) loot=sadd(loot,v); else gold=sadd(gold,v); }
static u16 w_tint[6], w_mon[8]; static u8 w_styles[3]; static char w_name[24];
static u32 wseed;
static int wr(int n){ wseed = wseed*1103515245u + 12345u; return (int)((wseed>>16)%(u32)n); }
static u16 rgb15(int r,int g,int b){ if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; return (r>>3)|((g>>3)<<5)|((b>>3)<<10); }
// ---- your bug's look: built in-game from parts, like a creature creator. Its sprite is drawn at run time (32x32: the body fills
// the bottom half, wings, hats and antlers reach up into the top) and uses sprite palette bank 3 all for itself:
// 1 outline, 2-4 shell, 5 shine, 6-8 head, 9 eye, 10 antenna, 11 legs, 12 markings, 13 horn, 14 hat, 15 wings
typedef struct { char name[9]; u8 shell, ant, horn, eye, legs, pat; u16 col[8]; } BugLook;      // col: shell, head, eye, antenna, legs, markings, horn, wings
static BugLook look;
typedef struct { u8 shape, finish, mouth, legst, wings, tail, hat, x0; u16 c_hat, c_line; } BugX;   // the newer parts (saved in the look block, slot+0xA80)
static BugX bugx;
#define bug_name look.name
enum { LC_SHELL, LC_HEAD, LC_EYE, LC_ANT, LC_LEGS, LC_MARK, LC_HORN, LC_WING };
#define NPRESET 16
#define C15(r,g,b) ((u16)(((r)>>3)|(((g)>>3)<<5)|(((b)>>3)<<10)))
static const u16 preset_col[NPRESET]={ C15(92,108,148), C15(190,50,60), C15(50,140,60), C15(70,150,230), C15(230,100,80), C15(60,90,40), C15(120,60,180), C15(120,80,40), C15(220,170,40), C15(200,200,215), C15(245,245,255), C15(20,20,28), C15(250,220,60), C15(110,40,110), C15(240,130,180), C15(170,80,30) };
static const char *const preset_name[NPRESET]={"STEEL","RUBY","LEAF","SKY","CORAL","MOSS","VIOLET","OAK","GOLD","PEARL","WHITE","BLACK","SUN","PLUM","ROSE","RUST"};
static void bugx_default(void){ memset(&bugx,0,sizeof bugx); bugx.c_hat=C15(210,60,70); bugx.c_line=C15(14,16,28); }
static void bug_look_default(void){ scpy(look.name,"PIP"); look.shell=1; look.ant=0; look.horn=0; look.eye=0; look.legs=1; look.pat=0;
    look.col[LC_SHELL]=preset_col[0]; look.col[LC_HEAD]=rgb15(70,84,120); look.col[LC_EYE]=rgb15(240,240,250); look.col[LC_ANT]=rgb15(14,16,28);
    look.col[LC_LEGS]=rgb15(14,16,28); look.col[LC_MARK]=rgb15(30,36,60); look.col[LC_HORN]=rgb15(200,170,80); look.col[LC_WING]=rgb15(190,225,255); bugx_default(); }
static u16 shade15(u16 c, int k){ int r=(c&31)*k/16, g=((c>>5)&31)*k/16, b=((c>>10)&31)*k/16; if(r>31)r=31; if(g>31)g=31; if(b>31)b=31; return r|(g<<5)|(b<<10); }
static u16 lift15(u16 c, int k){ int r=(c&31), g=((c>>5)&31), b=((c>>10)&31); r+=(31-r)*k/16; g+=(31-g)*k/16; b+=(31-b)*k/16; return r|(g<<5)|(b<<10); }
static u16 mix15(u16 a, u16 b, int t){ int r=((a&31)*(16-t)+(b&31)*t)>>4, g=(((a>>5)&31)*(16-t)+((b>>5)&31)*t)>>4, bl=(((a>>10)&31)*(16-t)+((b>>10)&31)*t)>>4; return r|(g<<5)|(bl<<10); }
static void obj_palette(void){
    for(int i=0;i<16;i++) OBJ_PAL[i]=obj_pal[i];
    u16 sh=look.col[LC_SHELL], wg=look.col[LC_WING];
    OBJ_PAL[2]=shade15(sh,8); OBJ_PAL[3]=sh; OBJ_PAL[4]=lift15(sh,7);              // the jaws in first person take the shell colour
    for(int i=0;i<16;i++){ u16 c=OBJ_PAL[i]; OBJ_PAL[16+i]=shade15(c,11); OBJ_PAL[32+i]=shade15(c,7); }
    volatile u16 *P=OBJ_PAL+48; for(int i=0;i<16;i++) P[i]=0;
    P[1]=bugx.c_line;
    switch(bugx.finish%4){                                                          // the shell's finish: how it catches the light
        case 1: P[2]=shade15(sh,9); P[3]=sh; P[4]=lift15(sh,4); P[5]=lift15(sh,7); break;                         // matte
        case 2: P[2]=shade15(sh,5); P[3]=shade15(sh,12); P[4]=lift15(sh,6); P[5]=lift15(sh,11); break;            // metal
        case 3: P[2]=mix15(shade15(sh,9),wg,4); P[3]=sh; P[4]=mix15(lift15(sh,7),wg,7); P[5]=lift15(wg,12); break; // pearl
        default: P[2]=shade15(sh,8); P[3]=sh; P[4]=lift15(sh,7); P[5]=lift15(sh,13); }                           // shiny
    P[6]=shade15(look.col[LC_HEAD],9); P[7]=look.col[LC_HEAD]; P[8]=lift15(look.col[LC_HEAD],6);
    P[9]=look.col[LC_EYE]; P[10]=look.col[LC_ANT]; P[11]=look.col[LC_LEGS]; P[12]=look.col[LC_MARK]; P[13]=look.col[LC_HORN]; P[14]=bugx.c_hat; P[15]=wg;
}
// ---- drawing it. Art coordinates: x 0..27 runs from the tail to the head, y 0 is the top of a plain shell, the feet touch y 13.
// The picture faces left. Extra parts (wings, horns, hats...) get an outline of their own afterwards.
EW static u8 bug_px[32*64];                                                         // a picture buffer: your bug (32x32), the humanoid (32x64), a kart (32x16)
static int bhind=0;                                                                  // 1: only paint empty pixels (a part tucked behind the shell)
#define BP(x,y,v) do{ int xx_=29-(x), yy_=(y)+18; if(xx_>=0&&xx_<32&&yy_>=0&&yy_<32 && !(bhind && bug_px[yy_*32+xx_])) bug_px[yy_*32+xx_]=(u8)(v); }while(0)
#define XP(x,y,v) BP(x,y,(v)|0x80)
static int bget(int x, int y){ int xx=29-x, yy=y+18; return (xx>=0&&xx<32&&yy>=0&&yy<32) ? bug_px[yy*32+xx]&0x7F : 0; }
static void bell(int ex, int ey, int rx4, int ry4, int c){                          // a filled ellipse (radii in quarter pixels), as an extra part
    for(int y=ey-(ry4>>2)-1;y<=ey+(ry4>>2)+1;y++) for(int x=ex-(rx4>>2)-1;x<=ex+(rx4>>2)+1;x++){ int dx=(x-ex)*4, dy=(y-ey)*4; if(dx*dx*ry4*ry4+dy*dy*rx4*rx4 <= rx4*rx4*ry4*ry4) XP(x,y,c); } }
static void bpts(const s8 *p, int n, int ox, int oy, int c, int extra){ for(int i=0;i<n;i++){ if(extra) XP(ox+p[i*2],oy+p[i*2+1],c); else BP(ox+p[i*2],oy+p[i*2+1],c); } }
static void bpoly(const s8 *w, int n, int ox, int oy, int c){                       // a filled polygon (point-in-polygon at pixel centres), as an extra part
    for(int y=oy-16;y<=oy+16;y++) for(int x=ox-16;x<=ox+16;x++){ int in=0; for(int i=0,j=n-1;i<n;j=i++){ int yi=oy+w[i*2+1], yj=oy+w[j*2+1], xi=ox+w[i*2], xj=ox+w[j*2];
        if((yi>y)!=(yj>y)){ int d=yj-yi, lhs=(x*2+1)*d, rhs=(xj-xi)*(2*y+1-2*yi)+2*xi*d; if(d>0 ? lhs<rhs : lhs>rhs) in^=1; } } if(in) XP(x,y,c); } }
static int btop(int x){ for(int y=-14;y<11;y++){ int v=bget(x,y); if(v) return y; } return 11; }       // the top of the shell at column x
static void bug_draw(int frame){
    for(int i=0;i<32*32;i++) bug_px[i]=0;
    int s=look.shell%3, a=9+s, cx=11+s, hx=s==2?24:21+s*2, shp=bugx.shape%5, fin=bugx.finish%4;
    s32 cx8=cx*256, cy8=(int)(10.6*256), a8=a*256;                                     // the shell
    for(int y=-8;y<=10;y++) for(int x=0;x<28;x++){
        s32 b8 = shp==1 ? (int)(10.6*256) : shp==2 ? (int)(6.6*256) : (int)(8.6*256); if(shp==4 && x<cx) b8 += (cx-x)*3*256/a;   // dome, flat, hump
        s32 nx=((x*256+128)-cx8)*256/a8, ny=((y*256+128)-cy8)*256/b8, r2=(nx*nx+ny*ny)>>8;
        if(r2>256) continue;
        if(r2>205 || y==10){ BP(x,y,1); continue; }
        s32 lit=(-nx*115 - ny*243)>>8; int c = lit>192?5 : lit>107?4 : lit>13?3 : 2;
        if(fin==1 && c==5) c=4;                                                                   // matte: no hot spot
        if(fin==2) c = ny<-175 ? 5 : ny<-95 ? 4 : ny<5 ? 2 : ny<105 ? 3 : 4;                      // metal: bands of reflection
        if(((x+1)%4==0) && y>2 && c>2 && fin!=2) c--;                                             // the plates
        int mk=0, Y=y+16;
        if(r2<190) switch(look.pat%12){
            case 1: mk=(x/3)%2==0 && y>2; break;                                       // stripes
            case 2: mk=((x*5+Y*3)%7)==0 && x>2; break;                                 // spots
            case 3: mk=ny>40 && ny<170; break;                                         // a band
            case 4: mk=((x+Y)&3)==0; break;                                            // checks
            case 5: { int z=x%6; z = z<3 ? z : 5-z; mk=((Y+z)%4)==0; } break;          // zigzag
            case 6: mk=(x%3==1 && Y%3==1); break;                                      // dots
            case 7: { int dx=(x%6)-3, dy=(Y%6)-3; if(dx<0)dx=-dx; if(dy<0)dy=-dy; mk=dx+dy<=1; } break;   // diamonds
            case 8: mk=((x*2+(Y*Y)/5)%7)<2; break;                                     // tiger
            case 9: mk=x<cx; break;                                                    // half and half
            case 10: mk=((x*37+Y*91+((x*Y)&7))%6)==0; break;                           // speckles
            case 11: mk=(r2>>5)&1; break;                                              // rings
        }
        BP(x,y, mk?12:c);
    }
    if(shp==3) for(int x=cx-a+3;x<=cx+a-3;x+=3){ int t=btop(x); XP(x,t-1,4); XP(x,t-2,5); }       // spikes along the back
    // ---- anchors, measured from the shell that was just drawn: wings root at the back of the shell top, horns and hats at the head (hx, top row 6), tails at the rear edge
    { int wx=cx-3, wy=btop(wx), t2=btop(cx-6); if(t2<wy) wy=t2; if(wy>8) wy=8;
      bhind=1;                                                                         // wings tuck behind the shell: only empty pixels
      switch(bugx.wings%9){
        case 1: bell(cx-2,wy-3,15,12,15); bell(cx-5,wy-2,10,9,15); break;                                                   // little wings
        case 2: bell(cx-7,wy-4,22,12,15); bell(cx-3,wy-2,20,10,3); for(int x=cx-6;x<=cx;x++) XP(x,wy-4,4); break;                   // beetle
        case 3: bell(cx+1,wy-7,22,20,15); bell(cx-5,wy-3,16,12,15); XP(cx+1,wy-8,12); XP(cx,wy-7,12); XP(cx+2,wy-6,12); XP(cx-5,wy-3,12); XP(cx-1,wy-4,1); XP(cx-2,wy-3,1); break;   // butterfly
        case 4: { static const s8 w[]={1,0, 0,-6, -3,-10, -7,-9, -12,-7, -10,-4, -8,-5, -6,-2, -4,-4, -2,-1, 0,0}; bpoly(w,11,cx,wy,15);   // bat
                for(int k=1;k<=3;k++){ XP(cx-3-k*2,wy-9+k,1); XP(cx-2-k*2,wy-8+k,1); } } break;
        case 5: bell(cx-2,wy-8,10,28,15); bell(cx-6,wy-5,8,20,15); for(int y=wy-13;y<=wy-3;y+=3) BP(cx-2,y,5); break;           // fairy
        case 6: { static const s8 w[]={1,0, 0,-8, -1,-14, -3,-12, -5,-15, -7,-11, -9,-13, -11,-8, -12,-4, -9,-5, -7,-2, -4,-4, -2,-1};   // dragon: three-fingered, scalloped
                bpoly(w,13,cx,wy,15); for(int k=1;k<=4;k++){ XP(cx-k*2,wy-2-k,1); XP(cx-k*2-1,wy-1-k,1); } XP(cx+1,wy-8,12); XP(cx,wy-9,12); } break;
        case 7: { static const s8 w[]={1,0, -1,-7, -3,-12, -6,-15, -9,-14, -11,-11, -11,-7, -9,-4, -6,-2, -3,0};                  // angel: a tall feathered sweep
                bpoly(w,10,cx,wy,15); for(int k=0;k<4;k++){ XP(cx-2-k*2,wy-3-k*2,5); XP(cx-3-k*2,wy-3-k*2,5); } } break;
        case 8: bell(cx-5,wy-3,24,6,15); bell(cx-8,wy-1,22,5,15); for(int x=cx-9;x<=cx-1;x+=2) XP(x,wy-3,5); break;                  // dragonfly: two long thin pairs
      }
      bhind=0; }
    switch(look.horn%10){                                                              // horns: all hang off the head anchor hx
        case 1: { int bx=cx-2, t=btop(bx); XP(bx,t-1,13); XP(bx,t-2,13); XP(bx+1,t-3,13); XP(bx-1,t,13); } break;
        case 2: for(int k=0;k<2;k++){ int bx=cx-1-k*5, t=btop(bx); XP(bx,t-1,13); XP(bx,t-2,13); XP(bx+1,t-3,13); } break;
        case 3: { static const s8 h[]={2,6, 3,6, 3,5, 4,5, 4,4, 5,4, 5,3, 5,2, 4,1, 3,5, 4,6}; bpts(h,11,hx,0,13,1); } break;                         // rhino
        case 4: { static const s8 h[]={1,5, 2,4, 2,3, 3,2, 3,1, 4,0, 4,-1, 5,-2}; for(int i=0;i<8;i++) XP(hx+h[i*2],h[i*2+1],(i&1)?13:9); } break;       // unicorn
        case 5: { static const s8 h[]={-1,5, -1,4, -2,3, -2,2, -3,1, -3,0, -4,-1, -1,2, 0,1, -2,0, -1,-1, -3,-1, -3,-2, 1,5, 1,4, 2,3, 2,2, 3,1, 3,0, 2,2, 4,2, 3,0, 4,-1}; bpts(h,23,hx,0,13,1); } break;   // antlers
        case 6: { static const s8 h[]={-1,5, -2,4, -3,3, -3,2, -2,1, -2,0, 2,5, 3,4, 4,3, 4,2, 3,1, 3,0}; bpts(h,12,hx,0,13,1); } break;             // bull: two horns bowing out and up
        case 7: { static const s8 h[]={1,5, 0,4, -1,3, -2,2, -3,1, -4,0, -5,-1, -6,-2, -7,-2, 0,5, -1,4, -2,3, -3,2, -4,1, -5,0}; bpts(h,14,hx,0,13,1); } break;   // blade: long, swept back
        case 8: { static const s8 h[]={1,5, 1,4, 1,3, 1,2, 1,1, 1,0, 1,-1, 0,3, -1,3, -1,2, -1,1, -1,0, 2,3, 3,3, 3,2, 3,1, 3,0}; bpts(h,17,hx,0,13,1); } break;   // trident
        case 9: { static const s8 h[]={1,5, 0,4, -1,3, -2,3, -3,4, -3,5, -2,5, -1,4, -2,4}; bpts(h,9,hx,0,13,1); XP(hx+3,5,13); XP(hx+4,4,13); XP(hx+4,3,13); XP(hx+3,2,13); XP(hx+2,2,13); XP(hx+2,3,13); } break;   // ram curls
    }
    { int ox=0; for(int x=0;x<8;x++) if(bget(x,9)){ ox=x-2; break; }                          // the rear edge of the shell at row 9
      switch(bugx.tail%8){                                                               // tails at the back
        case 1: { static const s8 t[]={1,8, 0,8, -1,7, -2,6, 1,7}; bpts(t,5,ox,0,2,1); XP(ox-2,5,1); } break;   // stinger
        case 2: { static const s8 t[]={1,4, 0,3, 1,6, 0,6, -1,6, 1,8, 0,9}; bpts(t,7,ox,0,4,1); } break;    // spikes
        case 3: { static const s8 t[]={1,9, 0,9, -1,8, -1,7, 0,6, 1,6, 1,7}; bpts(t,7,ox,0,3,1); } break;   // curly
        case 4: { static const s8 t[]={1,9, 0,10, -1,11, -2,12, -2,13}; bpts(t,5,ox,0,3,1); } break;        // long
        case 5: bell(ox,9,9,10,4); XP(ox-1,8,5); XP(ox,8,5); XP(ox-1,10,2); break;                       // fluffy puff
        case 6: { static const s8 t[]={1,9, 0,9, -1,9, -2,9, 0,8, -1,7, -2,6, 0,10, -1,11, -2,12, -2,10, -2,8}; bpts(t,12,ox,0,3,1); } break;   // fan: three rays
        case 7: { static const s8 t[]={1,9, 0,10}; bpts(t,2,ox,0,3,1); bell(ox+1,11,7,7,13); XP(ox+1,10,5); } break;   // club: a stick and a heavy end
      } }
    { int on=bugx.x0%8; if(on){ int ox=cx+3, t=btop(ox); for(int d=-2;d<=2;d++){ int u=btop(ox+d); if(u<t) t=u; }                           // ornaments ride the front half of the shell top
        #define OF(dx,dy,c) XP(ox+(dx), t+(dy), c)
        #define OFILL(dx,c) do{ for(int y_=t; y_<btop(ox+(dx)); y_++) XP(ox+(dx),y_,c); }while(0)
        switch(on){
          case 1: OF(0,-1,14); OF(-1,-2,14); OF(0,-2,12); OF(1,-2,14); OF(0,-3,14); OFILL(0,14); break;                         // gem
          case 2: for(int d=-2;d<=2;d++){ OF(d,-1,14); OFILL(d,14); } for(int d=-1;d<=1;d++) OF(d,-2,14); OF(0,-3,14); OF(0,-2,12); break;   // sail
          case 3: for(int k=1;k<=6;k++) OF(0,-k,13); OFILL(0,13); for(int x=1;x<=3;x++) for(int y=-6;y<=(x==3?-5:-4);y++) OF(x,y,14); OF(1,-5,12); break;   // flag
          case 4: OF(0,-1,13); OF(0,-2,13); OFILL(0,13); for(int d=-2;d<=2;d++) OF(d,-3,14); for(int d=-1;d<=1;d++) OF(d,-4,14); OF(-1,-3,9); OF(1,-4,9); break;   // mushroom
          case 5: OF(0,-1,13); OF(0,-2,13); OF(0,-3,13); OFILL(0,13); OF(0,-4,14); OF(0,-5,9); break;                           // candle
          case 6: OF(-2,-1,14); OF(0,-2,14); OF(2,-1,14); OF(-1,-1,10); OF(1,-1,10); OF(-2,0,10); OF(2,0,10); OF(0,-1,10); OF(0,-3,14); OF(-1,-2,9); OFILL(-2,10); OFILL(2,10); break;   // flowers
          case 7: OF(0,-1,10); OF(0,-2,10); OFILL(0,10); OF(-1,-3,14); OF(-2,-3,14); OF(1,-3,14); OF(2,-4,14); OF(0,-3,10); break;   // sprout
        } } }
    for(int y=0;y<14;y++) for(int x=0;x<28;x++){                                     // the head: a small ellipse in front
        s32 dx=(x*256+128)-(hx*256+128), dy=(y*256+128)-(int)(8.5*256);
        s32 r2=((dx*dx)/(int)(3.2*3.2*256) + (dy*dy)/(int)(2.6*2.6*256));
        if(r2>256) continue; int cur=bget(x,y); if(cur>1) continue;
        BP(x,y, r2>158 ? 1 : (y<8?7:6)); }
    switch(look.eye%8){                                                                // eyes
        case 0: BP(hx+1,8,9); break;
        case 1: BP(hx,7,9); BP(hx+1,7,9); BP(hx,8,9); BP(hx+1,8,9); BP(hx+2,8,1); break;
        case 2: for(int y=6;y<=8;y++) for(int x=hx;x<=hx+2;x++) XP(x,y,9); BP(hx+2,7,1); BP(hx+1,7,1); break;          // googly
        case 3: BP(hx,8,1); BP(hx+1,8,1); BP(hx+2,8,1); BP(hx+1,9,9); break;                                            // sleepy
        case 4: BP(hx,8,9); BP(hx+1,8,9); BP(hx-1,6,1); BP(hx,6,1); BP(hx+1,7,1); BP(hx+2,7,1); break;                 // angry
        case 5: BP(hx+1,8,9); BP(hx+1,7,9); BP(hx,8,9); BP(hx+2,8,9); BP(hx+1,9,9); BP(hx+1,8,5); break;               // starry
        case 6: for(int y=6;y<=8;y++) for(int x=hx-1;x<=hx+1;x++) XP(x,y,9); BP(hx,7,1); break;                          // one big eye
        case 7: for(int x=hx-1;x<=hx+3;x++){ BP(x,7,1); BP(x,8,1); } BP(hx+2,7,9); break;                               // shades
    }
    switch(bugx.mouth%6){                                                              // mouths
        case 1: BP(hx+2,10,1); BP(hx+3,9,1); break;                                                                     // a smile
        case 2: XP(hx+4,9,13); XP(hx+4,10,13); break;                                                                   // jaws
        case 3: { static const s8 m[]={4,8, 5,8, 6,9, 4,10, 5,11, 6,10}; bpts(m,6,hx,0,13,1); } break;                  // pincers
        case 4: BP(hx+2,10,9); BP(hx+2,11,9); BP(hx+3,10,9); XP(hx+3,11,9); break;                                     // fangs
        case 5: XP(hx+4,10,12); XP(hx+5,10,12); XP(hx+5,11,12); break;                                                  // tongue out
    }
    { int at=look.ant%8;                                                               // antennae (two: the far one a pixel behind)
      if(at<3){ static const s8 antA[3][9][2]={{{2,5},{3,4},{4,3},{5,2},{6,2},{1,5},{1,4},{2,3},{2,2}},{{2,5},{2,4},{2,3},{2,2},{2,1},{3,5},{3,4},{3,3},{3,2}},{{2,5},{3,5},{4,5},{5,6},{6,7},{1,5},{2,4},{3,4},{4,4}}};
          for(int k=0;k<9;k++){ int ax=hx+antA[at][k][0]; if(ax>29) ax=29; BP(ax, antA[at][k][1], 10); } }
      else if(at<7){ static const s8 a3[]={2,5, 3,4, 3,3, 4,2, 4,1, 5,0, 2,3, 4,4, 3,1, 5,2, 4,-1, 6,1};      // feathery
          static const s8 a4[]={2,5, 3,4, 3,3, 4,2, 4,1};                                                         // clubbed
          static const s8 a5[]={2,5, 3,4, 2,3, 3,2, 4,1, 3,0, 4,-1, 5,-2};                                       // zigzag
          static const s8 a6[]={2,5, 2,4, 2,3, 1,2, 0,1, -1,0, -2,-1, -4,-2, -6,-2, -8,-1, -10,0, -12,1, -3,-2, -5,-2, -7,-2};   // long whips
          const s8 *pt = at==3 ? a3 : at==4 ? a4 : at==5 ? a5 : a6; int n = at==3 ? 12 : at==4 ? 5 : at==5 ? 8 : 15;
          bpts(pt,n,hx-1,0,10,0); bpts(pt,n,hx,0,10,0);
          if(at==4){ XP(hx+4,0,10); XP(hx+5,0,10); XP(hx+4,-1,10); XP(hx+5,-1,10); } } }
    { static const u8 legx[3][8]={{3,8,13,18,0,0,0,0},{3,6,9,12,15,18,0,0},{2,4,7,9,12,14,16,18}}; static const u8 legn[3]={4,6,8}; int ls=bugx.legst%4;   // legs
      for(int k=0;k<legn[look.legs%3];k++){ int lx=legx[look.legs%3][k]+s; int fwd=((k+frame)&1)==0; int d=fwd?1:-1;
          BP(lx,11,11); BP(lx+d,12,11); BP(lx+d,13,11);
          if(ls==1){ BP(lx+1,11,11); BP(lx+d+1,12,11); BP(lx+d+1,13,11); }                                   // chunky
          if(ls==2){ BP(lx-1,12,1); BP(lx+d+1,12,1); }                                                       // hairy
          if(ls==3){ BP(lx+d,13,14); BP(lx+d+(d>0?1:-1),13,14); } } }                                         // boots
    switch(bugx.hat%16){                                                               // hats sit on the head (its top is near y 6)
        case 1: for(int x=hx-2;x<=hx+1;x++) XP(x,4,14); for(int x=hx-3;x<=hx+5;x++) XP(x,5,14); break;                                   // cap
        case 2: for(int x=hx-3;x<=hx+3;x++) XP(x,5,14); for(int y=-1;y<=4;y++) for(int x=hx-2;x<=hx+2;x++) XP(x,y,y==3?12:14); break;   // top hat
        case 3: { static const s8 b[]={-2,3, -3,3, -3,4, -3,5, -2,5, 0,3, 1,3, 1,4, 1,5, 0,5, -1,4}; bpts(b,11,hx,0,14,1); } break;       // bow
        case 4: for(int x=hx-3;x<=hx+3;x++){ XP(x,4,14); XP(x,5,14); } XP(hx-3,3,14); XP(hx-3,2,14); XP(hx,3,14); XP(hx,2,14); XP(hx+3,3,14); XP(hx+3,2,14); BP(hx,4,9); break;   // crown
        case 5: { static const s8 r[6][2]={{-3,3},{-2,2},{-2,1},{-1,1},{-1,0},{0,0}}; for(int i=0;i<6;i++){ int y=5-i; for(int x=hx+r[i][0];x<=hx+r[i][1];x++) XP(x,y,(y==4||y==2)?12:14); } XP(hx,-1,9); } break;   // party hat
        case 6: BP(hx-1,4,9); XP(hx-2,4,14); XP(hx,4,14); XP(hx-1,3,14); XP(hx-1,5,14); break;                                           // flower
        case 7: for(int x=hx-2;x<=hx+2;x++){ BP(x,1,14); BP(x,3,14); } BP(hx-3,2,14); BP(hx+3,2,14); break;                             // halo
        case 8: for(int x=hx-3;x<=hx+3;x++){ XP(x,5,12); XP(x,4,14); } for(int x=hx-2;x<=hx+2;x++) XP(x,3,14); XP(hx,2,9); XP(hx,1,9); break;   // beanie
        case 9: for(int x=hx-2;x<=hx+2;x++){ XP(x,4,14); XP(x,5,14); } bell(hx,1,14,11,14); break;                                     // chef
        case 10: for(int x=hx-3;x<=hx+3;x++){ XP(x,5,14); XP(x,6,12); } for(int x=hx-2;x<=hx+2;x++) XP(x,4,14); break;                 // helmet
        case 11: for(int x=hx-2;x<=hx+2;x++){ XP(x,4,14); XP(x,5,14); } { static const s8 v[]={-3,4, -4,3, -4,2, -3,1, 3,4, 4,3, 4,2, 3,1}; bpts(v,8,hx,0,13,1); } break;   // viking
        case 12: for(int x=hx-3;x<=hx+3;x++) XP(x,5,14); for(int x=hx-1;x<=hx+2;x++) XP(x,4,14); for(int x=hx-1;x<=hx+1;x++) XP(x,3,14); XP(hx,2,14); XP(hx+1,2,14); XP(hx+1,1,14); XP(hx+2,0,14); XP(hx,4,12); break;   // wizard
        case 13: for(int x=hx-4;x<=hx+4;x++) XP(x,5,14); XP(hx-4,4,14); XP(hx+4,4,14); for(int y=2;y<=4;y++) for(int x=hx-2;x<=hx+2;x++) XP(x,y,y==4?12:14); XP(hx,2,13); break;   // cowboy
        case 14: for(int x=hx-4;x<=hx+4;x++) XP(x,5,14); for(int x=hx-3;x<=hx+3;x++) XP(x,4,14); for(int x=hx-2;x<=hx+2;x++) XP(x,3,14); XP(hx-4,4,14); XP(hx+4,4,14); BP(hx,4,9); BP(hx,3,9); BP(hx-1,3,12); BP(hx+1,3,12); break;   // pirate
        case 15: for(int x=hx-2;x<=hx+2;x++) XP(x,5,14); for(int x=hx-2;x<=hx+2;x+=2) XP(x,4,14); XP(hx,4,14); XP(hx,3,14); BP(hx,5,9); break;   // tiara
    }
    for(int i=0;i<32*32;i++) if(!bug_px[i]){ int y=i>>5, x=i&31, o=0;                  // outlines round the extra parts
        if(x>0){ int v=bug_px[i-1]; if((v&0x80) && (v&0x7F)!=1) o=1; } if(x<31){ int v=bug_px[i+1]; if((v&0x80) && (v&0x7F)!=1) o=1; }
        if(y>0){ int v=bug_px[i-32]; if((v&0x80) && (v&0x7F)!=1) o=1; } if(y<31){ int v=bug_px[i+32]; if((v&0x80) && (v&0x7F)!=1) o=1; }
        if(o) bug_px[i]=1; }
    for(int i=0;i<32*32;i++) bug_px[i]&=0x7F;
}
#undef BP
#undef XP
static void px_tiles(int w, int h, int tile){                                       // pack bug_px (w x h) into 4bpp sprite tiles, in order
    volatile u16 *v = OBJ_VRAM + (tile-512)*16;
    for(int ty=0;ty<h/8;ty++) for(int tx=0;tx<w/8;tx++) for(int y=0;y<8;y++) for(int x=0;x<8;x+=4){
        const u8 *p=&bug_px[(ty*8+y)*w + tx*8+x]; *v++ = (p[0]|(p[1]<<4)) | ((p[2]|(p[3]<<4))<<8); }
}
static void bug_tiles_to_vram(int frame, int tile){ bug_draw(frame); px_tiles(32,32,tile); }
static void hum_build(void); EW static u8 hum_fr, hum_cur; static void hum_set(int f);   // the humanoid's pose (see hum_draw)
static void bug_build(void){ obj_palette(); bug_tiles_to_vram(0,T_BUGSIDE); bug_tiles_to_vram(1,T_BUGSIDE2); hum_build(); }
static int bug_tile(int frame){ return frame&1 ? T_BUGSIDE2 : T_BUGSIDE; }
static void bug_obj(int slot, int cx, int body_cy, int mtx, int pd){                // your bug's 32x32 picture: (cx, body_cy) is the middle of its body, pd the matrix's height scale (256 = 1x)
    int cy=body_cy-8*256/(pd?pd:256);
    shadow_oam[slot].a0=((cy-32)&255)|(1<<8)|(1<<9); shadow_oam[slot].a1=((cx-32)&511)|(mtx<<9)|(2<<14); }
#define BUG_BANK (3<<12)
static void name_of(u32 wn, char *b){
    static const char *const syl[32]={"ZA","KOR","MI","LUX","PO","BRA","NU","TIK","VO","RAN","SPI","GLO","QUA","FEN","DOR","ULM","OB","TEL","YAR","SNU","GRIB","OLO","PEM","VAX","HU","LIM","CRO","DIZ","WOB","ESK","TAN","JIB"};
    static const char *const suf[8]={""," PRIME"," II"," MAJOR"," MINOR"," X"," IX"," B"};
    wseed = gsk(101) ^ (wn*2654435761u) ^ (wn>>7)*0x85EBCA6Bu;
    b[0]=0; int n=2+wr(2); for(int i=0;i<n;i++) scat(b,syl[wr(32)]); scat(b,suf[wr(8)]);
}
// ---- planet DNA. Every world is grown from its own code: the shape of the land, the sea, the sky, the hour, the weather,
// what grows there, whether a city stands on it, what it is known for. The parts multiply out to more than an unvigintillion
// (10 to the 66th) different planets, and the galaxy keeps making new clusters of them for as long as you fly.
typedef struct { u8 style, rough, hour, weather, grav, city, csize, snow, sand, tagline, fauna, ruins, fossils, beetles, cliffs, twotone; u16 bld, sky, road, alt; u8 flora[4]; u8 weird, ntr; u16 tr[4]; u8 cls, mood, snowl, hs; u32 tseed, cseed; u8 psz; } WorldDNA;     // psz: how big the planet is, 0 tiny .. 5 giant
static WorldDNA wd;
// ---- PLANET CLASS: one choice that ties a whole world together - its land, sea, colours, weather, plants, life, city and temper.
enum { PC_TEMPERATE, PC_MOUNTAIN, PC_MEADOW, PC_OCEAN, PC_DESERT, PC_ICE, PC_JUNGLE, PC_DEATH, PC_ECUMENOPOLIS, PC_PARADISE, PC_INFERNO, PC_BRIMSTONE, PC_OBSIDIAN, PC_BONE, PC_BLOODSEA, PC_COCYTUS, NPC };
static const char *const pc_name[NPC]={"TEMPERATE WORLD","MOUNTAIN WORLD","MEADOW WORLD","OCEAN WORLD","DESERT WORLD","ICE WORLD","JUNGLE WORLD","DEATH PLANET","CITY PLANET","PARADISE","INFERNO","BRIMSTONE","OBSIDIAN","BONE WORLD","BLOOD SEA","FROZEN HELL"};
enum { MOOD_LOVE, MOOD_MEH, MOOD_HATE };
static const char *const mood_name[3]={"THE LOCALS ADORE YOU.","THE LOCALS DO NOT CARE.","THE LOCALS HATE YOU."};
static int hellw(void){ return wd.cls>=PC_INFERNO && wd.cls<NPC; }                              // one of the six HELL WORLDS (only out in the galaxy)
static int hell_tier(void){ int t=1+w_dlv/4; return t>10?10:t; }                                 // T1..T10: grows the further out you fly (4 danger per tier, like the zone tiers)
// ---- MUSIC LOOKS AT THE WORLD (called by the music engine in sound.inc, once when a tune starts and once per bar)
static void mus_gather(int n, int full){
    int o=(n==0||n==1);
    mus.low = (hearts>0 && hearts*4 < maxh) ? 1 : 0;
    mus.night = (n==0 && wd.hour==2) ? 1 : 0;
    mus.tadj = (n==0 && wd.hour==1) ? 1 : 0;
    mus.amb = 0; mus.drumsf = 0;
    if(n==0){ if(wd.weather==1) mus.amb=2; else if(wd.weather==3) mus.amb=3; else if(wd.cls==PC_OCEAN || wd.cls==PC_BLOODSEA) mus.amb=1; }
    else if(n==1) mus.amb=2;
    else if(n==4) mus.drumsf=1;
    if(full){
        u32 s=wd.tseed*2654435761u + (u32)(endless?world_no:zone)*40503u + (u32)galaxy_seed*0x9E3779B1u;
        if(n==1) s += (u32)depth_no*7919u + 0x51ED;
        if(n==2||n==5) mus.lock=1;
        mus.seed ^= s;
        if(o){ int c=wd.cls; mus.mforce=-1;
            if(hellw() || c==PC_DEATH) mus.mforce = (c==PC_INFERNO||c==PC_BRIMSTONE) ? 3 : 6;
            else if(c==PC_PARADISE||c==PC_MEADOW) mus.mforce = 4;
            else if(c==PC_ICE) mus.mforce = 2;
            else if(c==PC_DESERT) mus.mforce = 3;
            else if(c==PC_ECUMENOPOLIS) mus.mforce = 5;
            if(n==1 && mus.mforce<0) mus.mforce = 1;
            if(n==1 && depth_no>=3 && !hellw() && c!=PC_DEATH) mus.mforce = 3; }
    }
}
static int deadly(void){ return wd.cls==PC_DEATH || hellw(); }
static int deadly_mul(void){ return wd.cls==PC_DEATH ? 2 : hellw() ? 2+hell_tier()/4 : 1; }     // how many times harder everything bites: x2 at T1-3, x3 at T4-7, x4 at T8-10
// ---- WEIRD TRAITS: 40 kinds of weirdness x 25 strengths = 1000 traits, each with its own name. A weird world (one in 111, out in the
// galaxy) stacks 1 to 4 of them. wlv[kind] is how strong that kind is on this world (0 = not here, 1..25), wcol[kind] its colour.
enum { MW_GLITCH, MW_RAINBOW, MW_TINY, MW_SPIKES, MW_GIANTS, MW_ZEROG, MW_METAL, MW_VOID, MW_METEOR, MW_MIRROR, MW_DISCO, MW_WOBBLE, MW_SHRINK, MW_JUNGLE,
       MW_SHY, MW_ANGRY, MW_STICKY, MW_ICE, MW_SING, MW_SUNS, MW_RINGS, MW_STRIPES, MW_CHECKER, MW_FOG, MW_GHOSTS, MW_SWARM, MW_HEAT, MW_FROST, MW_FLOOD,
       MW_DROUGHT, MW_NEGATIVE, MW_SEPIA, MW_MOONS, MW_AURORA, MW_LUCK, MW_HEALING, MW_BADAIR, MW_MAGNET, MW_SHYORE, MW_TERRACES, NMW };
#define NTRAIT (NMW*25)
static u8 wlv[NMW]; static u16 wcol[NMW];
#define WL(m) (wlv[m])
static const char *const mw_name[NMW]={"GLITCH","RAINBOW","TINY PLANET","SPIKES","GIANTS","ZERO-G","METAL GROUND","VOID","METEORS","MIRROR SKY","DISCO","WOBBLE","SHRINK RAY","JUNGLE",
    "SHY LIFE","ANGRY LIFE","STICKY GROUND","ICE","SINGING ROCKS","SUNS","RINGS","STRIPES","CHECKERS","FOG","GHOSTS","SLUG SWARM","HEAT","FROST","FLOOD",
    "DROUGHT","NEGATIVE","OLD PHOTO","MOONS","AURORA","LUCK","HEALING AIR","BAD AIR","MAGNET","SHY ORE","TERRACES"};
static const char *const mw_adj[25]={"FAINT","MILD","SOFT","LAZY","GENTLE","ODD","RESTLESS","BUSY","STRONG","WILD","LOUD","GRUMPY","FIERCE","MAD","FURIOUS",
    "FERAL","CRAZY","SAVAGE","EXTREME","INSANE","CHAOTIC","ABSURD","MONSTROUS","IMPOSSIBLE","FORBIDDEN"};
static const char *const mw_quip[NMW]={"MY SENSORS SAY... ERROR. HELLO?","I FEEL SICK. I HAVE NO STOMACH.","I CAN SEE MY OWN BACK FROM HERE.","DO NOT SIT DOWN.","I FEEL SMALL. SMALLER. HELP.",
    "WHEEEEE. SORRY. WHEEEEE.","WE ARE RICH. OR SHINY. OR BOTH.","I AM NOT SCARED. YOU ARE SCARED.","HEADS UP. NO, REALLY. UP.","THE SKY IS THE GROUND. GOOD LUCK.",
    "I CANNOT DANCE. I AM DANCING.","THE HILLS ARE BREATHING. NORMAL.","YOU LOOK... COMPACT.","THE PLANTS ARE WINNING.","EVERYTHING RUNS FROM US. RUDE.",
    "EVERYTHING HATES US. ALSO RUDE.","MY WHEELS ARE STUCK. SO ARE YOU.","WE ARE NOT WALKING. WE ARE SLIDING.","THE ROCKS ARE SINGING. OFF KEY.","TOO MANY SUNS. PICK ONE.",
    "NICE RINGS. VERY FANCY PLANET.","WHO PAINTED THE GROUND?","IT IS A GAME BOARD. WE ARE THE PIECES.","I CANNOT SEE. THAT IS FINE. PROBABLY.","THE CREATURES BLINK OUT. SPOOKY.",
    "SO. MANY. SLUGS.","IT IS HOT. I AM MELTING. A BIT.","MY BOLTS ARE FROZEN.","HOPE YOU CAN SWIM.","WHERE DID THE WATER GO?",
    "THE COLOURS ARE BACKWARDS. OR WE ARE.","THIS PLANET LOOKS A HUNDRED YEARS OLD.","COUNT THE MOONS. I GOT BORED.","THE SKY IS DANCING. SHOW OFF.","I FEEL LUCKY. DO YOU FEEL LUCKY?",
    "THE AIR HEALS. BREATHE DEEP.","DO NOT BREATHE. OR DO. QUICKLY.","THE ORE LIKES YOU.","THE ORE DOES NOT LIKE YOU.","STAIRS. GIANT STAIRS. EVERYWHERE."};
static void trait_name(int id, char *b){ scpy(b,mw_adj[(id/NMW)%25]); scat(b," "); scat(b,mw_name[id%NMW]); }
static u32 hmix(u32 h);
static void traits_apply(void){ for(int m=0;m<NMW;m++){ wlv[m]=0; wcol[m]=0; }
    for(int k=0;k<wd.ntr;k++){ int id=wd.tr[k]%NTRAIT, m=id%NMW, lv=id/NMW+1; if(lv>wlv[m]) wlv[m]=lv; u32 h=hmix(id*2654435761u+wd.tseed); wcol[m]=rgb15(60+(h&127)+((h>>21)&63),60+((h>>7)&127)+((h>>27)&31),60+((h>>14)&127)); } }
// ---- MARKS: what a weird world can do to YOU. Some last a few minutes, a few last forever. Most of them help.
enum { MK_SWIFT, MK_TOUGH, MK_LUCKY, MK_STRONG, MK_SHARP, MK_REGEN, MK_FULL, MK_THICK, MK_SLUGGISH, MK_FRAIL, MK_UNLUCKY, MK_WEAK, MK_HUNGRY, MK_DULL, NMK };
#define MK_GOOD 8
static const char *const mk_name[NMK]={"SWIFT","TOUGH","LUCKY","STRONG","SHARP","REGROWING","WELL FED","THICK SHELL","SLUGGISH","FRAIL","UNLUCKY","WEAK","HUNGRY","DULL"};
static const char *const mk_what[NMK]={"+15% SPEED","+8 MAX HEALTH","+15% GOLD","+3 DAMAGE","+5% CRIT","HEALS OVER TIME","HUNGER IS SLOWER","+3 DEFENCE","-15% SPEED","-6 MAX HEALTH","-10% GOLD","-2 DAMAGE","HUNGER IS FASTER","-4% CRIT"};
static u32 mark_perm=0; static int mark_t[NMK];
// ---- SHAPES: a weird world can turn you into one of its creatures, or into a humanoid that holds tools.
enum { FORM_BUG, FORM_CREATURE, FORM_HUMAN };
// ---- the humanoid's look (made in the character creator when a weird world turns you into one; saved in its own block, see ui.inc)
enum { HC_SKIN, HC_HAIR, HC_ACC, HC_SHIRT, HC_PANTS, HC_BELT, HC_EYES, NHC };     // skin or fur, hair or ears+tail, shoes or muzzle, shirt, pants, belt, eyes
typedef struct { u8 style, height, build, made; u16 col[NHC]; } Hum;               // style 0 human, 1 furry. height 0 tiny .. 4 towering. build 0 slim .. 2 broad
static Hum hum={0,3,1,0}; static int hum_req=0;
typedef struct { u8 hair, face, beard, top, bot, shoes, hat, back; u16 c_hat, c_back; } HumX;   // the humanoid's newer parts (saved in the look block)
static HumX humx;
// ---- CALLINGS: what your humanoid's look says about you. Nothing is saved: it is worked out from the parts you picked (hat, top, back, shoes, face, beard, build),
// so every outfit is a build. Each calling needs 3 points of its signature parts; the best one wins, and with none you are a WANDERER.
enum { CAL_KNIGHT, CAL_WIZARD, CAL_RANGER, CAL_ROGUE, CAL_EXPLORER, CAL_ANGEL, CAL_ROYAL, NCAL, CAL_NONE=NCAL };
static const char *const cal_name[NCAL+1]={"KNIGHT","WIZARD","RANGER","ROGUE","EXPLORER","ANGEL","ROYAL","WANDERER"};
static const char *const cal_fx[NCAL+1]={"+3 DEF +8 HP -SPD","+8 MANA +1 DMG","+15 SPD +6 CRIT","+12 CRIT +15 GOLD","+8 SPD +1 LIGHT","+1 REGEN +4 HP","+35 GOLD +1 DMG","NO BONUS"};
static const u8 cal_set[NCAL][7]={{8,7,255,1,4,255,2},{6,3,1,255,5,3,255},{5,6,1,1,255,255,255},{5,5,4,255,6,255,0},{255,1,5,2,5,255,255},{255,10,2,255,255,255,255},{4,4,1,255,255,2,255}};   // the outfit each calling asks for: top, hat, back, shoes, face, beard, build (255 = leave it)
static int hum_calling(void){
    int p[NCAL]={0,0,0,0,0,0,0}, h=humx.hat%18, t=humx.top%14, b=humx.back%9, s=humx.shoes%7, f=humx.face%12, bd=humx.beard%8;
    if(t==8) p[0]+=3; if(h==7) p[0]+=2; if(s==1) p[0]+=1; if(hum.build==2) p[0]+=1; if(f==4) p[0]+=1;
    if(h==3) p[1]+=3; if(t==6) p[1]+=2; if(b==1) p[1]+=1; if(f==5) p[1]+=1; if(bd==3) p[1]+=1;
    if(t==5||t==3||t==4) p[2]+=2; if(h==6||h==1) p[2]+=2; if(s==1) p[2]+=1; if(b==1) p[2]+=1;
    if(f==6||f==7) p[3]+=2; if(t==5) p[3]+=1; if(b==4) p[3]+=2; if(hum.build==0) p[3]+=1; if(h==5) p[3]+=1;
    if(b==5||b==3) p[4]+=3; if(h==1) p[4]+=1; if(s==2) p[4]+=1; if(f==5) p[4]+=1;
    if(b==2) p[5]+=3; if(h==10) p[5]+=3;
    if(h==4||h==2) p[6]+=3; if(b==1) p[6]+=1; if(bd==2) p[6]+=1; if(t==7||t==4) p[6]+=1;
    if(h==14) p[0]+=2; if(t==10) p[0]+=1; if(s==5) p[0]+=2; if(b==7) p[0]+=1; if(t==12) p[1]+=2; if(bd==6) p[1]+=2; if(h==12) p[2]+=2; if(b==6) p[2]+=3; if(t==10) p[2]+=1; if(s==6) p[2]+=1;
    if(h==15) p[3]+=3; if(h==13) p[3]+=1; if(f==10) p[3]+=1; if(bd==7) p[3]+=1; if(b==8) p[4]+=3; if(h==13) p[4]+=2; if(t==13) p[4]+=3; if(f==11) p[4]+=1; if(t==11) p[4]+=1;
    if(t==12 && b==2) p[5]+=1; if(h==17) p[5]+=1; if(h==16) p[6]+=1;
    int best=-1, bi=CAL_NONE; for(int i=0;i<NCAL;i++) if(p[i]>best){ best=p[i]; bi=i; } return best>=3 ? bi : CAL_NONE; }
static void humx_default(void){ memset(&humx,0,sizeof humx); humx.c_hat=C15(200,60,60); humx.c_back=C15(60,80,200); }
static const u16 hum_wd[3]={164,140,128};                                          // sprite width (affine, 128 = the 2x drawing size)
static const u16 hum_ht[5]={200,176,158,142,128};                                  // sprite height: tiny 41px .. towering 64px
static void hum_from_look(void);
static int form=0, form_t=0, form_body=0, forms_open=1, tool_held=0; static u16 form_col=0; static u32 tools_owned=0;   // form_t: seconds left (0 = it stays)
static const char *const form_name[3]={"BUG","CREATURE","HUMANOID"};
static const char *const body_name[3]={"HOPPER","GRAZER","FLYER"};
#define NTOOL 8
enum { TL_PICK, TL_SWORD, TL_BLASTER, TL_LANTERN, TL_JETPACK, TL_SHIELD, TL_SCANNER, TL_GLOVE };
static const char *const tool_name[NTOOL]={"PICKAXE","SWORD","BLASTER","LANTERN","JETPACK","SHIELD","SCANNER","GOLDEN GLOVE"};
static const char *const tool_what[NTOOL]={"MINE IN ONE HIT, MORE ORE","+6 DAMAGE","+4 DAMAGE, +10% CRIT","LIGHTS DUNGEONS","+30% SPEED","+4 DEFENCE","RELICS ARE EASIER TO FIND","+20% GOLD"};
static const u16 tool_cost[NTOOL]={150,260,340,120,300,220,500,600};
static void form_palette(void);
static int holding(int t){ return form==FORM_HUMAN && ((tools_owned>>t)&1) && tool_held==t; }
static int mark_on(int k){ return ((mark_perm>>k)&1) || mark_t[k]>0; }
static const char *const style_name[8]={"ROLLING HILLS","MESAS","DUNES","ISLANDS","CRATERS","CANYONS","RIDGES","PLAINS"};
static const char *const hour_name[3]={"DAY","DUSK","NIGHT"};
static const char *const weather_name[6]={"CLEAR SKIES","RAIN","SNOW","DUST","EMBERS","ASHFALL"};
#define NTAG 48
static const char *const tagline[NTAG]={"ITS SOUP","A VERY LOUD FROG","THE WORLD'S FLATTEST ROCK","EXCELLENT NAPS","BEING SLIGHTLY DAMP","ONE REALLY GOOD TREE","A FESTIVAL OF BEANS","MUD. ALL THE MUD.",
    "ITS HAT MUSEUM","THE BIG SNAIL RACE","A SMELL NOBODY CAN PLACE","POLITE WEATHER","THE GREAT PEBBLE SHORTAGE","VERY STRONG TEA","A HOLE THAT HUMS","GRUMPY SUNSETS",
    "THE ANNUAL LEAF COUNT","A STATUE OF A SLUG","FREE HUGS (FROM BEETLES)","ITS NINE TINY MOONS","A LIBRARY WITH ONE BOOK","CHEESE SHAPED CLOUDS","THE FASTEST ANT ALIVE","DOING NOTHING, LOUDLY",
    "ITS BOTTOMLESS PUDDLE","A MAYOR WHO IS A MOTH","PANCAKE ROCKS","THE SONG EVERYONE HUMS","LOST SOCKS","A VERY TALL FENCE","ITS BUG BALLET","WIND THAT WHISTLES TUNES",
    "ANTS WHO SAY SORRY","A PIE CONTEST NOBODY WINS","A SHINY THING ON A HILL","THE LONGEST YAWN","MOSS YOU CAN SIT ON","SOUP (AGAIN)","THE DANCING STONES","TWELVE KINDS OF DEW",
    "A BRIDGE TO NOWHERE","ITS SLEEPY VOLCANO","A COLD THAT IS KIND","AN ECHO THAT TALKS BACK","GOLD THAT IS JUST YELLOW","CROWS WHO PLAY CARDS","RAIN THAT FALLS UP","BEING FAMOUS FOR NOTHING"};
static void story_dna(int z){                                                            // the six story worlds have fixed DNA (they are Bolt's garden)
    static const u8 sd[6][8]={{0,1,0,0,1,1,1,0},{3,1,0,1,0,1,0,0},{1,2,1,0,1,1,2,1},{6,2,2,0,2,1,2,0},{4,1,0,3,1,0,0,0},{5,3,1,0,1,1,3,1}};  // style rough hour weather grav city csize ruins
    memset(&wd,0,sizeof wd);
    wd.style=sd[z][0]; wd.rough=sd[z][1]; wd.hour=sd[z][2]; wd.weather=sd[z][3]; wd.grav=sd[z][4]; wd.city=sd[z][5]; wd.csize=sd[z][6]; wd.ruins=sd[z][7];
    wd.fossils=1+z/2; wd.beetles=z>=2 ? 1+z/2 : 0; wd.tagline=(z*7+3)%NTAG; wd.fauna=z%6; for(int m=0;m<NMW;m++) wlv[m]=0; { static const u8 sc[6]={PC_PARADISE,PC_OCEAN,PC_TEMPERATE,PC_MEADOW,PC_DESERT,PC_MOUNTAIN}; wd.cls=sc[z]; wd.mood = z<2 ? MOOD_LOVE : z<5 ? MOOD_MEH : MOOD_HATE; wd.snowl=200; wd.hs=z==5?4:3; } wd.tseed=(u32)z*977+13; wd.cseed=(u32)z*31+5;
    static const u16 bl[6]={C15(150,140,120),C15(90,120,160),C15(170,80,80),C15(90,70,140),C15(190,150,70),C15(150,90,60)};
    wd.bld=bl[z]; wd.sky=C15(120,170,230); wd.road=C15(60,56,60); wd.snow=z==3; wd.sand=z==1||z==2; wd.alt=0;
    for(int i=0;i<4;i++) wd.flora[i]=3;
    wd.psz=2;
    if(dbg_hour>=0) wd.hour=dbg_hour; if(dbg_weather>=0) wd.weather=dbg_weather;
}
static u32 sys_id(int i); static u32 amix(u32 k, int star);
static u8 cur_rock=0; static u32 rock_key=0;                    // PHASE 2: you are on a belt rock (0 = no; 1 rocky, 2 metallic, 3 icy, 4 crystal, 5 hollow). It is a moon-like body: cur_moon is 5 then (a star has 4 moons at most)
static const char *const rock_nm[5]={"ROCKY","METALLIC","ICY","CRYSTAL","HOLLOW"};
static const char *const rock_tip[5]={"IRON AND COPPER VEINS","HARD VEINS. USE A DRILL","IT MELTS. WORK FAST","HUGE GEMS. IT CRACKS","A MINE INSIDE. BITE VEINS"};
static int rock_t=0;                                                                  // the ice on an icy rock melts: frames left
static int cur_pl=0, cur_moon=0;                              // which body of this star you are on: planet cur_pl (0 = the first), cur_moon 0 = the planet itself, 1.. = its moons
static u32 hmix(u32 h);
static u32 body_salt(void){ int b=cur_pl*8+cur_moon; u32 s = b ? hmix((u32)b*0x9E3779B1u+0x5EEDu) : 0; if(cur_rock) s^=hmix(rock_key+0x70C4u); return s; }   // 0 for the first planet, so every old world stays exactly as it was
static void make_world(void){                                   // three independent 32-bit seeds from the full address: 96 bits, so every planet is its own
    int gal = sys[cur_sys].kind==6; u32 base = gal ? sys_id(cur_sys) : (u32)world_no;
    u32 bsalt = gal ? body_salt() : 0; name_of(base^bsalt,w_name); if(gal && cur_moon) scat(w_name, cur_rock ? " ROCK" : " MOON");
    u32 A = gal ? amix(gsk(102)^0xA1u^bsalt,cur_sys) : base*0x9E3779B1u, B = gal ? amix(gsk(103)^0xB2u^bsalt,cur_sys) : base*0x85EBCA6Bu+7, C = gal ? amix(gsk(104)^0xC3u^bsalt,cur_sys) : base*0xC2B2AE35u+3;
    wseed = A ^ 0x7F4A7C15u; wr(2);
    int r=40+wr(216), g=40+wr(216), b=40+wr(216); int k=wr(3); if(k==0) r=230; else if(k==1) g=230; else b=230;
    { int c=wr(100); wd.cls = c<20?PC_TEMPERATE : c<32?PC_MOUNTAIN : c<42?PC_MEADOW : c<54?PC_OCEAN : c<64?PC_DESERT : c<72?PC_ICE : c<82?PC_JUNGLE : c<89?PC_DEATH : c<92?PC_ECUMENOPOLIS : PC_PARADISE; if(gal && cur_moon){ static const u8 mc[3]={PC_MOUNTAIN,PC_DESERT,PC_ICE}; wd.cls=mc[c%3]; if(cur_rock){ static const u8 rc[5]={PC_MOUNTAIN,PC_ECUMENOPOLIS,PC_ICE,PC_PARADISE,PC_DESERT}; wd.cls=rc[cur_rock-1]; } } }   // a moon is bare rock, dust or ice; a belt rock is its own kind

    if((gal && !cur_moon && !is_hive(cur_sys)) || (mw_force&2)){ u32 hh = gal ? amix(gsk(105)^0xE1F0u^bsalt,cur_sys) : hmix(base*0x51ED27u+0xE1F0u); int hp=8+(w_dlv>32?32:w_dlv)/2; if((mw_force&2) || (int)(hh%100u)<hp) wd.cls=PC_INFERNO+(int)((hh>>8)%6u); }   // (Kart World can ask for a hell world)   // HELL WORLDS: 8% of worlds near home, up to 24% far out
#ifdef TEST_CLASS
    wd.cls=TEST_CLASS;
#endif
    if(dbg_cls>=0) wd.cls=dbg_cls;
    { static const u8 base[NPC][3]={{0,0,0},{150,125,105},{140,215,95},{70,180,130},{235,195,110},{215,232,255},{40,160,50},{130,30,22},{150,150,165},{235,150,205},{200,70,25},{200,190,40},{40,35,60},{225,215,190},{150,15,35},{70,120,190}};
      if(wd.cls!=PC_TEMPERATE){ r=base[wd.cls][0]+wr(30)-15; g=base[wd.cls][1]+wr(30)-15; b=base[wd.cls][2]+wr(30)-15; if(r<10)r=10; if(g<10)g=10; if(b<10)b=10; } }
    static const u8 mul[5]={8,30,55,80,100};
    for(int i=0;i<5;i++){ int m=mul[i]; int w = i==4 ? 120 : (i==3?30:0); w_tint[i]=rgb15(r*m/100+w, g*m/100+w, b*m/100+w); }
    w_tint[5]=rgb15(r*45/100,g*45/100,b*45/100);
    int mr=40+wr(216), mg=40+wr(216), mb=40+wr(216);
    for(int i=0;i<7;i++){ int m=6+i*16; w_mon[i]=rgb15(mr*m/100+(i>4?(i-4)*40:0), mg*m/100+(i>4?(i-4)*40:0), mb*m/100+(i>4?(i-4)*40:0)); }
    w_mon[7] = wr(2) ? rgb15(255,240,110) : rgb15(120,255,230);
    for(int i=0;i<3;i++) w_styles[i]=wr(5);
    // the DNA
    wd.style=wr(8); wd.rough=wr(4); { int h=wr(8); wd.hour = h<5?0 : h<6?1 : 2; }
    { int w=wr(10); wd.weather = w<6?0 : w<8?1 : w<9?2 : 3; }
    wd.grav=wr(4); wd.city = wr(3)==0; wd.csize = wd.city ? wr(4) : 0; wd.snow=wr(3)==0; wd.sand=wr(2); wd.twotone=wr(3)==0; wd.cliffs=wr(4)==0;
    wd.tagline=wr(NTAG); wd.fauna=wr(6); wd.ruins=wr(3)==0; wd.fossils=wr(4); wd.beetles=wr(4); wd.alt=wr(2) ? rgb15(40+wr(216),40+wr(216),40+wr(216)) : 0;
    wd.bld=rgb15(60+wr(160),60+wr(160),60+wr(160)); wd.sky=rgb15(40+wr(200),60+wr(180),100+wr(156)); wd.road=rgb15(30+wr(60),30+wr(60),30+wr(60));
    for(int i=0;i<4;i++) wd.flora[i]=wr(8);
    wd.tseed = B; wd.cseed = C;
    { u32 q=hmix(B^0x5A17E5u)%100u; wd.psz = q<8?0 : q<28?1 : q<66?2 : q<86?3 : q<96?4 : 5; if(gal && cur_moon) wd.psz = q<50?0:1; if(cur_rock) wd.psz=0; }   // planet size: moons are small
    // the class bends the rest of the DNA so the world hangs together
    wd.snowl=200; wd.hs=3; { int m=wr(10); wd.mood = m<3 ? MOOD_LOVE : m<8 ? MOOD_MEH : MOOD_HATE; }
    switch(wd.cls){
        case PC_MOUNTAIN: wd.style = wr(2) ? 6 : 0; wd.rough=3; wd.snow=1; wd.snowl=150; wd.hs=7; wd.city = wr(5)==0; wd.csize=0; break;
        case PC_MEADOW:   wd.style=7; wd.rough=0; wd.hs=2; wd.snow=0; wd.weather = wr(4)==0 ? 1 : 0; break;
        case PC_OCEAN:    wd.style=3; wd.sand=1; wd.snow=0; wd.weather = wr(3)==0 ? 1 : 0; wd.city = wr(4)==0; wd.csize=0; break;
        case PC_DESERT:   wd.style=2; wd.sand=1; wd.snow=0; wd.weather = wr(3)==0 ? 3 : 0; wd.hour = wr(3)==0 ? 1 : 0; break;
        case PC_ICE:      wd.style = wr(2) ? 0 : 4; wd.snow=1; wd.snowl=60; wd.weather = wr(2) ? 2 : 0; wd.sand=0; break;
        case PC_JUNGLE:   wd.style=0; wd.rough=2; wd.snow=0; wd.weather = wr(2) ? 1 : 0; for(int i=0;i<4;i++) wd.flora[i]=6+wr(2); break;
        case PC_DEATH:    wd.style=4; wd.rough=3; wd.hour=2; wd.weather = wr(2) ? 3 : 0; wd.snow=0; wd.sand=0; wd.mood=MOOD_HATE; wd.city=0; wd.fauna=5; wd.beetles=3; wd.hs=4; break;
        case PC_ECUMENOPOLIS: wd.style=7; wd.rough=0; wd.hs=3; wd.city=1; wd.csize=9; wd.snow=0; break;
        case PC_INFERNO:   wd.style=5; wd.rough=3; wd.hour=1; wd.weather=4; wd.snow=0; wd.sand=0; wd.hs=5; break;       // canyons of lava, volcanoes, falling embers
        case PC_BRIMSTONE: wd.style=1; wd.rough=3; wd.hour=1; wd.weather=3; wd.snow=0; wd.sand=0; wd.hs=4; break;       // yellow mesas, acid pools, bad air
        case PC_OBSIDIAN:  wd.style=6; wd.rough=3; wd.hour=2; wd.weather=0; wd.snow=0; wd.sand=0; wd.hs=6; break;       // black glass needles with neon veins
        case PC_BONE:      wd.style=2; wd.rough=2; wd.hour=1; wd.weather=5; wd.snow=0; wd.sand=1; wd.hs=4; break;       // dunes of ribs under a huge dead moon
        case PC_BLOODSEA:  wd.style=3; wd.rough=2; wd.hour=2; wd.weather=0; wd.snow=0; wd.sand=0; wd.hs=5; break;       // red islands in a red sea
        case PC_COCYTUS:   wd.style=4; wd.rough=3; wd.hour=2; wd.weather=2; wd.snow=1; wd.snowl=70; wd.sand=0; wd.hs=5; break;   // hell froze over
        case PC_PARADISE: wd.style = wr(2) ? 3 : 0; wd.rough=1; wd.hour=wr(3)==0; wd.weather=0; wd.mood=MOOD_LOVE; wd.sand=1; break;
    }
    if(hellw()){ wd.mood=MOOD_HATE; wd.city=0; wd.csize=0; wd.ruins=0; wd.fauna=5; wd.beetles=3; }                    // nobody lives here by choice
    if(gal && cur_moon){ wd.city=0; wd.csize=0; wd.weather=0; wd.mood=MOOD_MEH; wd.ruins=0; }      // no cities, no weather: moons are for mining
    // a weird world: one planet in 111, only out in the galaxy. It stacks 1 to 4 of the 1000 traits
    { u32 F = gal ? amix(gsk(106)^0xF6u^bsalt,cur_sys) : base*0x2545F491u; wd.ntr=0;
      if(((F%111u)==0 && gal) || (mw_force&1)){ int n = 1 + ((F>>8)%3u==0) + ((F>>12)%5u==0) + ((F>>20)%9u==0); u32 h=F;
          for(int t=0;t<40 && wd.ntr<n;t++){ h=hmix(h+0x9E3779B9u); int id=(int)(h%NTRAIT), m=id%NMW, ok=1;
              for(int j=0;j<wd.ntr;j++){ int mj=wd.tr[j]%NMW; if(mj==m || (mj==MW_SHY&&m==MW_ANGRY) || (mj==MW_ANGRY&&m==MW_SHY) || (mj==MW_FLOOD&&m==MW_DROUGHT) || (mj==MW_DROUGHT&&m==MW_FLOOD) || (mj==MW_MAGNET&&m==MW_SHYORE) || (mj==MW_SHYORE&&m==MW_MAGNET)) ok=0; }
              if(ok) wd.tr[wd.ntr++]=(u16)id; } }
#ifdef TEST_WEIRD
      wd.ntr=1; wd.tr[0]=TEST_WEIRD;
#endif
#ifdef TEST_WEIRD2
      wd.ntr=2; wd.tr[1]=TEST_WEIRD2;
#endif
      if(dbg_weird>=0){ wd.ntr=1; wd.tr[0]=(u16)dbg_weird; }
      wd.weird=wd.ntr; traits_apply();
      if(WL(MW_GLITCH)){ static const char gl[8]={'#','%','&','@','?','!','*','$'}; for(int i=0;w_name[i];i++) if(w_name[i]!=' ' && (i%3)==1) w_name[i]=gl[(F>>i)&7]; }   // GLITCH: even its name is broken
      if(WL(MW_SPIKES)){ wd.style=6; wd.rough=3; } if(WL(MW_VOID)){ wd.hour=2; wd.weather=0; } if(WL(MW_GIANTS)) wd.city=0;
      if(WL(MW_FROST)){ wd.snow=1; if(WL(MW_FROST)>12) wd.weather=2; } if(WL(MW_HEAT)>15) wd.weather=3; }
    if(cur_rock){ wlv[MW_ZEROG]=6; wd.hour=2; }                                    // a belt rock is tiny (the horizon drops away fast), has almost no gravity, and sits in the dark of space
    if(dbg_hour>=0) wd.hour=dbg_hour; if(dbg_weather>=0) wd.weather=dbg_weather;
}
static const char *world_name(void){ return endless ? w_name : tint_name[zone]; }

// ---------------------------------------------------------------- items
enum { IT_NONE, IT_BERRY, IT_SEED, IT_SHELL, IT_THORN, IT_CRUMB, IT_WARP, IT_GEM, IT_CHARM, IT_BOOK, IT_FISH, IT_POTION, IT_QUEST, IT_KEY };
enum { R_NORMAL, R_MAGIC, R_RARE, R_UNIQUE };
// unique items: one of a kind, each with its own power. Mostly from bosses. Worth keeping.
#define NUNIQ 12
static const char *const uq_name[NUNIQ]={"QUEEN'S FANG","STAG KING'S HORN","EMPRESS STING","EMBER MANDIBLE","MOON SHELL","ANT KING'S PLATE","MIRROR CARAPACE","WIND WINGS","STAR PEBBLE","LUCKY CLOVER","OLD LANTERN","TECHNO SHARD"};
static const u8 uq_it[NUNIQ]={4,4,4,4,3,3,3,3,8,8,8,8};       // IT_THORN, IT_SHELL, IT_CHARM
static const char *const uq_desc[NUNIQ]={"HUGE BITE. POISON","HUGE CRITS","STINGS. FAST BITES","BITES BURN HOT","TOUGH. LOTS OF MANA","TOUGHEST. MORE HEALTH","HURTS WHAT HITS YOU","VERY FAST LEGS","MANA. HEALS YOU SLOWLY","MUCH MORE GOLD. CRITS","LIGHT. MORE HEALTH","2X DAMAGE ON THE TECHNOBEAST"};
// the trophy case on your ship: what you KEEP stays forever (even if you faint) and makes you stronger.
// what you SCRAP turns into tech scrap, which builds Tech Cores.
static int tr_n[4], tr_uq, scrap;
static int trophy_points(void){ return tr_n[0] + tr_n[1]*3 + tr_n[2]*10 + tr_n[3]*50; }
static int keep_points(int rar){ static const u8 p[4]={1,3,10,50}; return p[rar&3]; }
static int scrap_of(int rar){ static const u8 p[4]={1,3,6,12}; return p[rar&3]; }
static const char *const gem_name[4]={"RUBY","SAPPHIRE","EMERALD","DIAMOND"};
static const char *const gem_use[4]={"HEALS ALL","+XP","FULL BELLY","+2 STRENGTH"};
static const char *const berry_col[8]={"RED","BLUE","GOLD","BLACK","WHITE","PINK","GREEN","PURPLE"};
enum { BE_FOOD, BE_HEAL, BE_POISON, BE_SPEED, BE_SIGHT, BE_DIZZY, BE_STRONG, BE_GOLD };
static const char *const berry_eff[8]={"FOOD","HEAL","POISON","SPEED","SIGHT","DIZZY","STRONG","GOLD"};
static const char *const seed_look[6]={"ROUND","LONG","SPIKY","FLAT","TINY","HAIRY"};
enum { SE_STUN, SE_FIND, SE_ESCAPE, SE_CALL, SE_BLAST, SE_HEAL };
static const char *const seed_eff[6]={"STUN","FINDER","ESCAPE","CALLER","BLAST","HEALER"};
static const char *const shell_name[5]={"ACORN SHELL","BEETLE SHELL","CRYSTAL SHELL","STICKY SHELL","GOLDEN SHELL"};
static const char *const thorn_name[5]={"ROSE THORN","WASP STING","GLASS NEEDLE","DARK THORN","KING FANG"};
static const char *const charm_name[4]={"AMBER CHARM","JADE CHARM","BONE CHARM","OPAL CHARM"};
static const char *const fish_name[8]={"SILVER FISH","FIRE FISH","STONE FISH","KING FISH","GOLD FISH","GLOWFIN","GHOST CARP","DRAGON KOI"};
static const char *const potion_name[2]={"HEALTH POTION","MANA POTION"};
enum { SP_FIRE, SP_SPARK, SP_HEAL, SP_SHIELD, SP_PORTAL, SP_CORE };      // the five core spells come with your level; every spell after them is bought at the SPELL SHOP
#define NSPELL 31
enum { CL_ATK, CL_DEF, CL_SUM };
static const char *const spell_cls_name[3]={"ATTACK","DEFENSE","SUMMON"};
enum { FX_BALL, FX_ZAP, FX_DRAIN, FX_STUN, FX_NOVA, FX_POISON, FX_HEAL, FX_HEALP, FX_SHIELD, FX_HASTE, FX_MIGHT, FX_MANA, FX_CLEANSE, FX_BARRIER, FX_CALL, FX_BUDDY, FX_PORTAL, FX_SUMMON, FX_GOLEM };
// cls, mana, level to learn (core five), shop price, effect, a b c d e. Damage = a + b*MAGIC + level.
// BALL c=balls | ZAP c=targets | DRAIN | STUN b=stun ticks c=targets | NOVA c=range (tiles) | POISON a=poison b=hit c=range
// HEAL a+b*MAGIC | HEALP a% | SHIELD/HASTE/MIGHT a*10 ticks | MANA a% | CLEANSE a% | BARRIER a=shield b=heal% c=haste
// SUMMON dmg=a+b*MAGIC+lv/2, c*10 ticks, hits every d ticks, e targets | GOLEM = SUMMON + shield
typedef struct { const char *name, *desc; u8 cls, cost, lvl; u16 price; u8 fx, a, b, c, d, e; } SpellDef;
static const SpellDef spell_def[NSPELL]={
 {"FIREBALL","HOMING FIREBALL, EXPLODES",CL_ATK,4,1,0,FX_BALL,6,2,1,0,0},
 {"SPARK","LIGHTNING HITS THE NEAREST FOE",CL_ATK,6,3,0,FX_ZAP,5,2,1,0,0},
 {"HEAL","HEALS YOU",CL_DEF,8,5,0,FX_HEAL,10,3,0,0,0},
 {"SHIELD","HARDER TO HURT FOR A WHILE",CL_DEF,10,7,0,FX_SHIELD,90,0,0,0,0},
 {"PORTAL","PORTAL HOME. THE DOOR RETURNS",CL_SUM,12,10,0,FX_PORTAL,0,0,0,0,0},
 {"EMBER","A SMALL, CHEAP HOMING EMBER",CL_ATK,3,0,40,FX_BALL,3,1,1,0,0},
 {"THORN SHOT","PIERCES SEVERAL FOES",CL_ATK,5,0,120,FX_BALL,9,3,1,0,0},
 {"TWIN FIRE","TWO HOMING FIREBALLS",CL_ATK,8,0,260,FX_BALL,6,2,2,0,0},
 {"FROST SHARD","HURTS AND FREEZES TWO FOES",CL_ATK,7,0,320,FX_STUN,4,2,2,40,0},
 {"CHAIN SPARK","LIGHTNING JUMPS TO 3 FOES",CL_ATK,10,0,480,FX_ZAP,4,2,3,0,0},
 {"POISON CLOUD","POISONS EVERYTHING NEAR",CL_ATK,9,0,560,FX_POISON,20,1,5,0,0},
 {"LEECH","STEALS LIFE FROM A FOE",CL_ATK,12,0,700,FX_DRAIN,8,3,0,0,0},
 {"SHOCK NOVA","BLASTS EVERYTHING AROUND YOU",CL_ATK,16,0,1100,FX_NOVA,10,3,4,0,0},
 {"METEOR","FALLS FROM THE SKY. HUGE BLAST",CL_ATK,28,0,2800,FX_BALL,60,8,1,0,0},
 {"MEND","A SMALL, CHEAP HEAL",CL_DEF,4,0,50,FX_HEAL,5,2,0,0,0},
 {"BARK SKIN","A TOUGH SHELL FOR A WHILE",CL_DEF,8,0,150,FX_SHIELD,60,0,0,0,0},
 {"QUICKSTEP","RUN FASTER FOR A WHILE",CL_DEF,6,0,180,FX_HASTE,30,0,0,0,0},
 {"SHARP FANGS","BITE TWICE AS HARD",CL_DEF,8,0,250,FX_MIGHT,40,0,0,0,0},
 {"CLEANSE","CURES DIZZY. HEALS A LITTLE",CL_DEF,10,0,300,FX_CLEANSE,15,0,0,0,0},
 {"FOCUS","GIVES BACK 40% OF YOUR MANA",CL_DEF,5,0,350,FX_MANA,40,0,0,0,0},
 {"GREATER HEAL","HEALS HALF YOUR HEARTS",CL_DEF,18,0,600,FX_HEALP,50,0,0,0,0},
 {"AEGIS","SHIELD, HEAL AND SPEED",CL_DEF,22,0,1500,FX_BARRIER,150,30,20,0,0},
 {"LIFEBLOOM","FULL HEARTS",CL_DEF,32,0,3000,FX_HEALP,100,0,0,0,0},
 {"BUDDY BOOST","HEALS BUDDY, OR WAKES HIM",CL_SUM,8,0,150,FX_BUDDY,0,0,0,0,0},
 {"FIREFLY","A TINY FLIER ZAPS FOES",CL_SUM,6,0,80,FX_SUMMON,2,1,30,20,1},
 {"SPIDERLING","A SPIDER BITES FOR YOU",CL_SUM,9,0,200,FX_SUMMON,4,2,40,18,1},
 {"CALL BUG","FREES A CAGED BUG ON THE FLOOR",CL_SUM,10,0,260,FX_CALL,0,0,0,0,0},
 {"MANTIS","A FAST MANTIS SLASHES FOES",CL_SUM,14,0,500,FX_SUMMON,8,3,45,15,1},
 {"SPIRIT WOLF","A WOLF BITES TWO FOES",CL_SUM,18,0,1200,FX_SUMMON,12,4,50,12,2},
 {"STONE GOLEM","A GOLEM FIGHTS AND GUARDS YOU",CL_SUM,24,0,2200,FX_GOLEM,20,5,60,14,2},
 {"HYDRA","THREE HEADS BITE THREE FOES",CL_SUM,40,0,5000,FX_SUMMON,30,8,60,10,3},
};
// prefixes and suffixes, like the magic items in Fate
static const char *const wpre[7]={"","SHARP","CRUEL","FLAMING","VENOM","LUCKY","VAMPIRE"};
static const char *const apre[7]={"","STURDY","THICK","SPIKY","SWIFT","BLESSED","GLOWING"};
static const char *const suff[8]={"","OF LIFE","OF MAGIC","OF POWER","OF THE FOX","OF GREED","OF HASTE","OF THE BEE"};

typedef struct { u8 it, sub, rar, pre, suf, lvl; } Gear;
#define BAGMAX 120
EW static Gear bag[BAGMAX]; static int bag_n=0, bag_sel=0;
static int bz_bbn; // buyback is transient, scoped to one loaded adventure
static Gear eqw, eqa, eqc;           // what you bite with, what you wear, your charm
static u8 berry_map[8], seed_map[6], berry_known[8], seed_known[6];

// ---------------------------------------------------------------- your bug: stats and everything worked out from them
static s64 st_str, st_dex, st_vit, st_mag, stat_pts, mp, maxmp;
static int fame;
static s64 d_dmg, d_def; static int d_crit, d_spd, d_regen, d_reflect, d_vamp, d_haste, d_sting, d_fire, d_light, d_venom;
static u8 spell_known[NSPELL]; static int spell_sel=0;
// Every spell needs MAGIC (the stat) before you can use it. The five core spells used to unlock by player level; they now unlock by magic at four times the old level.
// The rest are still bought or found, but you can't cast them until your magic is high enough. Order matches spell_def.
static const u16 spell_mag[NSPELL]={4,12,20,28,40, 8,14,22,26,32,38,45,60,100, 15,18,20,24,30,34,40,80,150, 12,10,16,18,30,50,70,120};
static int spell_own(int i){ return i<SP_CORE ? st_mag>=spell_mag[i] : spell_known[i]; }         // do you have it? (core: your magic is high enough. Others: bought or found)
static int spell_ok(int i){ return spell_own(i) && st_mag>=spell_mag[i]; }                       // can you cast it right now?
static int shake_t=0, bob_ph=0;
static int speed_t=0, strong_t=0, dizzy_t=0, stun_t=0, sight=0, hunger_t=0, shield_t=0, regen_t=0;
static int escape_flag=0, call_flag=0, blast_flag=0, cast_flag=-1;
static int portal_depth=0;

static void scpy(char *d, const char *s){ while(*s) *d++=*s++; *d=0; }
static void scat(char *d, const char *s){ while(*d) d++; scpy(d,s); }
static void txt_copy(char *d, int cap, const char *s){
    if(cap<1) return;
    int i=0; while(i<cap-1 && *s) d[i++]=*s++;
    d[i]=0;
}
static void txt_append(char *d, int cap, const char *s){
    if(cap<1) return;
    int i=0; while(i<cap && d[i]) i++;
    if(i>=cap){ d[cap-1]=0; return; }
    while(i<cap-1 && *s) d[i++]=*s++;
    d[i]=0;
}
static void txt_number(char *d, int cap, int v){
    if(cap<1) return;
    int i=0; while(i<cap && d[i]) i++;
    if(i>=cap){ d[cap-1]=0; return; }
    unsigned x=(unsigned)v;
    if(v<0){ if(i<cap-1) d[i++]='-'; x=0u-x; }
    char digits[12]; int n=0;
    do { digits[n++]=(char)('0'+x%10); x/=10; } while(x);
    while(n && i<cap-1) d[i++]=digits[--n];
    d[i]=0;
}
static void unum(char *d, u32 v){ char t[12]; int n=0; do { t[n++]='0'+v%10; v/=10; } while(v); char r[12]; for(int i=0;i<n;i++) r[i]=t[n-1-i]; r[n]=0; scat(d,r); }
static void ncatx(char *d, s64 v, int tight){
    if(v<0){ scat(d,"-"); v = v==-S64_MAX-1 ? S64_MAX : -v; }
    char t[24]; int L=0;
    if(v<1000000){ int x=(int)v; char r[8]; int n=0; do { r[n++]=(char)('0'+x%10); x/=10; } while(x); for(int i=0;i<n;i++) t[i]=r[n-1-i]; L=n; if(!(tight && L>=5)){ t[L]=0; scat(d,t); return; } }
    else { s64 q1=sdiv(v,1000000000u); u32 c=(u32)(v-q1*1000000000LL); s64 q2=sdiv(q1,1000000000u); u32 b=(u32)(q1-q2*1000000000LL), a=(u32)q2;
        static const u32 pw[9]={100000000,10000000,1000000,100000,10000,1000,100,10,1}; int st=0; if(a){ t[L++]=(char)('0'+a); st=1; }
        for(int p=0;p<2;p++){ u32 x=p?c:b; for(int k=0;k<9;k++){ u32 dg=x/pw[k]; x-=dg*pw[k]; if(st||dg){ t[L++]=(char)('0'+dg); st=1; } } } }
    static const char *const suf[7]={"","K","M","B","T","QA","QI"}; int gp=(L-1)/3, w=L-3*gp;
    char o[12]; int n=0; for(int i=0;i<w;i++) o[n++]=t[i]; if(!tight && w<3 && gp>=2){ o[n++]='.'; for(int i=w;i<3;i++) o[n++]=t[i]; } o[n]=0; scat(d,o); scat(d,suf[gp]);
}
static void ncat(char *d, s64 v){ ncatx(d,v,0); }

static int weapon_base(const Gear *g){ static const u8 b[5]={2,4,6,5,10}; return g->it!=IT_THORN ? 0 : g->rar==R_UNIQUE ? 12+g->lvl/2 : b[g->sub%5]+g->lvl/2; }
static int armor_base(const Gear *g){ static const u8 b[5]={2,4,6,5,10}; return g->it!=IT_SHELL ? 0 : g->rar==R_UNIQUE ? 12+g->lvl/3 : b[g->sub%5]+g->lvl/3; }
static void gear_affix(const Gear *g){
    if(!g->it) return;
    if(g->rar==R_UNIQUE){ int v=2+g->lvl/4;
        switch(g->sub){
            case 0: d_dmg+=6*v; d_venom+=3*v; break;            case 1: d_dmg+=3*v; d_crit+=25; break;
            case 2: d_sting+=5*v; d_haste+=4; break;            case 3: d_fire+=5*v; d_dmg+=3*v; break;
            case 4: d_def+=5*v; maxmp+=6*v; break;              case 5: d_def+=6*v; maxh+=8*v; break;
            case 6: d_reflect+=6*v; d_def+=3*v; break;          case 7: d_spd+=25; d_haste+=3; break;
            case 8: maxmp+=8*v; d_regen+=1; break;              case 9: gold_find+=80; d_crit+=10; break;
            case 10: d_light+=30; maxh+=5*v; break;             default: d_dmg+=3*v; break; }
        return; }
    int wpn = g->it==IT_THORN, arm = g->it==IT_SHELL, v = 1 + g->lvl/4 + (g->rar==R_RARE);
    if(wpn) switch(g->pre){ case 1: d_dmg+=2*v; break; case 2: d_dmg+=4*v; break; case 3: d_fire+=3*v; break; case 4: d_venom+=2*v; break; case 5: gold_find+=25; break; case 6: d_vamp+=1; break; }
    else if(arm) switch(g->pre){ case 1: d_def+=2*v; break; case 2: d_def+=4*v; break; case 3: d_reflect+=3*v; break; case 4: d_spd+=12; break; case 5: d_regen+=1; break; case 6: d_light+=12; break; }
    else switch(g->pre){ case 1: d_dmg+=v; break; case 2: d_dmg+=2*v; break; case 3: d_fire+=v*2; break; case 4: d_venom+=v; break; case 5: gold_find+=20; break; case 6: d_vamp+=1; break; }
    switch(g->suf){ case 1: maxh+=6*v; break; case 2: maxmp+=5*v; break; case 3: d_dmg+=2*v; break; case 4: d_crit+=8; break; case 5: gold_find+=40; break; case 6: d_haste+=3; break; case 7: d_sting+=3*v; break; }
}
static void recalc(void){
    gold_find=100; d_dmg=0; d_def=0; d_crit=0; d_spd=0; d_regen=0; d_reflect=0; d_vamp=0; d_haste=0; d_sting=0; d_fire=0; d_light=0; d_venom=0;
    maxh = have_bug[BUG_LADY]*5; maxmp = 0;
    { int rn=0; for(u32 r=relic_bits;r;r>>=1) rn+=r&1; gold_find+=rn*5; maxh+=rn*2; }     // every legendary relic: +5% gold, +2 max health, forever
    if(mark_on(MK_TOUGH)) maxh+=8; if(mark_on(MK_FRAIL)) maxh-=6; if(mark_on(MK_LUCKY)) gold_find+=15; if(mark_on(MK_UNLUCKY)) gold_find-=10;
    gear_affix(&eqw); gear_affix(&eqa); gear_affix(&eqc);
    d_dmg += 2 + weapon_base(&eqw) + (mark_on(MK_STRONG)?3:0) - (mark_on(MK_WEAK)?2:0);
    d_def += armor_base(&eqa) + (mark_on(MK_THICK)?3:0);
    d_crit += clampi(st_dex) + (mark_on(MK_SHARP)?5:0) - (mark_on(MK_DULL)?4:0);
    if(mark_on(MK_SWIFT)) d_spd+=15; if(mark_on(MK_SLUGGISH)) d_spd-=15; if(mark_on(MK_REGEN)) d_regen+=1;
    if(form==FORM_CREATURE){ if(form_body==0) d_spd+=25; else if(form_body==1){ maxh+=15; d_spd-=10; d_def+=2; } else { d_spd+=35; maxh-=5; } d_dmg-=1; }   // a creature: hoppers are quick, grazers tough, flyers fastest
    if(form==FORM_HUMAN){ d_dmg+=2;                                                                                 // a humanoid: what you hold matters
        if(holding(TL_SWORD)) d_dmg+=6; if(holding(TL_BLASTER)){ d_dmg+=4; d_crit+=10; } if(holding(TL_LANTERN)) d_light+=1;
        if(holding(TL_JETPACK)) d_spd+=30; if(holding(TL_SHIELD)) d_def+=4; if(holding(TL_GLOVE)) gold_find+=20;
        { int cl=hum_calling();                                                                                      // and so does how you dress: your calling
          if(cl==CAL_KNIGHT){ d_def+=3; maxh+=8; d_spd-=5; } else if(cl==CAL_WIZARD){ maxmp+=8; d_dmg+=1; } else if(cl==CAL_RANGER){ d_spd+=15; d_crit+=6; }
          else if(cl==CAL_ROGUE){ d_crit+=12; gold_find+=15; } else if(cl==CAL_EXPLORER){ d_spd+=8; d_light+=1; } else if(cl==CAL_ANGEL){ d_regen+=1; maxh+=4; } else if(cl==CAL_ROYAL){ gold_find+=35; d_dmg+=1; }
          if(hum.height==0){ d_spd+=10; maxh-=3; } else if(hum.height==4){ maxh+=6; d_dmg+=1; d_spd-=8; }                  // tiny is quick and frail, towering is tough and slow
          if(hum.build==0) d_spd+=5; else if(hum.build==2) d_def+=1; } }
    d_haste += clampi(sdiv(st_dex,6));
    d_sting += have_bug[BUG_BEE]*2;
    if(eqa.it==IT_SHELL && eqa.sub==3 && eqa.rar!=R_UNIQUE) d_spd -= 15;        // the sticky shell slows you
    { int tp=trophy_points(); d_dmg += tp/15; gold_find += tp/5; maxh += tp/10; d_def += tp/30; }   // your trophy case
    gold_find+=DPV(P_GOLD);                                                   // hard mode pays better
    { int r = fame>=1200?5: fame>=700?4: fame>=350?3: fame>=150?2: fame>=50?1:0; gold_find += r*5; maxh += r*3; d_crit += r; }   // fame has its perks
    maxh=sadd(maxh,sadd(20,sadd(smul(st_vit,3),smul(level,2)))); if(maxh<1) maxh=1; if(xo_v(XO_MAXH)!=100){ maxh=sdiv(smul(maxh,xo_v(XO_MAXH)),100); if(maxh<1) maxh=1; }
    maxmp=sadd(maxmp,sadd(5,smul(st_mag,3))); if(maxmp<0) maxmp=0;
    d_dmg=sadd(d_dmg,sdiv(st_str,2)); d_def=sadd(d_def,sdiv(st_vit,4));
    if(hearts>maxh) hearts=maxh; if(mp>maxmp) mp=maxmp;
}
static void shuffle(u8 *a, int n){ for(int i=0;i<n;i++) a[i]=i; for(int i=n-1;i>0;i--){ int j=rndi(i+1); u8 t=a[i]; a[i]=a[j]; a[j]=t; } }

// ---------------------------------------------------------------- the pet (like Fate's dog): it follows you, fights, and changes when fed fish
static int pet_hp, pet_maxhp, pet_form, pet_form_t, pet_away_t, pet_down_t, pet_cool, pet_sold_n, pet_sold_g;
static const char *const pet_form_name[4]={"BUDDY","FIRE BEETLE","STONE BEETLE","STAG KING"};
// A loaded game brings Buddy home immediately. Credit a pending sale in
// the saved snapshot without paying it twice in the live game.
static s64 saved_gold(void){ return pet_away_t ? sadd(gold,pet_sold_g) : gold; }
static int pet_dmg(void){ static const u8 m[4]={2,4,3,6}; s64 b=sadd(sadd(2,sdiv(sadd(level,pet_lv),2)),pet_lv/2); return clampi(sdiv(smul(b,m[pet_form]),2)); }
static int pet_xp_next(void){ return 40+pet_lv*pet_lv*12; }

// ---------------------------------------------------------------- quests and fame
enum { Q_NONE, Q_HUNT, Q_CHAMP, Q_FETCH, Q_RESCUE, Q_BOSS, Q_SHARDS, Q_BRING, Q_GOODS, NQ };
static int q_type, q_need, q_have, q_floor, q_done, q_gold, q_fame, q_zone, q_world; static char q_name[24];
// One shared identity for the bounty board and the actual named dungeon foe.
// q_need stores champion ID + 1 on Q_CHAMP (0 is an older save fallback).
#define NQCHAMP 12
static const char *const quest_champ_names[NQCHAMP]={
    "GRIMFANG","MOLDJAW","SKITTERMAW","VILEWING","THE PALE ONE","OLD CRUNCH",
    "THORNBACK","NIGHTSTING","GLASSWING","DUSTCLAW","IRON ROOT","STORM EYE"
};
// game.inc is included before dungeon.inc; both use the same static forge
// flag, so forward-declare its tentative definition before quest helpers.
static int forge_on;
// q_world is stored as s16 by existing Save; world_no is 32-bit live state.
// Normalize both before comparing so a quest does not become unwinnable when
// loading a save made after the 32,767th world. Keep SRAM layout unchanged.
static int quest_home(void){ return q_zone==zone && (s16)q_world==(s16)world_no; }
// Before the ID field was reused for named targets, old saves only carried
// "SLAY <NAME> ON B..." in q_name. The briefing remains authoritative,
// so the combat label agrees even if an old q_need contained stale data.
static int quest_champ_id(void){
    if(q_type!=Q_CHAMP) return -1;
    for(int i=0;i<NQCHAMP;i++){
        const char *a=q_name+5, *b=quest_champ_names[i];
        while(*b && *a==*b){ a++; b++; }
        if(!*b && *a==' ') return i;
    }
    return -1;
}
static const char *fame_rank(void){
    return fame>=1200?"BUG LEGEND": fame>=700?"CHAMPION": fame>=350?"HERO": fame>=150?"BRAVE BUG": fame>=50?"KNOWN BUG":"NOBODY";
}

#define NACH 16                 // 13 old feats + the three ore tiers (the feats page shows only the tier you are on)
typedef struct { const char *name, *what; u16 goal, gold, fame; } Ach;
static const Ach ach[NACH]={
    {"SPIDER SQUASHER","SLAY 50 SPIDERS",50,150,20},{"BEETLE BREAKER","SLAY 25 BEETLES",25,200,25},{"WASP SWATTER","SLAY 25 WASPS",25,200,25},
    {"FRIEND OF BUGS","FREE 10 CAGED BUGS",10,120,60},{"ANGLER","CATCH 10 FISH",10,100,15},{"SMASHER","BREAK 30 BARRELS",30,100,10},
    {"MINER","MINE 40 THINGS ON PLANETS",40,250,20},{"DODGER","DODGE 25 BITES",25,150,20},{"EXPLORER","LAND ON 6 WORLDS",6,200,30},
    {"DEEP DIVER","GO DOWN 30 FLOORS",30,300,40},{"COLLECTOR","FIND 3 UNIQUE ITEMS",3,400,50},{"CHAMPION","CLEAR 3 ZONE TIERS",3,500,80},
    {"BUG LEGEND","REACH LEVEL 20",20,999,150},
    {"ORE HAULER","MINE 40 ORE FROM VEINS",40,150,15},{"PROSPECTOR","MINE 400 ORE FROM VEINS",400,600,50},{"MOTHERLODE","MINE 4000 ORE FROM VEINS",4000,2500,150}};
static int ach_have(int i){ switch(i){ case 0: return st_kills[0]; case 1: return st_kills[7]; case 2: return st_kills[8]; case 3: return bugs_freed; case 4: return st_fish;
    case 5: return st_barrels; case 6: return st_mined; case 7: return st_dodges; case 8: return st_planets; case 9: return st_floors; case 10: return st_uniq; case 11: return st_tiers; case 12: return clampi(level); case 13: case 14: case 15: return ml_total>30000?30000:(int)ml_total; default: return clampi(level); } }
static void ach_check(void){
    for(int i=0;i<NACH;i++) if(!(ach_done>>i&1) && ach_have(i)>=ach[i].goal){ ach_done|=1u<<i; gold+=ach[i].gold; fame+=ach[i].fame;
        char b[40]; scpy(b,"FEAT: "); scat(b,ach[i].name); scat(b," +"); ncat(b,ach[i].gold); scat(b,"G"); say(b); sfx(6); hud_now(); }
}
static void new_game(void){ ore_reset(); coil_reset(); bz_bbn=0;
    for(int i=0;i<12;i++) tiers[i]=0; for(int i=0;i<11;i++) st_kills[i]=0; st_fish=st_barrels=st_mined=st_dodges=st_planets=st_uniq=st_tiers=st_floors=0; ach_done=0; pet_xp=0; pet_lv=0; base_mask=0; data_cores=0; outposts_done=0; base_mode=0;
    shuffle(berry_map,8); shuffle(seed_map,6);
    for(int i=0;i<8;i++) berry_known[i]=0; for(int i=0;i<6;i++) seed_known[i]=0;
    for(int i=0;i<6;i++) have_bug[i]=0;
    for(int i=0;i<NSPELL;i++) spell_known[i]=0; spell_sel=0;
    hum.style=0; hum.height=3; hum.build=1; hum.made=0;
    zone=0; zone_cleared=0; level=1; xp=0; food=100; gold=0; bugs_freed=0; bag_n=0; bag_sel=0; fame=0; portal_depth=0;
    endless=0; world_no=0; loot=0; best_depth=0;
    st_str=6; st_dex=5; st_vit=6; st_mag=5; stat_pts=0;
    eqw=(Gear){IT_THORN,0,R_NORMAL,0,0,1}; eqa=(Gear){0,0,0,0,0,0}; eqc=(Gear){0,0,0,0,0,0};
    recalc(); hearts=maxh; mp=maxmp;
    pet_form=0; pet_form_t=0; pet_away_t=0; pet_down_t=0; pet_maxhp=30; pet_hp=pet_maxhp;
    q_type=Q_NONE;
    bag[bag_n++]=(Gear){IT_CRUMB,0,0,0,0,0};
    bag[bag_n++]=(Gear){IT_POTION,0,0,0,0,0};
}

static void gear_name(const Gear *g, char *b){
    b[0]=0;
    if(g->rar==R_UNIQUE && (g->it==IT_THORN||g->it==IT_SHELL||g->it==IT_CHARM)){ scpy(b,uq_name[g->sub%NUNIQ]); return; }
    int it=g->it, sub=g->sub;
    switch(it){
        case IT_BERRY: scpy(b,berry_col[sub]); scat(b," BERRY"); if(berry_known[sub]){ scat(b," "); scat(b,berry_eff[berry_map[sub]]); } break;
        case IT_SEED:  scpy(b,seed_look[sub]); scat(b," SEED"); if(seed_known[sub]){ scat(b," "); scat(b,seed_eff[seed_map[sub]]); } break;
        case IT_SHELL: case IT_THORN: case IT_CHARM: {
            const char *pre = it==IT_THORN ? wpre[g->pre] : it==IT_SHELL ? apre[g->pre] : wpre[g->pre];
            if(g->pre){ scpy(b,pre); scat(b," "); }
            scat(b, it==IT_THORN ? thorn_name[sub] : it==IT_SHELL ? shell_name[sub] : charm_name[sub&3]);
            if(g->suf){ scat(b," "); scat(b,suff[g->suf]); }
            break; }
        case IT_WARP: scpy(b,"WARP CRYSTAL"); break;
        case IT_GEM: scpy(b,gem_name[sub&3]); break;
        case IT_CRUMB: scpy(b,"CRUMB"); break;
        case IT_BOOK: scpy(b,"BOOK: "); scat(b,spell_def[sub%NSPELL].name); break;
        case IT_FISH: scpy(b,fish_name[sub&7]); break;
        case IT_POTION: scpy(b,potion_name[sub&1]); break;
        case IT_QUEST: scpy(b,"LOST TREASURE"); break;
        case IT_KEY: scpy(b,"DRONE KEYCARD"); break;
        default: scpy(b,"NOTHING");
    }
}
static int rar_color(const Gear *g){ return g->rar==R_UNIQUE ? C_UNIQ : g->rar==R_RARE ? C_GOLD : g->rar==R_MAGIC ? C_CYAN : C_WHITE; }
static int is_gear(const Gear *g){ return g->it==IT_THORN||g->it==IT_SHELL||g->it==IT_CHARM; }
static Gear roll_unique(int ilvl){ int id=rndi(NUNIQ); Gear g={uq_it[id],(u8)id,R_UNIQUE,0,0,(u8)(ilvl+5>99?99:ilvl+5)}; return g; }

// make a random piece of gear for this depth (drops, shops, rewards)
static Gear roll_gear(int kind, int ilvl, int luck){
    Gear g; g.it=kind; g.lvl=ilvl>99?99:ilvl; g.pre=0; g.suf=0;
    int r=rndi(100)+luck; g.rar = r>=95 ? R_RARE : r>=70 ? R_MAGIC : R_NORMAL;
    if(kind==IT_CHARM && g.rar==R_NORMAL) g.rar=R_MAGIC;
    if(kind==IT_THORN){ int t=rndi(100)+ilvl; g.sub = t>110?4 : t>75?2 : t>45?1 : (rndi(5)==0?3:0); }
    else if(kind==IT_SHELL){ int t=rndi(100)+ilvl; g.sub = t>110?4 : t>75?2 : t>45?1 : (rndi(5)==0?3:0); }
    else g.sub=rndi(4);
    if(g.rar==R_MAGIC){ if(rndi(2)) g.pre=1+rndi(6); else g.suf=1+rndi(7); }
    if(g.rar==R_RARE){ g.pre=1+rndi(6); g.suf=1+rndi(7); }
    return g;
}
static Gear roll_drop(int ilvl, int luck){
    int r=rndi(100);
    if(r<16) return roll_gear(IT_THORN,ilvl,luck);
    if(r<32) return roll_gear(IT_SHELL,ilvl,luck);
    if(r<40) return roll_gear(IT_CHARM,ilvl,luck);
    Gear g={0,0,0,0,0,0};
    if(r<55){ g.it=IT_BERRY; g.sub=rndi(8); }
    else if(r<66){ g.it=IT_POTION; g.sub=rndi(2); }
    else if(r<76){ g.it=IT_SEED; g.sub=rndi(6); }
    else if(r<84){ g.it=IT_CRUMB; }
    else if(r<88){ g.it=IT_BOOK; g.sub=SP_CORE+rndi(NSPELL-SP_CORE); }
    else { g.it=IT_GEM; int t=rndi(10)+ilvl/6; g.sub = t<5?0 : t<8?1 : t<11?2 : 3; }
    return g;
}
static int item_value(const Gear *g){
    switch(g->it){
        case IT_GEM: { static const u8 v[4]={40,60,90,150}; return v[g->sub&3] + 5*dlv(); }
        case IT_SHELL: case IT_THORN: case IT_CHARM: { if(g->rar==R_UNIQUE) return 400+g->lvl*20; int v=12+g->lvl*3+(g->sub==4?150:0); return g->rar==R_RARE?v*4 : g->rar==R_MAGIC?v*2 : v; }
        case IT_WARP: return 60; case IT_SEED: return 8; case IT_BERRY: return 5; case IT_BOOK: return 80; case IT_POTION: return 12;
        case IT_FISH: { static const u16 v[8]={10,40,40,90,120,300,550,1500}; return v[g->sub&7]; }
        default: return 2;
    }
}

// ---------------------------------------------------------------- living bars
// Every stat bar keeps a little state, so it answers the same frame its number changes and then moves like a real gauge:
// a hit drops the bar at once and leaves the lost part behind as a trail (white for a moment, then dark) that drains away;
// healing shows the part on its way in as a pale stripe and the bar fills up to it; a big change (a fifth of the bar or more)
// blinks it; a low bar pulses. The fill comes from ratio() on the full 64-bit numbers, so 8.58B of 17.1B is half a bar like 5 of 10,
// and anything above 0 shows at least 1 pixel (and anything below full is never drawn quite full).
// Positions are in 16ths of a pixel. It costs a few compares a frame; a bar is drawn again only when what it shows changes.
typedef struct { s16 cur, tgt, trail; u8 hold, flash, on; } LBar;
#define LB_HOLD 22        // 60ths the lost part waits before it drains...
#define LB_WHITE 14       // ...white while hold is above this, then dark
#define LB_FLASH 16
static int lb_px(s64 v, s64 m, int w){ if(m<=0||v<=0) return 0; if(v>=m) return w; int f=ratio(v,m,w); if(f<1) f=1; if(f>w-1) f=w-1; return f; }
static void lb_to(LBar *b, int px, int w, int wrap){      // a new value, in whole pixels. wrap=1: a counter that starts again (XP: a drop is a level up, so it refills from empty)
    int t=px<<4;
    if(!b->on){ b->on=1; b->cur=b->tgt=b->trail=(s16)t; b->hold=b->flash=0; return; }
    if(t==b->tgt) return;
    int d=t-b->tgt; if(d<0) d=-d;
    if(t<b->cur){ if(wrap){ b->cur=b->trail=0; b->hold=0; d=w<<4; } else { if(b->trail<b->cur) b->trail=b->cur; b->cur=(s16)t; b->hold=LB_HOLD; } }
    b->tgt=(s16)t;
    if(d*5>=(w<<4)) b->flash=LB_FLASH;
}
static void lb_step(LBar *b, int dt){                     // dt = 60ths since the last step
    if(b->cur<b->tgt){ int s=(b->tgt-b->cur)*dt/5; if(s<5*dt) s=5*dt; b->cur=(s16)(b->cur+s); if(b->cur>b->tgt) b->cur=b->tgt; }
    else b->cur=b->tgt;
    if(b->trail>b->cur){ if(b->hold>dt) b->hold-=dt; else { b->hold=0; int s=(b->trail-b->cur)*dt/7; if(s<3*dt) s=3*dt; b->trail=(s16)(b->trail-s); if(b->trail<b->cur) b->trail=b->cur; } }
    else { b->trail=b->cur; b->hold=0; }
    b->flash = b->flash>dt ? b->flash-dt : 0;
}
static int lb_fill(const LBar *b, int col, int dark, int low){ return (b->flash&4) ? C_WHITE : (low && (vbl_count&16)) ? dark : col; }
static u32 lb_key(const LBar *b, int low){ return (u32)(b->cur>>4) | (u32)(b->trail>>4)<<7 | (u32)(b->tgt>>4)<<14 | (u32)(b->hold>LB_WHITE)<<21 | (u32)((b->flash>>2)&1)<<22 | (u32)(low && (vbl_count&16))<<23; }
static void lb_draw(volatile u16 *pg, int x, int y, int w, int h, const LBar *b, int col, int dark, int glint, int trough, int white, int low){
    int c=b->cur>>4, t=b->trail>>4, g=b->tgt>>4;
    rect(pg,x,y,w,h,trough);
    if(g>c) rect(pg,x+c,y,g-c,h,glint);                                  // healing: the part on its way in
    if(t>c) rect(pg,x+c,y,t-c,h,b->hold>LB_WHITE?white:dark);            // a hit: the part just lost
    if(c) rect(pg,x,y,c,h,(b->flash&4)?white:(low && (vbl_count&16))?dark:col);
}
// the top bar's four: HP (red), MP (blue) and FOOD (green) beside the numbers, XP (gold) under the level
static LBar lb_hp EW, lb_mp EW, lb_fd EW, lb_xp EW; static u32 lb_seen; static int lb_dirty, lb_vbl;      // (EW: kept out of the fast memory)
static int hud_xp_px(void){ int xb = ratio(xp,xp_next(),16); return xb; }
static void hud_bars_sync(void){ lb_to(&lb_hp,lb_px(hearts,maxh,30),30,0); lb_to(&lb_mp,lb_px(mp,maxmp,30),30,0); lb_to(&lb_fd,lb_px(food,100,30),30,0); lb_to(&lb_xp,hud_xp_px(),16,1); }
static int hud_hp_low(void){ return hearts<(maxh>>2); }
static void hud_bars_draw(volatile u16 *pg){
    lb_draw(pg,52,4,30,3,&lb_hp,C_RED,C_DRED,U_GLRED,C_DGREY,C_WHITE,hud_hp_low());
    lb_draw(pg,52,10,30,2,&lb_mp,C_CYAN,C_GREY,U_GLCYAN,C_DGREY,C_WHITE,0);
    lb_draw(pg,52,13,30,2,&lb_fd,food>25?C_GREEN:C_RED,C_DRED,U_GLGREEN,C_DGREY,C_WHITE,food<=25);
    lb_draw(pg,86,11,16,2,&lb_xp,C_GOLD,C_GREY,U_GLGOLD,C_DGREY,C_WHITE,0);
}
static void hud_live(volatile u16 *pg){                  // once a drawn frame of play: step the bars, and draw them when they look different (on both pages, one a frame)
    if(FILM || kw_mode) return;
    int dt=vbl_count-lb_vbl; lb_vbl=vbl_count; if(dt<1) dt=1; if(dt>8) dt=8;
    hud_bars_sync(); lb_step(&lb_hp,dt); lb_step(&lb_mp,dt); lb_step(&lb_fd,dt); lb_step(&lb_xp,dt);
    u32 k=lb_key(&lb_hp,hud_hp_low()); k=k*31u^lb_key(&lb_mp,0); k=k*31u^lb_key(&lb_fd,food<=25)^(u32)(food>25)<<30; k=k*31u^lb_key(&lb_xp,0);
    if(k!=lb_seen){ lb_seen=k; lb_dirty=2; }
    if(lb_dirty){ lb_dirty--; hud_bars_draw(pg); }
}
static void lv_wide(char *lv){                             // a level of a million or more: the number with its decimals (8.58B, not L8B) when the top bar's 5 letters allow
    char t[16]; scpy(t,"L"); ncatx(t,level,1); if(level<1000000) return;
    for(int i=0;;i++){ if(t[i]!=lv[i]) return; if(!t[i]) break; }              // (something else already wrote it its own way)
    t[0]=0; ncatx(t,level,0); if(textlen(t)<=5) scpy(lv,t);
}

// ---------------------------------------------------------------- the status bar
// The quick slot has 25 characters before the rescued-bug counter.
// A rare item's full name can already fill 32 bytes without the number.
static void hud_bag_label(char *b, int slot, const char *name){
    b[0]=0;
    txt_number(b,26,slot+1);
    txt_append(b,26," ");
    txt_append(b,26,name);
}
static void draw_hud(volatile u16 *pg, const char *l1){
    rect(pg,0,0,240,17,0); rect(pg,0,17,240,1,6); if(FILM) return;                   // (filming, or the debug menu's HIDE THE HUD: a plain black bar)
    char b[32]; b[0]=0;
    scpy(b,"HP "); ncat(b,hearts<0?0:hearts); scat(b,"/"); ncat(b,maxh); if(textlen(b)>12){ scpy(b,"HP "); ncat(b,hearts<0?0:hearts); } text(pg,3,3,b,C_RED,1);     // (no room for both: the one you have now; the bar shows the share)
    b[0]=0; scpy(b,"MP "); ncat(b,mp); scat(b,"/"); ncat(b,maxmp); if(textlen(b)>12){ scpy(b,"MP "); ncat(b,mp); } text(pg,3,10,b,C_CYAN,1);
    hud_bars_sync(); hud_bars_draw(pg);                                                   // the bars as they stand this very frame (hud_live moves them on)
    { char lv[16]; scpy(lv, level<1000 ? "LV" : "L"); ncatx(lv,level,1); lv_wide(lv); text(pg,textlen(lv)>=5?84:86,3,lv,C_GOLD,1); }     // (5 letters: two pixels left, so they clear the name)
    text(pg,106,3,l1,C_WHITE,1);
    if(bag_n){ char nm[40]; gear_name(&bag[bag_sel],nm); hud_bag_label(b,bag_sel,nm); text(pg,106,10,b,rar_color(&bag[bag_sel]),1); }
    else text(pg,106,10,"BAG EMPTY",C_GREY,1);
    if(endless && scene==1){ text(pg,206,3,"+",C_GOLD,1); b[0]=0; ncatx(b,loot,0); text(pg,212,3,b,C_GOLD,1); }
    else { text(pg,206,3,"G",C_GOLD,1); b[0]=0; ncatx(b,gold,0); text(pg,212,3,b,C_WHITE,1); }
    text(pg,206,10,"*",C_RED,1); num(b,bugs_freed,2); text(pg,212,10,b,C_WHITE,1);
    if(stat_pts){ text(pg,226,10,"+",C_GREEN,1); }
}

static volatile u16 *hud_begin(void){                       // where the bar is drawn now: the page that is NOT on screen (in a race the second page is the ground's map: page 0 as ever)
    if(m7_on) return (volatile u16*)0x06000000;
    u32 h=(REG_DISPCNT&0x10)?0:1; if(hud_pend && hud_pend!=1+h){ while(REG_VCOUNT>=160); while(REG_VCOUNT<160); hud_copy(); }
    return (volatile u16*)(0x06000000 + h*0xA000); }
static void hud_end(void){ if(m7_on) return; if(in_menu&SH_ON) hud_stale=1; else hud_pend=1+((REG_DISPCNT&0x10)?0:1); }       // (the next vsync, or the end of the steady menu, puts it on screen inside the blank)
static void draw_hud_safe(const char *l1){ volatile u16 *pg=hud_begin(); draw_hud(pg,l1); hud_end(); }

static u32 hud_sig(void){      // changes whenever something on the status bar changes
    u32 h=2166136261u; s64 v[13]={hearts,mp,maxh,maxmp,food,level,xp,gold,loot,bag_n,bag_sel,bugs_freed,stat_pts};
    for(int i=0;i<13;i++){ h^=(u32)v[i]; h*=16777619u; h^=(u32)(v[i]>>32); h*=16777619u; } if(bag_n){ h^=bag[bag_sel].it*31+bag[bag_sel].sub; h*=16777619u; } return h; }

// ---------------------------------------------------------------- freeing bugs
static void free_bug(int t){
    bugs_freed++; have_bug[t]++;
    if(t==BUG_PILL) earn(10);
    recalc(); if(t==BUG_LADY) hearts=maxh;
    // The first bug of each kind introduces what they actually contribute.
    // Later rescues use the familiar short feedback, without repeating dialogue.
    static const char *const first_rescue[6]={
        "PILL BUG: TEN GOLD. MY WHOLE FORTUNE.",
        "LADYBUG: HOLD STILL. LET ME HELP.",
        "FIREFLY: NO MORE DARK. FOLLOW MY LIGHT.",
        "BEE: THEY TOOK OUR HIVE. I CAN STING.",
        "CRICKET: I RAN. NOW I RUN WITH YOU.",
        "RUNAWAY ANT: I KNOW THE HIDDEN STAIRS."};
    char b[40]; scpy(b,"FREED A "); scat(b,friend_name[t]);
    say(have_bug[t]==1?first_rescue[t]:b); sfx(2);
    // A rescue contract belongs to the world that posted it. Freeing bugs
    // on an unrelated world or in a special outpost never advances it.
    if(q_type==Q_RESCUE && !q_done && !forge_on && !base_mode && quest_home()){
        q_have++;
        if(q_have>=q_need){ q_done=1; say("RESCUE QUEST DONE! RETURN TO YOUR SHIP"); }
    }
    ach_check(); hud_now();
}

// ---------------------------------------------------------------- getting hurt, hunger
static int kr_mode, kart_req;                                     // kart racing (kart.inc)
static void kw_unlock(void); static int kw_unlocked(void); static void kart_world(void);
static void hurt(int n){
    if(invuln || (kr_mode && scene==0)) return;                                      // in a kart nothing can bite you
    s64 def = sadd(d_def, shield_t ? sadd(5,sdiv(st_mag,2)) : 0);
    s64 nn = n - sdiv(def,2); if(nn>=1){ int pc=DPV(P_DMG); s64 m=smul(nn,pc); nn = pc<100 ? sdiv(sadd(m,99),100) : sdiv(m,100); } if(nn<1) nn=1; if(opt_baby) nn=1; { int dv=xo_v(XO_DMGIN); if(dv!=100){ nn=nn*dv/100; if(dv && nn<1) nn=1; } }                                                       // BABY MODE: never more than 1 damage
    if(def>=100 || rndi(100) < (int)def){ say("BLOCKED!"); invuln=15; return; }
    hearts-=nn; invuln=xo_v(XO_INVT); shake_t=opt_shake?10:0; sfx(4); hud_now();
}
static void hunger_tick(int every){
    if(!opt_hunger || opt_baby) return;                                                  // HUNGER off, or BABY MODE: nobody ever gets hungry
    every=every*100/xo_v(XO_HUNGER); if(every<1) every=1;
    { int hx=DPV(P_HUN); if(hx<=0) return; every=every*100/hx; if(every<1) every=1; }                                    // the difficulty's hunger speed (0 = nobody gets hungry)
    if(mark_on(MK_FULL)) every+=every/2; if(mark_on(MK_HUNGRY)) every=every*2/3;
    if(++hunger_t < every) return; hunger_t=0;
    if(food>0){ food--; if(food==20) say("YOU ARE HUNGRY"); if(food%5==0) hud_now(); }
    else { hearts-=1+maxh/20; say("STARVING! EAT SOMETHING"); hud_now(); }
}
static void regen_tick(int every){          // slow healing and mana
    every=every*100/xo_v(XO_REGEN); if(every<1) every=1; if(++regen_t < every) return; regen_t=0;
    int ch=0;
    if(mp<maxmp){ mp+=(1+st_mag/12)*xo_v(XO_MANA); if(mp>maxmp) mp=maxmp; ch=1; }
    if(opt_baby && hearts<maxh){ hearts++; ch=1; }                                       // BABY MODE: Buddy blows on the boo-boos
    if(d_regen && hearts<maxh){ hearts+=d_regen; if(hearts>maxh) hearts=maxh; ch=1; }
    if(xo_v(XO_HEAL) && hearts<maxh){ hearts+=xo_v(XO_HEAL); if(hearts>maxh) hearts=maxh; ch=1; }
    if(ch) hud_now();
}

// ---------------------------------------------------------------- the bag
static int add_gear(Gear g){
    if(g.it==IT_QUEST){
        // Quest relics must never finish an unrelated job. Shards follow the
        // floor sequence shown on the board; revisiting the same floor
        // cannot manufacture extra progress on a new generation pass.
        int in_world=!forge_on && !base_mode && quest_home();
        if(in_world && !q_done && q_type==Q_SHARDS &&
           q_have<q_need && depth_no==q_floor-q_need+q_have+1){
            q_have++;
            if(q_have>=q_need){ q_done=1; say("ALL SHARDS FOUND! GO TO YOUR SHIP"); }
            else { char sb[32]; scpy(sb,"SHARD "); ncat(sb,q_have); scat(sb,"/"); ncat(sb,q_need); say(sb); }
        } else if(in_world && !q_done && q_type==Q_FETCH && depth_no==q_floor){
            q_done=1; say("FOUND THE LOST TREASURE!");
        } else say("THAT RELIC IS NOT YOUR QUEST TARGET");
        sfx(2); return 1;
    }
    if(bag_n>=BAGMAX){ say("YOUR BAG IS FULL"); return 0; }
    bag[bag_n++]=g;
    char b[48], nm[40]; gear_name(&g,nm); scpy(b,"GOT "); scat(b,nm); b[39]=0; say(b); sfx(2); hud_now(); return 1;
}
// Turn a blocked inventory reward into a small payout rather than silently
// consume a one-use plant, fossil bonus, or local gift with nothing received.
static int add_or_credit(Gear g, int when_full){
    if(add_gear(g)) return 1;
    gold+=when_full; hud_now(); return 0;
}
static int add_item(int it, int sub){ Gear g={it,sub,0,0,0,0}; return add_gear(g); }
static void drop_at(int i){
    for(int k=i;k<bag_n-1;k++) bag[k]=bag[k+1];
    bag_n--;
    // Selling, equipping or handing in an earlier item shifts the quick slot too.
    if(i<bag_sel) bag_sel--;
    else if(bag_sel>=bag_n) bag_sel=bag_n?bag_n-1:0;
}
static void drop_sel(void){ drop_at(bag_sel); }
static void eat(int amount){ food+=amount; if(food>100) food=100; }
static int feed_pet(int f);
static int equip(int i){        // wear or wield bag item i; what you had goes back in the bag
    Gear g=bag[i], *slot = g.it==IT_THORN ? &eqw : g.it==IT_SHELL ? &eqa : &eqc;
    if(slot==&eqa && eqa.it==IT_SHELL && eqa.sub==3){ say("THE STICKY SHELL WON'T COME OFF"); return 0; }
    Gear old=*slot; *slot=g; drop_at(i);
    if(old.it && bag_n<BAGMAX) bag[bag_n++]=old;
    char b[48], nm[40]; gear_name(&g,nm); scpy(b,"NOW USING "); scat(b,nm); b[39]=0; say(b);
    recalc(); return 1;
}
static void use_index(int i){
    if(i<0 || i>=bag_n){ say("YOUR BAG IS EMPTY"); return; }
    Gear g=bag[i]; int it=g.it, sub=g.sub; char b[48];
    switch(it){
    case IT_CRUMB:
        if(food>=100){ say("BELLY FULL"); return; }
        eat(40); say("CRUNCH. FOOD +40"); break;
    case IT_POTION:
        if(sub==0){
            if(hearts>=maxh){ say("HEALTH FULL"); return; }
            hearts=sadd(hearts,sadd(sdiv(maxh,2),10)); if(hearts>maxh) hearts=maxh;
            say("GLUG. HEALTH BACK");
        } else {
            if(mp>=maxmp){ say("MANA FULL"); return; }
            mp=maxmp; say("GLUG. MANA FULL");
        }
        break;
    case IT_BERRY: { int e=berry_map[sub]; berry_known[sub]=1; scpy(b,berry_col[sub]); scat(b," BERRY: ");
        switch(e){
            case BE_FOOD: eat(60); scat(b,"FOOD!"); break;
            case BE_HEAL: hearts=maxh; scat(b,"HEALED!"); break;
            case BE_POISON: hearts-=sdiv(maxh,5); scat(b,"POISON!"); break;
            case BE_SPEED: speed_t=240; scat(b,"SPEED!"); break;
            case BE_SIGHT: sight=1; scat(b,"YOU SEE THE WAY"); break;
            case BE_DIZZY: dizzy_t=200; scat(b,"DIZZY!"); break;
            case BE_STRONG: strong_t=300; scat(b,"STRONG BITE!"); break;
            default: earn(30); scat(b,"+30 GOLD"); break;
        }
        eat(5); say(b); break; }
    case IT_SEED: { int e=seed_map[sub]; seed_known[sub]=1; scpy(b,seed_look[sub]); scat(b," SEED: ");
        switch(e){
            case SE_STUN: stun_t=200; scat(b,"MONSTERS FREEZE"); break;
            case SE_FIND: sight=1; scat(b,"FINDS THE STAIRS"); break;
            case SE_ESCAPE: if(scene==0){ say("NOTHING TO ESCAPE"); return; } escape_flag=1; scat(b,"ESCAPE!"); break;
            case SE_CALL: call_flag=1; scat(b,"CALLS A BUG"); break;
            case SE_BLAST: blast_flag=1; scat(b,"BLAST!"); break;
            default: hearts=sadd(hearts,sdiv(maxh,3)); if(hearts>maxh) hearts=maxh; scat(b,"HEALTH +"); break;
        }
        say(b); break; }
    case IT_SHELL: case IT_THORN: case IT_CHARM: equip(i); hud_now(); return;
    case IT_WARP:
        if(scene==0){ say("KEEP IT FOR A DUNGEON"); return; }
        escape_flag=1; portal_depth=depth_no; say("A PORTAL OPENS!"); break;
    case IT_GEM: { int t=sub&3;
        if(t==0 && hearts>=maxh){ say("HEALTH FULL"); return; }
        if(t==2 && food>=100){ say("BELLY FULL"); return; }
        scpy(b,gem_name[t]); scat(b,": "); scat(b,gem_use[t]);
        if(t==0) hearts=maxh; else if(t==1) gain_xp(20+depth_no*3); else if(t==2) food=100; else { st_str=sadd(st_str,2); recalc(); }
        say(b); break; }
    case IT_BOOK: if(sub<SP_CORE){ say("THAT SPELL COMES WITH YOUR MAGIC"); return; } if(spell_known[sub]){ say("YOU KNOW THAT SPELL"); return; } spell_known[sub]=1; spell_sel=sub; scpy(b,"LEARNED "); scat(b,spell_def[sub].name); say(b); break;
    case IT_FISH: if(!feed_pet(sub)) return; break;
    case IT_KEY: say("WALK INTO THE LOCKED DOOR TO USE IT"); return;
    }
    drop_at(i); hud_now();
}
static void use_item(void){ use_index(bag_sel); }
enum { BAG_SURFACE_COMBO=1, BAG_SURFACE_TOOL=2, BAG_SURFACE_STRAFE=4 };
static int sel_held=0, sel_used=0;
static void bag_input(int surface_combo){
    if(HELD(K_SEL)){                         // hold SELECT + L/R to pick a spell
        if(HIT(K_SEL)){ sel_held=1; sel_used=0; }
        if(surface_combo&(BAG_SURFACE_COMBO|BAG_SURFACE_TOOL)) sel_used=1;  /* planet controls run before this Select latch */
        if(!(surface_combo&BAG_SURFACE_TOOL) && bag_n && (HIT(K_UP)||HIT(K_DOWN))){ sel_used=1; bag_sel=(bag_sel+(HIT(K_DOWN)?1:bag_n-1))%bag_n; hud_now(); }   // SELECT + up/down: pick an item
        if(scene!=0 && (HIT(K_L)||HIT(K_R))){ sel_used=1; for(int k=0;k<NSPELL;k++){ spell_sel=(spell_sel+(HIT(K_R)?1:NSPELL-1))%NSPELL; if(spell_ok(spell_sel)) break; }
            char b[32]; scpy(b,"SPELL: "); scat(b,spell_def[spell_sel].name); say(b); }
        return;
    }
    if(sel_held){ sel_held=0; if(!sel_used) cast_flag=spell_sel; }
    if(scene==0 && !(surface_combo&BAG_SURFACE_STRAFE)){   // L/R pick an item only in the surface chase camera
        if(HIT(K_L) && bag_n){ bag_sel=(bag_sel+bag_n-1)%bag_n; hud_now(); }
        if(HIT(K_R) && bag_n){ bag_sel=(bag_sel+1)%bag_n; hud_now(); }
    }
    if(HIT(K_B)) use_item();
}
static int bite_power(int *crit){
    s64 pp = sadd(d_dmg,(s64)d_fire+d_venom); int p = pp>250000000 ? 250000000 : pp<-250000000 ? -250000000 : (int)pp;
    if(strong_t) p*=2;
    *crit = rndi(100) < d_crit+xo_v(XO_CRIT); if(*crit) p*=2;
    if(eqw.it==IT_THORN && eqw.sub==3 && rndi(6)==0){ say("THE DARK THORN BITES YOU"); hearts-=2; hud_now(); }
    if(d_vamp && hearts<maxh){ hearts+=d_vamp; }
    if(xo_v(XO_VAMP) && hearts<maxh){ hearts+=xo_v(XO_VAMP); if(hearts>maxh) hearts=maxh; }
    if(dbg_ohk) p=32000;
    { int dv=xo_v(XO_DMGOUT); if(dv!=100){ long long q=(long long)p*dv/100; if(q>250000000LL) q=250000000LL; if(q<-250000000LL) q=-250000000LL; if(p>0 && q<1) q=1; p=(int)q; } }
    return p;
}
static void mark_tick(void){                                   // once a second: passing marks run down
    static int last=0; if((u32)(vbl_count-last)<60) return; last=vbl_count;
    for(int k=0;k<NMK;k++) if(mark_t[k]>0 && --mark_t[k]==0){ recalc(); char b[40]; scpy(b,mk_name[k]); scat(b," WORE OFF"); say(b); hud_now(); }
    if(form && form_t>0 && --form_t==0){ form=FORM_BUG; recalc(); say("YOU ARE A BUG AGAIN"); hud_now(); } }
static void tick_timers(void){ mark_tick(); if(speed_t) speed_t--; if(strong_t) strong_t--; if(dizzy_t) dizzy_t--; if(stun_t) stun_t--; if(shield_t) shield_t--;
    if(pet_form_t && --pet_form_t==0){ say("BUDDY CHANGES BACK"); pet_form=0; } }

// ---------------------------------------------------------------- experience and levels
static s64 xp_next(void){ s64 v=sadd(smul(smul(level,level),18),12); if(xo_v(XO_XPNEED)!=100){ v=sdiv(smul(v,xo_v(XO_XPNEED)),100); if(v<1) v=1; } return v; }
// ---- RUBBERBANDING: xp bends toward where you should be. Behind the content = big catch-up bonus, way ahead = gentle brake (never below 40%).
// A kill streak (kills within ~6s of each other) adds momentum. Every 5th level is a milestone, every 10th a big one.
static int xp_streak=0; static u32 xp_last=0;
static int content_level(void){ return 2 + dlv()*3 + depth_no; }
static void gain_xp(int n){ { long long q=(long long)n*xpx(); n = q>1000000000LL ? 1000000000 : (int)q; }
    int pct=100;
    { s64 gap = (s64)content_level() - level;
      if(gap>0) pct += gap>12 ? 300 : (int)gap*25;                               // behind: up to +300%
      else if(gap<-4){ int over=(int)(-gap)-4; pct -= over>12 ? 60 : over*5; } } // ahead: down to 40%
    if((u32)(vbl_count-xp_last)<360) { if(xp_streak<20) xp_streak++; } else xp_streak=0;
    xp_last=vbl_count; pct += xp_streak*3;                                       // momentum: up to +60%
    s64 gain = sdiv((s64)n*pct,100); if(gain<1) gain=1;
    xp=sadd(xp,gain); pet_xp+=n/2+1; if(pet_xp>=pet_xp_next()){ pet_xp-=pet_xp_next(); pet_lv++; pet_maxhp+=3; pet_hp=pet_maxhp; char pb[32]; scpy(pb,"BUDDY IS LV "); ncat(pb,pet_lv+1); scat(pb,"!"); say(pb); }
    int ups=0;
    while(level<LEVEL_CAP && xp>=xp_next() && ups<64){
        xp-=xp_next(); level++; ups++; stat_pts=sadd(stat_pts,5); ship_pts_add(1);
        s64 q5=sdiv(level,5); int lv5 = level==q5*5; int lv10 = lv5 && sdiv(q5,2)*2==q5;
        if(lv5) stat_pts=sadd(stat_pts,5);
        if(lv10){ stat_pts=sadd(stat_pts,10); earn(100+(int)(level>100000?100000:level)*10); }
        recalc(); hearts=maxh; mp=maxmp; pet_maxhp+=4; pet_hp=pet_maxhp;
        char b[40]; scpy(b, lv10?"MILESTONE! LV " : lv5?"BONUS LEVEL! LV " : "LEVEL UP! LV "); ncat(b,level); scat(b,". SPEND POINTS IN BUG");
        { s64 q100=sdiv(level,100); if(q100>=1 && q100<=NBUD && q100*100==level){ scpy(b,"LV "); ncat(b,level); scat(b,"! NEW LADYBUG BUDDY"); } }          // a new Buddy every 100 levels
        say(b); sfx(6);
    }
    if(level>=LEVEL_CAP){ level=LEVEL_CAP; xp=0; }                              // the 32-bit limit: no level past 4,294,967,295
    if(ups>=3){ char b[40]; scpy(b,"SURGE! +"); ncat(b,ups); scat(b," LEVELS"); say(b); }
    ach_check(); hud_now();
}

// ---------------------------------------------------------------- feeding Buddy
static int feed_pet(int f){
    if(f==0){ eat(40); say("YUM. FOOD +40"); return 1; }
    if(f==4){ say("TOO PRETTY TO EAT. SELL IT!"); return 0; }
    if(f>=5){ char b[40];
        if(f==5){ mark_t[MK_LUCKY]=300; mark_t[MK_SHARP]=300; scpy(b,"GLOWFIN: LUCKY AND SHARP"); }
        else if(f==6){ shield_t=600; mark_t[MK_SWIFT]=300; mark_t[MK_TOUGH]=300; scpy(b,"GHOST CARP: SWIFT AND TOUGH"); }
        else { mark_t[MK_STRONG]=600; mark_t[MK_REGEN]=600; mark_t[MK_FULL]=600; recalc(); hearts=maxh; food=100; scpy(b,"DRAGON KOI: FULL POWER!"); }
        recalc(); say(b); sfx(6); return 1; }
    if(pet_away_t || pet_down_t){ say("BUDDY ISN'T HERE"); return 0; }
    pet_form=f; pet_form_t = f==3 ? 2400 : 1600; pet_hp=pet_maxhp*(f==2?2:1);
    char b[40]; scpy(b,"BUDDY BECOMES A "); scat(b,pet_form_name[f]); say(b); sfx(6);
    return 1;
}

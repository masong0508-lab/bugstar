// ================================================================= LIFE ON THE PLANET: cities, locals, creatures, jobs, races, ruins
// Cities are built straight into the heightmap, so the renderer draws them as real blocks with lit windows. Everything that
// lives on a planet is grown from the planet's DNA (see make_world): the species, their tempers, their numbers, the town's trade.
static int city_cx, city_cy, city_r;                        // the city, in cells (r = 0: no city)
EW static s16 cvx[NPO], cvy[NPO]; EW static u8 ctim[NPO];  // creatures: where each is heading, and for how long
typedef struct { u8 body, temper, size, pop, maxpop; u16 col; char name[20]; } Species;   // temper 0 timid, 1 curious, 2 hostile
static Species spc[2];
static u8 pq_ore=4; static int pq_type=0, pq_need, pq_have, pq_done, pq_gold;   // bounty office: 1..10 original jobs, 11 rescue, 12 shrine recovery
static int race_on=0, race_t=0, race_next=0, race_par=0, race_best=0; static s32 race_x[8], race_y[8]; static int race_n=5, kart_on=0, kart_won=0, kart_boost=100;   // kart_on: the kart race job (8) is being raced; kart_won: it was beaten under par
static int weather_t=0;
static int kr_mode=0, kart_req=0;                         // driving a kart (kart.inc): 1 a race, 2 building a track. kart_req: the ship's menu asked for the kart club
static void kloop_draw(volatile u16 *pg, int cy0, int cy1); static void kbridge_draw(volatile u16 *pg, int cy0, int cy1);
static void kart_step(void); static void kart_tick(int n); static int kart_draw_me(int slot, int sy); static int kart_draw_obj(int slot, PObj *o, int sx, int sy, int m, s32 f);
static void kart_hud(volatile u16 *pg); static void kart_menu(int at_post); static int kart_buttons(void); static void kart_reset(void); static int kart_glow(void); static void kart_save(void); static void kart_load(void); static void kart_defaults(void);
static const char *const adj[16]={"MOSS","ROSY","GLASS","SOOT","HONEY","STRIPED","GRUMPY","SLEEPY","POLKA","AZURE","RUST","PEARL","GIANT","PYGMY","VELVET","SPARK"};
static const char *const noun[3][4]={{"HOPPER","SKIPPER","FLEA","BOUNCER"},{"GRAZER","SNUFFLER","LUMP","MOOCOW"},{"FLITTER","MOTH","WINGLET","BUZZER"}};
static void make_species(void){
    u32 keep=wseed; wseed=wd.cseed;                                                  // the species come from their own seed
    for(int s=0;s<2;s++){ Species *p=&spc[s];
        p->body = s==1 && wr(2) ? 2 : wr(2); p->temper=wr(3); if(wd.fauna==5) p->temper=2; p->size=wr(3);
        p->maxpop = endless ? 4+wr(10) : 5+zone; p->pop=p->maxpop;
        p->col=rgb15(40+wr(216),40+wr(216),40+wr(216));
        scpy(p->name,adj[wr(16)]); scat(p->name," "); scat(p->name,noun[p->body][wr(4)]); }
    if(!endless && zone==0){ spc[0].temper=0; spc[1].temper=1; }                      // the first planet's creatures are gentle
    if(wd.mood==MOOD_LOVE){ for(int s=0;s<2;s++) if(spc[s].temper==2) spc[s].temper=1; }                    // a loving world: nothing bites
    if(wd.mood==MOOD_HATE){ spc[0].temper=2; }                                                               // a hateful one: at least one kind does
    if(deadly()){ spc[0].temper=2; spc[1].temper=2; }
    if(hellw()){ static const char *const ha[6]={"EMBER","SULPHUR","SHARD","GRAVE","CLOT","RIME"}; static const u16 hc[6]={C15(255,110,30),C15(230,230,60),C15(120,100,200),C15(235,225,200),C15(210,30,50),C15(140,230,255)};
        for(int s=0;s<2;s++){ Species *p=&spc[s]; scpy(p->name,ha[wd.cls-PC_INFERNO]); scat(p->name," "); scat(p->name,noun[p->body][(wd.tseed>>(s*3))&3]); p->col = s ? shade15(hc[wd.cls-PC_INFERNO],11) : hc[wd.cls-PC_INFERNO]; if(p->maxpop<8){ p->maxpop=8; p->pop=8; } } }
    if(wd.cls==PC_ECUMENOPOLIS){ spc[0].maxpop=spc[0].pop=0; spc[1].maxpop=spc[1].pop=0; }                    // no wild things in a city planet
    if(wd.cls==PC_OCEAN){ spc[1].body=2; }
    if(WL(MW_SHY)){ spc[0].temper=0; spc[1].temper=0; } if(WL(MW_ANGRY)){ spc[0].temper=2; spc[1].temper=2; }
    wseed=keep;
}
static void hum_from_look(void){ hum.col[HC_SKIN]=look.col[LC_HEAD]; hum.col[HC_HAIR]=look.col[LC_ANT]; hum.col[HC_ACC]=look.col[LC_HORN]; hum.col[HC_SHIRT]=look.col[LC_SHELL]; hum.col[HC_PANTS]=look.col[LC_LEGS]; hum.col[HC_BELT]=look.col[LC_MARK]; hum.col[HC_EYES]=look.col[LC_EYE]; }
static void hum_palette(void){                                                        // the humanoid uses sprite bank 6, painted from its own colours
    volatile u16 *P=OBJ_PAL+6*16; for(int i=0;i<16;i++) P[i]=obj_pal[i];
    if(!hum.made) hum_from_look();
    const u16 *c=hum.col;
    P[2]=shade15(c[HC_SHIRT],8); P[3]=c[HC_SHIRT]; P[4]=lift15(c[HC_SHIRT],7);
    P[6]=shade15(c[HC_SKIN],9); P[7]=c[HC_SKIN]; P[8]=lift15(c[HC_SKIN],6);
    P[9]=c[HC_EYES]; P[10]=c[HC_HAIR]; P[11]=c[HC_PANTS]; P[12]=c[HC_BELT]; P[13]=c[HC_ACC]; P[14]=shade15(c[HC_ACC],9); P[5]=humx.c_back; P[15]=humx.c_hat;
}
// the humanoid's picture is drawn at run time too: 32x64, the body (16 wide, 32 tall) in the bottom half, hats and hair above it,
// capes and wings behind it. Body coordinates as before: x 0..15, y 0..31 (the head round (7.5,5), the feet on row 30).
// POSES (hum_fr): 0 stand, 1 and 2 the two steps of a walk, 3 and 4 a swing (wind-up, strike), 5 hurt, 6 a blink. The picture is drawn again only when the pose changes.
static const s8 hm_up[][3]={{2,10,-1},{3,10,-1},{2,9,-1},{3,9,-1},{1,8,-1},{2,8,-1},{0,7,-1},{1,7,-1},{0,6,7},{1,6,7},{0,5,7},{1,5,7},{127,0,0}};          // an arm thrown up (-1: sleeve colour)
static const s8 hm_fw[][3]={{2,10,-1},{3,10,-1},{2,11,-1},{3,11,-1},{1,12,-1},{2,12,-1},{0,13,-1},{1,13,-1},{0,14,7},{1,14,7},{0,15,7},{1,15,7},{127,0,0}};   // an arm out and down
static const u8 hm_mark[NCAL][3]={{7,7,2},{5,2,5},{6,7,3},{1,2,6},{7,5,7},{7,5,0},{5,7,7}};                  // a small badge on the chest for each calling (3x3)
static void hum_draw(void){
    for(int i=0;i<32*64;i++) bug_px[i]=0;
    #define HP(x,y,v) do{ int xx_=(x)+8, yy_=(y)+32; if(xx_>=0&&xx_<32&&yy_>=0&&yy_<64) bug_px[yy_*32+xx_]=(u8)(v); }while(0)
    int fr=hum_fr, blink=(fr==6), hurt=(fr==5), swing=(fr==3||fr==4), ll=0, rl=0, lao=0, rao=0;
    if(fr==1){ ll=3; lao=1; rao=-1; } if(fr==2){ rl=3; lao=-1; rao=1; } if(hurt){ ll=1; rl=1; }
    int fur=hum.style&1, hs=humx.hair%14, tp=humx.top%14, bt=humx.bot%8, sh=humx.shoes%7, bk=humx.back%9, fc=humx.face%12, bd=humx.beard%8, ht=humx.hat%18;
    // 1. on your back, behind everything
    if(bk==1) for(int y=9;y<=29;y++){ int w=4+(y-9)/4; for(int x=8-w;x<=7+w;x++) HP(x,y,5); }                                     // a cape
    if(bk==2) for(int y=3;y<=20;y++){ int span = y<10 ? y-2 : (20-y)*7/10; for(int k=0;k<=span;k++){ int c=(k==span||((y+k)%3==0&&k>1))?1:5; HP(3-k,y,c); HP(12+k,y,c); } }   // wings
    if(bk==3){ for(int y=11;y<=18;y++) for(int x=1;x<=14;x++) HP(x,y,5); }                                                     // a backpack (straps later)
    if(bk==5){ for(int y=10;y<=19;y++){ HP(0,y,5); HP(1,y,5); HP(14,y,5); HP(15,y,5); } for(int y=20;y<=22;y++){ int c=(y&1)?13:15; HP(0,y,c); HP(1,y+(y==22),c); HP(14,y,c); HP(15,y+(y==22),c); } }   // a jetpack
    if(bk==6){ for(int y=5;y<=16;y++){ HP(12,y,12); HP(13,y,12); HP(14,y,y&1?12:1); } HP(12,3,13); HP(13,2,13); HP(14,3,13); HP(13,4,1); }                   // a quiver, arrows poking out
    if(bk==7){ for(int k=0;k<=17;k++) HP(14-k*3/4,20-k,k<5?13:14); HP(0,2,12); HP(1,1,12); HP(0,3,13); HP(1,3,13); HP(2,3,13); }                         // a sword across the back
    if(bk==8){ for(int y=6;y<=10;y++) for(int x=1;x<=14;x++) HP(x,y,(y==6||y==10)?1:5); for(int y=6;y<=10;y++){ HP(3,y,12); HP(12,y,12); } }               // a bedroll
    // 2. hair and hoods behind the head
    if(!fur){ if(hs==6) for(int y=-3;y<=9;y++) for(int x=1;x<=14;x++){ int dx=x*2-15, dy=y*2-7; if(dx*dx+dy*dy<=26*4) HP(x,y,10); }          // afro
              if(hs==3) for(int y=3;y<=9;y++){ HP(3,y,10); HP(12,y,10); }                                                                     // long hair
              if(hs==4) for(int y=3;y<=12;y++){ HP(12,y,10); HP(13,y,10); }                                                                   // ponytail
              if(hs==11) for(int y=3;y<=14;y++){ HP(2+(y&1),y,10); HP(13-(y&1),y,10); HP(3-(y&1),y,y>9?1:10); HP(12+(y&1),y,y>9?1:10); }               // dreads
              if(hs==12){ for(int y=4;y<=6;y++) for(int x=1;x<=3;x++){ HP(x,y,10); HP(15-x,y,10); } for(int y=7;y<=10;y++){ HP(2,y,10); HP(13,y,10); } HP(2,4,13); HP(13,4,13); } }   // pigtails
    if(tp==5) for(int y=0;y<=10;y++) for(int x=2;x<=13;x++){ int dx=x*2-15, dy=y*2-9; if(dx*dx+dy*dy<=19*4) HP(x,y,3); }                    // a hood
    // 3. the head
    for(int y=0;y<12;y++) for(int x=0;x<16;x++){ int dx=x*2-15, dy=y*2-10; if(dx*dx+dy*dy<=50) HP(x,y,(!fur && y<=3 && hs!=1 && hs!=5) ? 10 : 7); }
    for(int y=2;y<=8;y++) for(int x=4;x<=11;x++){ u8 *q=&bug_px[(y+32)*32+x+8];                                                         // light from the left: a lit cheek, a shaded side and jaw
        if(*q==7){ if(x>=11 || (x==10&&(y==4||y==7)) || (y==8&&x>=8)) *q=6; else if(x<=4 || (x==5&&(y==4||y==7))) *q=8; } }
    if(!fur){ if(hs==2){ for(int x=5;x<=10;x++) HP(x,1,10); HP(5,0,10); HP(7,0,10); HP(9,0,10); HP(6,-1,10); HP(8,-1,10); HP(10,0,10); }            // spiky
              if(hs==5) for(int y=-2;y<=3;y++){ HP(7,y,10); HP(8,y,10); }                                                                     // mohawk
              if(hs==7) for(int y=-2;y<=1;y++) for(int x=5;x<=10;x++){ int dx=x*2-15, dy=y*2; if(dx*dx+dy*dy<=14) HP(x,y,10); }               // bun
              if(hs==8) for(int y=3;y<=7;y++){ HP(4,y,10); HP(11,y,10); HP(3,y,10); HP(12,y,10); }                                           // bob
              if(hs==9){ HP(5,1,10); HP(7,1,10); HP(9,1,10); HP(4,2,10); HP(11,2,10); HP(3,4,10); HP(12,4,10); HP(6,0,10); HP(8,0,10); }       // curly
              if(hs==10){ for(int x=3;x<=9;x++) HP(x,4,10); for(int x=3;x<=6;x++) HP(x,3,10); HP(3,5,10); HP(2,6,10); HP(3,6,10); HP(12,4,10); HP(12,5,10); }   // swept to the side
              if(hs==13){ static const s8 m[]={4,0, 6,-1, 7,0, 9,-1, 11,0, 5,-1, 10,-2, 8,-1, 3,2, 12,2, 2,4, 13,4, 5,4, 10,4}; for(int i=0;i<14;i++) HP(m[i*2],m[i*2+1],10); } }   // messy
    else switch(hs){                                                                   // furry: ears
        case 0: { static const s8 e[]={4,0, 4,1, 5,1, 4,2, 5,2, 6,2, 11,0, 11,1, 10,1, 11,2, 10,2, 9,2}; for(int i=0;i<12;i++) HP(e[i*2],e[i*2+1],10); HP(5,2,13); HP(10,2,13); } break;   // pointy
        case 1: for(int y=-1;y<=3;y++) for(int x=2;x<=13;x++){ int d1=(x*2-9)*(x*2-9)+(y*2-3)*(y*2-3), d2=(x*2-21)*(x*2-21)+(y*2-3)*(y*2-3); if(d1<=10||d2<=10) HP(x,y,(d1<=2||d2<=2)?13:10); } break;   // round
        case 2: for(int y=2;y<=8;y++){ HP(3,y,10); HP(4,y,10); HP(11,y,10); HP(12,y,10); } break;                                       // floppy
        case 3: for(int y=-6;y<=2;y++){ HP(5,y,10); HP(6,y,y<1?13:10); HP(9,y,y<1?13:10); HP(10,y,10); } break;                         // bunny
        case 4: for(int y=-2;y<=2;y++) for(int k=0;k<=y+2;k++){ HP(3+k,y,(k>0&&k<y+2&&y>-1)?13:10); HP(12-k,y,(k>0&&k<y+2&&y>-1)?13:10); } break;   // cat
        case 5: { static const s8 h[]={5,1, 4,0, 3,-1, 3,-2, 4,-3, 10,1, 11,0, 12,-1, 12,-2, 11,-3}; for(int i=0;i<10;i++) HP(h[i*2],h[i*2+1],13); } break;   // horns
        case 6: { static const s8 e[]={4,0, 4,1, 5,1, 4,2, 5,2, 6,2, 11,0, 11,1, 10,1, 11,2, 10,2, 9,2, 7,0, 8,0, 7,1, 8,-1}; for(int i=0;i<16;i++) HP(e[i*2],e[i*2+1],10); } break;   // fluffy
        case 7: for(int y=0;y<=3;y++) for(int x=3;x<=12;x++){ int d1=(x*2-9)*(x*2-9)+(y*2-4)*(y*2-4), d2=(x*2-21)*(x*2-21)+(y*2-4)*(y*2-4); if(d1<=6||d2<=6) HP(x,y,10); } break;   // bear
        case 8: for(int y=-3;y<=2;y++){ HP(4,y,10); HP(11,y,10); if(y>-2){ HP(5,y,y<1?13:10); HP(10,y,y<1?13:10); } if(y>0){ HP(6,y,10); HP(9,y,10); } } break;   // long and pointed
        case 10: for(int k=0;k<=5;k++){ HP(3-k/2,3-k/3,10); HP(12+k/2,3-k/3,10); if(k<4){ HP(3-k/2,4-k/3,13); HP(12+k/2,4-k/3,13); } } break;                    // elf ears: out to the sides
        case 11: for(int y=-5;y<=2;y++){ HP(5,y,y<1?13:10); HP(6,y,10); } for(int y=2;y<=8;y++){ HP(11,y,10); HP(12,y,10); } break;                                   // one up, one down
        case 12: for(int y=-4;y<=2;y++){ HP(4,y,10); HP(11,y,10); if(y==-3||y==-1){ HP(3,y,10); HP(2,y-1,10); HP(12,y,10); HP(13,y-1,10); } } break;                // antlers
        case 13: for(int y=-3;y<=2;y++) for(int k=0;k<=y+3;k++){ if(k<4){ HP(3+k,y,(k>0&&k<y+3&&y>-1)?13:10); HP(12-k,y,(k>0&&k<y+3&&y>-1)?13:10); } } HP(7,-1,10); HP(8,-1,10); HP(7,-2,10); break;   // tall cat
    }
    // 4. the face
    if(fur){ HP(7,6,13); HP(8,6,13); for(int x=6;x<=9;x++) HP(x,7,13); HP(7,7,1); HP(8,7,1); }                                          // the muzzle
    if(hurt && fc!=5 && fc!=6 && fc!=7 && fc!=11){ HP(5,4,1); HP(6,5,1); HP(5,6,1); HP(10,4,1); HP(9,5,1); HP(10,6,1); if(!fur){ HP(7,7,1); HP(8,7,1); HP(7,8,1); HP(8,8,1); } }   // >_< and an open mouth
    else if(blink && fc!=5 && fc!=6 && fc!=7 && fc!=11){ HP(5,5,1); HP(6,5,1); HP(9,5,1); HP(10,5,1); }                                  // eyes shut
    else switch(fc){
        case 0: HP(6,5,9); HP(9,5,9); break;
        case 1: HP(6,4,9); HP(6,5,9); HP(9,4,9); HP(9,5,9); break;                                                                     // big eyes
        case 2: HP(5,5,1); HP(6,4,1); HP(7,5,1); HP(8,5,1); HP(9,4,1); HP(10,5,1); break;                                               // happy
        case 3: HP(5,5,1); HP(6,5,1); HP(9,5,1); HP(10,5,1); break;                                                                     // sleepy
        case 4: HP(6,5,9); HP(9,5,9); HP(5,3,1); HP(6,4,1); HP(10,3,1); HP(9,4,1); break;                                               // angry
        case 5: for(int x=5;x<=10;x++){ HP(x,4,1); HP(x,6,1); } HP(5,5,1); HP(7,5,1); HP(8,5,1); HP(10,5,1); HP(6,5,9); HP(9,5,9); break;   // glasses
        case 6: for(int x=4;x<=11;x++){ HP(x,4,1); HP(x,5,1); } HP(9,4,9); break;                                                       // shades
        case 7: HP(6,5,9); for(int y=4;y<=6;y++) for(int x=8;x<=10;x++) HP(x,y,1); for(int x=4;x<=11;x++) HP(x,3,1); break;            // eyepatch
        case 8: HP(6,5,9); HP(9,5,1); HP(10,5,1); HP(10,4,1); break;                                                                    // a wink
        case 9: HP(6,4,9); HP(6,5,9); HP(9,4,9); HP(9,5,9); HP(5,4,8); HP(10,4,8); if(!fur && !bd){ HP(7,7,1); HP(8,7,1); HP(7,8,1); HP(8,8,1); } break;   // surprised
        case 10: HP(6,5,9); HP(9,5,9); HP(10,3,1); HP(10,4,1); HP(11,5,1); HP(11,6,1); break;                                            // a scar over one eye
        case 11: for(int x=4;x<=11;x++){ HP(x,4,13); HP(x,5,14); } HP(5,4,8); HP(10,4,8); break;                                        // a visor
    }
    if(!fur && !blink && (hs==1||hs==5) && (fc<4||fc==8||fc==9||fc==10)){ HP(5,3,10); HP(6,3,10); HP(9,3,10); HP(10,3,10); }                   // eyebrows on a bald head
    if(!fur && !hurt && !bd && fc!=9){ HP(7,7,6); HP(8,7,6); }                                                                          // a small mouth
    if(!fur) HP(8,6,6);                                                                                                                 // a nose
    switch(bd){
        case 1: HP(6,7,1); HP(7,8,1); HP(8,8,1); HP(9,7,1); break;                                                                     // a smile
        case 2: HP(5,7,10); HP(6,7,10); HP(9,7,10); HP(10,7,10); HP(6,6,10); HP(9,6,10); break;                                         // moustache
        case 3: for(int y=6;y<=9;y++) for(int x=3;x<=12;x++){ int dx=x*2-15, dy=y*2-10; if((dx*dx+dy*dy<=50 || (y==9 && x>=5 && x<=10)) && !(y==7 && x>=6 && x<=9)) HP(x,y,10); } break;   // beard
        case 4: HP(7,8,10); HP(8,8,10); HP(7,9,10); HP(8,9,10); break;                                                                 // goatee
        case 5: HP(6,7,9); HP(9,7,9); HP(6,8,9); HP(9,8,9); break;                                                                     // fangs
        case 6: for(int y=6;y<=15;y++){ int w=y<10 ? 5 : 5-(y-9)*5/7; for(int x=8-w-1;x<=7+w+1;x++){ if(y<=9 && x>=5 && x<=10 && y<=8) continue; HP(x,y,10); } } break;   // a long beard down the chest
        case 7: for(int y=6;y<=9;y++) for(int x=3;x<=12;x++){ int dx=x*2-15, dy=y*2-10; if(dx*dx+dy*dy<=50 && ((x+y)&1) && !(y==7 && x>=6 && x<=9)) HP(x,y,10); } break;   // stubble
    }
    // 5. neck, body, arms
    for(int y=9;y<11;y++){ HP(7,y,7); HP(8,y,6); }
    for(int y=10;y<20;y++) for(int x=4;x<12;x++) HP(x,y, x==4?2 : x==11?4 : 3);
    for(int y=11;y<=13;y++){ HP(8,y,4); HP(9,y,4); }                                                                                    // light on the chest
    if(tp==0 || tp==1){ HP(7,10,7); HP(8,10,6); HP(7,11,6); }                                                                          // an open neck
    int lc = (tp==2||tp==3) ? 7 : 3;
    for(int y=10;y<20;y++){
        int arm = (tp==2||tp==3) ? 7 : (tp==1||tp==7||tp==10) && y>=13 ? 7 : 3; if(y>=18) arm = tp==13 ? 13 : 7;          // sleeves: long, short or none; hands (gloves in a space suit)
        int ec = arm==7 ? 6 : arm==13 ? 14 : 2;
        if(!swing && !hurt){ HP(2,y+lao,arm); HP(3,y+lao,ec); }
        if(!hurt){ HP(13,y+rao,arm); HP(12,y+rao,ec); }
        if(arm==3 && y==16 && tp!=2 && tp!=3){ if(!swing && !hurt){ HP(2,y+lao,2); HP(3,y+lao,2); } HP(12,y+rao,2); HP(13,y+rao,2); } }   // cuffs
    if(swing || hurt) for(int i=0; (swing && fr==4 ? hm_fw : hm_up)[i][0]!=127; i++){ const s8 *p=(swing && fr==4 ? hm_fw : hm_up)[i]; HP(p[0],p[1],p[2]<0?lc:p[2]); if(hurt) HP(15-p[0],p[1],p[2]<0?lc:p[2]); }
    if(tp==2) for(int y=10;y<19;y++){ HP(4,y,7); HP(11,y,7); }                                                                         // tank top
    if(tp==3) for(int y=10;y<19;y++) for(int x=6;x<=9;x++) HP(x,y,12);                                                                  // a vest over a shirt
    if(tp==4){ for(int y=11;y<19;y++){ HP(7,y,12); HP(8,y,12); } HP(6,10,4); HP(9,10,4); for(int y=14;y<=15;y++){ HP(5,y,1); HP(10,y,1); } }  // a jacket, with pockets
    if(tp==5){ for(int y=15;y<=16;y++) for(int x=6;x<=9;x++) HP(x,y,2); HP(6,11,9); HP(9,11,9); }                                       // hoodie: pocket, strings
    if(tp==8){ for(int x=4;x<12;x++){ HP(x,12,4); HP(x,15,4); } for(int y=9;y<=11;y++) for(int x=1;x<=4;x++){ HP(x,y,4); HP(x+10,y,4); } HP(7,13,12); HP(8,13,12); HP(7,14,12); HP(8,14,12); }   // armour
    if(tp==9) for(int y=11;y<19;y+=2){ for(int x=4;x<12;x++) HP(x,y,12); HP(2,y,12); HP(3,y,12); HP(12,y,12); HP(13,y,12); }          // stripes
    if(tp==10){ for(int y=10;y<=11;y++) for(int x=5;x<=10;x++) HP(x,y,4); HP(7,12,2); HP(8,12,2); }                                    // a tunic: a laced neck
    if(tp==11){ for(int y=14;y<20;y++) for(int x=4;x<12;x++) HP(x,y,11); for(int y=10;y<=13;y++){ HP(5,y,11); HP(10,y,11); } HP(5,14,12); HP(10,14,12); HP(7,16,1); HP(8,16,1); }   // dungarees
    if(tp==12){ for(int y=10;y<20;y++){ HP(7,y,4); HP(8,y,4); } HP(6,10,4); HP(9,10,4); HP(5,11,4); HP(10,11,4); }                     // a coat, open at the front
    if(tp==13){ for(int x=5;x<=10;x++) HP(x,10,13); for(int y=12;y<=14;y++) for(int x=6;x<=9;x++) HP(x,y,14); HP(7,13,9); HP(8,13,4); }     // a space suit: collar ring, chest panel
    if(tp!=2){ int cl=hum_calling(); if(cl!=CAL_NONE) for(int y=0;y<3;y++) for(int x=0;x<3;x++) if((hm_mark[cl][y]>>(2-x))&1) HP(5+x,12+y,12); }   // your calling's badge
    for(int x=4;x<12;x++) HP(x,19,12);                                                                                                  // the belt
    HP(7,19,13); HP(8,19,13);                                                                                                           // and its buckle
    // 6. legs and feet
    int skirt = tp==6 ? 28 : tp==7 ? 25 : tp==10 ? 25 : tp==12 ? 27 : 0;                                                          // a robe or a dress covers the legs
    for(int s=0;s<2;s++){ int lift = s==0 ? ll : rl, x0 = s==0 ? 5 : 8, x1 = s==0 ? 7 : 10;
        for(int y=20;y<=29-lift;y++){ int yy=y+lift; for(int x=x0;x<=x1;x++){
            int c = bt==5 ? 7 : 11;                                                              // trousers (or bare legs, or fur)
            if(bt==1 && yy>=24) c=7; if(bt==2 && yy>=25) c=7; if(bt==4 && (x==5||x==10)) c=12;  // shorts, under a skirt, side stripes
            if(bt==6 && yy>=26) c=7; if(bt==7 && yy>=25) c = ((x+yy)&1) ? 7 : 11;                // capri trousers, ragged ones
            if(x==10 && yy<27){ if(c==7) c=6; else if(c==11 && (yy&1)) c=1; }                    // a shaded outer edge
            if(yy>=27){ c = (sh==3||sh==4) ? 7 : 13; if(sh==4 && (yy==27||yy==29)) c=13; if(sh==2 && yy==28 && (x==6||x==9)) c=9; }   // shoes, bare feet, sandals, trainers
            if(sh==1 && yy>=24) c = yy==24 ? 14 : 13;                                            // boots
            if(sh==5 && yy>=24) c = (x==x0||x==x1) ? 14 : 13;                                    // shin guards
            if(sh==6 && (yy==25||yy==26)) c=12;                                                  // socks
            HP(x,y,c); } } }
    for(int y=23;y<=29-ll;y++) HP(7,y,1);                                                                                                // a dark line between the legs
    if(bt==2) for(int y=20;y<25;y++){ int w=(y-20)/2; for(int x=4-w;x<=11+w;x++) HP(x,y,11); }                                       // a skirt
    if(bt==3) for(int y=20;y<27;y++){ HP(4,y,11); HP(11,y,11); }                                                                       // baggy trousers
    if(skirt) for(int y=20;y<skirt;y++){ int w = tp==7 ? (y-19)/2 : tp==10 ? (y-19)/3 : 0; if(tp==12){ for(int x=4;x<=6;x++) HP(x,y,x==4?2:3); for(int x=9;x<=11;x++) HP(x,y,x==11?2:4); continue; }
        for(int x=4-w;x<=11+w;x++) HP(x,y, x==4-w?2 : x==11+w?4 : 3); }                                                                 // robe, dress, tunic, coat
    for(int x=4;x<8;x++) HP(x,30-ll,1); for(int x=8;x<12;x++) HP(x,30-rl,1);
    // 7. in front: scarf, straps, hair over the shoulders, and the hat
    if(bk==4){ for(int x=5;x<=10;x++){ HP(x,9,5); HP(x,10,5); } for(int y=11;y<=15;y++){ HP(10,y,5); HP(11,y,5); } }                    // a scarf
    if(bk==3) for(int y=10;y<=15;y++){ HP(5,y,5); HP(10,y,5); }                                                                         // backpack straps
    if(bk==6) for(int k=0;k<=7;k++){ HP(5+k,10+k,12); HP(6+k,10+k,1); }                                                                 // the quiver's strap
    if(!fur && hs==3) for(int y=9;y<=13;y++){ HP(4,y,10); HP(5,y,10); HP(10,y,10); HP(11,y,10); }
    switch(ht){
        case 1: for(int y=1;y<=2;y++) for(int x=4;x<=11;x++) HP(x,y,15); for(int x=11;x<=13;x++) HP(x,2,15); HP(7,0,15); HP(8,0,15); break;                       // cap
        case 2: for(int x=3;x<=12;x++) HP(x,1,15); for(int y=-6;y<=0;y++) for(int x=5;x<=10;x++) HP(x,y,y==-1?12:15); break;                                     // top hat
        case 3: for(int y=-9;y<=1;y++){ int w=(y+9)/2; for(int x=7-w;x<=8+w;x++) HP(x,y,15); } for(int x=2;x<=13;x++) HP(x,2,15); HP(7,-4,9); HP(8,-3,9); break;   // wizard
        case 4: for(int y=0;y<=1;y++) for(int x=4;x<=11;x++) HP(x,y,15); HP(4,-1,15); HP(7,-1,15); HP(8,-1,15); HP(11,-1,15); HP(4,-2,15); HP(11,-2,15); HP(5,1,9); HP(10,1,9); HP(7,0,12); HP(8,0,12); break;   // crown
        case 5: for(int x=4;x<=11;x++){ HP(x,2,12); HP(x,1,15); HP(x,0,15); } for(int x=5;x<=10;x++) HP(x,-1,15); HP(7,-2,9); HP(8,-2,9); break;                // beanie
        case 6: for(int x=1;x<=14;x++) HP(x,1,15); for(int y=-3;y<=0;y++) for(int x=5;x<=10;x++) HP(x,y,y==0?12:15); HP(7,-3,0); HP(8,-3,0); break;              // cowboy
        case 7: for(int y=-1;y<=4;y++) for(int x=3;x<=12;x++){ int dx=x*2-15, dy=y*2-6; if(dx*dx+dy*dy<=60 && y<=4) HP(x,y,15); } for(int x=5;x<=10;x++) HP(x,4,9); HP(7,-2,12); HP(8,-2,12); HP(7,-1,12); HP(8,-1,12); break;   // helmet
        case 8: for(int x=4;x<=11;x++) HP(x,3,15); HP(12,4,15); HP(13,5,15); HP(12,5,15); break;                                                                  // headband
        case 9: HP(11,1,15); HP(12,0,15); HP(13,0,15); HP(12,2,15); HP(13,2,15); HP(13,1,15); break;                                                              // bow
        case 10: for(int x=5;x<=10;x++){ HP(x,-3,15); HP(x,-1,15); } HP(4,-2,15); HP(11,-2,15); break;                                                           // halo
        case 11: for(int y=-6;y<=1;y++){ int w=(y+6)/3; for(int x=7-w;x<=8+w;x++) HP(x,y,(y==-4||y==-1)?12:15); } HP(7,-7,9); HP(8,-7,9); break;              // party hat
        case 12: for(int y=1;y<=2;y++) for(int x=4;x<=11;x++) HP(x,y,15); for(int x=11;x<=13;x++) HP(x,2,15); HP(7,0,15); HP(8,0,15);                              // feather cap
                 for(int k=0;k<=5;k++){ HP(11+k/2,1-k,13); HP(12+k/2,1-k,k&1?13:14); } break;
        case 13: for(int x=3;x<=12;x++) HP(x,2,12); for(int y=0;y<=1;y++) for(int x=4;x<=6;x++){ HP(x,y,14); HP(x+5,y,14); } HP(4,0,13); HP(9,0,13); HP(5,1,9); HP(10,1,9); break;   // goggles on the brow
        case 14: for(int y=-1;y<=4;y++) for(int x=3;x<=12;x++){ int dx=x*2-15, dy=y*2-6; if(dx*dx+dy*dy<=60 && y<=4) HP(x,y,15); } for(int x=5;x<=10;x++) HP(x,4,9);   // horned helmet
                 for(int k=0;k<=4;k++){ HP(2-k/2,1-k,13); HP(13+k/2,1-k,13); } break;
        case 15: for(int y=-3;y<=1;y++){ int w=2+(y+3)*2+(y>-1); for(int x=7-w;x<=8+w;x++) if(x>=0&&x<=15) HP(x,y,15); } for(int x=1;x<=14;x++) HP(x,2,15); HP(7,-1,13); HP(8,-1,13); HP(7,0,13); HP(8,0,13); HP(7,0,0); break;   // pirate hat
        case 16: for(int y=-8;y<=-1;y++) for(int x=3;x<=12;x++){ int dx=x*2-15, dy=(y+6)*2; if(y>=-3 ? (x>=4&&x<=11) : (dx*dx+dy*dy<=75)) HP(x,y,15); } for(int x=4;x<=11;x++){ HP(x,0,15); HP(x,1,12); } break;   // chef
        case 17: for(int k=0;k<=5;k++){ HP(5-k/3,0-k,15); HP(10+k/3,0-k,15); } HP(3,-6,13); HP(4,-6,13); HP(3,-7,13); HP(4,-7,13); HP(11,-6,13); HP(12,-6,13); HP(11,-7,13); HP(12,-7,13); for(int x=4;x<=11;x++) HP(x,2,15); break;   // antennae
    }
    #undef HP
    for(int i=0;i<32*64;i++) if(!bug_px[i]){ int y=i>>5, x=i&31, o=0;                  // an outline round everything (as before)
        if(x>0 && bug_px[i-1]>1) o=1; if(x<31 && bug_px[i+1]>1) o=1; if(y>0 && bug_px[i-32]>1) o=1; if(y<63 && bug_px[i+32]>1) o=1;
        if(o) bug_px[i]=1; }
}
static void hum_build(void){ hum_draw(); px_tiles(32,64,T_HUMAN); hum_cur=hum_fr+1; }
__attribute__((noinline)) static void hum_set(int f){ if(f+1!=hum_cur){ hum_fr=(u8)f; hum_build(); } }                // changes the pose (drawn again only when it differs)
// on the planet: hurt, swinging, walking, blinking or standing (kept out of the fast code on purpose)
__attribute__((noinline)) static void hum_pose(int moved){ EW static u8 hp_was, hp_t; int hh=hearts>255?255:(int)hearts; if(hh<hp_was) hp_t=14; hp_was=(u8)hh; if(hp_t) hp_t--;
    hum_set(hp_t ? 5 : mine_t ? (mine_t>4 ? 3 : 4) : moved ? 1+((frames>>3)&1) : (frames%170<5 ? 6 : 0)); }
// draws the humanoid (and its tail, and the tool in its hand) into shadow_oam from slot on; z=2 is the planet's 2x drawing, z=1 is half that (the creator preview)
__attribute__((noinline)) static int hum_oam(int slot, int cx, int feet, int z, int facing, int lean, int sq, int shr, int sw, int tool){
    if(z==2 && shr>=64){ hum_pose(sw); if(sw) sw--; }                                  // on the planet (the only place the shrink ray's 64 is added): pick the pose, sw becomes the tool's bob
    int k=3-z, pa=hum_wd[hum.build%3]*k+shr, pd=hum_ht[hum.height%5]*k+shr; if(z==2){ pa=pa*4/3; pd=pd*4/3; }       // on the planet and in karts it is three quarters of its old size (the creator preview, z=1, is unchanged)
    int h=32*256/pd, wpx=16*256/pa; if(z==2 && !hum_fr && ((frames>>5)&1)) sq+=3;                   // standing: it breathes
    set_affine(31, facing?-pa:pa, facing?lean:-lean, 0, pd+sq);
    shadow_oam[slot].a0 = ((feet-h-64)&255) | (1<<8)|(1<<9) | (2<<14);              // 32x64, drawn at run time (hum_draw): the body is its bottom half
    shadow_oam[slot].a1 = ((cx-32)&511) | (31<<9) | (3<<14); shadow_oam[slot].a2 = T_HUMAN | (6<<12); slot++;
    if(hum.style && slot<125){ int tx = facing ? cx-wpx/2-2*z : cx+wpx/2+2*z, ty = feet - 11*h/32 - 4*z;      // the tail sits behind the hips
        shadow_oam[slot].a0 = ((ty-16)&255) | (1<<8)|(1<<9);
        shadow_oam[slot].a1 = ((tx-16)&511) | (31<<9) | (1<<14); shadow_oam[slot].a2 = T_TAIL | (6<<12); slot++; }
    if(tool>=0 && slot<125){ static const s8 tdy[7]={0,0,0,-12,-4,-12,0}, tdx[7]={0,0,0,1,2,1,0};          // the tool follows the hand through the poses
        int hx = (facing ? cx+10+tdx[hum_fr%7] : cx-18-tdx[hum_fr%7]), hy = feet - 30*h/64 + sw + tdy[hum_fr%7]*h/32;
        shadow_oam[slot].a0 = (hy&255); shadow_oam[slot].a1 = (hx&511) | (facing?0:(1<<12)); shadow_oam[slot].a2 = (T_TOOL0+tool); slot++; }
    return slot;
}
__attribute__((noinline)) static int hum_oam_still(int slot, int cx, int feet, int z, int facing, int lean, int sq, int shr, int sw, int tool){ hum_set(0); return hum_oam(slot,cx,feet,z,facing,lean,sq,shr,sw,tool); }   // (in karts and on the pause screen)
static void form_palette(void){ volatile u16 *P=OBJ_PAL+6*16; for(int i=0;i<16;i++) P[i]=obj_pal[i]; if(form==FORM_HUMAN){ hum_palette(); return; } u16 c=form_col?form_col:look.col[LC_SHELL]; P[6]=shade15(c,7); P[7]=c; P[8]=lift15(c,8); P[5]=look.col[LC_EYE]; }
static int me_oam(int slot, int cx, int feet, int frame){                               // you, as a sprite, for the pause screen's portrait
    if(form==FORM_HUMAN) return hum_oam_still(slot,cx,feet,1,1,0,0,0,frame,(tools_owned && form==FORM_HUMAN) ? tool_held : -1);
    if(form==FORM_CREATURE){ int fl=form_body==2; set_affine(30,-128,0,0,128);
        shadow_oam[slot].a0 = ((feet-(fl?16:32)-(fl?6+frame*2:frame))&255) | (1<<8)|(1<<9) | (fl?(1<<14):0);
        shadow_oam[slot].a1 = ((cx-16)&511) | (30<<9) | (fl?(0<<14):(1<<14)); shadow_oam[slot].a2 = (form_body==0?T_HOPPER:form_body==1?T_GRAZER:T_FLYER) | (6<<12); return slot+1; }
    set_affine(30,-205,0,0,205);                                                        // the bug, a little bigger than life, walking on the spot (wings and hats fit the frame)
    bug_obj(slot,cx,feet-10,30,205); shadow_oam[slot].a2 = bug_tile(frame) | BUG_BANK; return slot+1;
}
static void species_palette(void){                                                    // sprite banks 4 and 5: the two species' colours
    for(int s=0;s<2;s++){ volatile u16 *P=OBJ_PAL+(4+s)*16; for(int i=0;i<16;i++) P[i]=obj_pal[i];
        u16 c=spc[s].col; P[6]=shade15(c,7); P[7]=c; P[8]=lift15(c,8); P[5]=rgb15(250,250,250); }
    form_palette();
}
// ---------------------------------------------------------------- building the city into the land
static u32 hsh(u32 a, u32 b){ u32 h=a*0x9E3779B1u ^ (b+0x7F4A7C15u)*0x85EBCA6Bu; h^=h>>15; h*=0xC2B2AE35u; h^=h>>13; return h; }
// patch 40: a city is not a disc. Its border wanders (smooth noise from the world's seed), a wall / ring road / avenue runs along it (by tech), and OUTSKIRTS
// fade out beyond it: the main avenues carry on as roads, scattered houses thin out, and field plots are fenced by banks. city_depth() > 0 = inside the city.
static int city_tech(void);
static int cn_lat(int gx, int gy, int k){ return (int)(hsh(wd.tseed*5u+(u32)k, (u32)((gx+512)*1031+(gy+512)))&255)-128; }
static int cn_noise(int x, int y, int sh, int k){                                       // smooth value noise, -128..127, lattice cell = 1<<sh texels
    x+=4096; y+=4096; int gx=x>>sh, gy=y>>sh, m=(1<<sh)-1, ux=((x&m)<<8)>>sh, uy=((y&m)<<8)>>sh;
    ux=ux*ux*(768-2*ux)>>16; uy=uy*uy*(768-2*uy)>>16;
    int a=cn_lat(gx,gy,k), b=cn_lat(gx+1,gy,k), c=cn_lat(gx,gy+1,k), d=cn_lat(gx+1,gy+1,k);
    int t=a+(((b-a)*ux)>>8), u=c+(((d-c)*ux)>>8); return t+(((u-t)*uy)>>8); }
static int city_depth(int x, int y){                                                  // texels from the border (x,y: texels from the city's centre); + inside, - outside
    int Rb=city_r*2, dist=isqrt((u32)(x*x+y*y));
    if(wd.cls==PC_ECUMENOPOLIS) return Rb-dist;                                         // a city planet: the whole world, as before
    int sh = Rb>=48 ? 5 : 4;
    return Rb-dist - cn_noise(x,y,sh,1)*Rb*22/12800 - cn_noise(x,y,sh-2,2)*Rb*7/12800; }
static int city_ow(void){ if(wd.cls==PC_ECUMENOPOLIS) return 0; return 10+city_tech()*3; }        // outskirts width in texels (bigger for a bigger city)
static int city_bw(void){ if(wd.cls==PC_ECUMENOPOLIS) return 0; int T=city_tech(); return T<=1?4:T<=3?5:6; }   // the border strip: wall + path, ring road + pavement, avenue + pavement
static int in_city_cell(int x, int y){ if(!city_r) return 0; int dx=((x-city_cx+64)&TMASK)-64, dy=((y-city_cy+64)&TMASK)-64; return city_depth(dx*2,dy*2)>0; }
static void city_flatten(void){                                                       // before smoothing: a level ground for the town and its outskirts
    if(!wd.city){ city_r=0; return; }
    city_r = wd.cls==PC_ECUMENOPOLIS ? 62 : 9 + wd.csize*6;                          // a city planet: the city is the whole world
    int a=wr(256), d = wd.cls==PC_ECUMENOPOLIS ? 0 : city_r+14+wr(6); city_cx=(64+((cosx(a)*d)>>14))&TMASK; city_cy=(64+((sinx(a)*d)>>14))&TMASK;
    int sum=0, n=0; for(int y=-city_r;y<=city_r;y+=3) for(int x=-city_r;x<=city_r;x+=3){ sum+=hmap[((city_cy+y)&TMASK)*TW+((city_cx+x)&TMASK)]; n++; }
    int L=sum/n; if(L<water_lv+14) L=water_lv+14; if(L>110) L=110;
    if(wd.cls==PC_ECUMENOPOLIS){
        for(int y=-city_r-4;y<=city_r+4;y++) for(int x=-city_r-4;x<=city_r+4;x++){ int d2=x*x+y*y, r2=city_r*city_r, r3=(city_r+4)*(city_r+4);
            int t = d2<r2 ? 256 : d2>r3 ? 0 : 256-(d2-r2)*256/(r3-r2+1); int i=((city_cy+y)&TMASK)*TW+((city_cx+x)&TMASK); hmap[i]=(hmap[i]*(256-t)+L*t)>>8; }
        return; }
    int ow=city_ow(), span=city_r*14/10+ow/2+7;
    for(int y=-span;y<=span;y++) for(int x=-span;x<=span;x++){ int i=((city_cy+y)&TMASK)*TW+((city_cx+x)&TMASK), dd=city_depth(x*2,y*2), t;
        if(dd>0) t=256;                                                                   // the city itself (water inside it is filled in, as before)
        else { int o=-dd; if(hmap[i]<water_lv-2) t=0;                                    // the outskirts keep lakes and the sea
            else if(o<=ow) t=256; else if(o<ow+10) t=256-(o-ow)*256/10; else t=0; }      // level over the outskirts, then a slope back to the land
        hmap[i]=(hmap[i]*(256-t)+L*t)>>8; }
}
static int city_tech(void){
#ifdef TEST_TECH
    return TEST_TECH;                                                                  // (test builds: force the city's tech, 0 huts .. 5 megacity)
#endif
                                                             // how advanced the city is, 0 huts .. 5 megacity: its size, its world's economy (tech and mining build tall), a city planet most of all
    int t = wd.cls==PC_ECUMENOPOLIS ? 5 : wd.csize; int eco = endless ? sys[cur_sys].eco : zone%4; static const u8 eb[4]={0,1,2,1};   // farming, mining, tech, hive
    t += eb[eco&3]; return t>5 ? 5 : t; }
static void city_stamp(void){                                                         // after smoothing: streets, blocks, towers, a plaza, the border, the outskirts
    if(!city_r){ city_L=0; city_on=0; return; }
    int L = hmap[city_cy*TW+city_cx]; city_L=L; city_on=1; int tx0=city_cx*2, ty0=city_cy*2, R=city_r*2; int TT=city_tech();   // the roads come from the tech: huts get wandering one-texel tracks, towns a plain two-texel grid, big cities wide avenues every fourth block
    int eco=wd.cls==PC_ECUMENOPOLIS, OW=city_ow(), BW=city_bw(), E=BW+12, RM=eco?R:R*14/10+OW+2;
    for(int y=-RM;y<=RM;y++) for(int x=-RM;x<=RM;x++){ int d=city_depth(x,y); if(d<=-OW) continue;
        int tx=(tx0+x)&HMASK, ty=(ty0+y)&HMASK, i=ty*HW+tx;
        int gx=x+R*4, gy=y+R*4;                                                       // positive grid coordinates
        int gxs=gx, gys=gy;                                                            // every street snaps to the block grid (huts too: straight tracks)
        int sx=gxs&7, sy=gys&7;                                                       // where in the 8-texel block (4 cells)
        int wxw = TT<=1 ? 1 : 2, wyw = wxw; if(TT>=4){ if(((gxs>>3)&3)==0) wxw++; if(((gys>>3)&3)==0) wyw++; }    // street widths (an avenue is 3 texels)
        int lx=((tx-128+128)&HMASK)-128, ly=((ty-128+128)&HMASK)-128, nf=lx*lx+ly*ly;
        if(d<=0){                                                                      // ---- the outskirts: roads out of town, scattered houses, fenced fields
            if(hfine[i]<water_lv || nf<18*18) continue;                               // lakes stay lakes; the landing field stays clear
            int o=-d, frac=(OW-o)*256/OW;                                              // 256 at the border .. 0 at the edge of the outskirts
            if(((((gxs>>3)&3)==0) && sx<wxw) || ((((gys>>3)&3)==0) && sy<wyw)){ hfine[i]=L; cmap[i]=74; continue; }   // the main avenues carry on as roads
            u32 h=hsh((u32)(gxs>>3)+wd.tseed*3u+77u,(u32)(gys>>3)); int hv=(h>>8)&255;
            if(hv < ((frac*(110+TT*14))>>8)){                                          // a house (thinner and thinner outward)
                int fx=2+((h>>4)&1), fy=2+((h>>6)&1);
                if(sx>=2 && sx-2<fx && sy>=2 && sy-2<fy){ int tall=26+TT*4+((h>>10)&7)*3, hh=L+tall; if(hh>255) hh=255; hfine[i]=hh; cmap[i]=BLD_B+(((h>>17)&1)*4)+((tx^ty)&1); }
                continue; }
            if(((h>>16)&3)!=0 && frac>30){                                             // a field: banks around the plot, the crop is the land's own colour
                int vb = sx==0 && ((gxs>>3)&1) && ((h>>20)&3)!=0, hb = sy==0;
                if(vb || hb){ hfine[i]=L; cmap[i]=81; } }
            continue; }
        hfine[i]=L;
        if(x*x+y*y < 36){ cmap[i]=80; continue; }                                     // the plaza in the middle
        if(nf < 14*14){ cmap[i]=80; continue; }                                        // the landing field stays clear
        if(d<BW){                                                                      // ---- the border: a wall with gates (huts, villages), a ring road with a pavement (towns, cities), a wide avenue (big cities)
            if(TT<=1){ if(sx<2 || sy<2) cmap[i]=74; else if(d<2){ hfine[i]=L+16; cmap[i]=BLD_B+((tx^ty)&1); } else cmap[i]=81; continue; }
            int rw = TT<=3 ? 3 : 4;
            if(d<rw){ int dash = d>=1 && (TT<4 ? d==1 : d<=2) && (((tx+ty)>>1)&1); cmap[i]= dash ? 75 : 74; }
            else cmap[i] = (sx<wxw || sy<wyw) ? 74 : 80;
            continue; }
        { int cw1=0, cw2=0;
          if(TT>=2){ cw1 = sx<wxw && sy>=wyw && (sy==wyw || sy==7), cw2 = sy<wyw && sx>=wxw && (sx==wxw || sx==7);   // zebra crossings on both sides of every crossing
              if(cw1){ cmap[i]=(sx&1)?74:75; continue; } if(cw2){ cmap[i]=(sy&1)?74:75; continue; } }
          if(sx<wxw || sy<wyw){ int dash = (sx==(wxw==3) && sx<wxw && sy>=wyw && (gys&3)==1) || (sy==(wyw==3) && sy<wyw && sx>=wxw && (gxs&3)==1);   // a dotted line down the middle that stops at crossings
              cmap[i] = dash ? 75 : 74; continue; } }
        int bx=gxs>>3, by=gys>>3; u32 h=hsh(bx+wd.tseed, by); int kind=h&15;
        // Neighbourhoods occupy 4x4 connected blocks: a coherent, seeded land-use
        // pattern rather than independent towers scattered randomly in every lot.
        int district=(hsh(((u32)(bx>>2))^wd.tseed^0x51C1A7u,(u32)(by>>2))>>29)&7;
        if(kind<3 || (district==0 && kind<10)){
            // True green parks use the world's own ground ramp; paths and the
            // protected landing field remain open and walkable.
            cmap[i]=district==0 ? GND_B+9+((h>>10)&3) : 80; continue; }                                            // an empty lot: a little square
        if(!eco && d<E && (int)((h>>12)&15) < (E-d)*9/12){ cmap[i]=80; continue; }     // toward the edge more lots stand empty
        int T=TT; int tower = kind >= 15-(T+1)/2; if(district==1 || district==5) tower=0; if(district==6 && T>=2) tower=kind>=11; if(!eco && d<E) tower=0;               // higher tech: more towers (none at the edge)
        int fx=2+(((h>>4)&3)*(2+T))/5, fy=2+(((h>>6)&3)*(2+T))/5; if(fx>6) fx=6; if(fy>6) fy=6;   // and bigger footprints (huts 2-3 texels, megacity blocks up to 6)
        if(sx-2>=fx || sy-2>=fy){ cmap[i]=80+((h>>8)&1); continue; }                  // the yard around it
        int cen=R*R-(x*x+y*y); int sp=50+T*18, bs=40+T*14; int tall = bs + ((h>>10)&127)*sp/128*(cen/2+R*R/2)/(R*R+1);   // taller near the middle, taller with tech
        if(tower){ tall = 80 + ((h>>10)&127)*(30+T*20)/128; if(((sx-2)>=1 && (sx-2)<fx-1 && (sy-2)>=1 && (sy-2)<fy-1) && fx>=4 && fy>=4) tall += tall/4; }   // a tower; wide ones step in at the top
        if(district==1 || district==5) tall = 22+(tall-22)*2/3;                    // lower residential and garden neighbourhoods
        if(district==6 && T>=2) tall += tall/4;                                // industrial and commercial centre
        if(!eco && d<E) tall = 28 + (tall-28)*(d-BW+1)/(E-BW+1);                        // lower toward the edge
        int hh=L+tall; if(hh>255) hh=255; hfine[i]=hh;
        int tn=(h>>17)&3; if(T==0) tn&=2; else if(T>=3 && ((h>>20)&1)) tn|=1;           // tint: glass (odd) only from a city of some size, more of it with tech
        cmap[i] = BLD_B + tn*2 + ((tx^ty)&1); }
}
static void city_people(int *k){                                                      // doors, locals and stalls on the streets
    if(!city_r) return;
    int R=city_r*2, tx0=city_cx*2, ty0=city_cy*2, placed=0;
    static const u8 want[14]={O_MARKET,O_CANTINA,O_OFFICE,O_RACE,O_HOME,O_HOME,O_MARKET,O_CANTINA,O_HOME,O_OFFICE,O_HOME,O_HOME,O_CANTINA,O_HOME};
    int nwant = wd.cls==PC_ECUMENOPOLIS ? 14 : 4 + wd.csize;
    for(int t=0;t<900 && placed<nwant && *k<NPO-20;t++){                               // a door needs a building behind it and a street in front
        int x=wr(2*R+1)-R, y=wr(2*R+1)-R; if(city_depth(x,y)<4) continue;      /* patch 40: inside the wandering border */
        int tx=(tx0+x)&HMASK, ty=(ty0+y)&HMASK; if(cmap[ty*HW+tx]!=74 && cmap[ty*HW+tx]!=75) continue;
        int ok=0; for(int d=1;d<=4 && !ok;d++){ int c=cmap[((ty-d)&HMASK)*HW+tx]; if(c>=BLD_B && c<BLD_B+8) ok=1; } if(!ok) continue;   // a building just behind
        PObj *o=&po[(*k)++]; o->kind=want[placed<14?placed:13]; o->alive=1; o->hp=1; o->var=wr(2); o->x=(tx<<15)+(1<<14); o->y=(ty<<15)+(1<<14)+(1<<13); placed++; }
    int nloc = wd.cls==PC_ECUMENOPOLIS ? 26 : 3+wd.csize*3;
    for(int t=0;t<900 && nloc && *k<NPO-20;t++){ int x=wr(2*R+1)-R, y=wr(2*R+1)-R; if(city_depth(x,y)<=0) continue;      /* patch 40 */
        int tx=(tx0+x)&HMASK, ty=(ty0+y)&HMASK; int c=cmap[ty*HW+tx]; if(c!=74 && c!=75 && c!=80) continue;
        PObj *o=&po[(*k)++]; o->kind=O_LOCAL; o->alive=1; o->hp=wr(3)==0; o->var=wr(2); o->x=(tx<<15)+(1<<14); o->y=(ty<<15)+(1<<14); nloc--; }
    // Streets, doors and stalls are already placed. Green blocks can now host
    // small groves rather than appearing as empty coloured squares. This uses
    // the existing sprite pool and never allocates a second world map.
    { int planted=0, want=3+wd.csize*2;
      for(int tries=0;tries<600 && planted<want && *k<NPO-32;tries++){
        int x=wr(2*R+1)-R, y=wr(2*R+1)-R; if(city_depth(x,y)<city_bw()+4) continue;
        int tx=(tx0+x)&HMASK, ty=(ty0+y)&HMASK, ci=ty*HW+tx, c=cmap[ci];
        if(c<GND_B+9 || c>GND_B+12 || hfine[ci]<water_lv+2) continue;
        PObj *o=&po[(*k)++]; o->kind=(planted&3)==3?O_FLOWER:O_TREE;
        o->alive=1; o->hp=3; o->var=0; o->x=(tx<<15)+(1<<14); o->y=(ty<<15)+(1<<14);
        planted++;
      } }
    if(wd.csize>=2){ PObj *o=&po[(*k)++]; o->kind=O_STALL; o->alive=1; o->hp=1; o->x=(tx0<<15)+(3<<16); o->y=(ty0<<15)+(1<<16); }
}
// ---------------------------------------------------------------- creatures, fossils, beetles, ruins
static void spawn_crit(int s, s32 nx, s32 ny, int *k){ int i=*k; if(i>=NPO) return; po[i].kind=O_CRIT; po[i].alive=1; po[i].hp=2+spc[s].size; po[i].var=s; po[i].x=nx&((TW<<16)-1); po[i].y=ny&((TW<<16)-1); cvx[i]=cvy[i]=0; ctim[i]=wr(60); (*k)++; }
// ---------------------------------------------------------------- legendary relics: sixteen of them in the whole universe
static const char *const relic_name[16]={"THE COSMIC SPOON","A STAR IN A JAR","THE LAST SOCK","THE ANT KING'S TOENAIL","THE HUMMING EGG","A MAP OF EVERYWHERE","THE GOLDEN CRUMB","BOLT'S FIRST BOLT",
    "THE INFINITE PEBBLE","A SNEEZE IN A BOTTLE","THE TINY CROWN","THE MOON'S LOST BUTTON","THE SINGING SHELL","A SLICE OF NOTHING","THE WEIRD KEY","THE BUG STAR"};
static const char *const relic_joke[16]={"IT STIRS THE SOUP OF SPACE.","IT IS WARM. IT IS ALSO A STAR.","ITS PARTNER WAS NEVER FOUND.","STILL A LITTLE SMELLY.","IT HUMS IN B FLAT. ALWAYS.","IT IS MOSTLY BLANK. SPACE IS BIG.",
    "IT HAS NEVER BEEN EATEN. THE ONLY ONE.","HE WANTS IT BACK. HE WILL NOT SAY SO.","PUT IT DOWN. IT IS STILL THERE.","DO NOT OPEN. SERIOUSLY.","IT FITS NOBODY. IT IS PERFECT.","THE MOON HAS BEEN COLD SINCE.",
    "IT SINGS YOUR NAME. BADLY.","IT WEIGHS LESS THAN ZERO.","IT OPENS NOTHING. OR EVERYTHING.","THE GAME IS NAMED AFTER IT. PROBABLY."};
static void relic_found(void){
    volatile u16 *pg=VISPG; const char *ln[5]; char a[48], b[48], c[48]; int left=-1;
    for(int tries=0;tries<16;tries++){ int i=rndi(16); if(!((relic_bits>>i)&1)){ left=i; break; } }
    if(left<0) for(int i=0;i<16;i++) if(!((relic_bits>>i)&1)){ left=i; break; }
    int g = 1000 + dlv()*200; gold+=g; fame+=100;
    if(left<0){ g+=1000; gold+=1000; relic_gold+=g; scpy(a,"ANOTHER COPY OF A RELIC YOU OWN."); ln[0]=a; scpy(b,"A COLLECTOR PAYS "); ncat(b,g); scat(b,"G FOR IT."); ln[1]=b; card(pg,"A LEGENDARY RELIC",ln,2); sfx(6); return; }
    relic_bits|=1u<<left; recalc(); st_uniq++; ach_check();
    int n=0; for(u32 r=relic_bits;r;r>>=1) n+=r&1;
    ln[0]=relic_name[left]; ln[1]=relic_joke[left]; scpy(a,"+"); ncat(a,g); scat(a,"G  +100 FAME"); ln[2]=a; ln[3]="FOREVER: +5% GOLD, +2 MAX HEALTH";
    scpy(c,"RELICS: "); ncat(c,n); scat(c,"/16  (THERE ARE ONLY 16 IN THE UNIVERSE)"); ln[4]=c;
    sfx(6); card(pg,"!!! A LEGENDARY RELIC !!!",ln,5); save_game();
}
static int relic_roll(int one_in){                                                     // a very rare find. Weird worlds are far luckier
    if(wd.weird) one_in/=12; if(holding(TL_SCANNER)) one_in/=2; if(WL(MW_METAL)) one_in/=2; if(WL(MW_LUCK)) one_in/=1+WL(MW_LUCK)/4; if(one_in<1) one_in=1;
    if(rndi(one_in)) return 0; relic_found(); return 1;
}
static void planet_life(int *k){
    make_species();
    if(WL(MW_GIANTS)) for(int s=0;s<2;s++){ spc[s].size=2; spc[s].maxpop=spc[s].pop=10+WL(MW_GIANTS)/2; }    // GIANTS: huge, and lots of them
    if(WL(MW_SWARM)) for(int i=0;i<2+WL(MW_SWARM)/2 && *k<NPO-16;i++) place(&po[(*k)++],O_SLUG,6,40);          // SLUG SWARM
    if(WL(MW_JUNGLE)) for(int i=0;i<2+WL(MW_JUNGLE)/2 && *k<NPO-16;i++) place(&po[(*k)++],(i&1)?O_PLANT:O_TREE,4,60);   // JUNGLE
    if(wd.weird && *k<NPO-10){ place(&po[*k],O_SHRINE,10,30); po[*k].hp=1; (*k)++; }                // every weird world hides one relic shrine
    if(WL(MW_METAL)) for(int i=0;i<4+WL(MW_METAL)/3 && *k<NPO-12;i++) place(&po[(*k)++],O_ROCK,6,60);   // METAL GROUND: ore everywhere
    for(int s=0;s<2;s++){ int a=wr(256), d=12+wr(40); s32 hx=(64<<16)+cosx(a)*d*4, hy=(64<<16)+sinx(a)*d*4;    // a herd around a home spot
        for(int i=0;i<spc[s].pop && *k<NPO-10;i++) spawn_crit(s, hx+(wr(9)-4)*(1<<16), hy+(wr(9)-4)*(1<<16), k); }
    for(int i=0;i<wd.fossils && *k<NPO-8;i++) place(&po[(*k)++],O_FOSSIL,8,60);
    for(int i=0;i<wd.beetles && *k<NPO-8;i++){ place(&po[*k],O_BEETLE,16,50); po[*k].hp=4; (*k)++; }
    if(wd.ruins && *k<NPO-8){ place(&po[*k],O_RUIN,18,56); po[*k].hp=1; (*k)++; }
}
static int crit_count(int s){ int n=0; for(int i=0;i<NPO;i++) if(po[i].alive && po[i].kind==O_CRIT && po[i].var==s) n++; return n; }
static void life_tick(int n){                                                         // every frame: creatures move, beetles hunt, herds breed
    if(kr_mode){ static u8 lt_odd; lt_odd^=1; if(!lt_odd) return; n*=2; }                                        // (in a race the land's creatures only stroll: every other frame is plenty)
    for(int i=0;i<NPO;i++){ PObj *o=&po[i]; if(!o->alive) continue;
        if(o->kind==O_CRIT){ Species *p=&spc[o->var]; s32 dx=wrapd(ppx-o->x), dy=wrapd(ppy-o->y); s32 ad=(dx<0?-dx:dx)+(dy<0?-dy:dy);
            if(ctim[i]>n) ctim[i]-=n; else { ctim[i]=40+wr(80); int a=wr(256); int sp = p->body==2 ? 900 : 500;
                cvx[i]=(cosx(a)*sp)>>14; cvy[i]=(sinx(a)*sp)>>14; if(wr(3)==0) cvx[i]=cvy[i]=0; }
            s32 mx=cvx[i]*n, my=cvy[i]*n;
            if(p->temper==0 && ad<(7<<16)){ mx=-(dx>>6)*n; my=-(dy>>6)*n; }          // timid: run from you
            else if(p->temper==2 && WL(MW_ANGRY) && ad<(10<<16)){ mx=(dx>>6)*n*(8+WL(MW_ANGRY))/8; my=(dy>>6)*n*(8+WL(MW_ANGRY))/8; if(ad<0x16000 && !invuln){ hurt(4+dlv()*2+WL(MW_ANGRY)/5); show_msg("OUCH! IT IS FURIOUS"); pknock(dx,dy,40); } }
            else if(p->temper==1 && ad<(9<<16) && ad>(2<<16)){ mx=(dx>>7)*n; my=(dy>>7)*n; }   // curious: come and look
            else if(p->temper==2 && ad<(10<<16)){ mx=(dx>>6)*n; my=(dy>>6)*n; if(ad<0x16000 && !invuln){ hurt((4+dlv()*2)*deadly_mul()); show_msg(deadly()?"IT BIT YOU. HARD. THIS PLANET WANTS YOU DEAD":"OUCH! IT BIT YOU"); pknock(dx,dy,40); } }
            s32 nx=o->x+mx, ny=o->y+my; if(p->body!=2 && (hm_at(nx,ny)<water_lv || in_city_cell(nx>>16,ny>>16))){ ctim[i]=0; continue; }
            o->x=nx&((TW<<16)-1); o->y=ny&((TW<<16)-1); }
        else if(o->kind==O_BEETLE){ s32 dx=wrapd(ppx-o->x), dy=wrapd(ppy-o->y); s32 ad=(dx<0?-dx:dx)+(dy<0?-dy:dy);
            if(ad<(12<<16) && ad>0x8000){ int sg=WL(MW_SHY)?-1:1, ml=8+WL(MW_ANGRY); o->x=(o->x+sg*((dx>>6)*n)*ml/8)&((TW<<16)-1); o->y=(o->y+sg*((dy>>6)*n)*ml/8)&((TW<<16)-1); }
            if(ad<0x14000 && !invuln){ hurt((5+dlv()*2)*deadly_mul()); show_msg("A BEETLE RAMMED YOU"); pknock(dx,dy,48); } }
        else if(o->kind==O_LOCAL){ if(ctim[i]>n) ctim[i]-=n; else { ctim[i]=60+wr(120); int a=wr(256); cvx[i]=(cosx(a)*120)>>14; cvy[i]=(sinx(a)*120)>>14; if(wr(2)) cvx[i]=cvy[i]=0; }
            s32 nx=o->x+cvx[i]*n, ny=o->y+cvy[i]*n; int c=cmap[((ny>>15)&HMASK)*HW+((nx>>15)&HMASK)]; if(c==74||c==75||c==80||c==81){ o->x=nx&((TW<<16)-1); o->y=ny&((TW<<16)-1); } else ctim[i]=0; }
    }
    if(WL(MW_MAGNET)||WL(MW_SHYORE)) for(int i=0;i<NPO;i++){ PObj *o=&po[i]; if(!o->alive || o->kind<O_TREE || o->kind>O_FLOWER) continue;   // MAGNET / SHY ORE
        s32 dx=wrapd(ppx-o->x), dy=wrapd(ppy-o->y); s32 ad=(dx<0?-dx:dx)+(dy<0?-dy:dy); if(ad>(10<<16)) continue;
        int lv = WL(MW_MAGNET) ? WL(MW_MAGNET) : -WL(MW_SHYORE); if(lv>0 && ad<0x18000) continue;
        o->x=(o->x+((dx>>9)*n*lv)/4)&((TW<<16)-1); o->y=(o->y+((dy>>9)*n*lv)/4)&((TW<<16)-1); }
    if(tk_new && frames%900==0){ for(int s=0;s<2;s++){ int c=crit_count(s); if(c>0 && c<spc[s].maxpop){ for(int i=0;i<NPO;i++) if(po[i].alive && po[i].kind==O_CRIT && po[i].var==s){
        for(int j=0;j<NPO;j++) if(!po[j].alive){ int k=j; spawn_crit(s, po[i].x+(1<<16), po[i].y, &k); break; } break; } } } }
}
// ---------------------------------------------------------------- talking: locals, gossip, Bolt's quips
#define NTALK 40
static const char *const talk_ln[NTALK]={"I HAVE SEEN THINGS. MOSTLY MUD.","DO NOT LICK THE ROCKS. I DID.","MY COUSIN IS A SLUG. WE DO NOT TALK.","THE MAYOR IS A MOTH. SHE IS FINE.","YOU ARE NOT FROM HERE. YOUR LEGS ARE WRONG.",
    "I SELL NOTHING. IT IS GOING WELL.","THE WEATHER? IT HAPPENS.","I COUNTED THE STARS. I LOST COUNT AT NINE.","NICE SHIP. DOES IT COME IN BEIGE?","BEETLES ARE JUST ROCKS WITH OPINIONS.",
    "WE HAD A FESTIVAL ONCE. NOBODY CAME.","THE SOUP IS GOOD. DO NOT ASK WHAT IS IN IT.","I AM WAITING FOR A BUS. THERE IS NO BUS.","I ONCE SAW A HILL MOVE. IT WAS A GRAZER.","YOUR DROID LOOKS SAD. GIVE HIM A HAT.",
    "DIG WHERE THE BONES ARE. THEY ARE OLD BONES.","THE RACE IS RIGGED. BY GRAVITY.","I AM A LOCAL. THAT IS MY WHOLE JOB.","THE RUINS HUM AT NIGHT. OR THAT IS ME.","I LOST MY HAT IN THE CRATER. GOOD HAT.",
    "THE ANTHILL'S TUNNELS HUM AT NIGHT.","FUN FACT: I AM NOT FUN.","THE CANTINA HAS CHAIRS. REAL ONES.","MY GRANDMA FLEW A SHIP. INTO A TREE.","NO TAXES HERE. ALSO NO ROADS. OH WAIT.",
    "THE BOUNTY OFFICE PAYS WHEN JOBS ARE DONE.","I DREAMED I WAS A PEBBLE. IT WAS RESTFUL.","SELL YOUR SILK HERE. WE LOVE SILK. WE ARE SPIDERS. KIDDING.","EVERYONE HERE IS FAMOUS FOR SOMETHING.","THE PLAZA IS FOR STANDING. YOU ARE DOING IT RIGHT.",
    "I HAVE NEVER LEFT. THE VIEW IS THE SAME.","THE FLYERS STEAL BUTTONS. GUARD YOUR BUTTONS.","THE TOWER IS TALL SO WE CAN SEE THE OTHER TOWER.","THERE IS A SECRET. I FORGOT IT.","I AM TWELVE. IN BUG YEARS. SO, OLD.",
    "WELCOME! PLEASE DO NOT EAT THE MAYOR.","OUR MOTTO: WE ARE HERE.","SOMETHING ATE A FREIGHTER. GULP.","BOLT? I KNEW A BOLT. HE WAS SHINY.","GO AWAY. KIDDING. STAY. KIDDING. GO."};
// A few ordinary locals notice the changing world. These are deterministic,
// not quest flags: saved progress already tells us what rumors can be known.
static const char *const story_rumor[5][3]={
    {"THE ANTS TOOK MY COUSIN. HE WAS ONLY A LARVA.",
     "THE CAGES WENT TOWARD THE OLD ANTHILL.",
     "THE ANT TUNNELS FROZE LAST WINTER."},
    {"YOU OPENED A CAGE? THAT BUG MADE IT HOME.",
     "WE SAW YOUR SHIP. WE KNEW HELP WAS COMING.",
     "NOT EVERY ANT AGREED WITH THE KING."},
    {"THE KING IS GONE. HIS MACHINES ARE NOT.",
     "RED MARKS IN SPACE? THEY ARE HIS OUTPOSTS.",
     "SOMETIMES THE SKY HUMS AFTER MIDNIGHT."},
    {"BOLT KNOWS HIS PAST. BUT HE IS STILL WORRIED.",
     "THE OLD SHIP'S HEART IS STILL LOCKED AWAY.",
     "THE SKY SOUNDS LIKE IT IS HOLDING ITS BREATH."},
    {"BOLT DOES NOT SOUND SO LOST ANYMORE.",
     "A SHIP ONCE PLANTED THE SEEDS OF OUR WORLD.",
     "SOMEONE IN SPACE IS SINGING US HOME."}
};
static const char *const bolt_quip[12]={"I DID NOT PACK A TOWEL.","MY SENSORS SAY: HILLS. GOOD WORK, SENSORS.","A CITY. TRY NOT TO GET US ARRESTED.","IT IS NIGHT. MY NIGHT MODE IS JUST ME, DARKER.",
    "IT RAINS HERE. I AM TIN. THIS IS A PROBLEM.","SNOW. I HAVE DECIDED I LIKE SNOW.","DUST. IN MY GEARS. LOVELY.","THE LOCALS LOOK NICE. THE LOCALS LOOK AT US.",
    "I SMELL SOUP. I CANNOT SMELL.","GRAVITY FEELS WRONG. OR I AM TIRED.","THE CREATURES HERE HAVE OPINIONS ABOUT US.","HOME WAS LIKE THIS. BEFORE THE FALL. I THINK."};
static void scan_text(char *b){                                                         // SCAN: gravity, temperature, day length (silly on weird worlds)
    int gr=35+wd.grav*35; if(WL(MW_ZEROG)) gr=0; if(WL(MW_GIANTS)) gr*=2; if(WL(MW_SPIKES)) gr+=100+WL(MW_SPIKES)*10;
    int tc = wd.sand ? 38 : wd.snow ? -12 : 18; if(wd.hour==2) tc-=14; else if(wd.hour==1) tc-=5; if(wd.weather==2) tc-=20;
    tc += WL(MW_HEAT)*40 - WL(MW_FROST)*12 + (int)(wd.tseed%11) - 5; if(WL(MW_VOID)) tc=-270;
    int day = 6+(int)((wd.tseed>>8)%70);
    scpy(b,"SCAN: ");
    if(WL(MW_GLITCH)) scat(b,"GRAVITY NAN  TEMP ERR  DAY ???");
    else { scat(b,"GRAVITY "); ncat(b,gr/100); scat(b,"."); if(gr%100<10) scat(b,"0"); ncat(b,gr%100); scat(b,"G  TEMP "); ncat(b,tc); scat(b,"C  DAY ");
        if(WL(MW_TINY)){ ncat(b,60-WL(MW_TINY)*2); scat(b," MIN"); } else { ncat(b,day); scat(b,"H"); } }
}
static void give_marks(char *out){                                                      // a weird world may change you: for a while, or (rarely) forever
    out[0]=0; int given=0;
    for(int k=0;k<wd.ntr && given<2;k++){ if(rndi(2)) continue; int lv=wd.tr[k]/NMW+1;
        int good = rndi(100)<70; int mk = good ? rndi(MK_GOOD) : MK_GOOD+rndi(NMK-MK_GOOD);
        int perm = rndi(100) < 6+lv && (good || rndi(3)==0);
        if(perm){ if((mark_perm>>mk)&1) continue; mark_perm|=1u<<mk; } else mark_t[mk]=60+lv*15;
        if(out[0]) scat(out,". "); scat(out, perm?"FOREVER ":""); scat(out,mk_name[mk]); if(!perm){ scat(out," "); ncat(out,(60+lv*15)/60); scat(out,"M"); } given++; }
    if(rndi(100) < 30){                                                                 // ...or reshape you
        int lv=wd.tr[0]/NMW+1; int nf = rndi(100)<60 ? FORM_CREATURE : FORM_HUMAN;
        form=nf; forms_open|=1<<nf; form_t = rndi(100) < 6+lv/2 ? 0 : 180+lv*12; form_body=spc[0].body; form_col=spc[0].col;
        if(out[0]) scat(out,". "); scat(out,"YOU ARE NOW A "); scat(out, nf==FORM_HUMAN ? "HUMANOID" : body_name[form_body]); if(!form_t) scat(out," FOREVER");
        if(nf==FORM_HUMAN && !tools_owned){ tools_owned|=1u<<TL_PICK; tool_held=TL_PICK; }      // you wake up holding a pickaxe
        form_palette(); if(nf==FORM_HUMAN) hum_req=1; given=1; }
    if(given){ recalc(); save_game(); }
}
static const char *const hell_tag[6][3]={{"SEAS OF LIQUID ROCK","A VOLCANO THAT HOLDS A GRUDGE","SUNSETS THAT NEVER END"},{"THE SMELL. OH, THE SMELL.","POOLS THAT EAT BOOTS","YELLOW. SO MUCH YELLOW."},
        {"GLASS THAT BITES BACK","A SKY WITH NO STARS","NEON CRACKS IN THE DARK"},{"A VERY LARGE RIBCAGE","A MOON THAT IS A SKULL","DUST THAT USED TO BE SOMEONE"},{"TIDES THAT ARE NOT WATER","A RED MOON, ALL NIGHT","ISLANDS THAT BREATHE"},{"COLD THAT IS NOT KIND","LIGHTS DANCING OVER THE DEAD","A LAKE YOU CAN WALK ON. ONCE."}};
static void planet_card(volatile u16 *pg){                                              // on arrival: name, what it is known for, its DNA, a scan, Bolt's two cents
    char l1[48], l2[48], l3[48], sc[48]; const char *ln[8];
    txt_copy(l1,sizeof l1,"KNOWN FOR: "); txt_append(l1,sizeof l1, hellw() ? hell_tag[wd.cls-PC_INFERNO][wd.tagline%3] : tagline[wd.tagline]);
    txt_copy(l2,sizeof l2,style_name[wd.style]); txt_append(l2,sizeof l2,". "); txt_append(l2,sizeof l2,hour_name[wd.hour]); txt_append(l2,sizeof l2,". "); txt_append(l2,sizeof l2,weather_name[wd.weather]); txt_append(l2,sizeof l2,".");
    if(wd.city) txt_append(l2,sizeof l2, wd.csize>=2 ? " A CITY." : " A TOWN.");
    txt_copy(l3,sizeof l3,"LIFE: "); txt_number(l3,sizeof l3,spc[0].pop); txt_append(l3,sizeof l3," "); txt_append(l3,sizeof l3,spc[0].name); txt_append(l3,sizeof l3,"S, "); txt_number(l3,sizeof l3,spc[1].pop); txt_append(l3,sizeof l3," "); txt_append(l3,sizeof l3,spc[1].name); txt_append(l3,sizeof l3,"S");
    scan_text(sc);
    int q = wd.weather==1 ? 4 : wd.weather==2 ? 5 : wd.weather==3 ? 6 : wd.hour==2 ? 3 : wd.city ? 2 : wd.grav!=1 ? 9 : (wd.tseed%3)==0 ? 0 : (wd.tseed%3)==1 ? 1 : 10;
    if(!endless && zone==0) q=11;
    if(wd.weird){
        EW static char ta[56], tb[56], mk[56], q2[48], tl[32]; char nb[28]; ta[0]=tb[0]=0;
        for(int k=0;k<wd.ntr;k++){ trait_name(wd.tr[k],nb); char *d = k<2 ? ta : tb; if(d[0]) scat(d," + "); scat(d,nb); }
        weird_seen++; give_marks(mk);
        txt_copy(tl,sizeof tl,"??? "); txt_append(tl,sizeof tl,world_name()); txt_append(tl,sizeof tl," ???");
        txt_copy(q2,sizeof q2,"BOLT: "); txt_append(q2,sizeof q2,mw_quip[wd.tr[0]%NMW]);
        EW static char cm2[56]; txt_copy(cm2,sizeof cm2,pc_name[wd.cls]); if(hellw()){ txt_append(cm2,sizeof cm2," T"); txt_number(cm2,sizeof cm2,hell_tier()); } txt_append(cm2,sizeof cm2,". "); txt_append(cm2,sizeof cm2,mood_name[wd.mood]);
        int n=0; ln[n++]=ta; if(tb[0]) ln[n++]=tb; ln[n++]=cm2; ln[n++]=sc;
        EW static char mk2[60]; if(mk[0]){ scpy(mk2,"IT CHANGED YOU: "); scat(mk2,mk); mk2[52]=0; ln[n++]=mk2; }
        ln[n++]="A RELIC SHRINE IS HIDDEN HERE. FIND IT!"; ln[n++]=q2;
        sfx(6); card(pg,tl,ln,n); return; }
    EW static char cm[56]; scpy(cm,pc_name[wd.cls]); if(hellw()){ scat(cm," T"); ncat(cm,hell_tier()); } scat(cm,". "); scat(cm,mood_name[wd.mood]);
    static const char *const pq[NPC]={0,"BOLT: MOUNTAINS. I DO NOT HAVE KNEES.","BOLT: SO FLAT. SO NICE. I COULD ROLL FOREVER.","BOLT: WATER EVERYWHERE. I RUST. HURRY.","BOLT: SAND IN MY GEARS. AGAIN.",
        "BOLT: BRR. MY BOLTS ARE CLICKING.","BOLT: THE PLANTS ARE TALLER THAN THE SHIP.","BOLT: THIS IS A DEATH PLANET. I WOULD LIKE TO LEAVE.","BOLT: A WHOLE PLANET OF CITY. WHERE DO THEY PARK?","BOLT: IT IS SO NICE HERE. I AM SUSPICIOUS.",
        "BOLT: THE SEA IS LAVA. I AM NOT A BOAT.","BOLT: THE AIR TASTES LIKE EGGS. I HAVE NO MOUTH.","BOLT: THE GROUND IS GLASS. I LOOKED DOWN. DO NOT.","BOLT: THE HILLS ARE RIBS. WHOSE RIBS?","BOLT: THE SEA IS RED. LET US NOT ASK WHY.","BOLT: COLD ENOUGH TO HURT. EVEN HELL GAVE UP."};

    static const char *const bolt_alt[12]={"BOLT: I PACKED A SPARE TOWEL. IT IS ME.","BOLT: HILLS. I HAVE LOOKED. THEY ARE HILLS.","BOLT: CITY. KEEP YOUR HANDS WHERE THEY ARE.","BOLT: DARK OUT. I WILL BE THE NIGHT LIGHT.",
        "BOLT: RAIN. I AM RUSTING WITH PURPOSE.","BOLT: SNOW. I AM A TIN SNOWMAN NOW.","BOLT: SAND AGAIN. I AM A BEACH NOW.","BOLT: THE LOCALS ARE STARING. WAVE. NICELY.",
        "BOLT: I SMELL NOTHING. IT SMELLS LIKE SOUP.","BOLT: MY WHEELS FEEL HEAVY. OR LIGHT. OR MINE.","BOLT: THE WILDLIFE HAS PLANS FOR US.","BOLT: THIS FEELS LIKE HOME. I WILL NOT SAY WHY."};
    static const char *const bolt_mood[2][3]={{"BOLT: THEY LOVE US. I AM ALARMED.","BOLT: A WARM WELCOME. CHECK YOUR POCKETS.","BOLT: SO MANY SMILES. SO FEW KNIVES."},
        {"BOLT: THEY HATE US. I UNDERSTAND THEM.","BOLT: NOBODY HERE LIKES TIN. OR YOU.","BOLT: LET US BE QUICK. AND QUIET."}};
    const char *bq = bolt_quip[q];
    if(wd.mood==MOOD_LOVE) bq = (wd.tseed%3)==0 ? bolt_mood[0][(wd.tseed>>3)%3] : (wd.tseed&4) ? bolt_alt[q] : bq;     // a place that loves or hates you gets a remark of its own
    else if(wd.mood==MOOD_HATE) bq = (wd.tseed%3)==0 ? bolt_mood[1][(wd.tseed>>3)%3] : (wd.tseed&4) ? bolt_alt[q] : bq;
    else if(wd.tseed&4) bq = bolt_alt[q];
    ln[0]=cm; ln[1]=l1; ln[2]=l2; ln[3]=sc; ln[4]=l3; ln[5]= (endless && wd.cls) ? pq[wd.cls] : bq;
    int nl=6; EW static char ht[56]; if(hellw()){ scpy(ht,"HELL TIER "); ncat(ht,hell_tier()); scat(ht,": BITES X"); ncat(ht,deadly_mul()); scat(ht,", GOLD +"); ncat(ht,hell_tier()*15); scat(ht,"%"); ln[nl++]=ht; }
    card(pg,world_name(),ln,nl);
}
// gift limits: a local hands out at most GIFT_MAX gifts, then goes quiet for 30 minutes of play time (not saved: a restart clears it)
#define GIFT_MAX 3
#define GIFT_COOL (60*60*30)
EW static u8 gift_n[NPO]; EW static s32 gift_until[NPO]; static u32 gift_world=0;   // in EWRAM: IWRAM is nearly full
// The low bit of a local's variation is its look; the high bit records
// whether this NPC has counted for the CURRENT census job.
#define LOCAL_VISITED 0x80u
static int local_line_index(const PObj *o){
    // Unsigned before the modulo: high world seeds used to produce negative
    // signed indices and read outside the 40-line dialogue table.
    u32 k=(u32)((o->x>>16)*7+(o->y>>16)*13)+wd.tseed;
    return (int)(k%NTALK);
}
static int local_job_visit(PObj *o){
    if(pq_type!=5 || pq_done || (o->var&LOCAL_VISITED)) return 0;
    o->var|=LOCAL_VISITED; pq_have++; return 1;
}
static void local_job_reset(void){
    for(int i=0;i<NPO;i++) if(po[i].alive && po[i].kind==O_LOCAL)
        po[i].var&=(u8)~LOCAL_VISITED;
}
static void local_talk(PObj *o){
    volatile u16 *pg=VISPG; const char *ln[2]; char g[40];
    int gi=(int)(o-po), cooling=0;
    { u32 wk=hmix(wd.tseed^body_salt())|1; if(wk!=gift_world){ gift_world=wk; for(int i=0;i<NPO;i++){ gift_n[i]=0; gift_until[i]=0; } } }   // a different world: a fresh set of locals
    if(gift_n[gi]>=GIFT_MAX){ if((s32)(vbl_count-gift_until[gi])>=0) gift_n[gi]=0; else cooling=1; }   // the 30 minutes are up: they are happy to give again
    static const char *const love_ln[12]={"YOU CAME! WE BAKED YOU A PIE!","EVERYONE, LOOK! IT IS THE BUG!","CAN I HAVE YOUR AUTOGRAPH? ON MY SHELL?","WE NAMED A HILL AFTER YOU.",
        "STAY FOREVER. WE HAVE SOUP.","YOU ARE THE BEST THING THAT EVER LANDED.","MY KIDS HAVE YOUR POSTER.","TAKE THIS. TAKE EVERYTHING.","WE LOVE YOUR LITTLE LEGS.","A HERO! A REAL ONE! HI!",
        "THE MAYOR WANTS TO HUG YOU. SHE IS A MOTH.","WE SING SONGS ABOUT YOU. BAD ONES. WITH LOVE."};
    static const char *const hate_ln[12]={"GO AWAY.","WE DO NOT LIKE BUGS. OR YOU.","YOUR SHIP IS UGLY.","THE LAST BUG HERE NEVER LEFT. JUST SAYING.","NO.",
        "PRICES DOUBLE WHEN YOU LOOK AT THEM.","DO NOT TOUCH ANYTHING.","I AM CALLING THE MAYOR. SHE BITES.","YOU SMELL LIKE SPACE.","LEAVE. NOW. PLEASE. NO, NOT PLEASE. LEAVE.",
        "WE HAD A NICE DAY UNTIL YOU CAME.","EVERYTHING HERE BITES. ME TOO."};
    int li=local_line_index(o); ln[0] = wd.mood==MOOD_LOVE ? love_ln[li%12] : wd.mood==MOOD_HATE ? hate_ln[li%12] : talk_ln[li];
    if(wd.mood!=MOOD_LOVE && wd.mood!=MOOD_HATE && li%5==0){
        int stage=dawn_free?4:data_cores>=8?3:ant_king?2:bugs_freed>0?1:0;
        ln[0]=story_rumor[stage][(li/5)%3];
    }
    if(wd.mood==MOOD_HATE || cooling) o->hp=0; else if(wd.mood==MOOD_LOVE && rndi(3)==0) o->hp=1;
    if(o->hp){ o->hp=0; if(++gift_n[gi]>=GIFT_MAX) gift_until[gi]=vbl_count+GIFT_COOL; int r=wr(4);
        if(r==0){ gold+=5+dlv()*3; txt_copy(g,sizeof g,"HERE, TAKE "); txt_number(g,sizeof g,5+dlv()*3); txt_append(g,sizeof g,"G. FOR THE LEGS."); }
        else if(r==1){ Gear gg={IT_CRUMB,0,0,0,0,0};
            if(add_or_credit(gg,5+dlv()*3)) txt_copy(g,sizeof g,"HAVE A CRUMB. I HAVE TOO MANY.");
            else { txt_copy(g,sizeof g,"BAG FULL! TAKE "); txt_number(g,sizeof g,5+dlv()*3); txt_append(g,sizeof g,"G INSTEAD."); } }
        else if(r==2){ Gear gg={IT_BERRY,(u8)rndi(8),0,0,0,0};
            if(add_or_credit(gg,5+dlv()*3)) txt_copy(g,sizeof g,"A BERRY. DO NOT ASK WHERE IT GREW.");
            else { txt_copy(g,sizeof g,"BAG FULL! TAKE "); txt_number(g,sizeof g,5+dlv()*3); txt_append(g,sizeof g,"G INSTEAD."); } }
        else if(form==FORM_HUMAN && (tools_owned|0xFF)!=tools_owned && rndi(2)){ int tl; do tl=rndi(NTOOL); while((tools_owned>>tl)&1); tools_owned|=1u<<tl; txt_copy(g,sizeof g,"HANDS! A GIFT: "); txt_append(g,sizeof g,tool_name[tl]); }
        else { fame+=3; txt_copy(g,sizeof g,"EVERYONE WILL HEAR YOU WERE KIND. +FAME"); }
        ln[1]=g; card(pg,"A LOCAL",ln,2); sfx(7); }
    else if(cooling){ static const char *const t1[10]={"MY POCKETS ARE EMPTY. LOOK. EMPTY.","I GAVE YOU THE GOOD STUFF ALREADY.","YOU ARE VERY NICE. I AM VERY OUT OF THINGS.","I WOULD GIVE YOU MY SHELL BUT I NEED IT.","WE ARE PRETTY EVEN NOW, YOU AND ME.","I SPENT IT ALL ON SOUP. SORRY.","DID I NOT JUST SEE YOU? I DID.","MY KIDS ATE THE REST. THEY ARE LIKE THAT.","I AM A LOCAL, NOT A BANK.","I HAVE NOTHING LEFT BUT KIND WORDS."};
        static const char *const t2[10]={"MAYBE TRY ME AGAIN AFTER A NAP.","COME BY LATER. I MIGHT FIND SOMETHING.","THE GARDEN HAS MORE. GO LOOK.","ASK ME ANOTHER DAY. I WILL BE HERE.","GO SEE THE REST OF THE TOWN.","COME BACK WHEN I HAVE BAKED AGAIN.","I WILL HAVE MORE WHEN THE SUN MOVES.","GO ON. EXPLORE. I WILL KEEP YOUR SPOT.","TALK ANYTIME. JUST NO MORE GIFTS.","THE MAYOR MAY HAVE SOMETHING. SHE IS A MOTH."};
        ln[0]=t1[rndi(10)]; ln[1]=t2[rndi(10)]; card(pg,"A LOCAL",ln,2); }
    else { char w[40]; txt_copy(w,sizeof w,"KNOWN FOR: "); txt_append(w,sizeof w,tagline[wd.tagline]); ln[1]=w; card(pg,"A LOCAL",ln,2); }
    // A census is about DIFFERENT residents, not repeatedly asking one.
    // A resident still counts when their gift cooldown is active.
    local_job_visit(o);
}
// ---------------------------------------------------------------- the bounty office: a job per planet
static void job_text(char *b){
    static const char *const jt[13]={"","SQUASH ","BEAT ","DIG UP ","WIN THE RACE","TALK TO ","HUNT ","MINE ","KART GRAND PRIX","SEARCH ","BRING ","RESCUE ","RECOVER "};
    scpy(b,jt[pq_type]); if(pq_type!=4 && pq_type!=8){ ncat(b,pq_need); scat(b," "); }
    switch(pq_type){ case 1: scat(b,"SLUGS"); break; case 2: scat(b,"BEETLES"); break; case 3: scat(b,"FOSSILS"); break; case 5: scat(b,"DIFFERENT LOCALS"); break; case 9: scat(b,"PLANTS"); break; case 6: scat(b,spc[0].name); scat(b,"S"); break; case 7: scat(b,"ORE NODES"); break; case 10: scat(b,ore_def[pq_ore].name); break; case 11: scat(b,"CAGED BUGS"); break; case 12: scat(b,"RELICS FROM SHRINES"); break; }
}
static void job_finish(void){
    if(!pq_type || pq_done) return;
    pq_done=1; gold+=pq_gold; fame+=8; gain_xp(10+dlv()*3); st_uniq++; ach_check();
    { char b[40]; txt_copy(b,sizeof b,"JOB DONE! THE OFFICE WIRED "); txt_number(b,sizeof b,pq_gold); txt_append(b,sizeof b,"G. BEEP."); show_msg(b); sfx(6); save_game(); }
}
static void job_tick(void){
    /* The inventory count is only progress, not proof of delivery.
       An unrelated talk, race or pickup must never pay an ore delivery. */
    if(!pq_type || pq_done || pq_type==10) return;
    /* Only progress recorded AFTER acceptance counts, including race wins. */
    if(pq_have>=pq_need) job_finish();
}
static int job_deliver(void){
    if(pq_type!=10 || pq_done || pq_need<=0 || pq_ore>=NORE) return 0;
    pq_have=ore_n[pq_ore];
    if(pq_have<pq_need || !ore_take(pq_ore,pq_need)) return 0;
    pq_have=pq_need; job_finish(); return 1;
}
static void job_event_credit(int type){
    if(pq_type==type && !pq_done && pq_have<pq_need){ pq_have++; job_tick(); }
}
/* Build the menu from the actual remaining resources on the planet.
   The counters are temporary menu state; no extra object or save slots. */
EW static u8 pb_count[13],pb_choices[12],pb_ore;
static void local_offer_count(u8 *count,int kind,int var,int mineable){
    switch(kind){
    case O_SLUG:count[1]++;break;
    case O_BEETLE:count[2]++;break;
    case O_FOSSIL:count[3]++;break;
    case O_RACE:count[4]=count[8]=1;break;
    case O_LOCAL:count[5]++;break;
    case O_CRIT:if(var==0)count[6]++;break;
    case O_TREE:case O_ROCK:case O_WEB:case O_FLOWER:if(mineable)count[7]++;break;
    case O_PLANT:count[9]++;break;
    case O_CAGE:count[11]++;break;
    case O_SHRINE:count[12]++;break;
    }
}
static int local_offer_need(int type,int available,int extra){
    static const u8 need[13]={0,3,1,1,1,3,2,3,1,4,3,2,1};
    if(type<1||type>12||available<1)return 0;
    int n=need[type]+((type==1||type==5||type==7||type==9)?extra:0);
    return n>available?available:n;
}
static int local_offer_prepare(void){
    memset(pb_count,0,sizeof pb_count);
    int ore_available[NORE], tool=ore_tool_eff(), n=0;
    for(int o=0;o<NORE;o++)ore_available[o]=ore_n[o];
    for(int i=0;i<NPO;i++){
        PObj *o=&po[i];if(!o->alive)continue;
        int ore=o->kind==O_ROCK?ore_of(o->x,o->y):-1;
        int ok=ore<0||ore_need_tool(ore)<=tool;
        local_offer_count(pb_count,o->kind,o->var,ok);
        if(ore>=4&&ore<NORE&&ok)ore_available[ore]++;
    }
    pb_ore=4;
    for(int o=4;o<NORE;o++)if(ore_available[o]>0&&ore_available[o]>=ore_available[pb_ore])pb_ore=(u8)o;
    pb_count[10]=(u8)(ore_available[pb_ore]>9?9:ore_available[pb_ore]);
    for(int t=1;t<=12;t++)if(pb_count[t])pb_choices[n++]=(u8)t;
    return n;
}
static void local_offer_row(int row,char *b,int *c){
    static const char *const name[13]={"","SLUG HUNT","BEETLE HUNT","FOSSIL SEARCH","FOOT RACE","TOWN CENSUS","WILDLIFE HUNT","RESOURCE SURVEY","KART RACE","FORAGE","ORE DELIVERY","RESCUE MISSION","RELIC RECOVERY"};
    int type=pb_choices[row];scpy(b,name[type]);
    if(type==10){scat(b,": ");scat(b,ore_def[pb_ore].name);}
    else if(type!=4&&type!=8){scat(b,"  AVAILABLE ");ncat(b,pb_count[type]);}
    *c=C_WHITE;
}
static void bounty_office(volatile u16 *pg){
    const char *ln[4]; char j[48], p[40];
    if(job_deliver()) return; // return to the surface to show the actual payment
    if(pq_type && !pq_done){ job_text(j); scpy(p,"SO FAR: "); if(pq_type==4||pq_type==8) scat(p, pq_have>=pq_need?"WON":"NOT YET"); else { ncat(p,pq_have); scat(p,"/"); ncat(p,pq_need); }
        ln[0]="YOUR JOB IS STILL OPEN:"; ln[1]=j; ln[2]=p; card(pg,"BOUNTY OFFICE",ln,3);
        if(confirm(pg,"ABANDON THIS LOCAL JOB?","NO REWARD FOR UNFINISHED WORK")){pq_type=0;pq_done=0;}return; }
    // Choose a viable activity instead of accepting a random or impossible job.
    int n=local_offer_prepare(),sel=0;
    if(!n){ln[0]="NO WORK AVAILABLE ON THIS WORLD.";ln[1]="TRY ANOTHER PLANET OR RETURN LATER.";card(pg,"BOUNTY OFFICE",ln,2);return;}
    list_desc=0;
    if(list_pick(pg,"CHOOSE LOCAL WORK",n,local_offer_row,&sel,"A: TAKE JOB  B: BACK")<0)return;
    pq_type=pb_choices[sel];pq_need=local_offer_need(pq_type,pb_count[pq_type],wr(3));
    pq_have=0; if(pq_type==5) local_job_reset();
    if(pq_type==10){pq_ore=pb_ore;pq_need=pb_count[10]<3?pb_count[10]:3;}
    pq_done=0; arrow_ship=7; // select the active-job guide; SELECT + L/R still cycles freely
    pq_gold=20+dlv()*8+pq_need*6+(pq_type==4?30:pq_type==8?70:0);
    if(pq_type==10)pq_gold=20+dlv()*4+pq_need*ore_def[pq_ore].price*2;
    else if(pq_type==11)pq_gold+=25*pq_need;
    else if(pq_type==12)pq_gold+=40*pq_need;
    job_text(j); scpy(p,"PAYS "); ncat(p,pq_gold); scat(p,"G AND FAME. WE WIRE IT. BEEP.");
    ln[0]="THE CLERK SLIDES YOU A NOTE:"; ln[1]=j; ln[2]=p; ln[3]= pq_type==10 ? "BRING THE ORE BACK HERE TO GET PAID." : pq_type==8 ? "AT THE RACE POST, WIN A KART RACE." : pq_type==4 ? "AT THE RACE POST, PICK FOOT RACE." : "FOLLOW THE JOB ARROW. PAYMENT IS AUTOMATIC."; card(pg,"BOUNTY OFFICE",ln,4); sfx(2);
}
// ---------------------------------------------------------------- the market and the cantina
static int mk_sell[8], mk_n; static int mk_buy[3];
static int local_price(int g){ int p=good_price(g); if(city_r) p=p*(85+(wd.csize>3?3:wd.csize)*5)/100; if(wd.mood==MOOD_LOVE) p=p*115/100; if(wd.mood==MOOD_HATE) p=p*75/100; return p<1?1:p; }   // they pay you more if they love you
static int mk_tool[NTOOL], mk_nt;
static void market_row(int i, char *b, int *c){
    if(i>=mk_n+3){ int tl=mk_tool[i-mk_n-3]; scpy(b,"TOOL: "); scat(b,tool_name[tl]); scat(b,"  "); ncat(b,tool_cost[tl]+dlv()*10); scat(b,"G"); *c = gold>=tool_cost[tl]+dlv()*10 ? C_CYAN : C_DGREY; return; }
    if(i<mk_n){ int g=mk_sell[i]; scpy(b,"SELL ALL "); scat(b,goods[g]); scat(b," ("); ncat(b,cargo[g]); scat(b,")  "); ncat(b,local_price(g)*cargo[g]); scat(b,"G"); *c=C_GREEN; }
    else { int g=mk_buy[i-mk_n]; scpy(b,"BUY 1 "); scat(b,goods[g]); scat(b,"  "); ncat(b,local_price(g)*120/100); scat(b,"G"); *c = gold>=local_price(g)*120/100 ? C_GREY : C_DGREY; }
}
static void market_(volatile u16 *pg);
static void market(volatile u16 *pg){ int sh=shd_begin(); market_(sh?VISPG:pg); shd_end(sh); }
static void market_(volatile u16 *pg){
    int sel=0, r; list_desc=0;
    while(1){
        mk_n=0; for(int g=0;g<8;g++) if(cargo[g]) mk_sell[mk_n++]=g;
        int e=sys[cur_sys].eco; mk_buy[0]=e==0?0:e==1?4:e==2?5:1; mk_buy[1]=e==0?1:e==1?3:e==2?6:2; mk_buy[2]=7;
        mk_nt=0; if(form==FORM_HUMAN) for(int k=0;k<NTOOL;k++) if(!((tools_owned>>k)&1) && ((wd.tseed>>k)&1 || k<2)) mk_tool[mk_nt++]=k;   // humanoids can buy tools
        if((r=list_pick(pg,"THE MARKET",mk_n+3+mk_nt,market_row,&sel,"A: TRADE  B: LEAVE"))<0) break;
        if(r>=mk_n+3){ int tl=mk_tool[r-mk_n-3], c=tool_cost[tl]+dlv()*10; if(gold<c) say("NOT ENOUGH GOLD"); else { gold-=c; tools_owned|=1u<<tl; tool_held=tl; recalc(); char b[40]; scpy(b,"NOW HOLDING: "); scat(b,tool_name[tl]); say(b); sfx(6); } sel=0; continue; }
        if(r<mk_n){ int g=mk_sell[r]; int got=local_price(g)*cargo[g]; gold+=got; cargo[g]=0; char b[40]; scpy(b,"SOLD. +"); ncat(b,got); scat(b,"G"); say(b); sfx(7); if(sel>=mk_n+2) sel=0; }
        else { int g=mk_buy[r-mk_n]; int cost=local_price(g)*120/100; if(gold<cost) say("NOT ENOUGH GOLD"); else if(cargo_n()>=cargo_cap+ship_hold_bonus()) say("YOUR HOLD IS FULL");
            else { gold-=cost; cargo[g]++; say("BOUGHT. SELL IT WHERE IT IS RARE"); sfx(7); } }
    }
}
#define NGOS 32
static const char *const gossip[NGOS]={"THE BEETLES HATE SIDESTEPS. JUST SAYING.","A PIRATE DOCKED LAST WEEK. HE TIPPED WELL.","THE RUINS OPEN FOR A RIDDLE. MOST GET IT WRONG.","RELICS SELL BEST AT TECH STATIONS.",
    "THE OFFICE PAYS AS SOON AS YOUR JOB IS DONE.","CURIOUS CREATURES WALK UP TO YOU. TIMID ONES RUN.","HOSTILE ONES BITE. BITE THEM BACK.","THE OLD OUTPOSTS HUM A FORGOTTEN TUNE.",
    "THE RACE PAR IS BEATABLE. BARELY.","MACHINES HUM DEEP UNDER THE HILLS.","THE BARTENDER IS A BEETLE. ARM WRESTLE HIM.","SELL SILK TO FARMERS. SELL FOOD TO MINERS.",
    "THE NEXT CLUSTER IS A JUMP AWAY, ONCE THE KING FALLS.","SOMEONE SAW A SHIP IN THE SKY. IT WAS YOURS.","THERE IS SOUP. THERE IS ALWAYS SOUP.","A GOOD ROUND BUYS YOU FAME. FAME BUYS PERKS.",
    "LOCALS GIVE GIFTS WHEN THEY LIKE YOU. NOT TOO MANY.","IF THE LOCALS HATE YOU, THEY HIDE THEIR GOODS.","THE KART CLUB PAYS FOR WINS, NOT FOR EFFORT.","A SCANNER FINDS THE RICH VEINS. THEY BLINK.",
    "WEIRD WORLDS CAN CHANGE YOU. SOMETIMES FOR GOOD.","THE SHRINE IN A WEIRD WORLD HIDES A RELIC.","FOSSILS TAKE A FEW DIGS. KEEP SWINGING.","PRICES SWING FROM TOWN TO TOWN. BUY LOW.",
    "DO NOT SELL THE LAST BERRY. YOU WILL WANT IT.","THE DROID KNOWS WHAT TO DO NEXT. ASK HIM.","THE KING BUILT HIS WALLS FROM OLD METAL.","THE ANT QUEEN KEPT A MAP. SO THEY SAY.",
    "FULL HOLD? THE YARD CAN EXPAND YOUR SHIP.","THE SCAN SHOWS GRAVITY AND HEAT. READ IT.","FAME GIVES PERKS. START: FEATS AND EXTRAS.","A WARM CANTINA IS A FINE PLACE TO BE. STAY A WHILE."};
EW static u32 gossip_seen;                                                                // the rumours you have already heard (not saved); when you have heard them all, they start again
static const char *gossip_dir(s32 dx, s32 dy){                                           // which way from here: north is up the map (+y), east is +x
    s32 ax=dx<0?-dx:dx, ay=dy<0?-dy:dy; int n = ay*5 >= ax*2, e = ax*5 >= ay*2;           // a diagonal when both axes pull
    if(n&&e) return dy>0 ? (dx>0?"NORTHEAST":"NORTHWEST") : (dx>0?"SOUTHEAST":"SOUTHWEST");
    if(n) return dy>0 ? "NORTH" : "SOUTH";
    return dx>0 ? "EAST" : "WEST";
}
static int gossip_tip(char *b){                                                          // a true tip: the nearest thing of a kind that is worth finding, how far and which way
    static const u8 kk[6]={O_RUIN,O_FOSSIL,O_SHRINE,O_OFFICE,O_RACE,O_MARKET};
    static const char *const nm[6]={"RUINS","FOSSILS","A RELIC SHRINE","THE BOUNTY OFFICE","THE RACE POST","THE MARKET"};
    int st=wr(6);
    for(int t=0;t<6;t++){ int k=(st+t)%6, bi=-1; s32 bd=0x7fffffff;
        for(int i=0;i<NPO;i++){ PObj *o=&po[i]; if(!o->alive || o->kind!=kk[k]) continue; if(k==0 && !o->hp) continue;       // a ruin that went quiet is not worth a tip
            s32 dx=wrapd(o->x-ppx), dy=wrapd(o->y-ppy), d=(dx<0?-dx:dx)+(dy<0?-dy:dy); if(d<bd){ bd=d; bi=i; } }
        if(bi<0 || (bd>>16)<5) continue;                                                  // none here, or it is right next to you
        scpy(b,nm[k]); scat(b,": "); ncat(b,(int)(bd>>16)); scat(b," STEPS "); scat(b,gossip_dir(wrapd(po[bi].x-ppx),wrapd(po[bi].y-ppy))); return 1; }
    return 0;
}
static int gossip_need(char *b){                                                         // what you could use right now (the rumour that happens to be useful)
    if(hearts*2<maxh){ scpy(b,"YOU LOOK HURT. THE SHIP CAN HEAL YOU."); return 1; }
    if(food<30){ scpy(b,"YOU LOOK HUNGRY. THE SOUP IS 8G."); return 1; }
    if(cargo_n()>=cargo_cap+ship_hold_bonus()){ scpy(b,"YOUR HOLD IS FULL. THE MARKET BUYS."); return 1; }
    // Never spoil the DAWN before its memories, or point to a hive already
    // defeated. Use the same chapter gate as Bolt's actual ship dialogue.
    switch(bolt_next_step()){
    case 0: scpy(b,"CAGED BUGS WAIT BELOW. FOLLOW THE DOOR."); return 1;
    case 1: scpy(b,"FREE WORLD? AUTOPILOT TO THE NEXT STAR."); return 1;
    case 2: scpy(b,"THE ANTHILL HOLDS THE LAST PRISONERS."); return 1;
    case 3: scpy(b,"THE KING'S MACHINE STILL FLIES. LAUNCH."); return 1;
    case 4:
        txt_copy(b,40,"HIVE ");
        txt_number(b,40,hive_done+1);
        txt_append(b,40," OF 5. FIND THE RED STAR.");
        return 1;
    case 5:
        txt_copy(b,40,"BOLT'S MEMORIES: ");
        txt_number(b,40,data_cores);
        txt_append(b,40,"/8. RED HATCHES.");
        return 1;
    case 6: scpy(b,"HIVES DOWN. BOLT KNOWS THE WORD."); return 1;
    case 7: scpy(b,"THE DAWN IS FREE. MORE BUGS NEED HELP."); return 1;
    }
    return 0;
}
static void gossip_talk(volatile u16 *pg){
    const char *ln[3]; EW static char tip[40], need[40]; int n=0;
    if(gossip_seen==0xFFFFFFFFu) gossip_seen=0;
    int un=0; for(int i=0;i<NGOS;i++) if(!((gossip_seen>>i)&1)) un++;
    int pick=wr(un), k=0; for(int i=0;i<NGOS;i++) if(!((gossip_seen>>i)&1)){ if(pick--==0){ k=i; break; } }
    gossip_seen|=1u<<k; ln[n++]=gossip[k];
    if(gossip_need(need)) ln[n++]=need;                                                   // something you could use right now
    if(wr(100)<70 && gossip_tip(tip)){ ln[n++]=tip; }                                       // and, most times, where to find something
    if(n==1) ln[n++]="THAT IS ALL I HEARD. SOUP?";
    card(pg,"THE GOSSIP",ln,n);
}
static void cant_row(int i, char *b, int *c){ static const char *const r[4]={"A BOWL OF SOUP  8G  (FOOD +40)","HEAR THE GOSSIP  (FREE)","BUY A ROUND  20G  (+FAME)","ARM WRESTLE THE BARTENDER  10G"}; scpy(b,r[i]); }
static void cantina_(volatile u16 *pg);
static void cantina(volatile u16 *pg){ int sh=shd_begin(); cantina_(sh?VISPG:pg); shd_end(sh); }
static void cantina_(volatile u16 *pg){
    int sel=0, r; list_desc=0;
    while((r=list_pick(pg,"THE CANTINA",4,cant_row,&sel,"A: PICK  B: LEAVE"))>=0){
        if(r==0){ if(gold<8) say("NOT ENOUGH GOLD"); else { gold-=8; eat(40); say("SLURP. DO NOT ASK WHAT WAS IN IT"); sfx(11); } }
        if(r==1){ gossip_talk(pg); }
        if(r==2){ if(gold<20) say("NOT ENOUGH GOLD"); else { gold-=20; fame+=6; say("CHEERS! EVERYONE LIKES YOU NOW. +FAME"); sfx(6); } }
        if(r==3){ if(gold<10) say("NOT ENOUGH GOLD"); else { gold-=10; int win = rndi(100) < 35+clampi(st_str>100?100:st_str)*3; if(win){ gold+=30; say("SLAM! HE CRIES A LITTLE. +30G"); sfx(6); } else say("HE WINS. HE ALWAYS WINS. HE IS A BEETLE"); } }
    }
}
// ---------------------------------------------------------------- races, ruins, fossils, beetles
static void race_start(int kart){
    shd_off();                                                     // kart=1: the KART GRAND PRIX job: a big loop of 8 gates, fast kart, B boosts
    kart_on=kart; race_on=1; race_t=0; race_next=0; race_n=kart?8:5; kart_boost=100; int a=wr(256);
    for(int i=0;i<race_n;i++){ int d=kart ? 16+(i&1)*8+(i>>1) : 5+i*4; int an=kart ? a+i*32 : a+i*40;
        race_x[i]=(ppx+cosx(an&255)*d*4)&((TW<<16)-1); race_y[i]=(ppy+sinx(an&255)*d*4)&((TW<<16)-1);
        if(hm_at(race_x[i],race_y[i])<water_lv) race_x[i]+=3<<16; }
    race_par = kart ? 60*(18+wd.grav*2) : 60*(14+wd.grav*2);
    for(int i=0;i<NPO;i++) if(po[i].kind==O_BEACON) po[i].alive=0;
    for(int j=0;j<NPO;j++) if(!po[j].alive){ po[j].kind=O_BEACON; po[j].alive=1; po[j].x=race_x[0]; po[j].y=race_y[0]; break; }
    show_msg(kart ? "KART GRAND PRIX! B = BOOST. HIT ALL 8 GATES" : "GO! TOUCH THE FLAGS IN ORDER"); sfx(6);
}
static void race_tick(int n){
    if(!race_on) return; race_t+=n;
    s32 dx=wrapd(race_x[race_next]-ppx), dy=wrapd(race_y[race_next]-ppy);
    if((dx<0?-dx:dx)+(dy<0?-dy:dy) < (kart_on ? 0x30000 : 0x18000)){ sfx(7); race_next++;
        for(int i=0;i<NPO;i++) if(po[i].kind==O_BEACON){ if(race_next<race_n){ po[i].x=race_x[race_next]; po[i].y=race_y[race_next]; } else po[i].alive=0; }
        if(race_next>=race_n){ race_on=0; int sec=race_t/60; char b[40];
            if(race_t<=race_par){ int g=kart_on ? 40+dlv()*8 : 25+dlv()*5; gold+=g; fame+=kart_on?10:5; race_best=race_t; if(kart_on) kart_won=1; scpy(b,"UNDER PAR! "); ncat(b,sec); scat(b,"S. +"); ncat(b,g); scat(b,"G"); sfx(6); job_event_credit(kart_on?8:4); }
            else { scpy(b,"DONE IN "); ncat(b,sec); scat(b,"S. PAR WAS "); ncat(b,race_par/60); scat(b,"S. AGAIN?"); }
            kart_on=0; show_msg(b); }
        else { char b[40]; scpy(b,kart_on?"GATE ":"FLAG "); ncat(b,race_next); scat(b,"/"); ncat(b,race_n); scat(b,"  "); ncat(b,race_t/60); scat(b,"S"); show_msg(b); } }
}
typedef struct { const char *q; const char *a[3]; u8 ok; } Riddle;
static const Riddle riddles[10]={
    {"WHAT HAS LEGS BUT NEVER WALKS?",{"A CHAIR","A SLUG","A BUS"},0},{"WHAT GETS WETTER THE MORE IT DRIES?",{"A ROCK","A TOWEL","BOLT"},1},{"WHAT HAS A HEAD AND A TAIL BUT NO BODY?",{"A COIN","A BEETLE","THE MAYOR"},0},
    {"THE MORE YOU TAKE, THE MORE YOU LEAVE BEHIND.",{"GOLD","FOOTSTEPS","SOUP"},1},{"WHAT CAN YOU CATCH BUT NOT THROW?",{"A FLEA","A COLD","A FLAG"},1},{"WHAT HAS MANY KEYS BUT OPENS NO DOORS?",{"A DRONE","A PIANO","A BAG"},1},
    {"WHAT GOES UP AND NEVER COMES DOWN?",{"YOUR AGE","A SHIP","RAIN HERE"},0},{"I HAVE CITIES BUT NO HOUSES. WHAT AM I?",{"A PLANET","A MAP","A DREAM"},1},{"WHAT RUNS BUT HAS NO LEGS?",{"A HOPPER","A RIVER","A RACE"},1},
    {"WHAT IS FULL OF HOLES BUT HOLDS WATER?",{"A SPONGE","A HIVE","A SOCK"},0}};
static int rid_i; static void rid_row(int i, char *b, int *c){ scpy(b,riddles[rid_i].a[i]); }
static void ruin_visit(volatile u16 *pg, PObj *o){
    const char *ln[3]; ln[0]="OLD STONES. A VOICE HUMS A RIDDLE:"; rid_i=(int)((wd.tseed>>5)%10); ln[1]=riddles[rid_i].q; ln[2]="(PICK WELL. THE STONES ARE PROUD)";
    card(pg,"THE RUIN",ln,3); int sel=0; list_desc=0; int r=list_pick(pg,"YOUR ANSWER",3,rid_row,&sel,"A: ANSWER  B: THINK");
    if(r<0) return;
    if(r==riddles[rid_i].ok){ o->hp=0; if(relic_roll(40)) return; int g=40+dlv()*10; gold+=g; cargo[7]+= (cargo_n()<cargo_cap+ship_hold_bonus()) ? 1 : 0; fame+=5; st_uniq++; ach_check();
        char b[40]; scpy(b,"THE STONES OPEN. +"); ncat(b,g); scat(b,"G AND A RELIC"); say(b); sfx(6); }
    else { hurt(5); say("WRONG. THE STONES BONK YOU. RUDE."); sfx(12); }
}
static void weather_draw(volatile u16 *pg){                                           // rain, snow and dust: a handful of pixels a frame, cheap
    if(!wd.weather) return; weather_t+=3; u32 s=wd.tseed+(frames>>1)*7;
    int n = wd.weather==3 ? 24 : 40;
    for(int k=0;k<n;k++){ s=s*1664525u+1013904223u; int x=(s>>8)%120, y=20+((s>>20)%138 + (wd.weather==2 ? (frames>>1) : frames*3)*(k+1))%138;
        int ix = wd.weather==1 ? 13 : wd.weather==2 ? C_WHITE : wd.weather==4 ? ((k&1)?C_GOLD:C_RED) : wd.weather==5 ? ((k&1)?C_GREY:C_DGREY) : C_GOLD;
        if(wd.weather==1 && y<159){ pg[y*120+x]=ix|(ix<<8); pg[(y+1)*120+x]=ix|(ix<<8); } else pg[y*120+x]=(pg[y*120+x]&0xFF00)|ix; }
}

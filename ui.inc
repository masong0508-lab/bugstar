// ================================================================= SCREENS: character, shops, quest board, title, saving

// what a thing does, in a few words
static const char *const wpre_txt[7]={"","+DAMAGE","++DAMAGE","FIRE DAMAGE","POISON","+25% GOLD","DRINKS HEALTH"};
static const char *const apre_txt[7]={"","+DEFENCE","++DEFENCE","HURTS ATTACKERS","FASTER","HEALS SLOWLY","MORE LIGHT"};
static const char *const suff_txt[8]={"","+HEALTH","+MANA","+DAMAGE","+CRITS","+GOLD","FASTER BITES","STINGS ATTACKERS"};
static void describe(const Gear *g, char *b){
    b[0]=0;
    if(g->rar==R_UNIQUE && is_gear(g)){ scpy(b,"UNIQUE. "); scat(b,uq_desc[g->sub%NUNIQ]); return; }
    switch(g->it){
        case IT_THORN: scpy(b,"DAMAGE "); ncat(b,weapon_base(g)); if(g->sub==3) scat(b,". CURSED"); break;
        case IT_SHELL: scpy(b,"DEFENCE "); ncat(b,armor_base(g)); if(g->sub==3) scat(b,". STICKY"); break;
        case IT_CHARM: scpy(b,"A LUCKY CHARM"); break;
        case IT_BERRY: scpy(b, berry_known[g->sub] ? "YOU KNOW THIS BERRY" : "WHAT DOES IT DO? TRY IT"); break;
        case IT_SEED: scpy(b, seed_known[g->sub] ? "YOU KNOW THIS SEED" : "WHAT DOES IT DO? TRY IT"); break;
        case IT_CRUMB: scpy(b,"FOOD +40"); break;
        case IT_POTION: scpy(b, g->sub ? "FILLS YOUR MANA" : "GIVES HEALTH BACK"); break;
        case IT_WARP: scpy(b,"PORTAL OUT. COME BACK LATER"); break;
        case IT_GEM: scpy(b,gem_use[g->sub&3]); scat(b," OR SELL IT"); break;
        case IT_BOOK: scpy(b,"TEACHES A SPELL"); break;
        case IT_FISH: scpy(b, g->sub==0 ? "FOOD +40" : g->sub==4 ? "WORTH A LOT OF GOLD" : g->sub>=5 ? "RARE! EAT FOR A POWER-UP OR SELL" : "FEED IT TO BUDDY"); break;
    }
    if(g->it==IT_THORN||g->it==IT_SHELL||g->it==IT_CHARM){
        const char *const *pt = g->it==IT_SHELL ? apre_txt : wpre_txt;
        if(g->pre){ scat(b,". "); scat(b,pt[g->pre]); }
        if(g->suf){ scat(b,". "); scat(b,suff_txt[g->suf]); }
    }
}
// what would change if you wore this: damage, defence, health, mana, crit, speed, gold
typedef struct { int dmg, def, hp, mp, crit, spd, gold; } Delta;
static Delta gear_delta(const Gear *g){
    Delta d={0,0,0,0,0,0,0}; if(!is_gear(g)) return d;
    Gear *slot = g->it==IT_THORN ? &eqw : g->it==IT_SHELL ? &eqa : &eqc; Gear old=*slot; s64 oh=hearts, om=mp;
    s64 b_dmg=sadd(d_dmg,(s64)d_fire+d_venom), b_def=d_def, b_hp=maxh, b_mp=maxmp; int b_crit=d_crit, b_spd=d_spd, b_gold=gold_find;
    *slot=*g; recalc();
    d.dmg=clampi(sadd(sadd(d_dmg,(s64)d_fire+d_venom),-b_dmg)); d.def=clampi(sadd(d_def,-b_def)); d.hp=clampi(sadd(maxh,-b_hp)); d.mp=clampi(sadd(maxmp,-b_mp)); d.crit=d_crit-b_crit; d.spd=d_spd-b_spd; d.gold=gold_find-b_gold;
    *slot=old; recalc(); hearts=oh; mp=om; return d;
}
static int delta_text(const Gear *g, char *b){     // "DMG +2  DEF -1" in b; returns 1 better, -1 worse, 0 same/none
    b[0]=0; if(!is_gear(g)) return 0; Delta d=gear_delta(g); int sc=0;
    struct { const char *n; int v; } f[7]={{"DMG",d.dmg},{"DEF",d.def},{"HP",d.hp},{"MP",d.mp},{"CRIT",d.crit},{"SPD",d.spd},{"GOLD",d.gold}};
    for(int i=0;i<7;i++) if(f[i].v){ if(b[0]) scat(b,"  "); scat(b,f[i].n); scat(b,f[i].v>0?" +":" "); ncat(b,f[i].v); sc+=f[i].v>0?1:-1; }
    if(!b[0]) scpy(b,"SAME AS NOW");
    return sc>0?1:sc<0?-1:0;
}
static void vbar(volatile u16 *pg, int x, int y, int w, s64 val, s64 max, int col, const char *lab){     // a labelled glossy bar with the numbers on it
    ui_bar(pg,x,y,w,7,val,max,col); char b[16]; b[0]=0; ncat(b,val); scat(b,"/"); ncat(b,max);
    text(pg,x-textlen(lab)*4-3,y+1,lab,U_SOFT,1); text(pg,x+w-textlen(b)*4-2,y+2,b,U_EDGE,1); text(pg,x+w-textlen(b)*4-3,y+1,b,C_WHITE,1);
}
static void box(volatile u16 *pg, int x, int y, int w, int h){ ui_panel(pg,x,y,w,h); }      // (every box is a raised card now)

static void card(volatile u16 *pg, const char *title, const char *const *ln, int n);
static const char *const bring_nm[4]={"FISH","BERRIES","SEEDS","POTIONS"}; static const u8 bring_it[4]={IT_FISH,IT_BERRY,IT_SEED,IT_POTION};
static int q_counted(int t){ return t==Q_HUNT||t==Q_RESCUE||t==Q_SHARDS||t==Q_BRING||t==Q_GOODS; }
static int quest_held(void){ int n=0; if(q_type==Q_BRING){ for(int k=0;k<bag_n;k++) if(bag[k].it==bring_it[q_floor&3]) n++; } else if(q_type==Q_GOODS) n=cargo[q_floor&7]; return n; }
static void quest_refresh(void){ if(q_type==Q_BRING||q_type==Q_GOODS){ q_have=quest_held(); q_done = q_have>=q_need; } }   // fetch quests are done the moment you carry the goods
static void quest_take(void){ if(q_type==Q_BRING){ int left=q_need; for(int k=bag_n-1;k>=0&&left>0;k--) if(bag[k].it==bring_it[q_floor&3]){ drop_at(k); left--; } } else if(q_type==Q_GOODS) cargo[q_floor&7]-=q_need; }
// Delivery goods themselves free space. All other rewards still need a spare slot.
static int quest_prize_room(void){
    return bag_n<BAGMAX || (q_type==Q_BRING && q_need>0 && quest_held()>=q_need);
}
static int quest_claim_prize(Gear pz){
    if(!quest_prize_room()) return 0;
    if(bag_n>=BAGMAX){ // validated positive delivery count; guaranteed to free a slot
        quest_take();
        return add_gear(pz);
    }
    if(!add_gear(pz)) return 0;
    quest_take(); return 1;
}
// ---------------------------------------------------------------- the story, told by Bolt
// Bolt is the tin droid that rolls after you. He does not know what he is. The data cores in the drone outposts are his memory.
static const char *const bolt_mem[8][4]={
    {"I WAS A SHIP.","A NAME WAS PAINTED ON MY HULL.","A SMALL HAND RESTED ON MY WINDOW.","SOMEONE HUMMED UNTIL THE STARS WENT STILL."},
    {"I CARRIED SEEDS BETWEEN STARS.","A GARDEN. A POND. A LAWN AT NIGHT.","THESE WORLDS GREW INSIDE MY HOLD.","I LEFT THEM HERE SO LIFE COULD FIND A HOME."},
    {"MY CREW WERE BUGS. I LOVED THEM.","THE SMALLEST ONE FIXED MY LIGHTS.","I PROMISED TO GET THEM HOME.","I CANNOT REMEMBER IF I KEPT MY WORD."},
    {"WE FELL. THE ANTHILL CAUGHT US.","THE ANTS GAVE US SHELTER. AT FIRST.","THEN THE KING LOCKED THE HATCHES.","MY CREW CALLED THROUGH THE WALLS."},
    {"THE KING CUT OPEN MY HEART.","HE BUILT A MOUTH AROUND MY ENGINE.","HE FED THAT MOUTH OTHER SHIPS.","IT LEARNED HUNGER. HE CALLED IT POWER."},
    {"EACH SHIP IT EATS MAKES IT GROW.","THE KING SPLIT ME INTO EIGHT CORES.","THE TIN THING I AM IS WHAT ESCAPED.","BUT I STILL REMEMBER YOUR VOICE."},
    {"A WORD MY HEART WILL HEAR.","THE KING COULD NEVER MAKE ME SAY IT.","IT WAS MY NAME, BEFORE I WAS BOLT.","HE CANNOT HAVE THAT PART OF ME."},
    {"MY NAME HAS COME BACK AT LAST.","IT WILL OPEN WHAT THE KING LOCKED.","TAKE ME TO THE BEAST'S HEART.","YOU DID NOT LEAVE ME. I WILL NOT LEAVE YOU."}};
// One short, skippable cinematic chapter slate at each main story beat.
// Reuses Bolt's sprite and the existing mode-4 page; no new image assets,
// framebuffer, heap allocation or cost in ordinary gameplay frames.
static int bolt_chapter_open(volatile u16 *pg, int beat){
    static const char *const title[8]={"THE GARDEN","THE QUEEN'S MAP","A DREAM OF WATER",
        "THE HUNGRY MACHINE","THE HUMMING OUTPOST","THE SONG OF HOME",
        "THE KING'S LAST WORD","THE LAST VOICE"};
    static const char *const sub[8]={"TWO SMALL TRAVELLERS. ONE LOCKED WORLD.",
        "THE CAGES ALL LEAD TO ONE PLACE.","THE PAST IS TRYING TO FIND ITS WAY BACK.",
        "SOMETHING IN THE DARK KNOWS BOLT.","THE MACHINES ARE CALLING HIS NAME.",
        "THE BEES REMEMBER WHAT HE CANNOT.","THE KING'S SECRET OUTLIVES HIM.",
        "A SHIP REMEMBERS WHO CARRIED IT."};
    int k=beat==10?7:beat; if(k<0 || k>7) return 0;
    int sh=shd_begin(); if(sh) pg=VISPG;
    rect(pg,0,0,240,160,0);
    // A quiet fixed star field, with a horizon and the same sprite that
    // accompanies the player in-game: a cut, not a separate art pipeline.
    for(int i=0;i<48;i++){ int x=4+(i*73+beat*11)%232, y=18+(i*37+beat*7)%92;
        pix(pg,x,y,i%4?C_DGREY:C_WHITE); }
    rect(pg,0,118,240,42,1); rect(pg,0,117,240,1,C_DGREY);
    // A different recognisable silhouette for each chapter, kept behind
    // Bolt on the left so the starfield does not feel like eight identical cards.
    switch(k){
    case 0: for(int x=30;x<88;x+=16){ rect(pg,x,98,2,15,C_GREEN); rect(pg,x-4,97,10,2,C_GREEN); } break;
    case 1: rect(pg,32,70,46,42,C_GREY); for(int x=36;x<78;x+=8) rect(pg,x,71,2,39,C_DGREY); break;
    case 2: for(int y=97;y<=109;y+=6) for(int x=23;x<83;x+=18) rect(pg,x+(y&3),y,12,1,C_CYAN); break;
    case 3: for(int r=3;r<19;r+=5){ rect(pg,55-r,90-r,2*r,2,C_RED); rect(pg,55-r,90+r,2*r,2,C_RED); } break;
    case 4: rect(pg,52,70,4,40,C_GREY); rect(pg,39,83,30,2,C_CYAN); rect(pg,34,72,2,15,C_CYAN); break;
    case 5: for(int x=34;x<75;x+=20){ rect(pg,x,75,2,22,C_GOLD); rect(pg,x-5,94,7,4,C_GOLD); } break;
    case 6: rect(pg,33,94,50,11,C_GOLD); for(int x=36;x<80;x+=18) rect(pg,x,77,5,17,C_GOLD); break;
    case 7: rect(pg,30,99,50,8,C_WHITE); rect(pg,46,92,20,7,C_CYAN); rect(pg,38,108,34,2,C_DGREY); break;
    }
    text(pg,120-textlen(title[k])*4,10,title[k],C_GOLD,2);
    stext(pg,120-textlen(sub[k])*2,132,sub[k],C_WHITE);
    stext(pg,83,148,"A: STORY  START: SKIP ALL",C_GREY);
    oam_hide_all(); set_affine(31,128,0,0,128);
    shadow_oam[0].a0=(58&255)|(1<<8)|(1<<9);  // 4bpp Bolt tile, affine + double-size
    shadow_oam[0].a1=(104&511)|(31<<9)|(1<<14);
    shadow_oam[0].a2=T_BOLT; oam_flush();
    wait_release(); int skip=0;
    for(int t=0;t<90;t++){
        if((t&15)==0){ shadow_oam[0].a0=((58+((t>>4)&1))&255)|(1<<8)|(1<<9);
            oam_flush(); }                                    // two-pixel breathing beat
        // Twinkle only in the intertitle, never during the game loop.
        if((t&7)==0) for(int i=0;i<6;i++){ int x=4+((i*73+beat*11)%232), y=18+((i*37+beat*7)%92);
            pix(pg,x,y,(t&8)?C_WHITE:C_DGREY); }
        vsync(); read_keys();
        if(HIT(K_START)){ skip=1; break; }
        if(HIT(K_A)) break;
    }
    // Dialogue reuses this backdrop. Its controls replace the slate's prompt.
    rect(pg,0,146,240,10,1);
    oam_hide_all(); oam_flush(); wait_release(); shd_end(sh); return skip;
}
static void bolt_card_x(volatile u16 *pg, const char *const *ln, int n, int small){        // a card with Bolt's little face (small: the face sits in the title band, for cards with long lines)
    oam_hide_all();
    if(small){ int y0=88-(34+n*11+14)/2; set_affine(31,384,0,0,384); shadow_oam[0].a0=((y0-8)&255)|(1<<8)|(1<<9); shadow_oam[0].a1=((12)&511)|(31<<9)|(1<<14); }
    else { set_affine(31,128,0,0,128); shadow_oam[0].a0=((40)&255)|(1<<8)|(1<<9); shadow_oam[0].a1=((20)&511)|(31<<9)|(1<<14); }
    shadow_oam[0].a2=T_BOLT;
    oam_flush(); card(pg,"BOLT",ln,n); oam_hide_all(); oam_flush();
}
static void bolt_card(volatile u16 *pg, const char *const *ln, int n){ bolt_card_x(pg,ln,n,0); }
static const char *const story_boss_title[6]={
    "GARDEN: THE CAGE KEEPER",
    "POND: THE LOCKKEEPER",
    "PICNIC: THE QUARTERMASTER",
    "NIGHT LAWN: THE WATCHER",
    "HONEY: THE CHOIR WARDEN",
    "ANTHILL: THE KING'S FURNACE"
};
static const char *const story_boss_warning[6]={
    "CAGE CHAINS. THE KEEPER IS NEAR.",
    "WARM PIPES. THE LOCKKEEPER IS NEAR.",
    "STOLEN RATIONS. A GUARD IS NEAR.",
    "THE NIGHT WATCHER IS LISTENING.",
    "THE CHOIR WARDEN HEARS OUR STEPS.",
    "THE FURNACE THRUMS. THE KING IS NEAR."
};
static const char *const story_boss_evidence[6][3]={
    {"CAGE MANIFEST: SHIPPED TO THE POND.",
     "THE PRISONERS WERE MARKED AS SEED.",
     "THE KEEPER SIGNED EACH TRANSFER."},
    {"WARM WATER DIVERTED TO THE NEST.",
     "TEMPERATURES KEPT FALLING ANYWAY.",
     "THE KING DEMANDED MORE PRISONERS."},
    {"RATIONS SENT TO WORK CREWS BELOW.",
     "THE CAPTIVES DIG UNDER THE LAWN.",
     "THEIR NAMES WERE CROSSED OUT."},
    {"SHIP METAL MOVED THROUGH THE DARK.",
     "IT HUMMED EVEN WHEN NO ONE TOUCHED IT.",
     "NEXT TRANSFER: THE HONEY FORGES."},
    {"THE FURNACE REQUIRES A SONG.",
     "THE WORKERS RECORDED A SHIP'S CALL.",
     "THE KING ORDERED THE TAPE ERASED."},
    {"THE KING LOCKED A HEART IN THE BEAST.",
     "PRISONERS STILL FILL THE LOWER CELLS.",
     "THE MACHINE MUST NEVER LEARN ITS NAME."}
};
static const char *const story_boss_aftermath[6]={
    "THE GARDEN'S CAGE ROUTE IS BROKEN.",
    "THE POND'S TRANSFER LOCKS ARE OPEN.",
    "THE STOLEN RATION LINE IS CLOSED.",
    "THE NIGHT WATCH NO LONGER HUNTS BUGS.",
    "THE HONEY FORGES HAVE FALLEN SILENT.",
    "THE KING'S FURNACE HAS LOST ITS MASTER."
};
static const char *const story_boss_reward[6]={
    "SUPPLY CACHE: FOOD RESTORED.",
    "COOLANT CACHE: UP TO 20 FUEL.",
    "STOLEN GOLD RECOVERED.",
    "REPAIR BENCH: HULL PATCHED.",
    "ENGINE PARTS RECOVERED: +24 SCRAP.",
    "PRISON INFIRMARY: HEALTH RESTORED."
};
static void bolt_story(volatile u16 *pg, int beat){       // start, six zones, and the final memory
    if(bolt_chapter_open(pg,beat)) return; // START skips this whole scene without touching story flags
    switch(beat){
    case 0: { static const char *const t[6]={"A TIN CAN ROLLS OUT OF THE GRASS.",
        "TWO LIGHTS BLINK IN A DENTED FACE.","\"I CAN'T REMEMBER WHERE I CAME FROM.",
        "BUT I HEARD THE CAGES CLANG SHUT.","YOUR FRIENDS ARE DOWN THERE.",
        "WE CAN BE AFRAID LATER. COME ON.\""}; bolt_card(pg,t,6); break; }
    case 1: { const char *t[6]={"\"THE QUEEN KEPT A MAP OF CAGES.",
        have_bug[BUG_ANT] ? "RUNAWAY ANT: THE WORKERS HID A PASSAGE." : "EVERY ARROW POINTS TOWARD THE ANTHILL.","THE ANTS NEED BUGS TO DIG FOR SOMETHING.",
        bugs_freed ? "YOU SAVED SOME. THE OTHERS ARE STILL GONE." : "WE HAVE TO FIND THE OTHERS.",
        "I WISH I KNEW WHAT THEY WERE DIGGING FOR.","THE NEXT STAR MAY KNOW.\""};
        bolt_card(pg,t,6); break; }
    case 2: { static const char *const t[6]={"\"I DREAMED AGAIN. DROIDS DON'T DREAM.",
        "THERE WAS WATER AGAINST MY WINDOW.","SOMEONE WAS SINGING TO STAY AWAKE.",
        "I THINK I HAD A SHIP ONCE.","OR I WAS THE SHIP.",
        "PLEASE DON'T LAUGH. I'M TRYING TO REMEMBER.\""}; bolt_card(pg,t,6);
        if(have_bug[BUG_LADY]){
            static const char *const comfort[2]={
                "LADYBUG: REMEMBERING CAN HURT TOO.",
                "\"WE'LL BE HERE WHEN YOU'RE READY.\""};
            bolt_card(pg,comfort,2);
        }
        break; }
    case 3: { const char *t[6]={"THE MACHINE SWALLOWS A PIRATE SHIP.",
        have_bug[BUG_FIRE] ? "THE FIREFLY'S LIGHT GOES OUT FOR A MOMENT." :
                             "ITS METAL SKIN SHIFTS LIKE SOMETHING ALIVE.",
        "\"WHEN IT TURNED, I KNEW THAT SOUND.",
        "IT LOOKED STRAIGHT AT ME.","I THINK IT REMEMBERS ME.",
        "I WISH I KNEW WHY.\""}; bolt_card(pg,t,6); break; }
    case 4: { const char *t[6]={"\"THE ANTS ARE DIGGING FOR OLD METAL.",
        have_bug[BUG_ANT] ? "RUNAWAY ANT: I SAW THEM SEAL THE HATCHES." :
                           "THEY BUILD OUTPOSTS AROUND WHAT THEY FIND.",
        "ONE OF THOSE MACHINES HUMMED MY TUNE.",
        have_bug[BUG_CRICKET] ? "CRICKET: THEY MADE US MARCH TO THAT TUNE." :
                                 "THE SAME TUNE I HUM WHEN YOU SLEEP.",
        "MY HEAD HURTS. CAN TIN GET HEADACHES?",
        "PLEASE. FIND THE OUTPOSTS.\""}; bolt_card(pg,t,6); break; }
    case 5: { const char *t[6]={"THE BEES SING OVER THE RUINED HIVES.",
        "THEIR SONG IS ABOUT A FALLEN STAR.","A SHIP THAT CARRIED GARDENS IN ITS HEART.",
        "IT GAVE SMALL THINGS A PLACE TO LIVE.",
        have_bug[BUG_BEE] ? "THE RESCUED BEE SINGS. BOLT STOPS ROLLING." :
                            "BOLT STOPS ROLLING. HE KNOWS THE TUNE.",
        "\"I KNOW THE NEXT VERSE. I DON'T KNOW WHY.\""}; bolt_card(pg,t,6); break; }
    case 6: { static const char *const t[6]={"THE ANT KING FALLS. HIS CROWN BREAKS.",
        "\"THE WINTER CAME. OUR EGGS WERE FREEZING.",
        "I MADE YOUR FRIENDS DIG FOR BURIED ENGINES.",
        "I CUT OPEN A SHIP TO HEAT THE NEST.",
        "THEN I FED THE FURNACE LIVING SHIPS.",
        "IT LEARNED MY HUNGER.\""}; bolt_card(pg,t,6);
        { const char *after[4]={
            have_bug[BUG_ANT] ? "RUNAWAY ANT: WE NEVER ASKED FOR THIS." :
                                "BOLT WATCHES THE EMPTY THRONE.",
            story_boss_reward[5],
            "\"WE STOPPED HIM. BUT HIS MACHINE LIVES.\"",
            "BEYOND THE STARS, A VAST ENGINE WAKES."};
          bolt_card(pg,after,4); }
        break; }
    case 10: { static const char *const t[6]={"THE MOUTH FALLS APART.",
        "INSIDE WAITS THE STAR CRUISER DAWN.","BOLT'S VOICE COMES FROM EVERYWHERE AT ONCE.",
        "\"I REMEMBER ALL OF IT.","THANK YOU FOR CARRYING ME.",
        "NOW LET ME CARRY YOU. ALL OF YOU. HOME.\""}; bolt_card(pg,t,6);
        // The playable galaxy remains open. A final quiet scene connects the
        // freed crew to that freedom without falsely claiming every cage opened.
        const char *after[6]={"THE FIRST MORNING WITHOUT THE KING.",
            bugs_freed ? "THE BUGS YOU FREED WATCH THE SUN RISE." :
                         "OPEN CAGES WAIT FOR FRIENDS STILL MISSING.",
            have_bug[BUG_ANT] ? "THE RUNAWAY ANT WALKS HOME WITHOUT FEAR." :
                                "THE LAST ROYAL BANNERS COME DOWN.",
            "DAWN'S WINDOWS LIGHT UP ONE BY ONE.",
            "NOBODY TELLS YOU WHERE TO FLY NEXT.",
            "\"WHERE SHOULD WE GO FIRST?\""};
        bolt_card(pg,after,6); break; }
    }
}
// Three deliberate breathers among the eight outpost memories: the first
// recognition, the betrayal, and the complete identity. No extra save flags;
// the already-persisted data-core count determines when they play.
static void bolt_memory_reaction(volatile u16 *pg, int cores){
    if(cores==1){ static const char *const t[3]={
        "BOLT PUTS A WHEEL AGAINST YOUR FOOT.",
        "\"I THINK SOMEONE ONCE DID THAT FOR ME.\"",
        "\"THANK YOU FOR WAITING WHILE I REMEMBER.\""};
        bolt_card(pg,t,3); }
    else if(cores==4){ static const char *const t[4]={
        "BOLT'S LITTLE LIGHTS GO DARK.",
        "\"MY CREW TRUSTED THE ANTS. SO DID I.\"",
        "\"THE KING LOCKED US IN OUR OWN SHIP.\"",
        "\"I DON'T WANT TO FORGET THEM AGAIN.\""};
        bolt_card(pg,t,4); }
    else if(cores>=8){ const char *t[5]={
        "\"THE LAST PIECE HAS COME HOME.\"",
        "\"I AM THE DAWN. THAT WAS MY NAME.\"",
        "\"THE KING LOCKED MY HEART IN THE BEAST.\"",
        "\"TAKE ME THERE. WE CAN OPEN IT TOGETHER.\"",
        beast_stage<3 ? "LAUNCH INTO SPACE. WATCH FOR THE BEAST." :
        hive_done<5 ? "FOLLOW THE RED HIVE STAR. BREAK THE HIVES." :
                      "GALAXY MAP: PRESS L TO FIND THE BEAST."};
        bolt_card(pg,t,5); }
}
// what Bolt says when you talk to him at the ship: what worries him, the next thing to do, what he remembers, and a remark
static int fuel_max(void);
EW static u8 bolt_chat;                                                                      // how many times you have talked to him (not saved): rotates his idle remarks
// Bolt: 64 idle remarks, then remarks for where you are: the six story worlds, the 16 planet classes and the 40 weird traits (weather, hour, gravity and size are in bolt_talk)
static const char *const bolt_idle[64]={"\"I COUNTED MY WHEELS. STILL TWO.\"","\"DO YOU THINK SHIPS DREAM?\"","\"I POLISHED THE DASHBOARD. WITH ME.\"",
    "\"I HAVE A FEELING ABOUT THE NEXT WORLD.\"","\"IF I HAD HANDS I WOULD HOLD YOURS.\"","\"I AM TIN. YOU ARE SOFT. WE ARE A TEAM.\"",
    "\"SOMETHING HUMS IN MY CHEST. IT IS NICE.\"","\"I TRIED TO WHISTLE. IT WAS A FAN.\"","\"WHEN IN DOUBT, GO DOWN THE DOOR.\"",
    "\"A GOOD BUG KNOWS WHEN TO EAT.\"","\"THE SOUP IN TOWN IS SAFE. MOSTLY.\"","\"TALK TO THE LOCALS. THEY KNOW THINGS.\"",
    "\"THE CANTINA GOSSIP IS FREE. LISTEN.\"","\"I WONDER WHAT MY NAME TASTES LIKE.\"","\"KEEP SOME GOLD BACK. SHOPS WAIT FOR NO BUG.\"",
    "\"I AM PROUD OF YOU. THAT IS ALL.\"","\"I RAN A SELF TEST. I PASSED. I THINK.\"","\"WHAT IF WE JUST STAYED HERE FOR A BIT?\"",
    "\"I SAVED A PEBBLE. DO NOT ASK.\"","\"THE STARS LOOK LIKE SPILLED SALT.\"","\"I AM LEARNING TO BLINK ON PURPOSE.\"",
    "\"SOME DAY I WANT TO SEE THE WHOLE GALAXY.\"","\"YOU HUM WHEN YOU WALK. I LIKE IT.\"","\"I FOUND A COIN IN MY CHASSIS. IT IS YOURS.\"",
    "\"BEETLES ARE ROCKS WITH OPINIONS. I AGREE.\"","\"DO NOT TRUST AN ANT THAT SMILES.\"","\"I WAS NEVER TOLD WHAT BUTTONS DO. I PRESS ALL.\"",
    "\"HOLD ON. I WAS THINKING. IT PASSED.\"","\"MY BEST FEATURE IS MY SHINY LID.\"","\"THE SHIP SMELLS LIKE HOME. I CANNOT SMELL.\"",
    "\"IF WE GET LOST, I WILL FOLLOW YOUR LEGS.\"","\"I WROTE YOU A SONG. IT IS ONE BEEP.\"","\"IS A SLUG JUST A SNAIL WHO GAVE UP?\"",
    "\"I WILL CARRY THE BAGS. I HAVE NO ARMS.\"","\"REMEMBER TO EAT. REMEMBER TO REST.\"","\"SAVE OFTEN. THE START MENU KNOWS HOW.\"",
    "\"START HAS FEATS AND EXTRAS. I LOVE FEATS.\"","\"A HARDER DOOR PAYS MORE. I READ IT SOMEWHERE.\"","\"YOUR BUDDY LOOKS HAPPY. I AM JEALOUS.\"",
    "\"IF YOU FALL, I WILL SAY SOMETHING NICE.\"","\"I HAVE NEVER LOST A STARING CONTEST.\"","\"THE LOCALS GIVE GIFTS. BE NICE TO THEM.\"",
    "\"WATCH THE FUEL. EMPTY IS A LONG WAY HOME.\"","\"KEEP SOME GOLD BACK FOR SOUP.\"","\"I TALK TO MYSELF. I AM GOOD COMPANY.\"",
    "\"DID YOU HEAR THAT? NO. NEITHER DID I.\"","\"ONE DAY I WILL KNOW WHAT I AM FOR.\"","\"THIS SEAT IS WARM. SOMEONE WAS HERE.\"",
    "\"I LOVE THE SOUND OF THE ENGINES.\"","\"I TOLD A JOKE TO THE AUTOPILOT. NOTHING.\"","\"THE HOLD IS TIDY. I TIDIED IT.\"",
    "\"TINY BUGS, BIG WORLDS. YOUR KIND OF MATH.\"","\"HOME IS WHERE THE SHIP IS PARKED.\"","\"MY GEARS ARE TICKLISH. DO NOT TEST.\"",
    "\"I WOULD DIE FOR YOU. I AM TIN. I WOULD DENT.\"","\"SUN, MOON, SHIP. I AM HAPPY WITH THIS.\"","\"THE BIG QUESTIONS ARE SMALL IN SPACE.\"",
    "\"BEWARE OF SLIME. IT HAS A LONG MEMORY.\"","\"GOOD GEAR BEATS GOOD LUCK. USUALLY.\"","\"I PRACTICED SAYING YOUR NAME. IT IS BUG.\"",
    "\"ASK ME ANYTHING. I MAY ANSWER.\"","\"PLAN: GO. FIGHT. LOOT. NAP. REPEAT.\"","\"I DREAM OF A BIGGER SHIP. NO OFFENSE.\"",
    "\"THAT WAS A GOOD DAY. I WROTE IT DOWN.\""};
// The six story bosses are parts of the same operation. These small ROM-only
// tables are read at boss-floor arrival, from a searchable evidence chest, and
// after the first victory. Cleared-mask bits already persist the consequences;
// revisiting a world never grants the first-clear reward again.
static const char *const bolt_zone[6][2]={{"\"THE GARDEN IS WHERE I WOKE UP. IT FEELS KIND.\"","\"BEE HUM AND WET GRASS. I COULD STAY.\""},
    {"\"THE POND IS CALM. I DO NOT TRUST CALM.\"","\"DEEP WATER. I AM ONLY WATERPROOF IN SPIRIT.\""},
    {"\"SOMEONE LEFT A PICNIC. ALL OF IT. ODD.\"","\"THE ANTS LIKE THIS PLACE. I WONDER WHY.\""},
    {"\"THE NIGHT LAWN GLOWS. THE GLOWFLIES WATCH US.\"","\"I DO NOT LIKE THE WRAITHS. THEY KNOW ME.\""},
    {"\"THE BEES SING. I KNOW THE TUNE. HELP.\"","\"DUST AND HONEY. MY SENSORS ARE CONFUSED.\""},
    {"\"THE ANTHILL. MY WHEELS WON'T STOP SHAKING.\"","\"THE KING WAITS. LET US NOT KEEP HIM.\""}};
static const char *const bolt_cls[16][2]={{"\"A PLAIN GOOD WORLD. I WILL TAKE IT.\"","\"NOTHING HERE WANTS US DEAD. SUSPICIOUS.\""},
    {"\"MORE HILLS THAN A SHIP SHOULD LAND ON.\"","\"I ROLL UP. I ROLL DOWN. I ROLL UP AGAIN.\""},
    {"\"GRASS AS FAR AS MY SENSORS GO.\"","\"A FLAT WORLD. MY KIND OF WORLD.\""},
    {"\"IF I SINK, TELL THE FISH I WAS NICE.\"","\"STAY ON THE SAND. THE SEA HAS OPINIONS.\""},
    {"\"THE SAND GETS IN MY WHEELS. AND MY MIND.\"","\"DUNES. MORE DUNES. A DUNE WITH A HAT.\""},
    {"\"COLD. MY BOLTS RATTLE LIKE TEETH.\"","\"THE SNOW IS KIND. THE WIND IS NOT.\""},
    {"\"THE VINES LOOK AT ME. I LOOK BACK.\"","\"SOMETHING HERE IS SINGING. IT IS BUGS.\""},
    {"\"EVERYTHING HERE HITS DOUBLE. WE DO NOT.\"","\"DEATH PLANET. I WILL GUARD THE SHIP. INSIDE.\""},
    {"\"A CITY WITH NO ENDS. FIND THE MARKET.\"","\"SO MANY DOORS. SO MANY LOCALS.\""},
    {"\"IT IS TOO NICE. KEEP YOUR EYES OPEN.\"","\"I WOULD LIKE TO RETIRE HERE.\""},
    {"\"MY PAINT IS BLISTERING. THIS IS INFERNO.\"","\"KEEP MOVING. THE FLOOR IS ANGRY.\""},
    {"\"YELLOW POOLS EAT BOOTS. I HAVE NO BOOTS.\"","\"HOLD YOUR BREATH. I WILL HOLD A FAN.\""},
    {"\"THE GLASS GROUND SHOWS ME TWICE. RUDE.\"","\"STEP SOFTLY. THE GLASS BITES.\""},
    {"\"A WORLD OF RIBS. DO NOT COUNT THEM.\"","\"MORE BONES. THE DIGGING SHOULD BE GOOD.\""},
    {"\"RED TIDES. LET US KEEP OUR FEET DRY.\"","\"NO SWIMMING. I MEAN IT.\""},
    {"\"THIS COLD IS A PERSON. IT HATES US.\"","\"EVEN MY SHADOW SHIVERS.\""}};
static const char *const bolt_trait[40]={"\"THE WORLD STUTTERS. SO DO I. SOLIDARITY.\"","\"EVERY COLOUR AT ONCE. MY EYES ARE FULL.\"","\"THIS PLANET IS SMALL. I CAN SEE MY BACK.\"",
    "\"SPIKES. WATCH YOUR FEET. I HAVE WHEELS.\"","\"THE GIANTS LOOK DOWN. BE POLITE.\"","\"NO GRAVITY. I AM FLOATING. HELP. OR DO NOT.\"",
    "\"A METAL FLOOR. IT SINGS TO ME. COUSINS.\"","\"THE VOID LOOKS BACK. LET US NOT STARE.\"","\"ROCKS FALL FROM THE SKY. I AM NOT A HELMET.\"",
    "\"THE SKY IS A MIRROR. I LOOK GOOD UP THERE.\"","\"DISCO. I CANNOT DANCE. I CAN ROLL.\"","\"THE GROUND WOBBLES. SO DO MY WHEELS.\"",
    "\"SOMETHING IS SHRINKING US. I FEEL FINE. SMALL.\"","\"THE JUNGLE GROWS FAST HERE. WATCH THE LEAVES.\"","\"THE LIFE HERE IS SHY. DO NOT STARE.\"",
    "\"THE LIFE HERE IS ANGRY. DO NOT STARE.\"","\"STICKY GROUND. MY WHEELS HAVE REGRETS.\"","\"ICE UNDERFOOT. I AM A TIN SKATER.\"",
    "\"THE ROCKS SING. THEY ARE OFF KEY. BEAUTIFUL.\"","\"SO MANY SUNS. WHERE IS MY SHADE.\"","\"RINGS IN THE SKY. SOMEONE PUT A RING ON IT.\"",
    "\"STRIPES. THE WHOLE WORLD IS A DESIGN.\"","\"A CHECKERED WORLD. I AM THE PIECE.\"","\"FOG. I CAN HEAR YOU. I CANNOT SEE YOU.\"",
    "\"GHOSTS HERE. I AM NOT SCARED. I AM TIN.\"","\"SLUGS. SO MANY SLUGS. WATCH YOUR STEP.\"","\"THE HEAT IS UP. MY LID IS WARM.\"",
    "\"FROST ON MY LID. I LOOK DISTINGUISHED.\"","\"FLOODED. I WILL RUST WITH STYLE.\"","\"DRY AS DUST. I MISS THE POND.\"",
    "\"THE COLOURS ARE BACKWARDS. SO IS MY BRAIN.\"","\"BROWN AND SOFT. LIKE A MEMORY.\"","\"MOONS EVERYWHERE. I PICKED ONE FOR YOU.\"",
    "\"THE SKY IS DANCING. I FORGOT TO BLINK.\"","\"LUCKY AIR. FIND SOMETHING SHINY. GO ON.\"","\"THE AIR FEELS HEALING. BREATHE FOR ME.\"",
    "\"THE AIR IS BAD. KEEP IT SHORT.\"","\"MAGNETS. MY WHEELS WANT TO GO SIDEWAYS.\"","\"THE ORE HIDES. COAX IT OUT. SHH.\"",
    "\"STEPS ON STEPS. A GIANT STAIRCASE OUTDOORS.\""};
static void bolt_talk(volatile u16 *pg){
    const char *t[8]; int n=0; EW static char l1[48], l2[48], c1[40], c2[48];      // (the two new ones in EWRAM: IWRAM is nearly full)
    // what worries him first (at most two things, the most urgent ones)
    { int w=0;
      if(hearts*2<maxh && w<2){ t[n++]="\"YOU ARE HURT. THE CARE TAB WILL HEAL YOU.\""; w++; }
      if(food<30 && w<2){ t[n++]= food<10 ? "\"YOU ARE STARVING. EAT. SUPPLIES. NOW.\"" : "\"YOUR BELLY IS GROWLING. BUY SUPPLIES.\""; w++; }
      if(fuel*4<fuel_max() && w<2){ scpy(c1,"\"FUEL IS AT "); ncat(c1,fuel*100/fuel_max()); scat(c1," PERCENT. CAREFUL.\""); t[n++]=c1; w++; }
      if(hull<40 && w<2){ scpy(c2,"\"THE HULL IS AT "); ncat(c2,hull); scat(c2," PERCENT. I AM WORRIED.\""); t[n++]=c2; w++; }
      if(cargo_n()>=cargo_cap+ship_hold_bonus() && w<2){ t[n++]="\"THE HOLD IS FULL. SELL LOOT.\""; w++; } }
    // The last campaign needs five destroyed Tech Hives AND eight memories.
    // L on the galaxy map is available only after the first final-lair visit.
    switch(bolt_next_step()){
    case 0:
        t[n++]="\"THE DOOR IS THE WAY DOWN.\"";
        t[n++]="\"FOLLOW THE ARROW TO THE DUNGEON.\"";
        t[n++]="\"FREE YOUR FRIENDS. BEAT THE BOSS.\"";
        break;
    case 1:
        txt_copy(l1,sizeof l1,"\"THIS WORLD IS FREE. NEXT IS ");
        txt_append(l1,sizeof l1,tint_name[zone+1]);
        txt_append(l1,sizeof l1,".\"");
        t[n++]=l1;
        t[n++]=story_boss_aftermath[zone];
        t[n++]="\"AT YOUR SHIP, PICK AUTOPILOT.\"";
        if(zone>=1) t[n++]="\"OR GO DEEPER FOR A HARDER TIER.\"";
        break;
    case 2:
        t[n++]="\"THE ANT KING WAITS BELOW.\"";
        t[n++]="\"HE KNOWS WHERE THE CAPTIVES WERE TAKEN.\"";
        t[n++]="\"WE CAN BRING YOUR FRIENDS HOME.\"";
        break;
    case 3:
        t[n++]="\"THE KING IS GONE. THE MACHINE IS NOT.\"";
        t[n++]="\"LAUNCH INTO SPACE. STAY ALERT.\"";
        t[n++]="\"SOMETHING OUT THERE WILL FIND US.\"";
        break;
    case 4:
        t[n++]="\"THE BEAST'S FIVE HIVES KEEP IT ALIVE.\"";
        bolt_hive_hint(l1,sizeof l1);
        t[n++]=l1;
        t[n++]="\"RED STAR ON MAP. BEAT ITS OVERLORD.\"";
        t[n++]=data_cores<8 ? "\"OUTPOST CORES HOLD MY MEMORIES TOO.\"" : "\"MY NAME IS WHOLE. BREAK THE HIVES.\"";
        break;
    case 5:
        txt_copy(l1,sizeof l1,"\"HIVES DOWN. MY MEMORIES: ");
        txt_number(l1,sizeof l1,data_cores);
        txt_append(l1,sizeof l1,"/8.\"");
        t[n++]=l1;
        t[n++]="\"FIND THE RED OUTPOST HATCHES.\"";
        t[n++]="\"MY LAST CORE HOLDS THE HEART'S WORD.\"";
        break;
    case 6:
        t[n++]="\"FIVE HIVES DOWN. EIGHT MEMORIES WHOLE.\"";
        t[n++]="\"L ON THE GALAXY MAP: BEAST'S LAIR.\"";
        t[n++]="\"AIM FOR THE CORE. I KNOW THE WORD.\"";
        break;
    default:
        t[n++]="\"THE DAWN CAN FLY AGAIN. THANK YOU.\"";
        t[n++]="\"THE GALAXY STILL HOLDS NEW WORLDS.\"";
        t[n++]=bugs_freed ? "\"WE SAVED FRIENDS. WE CAN KEEP LOOKING.\"" :
                            "\"SOME CAGES ARE STILL OUT THERE. LET'S GO.\"";
        break;
    }
    // Make the companion's advice match the job the player actually took.
    // qhint lives until the card finishes; no new global RAM is needed.
    char qhint[48];
    if(q_type>0 && n<8){
        qhint[0]=0;
        if(q_done) scpy(qhint,"\"QUEST DONE. CLAIM YOUR REWARD AT THE SHIP.\"");
        else if(q_type!=Q_BRING && q_type!=Q_GOODS && !quest_home()){
            scpy(qhint,"\"QUEST: RETURN TO ");
            if(q_world==0 && q_zone>=0 && q_zone<6) scat(qhint,tint_name[q_zone]);
            else { scat(qhint,"WORLD "); ncat(qhint,(u16)q_world); }
            scat(qhint,".\"");
        }
        else if(q_type==Q_SHARDS){ scpy(qhint,"\"NEXT SHARD: DUNGEON FLOOR B"); ncat(qhint,q_floor-q_need+q_have+1); scat(qhint,".\""); }
        else if(q_type==Q_RESCUE){ scpy(qhint,"\"EXTRA CAGES WAIT ON FLOOR B"); ncat(qhint,q_floor); scat(qhint,".\""); }
        else if(q_type==Q_CHAMP){ scpy(qhint,"\"THE NAMED FOE WAITS ON FLOOR B"); ncat(qhint,q_floor); scat(qhint,".\""); }
        else if(q_type==Q_FETCH){ scpy(qhint,"\"THE LOST TREASURE LIES ON B"); ncat(qhint,q_floor); scat(qhint,".\""); }
        else if(q_type==Q_BOSS){ scpy(qhint,"\"ZONE BOSS ON FLOOR B"); ncat(qhint,q_floor); scat(qhint,".\""); }
        else if(q_type==Q_HUNT) scpy(qhint,"\"SLAY THE MONSTERS IN THIS WORLD.\"");
        else scpy(qhint,"\"THE SHIP BOARD WILL TAKE YOUR GOODS.\"");
        if(qhint[0]) t[n++]=qhint;
    }
    if(n<8 && have_bug[BUG_PILL] && gold<30)
        t[n++]="\"THE PILL BUG SAVED HIS LAST TEN GOLD FOR US.\"";
    if(data_cores>0 && n<8){ int k=data_cores-1; if(k>7) k=7;
        // Bound the recap even if a future writer lengthens a memory line:
        // the four-line recovery card can contain longer prose than this HUD.
        scpy(l2,"\"I REMEMBER: ");
        const char *m=bolt_mem[k][0]; int j=textlen(l2), cap=(int)sizeof l2-2;
        while(*m && j<cap) l2[j++]=*m++;
        if(*m && j>=3){ l2[j-3]='.'; l2[j-2]='.'; l2[j-1]='.'; }
        l2[j++]='"'; l2[j]=0; t[n++]=l2; }
    if(n<8){                                                                                    // a remark about where you are: the world, its traits, its weather and hour, its gravity and size
        const char *c[20]; int nc=0;
        if(!endless){ c[nc++]=bolt_zone[zone%6][0]; c[nc++]=bolt_zone[zone%6][1]; }
        else if(wd.cls<NPC){ c[nc++]=bolt_cls[wd.cls][0]; c[nc++]=bolt_cls[wd.cls][1]; }
        if(wd.weird){ c[nc++]="\"A WEIRD WORLD. KEEP YOUR EYES OPEN.\""; for(int k=0;k<wd.ntr && k<4;k++) c[nc++]=bolt_trait[wd.tr[k]%NMW]; }
        if(wd.hour==2) c[nc++]="\"IT IS DARK. STICK CLOSE. I HAVE A GLOW.\""; else if(wd.hour==1) c[nc++]="\"DUSK. THE SKY IS GOING PINK. NICE.\"";
        if(wd.weather==1) c[nc++]="\"THE RAIN IS TAPPING ON ME. I AM A DRUM.\""; else if(wd.weather==2) c[nc++]="\"SNOW ON MY LID. I AM A HAT RACK NOW.\"";
        else if(wd.weather==3) c[nc++]="\"DUST AGAIN. I WILL BE A COUCH SOON.\""; else if(wd.weather>=4) c[nc++]="\"EMBERS IN THE AIR. KEEP BEHIND ME.\"";
        if(wd.city) c[nc++]="\"A CITY! THE MARKET AND CANTINA AWAIT.\"";
        if(wd.sand) c[nc++]="\"SAND UNDERFOOT. WHEELS HATE IT.\""; else if(wd.snow) c[nc++]="\"SNOWY GROUND. MY TRACKS LOOK LIKE ART.\"";
        if(wd.grav>=3) c[nc++]="\"THE GRAVITY IS HEAVY. I FEEL IT IN MY AXLES.\""; else if(wd.grav==0) c[nc++]="\"LIGHT GRAVITY. I AM A BOUNCY TIN.\"";
        if(wd.psz<=1) c[nc++]="\"A SMALL WORLD. A LONG WALK IS A SHORT WALK.\""; else if(wd.psz>=4) c[nc++]="\"A HUGE WORLD. DO NOT WANDER OFF. OR DO.\"";
        if(wd.mood==MOOD_LOVE) c[nc++]="\"THE LOCALS LIKE US. SMILE BACK.\""; else if(wd.mood==MOOD_HATE) c[nc++]="\"THE LOCALS DO NOT LIKE US. SMILE ANYWAY.\"";
        if(wd.ruins) c[nc++]="\"THERE ARE RUINS HERE. THEY WANT A RIDDLE.\"";
        if(wd.fossils>=3) c[nc++]="\"BONES IN THE GROUND. DIG THEM UP. GOOD LOOT.\"";
        if(nc) t[n++]=c[(bolt_chat+(int)(wd.tseed&7))%nc]; }                                      // a different one each time you come back
    if(n<8) t[n++]=bolt_idle[(bolt_chat*13+data_cores*5+zone*3+(int)(wd.tseed&63))&63];        // and one of the 64 idle remarks (13 is odd: it visits all 64)
    bolt_chat++;
    bolt_card_x(pg,t,n,1);                                                                      // (his lines are long now: the face goes up in the title band)
}
// ---------------------------------------------------------------- story cards: a few short lines, then A
static void card_(volatile u16 *pg, const char *title, const char *const *ln, int n);
static void card(volatile u16 *pg, const char *title, const char *const *ln, int n){ int sh=shd_begin(); card_(sh?VISPG:pg,title,ln,n); shd_end(sh); }       // (steady: drawn on the hidden page, shown in the blank)
static void card_(volatile u16 *pg, const char *title, const char *const *ln, int n){
    int h=34+n*11+14, y0=88-h/2;
    ui_panel(pg,10,y0,220,h); rect(pg,12,y0+2,216,13,U_RAISE); rect(pg,12,y0+2,216,1,U_SHINE); rect(pg,12,y0+15,216,1,U_EDGE);   // a title band
    { int tw=textlen(title)*4; rect(pg,120-tw/2-8,y0+7,3,3,U_ACCENT); rect(pg,120+tw/2+5,y0+7,3,3,U_ACCENT); stext(pg,120-tw/2,y0+6,title,C_GOLD); }
    for(int i=0;i<n;i++) stext(pg,120-textlen(ln[i])*2,y0+21+i*11,ln[i],C_WHITE);
    wait_release();
    for(int t=0;;t++){ vsync(); read_keys(); if(HIT(K_A)||HIT(K_START)) break;
        if((t&31)==0){ rect(pg,96,y0+h-13,48,11,U_PANEL); if(t&32) ui_hints(pg,104,y0+h-10,"A: OK",C_WHITE,1); else ui_hints(pg,104,y0+h-10,"A: OK",U_SOFT,1); } }
    sfx(2); wait_release();
}
// ---------------------------------------------------------------- the colour picker: 16 presets, or mix your own with red, green and blue sliders
static void swatch(volatile u16 *pg, int x, int y, int w, int h, u16 c){ BG_PAL[239]=c; rect(pg,x,y,w,h,239); }      // one BG palette slot per swatch
static u16 pick_colour(volatile u16 *pg, const char *what, u16 cur){
    int sel=0, zone=0, dirty=1, r=cur&31, g=(cur>>5)&31, b=(cur>>10)&31, rep=0;                  // zone 0: presets, 1: sliders
    for(int i=0;i<NPRESET;i++) if(preset_col[i]==cur) sel=i;
    wait_release();
    while(1){
        u16 mix = zone ? (u16)(r|(g<<5)|(b<<10)) : preset_col[sel];
        if(dirty){ dirty=0; char t[40];
            panel(pg,12,20,216,136,what);
            text(pg,20,37,"PRESETS",C_GREY,1);
            for(int i=0;i<NPRESET;i++){ int x=20+(i&7)*14, y=46+(i>>3)*16; BG_PAL[224+i]=preset_col[i]; rect(pg,x,y,11,11,224+i);
                if(zone==0 && i==sel){ frame1(pg,x-2,y-2,15,15,C_GOLD); frame1(pg,x-1,y-1,13,13,0); } }
            text(pg,20,82,zone==0?preset_name[sel]:"CUSTOM MIX",C_WHITE,1);
            text(pg,140,37,"MIX YOUR OWN",C_GREY,1);
            static const char *const sl[3]={"RED","GREEN","BLUE"}; int vals[3]={r,g,b}; static const int sc[3]={C_RED,C_GREEN,C_CYAN};
            for(int k=0;k<3;k++){ int y=47+k*12; text(pg,140,y,sl[k],(zone==1&&sel==k)?C_WHITE:C_GREY,1); rect(pg,166,y+1,64,5,C_DGREY); rect(pg,166,y+1,vals[k]*2+2,5,sc[k]);
                if(zone==1&&sel==k){ rect(pg,166+vals[k]*2,y-1,3,9,C_WHITE); } }
            swatch(pg,140,84,88,22,mix); frame1(pg,140,84,88,22,6);
            scpy(t,"R"); ncat(t,r); scat(t," G"); ncat(t,g); scat(t," B"); ncat(t,b); text(pg,144,110,t,C_GREY,1);
            ctext(pg,120,126, zone==0 ? "LEFT/RIGHT/UP/DOWN: PICK   A: USE IT" : "LEFT/RIGHT: SLIDE   UP/DOWN: NEXT   A: USE IT",C_CYAN);
            ui_chint(pg,120,138,"START: SWITCH PRESETS / MIX    B: KEEP THE OLD ONE",C_DGREY);
        }
        vsync(); read_keys();
        if(HIT(K_START)){ zone^=1; if(zone==1){ r=mix&31; g=(mix>>5)&31; b=(mix>>10)&31; sel=0; } dirty=1; sfx(7); }
        if(zone==0){
            if(HIT(K_LEFT)){ sel=(sel+NPRESET-1)%NPRESET; dirty=1; sfx(7); } if(HIT(K_RIGHT)){ sel=(sel+1)%NPRESET; dirty=1; sfx(7); }
            if(HIT(K_UP)||HIT(K_DOWN)){ sel^=8; dirty=1; sfx(7); }
        } else {
            if(HIT(K_UP)){ sel=(sel+2)%3; dirty=1; } if(HIT(K_DOWN)){ sel=(sel+1)%3; dirty=1; }
            int d=0; if(HELD(K_LEFT)||HELD(K_RIGHT)){ rep++; if(rep==1 || (rep>12 && (rep&1))) d = HELD(K_RIGHT)?1:-1; } else rep=0;
            if(d){ int *v = sel==0?&r : sel==1?&g : &b; *v+=d; if(*v<0) *v=0; if(*v>31) *v=31; dirty=1; }
        }
        if(HIT(K_A)){ sfx(2); wait_release(); return mix; }
        if(HIT(K_B)){ wait_release(); return cur; }
    }
}
// ---------------------------------------------------------------- make your bug: parts, shapes and colours, with a live preview
// ---------------------------------------------------------------- the humanoid's look is saved on its own, next to the slot's other blocks (slot + 0xB40)
// (it used to sit at +0xA00, on top of the Technobeast's block: saving the look wiped the beast's progress. Old saves are still read from there.)
#define HUM_OFF 0xB40
typedef struct { u32 magic; u8 style, height, build, made; u16 col[NHC]; u16 pad; u32 sum; } HumSave;
_Static_assert(__builtin_offsetof(HumSave,sum)==sizeof(HumSave)-4, "HumSave: the sum must be the last 4 bytes");
_Static_assert(HUM_OFF+sizeof(HumSave) <= META_OFF, "the humanoid block must end before the play-time block");
static void hum_save(void){ HumSave s; memset(&s,0,sizeof s); s.magic=0x4D554846u; s.style=hum.style; s.height=hum.height; s.build=hum.build; s.made=hum.made; for(int i=0;i<NHC;i++) s.col[i]=hum.col[i];
    s.sum=fnv(&s,sizeof s-4); sram_write(slot_base(cur_slot)+HUM_OFF,&s,sizeof s); lookx_save(); }
static void hum_load(void){ HumSave s; sram_read(slot_base(cur_slot)+HUM_OFF,&s,sizeof s);
    if(s.magic!=0x4D554846u || s.sum!=fnv(&s,sizeof s-4)) sram_read(slot_base(cur_slot)+0xA00,&s,sizeof s);        // an older save kept it at +0xA00
    if(s.magic!=0x4D554846u || s.sum!=fnv(&s,sizeof s-4)){ hum.style=0; hum.height=3; hum.build=1; hum.made=0; return; }
    hum.style=s.style&1; hum.height=s.height%5; hum.build=s.build%3; hum.made=s.made; for(int i=0;i<NHC;i++) hum.col[i]=s.col[i]; }
// ---------------------------------------------------------------- the humanoid creator: shown when a weird world turns you into one, and at your ship's mirror
static void hum_palette(void); static int hum_oam(int slot, int cx, int feet, int z, int facing, int lean, int sq, int shr, int sw, int tool);
// ================================================================= THE CHARACTER CREATOR (one screen for bugs and humanoids)
// UP/DOWN pick a row. LEFT/RIGHT change it (colour rows browse the presets). A mixes your own colour or types the name.
// L locks a row. R builds a matching palette from the colour you're on. SELECT surprises you (locked rows stay).
// B steps back through your last 8 changes. START is done. Ready-made LOOKS give you a place to start.
typedef struct { const char *nm, *nm2; u8 kind, n; u8 *v; const char *const *opt; u16 *c; u8 *dep; const char *const *opt2; } CRow;     // kind 0 name, 1 looks, 2 choice, 3 colour. opt2: a furry's names
typedef struct { const char *nm; u8 style, height, build, hair, face, beard, top, bot, shoes, hat, back; u16 col[9]; } CHumP;   // skin, hair, shoes, shirt, pants, belt, eyes, hat, back
typedef struct { const char *nm; u8 shell, shape, fin, pat, eye, mouth, ant, legs, legst, horn, wings, tail, hat; u16 col[10]; u8 orn; } CBugP;   // shell, head, eye, antenna, legs, marks, horn, wings, hat, outline
#define NCHP 16
static const CHumP cc_hp[NCHP]={
 {"EXPLORER",0,3,1, 0,0,0,4,0,1,6,3, {C15(224,172,130),C15(90,56,30),C15(100,70,40),C15(80,130,70),C15(120,100,70),C15(170,130,50),C15(60,120,60),C15(140,90,40),C15(90,120,60)}},
 {"KNIGHT",0,3,2, 0,4,3,8,0,1,7,1, {C15(235,190,150),C15(200,200,215),C15(70,70,80),C15(150,155,175),C15(60,65,90),C15(220,170,40),C15(70,110,200),C15(170,175,195),C15(190,40,50)}},
 {"ROGUE",0,2,0, 3,7,1,5,0,1,0,4, {C15(200,150,110),C15(30,28,36),C15(30,28,30),C15(60,50,70),C15(40,36,48),C15(150,40,50),C15(220,180,40),C15(60,50,70),C15(150,40,50)}},
 {"MAGE",0,2,0, 3,0,3,6,0,4,3,1, {C15(240,205,175),C15(235,235,245),C15(90,60,120),C15(110,60,180),C15(70,40,120),C15(250,220,60),C15(120,200,250),C15(90,50,170),C15(60,30,110)}},
 {"PUNK",0,1,1, 5,6,0,2,4,2,0,0, {C15(230,180,150),C15(240,100,180),C15(20,20,28),C15(30,30,36),C15(60,90,150),C15(250,220,60),C15(100,240,160),C15(30,30,36),C15(30,30,36)}},
 {"SPACER",0,3,1, 0,0,0,0,0,1,7,5, {C15(200,160,130),C15(50,40,30),C15(200,200,215),C15(240,240,250),C15(230,230,240),C15(240,130,30),C15(70,150,230),C15(240,240,250),C15(150,155,175)}},
 {"FOX",1,2,1, 8,2,0,4,5,3,0,4, {C15(230,120,40),C15(250,240,230),C15(250,240,230),C15(60,100,170),C15(70,70,90),C15(220,170,40),C15(40,40,50),C15(60,100,170),C15(220,60,60)}},
 {"WOLF",1,3,2, 0,4,5,9,0,1,0,0, {C15(120,126,140),C15(70,74,86),C15(220,222,230),C15(150,50,50),C15(50,50,60),C15(190,150,60),C15(240,200,60),C15(80,80,90),C15(80,80,90)}},
 {"BUNNY",1,1,0, 3,1,1,7,5,3,9,0, {C15(245,240,245),C15(250,170,200),C15(250,200,215),C15(240,130,180),C15(110,150,230),C15(250,230,120),C15(200,60,100),C15(250,120,170),C15(250,230,120)}},
 {"SPRITE",0,0,0, 7,2,1,7,5,4,10,2, {C15(250,220,200),C15(120,230,140),C15(250,250,120),C15(250,150,90),C15(90,190,170),C15(250,250,250),C15(120,60,200),C15(250,240,120),C15(200,240,255)}},
 {"ROYAL",0,3,1, 6,0,0,6,0,0,4,1, {C15(150,100,70),C15(30,24,20),C15(120,40,40),C15(120,40,150),C15(80,30,100),C15(250,210,60),C15(60,40,20),C15(250,210,60),C15(180,30,40)}},
 {"PIRATE",0,3,1, 3,7,3,9,3,1,2,0, {C15(220,170,130),C15(60,30,20),C15(40,30,20),C15(240,240,240),C15(60,60,90),C15(170,40,40),C15(40,30,20),C15(30,30,30),C15(170,40,40)}},
 {"ATHLETE",0,3,1, 4,0,1,2,1,2,8,0, {C15(190,130,90),C15(240,200,80),C15(240,80,60),C15(40,120,230),C15(30,30,40),C15(240,240,240),C15(60,120,60),C15(240,80,60),C15(40,120,230)}},
 {"CAT",1,1,0, 4,1,0,1,1,3,0,0, {C15(60,60,70),C15(60,60,70),C15(250,190,200),C15(240,200,60),C15(60,90,160),C15(240,240,240),C15(120,230,90),C15(240,200,60),C15(60,90,160)}},
 {"BEAR",1,4,2, 7,0,0,3,5,3,0,0, {C15(130,90,50),C15(110,70,40),C15(70,50,30),C15(200,60,60),C15(110,70,40),C15(240,200,80),C15(30,20,10),C15(200,60,60),C15(200,60,60)}},
 {"ANGEL",0,2,0, 9,2,1,6,0,4,10,2, {C15(250,225,200),C15(250,230,140),C15(230,200,150),C15(250,250,255),C15(240,240,250),C15(250,220,100),C15(100,160,240),C15(250,230,120),C15(250,250,255)}}};
#define NCBP 21
static const CBugP cc_bp[NCBP]={
 {"CLASSIC",1,0,0,0,0,0,0,1,0,0,0,0,0, {C15(92,108,148),C15(70,84,120),C15(240,240,250),C15(14,16,28),C15(60,70,100),C15(200,200,215),C15(220,170,40),C15(190,225,255),C15(210,60,70),C15(14,16,28)}},
 {"LADYBUG",0,1,0,2,1,1,0,1,0,0,2,0,0, {C15(210,40,50),C15(20,20,28),C15(240,240,250),C15(20,20,28),C15(30,30,40),C15(20,20,28),C15(220,170,40),C15(230,235,255),C15(210,60,70),C15(14,14,20)}},
 {"WASP",2,0,0,1,0,2,1,1,0,0,1,1,0, {C15(250,210,50),C15(30,28,24),C15(230,60,40),C15(30,28,24),C15(40,36,30),C15(30,28,24),C15(220,170,40),C15(220,240,255),C15(30,28,24),C15(20,18,14)}},
 {"STAG",2,0,2,0,0,3,2,2,1,0,0,0,0, {C15(110,60,30),C15(70,40,20),C15(240,240,250),C15(40,24,12),C15(80,44,22),C15(150,100,50),C15(220,180,90),C15(200,180,150),C15(150,100,50),C15(30,16,8)}},
 {"FIREFLY",2,0,1,3,5,0,1,1,0,0,1,0,0, {C15(40,36,60),C15(250,150,40),C15(255,255,200),C15(250,150,40),C15(60,50,80),C15(250,230,70),C15(220,170,40),C15(255,250,190),C15(250,150,40),C15(14,12,24)}},
 {"MOTH",1,0,1,8,1,0,3,0,2,0,3,0,0, {C15(210,200,215),C15(120,100,130),C15(40,30,50),C15(240,220,250),C15(150,130,170),C15(150,130,170),C15(220,170,40),C15(200,190,170),C15(150,130,170),C15(50,40,60)}},
 {"BUTTERFLY",0,0,3,0,1,1,4,1,0,0,3,0,0, {C15(40,40,60),C15(30,30,40),C15(240,240,250),C15(30,30,40),C15(30,30,40),C15(250,250,250),C15(220,170,40),C15(250,140,40),C15(210,60,70),C15(14,14,20)}},
 {"RHINO",2,1,2,0,0,0,1,1,1,3,0,0,0, {C15(90,60,40),C15(60,40,26),C15(240,240,250),C15(40,26,16),C15(60,40,26),C15(150,110,80),C15(170,120,70),C15(200,180,150),C15(150,110,80),C15(24,14,8)}},
 {"UNICORN",1,0,3,11,5,1,0,1,0,4,5,3,0, {C15(245,245,255),C15(250,220,235),C15(120,90,220),C15(250,180,220),C15(240,200,230),C15(250,160,210),C15(250,220,120),C15(200,230,255),C15(250,160,210),C15(120,90,160)}},
 {"KNIGHT",1,1,2,0,4,2,1,1,3,0,0,0,10, {C15(170,175,195),C15(120,125,145),C15(250,250,250),C15(40,40,50),C15(80,80,95),C15(190,40,50),C15(220,170,40),C15(190,225,255),C15(200,200,215),C15(20,20,30)}},
 {"PIRATE",1,0,0,1,7,1,2,1,3,0,0,4,2, {C15(240,240,240),C15(210,170,130),C15(250,250,250),C15(40,30,20),C15(40,30,20),C15(190,40,40),C15(220,170,40),C15(190,225,255),C15(30,30,30),C15(20,14,10)}},
 {"ROYAL",1,0,3,9,1,1,4,1,0,0,0,0,4, {C15(120,40,150),C15(250,210,170),C15(60,40,20),C15(250,210,60),C15(80,30,100),C15(250,210,60),C15(250,210,60),C15(190,225,255),C15(250,210,60),C15(40,14,50)}},
 {"PARTY",0,0,0,6,2,1,5,1,0,0,1,0,5, {C15(80,200,240),C15(250,200,90),C15(250,250,250),C15(240,80,160),C15(80,90,200),C15(250,240,80),C15(220,170,40),C15(250,160,220),C15(240,80,160),C15(20,20,40)}},
 {"CHEF",1,0,1,0,0,1,0,1,0,0,0,0,9, {C15(240,140,60),C15(250,210,170),C15(40,30,20),C15(40,30,20),C15(60,40,30),C15(250,250,250),C15(220,170,40),C15(190,225,255),C15(250,250,250),C15(40,26,16)}},
 {"DEMON",2,3,2,8,4,4,6,2,2,2,4,1,0, {C15(40,20,30),C15(200,40,40),C15(250,220,60),C15(200,40,40),C15(40,20,30),C15(200,40,40),C15(240,230,210),C15(120,30,40),C15(200,40,40),C15(10,4,8)}},
 {"GHOST",1,1,1,0,6,0,7,0,0,0,5,0,7, {C15(220,225,240),C15(245,245,255),C15(90,100,200),C15(245,245,255),C15(200,200,220),C15(245,245,255),C15(220,170,40),C15(220,235,255),C15(250,230,120),C15(120,130,170)}},
 {"ROBOT",1,2,2,4,7,2,4,2,1,0,0,0,10, {C15(150,160,170),C15(110,120,130),C15(80,240,250),C15(80,240,250),C15(90,95,105),C15(80,240,250),C15(220,170,40),C15(190,225,255),C15(170,175,185),C15(30,34,40)}},
 {"VIKING",2,4,0,3,4,0,1,2,3,0,0,0,11, {C15(150,90,50),C15(240,200,120),C15(70,120,200),C15(120,80,40),C15(100,70,40),C15(220,200,120),C15(240,230,210),C15(190,225,255),C15(170,175,195),C15(40,24,10)}},
 {"DRAGON",2,3,2,0,4,4,5,2,2,7,6,6,0, {C15(50,140,70),C15(40,110,60),C15(250,220,60),C15(40,110,60),C15(30,90,50),C15(230,120,40),C15(230,210,150),C15(220,90,50),C15(210,60,70),C15(14,30,16)}, 0},
 {"ANGEL",1,1,3,0,3,1,3,1,0,0,7,0,15, {C15(245,245,255),C15(255,235,215),C15(110,150,230),C15(255,255,255),C15(230,230,245),C15(250,220,120),C15(250,220,120),C15(255,255,255),C15(250,210,70),C15(150,150,180)}, 1},
 {"WIZARD",1,0,1,6,1,1,1,1,0,0,0,5,12, {C15(90,70,170),C15(240,200,160),C15(250,250,250),C15(230,230,240),C15(60,40,110),C15(250,220,60),C15(250,220,60),C15(190,225,255),C15(110,60,190),C15(30,20,60)}, 4}};
static void cc_hsv(u16 c, int *h, int *s, int *v){
    int r=(c&31)<<3, g=((c>>5)&31)<<3, b=((c>>10)&31)<<3, mx=r>g?r:g, mn=r<g?r:g; if(b>mx) mx=b; if(b<mn) mn=b;
    int d=mx-mn, hh=0; *v=mx; *s=mx?d*255/mx:0;
    if(d){ if(mx==r) hh=60*(g-b)/d; else if(mx==g) hh=120+60*(b-r)/d; else hh=240+60*(r-g)/d; if(hh<0) hh+=360; } *h=hh; }
static u16 cc_rgb(int h, int s, int v){
    h%=360; if(h<0) h+=360; if(s>255) s=255; if(v>255) v=255;
    int i=h/60, f=(h%60)*255/60, p=v*(255-s)/255, q=v*(255-s*f/255)/255, t=v*(255-s*(255-f)/255)/255, r, g, b;
    switch(i){ case 0: r=v;g=t;b=p; break; case 1: r=q;g=v;b=p; break; case 2: r=p;g=v;b=t; break; case 3: r=p;g=q;b=v; break; case 4: r=t;g=p;b=v; break; default: r=v;g=p;b=q; }
    return (u16)((r>>3)|((g>>3)<<5)|((b>>3)<<10)); }
static const char *const cc_sch_nm[9]={"ANALOGOUS","COMPLEMENT","TRIAD","SPLIT","MONO","PASTEL","NEON","EARTH","NIGHT"};
static const s16 cc_dh[9][6]={{30,-30,60,-60,15,-15},{180,0,180,0,180,0},{120,240,120,240,0,180},{150,210,150,210,180,0},{0,0,0,0,0,0},{0,40,80,120,200,300},{0,60,120,180,240,300},{25,35,95,15,45,200},{250,270,230,300,210,50}};
static const u8 cc_ss[9][6]={{200,200,170,170,220,220},{210,160,230,120,190,255},{220,220,170,170,255,140},{200,220,180,160,230,120},{230,200,170,140,110,80},{70,80,60,70,90,60},{255,255,255,255,255,255},{160,140,120,180,100,70},{200,180,220,150,240,200}};
static const u8 cc_vv[9][6]={{210,160,230,140,190,120},{220,150,120,230,170,90},{220,200,150,130,100,240},{220,150,230,120,190,90},{90,130,170,210,240,255},{250,245,250,240,250,245},{255,255,255,255,255,255},{110,150,130,90,190,160},{60,90,50,110,70,230}};
static int cc_pidx(u16 c){ for(int i=0;i<NPRESET;i++) if(preset_col[i]==c) return i; return -1; }
static void cc_scheme(const CRow *R, int nr, int a, u32 lock, int sch){        // paint every unlocked colour row to go with the colour in row a
    int h0,s0,v0; cc_hsv(*R[a].c,&h0,&s0,&v0); int k=0;
    for(int i=0;i<nr;i++) if(R[i].kind==3 && i!=a && !((lock>>i)&1)){ int sl=k%6; k++;
        *R[i].c = cc_rgb(sch>=7 ? cc_dh[sch][sl] : h0+cc_dh[sch][sl], cc_ss[sch][sl], cc_vv[sch][sl]); } }
static void cc_set8(const CRow *R, int nr, u32 lock, u8 *p, int val){ for(int i=0;i<nr;i++) if(R[i].v==p){ if(!((lock>>i)&1)) *p=(u8)val; return; } *p=(u8)val; }
static void cc_set16(const CRow *R, int nr, u32 lock, u16 *p, u16 val){ for(int i=0;i<nr;i++) if(R[i].c==p){ if(!((lock>>i)&1)) *p=val; return; } *p=val; }
static void cc_name(volatile u16 *pg, char *nm){
    char b[9]; scpy(b,nm); int n=textlen(b), cur=0, t=0; if(n<1){ scpy(b,"PIP"); n=3; }
    oam_hide_all(); oam_flush(); wait_release();
    while(1){
        box(pg,36,52,168,56); rect(pg,37,53,166,12,6); ctext(pg,120,56,"WHAT IS YOUR NAME?",C_GOLD);
        for(int k=0;k<8;k++){ char ch[2]={ k<n?b[k]:'_',0 }; int c = k==cur ? C_GOLD : k<n ? C_WHITE : C_DGREY; text(pg,80+k*10,72,ch,c,2); if(k==cur && (t&16)) rect(pg,80+k*10,89,8,1,C_GOLD); }
        ui_chint(pg,120,94,"UP/DOWN: LETTER   LEFT/RIGHT: MOVE   A: OK",C_GREY);
        vsync(); read_keys(); t++;
        if(HIT(K_UP)||HIT(K_DOWN)){ if(cur>=n){ b[cur]='A'; n=cur+1; b[n]=0; } else { char c=b[cur]; c = HIT(K_UP) ? (c=='Z'?' ':c==' '?'A':c+1) : (c=='A'?' ':c==' '?'Z':c-1); b[cur]=c; } sfx(7); }
        if(HIT(K_RIGHT) && cur<7){ cur++; if(cur>=n){ b[cur]='A'; n=cur+1; b[n]=0; } }
        if(HIT(K_LEFT) && cur>0) cur--;
        if(HIT(K_A)||HIT(K_B)||HIT(K_START)){ while(n>0 && b[n-1]==' ') n--; b[n]=0; if(n==0){ scpy(b,"PIP"); } scpy(nm,b); sfx(2); wait_release(); return; }
    }
}
static int wrap_text(volatile u16 *pg, int x, int y, int maxc, const char *s, int col, int maxl);
typedef struct { BugLook l; BugX b; Hum h; HumX x; } CCSnap;                      // everything the creator can change (for undo)
static void cc_take(CCSnap *s){ s->l=look; s->b=bugx; s->h=hum; s->x=humx; }
static void cc_put(const CCSnap *s){ look=s->l; bugx=s->b; hum=s->h; humx=s->x; }
// ---- MY LOOKS: three humanoid looks you can save and bring back (own guarded block in the slot, just after the look block)
typedef struct { u8 part[8]; u8 body; u8 pad; u16 col[9]; } HLook;                      // hair, face, mouth, top, bottom, shoes, hat, back; body: bit 7 = used, then style, height, build
typedef struct { u16 magic; HLook s[3]; u16 sum; } LooksSave;
_Static_assert(SLK_OFF+sizeof(LooksSave) <= 0xB00, "MY LOOKS must end before the trophies");
static void lk_load(LooksSave *L){ sram_read(slot_base(cur_slot)+SLK_OFF,L,sizeof *L); if(L->magic!=0x4B4Cu || L->sum!=(u16)fnv(L,sizeof *L-2)){ memset(L,0,sizeof *L); L->magic=0x4B4Cu; } }
static void lk_store(LooksSave *L){ L->sum=(u16)fnv(L,sizeof *L-2); sram_write(slot_base(cur_slot)+SLK_OFF,L,sizeof *L); }
static void lk_pack(HLook *h){ memset(h,0,sizeof *h); h->part[0]=humx.hair; h->part[1]=humx.face; h->part[2]=humx.beard; h->part[3]=humx.top; h->part[4]=humx.bot; h->part[5]=humx.shoes; h->part[6]=humx.hat; h->part[7]=humx.back;
    h->body=(u8)(0x80|(hum.style&1)|((hum.height%5)<<1)|((hum.build%3)<<4)); for(int k=0;k<7;k++) h->col[k]=hum.col[k]; h->col[7]=humx.c_hat; h->col[8]=humx.c_back; }
static void lk_unpack(const HLook *h){ humx.hair=h->part[0]%14; humx.face=h->part[1]%12; humx.beard=h->part[2]%8; humx.top=h->part[3]%14; humx.bot=h->part[4]%8; humx.shoes=h->part[5]%7; humx.hat=h->part[6]%18; humx.back=h->part[7]%9;
    hum.style=h->body&1; hum.height=((h->body>>1)&7)%5; hum.build=((h->body>>4)&3)%3; for(int k=0;k<7;k++) hum.col[k]=h->col[k]; humx.c_hat=h->col[7]; humx.c_back=h->col[8]; }
static const u8 cc_posef[4]={0,1,3,5}; static const char *const cc_posen[4]={"STAND","WALK","SWING","HURT"};
static int cc_run(volatile u16 *pg, int human, int first){
    static const char *const body_n[2]={"HUMAN","FURRY"}, *const ht_n[5]={"TINY","SHORT","AVERAGE","TALL","TOWERING"}, *const bd_n[3]={"SLIM","NORMAL","BROAD"},
        *const hair_n[14]={"SHORT","BALD","SPIKY","LONG","PONYTAIL","MOHAWK","AFRO","BUN","BOB","CURLY","SIDE PART","DREADS","PIGTAILS","MESSY"}, *const ears_n[14]={"POINTY","ROUND","FLOPPY","BUNNY","CAT","HORNS","FLUFFY","BEAR","LONG","NONE","ELF","LOP","ANTLERS","TUFTED"},
        *const face_n[12]={"DOTS","BIG","HAPPY","SLEEPY","ANGRY","GLASSES","SHADES","EYEPATCH","WINK","SURPRISED","SCARRED","VISOR"}, *const beard_n[8]={"NONE","SMILE","MOUSTACHE","BEARD","GOATEE","FANGS","LONG BEARD","STUBBLE"},
        *const top_n[14]={"SHIRT","T-SHIRT","TANK TOP","VEST","JACKET","HOODIE","ROBE","DRESS","ARMOUR","STRIPES","TUNIC","DUNGAREES","COAT","SPACESUIT"}, *const bot_n[8]={"TROUSERS","SHORTS","SKIRT","BAGGY","STRIPED","NONE","CAPRI","RAGGED"},
        *const shoe_n[7]={"SHOES","BOOTS","TRAINERS","BARE FEET","SANDALS","GREAVES","SOCKS"}, *const hhat_n[18]={"NONE","CAP","TOP HAT","WIZARD","CROWN","BEANIE","COWBOY","HELMET","HEADBAND","BOW","HALO","PARTY HAT","FEATHER","GOGGLES","HORNED","PIRATE","CHEF","ANTENNAE"},
        *const back_n[9]={"NONE","CAPE","WINGS","BACKPACK","SCARF","JETPACK","QUIVER","SWORD","BEDROLL"},
        *const shell_n[3]={"SHORT","NORMAL","LONG"}, *const shape_n[5]={"ROUND","DOME","FLAT","SPIKY","HUMPED"}, *const fin_n[4]={"SHINY","MATTE","METAL","PEARL"},
        *const pat_n[12]={"PLAIN","STRIPED","SPOTTED","BANDED","CHECKED","ZIGZAG","DOTTED","DIAMONDS","TIGER","HALVES","SPECKLED","RINGS"},
        *const eye_n[8]={"SMALL","BIG","GOOGLY","SLEEPY","ANGRY","STARRY","ONE BIG EYE","SHADES"}, *const mouth_n[6]={"NONE","SMILE","JAWS","PINCERS","FANGS","TONGUE"},
        *const ant_n[8]={"CURLED","STRAIGHT","DROOPY","FEATHERY","CLUBBED","ZIGZAG","LONG WHIPS","NONE"}, *const legs_n[3]={"FOUR","SIX","EIGHT"}, *const legst_n[4]={"THIN","CHUNKY","HAIRY","BOOTS"},
        *const horn_n[10]={"NONE","HORN","TWIN HORNS","RHINO","UNICORN","ANTLERS","BULL","BLADE","TRIDENT","CURLED"}, *const wing_n[9]={"NONE","LITTLE","BEETLE","BUTTERFLY","BAT","FAIRY","DRAGON","ANGEL","DRAGONFLY"}, *const tail_n[8]={"NONE","STINGER","SPIKES","CURLY","LONG","FLUFFY","FAN","CLUB"},
        *const hat_n[16]={"NONE","CAP","TOP HAT","BOW","CROWN","PARTY HAT","FLOWER","HALO","BEANIE","CHEF","HELMET","VIKING","WIZARD","COWBOY","PIRATE","TIARA"},
        *const orn_n[8]={"NONE","GEM","SAIL","FLAG","MUSHROOM","CANDLE","FLOWERS","SPROUT"};
    static const CRow rows_h[]={ {"NAME",0,0,0,0,0,0,0,0}, {"LOOKS",0,1,0,0,0,0,0,0},
        {"MY LOOKS",0,5,0,0,0,0,0,0},
        {"CALLING",0,4,0,0,0,0,0,0}, {"BODY",0,2,2,&hum.style,body_n,0,0,0}, {"HEIGHT",0,2,5,&hum.height,ht_n,0,0,0}, {"BUILD",0,2,3,&hum.build,bd_n,0,0,0},
        {"HAIR","EARS",2,14,&humx.hair,hair_n,0,0,ears_n}, {"FACE",0,2,12,&humx.face,face_n,0,0,0}, {"MOUTH",0,2,8,&humx.beard,beard_n,0,0,0},
        {"TOP",0,2,14,&humx.top,top_n,0,0,0}, {"BOTTOM",0,2,8,&humx.bot,bot_n,0,0,0}, {"SHOES","FEET",2,7,&humx.shoes,shoe_n,0,0,0}, {"HAT",0,2,18,&humx.hat,hhat_n,0,0,0}, {"BACK",0,2,9,&humx.back,back_n,0,0,0},
        {"SKIN","FUR",3,0,0,0,&hum.col[HC_SKIN],0,0}, {"HAIR","EARS+TAIL",3,0,0,0,&hum.col[HC_HAIR],0,0}, {"SHOES","MUZZLE",3,0,0,0,&hum.col[HC_ACC],0,0},
        {"SHIRT",0,3,0,0,0,&hum.col[HC_SHIRT],0,0}, {"PANTS",0,3,0,0,0,&hum.col[HC_PANTS],0,0}, {"BELT",0,3,0,0,0,&hum.col[HC_BELT],0,0}, {"EYES",0,3,0,0,0,&hum.col[HC_EYES],0,0},
        {"HAT COL",0,3,0,0,0,&humx.c_hat,&humx.hat,0}, {"BACK COL",0,3,0,0,0,&humx.c_back,&humx.back,0},
    };
    static const CRow rows_b[]={ {"NAME",0,0,0,0,0,0,0,0}, {"LOOKS",0,1,0,0,0,0,0,0},
        {"LENGTH",0,2,3,&look.shell,shell_n,0,0,0}, {"SHAPE",0,2,5,&bugx.shape,shape_n,0,0,0}, {"FINISH",0,2,4,&bugx.finish,fin_n,0,0,0}, {"PATTERN",0,2,12,&look.pat,pat_n,0,0,0},
        {"EYES",0,2,8,&look.eye,eye_n,0,0,0}, {"MOUTH",0,2,6,&bugx.mouth,mouth_n,0,0,0}, {"ANTENNAE",0,2,8,&look.ant,ant_n,0,0,0}, {"LEGS",0,2,3,&look.legs,legs_n,0,0,0}, {"LEG STYLE",0,2,4,&bugx.legst,legst_n,0,0,0},
        {"HORN",0,2,10,&look.horn,horn_n,0,0,0}, {"WINGS",0,2,9,&bugx.wings,wing_n,0,0,0}, {"TAIL",0,2,8,&bugx.tail,tail_n,0,0,0}, {"HAT",0,2,16,&bugx.hat,hat_n,0,0,0}, {"ORNAMENT",0,2,8,&bugx.x0,orn_n,0,0,0},
        {"SHELL",0,3,0,0,0,&look.col[LC_SHELL],0,0}, {"MARKINGS",0,3,0,0,0,&look.col[LC_MARK],&look.pat,0}, {"HEAD",0,3,0,0,0,&look.col[LC_HEAD],0,0},
        {"EYE COL",0,3,0,0,0,&look.col[LC_EYE],0,0}, {"ANT COL",0,3,0,0,0,&look.col[LC_ANT],0,0}, {"LEG COL",0,3,0,0,0,&look.col[LC_LEGS],0,0}, {"HORN COL",0,3,0,0,0,&look.col[LC_HORN],0,0},
        {"WING COL",0,3,0,0,0,&look.col[LC_WING],&bugx.wings,0}, {"HAT COL",0,3,0,0,0,&bugx.c_hat,0,0}, {"OUTLINE",0,3,0,0,0,&bugx.c_line,0,0},
    };
    const CRow *R = human ? rows_h : rows_b; const int nr = human ? (int)(sizeof rows_h/sizeof rows_h[0]) : (int)(sizeof rows_b/sizeof rows_b[0]);
    int np = human ? NCHP : NCBP;
    char nm[9]; scpy(nm,look.name); if(textlen(nm)<1) scpy(nm,"PIP");
    EW static CCSnap before, hist[8]; char bnm[9]; cc_take(&before); scpy(bnm,nm);
    char hnm[8][9]; int hn=0, hp=0;
    #define PUSH() do{ cc_take(&hist[hp]); scpy(hnm[hp],nm); hp=(hp+1)&7; if(hn<8) hn++; }while(0)
    #define APPLY() do{ if(human){ hum_palette(); hum_build(); } else bug_build(); }while(0)
    int tn[5]; u8 tr[5][8];                                                  // the five sections of the creator, and which rows sit on each
    { static const u8 tb_h[24]={0,0,0,0,0,0,0, 1,1,1, 2,2,2, 1,2, 3,3,3, 4,4,4, 3, 4,4}, tb_b[26]={0,0,0,0,0,0, 1,1,1, 2,2, 1, 2,2, 1,1, 3,3,3,3, 4,4,4,4,4, 3};
      for(int k=0;k<5;k++) tn[k]=0; for(int i=0;i<nr;i++){ int k = i<(human?24:26) ? (human?tb_h[i]:tb_b[i]) : 4; if(tn[k]<8) tr[k][tn[k]++]=(u8)i; } }
    static const char *const tab_h[5]={"BODY","HEAD","DRESS","SKIN","DYES"}, *const tab_b[5]={"BODY","FACE","LIMBS","PAINT","TRIM"};
    const char *const *tabs = human ? tab_h : tab_b;
    int tab=0, trow[5]={0,0,0,0,0}, sel=0, dirty=1, t=0, pi=-1, sch=-1, rep=0, note_t=0, selp=0, selused=0; u32 lock=0; char note[48]; note[0]=0;
    int face_ov=0, pose_ov=0, ov_t=0, msl=0, clip_ok=0; u16 clip=0; LooksSave mls; if(human) lk_load(&mls);      // the preview's turn and pose (hold SELECT), MY LOOKS, a colour to copy
    wait_release(); oam_hide_all(); oam_flush();
    if(human){ if(!hum.made) hum_from_look(); hum.made=1; hum_palette(); hum_build(); } else bug_build();
    while(1){
        sel=tr[tab][trow[tab]]; const CRow *cr=&R[sel]; int on=!cr->dep || *cr->dep;
        if(dirty){ dirty=0; char b[44];
            panel(pg,4,20,232,128, human ? (first?"YOU ARE A HUMANOID NOW":"THE MIRROR: HUMANOID") : (first?"MAKE YOUR BUG":"THE MIRROR"));
            for(int k=0;k<5;k++){ int x=8+k*22; if(k==tab) ui_sel(pg,x,36,21,11,U_SEL); ctext(pg,x+10,39,tabs[k],k==tab?C_WHITE:C_GREY); }
            rect(pg,8,48,112,1,U_RAISE);
            for(int j=0;j<tn[tab];j++){ int i=tr[tab][j], y=52+j*11, sl=(j==trow[tab]); const CRow *r=&R[i]; int ron=!r->dep || *r->dep;
                if(sl) ui_sel(pg,8,y-2,112,11,U_SEL);
                text(pg,14,y,(human&&hum.style&&r->nm2)?r->nm2:r->nm, sl?C_WHITE:ron?C_GREY:C_DGREY,1);
                int vc = sl?C_GOLD:C_GREY;
                if(r->kind==0) text(pg,58,y,nm,vc,1);
                else if(r->kind==1){ scpy(b,"<"); scat(b, pi>=0 ? (human?cc_hp[pi].nm:cc_bp[pi].nm) : "READY-MADE"); scat(b,">"); b[15]=0; text(pg,58,y,b,vc,1); }
                else if(r->kind==2){ scpy(b,"<"); scat(b,(human&&hum.style&&r->opt2)?r->opt2[*r->v%r->n]:r->opt[*r->v%r->n]); scat(b,">"); b[15]=0; text(pg,58,y,b,ron?vc:C_DGREY,1); }
                else if(r->kind==4){ scpy(b,"<"); scat(b,cal_name[hum_calling()]); scat(b,">"); text(pg,58,y,b,vc,1); }
                else if(r->kind==5){ scpy(b,"<"); scat(b,msl<3?"LOAD ":"SAVE "); ncat(b,msl%3+1); if(msl<3 && !(mls.s[msl].body&0x80)) scat(b," -"); scat(b,">"); text(pg,58,y,b,vc,1); }
                else if(ron){ BG_PAL[224+j]=*r->c; rect(pg,58,y-1,24,8,224+j); frame1(pg,58,y-1,24,8,sl?C_WHITE:C_DGREY); int pc=cc_pidx(*r->c); text(pg,86,y,pc>=0?preset_name[pc]:"CUSTOM",sl?C_WHITE:C_GREY,1); }
                else text(pg,58,y,"(OFF)",C_DGREY,1);
                if((lock>>i)&1) rect(pg,112,y+1,5,5,C_GOLD); }
            ui_well(pg,124,36,108,64);                                                           // the live preview, framed like the ship's
            for(int k=0;k<14;k++) pix(pg,127+((k*37)%102),39+((k*53)%58),(k&3)?U_RAISE:U_SOFT);
            if(human) for(int k=0;k<5;k++) rect(pg,127,92-k*12,4,2,k==hum.height?C_GOLD:C_DGREY);
            if(selp){ text(pg,128,39,"A: LOCK  B: MATCH",C_CYAN,1); text(pg,128,47,"L/R: COPY/PASTE COLOUR",C_CYAN,1); text(pg,128,55,"<>: TURN   ^v: POSE",C_CYAN,1); } else text(pg,128,39,"HOLD SEL: MORE",U_RAISE,1);
            ctext(pg,178,103,nm,C_GOLD);
            { int nc=0; for(int i=0;i<nr;i++) if(R[i].kind==3 && (!R[i].dep || *R[i].dep) && nc<10){ BG_PAL[232+nc]=*R[i].c; rect(pg,127+nc*10,113,9,5,232+nc); nc++; } }     // every colour at a glance
            if(human){ int cl=hum_calling(); txt_copy(b,sizeof b,cal_name[cl]); txt_append(b,sizeof b,": "); txt_append(b,sizeof b,cal_fx[cl]); ctext(pg,178,122,b,cl==CAL_NONE?C_DGREY:C_GOLD); }
            else { int nl=0; for(int i=0;i<nr;i++) nl+=(lock>>i)&1; if(nl){ scpy(b,""); ncat(b,nl); scat(b," LOCKED"); ctext(pg,178,122,b,C_GOLD); } else if(first) ctext(pg,178,122,"CHANGE IT AT YOUR MIRROR",C_DGREY); }
            if(hn){ scpy(b,"B: UNDO ("); ncat(b,hn); scat(b,")"); } else scpy(b, first ? "B: CANCEL" : "B: BACK");
            ui_lhint(pg,127,131,b,C_GREY);
            { char ds[44]; const char *dn=(human&&hum.style&&cr->nm2)?cr->nm2:cr->nm;
              if(note_t) wrap_text(pg,10,129,28,note,C_GOLD,2);
              else { if(cr->kind==0) txt_copy(ds,sizeof ds,"A: TYPE A NAME. UP TO 8 LETTERS"); else if(cr->kind==1) txt_copy(ds,sizeof ds,"LEFT/RIGHT: TRY A READY-MADE LOOK");
                  else if(cr->kind==4) txt_copy(ds,sizeof ds,"LEFT/RIGHT: CHOOSE A CALLING FOR PERKS");
                  else if(cr->kind==5) txt_copy(ds,sizeof ds,"LEFT/RIGHT: LOAD/SAVE SLOT 1-3. A: OK");
                  else if(cr->kind==2){ txt_copy(ds,sizeof ds,"LEFT/RIGHT: CHANGE THE "); txt_append(ds,sizeof ds,dn); }
                  else if(on) txt_copy(ds,sizeof ds,"LEFT/RIGHT: BROWSE. A: MIX YOUR OWN"); else txt_copy(ds,sizeof ds,"TURN ITS PART ON FIRST");
                  wrap_text(pg,10,129,28,ds,C_GREY,2); } }
            ui_foot(pg,"A: CHANGE  L/R: TAB","SEL: SURPRISE  START: DONE"); }
        t++; int facing=(t/150)&1;
        if(human){ int pose, ph=t%480;                                                                                  // the preview acts: it stands, walks, swings and gets hurt on its own (SELECT + arrows steer it)
            if(ov_t){ ov_t--; facing=face_ov; pose=pose_ov; } else pose = ph<150 ? 0 : ph<270 ? 1 : ph<340 ? 2 : ph<370 ? 3 : 0;
            int hf = cc_posef[pose]; if(pose==0 && (t%120)>113) hf=6; else if(pose==1) hf=1+((t>>3)&1); else if(pose==2) hf=((t>>4)&1)?4:3;
            hum_set(hf);
            int n=hum_oam(0,178,95-(pose==1?((t>>3)&1):((t>>5)&1)),2,facing,pose==1?6:pose==2?10:0,0,24,pose==1?((t>>3)&1):0,(pose==2 && tools_owned)?tool_held:-1); shadow_oam[n].a0=((95-2)&255)|(1<<14); shadow_oam[n].a1=((178-8)&511); shadow_oam[n].a2=T_SHADOW; }
        else { int wf=(t>>3)&1; set_affine(31, facing?170:-170, 0, 0, 170);
            bug_obj(0,178,76-wf,31,170); shadow_oam[0].a2=bug_tile(wf)|BUG_BANK;
            shadow_oam[1].a0=((88-2)&255)|(1<<14); shadow_oam[1].a1=((178-8)&511); shadow_oam[1].a2=T_SHADOW; }
        vsync(); oam_flush(); read_keys();
        if(note_t && --note_t==0) dirty=1;
        { int sh=HELD(K_SEL); if(sh && !selp){ selused=0; dirty=1; }
          if(!sh && selp){ dirty=1; if(!selused){                                                  // a quick tap of SELECT: surprise me
              PUSH(); for(int i=0;i<nr;i++) if(R[i].kind==2 && !((lock>>i)&1)) *R[i].v=(u8)rndi(R[i].n);
              int a=-1; for(int i=0;i<nr;i++) if(R[i].kind==3 && !((lock>>i)&1)){ a=i; break; }
              if(a>=0){ *R[a].c=cc_rgb(rndi(360),140+rndi(116),120+rndi(136)); cc_scheme(R,nr,a,lock,rndi(9)); }
              pi=-1; APPLY(); scpy(note,"SURPRISE!"); note_t=50; sfx(6); } }
          selp=sh; }
        if(HIT(K_START)) break;
        if(selp){                                                                                  // holding SELECT: A locks the row, B matches the colours
            if(HIT(K_A) && sel>=1){ lock^=(u32)1<<sel; selused=1; dirty=1; sfx(7); scpy(note,((lock>>sel)&1)?"LOCKED: SURPRISE AND LOOKS SKIP IT":"UNLOCKED"); note_t=60; }
            if(HIT(K_LEFT)||HIT(K_RIGHT)){ selused=1; face_ov=HIT(K_RIGHT)?0:1; ov_t=900; }
            if(HIT(K_UP)||HIT(K_DOWN)){ selused=1; if(!ov_t) pose_ov=0; pose_ov=(pose_ov+(HIT(K_DOWN)?1:3))&3; ov_t=900; scpy(note,"POSE: "); scat(note,cc_posen[pose_ov]); note_t=40; dirty=1; }
            if(HIT(K_R) && cr->kind==3){ selused=1; clip=*cr->c; clip_ok=1; scpy(note,"COLOUR COPIED. SEL+L PASTES IT"); note_t=60; dirty=1; sfx(7); }
            if(HIT(K_L)){ selused=1; if(clip_ok && cr->kind==3 && on){ PUSH(); *cr->c=clip; pi=-1; APPLY(); scpy(note,"COLOUR PASTED"); } else scpy(note,"COPY A COLOUR FIRST (SEL+R)"); note_t=50; dirty=1; sfx(7); }
            if(HIT(K_B)){ selused=1; int a=-1; if(cr->kind==3) a=sel; else for(int i=0;i<nr;i++) if(R[i].kind==3){ a=i; break; }
                if(a>=0){ sch=(sch+1)%9; PUSH(); cc_scheme(R,nr,a,lock,sch); pi=-1; APPLY(); scpy(note,"PALETTE: "); scat(note,cc_sch_nm[sch]); note_t=70; dirty=1; sfx(6); } }
            continue; }
        if(HIT(K_R)){ tab=(tab+1)%5; dirty=1; sfx(7); } if(HIT(K_L)){ tab=(tab+4)%5; dirty=1; sfx(7); }
        { int c=tn[tab]; if(HIT(K_UP)){ trow[tab]=(trow[tab]+c-1)%c; dirty=1; sfx(7); } if(HIT(K_DOWN)){ trow[tab]=(trow[tab]+1)%c; dirty=1; sfx(7); } }
        sel=tr[tab][trow[tab]]; cr=&R[sel]; on=!cr->dep || *cr->dep;
        int d=0, fresh=0; if(HELD(K_LEFT)||HELD(K_RIGHT)){ rep++; fresh=(rep==1); if(fresh || (rep>14 && !(rep&3) && (cr->kind==3||cr->kind==1))) d=HELD(K_RIGHT)?1:-1; } else rep=0;
        if(HIT(K_A) && (cr->kind==2||cr->kind==4)) d=1, fresh=1;
        if(d){
            if(cr->kind==2){ PUSH(); *cr->v=(u8)((*cr->v+d+cr->n)%cr->n); pi=-1; APPLY(); dirty=1; sfx(2); }
            else if(cr->kind==3 && on){ if(fresh) PUSH(); int p=cc_pidx(*cr->c); p = p<0 ? (d>0?0:NPRESET-1) : (p+d+NPRESET)%NPRESET; *cr->c=preset_col[p]; pi=-1; APPLY(); dirty=1; sfx(7); }
            else if(cr->kind==5){ msl=(msl+d+6)%6; dirty=1; sfx(7); }
            else if(cr->kind==4){ PUSH(); int cu=hum_calling(), nx = cu==CAL_NONE ? (d>0?0:NCAL-1) : (cu+d+NCAL)%NCAL; const u8 *o=cal_set[nx];     // dress for the next calling
                if(o[0]!=255) cc_set8(R,nr,lock,&humx.top,o[0]); if(o[1]!=255) cc_set8(R,nr,lock,&humx.hat,o[1]); if(o[2]!=255) cc_set8(R,nr,lock,&humx.back,o[2]); if(o[3]!=255) cc_set8(R,nr,lock,&humx.shoes,o[3]);
                if(o[4]!=255) cc_set8(R,nr,lock,&humx.face,o[4]); if(o[5]!=255) cc_set8(R,nr,lock,&humx.beard,o[5]); if(o[6]!=255) cc_set8(R,nr,lock,&hum.build,o[6]);
                pi=-1; APPLY(); dirty=1; sfx(6); }
            else if(cr->kind==1){ if(fresh) PUSH(); pi = pi<0 ? (d>0?0:np-1) : (pi+d+np)%np;
                if(human){ const CHumP *p=&cc_hp[pi]; cc_set8(R,nr,lock,&hum.style,p->style); cc_set8(R,nr,lock,&hum.height,p->height); cc_set8(R,nr,lock,&hum.build,p->build);
                    cc_set8(R,nr,lock,&humx.hair,p->hair); cc_set8(R,nr,lock,&humx.face,p->face); cc_set8(R,nr,lock,&humx.beard,p->beard); cc_set8(R,nr,lock,&humx.top,p->top); cc_set8(R,nr,lock,&humx.bot,p->bot); cc_set8(R,nr,lock,&humx.shoes,p->shoes); cc_set8(R,nr,lock,&humx.hat,p->hat);
                    for(int k=0;k<7;k++) cc_set16(R,nr,lock,&hum.col[k],p->col[k]); cc_set16(R,nr,lock,&humx.c_hat,p->col[7]); cc_set16(R,nr,lock,&humx.c_back,p->col[8]); }
                else { const CBugP *p=&cc_bp[pi]; cc_set8(R,nr,lock,&look.shell,p->shell); cc_set8(R,nr,lock,&bugx.shape,p->shape); cc_set8(R,nr,lock,&bugx.finish,p->fin); cc_set8(R,nr,lock,&look.pat,p->pat);
                    cc_set8(R,nr,lock,&look.eye,p->eye); cc_set8(R,nr,lock,&bugx.mouth,p->mouth); cc_set8(R,nr,lock,&look.ant,p->ant); cc_set8(R,nr,lock,&look.legs,p->legs); cc_set8(R,nr,lock,&bugx.legst,p->legst);
                    cc_set8(R,nr,lock,&look.horn,p->horn); cc_set8(R,nr,lock,&bugx.wings,p->wings); cc_set8(R,nr,lock,&bugx.tail,p->tail); cc_set8(R,nr,lock,&bugx.hat,p->hat); cc_set8(R,nr,lock,&bugx.x0,p->orn);
                    for(int k=0;k<8;k++) cc_set16(R,nr,lock,&look.col[k],p->col[k]); cc_set16(R,nr,lock,&bugx.c_hat,p->col[8]); cc_set16(R,nr,lock,&bugx.c_line,p->col[9]); }
                APPLY(); dirty=1; sfx(6); }
        }
        if(HIT(K_A)){
            if(cr->kind==0){ PUSH(); cc_name(pg,nm); dirty=1; }
            else if(cr->kind==5){ int sl=msl%3;
                if(msl<3){ if(mls.s[sl].body&0x80){ PUSH(); lk_unpack(&mls.s[sl]); pi=-1; APPLY(); scpy(note,"LOADED LOOK "); ncat(note,sl+1); sfx(6); } else { scpy(note,"SLOT EMPTY. SAVE ONE FIRST"); sfx(4); } }
                else { lk_pack(&mls.s[sl]); lk_store(&mls); scpy(note,"SAVED TO SLOT "); ncat(note,sl+1); sfx(2); }
                note_t=60; dirty=1; }
            else if(cr->kind==3 && on){ u16 old=*cr->c; PUSH(); oam_hide_all(); oam_flush(); *cr->c=pick_colour(pg,(human&&hum.style&&cr->nm2)?cr->nm2:cr->nm,old);
                if(*cr->c==old){ hp=(hp+7)&7; hn--; } else { pi=-1; APPLY(); } dirty=1; } }
        if(HIT(K_B)){
            if(hn>0){ hp=(hp+7)&7; hn--; cc_put(&hist[hp]); scpy(nm,hnm[hp]); pi=-1; APPLY(); scpy(note,"UNDONE"); note_t=40; dirty=1; sfx(4); }
            else { cc_put(&before); scpy(nm,bnm); if(human){ hum_palette(); hum_build(); form_palette(); } else bug_build(); wait_release(); oam_hide_all(); oam_flush(); return 0; } }
    }
    scpy(look.name,nm);
    if(human){ hum.made=1; hum_save(); form_palette(); if(form==FORM_HUMAN) recalc(); }
    sfx(6); wait_release(); oam_hide_all(); oam_flush(); return 1;
}
static int human_creator(volatile u16 *pg, int first){ int sh=shd_begin(); int r=cc_run(pg,1,first); shd_end(sh); return r; }
static int make_bug(volatile u16 *pg, int first){ int sh=shd_begin(); int r=cc_run(pg,0,first); shd_end(sh); return r; }
// how to play: lively pages with button badges, over the title planet, with your bug walking along
typedef struct { const char *btn; const char *txt; } HelpLine;
#define HELP_N 18
static const HelpLine help_pg[18][7]={
  {{"","YOU ARE A PILL BUG. BOLT IS YOUR DROID."},{"","EVERY WORLD HAS A DOOR TO A DUNGEON."},{"","GO DOWN. FIGHT. FIND LOOT AND FRIENDS."},{"","BEAT THE QUEEN AT THE BOTTOM: WORLD FREED."},{"","FLY YOUR SHIP TO THE NEXT STAR. REPEAT."},{"","AT YOUR SHIP: TALK TO BOLT. HE SAYS WHAT'S NEXT"},{"START","THE PAUSE SCREEN: BUG, GEAR, MAGIC, MAP..."}},
  {{"D-PAD","WALK OVER THE HILLS"},{"SEL","TAP: SWITCH 3RD / 1ST PERSON VIEW"},{"A","DOOR, SHIP, CAGE, SLUG, PLANT, ORE"},{"B","USE THE PICKED ITEM"},{"L R","PICK AN ITEM (1ST PERSON: SIDESTEP)"},{"SEL+LR","CYCLE GUIDE TARGETS"},{"SEL+<>","3RD PERSON: TURN THE CAMERA"}},
  {{"A","PLANTS: LEAVES, BERRIES, SEEDS (THEY REGROW)"},{"A","ORE: AMBER, CRYSTAL, SILK, NECTAR (3 HITS)"},{"A","SLUGS AND CREATURES: CATCH THEM FOR FOOD"},{"A","FOSSILS: DIG THEM UP. RELICS FOR YOUR HOLD"},{"","RUINS ASK A RIDDLE. RIGHT = GOLD AND A RELIC"},{"","WEIRD WORLDS HIDE A RELIC SHRINE"},{"","THE GOLD LINE AT THE TOP SAYS WHAT A WILL DO"}},
  {{"","ABOUT ONE WORLD IN THREE HAS A TOWN OR CITY"},{"A","MARKET: SELL YOUR GOODS, BUY LOCAL ONES"},{"A","CANTINA: SOUP, GOSSIP, A ROUND FOR FAME"},{"A","BOUNTY OFFICE: A JOB. PAYS AT ONCE"},{"A","RACE POST: KART RACE. BEAT THE PAR TIME"},{"A","HOUSES: KNOCK. LOCALS: TALK TO THEM"},{"","SOME LOCALS GIVE GIFTS. MOODS CHANGE PRICES"}},
  {{"UP DN","WALK FORWARD AND BACK"},{"LT RT","TURN (TAP A LITTLE, HOLD FOR MORE)"},{"L R","STEP SIDEWAYS. TAP TWICE TO DODGE"},{"A","BITE. HOLD IT. THREE IN A ROW = CRUNCH"},{"A","OPEN CAGES, TAKE STAIRS, FISH IN POOLS"},{"SEL","CAST A SPELL. HOLD + L/R PICKS THE SPELL"},{"START","THE MAP OF THIS FLOOR"}},
  {{"!","A RED ! MEANS A MONSTER IS ABOUT TO BITE"},{"","STEP BACK OR DODGE, THEN BITE IT"},{"L R","TAP TWICE TO DASH. DASHING CAN'T BE HURT"},{"A","BITES IN A ROW MAKE A COMBO. 3RD: CRUNCH"},{"","BEETLES CHARGE: SIDESTEP, THEY HIT THE WALL"},{"","BOOM MONSTERS BLOW UP. SPLIT ONES SPLIT"},{"","THE QUEEN CALLS HER BROOD AT HALF HEALTH"}},
  {{"","EACH FLOOR CAN HAVE AN EVENT. READ THE GOAL"},{"","VAULT, NEST, ELITE HUNT, DARK, SPEED RUN..."},{"","SOME FLOORS ARE LABYRINTHS: A REAL MAZE"},{"","OUTPOSTS: FIND THE KEYCARD, OPEN THE DOOR"},{"","BITE CHESTS AND BARRELS. FREE CAGED BUGS"},{"","YOU START ON THE UP STAIRS. STEP OFF FIRST"},{"START","MAP: GOLD = DOWN, BLUE = UP, GREEN = CAGE"}},
  {{"SEL","TAP: CAST YOUR SPELL (COSTS MP)"},{"SEL","HOLD + L/R: CHANGE SPELL. UP/DN: BAG ITEM"},{"","SPELLS NEED MAGIC: FIRE 4, SPARK 12, HEAL 20"},{"","SHIELD 28, PORTAL 40. SHOP SPELLS NEED MORE"},{"","THE DOOR THEN TAKES YOU BACK TO THAT FLOOR"},{"L R","PICK A BAG ITEM"},{"B","USE IT: POTIONS, BERRIES, SEEDS, CRYSTALS"}},
  {{"","HEARTS GO DOWN WHEN YOU GET BITTEN"},{"","FOOD GOES DOWN SLOWLY. EAT WHEN IT'S LOW"},{"","CRUMBS, FISH AND BERRIES FILL THE GREEN BAR"},{"","UNKNOWN BERRIES CAN BE BAD. TRY THEM SAFE"},{"","FAINTING: YOU WAKE AT THE SHIP, LOSE SOME STUFF"},{"START","SYSTEM TAB: SAVE ANY TIME ON THE SURFACE"},{"","OPTIONS > DIFFICULTY: BABY IS THE GENTLEST"}},
  {{"","THORNS = BITE. SHELLS = ARMOUR. CHARMS = MAGIC"},{"","WHITE IS PLAIN, BLUE IS MAGIC, GOLD IS RARE"},{"","ORANGE IS UNIQUE: BOSSES AND OVERLORDS DROP IT"},{"","+ OR - TELLS YOU IF IT BEATS WHAT YOU WEAR"},{"","WORKBENCH (YOUR SHIP): UPGRADE GEAR +2 LEVELS"},{"","TROPHY CASE: KEEP LOOT FOREVER FOR POINTS"},{"B","ON THE GEAR PAGE: SCRAP IT FOR TECH SCRAP"}},
  {{"","BUDDY FOLLOWS YOU AND FIGHTS BESIDE YOU"},{"","FEED HIM FISH: FIRE BEETLE, STONE, STAG KING"},{"","HE LEVELS UP WITH YOU. +1 LADYBUG PER 100 LV"},{"SEL","ON THE GEAR PAGE: SEND HIM OFF TO SELL GEAR"},{"","FREE CAGED BUGS: MORE FRIENDS TRAIL YOU"},{"","BABY MODE: BUDDY HEALS YOUR BOO-BOOS"},{"","A FAINTED BUDDY COMES BACK AFTER A WHILE"}},
  {{"D-PAD","STEER THE SHIP"},{"B","THRUST.  R: BRAKE"},{"A","SHOOT PIRATES AND ROCKS"},{"A","NEAR THE PLANET: LAND.  AT THE BOX: DOCK"},{"SEL","THE GALAXY MAP. PICK A STAR, A: JUMP"},{"","JUMPS BURN FUEL. BUY FUEL AT STATIONS"},{"","STATIONS BUY THE GOODS YOU MINE"}},
  {{"","BUY AND SELL 8 KINDS OF GOODS"},{"","PRICES CHANGE WITH EACH WORLD'S ECONOMY"},{"","BUY LOW AT ONE STAR, SELL HIGH AT ANOTHER"},{"","HOLD FULL? BUY A BIGGER ONE"},{"","SHIPYARD: HIRE WINGMEN, UPGRADE LASER, SHIELD"},{"","LOUNGE: RUMOURS AND TIPS FROM THREE REGULARS"},{"","REPAIR AND REFUEL HERE"}},
  {{"SEL","OPEN IT IN SPACE. IT OPENS ON YOUR NEXT STAR"},{"A","JUMP TO THE PICKED STAR (USES FUEL)"},{"","IT SHOWS LIGHT YEARS AND DAYS FOR THE TRIP"},{"","RED MARKS ARE DRONE OUTPOSTS"},{"L","FIND THE TECHNOBEAST"},{"START","NEXT CLUSTER, FAR WARP, UNIVERSE JUMP"},{"","FAVOURITES: JUMP STRAIGHT TO ONE"}},
  {{"","AT YOUR SHIP: MIRROR REMAKES YOUR BUG"},{"","HANGAR BUILDS YOUR SHIP IN 3D"},{"","KART CLUB: RACE ANY TIME"},{"","YOUR SHAPE: BECOME A CREATURE OR HUMANOID"},{"","HUMANOIDS HOLD TOOLS: PICKAXE, SWORD, BLASTER"},{"SEL","HUMANOID: SELECT + UP/DN SWITCHES THE TOOL"},{"","SELECT SURPRISES YOU IN THE CREATORS"}},
  {{"1","FOLLOW THE ARROW TO THE DOOR. GO DOWN"},{"2","BEAT THE BOSS AT THE BOTTOM"},{"3","AT YOUR SHIP: AUTOPILOT TO THE NEXT STAR"},{"","MINE ORE. SELL IT, OR UPGRADE GEAR"},{"","DRONE OUTPOSTS: FIND THE KEYCARD, SMASH THE CORE"},{"","EACH CORE GIVES BOLT A MEMORY BACK"},{"","BEAT A BOSS, GO BACK DOWN ITS DOOR: NEW TIER"}},
  {{"","AFTER THE KING, FACE THE BEAST IN SPACE"},{"","5 TECH HIVES KEEP IT FROM DYING"},{"","THE NEXT HIVE IS MARKED RED ON THE MAP"},{"","DIVE IN. BEAT ITS OVERLORD BELOW"},{"","EACH HIVE DOUBLES YOUR BEAST DAMAGE"},{"","8 OUTPOST CORES RESTORE BOLT'S TRUE NAME"},{"","BEAT THE BEAST WITH 8 CORES: FREE DAWN"}},
  {{"","BOLT TELLS YOU WHAT TO DO NEXT. ASK HIM"},{"","START > FEATS AND EXTRAS: GOALS AND UNLOCKS"},{"","START > WORLD: HOW BIG IS IT? AFTER THE STORY"},{"","FEATS PAY GOLD AND FAME. FAME GIVES PERKS"},{"","KART WORLD AND MORE OPEN AFTER THE ENDING"},{"","STUCK? EASIER DIFFICULTY IS IN OPTIONS"},{"","TITLE: UP UP DOWN DOWN LT RT LT RT B A"}},
};
static const char *const help_ttl[18]={"THE BASICS","ON A PLANET","THINGS TO DO UP HERE","CITIES","IN A DUNGEON","FIGHTING","DUNGEON FLOORS","SPELLS AND BAG","STAYING ALIVE","GEAR","BUDDY AND FRIENDS","IN SPACE","STATIONS AND TRADE","THE GALAXY MAP","YOUR LOOK AND SHIP","YOUR QUEST","THE BIG BAD","TIPS"};
enum{IC_BUG=0,IC_HEART,IC_COIN,IC_STAR,IC_DOOR,IC_SHIP,IC_SWORD,IC_SHELL,IC_POTION,IC_FISH,IC_PLANT,IC_GEM,IC_KEY,IC_MON,IC_HOUSE,IC_FLAG,IC_BOOK,IC_FIRE,IC_BOLT,IC_MOON,IC_PLANET,IC_SKULL,IC_CHEST,IC_KART};
static const char *const ico_art[24][8]={
  {"..dddd..",".dRRRRd.","dRWRRWRd","dRRddRRd","dRWRRWRd",".dRRRRd.",".dg..gd.","........"},
  {".RR..RR.","RWRRRRRR","RRRRRRRR","RRRRRRRR",".RRRRRR.","..RRRR..","...RR...","........"},
  {"..YYYY..",".YOOOOY.","YOYYYYOY","YOYOOYOY","YOYOOYOY","YOYYYYOY",".YOOOOY.","..YYYY.."},
  {"...YY...","...YY...","YYYYYYYY",".YYYYYY.","..YYYY..",".YYYYYY.",".YY..YY.","........"},
  {"..OOOO..",".OOOOOO.","OOOOOOOO","OOOOOOOO","OOOOOYOO","OOOOOOOO","OOOOOOOO","dddddddd"},
  {"...CC...","..CWWC..","..CWWC..",".CCWWCC.","CCCCCCCC","CC.CC.CC","C..RR..C","...RR..."},
  {"......WW",".....WWg","....WWg.","...WWg..","Y.WWg...",".YWg....","..Y.....",".OY....."},
  {"CCCCCCCC","CWWCCCCC","CWCCCCCC","CCCCCCCC",".CCCCCC.","..CCCC..","...CC...","........"},
  {"...gg...","...WW...","..WWWW..",".WRRRRW.",".WRRRRW.",".WRRRRW.","..WWWW..","........"},
  {"........","..C..CC.",".CCCCCCC","CCYCCCC.","CCCCCCCC",".CCCCCC.","..C..CC.","........"},
  {"...GG...","..GGGG..",".GGGGGG.","G.GGGG.G","..GGGG..","...GG...","...GG...","..GGGG.."},
  {"..CCCC..",".CWCCCC.","CWCCCCCC","CCCCCCCC",".CCCCCC.","..CCCC..","...CC...","........"},
  {"..YYY...",".Y...Y..",".Y...Y..","..YYY...","...Y....","...YYY..","...Y....","...YY..."},
  {"..G..G..","..GGGG..",".GGGGGG.","GRGGGGRG","GGGGGGGG","GGWWWWGG",".GGGGGG.","G.G..G.G"},
  {"...RR...","..RRRR..",".RRRRRR.","RRRRRRRR",".OOOOOO.",".OWOOWO.",".OOOYOO.",".OOOOOO."},
  {"gRRR....","gRRRR...","gRRRRR..","gRRRR...","gRRR....","g.......","g.......","gggg...."},
  {"CCCCCCC.","CYYYYYC.","CYCCCYC.","CYYYYYC.","CCCCCCC.","CWWWWWC.","CWWWWWC.",".CCCCC.."},
  {"...R....","..RR..R.","..RRR.RR",".RRORRRR",".ROOORRR","RROYOORR",".ROYYORR","..ROORR."},
  {"...C....","..CCC...","..gggg..",".gCCCCg.",".gCWWCg.",".gCCCCg.","..gggg..",".g.gg.g."},
  {"..WWW...",".WW.....","WW......","WW......","WW......",".WW.....","..WWW...","........"},
  {"..GGGG..",".GCCGGG.","YYYYYYYY","GCCCGGGG","GGGGGCCG",".GGGGGG.","..GGGG..","........"},
  {".WWWWWW.","WWWWWWWW","WddWWddW","WddWWddW","WWWddWWW",".WWWWWW.",".WdWdWW.","........"},
  {"........",".OOOOOO.","OOOOOOOO","YYYYYYYY","OOOOYOOO","OOOOOOOO","OOOOOOOO","dddddddd"},
  {"........","..RRRR..",".RWRRRR.","RRRRRRRR","RRRRRRRR",".dd..dd.","dddd.ddd",".dd..dd."},
};
static void ico_draw(volatile u16 *pg, int x, int y, int id){                  // an 8x8 picture drawn at double size
    for(int r=0;r<8;r++) for(int c=0;c<8;c++){ char ch=ico_art[id][r][c]; int col;
        switch(ch){ case 'W': col=C_WHITE; break; case 'R': col=C_RED; break; case 'D': col=C_DRED; break; case 'G': col=C_GREEN; break; case 'Y': col=C_GOLD; break;
            case 'g': col=C_GREY; break; case 'd': col=C_DGREY; break; case 'C': col=C_CYAN; break; case 'O': col=C_UNIQ; break; default: col=-1; }
        if(col>=0){ int px=x+c*2, py=y+r*2; pix(pg,px,py,col); pix(pg,px+1,py,col); pix(pg,px,py+1,col); pix(pg,px+1,py+1,col); } }
}
static const u8 help_ico[HELP_N][6]={
  {IC_BUG,IC_BOLT,IC_DOOR,IC_MON,IC_SHIP,IC_STAR},
  {IC_BUG,IC_PLANET,IC_PLANT,IC_GEM,IC_DOOR,IC_SHIP},
  {IC_PLANT,IC_GEM,IC_FISH,IC_SKULL,IC_BOOK,IC_STAR},
  {IC_HOUSE,IC_COIN,IC_POTION,IC_FLAG,IC_BUG,IC_KART},
  {IC_DOOR,IC_BUG,IC_MON,IC_CHEST,IC_KEY,IC_HEART},
  {IC_MON,IC_BUG,IC_SWORD,IC_SHELL,IC_HEART,IC_FIRE},
  {IC_CHEST,IC_KEY,IC_DOOR,IC_SKULL,IC_FIRE,IC_STAR},
  {IC_BOOK,IC_FIRE,IC_HEART,IC_SHELL,IC_STAR,IC_POTION},
  {IC_HEART,IC_POTION,IC_FISH,IC_PLANT,IC_BUG,IC_SHIP},
  {IC_SWORD,IC_SHELL,IC_BOOK,IC_GEM,IC_STAR,IC_CHEST},
  {IC_BOLT,IC_FISH,IC_BUG,IC_HEART,IC_FIRE,IC_STAR},
  {IC_SHIP,IC_PLANET,IC_MOON,IC_STAR,IC_SKULL,IC_COIN},
  {IC_COIN,IC_GEM,IC_SHIP,IC_POTION,IC_FLAG,IC_HOUSE},
  {IC_STAR,IC_PLANET,IC_MOON,IC_SHIP,IC_SKULL,IC_FLAG},
  {IC_BUG,IC_SHIP,IC_KART,IC_BOLT,IC_STAR,IC_HEART},
  {IC_DOOR,IC_SKULL,IC_KEY,IC_GEM,IC_BOLT,IC_STAR},
  {IC_SKULL,IC_FIRE,IC_SHIP,IC_BOLT,IC_STAR,IC_GEM},
  {IC_STAR,IC_HEART,IC_BOLT,IC_BOOK,IC_COIN,IC_KART},
};
static int badge_col(const char *b){ if(!b[0]) return -1; if(b[0]=='A'&&!b[1]) return C_RED; if(b[0]=='B'&&!b[1]) return C_CYAN; if(b[0]=='!') return C_RED; if(b[0]>='1'&&b[0]<='3') return C_GOLD; if(b[0]=='S') return C_GOLD; if(b[0]=='D') return C_GREEN; return C_GREY; }
static int big_unlocked(void);
static void help_screen_(volatile u16 *pg);
static void help_screen(volatile u16 *pg){ int sh=shd_begin(); help_screen_(sh?VISPG:pg); shd_end(sh); }
static void help_screen_(volatile u16 *pg){
    int p=0, dirty=1, t=0, crawl=((((unsigned long long)rnd()<<32)|rnd())%(big_unlocked()?78539ULL:31415926535ULL))==0; wait_release(); bug_build();     // the little bug only trots along the bottom now and then (1 in 31,415,926,535; 1 in 78,539 once the game is beaten)
    while(1){
        if(dirty){ dirty=0;
            title_restore(pg,18,160);
            ui_panel(pg,8,22,224,126); rect(pg,10,24,220,11,U_RAISE); rect(pg,10,24,220,1,U_SHINE); rect(pg,10,35,220,1,U_EDGE); rect(pg,13,27,2,5,U_ACCENT);
            char b[24]; scpy(b,"HOW TO PLAY  "); ncat(b,p+1); scat(b,"/18"); stext(pg,18,27,b,U_SOFT);
            { int w=textlen(help_ttl[p])*4; stext(pg,226-w,27,help_ttl[p],C_GOLD); }
            for(int i=0;i<7;i++){ const HelpLine *h=&help_pg[p][i]; int y=40+i*11; int c=badge_col(h->btn);
                if(c>=0){ int w=textlen(h->btn)*4+6; rect(pg,14,y-2,w,9,c); text(pg,17,y,h->btn,0,1); }
                else { rect(pg,16,y+2,3,2,C_DGREY); }
                text(pg,c>=0?50:22,y,h->txt,C_WHITE,1); }
            rect(pg,14,121,212,1,C_DGREY); for(int k=0;k<6;k++) ico_draw(pg,22+k*33,124-((((t/10)+k)&1)<<1),help_ico[p][k]);
            for(int k=0;k<HELP_N;k++) rect(pg,120-HELP_N*3+k*6,142,4,3, k==p?C_GOLD:C_DGREY);
            text(pg,14,141,"< >: PAGE",C_CYAN,1); rtext(pg,226,141,"B: BACK",C_CYAN); }
        t++; int wf=(t>>3)&1; int bx=((t>>1)%300)-40;                    // the bug trots along the bottom
        if(crawl){ set_affine(31, -128, 0, 0, 128); bug_obj(0,bx,150-16-wf,31,128); shadow_oam[0].a2=bug_tile(wf)|BUG_BANK; }
        vsync(); oam_flush(); read_keys(); twinkle(pg,t);
        if(!dirty && t%10==0){ rect(pg,10,122,220,19,U_PANEL); for(int k=0;k<6;k++) ico_draw(pg,22+k*33,124-((((t/10)+k)&1)<<1),help_ico[p][k]); }   // the icons bob: repaint just their strip, never the whole card (that made it flash)
        if(HIT(K_RIGHT)||HIT(K_R)||HIT(K_A)){ if(p<HELP_N-1){ p++; dirty=1; sfx(7); } else if(HIT(K_A)) break; }
        if(HIT(K_LEFT)||HIT(K_L)){ if(p>0){ p--; dirty=1; sfx(7); } }
        if(HIT(K_B)||HIT(K_START)) break;
    }
    oam_hide_all(); oam_flush(); wait_release();
}
// the end of the story: the Ant King is beaten
static void credits(void){
    kw_unlock();                                                                        // the game is beaten: Kart World opens
    volatile u16 *pg=VRAM; music(5);
    rect(pg,0,0,240,160,0);
    for(int k=0;k<70;k++){ int x=rndi(240), y=rndi(160); pix(pg,x,y,k&3?C_DGREY:C_WHITE); }
    text(pg,120-7*6+1,9,"THE END",C_DGREY,3); text(pg,120-7*6,8,"THE END",C_GOLD,3);
    char b[48];
    char l1[40]; scpy(l1,bug_name); scat(l1," FREED THE BUGS.");
    const char *ln[6]={"...OF THE BEGINNING.",l1,"THE ANT KING IS BEATEN. THE BEAST STIRS.","BUGSTAR","A GAME BY DIPPINN PRODUCTIONS","MADE WITH CLAUDE (AI)"};
    static const u8 ly[6]={28,42,50,64,72,80};
    for(int i=0;i<6;i++){ int c = i==3?C_GOLD : i==0?C_GREY : C_WHITE; text(pg,120-textlen(ln[i])*2,ly[i],ln[i],c,1); }
    scpy(b,"LEVEL "); ncat(b,level); scat(b,"   BUGS FREED "); ncat(b,bugs_freed); scat(b,"   FAME "); ncat(b,fame); text(pg,120-textlen(b)*2,94,b,C_CYAN,1);
    scpy(b,"TIME PLAYED "); { char t[16]; fmt_time(t,play_secs()); scat(b,t); } text(pg,120-textlen(b)*2,102,b,C_CYAN,1);
    text(pg,120-22*2,116,"THANK YOU FOR PLAYING!",C_GREEN,1);
    text(pg,120-31*2,128,"NOW THE ENDLESS GALAXY IS OPEN.",C_WHITE,1);
    text(pg,120-31*2,136,"AND THE TECHNOBEAST IS AWAKE...",C_RED,1);
    fade(0); wait_release();
    for(int t=0;;t++){ vsync(); read_keys(); if(t>90 && (HIT(K_A)||HIT(K_START))) break;
        if(t>90) text(pg,120-16*2,150,"A: KEEP PLAYING",(t&32)?C_CYAN:C_DGREY,1); }
    wait_release(); fade(1); music(0);
}

// ---------------------------------------------------------------- the character screen (START): four pages
static void bz_push(const Gear *g);
static int bulk_eligible(const Gear *g,int buddy){
    if(is_gear(g)) return buddy ? g->rar!=R_UNIQUE : g->rar==R_NORMAL;
    return buddy && (g->it==IT_GEM || (g->it==IT_FISH && g->sub==4));
}
// Stable compaction keeps the selection on the same surviving item, or
// the next survivor when the selection itself sells. Preserve sale order.
static void bulk_remove(int buddy){
    int out=0,sel=0;
    for(int i=0;i<bag_n;i++){
        if(bulk_eligible(&bag[i],buddy)){
            if(!buddy) bz_push(&bag[i]);
        }else{
            if(i<bag_sel) sel++;
            if(out!=i) bag[out]=bag[i];
            out++;
        }
    }
    bag_n=out;
    bag_sel=sel<out ? sel : out ? out-1 : 0;
}
static int send_pet_to_sell(volatile u16 *pg){
    if(pet_away_t||pet_down_t){ say("BUDDY ISN'T HERE"); return 0; }
    int n=0,g=0,rare=0;
    for(int i=0;i<bag_n;i++) if(bulk_eligible(&bag[i],1)){
        g+=item_value(&bag[i]); n++;
        if(is_gear(&bag[i]) && bag[i].rar==R_RARE) rare++;
    }
    if(!n){ say("NOTHING FOR BUDDY TO SELL"); return 0; }
    char offer[40]; scpy(offer,"SELL "); ncat(offer,n); scat(offer," ITEMS FOR "); ncat(offer,g); scat(offer,"G?");
    if(!confirm(pg,offer,rare?"INCLUDES RARE GEAR!":"BUDDY WILL RETURN WITH GOLD")) return 0;
    bulk_remove(1);
    pet_sold_n=n; pet_sold_g=g; pet_away_t=900; say("BUDDY RUNS OFF TO SELL YOUR GEAR"); return 1;
}
// ---------------------------------------------------------------- the SYSTEM page: save, load, options, quit
static char sys_msg[40]; static int sys_col=C_GREEN;
static void sys_say(const char *t, int c){ scpy(sys_msg,t); sys_col=c; }
static void sys_action(volatile u16 *pg, int cur){
    char b[40];
    if(cur==0 || cur==1){
        if(scene==2){ sys_say("NO SAVING IN SPACE",C_RED); sfx(0); return; }
        if(scene==1 && forge_on){ sys_say("NO SAVING IN A FORGE RUN",C_RED); sfx(0); return; }
        if(scene==1 && base_mode){ sys_say("NO SAVING IN AN OUTPOST",C_RED); sfx(0); return; }
        if(cur==1){ int t=slot_picker(pg,SP_SAVE,0); if(t<0) return; cur_slot=t; }
        if(scene==1){ int pd=portal_depth; portal_depth=depth_no; do_save(); portal_depth=pd; }      // in a dungeon: the save wakes you on the surface with the door open to this floor
        else do_save();
        scpy(b,"SAVED TO SLOT "); ncat(b,cur_slot+1); if(scene==1){ scat(b," AT FLOOR "); ncat(b,depth_no); }
        sys_say(b,C_GREEN); sfx(6);
        if(scene==1 && endless && loot>0) sys_say("SAVED. LOOT IS NOT KEPT",C_GOLD);
    }
    else if(cur==2){ int t=slot_picker(pg,SP_LOAD,0); if(t>=0){ cur_slot=t; sys_req=1; } }
    else if(cur==3) options_screen(pg);
    else if(confirm(pg,"QUIT TO THE TITLE?","UNSAVED PROGRESS IS LOST")) sys_req=2;
}

static void map_page(volatile u16 *pg); static void size_screen(volatile u16 *pg, int from_title); static int big_unlocked(void);
#define EX_N 13                                                  // lines on the EXTRAS page (extras.inc)
static void extras_page(volatile u16 *pg, int cur, int *top, const char **foot); static int extras_press(volatile u16 *pg, int cur);
// ---------------------------------------------------------------- the pause screen: nine pages with picture tabs, your bug in a frame, where you are, what you have done
static void world_page(volatile u16 *pg, int y); static void relic_shelf(volatile u16 *pg, int y); static int fav_add_here(void); static int me_oam(int slot, int cx, int feet, int frame);
static const u8 tab_icon[9][8]={
    {0x24,0x18,0x3C,0xBD,0x7E,0xBD,0x3C,0x42},   // BUG: a little beetle
    {0x7E,0xFF,0xFF,0xFF,0x7E,0x7E,0x3C,0x18},   // GEAR: a shield
    {0x18,0x18,0xFF,0x7E,0x3C,0x7E,0x66,0x42},   // MAGIC: a star
    {0xFE,0x82,0xBA,0x82,0xBA,0x82,0xFE,0x7C},   // QUEST: a note
    {0x3C,0x5A,0x99,0xFF,0x99,0x5A,0x3C,0x00},   // WORLD: a globe
    {0xFF,0xFF,0x7E,0x3C,0x18,0x18,0x3C,0x7E},   // FEATS: a cup
    {0xFE,0x92,0x92,0xFE,0x92,0x92,0xFE,0x00},   // MAP: a grid
    {0xFC,0x8A,0x8A,0xFE,0x82,0xBA,0xBA,0xFE},   // SYSTEM: a save disk
    {0x3C,0x42,0x42,0xFF,0xFF,0xE7,0xE7,0xFF}};  // EXTRAS: a padlock
static void icon8(volatile u16 *pg, int x, int y, const u8 *ic, int col){ for(int r=0;r<8;r++) for(int c=0;c<8;c++) if(ic[r]&(0x80>>c)) pix(pg,x+c,y+r,col); }
#define HI 255                                                 // the selection bar's colour: it gently pulses while the pause screen is open
static int pause_last[2]={0,6};                                // the page you were on last time, on the surface and down in a dungeon
static void st_spend(int i, int step, int dir, s64 *add){       // the BUG page: spend (dir 1) or take back (dir -1, only what this visit spent) a step of stat points on stat i
    s64 *sv[4]={&st_str,&st_dex,&st_vit,&st_mag};
    s64 n = dir>0 ? pt_amount(step,stat_pts,S64_MAX) : pt_amount(step,add[i],add[i]);
    if(n<=0){ sfx(4); scpy(menu_msg, dir>0 ? "NO POINTS LEFT: LEVEL UP FOR MORE" : "ONLY THIS VISIT'S POINTS COME BACK"); return; }
    s64 oldmax=maxh; *sv[i]=sadd(*sv[i],dir*n); stat_pts=sadd(stat_pts,-dir*n); add[i]=sadd(add[i],dir*n); menu_msg[0]=0;
    recalc(); hearts=sadd(hearts,sadd(maxh,-oldmax)); if(hearts<1) hearts=1; if(hearts>maxh) hearts=maxh; if(mp>maxmp) mp=maxmp; sfx(dir>0?2:4); }
// A small, optional story journal on the QUEST page. It follows the same
// campaign-phase gate as Bolt's spoken guidance: no new save fields, quest
// counters or per-frame work. Unseen revelations stay hidden.
static const char *const story_chapter[8]={
    "THE CAPTIVE WORLDS", "A STAR FREED", "THE LAST ANTHILL",
    "THE KING'S MACHINE", "THE FIVE TECH HIVES", "BOLT'S LOST MEMORIES",
    "THE HEART OF THE BEAST", "A NEW DAWN"
};
static const char *const story_journal_words[8][4]={
    {"THE ANT KING'S QUEENS STILL HOLD BUGS.",
     "FOLLOW THE ARROW TO THE DUNGEON DOOR.",
     "FREE FRIENDS AND DEFEAT THE QUEEN.",
     "THEN THE NEXT STAR WILL OPEN."},
    {"ONE QUEEN IS DOWN; THIS WORLD IS FREE.",
     "THE SHIP'S AUTOPILOT KNOWS THE ROUTE.",
     "MORE FRIENDS WAIT ON THE NEXT STAR.",
     "DEEPER TIERS ARE OPTIONAL CHALLENGES."},
    {"THE CAGES AND SHIP PARTS LEAD HERE.",
     "THE ANT KING WAITS BELOW THE ANTHILL.",
     "FIND YOUR FRIENDS AND DEFEAT HIM.",
     "BOLT STILL FEARS WHAT THE ANTS DUG UP."},
    {"THE KING HAS FALLEN. HIS MACHINE LIVES.",
     "SOMETHING HUNGRY STIRS BEYOND THE STARS.",
     "LAUNCH INTO SPACE AND STAY READY.",
     "BOLT RECOGNIZES A VOICE INSIDE IT."},
    {"FIVE TECH HIVES FEED THE BEAST.",
     "EACH HIVE HOLDS AN OVERLORD BELOW.",
     "FOLLOW THE RED STAR TO THE NEXT ONE.",
     "BREAK ITS ARMOUR BEFORE THE LAST FIGHT."},
    {"THE HIVES ARE QUIET; THE BEAST CAN FALL.",
     "BOLT'S MEMORIES LIE IN DRONE OUTPOSTS.",
     "FIND THE RED HATCHES AND SMASH THE CORES.",
     "THE LAST MEMORY HOLDS A SECRET WORD."},
    {"FIVE HIVES DOWN. EIGHT CORES RECOVERED.",
     "BOLT REMEMBERS THE WORD THE KING FEARED.",
     "ON THE MAP, L OPENS THE BEAST'S LAIR.",
     "AIM FOR THE GLOWING CORE. END THE HUNGER."},
    {"THE MOUTH IS BROKEN. DAWN FLIES AGAIN.",
     "THE KING'S CAGES CAN NO LONGER HOLD US.",
     "THERE ARE STILL WORLDS TO HELP AND SEE.",
     "EVERY BUG WE BRING HOME MATTERS."}
};
static const char *story_journal_line(int stage, int line){
    if((unsigned)stage>=8u || (unsigned)line>=4u) return "";
    return story_journal_words[stage][line];
}
static void story_journal_detail(char *out,int cap,int stage){
    if(cap<1) return;
    txt_copy(out,cap,"");
    switch(stage){
    case 0: txt_copy(out,cap,"CURRENT WORLD: "); if(!endless && zone>=0 && zone<6) txt_append(out,cap,tint_name[zone]); break;
    case 1: txt_copy(out,cap,"NEXT STAR: "); if(zone>=0 && zone<5) txt_append(out,cap,tint_name[zone+1]); break;
    case 2: txt_copy(out,cap,"DESTINATION: THE ANTHILL"); break;
    case 3: txt_copy(out,cap,"NEXT: LAUNCH INTO SPACE"); break;
    case 4: bolt_hive_hint(out,cap); break;       // real hive name and floor
    case 5: txt_copy(out,cap,"MEMORIES FOUND: "); txt_number(out,cap,data_cores); txt_append(out,cap,"/8"); break;
    case 6: txt_copy(out,cap,"HIVES 5/5  MEMORIES 8/8"); break;
    case 7: txt_copy(out,cap,"DAWN FREE. GALAXY OPEN."); break;
    default: txt_copy(out,cap,"STORY NOT AVAILABLE"); break;
    }
}
static void char_screen_(volatile u16 *pg);
static void char_screen(volatile u16 *pg){ int sh=shd_begin(); char_screen_(sh?VISPG:pg); shd_end(sh); }
static void char_screen_(volatile u16 *pg){
    static const u8 ord[9]={0,1,2,3,7,4,8,6,5};                // page numbers in tab order (7 = WORLD, 8 = EXTRAS; pause_last keeps page numbers, so older orders still work)
    static const char *const tabn[9]={"BUG","GEAR","MAGIC","QUEST","WORLD","FEATS","EXTRAS","MAP","SYSTEM"};
    static const u8 tabc[9]={C_GREEN,C_CYAN,C_UNIQ,C_GOLD,C_CYAN,C_GOLD,C_UNIQ,C_GREEN,C_WHITE};
    int ti=0; { int want=pause_last[scene==1]; for(int i=0;i<9;i++) if(ord[i]==want) ti=i; }
    static int pt_step=4; s64 st_add[4]={0,0,0,0};                // BUG page: the step for spending points (MAX/100/50/5/1, kept), and what this visit spent (LEFT and B give it back)
    int page=ord[ti], cur=0, dirty=1, sub=0, tick=0, extop=0; sys_msg[0]=0; in_menu++; menu_msg[0]=0;
    static const char *const stn[4]={"STRENGTH","DEXTERITY","VITALITY","MAGIC"};
    static const char *const std[4]={"BITE DAMAGE","CRITS, FASTER BITES","HEALTH, DEFENCE","MANA, SPELL POWER"};
    bug_build(); form_palette();
    wait_release();
    while(1){
        if(dirty){ dirty=0; char b[64];
            // ---- the backdrop and the tab bar: a picture and a name for every page; the open tab is a raised card
            ui_bg(pg,18,149); rect(pg,0,18,240,17,U_BG0); rect(pg,0,35,240,1,U_RAISE);
            for(int t=0;t<9;t++){ int x=t*240/9, on=t==ti;                  // nine tabs, 26 or 27 dots apart
                if(on){ rect(pg,x,19,26,17,U_PANEL); rect(pg,x,20,1,16,U_RAISE); rect(pg,x+25,20,1,16,U_EDGE); rect(pg,x+1,19,24,2,tabc[t]); rect(pg,x+1,21,24,1,U_SHINE); }
                icon8(pg,x+9,22,tab_icon[t], on?tabc[t]:U_GLOW);
                ctext(pg,x+13,30,tabn[t], on?C_GOLD:U_GLOW); }
            const char *foot=""; int y=38;
            if(page==0){
                // ---- BUG: you, your bars, your stats, your friends
                ui_panel(pg,4,38,122,48);
                stext(pg,10,42,bug_name,C_GOLD); { char lv[12]="LV "; ncat(lv,level); int w=textlen(lv)*4+6; rect(pg,120-w,41,w,8,U_RAISE); rect(pg,120-w,41,w,1,U_SHINE); text(pg,123-w,43,lv,C_WHITE,1); }
                vbar(pg,30,51,90,hearts,maxh,C_RED,"HP");
                vbar(pg,30,59,90,mp,maxmp,C_CYAN,"MP");
                vbar(pg,30,67,90,food,100,food>25?C_GREEN:C_RED,"FOOD");
                vbar(pg,30,75,90,xp,xp_next(),C_GOLD,"XP");
                // the portrait: a sunken window with a floor and a shadow (your sprite stands in it every frame, below)
                ui_panel(pg,128,38,108,48); ui_well(pg,132,42,100,40);
                for(int yy=66;yy<81;yy++) rect(pg,133,yy,98,1, yy<70?U_INK:yy<74?U_BG0:U_BG1);
                for(int k=0;k<5;k++){ int w=34-k*6; rect(pg,182-w/2,79+(k>>1),w,1,U_EDGE); }
                { char fb[28]; scpy(fb, form==FORM_CREATURE ? body_name[form_body] : form_name[form]); if(form==FORM_HUMAN){ scat(fb," - "); scat(fb,cal_name[hum_calling()]); } text(pg,136,45,fb,U_GLOW,1); }
                // stats
                ui_panel(pg,4,88,122,40); ui_head(pg,9,91,112,"STATS",C_GREEN);
                s64 *sv[4]={&st_str,&st_dex,&st_vit,&st_mag};
                for(int i=0;i<4;i++){ int yy=99+i*7; if(cur==i) ui_sel(pg,7,yy-1,116,7,HI);
                    text(pg,12,yy,stn[i],cur==i?C_WHITE:U_SOFT,1); b[0]=0; ncat(b,*sv[i]); text(pg,58,yy,b,C_WHITE,1);
                    int pc = i==0?C_RED:i==1?C_GOLD:i==2?C_GREEN:C_CYAN; for(int k=0;k<10;k++){ int on=k<*sv[i]; rect(pg,74+k*4,yy,3,5, on?pc:U_TROUGH); if(on) rect(pg,74+k*4,yy,3,1,ui_glint(pc)); } }
                // power
                ui_panel(pg,128,88,108,40); ui_head(pg,133,91,98,"POWER",C_RED);
                { int yy=99;
                  text(pg,134,yy,"DMG",U_SOFT,1); b[0]=0; ncat(b,d_dmg+d_fire+d_venom); text(pg,150,yy,b,C_WHITE,1); text(pg,184,yy,"DEF",U_SOFT,1); b[0]=0; ncat(b,d_def); text(pg,200,yy,b,C_WHITE,1); yy+=7;
                  text(pg,134,yy,"CRIT",U_SOFT,1); b[0]=0; ncat(b,d_crit); scat(b,"%"); text(pg,154,yy,b,C_WHITE,1); text(pg,184,yy,"GOLD",U_SOFT,1); b[0]=0; ncat(b,gold_find); scat(b,"%"); text(pg,204,yy,b,C_WHITE,1); yy+=7;
                  if(d_spd){ scpy(b,"SPD "); scat(b,d_spd>0?"+":"-"); ncat(b,d_spd>0?d_spd:-d_spd); scat(b,"%"); text(pg,134,yy,b,d_spd>0?C_GREEN:C_RED,1); }
                  if(d_haste){ scpy(b,"BITES +"); ncat(b,d_haste); text(pg,184,yy,b,C_GREEN,1); } yy+=7;
                  scpy(b,fame_rank()); scat(b," * FAME "); ncat(b,fame); b[25]=0; text(pg,134,yy,b,C_GOLD,1); }
                // Buddy and your friends
                ui_panel(pg,4,130,232,18);
                scpy(b,"BUDDY LV"); ncat(b,pet_lv+1); scat(b," "); scat(b,pet_form_name[pet_form]); text(pg,10,133,b,C_CYAN,1);
                { int u=bud_unlocked(); if(u){ scpy(b,""); ncat(b,u); scat(b," LADYBUGS"); text(pg,108,133,b,C_GOLD,1); } }
                if(pet_away_t) rtext(pg,232,133,"AWAY SELLING",U_SOFT); else if(pet_down_t) rtext(pg,232,133,"RESTING",U_SOFT); else { int pm=pet_maxhp*(pet_form==2?2:1); ui_bar(pg,150,133,82,5,pet_hp,pm,C_GREEN); }
                { int any=0, x=10; for(int t=0;t<6;t++) if(have_bug[t]){ any=1; scpy(b,friend_name[t]); scat(b," X"); ncat(b,have_bug[t]); if(x+textlen(b)*4>232) break; text(pg,x,141,b,C_WHITE,1); x+=textlen(b)*4+8; }
                  if(!any) text(pg,10,141,"NO BUG FRIENDS YET. OPEN CAGES TO FREE THEM",C_DGREY,1); }
                if(stat_pts || st_add[0]|st_add[1]|st_add[2]|st_add[3]){ foot="A/>: +  <: -  SEL: STEP  B: UNDO";
                    scpy(b,""); ncat(b,stat_pts); scat(b," PTS  STEP "); scat(b,pt_step_nm[pt_step]); rtext(pg,122,91,b,C_GOLD); }
            } else if(page==1){
                const Gear *eq[3]={&eqw,&eqa,&eqc}; static const char *const lab[3]={"BITE","WEAR","CHARM"}; static const u8 lc[3]={C_RED,C_CYAN,C_UNIQ};
                for(int i=0;i<3;i++){ int x=4+i*78; ui_panel(pg,x,38,76,22); rect(pg,x+5,42,2,5,lc[i]); text(pg,x+10,42,lab[i],U_SOFT,1);
                    if(eq[i]->it){ gear_name(eq[i],b); b[17]=0; text(pg,x+5,51,b,rar_color(eq[i]),1); } else text(pg,x+5,51,"NOTHING",C_DGREY,1); }
                ui_panel(pg,4,62,232,58);
                scpy(b,"YOUR BAG"); ui_head(pg,9,65,222,b,C_CYAN); scpy(b,""); ncat(b,bag_n); scat(b,"/"); ncat(b,BAGMAX); if(bag_n>12){ scat(b,"  PAGE "); ncat(b,cur/12+1); scat(b,"/"); ncat(b,(bag_n+11)/12); }
                { int w=textlen(b)*4+6; rect(pg,231-w,64,w,8,U_PANEL); text(pg,234-w,65,b,U_SOFT,1); }
                int y0=74;
                for(int i=(cur/12)*12;i<bag_n && i<(cur/12)*12+12;i++){ int k12=i%12; int col=k12/6, yy=y0+(k12%6)*7, x=10+col*114;
                    if(cur==i) ui_sel(pg,x-3,yy-1,112,7,HI);
                    gear_name(&bag[i],b); b[25]=0; text(pg,x+2,yy,b,rar_color(&bag[i]),1);
                    if(is_gear(&bag[i])){ Delta d=gear_delta(&bag[i]); int v=d.dmg+d.def+d.hp/4; if(v){ int c=v>0?C_GREEN:C_RED; rect(pg,x+101,yy+2,5,1,c); if(v>0) rect(pg,x+103,yy,1,5,c); } } }
                if(!bag_n) text(pg,12,y0+2,"EMPTY. PICK THINGS UP IN DUNGEONS",C_DGREY,1);
                ui_panel(pg,4,122,232,26);
                if(bag_n){ describe(&bag[cur],b); b[56]=0; text(pg,10,125,b,C_WHITE,1);
                    int sc=delta_text(&bag[cur],b); b[40]=0; text(pg,10,133,b, sc>0?C_GREEN:sc<0?C_RED:U_SOFT,1);
                    scpy(b,"WORTH "); ncat(b,item_value(&bag[cur])); scat(b,"G");
                    if(is_gear(&bag[cur])){ scat(b,"  SCRAP "); ncat(b,scrap_of(bag[cur].rar)); }
                    rtext(pg,231,140,b,C_GOLD); }
                foot = bag_n && is_gear(&bag[cur]) ? "A: WEAR  B: SCRAP  SEL: SELL" : bag_n ? "A: USE  B: DROP  SEL: SELL" : "";
            } else if(page==2){
                ui_panel(pg,4,38,232,60); ui_head(pg,9,41,150,"SPELLS",C_UNIQ);
                scpy(b,"MANA "); ncat(b,mp); scat(b,"/"); ncat(b,maxmp); scat(b,"  POWER "); ncat(b,st_mag); rtext(pg,231,41,b,C_CYAN);
                { int top=cur-2; if(top>NSPELL-5) top=NSPELL-5; if(top<0) top=0;
                  y=51; for(int i=top;i<top+5 && i<NSPELL;i++){ int ok=spell_ok(i); if(cur==i) ui_sel(pg,7,y-1,226,7,HI);
                    if(i==spell_sel){ rect(pg,11,y+1,3,3,C_GOLD); }
                    text(pg,17,y,spell_def[i].name, ok ? (i==spell_sel?C_GOLD:C_WHITE) : C_DGREY,1);
                    b[0]=0; ncat(b,spell_def[i].cost); scat(b," MP"); text(pg,76,y,b,ok?C_CYAN:C_DGREY,1);
                    if(ok) scpy(b,spell_def[i].desc); else if(i<SP_CORE || spell_known[i]){ scpy(b,"NEEDS "); ncat(b,spell_mag[i]); scat(b," MAGIC"); } else { scpy(b,"SPELL SHOP: "); ncat(b,spell_def[i].price); scat(b,"G"); }
                    b[28]=0; text(pg,108,y,b,ok?U_SOFT:C_DGREY,1); y+=9; } }
                ui_panel(pg,4,100,232,32); ui_head(pg,9,103,222,"HOW TO CAST",C_CYAN);
                ui_hints(pg,12,113,"SEL: CAST IT, IN A DUNGEON",C_WHITE,1);
                ui_hints(pg,12,123,"SEL+L/R: CHANGE SPELL",C_WHITE,1);
                foot="A: MAKE IT YOUR SPELL";
            } else if(page==3){
                quest_refresh();
                ui_panel(pg,4,38,232,34); ui_head(pg,9,41,140,"QUEST",C_GOLD);
                scpy(b,"FAME "); ncat(b,fame); scat(b,"  "); scat(b,fame_rank()); rtext(pg,231,41,b,C_GOLD);
                if(q_type==Q_NONE) text(pg,12,51,"NONE. VISIT YOUR SHIP'S QUEST BOARD.",C_DGREY,1);
                else { text(pg,12,51,q_name,C_WHITE,1); scpy(b, q_done ? "DONE! GO BACK TO YOUR SHIP" : "IN PROGRESS"); text(pg,12,59,b,q_done?C_GREEN:U_SOFT,1);
                    if(!q_done && q_counted(q_type)){ ui_bar(pg,130,59,70,5,q_have,q_need,C_GOLD); scpy(b,""); ncat(b,q_have); scat(b,"/"); ncat(b,q_need); text(pg,204,59,b,C_WHITE,1); }
                    if(!q_done && q_type>0 && q_type!=Q_BRING && q_type!=Q_GOODS){
                        if(!quest_home()){
                            scpy(b,"RETURN TO ");
                            if(q_world==0 && q_zone>=0 && q_zone<6) scat(b,tint_name[q_zone]);
                            else { scat(b,"WORLD "); ncat(b,(u16)q_world); }
                        }
                        else if(q_type==Q_RESCUE){ scpy(b,"EXTRA CAGES ON FLOOR B"); ncat(b,q_floor); }
                        else if(q_type==Q_SHARDS){ scpy(b,"NEXT SHARD ON FLOOR B"); ncat(b,q_floor-q_need+q_have+1); }
                        else b[0]=0;
                        if(b[0]) text(pg,12,65,b,C_CYAN,1);
                    }
                }
                ui_panel(pg,4,74,232,74); y=77;
                if(sub){
                    // A opens a live story recap; the original berry/seed
                    // research remains accessible with another A.
                    int stage=bolt_next_step();
                    ui_head(pg,9,y,222,"STORY SO FAR",C_GOLD); y+=10;
                    text(pg,12,y,story_chapter[stage],C_CYAN,1); y+=9;
                    story_journal_detail(b,sizeof b,stage);
                    text(pg,12,y,b,C_GOLD,1); y+=10;
                    for(int i=0;i<4;i++){ text(pg,12,y,story_journal_line(stage,i),C_WHITE,1); y+=9; }
                    foot="A: FIELD NOTES";
                } else {
                    if(endless){ scpy(b,"ENDLESS GALAXY  WORLD "); ncat(b,world_no); scat(b,"  DEEPEST B"); ncat(b,best_depth); text(pg,12,y,b,C_CYAN,1); y+=10; }
                    ui_head(pg,9,y,222,"WHAT YOU HAVE LEARNED",C_GREEN); y+=10;
                    text(pg,12,y,"BERRIES",U_GLOW,1); y+=8;
                    for(int i=0;i<8;i++){ scpy(b,berry_col[i]); scat(b,":"); scat(b, berry_known[i]?berry_eff[berry_map[i]]:"?"); text(pg,12+(i&3)*56,y+(i>>2)*7,b,berry_known[i]?C_WHITE:C_DGREY,1); }
                    y+=17; text(pg,12,y,"SEEDS",U_GLOW,1); y+=8;
                    for(int i=0;i<6;i++){ scpy(b,seed_look[i]); scat(b,":"); scat(b, seed_known[i]?seed_eff[seed_map[i]]:"?"); text(pg,12+(i%3)*74,y+(i/3)*7,b,seed_known[i]?C_WHITE:C_DGREY,1); }
                    foot="A: STORY RECAP";
                }
            } else if(page==4){
                ui_panel(pg,4,37,232,111); y=40;
                if(sub){ relic_shelf(pg,y); foot="A: SHOW YOUR FEATS"; }
                else {
                    ui_head(pg,9,y,150,"FEATS",C_GOLD); { int dn=0; for(int i=0;i<NACH;i++) dn+=(ach_done>>i)&1; scpy(b,""); ncat(b,dn); scat(b,"/"); ncat(b,NACH); scat(b," DONE"); rtext(pg,231,y,b,U_SOFT); } y+=9;
                    int ot=13; while(ot<NACH-1 && ((ach_done>>ot)&1)) ot++;                       // of the three ore feats only the one you are on is listed
                    for(int r=0;r<14;r++){ int i = r<13 ? r : ot; int done=(ach_done>>i)&1, hv=ach_have(i); if(hv>ach[i].goal) hv=ach[i].goal; int yy=y+r*7;
                        if(done){ rect(pg,9,yy+1,3,3,C_GOLD); } else rect(pg,9,yy+1,3,3,U_TROUGH);
                        text(pg,15,yy,ach[i].name,done?C_GOLD:C_WHITE,1); text(pg,80,yy,ach[i].what,done?U_SOFT:C_DGREY,1);
                        if(done) text(pg,190,yy,"DONE",C_GREEN,1); else { hbar(pg,184,yy+1,24,hv,ach[i].goal,C_CYAN); scpy(b,""); ncat(b,hv); scat(b,"/"); ncat(b,ach[i].goal); text(pg,211,yy,b,C_DGREY,1); } }
                    foot="A: SHOW YOUR RELICS"; }
            } else if(page==6){ if(scene!=1) ui_panel(pg,4,37,232,30); map_page(pg);
            } else if(page==8){ ui_panel(pg,4,37,232,111); extras_page(pg,cur,&extop,&foot);
            } else if(page==7){ ui_panel(pg,4,37,232,111); world_page(pg,41); foot = big_unlocked() ? "A: FAVOURITE  SEL: HOW BIG IS IT?" : "A: SAVE AS A FAVOURITE";
            } else {
                static const char *const sn[5]={"SAVE GAME","SAVE TO ANOTHER SLOT","LOAD GAME","OPTIONS","QUIT TO TITLE"};
                ui_panel(pg,4,38,232,72);
                scpy(b,"SLOT "); ncat(b,cur_slot+1); ui_head(pg,9,41,60,b,C_CYAN);
                fmt_time(b,play_secs()); scat(b," PLAYED"); text(pg,80,41,b,U_SOFT,1);
                text(pg,172,41,opt_autosave?"AUTOSAVE ON":"AUTOSAVE OFF",opt_autosave?C_GREEN:C_DGREY,1); y=51;
                for(int i=0;i<5;i++){
                    int ok = !(i<2 && (scene==2 || (scene==1 && (forge_on || base_mode))));
                    if(cur==i) ui_sel(pg,7,y-2,226,10,HI);
                    text(pg,14,y,sn[i],!ok?C_DGREY: cur==i?C_WHITE:U_SOFT,1);
                    if(i==0){ scpy(b,"SLOT "); ncat(b,cur_slot+1); text(pg,190,y,b,ok?C_CYAN:C_DGREY,1); }
                    y+=11;
                }
                if(scene==2 || (scene==1 && (forge_on || base_mode))) text(pg,12,y-2,"YOU CAN'T SAVE HERE. TRY ON A PLANET",C_DGREY,1);
                // ---- your records
                ui_panel(pg,4,112,232,36); ui_head(pg,9,115,222,"YOUR RECORDS",C_GOLD); y=125;
                { s64 kills=0; for(int i=0;i<11;i++) kills+=st_kills[i];
                  scpy(b,"PLANETS "); ncat(b,st_planets); scat(b,"   FLOORS "); ncat(b,st_floors); scat(b,"   MONSTERS "); ncat(b,kills); text(pg,12,y,b,C_WHITE,1); y+=8;
                  scpy(b,"FISH "); ncat(b,st_fish); scat(b,"   ORE "); ncat(b,st_mined); scat(b,"   DODGES "); ncat(b,st_dodges); scat(b,"   WEIRD "); ncat(b,weird_seen); text(pg,12,y,b,C_WHITE,1); }
                foot= dbg_on ? "A: CHOOSE  SELECT: DEBUG" : "A: CHOOSE";
            }
            ui_foot(pg,foot,"L R: PAGE  START: BACK");
            if(page==5 && sys_msg[0]){ char sm[40]; scpy(sm,sys_msg); sm[34]=0; rect(pg,0,150,150,10,U_BG0); text(pg,6,152,sm,sys_col,1); }
            if(menu_msg[0]){ char mm[40]; scpy(mm,menu_msg); mm[34]=0; rect(pg,0,150,150,10,U_BG0); text(pg,6,152,mm,C_GREEN,1); }
        }
        // ---- every frame: the selection bar breathes, and your bug stands in its frame on the BUG page
        tick++; oam_hide_all(); if(page==0) me_oam(0,182,76,(tick>>4)&1);
        vsync(); oam_flush(); { int s=sinx((tick*5)&255); int t=((s+16384)*16)>>15; if(t>16) t=16; BG_PAL[HI]=rgb15(24+t*2,34+t*3,64+t*5); }   // (the sprites and the colour change inside the blank, not while the picture is being drawn)
        read_keys();
        if(HIT(K_START)) break;
        if(page==5){                                                   // the Konami code here (or SELECT, once it has been typed) opens the debug menu
            int dq=0; u16 k=0; for(int i=0;i<10;i++) if(HIT(dbg_kc[i])) k=dbg_kc[i];
            if(k){ if(k==dbg_kc[dbg_kon]) dbg_kon++; else dbg_kon=(k==K_UP)?1:0; if(dbg_kon==10){ dbg_kon=0; dq=1; } }
            if(HIT(K_SEL) && dbg_on) dq=1;
            if(dq){ int r=dbg_live_menu(pg); wait_release(); dirty=1; menu_msg[0]=0; sys_msg[0]=0; if(r) break; continue; } }
        if(HIT(K_L)){ ti=(ti+8)%9; page=ord[ti]; cur=0; sub=0; dirty=1; sys_msg[0]=0; sfx(7); }
        if(HIT(K_R)){ ti=(ti+1)%9; page=ord[ti]; cur=0; sub=0; dirty=1; sys_msg[0]=0; sfx(7); }
        int nmax = page==0?4 : page==1?bag_n : page==2?NSPELL : page==5?5 : page==8?EX_N : 0;
        if(nmax){ if(HIT(K_UP)){ cur=(cur+nmax-1)%nmax; dirty=1; } if(HIT(K_DOWN)){ cur=(cur+1)%nmax; dirty=1; }
            if(page==1){ if(HIT(K_RIGHT) && cur+6<nmax){ cur+=6; dirty=1; } if(HIT(K_LEFT) && cur>=6){ cur-=6; dirty=1; } } }
        if(HIT(K_A)){
            dirty=1;
            if(page==0) st_spend(cur,pt_step,1,st_add);
            if(page==1 && bag_n){ use_index(cur); if(cur>=bag_n && cur) cur--; }
            if(page==2 && spell_ok(cur)) spell_sel=cur;
            if(page==3 || page==4){ sub^=1; sfx(2); }
            if(page==7){ int r=fav_add_here(); scpy(menu_msg, r>=0 ? "SAVED TO YOUR FAVOURITES" : r==-2 ? "IT IS ALREADY A FAVOURITE" : r==-3 ? "31 UNIVERSES IN USE" : "FAVOURITES ARE FULL (256)"); if(r>=0) sfx(6); }
            if(page==5){ sys_action(pg,cur); if(sys_req) break; }
            if(page==8){ if(extras_press(pg,cur)) break; }
        }
        if(HIT(K_B) && !HIT(K_A) && page==1 && bag_n){
            if(is_gear(&bag[cur]) && bag[cur].rar>=R_RARE &&
               !confirm(pg,bag[cur].rar==R_UNIQUE?"SCRAP THIS UNIQUE ITEM?":"SCRAP THIS RARE ITEM?","THIS CANNOT BE UNDONE")){
                dirty=1; continue;
            }
            if(is_gear(&bag[cur])){ int n=scrap_of(bag[cur].rar); scrap+=n; char m[32]; scpy(m,"SCRAPPED: +"); ncat(m,n); scat(m," TECH SCRAP"); drop_at(cur); say(m); sfx(13); }
            else drop_at(cur);
            if(cur>=bag_n && cur) cur--; dirty=1; }
        if(page==0){                                                    // BUG page: RIGHT spends a step like A, LEFT takes back this visit's points, SELECT picks the step, B undoes them all
            if(HIT(K_RIGHT)){ st_spend(cur,pt_step,1,st_add); dirty=1; }
            if(HIT(K_LEFT)){ st_spend(cur,pt_step,-1,st_add); dirty=1; }
            if(HIT(K_SEL)){ pt_step=(pt_step+1)%5; sfx(7); dirty=1; }
            if(HIT(K_B)){ for(int i=0;i<4;i++) if(st_add[i]){ s64 a=st_add[i]; st_spend(i,0,-1,st_add); (void)a; } dirty=1; } }
        if(HIT(K_SEL) && page==1 && !HIT(K_A) && !HIT(K_B)){
            if(send_pet_to_sell(pg)) cur=bag_sel;
            dirty=1;
        }
        if(HIT(K_SEL) && page==7){ if(big_unlocked()){ oam_hide_all(); oam_flush(); size_screen(pg,0); hud_now(); } else scpy(menu_msg,"LOCKED: BEAT THE ANT KING FIRST"); dirty=1; }
        if(HIT(K_UP)||HIT(K_DOWN)||HIT(K_L)||HIT(K_R)) menu_msg[0]=0;
    }
    pause_last[scene==1]=page; BG_PAL[HI]=bg_pal[HI];
    oam_hide_all(); oam_flush();
    in_menu--; wait_release();
}

// ---------------------------------------------------------------- the ship: shops, quest board
EW static Gear stock[6];
static void restock(void){ int il=dlv()*3+clampi(level); for(int i=0;i<6;i++) stock[i]=roll_gear(i<2?IT_THORN:i<4?IT_SHELL:IT_CHARM, il, 10); }
static int quest_offer_next(int type,int dir,int is_endless){
    do { type+=dir; if(type<=Q_NONE)type=NQ-1; if(type>=NQ)type=1; }
    while(is_endless && type==Q_BOSS);
    return type;
}
static void make_quest_type(int requested){
    q_type=requested>Q_NONE && requested<NQ ? requested : 1+rndi(NQ-1);
    if(q_type==Q_BOSS && endless) q_type=Q_HUNT;
    q_need=0; q_have=0; q_done=0; q_zone=zone; q_world=world_no;
    int maxf = endless ? (best_depth>3?best_depth:3) : zone_floors();
    q_floor = 1+rndi(maxf);
    q_gold = 60 + dlv()*40 + q_floor*10; q_fame = 15 + dlv()*6;
    char b[40];
    switch(q_type){
        case Q_HUNT: q_need=8+dlv()*2+rndi(6); scpy(b,"SLAY "); ncat(b,q_need); scat(b," MONSTERS"); break;
        case Q_CHAMP: q_need=1+rndi(NQCHAMP); scpy(b,"SLAY "); scat(b,quest_champ_names[q_need-1]); scat(b," ON B"); ncat(b,q_floor); q_gold+=60; q_fame+=10; break;
        case Q_FETCH: scpy(b,"FIND THE LOST TREASURE ON B"); ncat(b,q_floor); break;
        case Q_BOSS: q_floor=zone_floors(); q_gold+=150; q_fame+=25; scpy(b,"SLAY THE BOSS ON B"); ncat(b,q_floor); break;        // the zone boss waits on the last floor
        case Q_SHARDS: q_need=2+rndi(2); if(q_need>maxf) q_need=maxf; if(q_floor<q_need) q_floor=q_need; q_gold+=q_need*15; scpy(b,"FIND "); ncat(b,q_need); scat(b,q_need==1?" SHARD B":" SHARDS B"); ncat(b,q_floor-q_need+1); scat(b,"-"); ncat(b,q_floor); break;
        case Q_BRING: q_floor=rndi(4); q_need=2+rndi(3); q_gold=60+dlv()*40+q_need*20; scpy(b,"BRING "); ncat(b,q_need); scat(b," "); scat(b,bring_nm[q_floor]); break;
        case Q_GOODS: q_floor=rndi(8); q_need=3+rndi(4); q_gold=60+dlv()*40+q_need*25; scpy(b,"BRING "); ncat(b,q_need); scat(b," "); scat(b,goods[q_floor]); break;
        default: q_need=2+rndi(2); scpy(b,"FREE "); ncat(b,q_need); scat(b," CAGED BUGS"); break;
    }
    b[23]=0; scpy(q_name,b);
}
static void make_quest(void){make_quest_type(Q_NONE);}
static void (*list_desc)(int,char*,int*)=0;      // an optional second line about the picked row
static int list_pick_(volatile u16 *pg, const char *title, int n, void (*row)(int,char*,int*), int *sel, const char *help);
static int list_pick(volatile u16 *pg, const char *title, int n, void (*row)(int,char*,int*), int *sel, const char *help){ int sh=shd_begin(); int r=list_pick_(sh?VISPG:pg,title,n,row,sel,help); shd_end(sh); return r; }
static int list_pick_(volatile u16 *pg, const char *title, int n, void (*row)(int,char*,int*), int *sel, const char *help){
    int dirty=1;
    // Clamp stale menu selections before any row callback sees an index.
    if(n<=0 || *sel<0 || *sel>=n) *sel=0;
    wait_release();
    while(1){
        if(dirty){ dirty=0; char b[64]; int c;
            panel(pg,12,20,216,136,title);
            { char g[16]=""; ncat(g,gold); scat(g,"G"); int gx=222-textlen(g)*4; rect(pg,gx-9,26,5,5,C_GOLD); rect(pg,gx-8,26,2,1,U_GLGOLD); stext(pg,gx,25,g,C_GOLD); }   // your gold, with a coin
            // Keep large lists inside the 240x160 panel. Selection remains an
            // absolute item index, so all saved tracks and full inventories
            // remain reachable without drawing rows over the help/description.
            int shown=n>10?10:n, first=*sel>=shown && shown?*sel-shown+1:0;
            for(int i=first;i<first+shown;i++){ int y=37+(i-first)*8;
                c=C_GREY; row(i,b,&c); b[48]=0;
                if(i==*sel){ ui_sel(pg,16,y-1,208,8,U_SEL); if(c==C_GREY) c=C_WHITE; }
                text(pg,22,y,b,c,1);
            }
            if(first>0) text(pg,214,37,"^",C_CYAN,1);
            if(first+shown<n) text(pg,214,109,"V",C_CYAN,1);
            rect(pg,14,141,212,1,U_RAISE); ui_hints(pg,20,145,help,U_SOFT,1);
            if(list_desc && n){ int c2=C_GREY; list_desc(*sel,b,&c2); b[52]=0; rect(pg,18,120,204,1,U_RAISE); text(pg,20,124,b,c2,1); }
            if(menu_msg[0]) text(pg,20,132,menu_msg,C_GREEN,1); else if(list_desc && n){ int c2=C_GREY; list_desc(-1-*sel,b,&c2); b[52]=0; text(pg,20,132,b,c2,1); }
        }
        vsync(); read_keys();
        if(keys!=keys_old) dirty=1;
        if(n){ if(HIT(K_UP)){ *sel=(*sel+n-1)%n; menu_msg[0]=0; } if(HIT(K_DOWN)){ *sel=(*sel+1)%n; menu_msg[0]=0; } }
        if(HIT(K_B)) return -1;
        if(HIT(K_A)) return *sel;
    }
}
static const char *const sup_name[6]={"CRUMB","HEALTH POTION","MANA POTION","MYSTERY BERRY","MYSTERY SEED","WARP CRYSTAL"};
static const u8 sup_cost[6]={10,25,25,15,20,120};
static void sup_row(int i, char *b, int *c){ scpy(b,sup_name[i]); while(textlen(b)<16) scat(b," "); ncat(b,sup_cost[i]); scat(b,"G"); }
static void gear_desc(const Gear *g, int which, char *b, int *c){       // which 0: what it does. 1: how it compares
    if(which==0){ if(!g->it){ b[0]=0; return; } describe(g,b); *c=C_WHITE; }
    else { int sc=delta_text(g,b); *c = sc>0?C_GREEN:sc<0?C_RED:C_GREY; if(!is_gear(g)) b[0]=0; }
}
static void stock_desc(int i, char *b, int *c){ if(i<0) gear_desc(&stock[-1-i],1,b,c); else gear_desc(&stock[i],0,b,c); }
static void sell_desc(int i, char *b, int *c){ if(i<0){ b[0]=0; } else gear_desc(&bag[i],0,b,c); }
static void sup_desc(int i, char *b, int *c){ static const char *const d[6]={"FOOD +40","HEALTH BACK","MANA BACK","A RANDOM BERRY. TRY IT TO LEARN IT","A RANDOM SEED. TRY IT TO LEARN IT","A PORTAL HOME FROM ANY DUNGEON FLOOR"}; if(i<0){ b[0]=0; return; } scpy(b,d[i]); *c=C_WHITE; }
static void stock_row(int i, char *b, int *c){ if(!stock[i].it){ scpy(b,"SOLD"); *c=C_DGREY; return; } gear_name(&stock[i],b); b[34]=0; while(textlen(b)<35) scat(b," "); ncat(b,item_value(&stock[i])*2); scat(b,"G"); *c=rar_color(&stock[i]); }
static void sell_row(int i, char *b, int *c){ gear_name(&bag[i],b); b[34]=0; while(textlen(b)<35) scat(b," "); ncat(b,item_value(&bag[i])); scat(b,"G"); *c=rar_color(&bag[i]); }
// ---------------------------------------------------------------- the trophy case: keep it forever, or scrap it for tech
static void trophy_case(volatile u16 *pg){
    int sel=0, dirty=1; wait_release();
    while(1){
        int gi[BAGMAX], ng=0; for(int i=0;i<bag_n;i++) if(is_gear(&bag[i])) gi[ng++]=i;
        int uq[NUNIQ], nu=0; for(int k=0;k<NUNIQ;k++) if(tr_uq>>k&1) uq[nu++]=k;
        int n=ng+nu; if(sel>=n) sel=n?n-1:0;
        if(dirty){ dirty=0; char b[64];
            box(pg,12,20,216,136); text(pg,20,24,"TROPHY CASE",C_GOLD,1);
            scpy(b,"SCRAP "); ncat(b,scrap); text(pg,236-24-textlen(b)*4,24,b,C_CYAN,1);
            int tp=trophy_points(); scpy(b,"POINTS "); ncat(b,tp); scat(b,":  +"); ncat(b,tp/15); scat(b," DAMAGE  +"); ncat(b,tp/5); scat(b,"% GOLD  +"); ncat(b,tp/10); scat(b," HP");
            text(pg,20,34,b,C_WHITE,1);
            scpy(b,"KEPT "); ncat(b,tr_n[0]); scat(b," COMMON  "); ncat(b,tr_n[1]); scat(b," MAGIC  "); ncat(b,tr_n[2]); scat(b," RARE  "); ncat(b,tr_n[3]); scat(b," UNIQUE"); text(pg,20,42,b,C_GREY,1);
            int y=54;
            if(!n) text(pg,22,y,"NO GEAR IN YOUR BAG",C_DGREY,1);
            for(int i=(sel>10?sel-10:0);i<n && y<136;i++, y+=8){
                if(i<ng){ Gear *g=&bag[gi[i]]; gear_name(g,b); b[30]=0; text(pg,22,y,b,rar_color(g),1);
                    scpy(b,"KEEP +"); ncat(b,keep_points(g->rar)); scat(b,"  SCRAP "); ncat(b,scrap_of(g->rar)); text(pg,236-24-textlen(b)*4,y,b,C_DGREY,1); }
                else { scpy(b,"IN CASE: "); scat(b,uq_name[uq[i-ng]]); text(pg,22,y,b,C_UNIQ,1); text(pg,180,y,"TAKE OUT",C_DGREY,1); }
                if(i==sel) text(pg,16,y,">",C_CYAN,1); }
            text(pg,20,140, sel<ng ? "A: KEEP IT FOREVER  B: SCRAP IT  START: BACK" : "A: TAKE IT OUT TO USE  START: BACK",C_CYAN,1);
            if(menu_msg[0]) text(pg,20,148,menu_msg,C_GREEN,1); else text(pg,20,148,"KEPT THINGS ARE SAFE, EVEN IF YOU FAINT",C_DGREY,1);
        }
        vsync(); read_keys(); if(keys!=keys_old) dirty=1;
        if(n){ if(HIT(K_UP)) sel=(sel+n-1)%n; if(HIT(K_DOWN)) sel=(sel+1)%n; }
        if(HIT(K_START) || (HIT(K_B) && sel>=ng)) break;
        if(HIT(K_A) && sel<ng){ Gear *g=&bag[gi[sel]]; int r=g->rar&3;
            if(r==R_UNIQUE && (tr_uq>>(g->sub%NUNIQ)&1)){ say("ONE OF THOSE IS ALREADY IN THE CASE"); continue; }
            tr_n[r]++; if(r==R_UNIQUE) tr_uq|=1<<(g->sub%NUNIQ); drop_at(gi[sel]); recalc(); sfx(6); say(r>=R_RARE?"A FINE TROPHY!":"KEPT IN THE CASE"); }
        else if(HIT(K_A) && sel>=ng){ int k=uq[sel-ng]; Gear g={uq_it[k],(u8)k,R_UNIQUE,0,0,(u8)(5+level>99?99:5+level)};
            if(add_gear(g)){ tr_uq&=~(1<<k); tr_n[3]--; recalc(); sfx(2); } }
        else if(HIT(K_B) && sel<ng){ Gear *g=&bag[gi[sel]]; int v=scrap_of(g->rar); scrap+=v; drop_at(gi[sel]); sfx(13); char m[32]; scpy(m,"+"); ncat(m,v); scat(m," TECH SCRAP"); say(m); }
    }
    wait_release(); hud_now();
}
// ---------------------------------------------------------------- the workbench: upgrade gear with gold and what you mined
static int wb_cost_gold(const Gear *g){ return 25 + g->lvl*12 + (g->rar==R_UNIQUE?200:g->rar==R_RARE?60:g->rar==R_MAGIC?20:0); }
static int wb_good(const Gear *g){ return g->it==IT_THORN ? 4 : g->it==IT_SHELL ? 3 : 2; }     // thorns want crystals, shells amber, charms silk
static void workbench(volatile u16 *pg){
    int sel=0, dirty=1; wait_release();
    while(1){
        Gear *items[3+BAGMAX]; int n=0; items[n++]=&eqw; items[n++]=&eqa; items[n++]=&eqc;
        for(int i=0;i<bag_n;i++) if(is_gear(&bag[i])) items[n++]=&bag[i];
        if(sel>=n) sel=n-1;
        if(dirty){ dirty=0; char b[64];
            box(pg,12,20,216,136); text(pg,20,24,"WORKBENCH",C_GOLD,1);
            scpy(b,"G"); ncat(b,gold); scat(b,"  AMBER "); ncat(b,cargo[3]); scat(b,"  CRYSTALS "); ncat(b,cargo[4]); scat(b,"  SILK "); ncat(b,cargo[2]); rtext(pg,224,24,b,C_CYAN);
            int y=36;
            for(int i=(sel>9?sel-9:0);i<n && y<118;i++,y+=8){ Gear *g=items[i]; if(i==sel) text(pg,16,y,">",C_CYAN,1);
                if(!g->it){ text(pg,22,y, i==0?"BITE: NOTHING":i==1?"WEAR: NOTHING":"CHARM: NOTHING",C_DGREY,1); continue; }
                scpy(b, i<3 ? (i==0?"BITE: ":i==1?"WEAR: ":"CHARM: ") : "BAG: "); char nm[40]; gear_name(g,nm); nm[26]=0; scat(b,nm); scat(b," +"); ncat(b,g->lvl); text(pg,22,y,b,rar_color(g),1); }
            Gear *g=items[sel];
            if(g->it){ int gd=wb_good(g); scpy(b,"UPGRADE: "); ncat(b,wb_cost_gold(g)); scat(b,"G + 2 "); scat(b,goods[gd]); scat(b,"   HAVE "); ncat(b,cargo[gd]);
                int ok = gold>=wb_cost_gold(g) && cargo[gd]>=2 && g->lvl<97; text(pg,20,124,b,ok?C_GREEN:C_RED,1);
                Gear t=*g; t.lvl+=2; Delta d=gear_delta(&t); Gear old=*g; *g=t; recalc(); *g=old; recalc();
                scpy(b,"NEXT: "); if(g->it==IT_THORN){ scat(b,"DAMAGE "); ncat(b,weapon_base(g)); scat(b," -> "); ncat(b,weapon_base(&t)); } else if(g->it==IT_SHELL){ scat(b,"DEFENCE "); ncat(b,armor_base(g)); scat(b," -> "); ncat(b,armor_base(&t)); } else { scat(b,"STRONGER CHARM EFFECTS"); } (void)d;
                text(pg,20,132,b,C_WHITE,1); }
            if(menu_msg[0]) text(pg,20,140,menu_msg,C_GREEN,1);
            ui_lhint(pg,20,148,"A: UPGRADE  B: BACK   MINE GOODS ON PLANETS",C_CYAN); }
        vsync(); read_keys(); if(keys!=keys_old) dirty=1;
        if(HIT(K_UP)){ sel=(sel+n-1)%n; menu_msg[0]=0; } if(HIT(K_DOWN)){ sel=(sel+1)%n; menu_msg[0]=0; }
        if(HIT(K_B)||HIT(K_START)) break;
        if(HIT(K_A)){ Gear *g=items[sel]; if(!g->it){ say("NOTHING THERE TO UPGRADE"); continue; } int gd=wb_good(g), c=wb_cost_gold(g);
            if(g->lvl>=97) say("IT CAN'T GET ANY BETTER"); else if(gold<c) say("NOT ENOUGH GOLD"); else if(cargo[gd]<2){ char m[40]; scpy(m,"YOU NEED 2 "); scat(m,goods[gd]); scat(m,". MINE SOME"); say(m); }
            else { gold-=c; cargo[gd]-=2; g->lvl+=2; recalc(); sfx(6); char m[40]; scpy(m,"UPGRADED TO +"); ncat(m,g->lvl); say(m); hud_now(); } }
    }
    wait_release();
}
static int make_ship(volatile u16 *pg, int first);
static int enter_dungeon_flag; static int forge_menu(volatile u16 *pg); static int fuel_max(void);
// ---------------------------------------------------------------- the spell shop: Attack, Defense and Summon spells, from a few gold to a fortune
EW static int sp_shop_id[NSPELL];
static void spshop_row(int i, char *b, int *c){ int id=sp_shop_id[i]; scpy(b,spell_def[id].name); while(textlen(b)<14) scat(b," "); ncat(b,spell_def[id].cost); scat(b," MP"); while(textlen(b)<24) scat(b," ");
    if(spell_known[id]){ scat(b,"OWNED"); *c=C_DGREY; } else { ncat(b,spell_def[id].price); scat(b,"G"); *c=gold>=spell_def[id].price?C_GOLD:C_RED; } }
static void spshop_desc(int i, char *b, int *c){ if(i<0){ b[0]=0; return; } int id=sp_shop_id[i]; scpy(b,"MAGIC "); ncat(b,spell_mag[id]); scat(b,": "); scat(b,spell_def[id].desc); *c = st_mag>=spell_mag[id] ? C_GREEN : C_RED; }      // green when your magic is high enough to cast it
static void spcls_row(int i, char *b, int *c){ int own=0, all=0; for(int k=SP_CORE;k<NSPELL;k++) if(spell_def[k].cls==i){ all++; if(spell_known[k]) own++; }
    scpy(b,spell_cls_name[i]); while(textlen(b)<16) scat(b," "); ncat(b,own); scat(b,"/"); ncat(b,all); scat(b," OWNED"); *c=C_WHITE; }
static void spcls_desc(int i, char *b, int *c){ static const char *const d[3]={"FIRE, LIGHTNING, POISON AND STORMS","HEALS, SHIELDS, SPEED AND MANA","FRIENDS AND SPIRITS THAT FIGHT FOR YOU"}; if(i<0){ b[0]=0; return; } scpy(b,d[i]); *c=C_WHITE; }
static void spell_shop_(volatile u16 *pg);
static void spell_shop(volatile u16 *pg){ int sh=shd_begin(); spell_shop_(sh?VISPG:pg); shd_end(sh); }
static void spell_shop_(volatile u16 *pg){
    int c0=0;
    while(1){ list_desc=spcls_desc; int r=list_pick(pg,"SPELL SHOP",3,spcls_row,&c0,"A: OPEN  B: BACK"); if(r<0) break;
        int n=0; for(int k=SP_CORE;k<NSPELL;k++) if(spell_def[k].cls==r) sp_shop_id[n++]=k;
        int s2=0, q; list_desc=spshop_desc;
        while((q=list_pick(pg,spell_cls_name[r],n,spshop_row,&s2,"A: BUY  B: BACK"))>=0){
            int id=sp_shop_id[q]; if(spell_known[id]){ say("YOU ALREADY KNOW IT"); continue; }
            if(gold<spell_def[id].price){ say("NOT ENOUGH GOLD"); continue; }
            gold-=spell_def[id].price; spell_known[id]=1; say("SPELL LEARNED!"); sfx(7); hud_now(); } }
    list_desc=0;
}

// ---------------------------------------------------------------- MINING (the ship menu): sell ore, upgrade your tool, look in the ore bag
static const u16 ore_up_gold[4]={0,100,350,1200}; static const u8 ore_up_o1[4]={0,0,4,10}, ore_up_n1[4]={0,0,12,10}, ore_up_o2[4]={0,0,5,8}, ore_up_n2[4]={0,0,8,8};     // what the next tool costs: gold, and two kinds of ore
static int ore_bagn(void){ int n=0; for(int i=4;i<NORE;i++) n+=ore_n[i]; return n; }
static int ore_sellval(void){ int g=0; for(int i=4;i<NORE;i++){ int p=ore_px(i); g+=ore_n[i]*p+ore_rich[i]*p/2+ore_prist[i]*p*2; } return g; }          // rich ore pays +50%, pristine 3x
static int ore_can_up(void){ int t=ore_tool+1; if(t>3) return 0; return gold>=ore_up_gold[t] && ore_n[ore_up_o1[t]]>=ore_up_n1[t] && ore_n[ore_up_o2[t]]>=ore_up_n2[t]; }
// ---- the smelter (Phase 4, basic): ore -> bars (takes play time) -> parts -> tools. Opened from the MINING menu.
#define SM_PS 9                                        // rows per page: with more than that, the last row turns the page
EW static u8 sm_view[NREC]; static int sm_nv, sm_pg, sm_sbase, sm_sn;      // the recipes the open list shows (kind 0 / kinds 1-2 / kinds 3+), its page; the stock list's first item and length
static void sm_build(int g){ sm_nv=0; sm_pg=0; for(int r=0;r<NREC;r++){ int k=sm_rec[r].kind; if((g==0&&k==0)||(g==1&&(k==1||k==2))||(g==2&&k>=3)) sm_view[sm_nv++]=(u8)r; } }
static int sm_pages(int n){ return n<=SM_PS+1 ? 1 : (n+SM_PS-1)/SM_PS; }
static int sm_cnt(int n, int pg){ if(sm_pages(n)==1) return n; int c=n-pg*SM_PS; return c>SM_PS?SM_PS:c; }    // items on this page
static int sm_rows(int n, int pg){ return sm_cnt(n,pg) + (sm_pages(n)>1 ? 1 : 0); }                          // plus the "next page" row
static void sm_next(char *b, int *c, int n, int pg){ scpy(b,"NEXT PAGE  "); ncat(b,pg+1); scat(b,"/"); ncat(b,sm_pages(n)); *c=C_CYAN; }
static const char *sm_outname(int r){ const Recipe *q=&sm_rec[r]; return q->kind>=3 ? sp_name[q->kind-3] : q->kind==2 ? ore_tool_name[q->out] : sm_name[q->out]; }
static void sm_cost(int r, char *b){ const Recipe *q=&sm_rec[r]; int k=q->kind?1:0;
    ncat(b,q->na); scat(b," "); scat(b,k?sm_name[q->a]:ore_def[q->a].name);
    if(q->nb){ scat(b," + "); ncat(b,q->nb); scat(b," "); scat(b,k?sm_name[q->b]:ore_def[q->b].name); } }
static void sm_row(int i, char *b, int *c){ if(i>=sm_cnt(sm_nv,sm_pg)){ sm_next(b,c,sm_nv,sm_pg); return; } int r=sm_view[sm_pg*SM_PS+i]; const Recipe *q=&sm_rec[r]; scpy(b,sm_outname(r)); while(textlen(b)<13) scat(b," "); sm_cost(r,b);
    *c = ((q->kind<=1 && !sm_room(q->out)) || (q->kind==2 && ore_tool>=q->out) || (q->kind>=3 && sp_have(q->kind)>=sp_cap(q->kind))) ? C_DGREY : sm_batches(r)>0 ? C_GREEN : C_WHITE; }
static void sm_job_line(char *b, int *c){ b[0]=0; if(!sm_job) return;
    if(sm_ready()){ if(!sm_room(sm_rec[sm_job-1].out)){ scpy(b,"BAR STOCK FULL! SELL SOME"); *c=C_RED; } else { scpy(b,"SMELT DONE! A: COLLECT"); *c=C_GREEN; } return; }
    scpy(b,"SMELTING "); ncat(b,sm_jn); scat(b," "); scat(b,sm_name[sm_rec[sm_job-1].out]); scat(b,": "); ncat(b,sm_left()); scat(b,"S LEFT"); *c=C_GOLD; }
static void sm_rdesc(int i, char *b, int *c){ b[0]=0; *c=C_GREY; if(i<0){ sm_job_line(b,c); return; }
    if(i>=sm_cnt(sm_nv,sm_pg)){ scpy(b,"A: SHOW THE NEXT PAGE"); return; }
    int r=sm_view[sm_pg*SM_PS+i]; const Recipe *q=&sm_rec[r];
    if(q->kind==0){ if(!sm_room(q->out)){ scpy(b,"BAR STOCK FULL. SELL SOME"); *c=C_RED; } else { scpy(b,"MAKES 1 PER "); ncat(b,q->na); scat(b," "); scat(b,ore_def[q->a].name); scat(b,". "); ncat(b,SM_SECS); scat(b,"S EACH"); } }
    else if(q->kind==1){ if(!sm_room(q->out)){ scpy(b,"PART STOCK FULL. SELL SOME"); *c=C_RED; } else { scpy(b,"YOU HAVE "); ncat(b,sm_n[q->out]); scat(b,"  YOU CAN MAKE "); ncat(b,sm_batches(r)); } }
    else if(q->kind>=3){ if(sp_have(q->kind)>=sp_cap(q->kind)) scpy(b,"FULLY FITTED"); else { scpy(b,"FITTED "); ncat(b,sp_have(q->kind)); scat(b,"/"); ncat(b,sp_cap(q->kind)); scat(b,". "); scat(b,sp_what[q->kind-3]); } }
    else { if(ore_tool>=q->out) scpy(b,"YOU ALREADY MINE WITH THIS OR BETTER"); else if(ore_tool<q->out-1){ scpy(b,"FIRST MAKE THE "); scat(b,ore_tool_name[q->out-1]); } else scpy(b,"IT REPLACES YOUR MINING TOOL"); } }
static void sm_make(int r){
    const Recipe *q=&sm_rec[r]; char b[44];
    if(sm_ready()){ int o=sm_rec[sm_job-1].out, n=sm_collect(); if(!n){ say("BAR STOCK FULL. SELL SOME FIRST"); return; }
        scpy(b,"COLLECTED "); ncat(b,n); scat(b," "); scat(b,sm_name[o]); say(b); sfx(7); return; }
    if(q->kind==0){
        if(sm_job){ scpy(b,"THE SMELTER IS BUSY: "); ncat(b,sm_left()); scat(b,"S"); say(b); return; }
        int room=sm_room(q->out); if(!room){ say("BAR STOCK FULL. SELL SOME FIRST"); return; }
        int n=sm_batches(r); if(n<1){ say("NOT ENOUGH ORE"); return; } if(n>SM_MAXB) n=SM_MAXB; if(n>room) n=room;
        ore_take(q->a,q->na*n); if(q->nb) ore_take(q->b,q->nb*n);
        sm_job=(u8)(r+1); sm_jn=(u8)n; sm_done=play_secs()+SM_SECS*n;
        scpy(b,"SMELTING "); ncat(b,n); scat(b," "); scat(b,sm_name[q->out]); scat(b," ("); ncat(b,SM_SECS*n); scat(b,"S)"); say(b); sfx(6); return; }
    if(q->kind>=3 && sp_have(q->kind)>=sp_cap(q->kind)){ say("THAT PART IS FULLY FITTED"); return; }
    if(q->kind==2){ if(ore_tool>=q->out){ say("YOU HAVE ONE ALREADY"); return; } if(ore_tool<q->out-1){ scpy(b,"FIRST MAKE THE "); scat(b,ore_tool_name[q->out-1]); say(b); return; } }
    if(q->kind==1 && !sm_room(q->out)){ say("PART STOCK FULL. SELL SOME FIRST"); return; }
    if(sm_batches(r)<1){ say("NOT ENOUGH BARS OR PARTS"); return; }
    sm_n[q->a]-=(u16)q->na; if(q->nb) sm_n[q->b]-=(u16)q->nb;
    if(q->kind==1){ sm_n[q->out]++; scpy(b,"MADE 1 "); scat(b,sm_name[q->out]); say(b); sfx(6); }
    else if(q->kind>=3){ sp_add(q->kind); scpy(b,sp_name[q->kind-3]); scat(b," FITTED: "); ncat(b,sp_have(q->kind)); scat(b,"/"); ncat(b,sp_cap(q->kind)); say(b); sfx(6); }
    else { ore_tool=q->out; scpy(b,"NOW YOU MINE WITH: "); scat(b,ore_tool_name[q->out]); say(b); sfx(6); hud_now(); } }
static void sm_srow(int i, char *b, int *c){ if(i>=sm_cnt(sm_sn,sm_pg)){ sm_next(b,c,sm_sn,sm_pg); return; } int m=sm_sbase+sm_pg*SM_PS+i; scpy(b,sm_name[m]); while(textlen(b)<14) scat(b," "); ncat(b,sm_n[m]); while(textlen(b)<22) scat(b," "); ncat(b,sm_px(m)); scat(b,"G EACH"); *c=sm_n[m]?C_WHITE:C_DGREY; }
static void smelter_row(int i, char *b, int *c){ *c=C_WHITE;
    if(i==0){ scpy(b,"SMELT ORE"); while(textlen(b)<20) scat(b," "); if(sm_ready()){ if(!sm_room(sm_rec[sm_job-1].out)){ scat(b,"STOCK FULL"); *c=C_RED; } else { scat(b,"DONE!"); *c=C_GREEN; } } else if(sm_job){ ncat(b,sm_left()); scat(b,"S LEFT"); *c=C_GOLD; } }
    else if(i==1) scpy(b,"MAKE PARTS AND TOOLS");
    else if(i==2){ scpy(b,"BARS"); while(textlen(b)<20) scat(b," "); int n=0; for(int k=0;k<7;k++) n+=sm_n[k]; ncat(b,n); }
    else if(i==3){ scpy(b,"PARTS"); while(textlen(b)<20) scat(b," "); int n=0; for(int k=7;k<NMAT;k++) n+=sm_n[k]; ncat(b,n); }
    else if(i==4){ scpy(b,"SHIP PARTS"); while(textlen(b)<20) scat(b," "); { int t=hull_plates+sp_n[0]+sp_n[1]+sp_n[2]; ncat(b,t); scat(b,"/"); ncat(b,HP_MAX+3*SP_MAX); *c=t>=HP_MAX+3*SP_MAX?C_DGREY:C_CYAN; } }
    else { scpy(b,"SELL BARS AND PARTS"); while(textlen(b)<20) scat(b," "); ncat(b,sm_value()); scat(b,"G"); *c=sm_value()?C_GOLD:C_DGREY; } }
static void smelter_desc(int i, char *b, int *c){ b[0]=0; *c=C_GREY; if(i<0){ sm_job_line(b,c); return; }
    if(i==0) scpy(b,"MELT ORE INTO BARS WHILE YOU PLAY"); else if(i==1) scpy(b,"BARS MAKE PARTS, PARTS MAKE TOOLS");
    else if(i==2) scpy(b,"WHAT THE SMELTER HAS MADE"); else if(i==3) scpy(b,"FOR TOOLS, AND FOR LATER"); else if(i==4) scpy(b,"HULL PLATES, ENGINE TUNES, LENSES, SHIELD CELLS"); else scpy(b,"SELL EVERY BAR AND PART YOU HOLD"); }
static void smelter_menu_(volatile u16 *pg);
static void smelter_menu(volatile u16 *pg){ int sh=shd_begin(); smelter_menu_(sh?VISPG:pg); shd_end(sh); }
static void smelter_menu_(volatile u16 *pg){
    int s0=0, r;
    { int o=sm_job?sm_rec[sm_job-1].out:0, n=sm_collect(); if(n){ char b[40]; scpy(b,"SMELT DONE: +"); ncat(b,n); scat(b," "); scat(b,sm_name[o]); say(b); sfx(7); } }
    while(1){ list_desc=smelter_desc; r=list_pick(pg,"SMELTER",6,smelter_row,&s0,"A: CHOOSE  B: BACK"); if(r<0) break;
        if(r==0||r==1||r==4){ int s1=0, q; sm_build(r==0?0:r==1?1:2); list_desc=sm_rdesc;
            while((q=list_pick(pg, r==0?"SMELT ORE":r==1?"PARTS AND TOOLS":"SHIP PARTS", sm_rows(sm_nv,sm_pg), sm_row, &s1, r==0?"A: SMELT  B: BACK":r==1?"A: MAKE  B: BACK":"A: FIT  B: BACK"))>=0){
                if(q>=sm_cnt(sm_nv,sm_pg)){ sm_pg=(sm_pg+1)%sm_pages(sm_nv); s1=0; } else sm_make(sm_view[sm_pg*SM_PS+q]); } }
        else if(r==2||r==3){ int s1=0; sm_sbase = r==2 ? 0 : 7; sm_sn = r==2 ? 7 : NMAT-7; sm_pg=0; list_desc=0;
            while(list_pick(pg, r==2?"BARS":"PARTS", sm_rows(sm_sn,sm_pg), sm_srow, &s1, "A: NEXT PAGE  B: BACK")>=0){ if(sm_pages(sm_sn)>1){ sm_pg=(sm_pg+1)%sm_pages(sm_sn); s1=0; } } }
        else { int v=sm_value(); if(!v){ say("NOTHING TO SELL"); continue; } s64 g0=gold; earn(v); for(int i=0;i<NMAT;i++) sm_n[i]=0; char b[40]; scpy(b,"SOLD: +"); ncat(b,(int)(gold-g0)); scat(b,"G"); say(b); sfx(7); hud_now(); } }
    list_desc=0;
}
static void mn_row(int i, char *b, int *c){
    if(i==0){ scpy(b,"SELL ALL ORE"); while(textlen(b)<20) scat(b," "); ncat(b,ore_sellval()); scat(b,"G"); *c=ore_bagn()?C_GOLD:C_DGREY; }
    else if(i==1){ scpy(b,"UPGRADE YOUR TOOL"); while(textlen(b)<20) scat(b," "); if(ore_tool<3){ scat(b,ore_tool_name[ore_tool+1]); *c=ore_can_up()?C_CYAN:C_WHITE; } else { scat(b,"MAXED"); *c=C_DGREY; } }
    else if(i==2){ scpy(b,"ORE BAG"); while(textlen(b)<20) scat(b," "); ncat(b,ore_bagn()); scat(b," ORES"); *c=C_WHITE; }
    else { scpy(b,"SMELTER"); while(textlen(b)<20) scat(b," "); if(sm_ready()){ if(!sm_room(sm_rec[sm_job-1].out)){ scat(b,"STOCK FULL"); *c=C_RED; } else { scat(b,"DONE!"); *c=C_GREEN; } } else if(sm_job){ ncat(b,sm_left()); scat(b,"S LEFT"); *c=C_GOLD; } else { scat(b,"BARS, PARTS, TOOLS"); *c=C_CYAN; } } }
static void mn_desc(int i, char *b, int *c){ b[0]=0; *c=C_GREY;
    if(i==0) scpy(b,"SELL EVERY ORE YOU CARRY (STATIONS PAY BY WORLD)");
    else if(i==1){ if(ore_tool>=3){ scpy(b,"YOUR LASER CUTTER BREAKS ANY VEIN"); return; } int t=ore_tool+1; scpy(b,"COSTS "); ncat(b,ore_up_gold[t]); scat(b,"G");
        if(ore_up_n1[t]){ scat(b," "); ncat(b,ore_up_n1[t]); scat(b," "); scat(b,ore_def[ore_up_o1[t]].name); } if(ore_up_n2[t]){ scat(b," "); ncat(b,ore_up_n2[t]); scat(b," "); scat(b,ore_def[ore_up_o2[t]].name); }
        *c=ore_can_up()?C_GREEN:C_RED; }
    else if(i==2) scpy(b,"WHAT YOU CARRY, AND WHAT IT IS WORTH");
    else scpy(b,"MELT ORE, MAKE PARTS, BUILD BETTER TOOLS"); }
static void ob_row(int i, char *b, int *c){ int o=4+i; scpy(b,ore_def[o].name); while(textlen(b)<14) scat(b," "); ncat(b,ore_n[o]); while(textlen(b)<19) scat(b," "); if(ore_rich[o]||ore_prist[o]){ scat(b,"R"); ncat(b,ore_rich[o]); scat(b," P"); ncat(b,ore_prist[o]); } else { scat(b,"T"); ncat(b,ore_def[o].tier); } while(textlen(b)<26) scat(b," "); ncat(b,ore_px(o)); scat(b,"G EACH"); *c=ore_n[o]?C_WHITE:C_DGREY; }
static void ob_desc(int i, char *b, int *c){ b[0]=0; *c=C_GREY; if(i<0) return; int o=4+i; scpy(b,"MINED "); ncat(b,ml_n[i]); scat(b,"  NEEDS A "); scat(b,ore_tool_name[ore_need_tool(o)]); scat(b,ore_need_tool(o)<=ore_tool?" (YOU CAN)":" (YOU CAN'T YET)"); *c=ore_need_tool(o)<=ore_tool?C_GREEN:C_RED; }
static void mining_menu_(volatile u16 *pg);
static void mining_menu(volatile u16 *pg){ int sh=shd_begin(); mining_menu_(sh?VISPG:pg); shd_end(sh); }
static void mining_menu_(volatile u16 *pg){
    int s0=0, r;
    while(1){ list_desc=mn_desc; r=list_pick(pg,"MINING",4,mn_row,&s0,"A: CHOOSE  B: BACK"); if(r<0) break;
        if(r==0){ int v=ore_sellval(); if(!v){ say("NO ORE TO SELL"); continue; } s64 g0=gold; earn(v); ore_clear_sold(); char b[40]; scpy(b,"SOLD ORE: +"); ncat(b,(int)(gold-g0)); scat(b,"G"); say(b); sfx(7); hud_now(); }
        else if(r==1){ if(ore_tool>=3){ say("YOU HAVE THE BEST TOOL"); continue; } if(!ore_can_up()){ say("NOT ENOUGH GOLD OR ORE"); continue; }
            int t=ore_tool+1; gold-=ore_up_gold[t]; ore_take(ore_up_o1[t],ore_up_n1[t]); ore_take(ore_up_o2[t],ore_up_n2[t]); ore_tool=(u8)t;
            char b[40]; scpy(b,"NOW YOU MINE WITH: "); scat(b,ore_tool_name[t]); say(b); sfx(6); hud_now(); }
        else if(r==2){ int s1=0; list_desc=ob_desc; while(list_pick(pg,"ORE BAG",NORE-4,ob_row,&s1,"B: BACK")>=0){} }
        else smelter_menu(pg); }
    list_desc=0;
}

static int wrap_text(volatile u16 *pg, int x, int y, int maxc, const char *s, int col, int maxl){       // words wrapped to maxc letters a line; returns how many lines it drew
    char ln[48]; int l=0; if(maxc>46) maxc=46; while(*s==' ') s++;
    while(*s && l<maxl){ int n=0; while(s[n] && n<maxc) n++;
        if(s[n]){ int k=n; while(k>0 && s[k]!=' ') k--; if(k>0) n=k; }                                  // more text follows: break at the last space that fits
        for(int i=0;i<n;i++) ln[i]=s[i]; ln[n]=0; while(n>0 && ln[n-1]==' ') ln[--n]=0;
        text(pg,x,y+l*8,ln,col,1); l++; s+=n; while(*s==' ') s++; }
    return l; }
#define SK_X 150            // the ship card on the right of the ship menu: a little spinning 3D copy of your ship, its name and four gauges
#define SK_Y 52
#define SK_W 74
#define SK_H 44
static void shop_prev_copy(volatile u16 *pg, volatile u16 *bp){ for(int y=SK_Y;y<SK_Y+SK_H;y++){ volatile u16 *src=bp+y*120+SK_X/2, *dst=pg+y*120+SK_X/2; for(int x=0;x<SK_W/2;x++) dst[x]=src[x]; } }
// ---- the ship menu: four tabs (L/R or LEFT/RIGHT), a few big rows on each, and a line that says what the row does.
// the ids below are the old row numbers, so every action further down is unchanged. START = take off from any tab.
// Shipboard field manual. Read only on demand; no gameplay tick or saved state.
#define NFIELD 12
#define FIELD_VISIBLE 8
static const char *const field_title[NFIELD]={"FIRST EXPEDITION","DUNGEON COMBAT","MINING AND CRAFTING","SPACE PILOTING","TRADE AND QUESTS","BUDDY AND GEAR","EXPLORING NEW WORLDS","KART AND CHALLENGES","HAZARDS AND FLOOR GOALS","PILOT NAVIGATION AND TRADE","RACE CHECKPOINTS","CHOOSING CONTRACTS"};
static const char *const field_lines[NFIELD][6]={
    {"FOLLOW THE GOLD ARROW TO THE DOOR.","TAP SELECT TO CHANGE PLANET CAMERA.","HOLD SELECT + L/R: PREV/NEXT TARGET.","A OPENS DOORS AND TALKS TO LOCALS.","BUY FOOD AND POTIONS AT YOUR SHIP.","START OPENS YOUR BAG, MAP AND QUEST."},
    {"RED EXCLAMATION MARKS AN ATTACK.","STEP BACK OR STRAFE BEFORE IT LANDS.","DOUBLE TAP L OR R TO DODGE SIDEWAYS.","THREE BITES IN A ROW TRIGGER CRUNCH.","HOLD SELECT TO AIM A LEARNED SPELL.","KEEP A WARP CRYSTAL FOR YOUR RETURN."},
    {"BITE A VEIN WITH THE RIGHT TOOL TIER.","RICHER ORE IS FOUND IN DEEPER SHAFTS.","A FULL ORE BAG LEAVES THE VEIN INTACT.","USE CARE > MINING TO UPGRADE YOUR TOOL.","AT THE WORKBENCH, UPGRADE YOUR GEAR.","KEEP ORE FOR SMELTING OR SELL FOR GOLD."},
    {"B THRUSTS. R BRAKES AND TRACTORS LOOT.","SLOW DOWN BEFORE LANDING OR DOCKING.","HOLD L + A TO FIRE NEAR LANDING ZONES.","UP DIVES AND DOWN CLIMBS IN 3D FLIGHT.","START CHANGES VIEW. SELECT OPENS MAP.","GREEN FUEL. CYAN REPAIR. GOLD CARGO."},
    {"STATIONS BUY AND SELL CARGO GOODS.","PRICES CHANGE WITH THE LOCAL ECONOMY.","SHOP > QUEST BOARD OFFERS SIDE JOBS.","CHECK THE LISTED WORLD AND FLOOR.","BRING JOBS USE GOODS ALREADY IN YOUR BAG.","CLAIM REWARDS BEFORE TAKING A NEW JOB."},
    {"FEED BUDDY FISH TO CHANGE HIS FORM.","YOUR PET GAINS LEVELS AS YOU GAIN XP.","COMPARE GEAR ON THE START > GEAR PAGE.","A EQUIPS AN ITEM FROM YOUR BAG.","CARE HEALS BOTH YOU AND BUDDY.","KEEP UNIQUES SAFE IN THE TROPHY CASE."},
    {"CITIES HAVE SHOPS AND LOCAL JOBS.","RUINS CAN HIDE RIDDLES AND REWARDS.","LOOK FOR RESOURCE NODES AND FOSSILS.","WEATHER AND GRAVITY CHANGE HOW YOU MOVE.","CHECK YOUR FUEL BEFORE A LONG JUMP.","TALK TO BOLT FOR THE NEXT STORY GOAL."},
    {"GO > KART CLUB OPENS THE RACING MODE.","TRY DIFFERENT KARTS AND TRACKS.","THE TRACK MAKER BUILDS CUSTOM COURSES.","REVISIT A CLEARED WORLD FOR A NEW TIER.","HIGHER TIERS HAVE STRONGER ENEMIES.","START > EXTRAS SHOWS UNLOCK CONDITIONS."},
    {"GAS AND CAVE-IN TIMERS WARN OF DANGER.","KEEP MOVING WHEN THE CEILING RUMBLES.","USE PROTECTIVE GEAR IN GAS POCKETS.","ELITE HUNTS TRACK THE REMAINING GOAL.","SPEED RUNS KEEP TIME ON REVISITED FLOORS.","FULL BAG? DROP OR SELL LOOT AT SHIP."},
    {"PORT AND WORLD SHOW RANGE AND HEADING.","TURN TO AHEAD, THRUST, THEN BRAKE.","MATCH A FAST ROCK BEFORE LANDING.","L + A FIRES EVEN NEAR AN APPROACH.","MARKET SUGGESTS A REACHABLE NEXT SALE.","THE PRICE PREMIUM EXCLUDES FUEL COST."},
    {"FOLLOW THE GOLD CROSS ON THE MINIMAP.","THE HUD SHOWS YOUR REQUIRED NEXT GATE.","A RED CROSS MEANS YOU MISSED A GATE.","TURN BACK AND PASS THE RED CHECKPOINT.","BRAKE BEFORE SHARP BENDS OR JUMPS.","EVERY LAP NEEDS ALL GATES IN ORDER."},
    {"OPEN SHOP > QUEST BOARD AT YOUR SHIP.","USE L AND R TO BROWSE OTHER CONTRACTS.","PICK HUNTS, RESCUES OR DELIVERY JOBS.","CHECK THE TARGET WORLD AND FLOOR.","YOUR ACTIVE JOB STAYS UNTIL CLAIMED.","RETURN TO THE SHIP TO COLLECT YOUR PRIZE."}
};
static void field_guide(volatile u16 *pg){
    int sel=0,top=0,dirty=1; wait_release();
    while(1){
        if(dirty){ dirty=0; panel(pg,12,20,216,136,"FIELD GUIDE");
            if(sel<top)top=sel;if(sel>=top+FIELD_VISIBLE)top=sel-FIELD_VISIBLE+1;
            for(int i=top;i<top+FIELD_VISIBLE&&i<NFIELD;i++){ int y=39+(i-top)*12;
                if(i==sel) ui_sel(pg,18,y-2,204,11,U_SEL);
                text(pg,24,y,field_title[i],i==sel?C_WHITE:C_GREY,1);
            }
            if(top>0)text(pg,218,39,"^",C_GOLD,1);
            if(top+FIELD_VISIBLE<NFIELD)text(pg,218,123,"V",C_GOLD,1);
            ui_lhint(pg,20,143,"UP/DOWN: SCROLL   A: READ   B: BACK",U_SOFT);
        }
        vsync(); read_keys();
        if(HIT(K_B)){ wait_release(); return; }
        if(HIT(K_UP)){ sel=(sel+NFIELD-1)%NFIELD; dirty=1; }
        if(HIT(K_DOWN)){ sel=(sel+1)%NFIELD; dirty=1; }
        if(HIT(K_A)){ card(pg,field_title[sel],field_lines[sel],6); dirty=1; }
    }
}
static const u8 shop_tab_n[4]={3,5,5,5};
static const u8 shop_tab_id[4][5]={{0,14,13,0,0},{1,15,2,3,4},{5,6,8,7,16},{9,12,10,11,17}};
static const char *const shop_tab_nm[4]={"GO","SHOP","CARE","YOU"};
static const char *const shop_nm[18]={"LAUNCH INTO SPACE","SUPPLIES","GEAR SHOP","SELL LOOT","QUEST BOARD","HEAL YOU AND BUDDY","IDENTIFY","TROPHY CASE","WORKBENCH","MIRROR","HANGAR","TALK TO BOLT","YOUR SHAPE","DUNGEON FORGE","KART CLUB","SPELL SHOP","MINING","FIELD GUIDE"};
static const char *const shop_ds[18]={"TAKE OFF FOR THE NEXT STAR","CRUMBS, POTIONS, BERRIES, SEEDS AND WARPS","BUY GEAR FOR YOUR BITE, SHELL AND CHARM","SELL WHAT YOU ARE CARRYING FOR GOLD","TAKE A JOB FOR FAME, GOLD AND A PRIZE","FULL HEARTS AND MANA FOR YOU AND BUDDY","LEARN WHAT AN UNKNOWN BERRY OR SEED DOES","KEEP OR SCRAP YOUR BEST FINDS","UPGRADE GEAR WITH GOLD AND MINED GOODS","REMAKE YOUR LOOK","REDESIGN YOUR SHIP IN 3D","HE ALWAYS KNOWS WHAT TO DO NEXT","SWITCH BETWEEN THE SHAPES YOU HAVE BEEN","ENTER THE DUNGEON FORGE","RACE ANY TIME AND BUILD YOUR OWN TRACKS","BUY ATTACK, DEFENSE AND SUMMON SPELLS","SELL ORE, UPGRADE YOUR TOOL, SEE YOUR ORE BAG","READ BOLT\'S PRACTICAL FIELD MANUAL"};
// ---------------------------------------------------------------- THE MARKET: supplies, gear, selling and buyback in one stall
// Four tabs (L/R). Every row has a picture card (icon, name, rarity, what it does, how it compares to what you wear, what your gold will be).
// Safety nets: nothing valuable sells without a YES, big buys ask first, a mistake can be bought back, and a new stock of gear costs gold.
static Gear bz_bb[6];                                  // the last things you sold (buyback)
static const char *const bz_rar[4]={"COMMON","MAGIC","RARE","UNIQUE"};
static const u8 bz_sico[6]={IC_HEART,IC_POTION,IC_POTION,IC_PLANT,IC_PLANT,IC_PLANET};
static int bz_icon(const Gear *g){ switch(g->it){ case IT_THORN: return IC_SWORD; case IT_SHELL: return IC_SHELL; case IT_CHARM: return IC_STAR; case IT_POTION: return IC_POTION; case IT_BERRY: case IT_SEED: return IC_PLANT; case IT_CRUMB: return IC_HEART; case IT_WARP: return IC_PLANET; case IT_GEM: return IC_GEM; case IT_BOOK: return IC_BOOK; case IT_FISH: return IC_FISH; case IT_KEY: return IC_KEY; default: return IC_CHEST; } }
static Gear bz_sup(int r){ Gear g={0,0,0,0,0,0}; if(r==0) g.it=IT_CRUMB; else if(r<3){ g.it=IT_POTION; g.sub=r-1; } else if(r==3){ g.it=IT_BERRY; g.sub=rndi(8); } else if(r==4){ g.it=IT_SEED; g.sub=rndi(6); } else g.it=IT_WARP; return g; }
static int bz_have(int r){ int n=0; for(int k=0;k<bag_n;k++){ int it=bag[k].it, sb=bag[k].sub; if((r==0&&it==IT_CRUMB)||(r==1&&it==IT_POTION&&sb==0)||(r==2&&it==IT_POTION&&sb==1)||(r==3&&it==IT_BERRY)||(r==4&&it==IT_SEED)||(r==5&&it==IT_WARP)) n++; } return n; }
static void bz_push(const Gear *g){ if(bz_bbn>=6){ for(int k=0;k<5;k++) bz_bb[k]=bz_bb[k+1]; bz_bbn=5; } bz_bb[bz_bbn++]=*g; }
static int bz_back_cost(const Gear *g){ int v=item_value(g); return v+v/2+1; }       // buying back always costs more than you were paid: no gold from selling and buying again
static const char *bz_risky(const Gear *g){                                          // why this sale needs a second look (0 = no reason)
    if(is_gear(g) && g->rar>=R_RARE) return g->rar==R_UNIQUE ? "A UNIQUE ITEM!" : "A RARE ITEM!";
    if(is_gear(g)){ char t[48]; if(delta_text(g,t)>0) return "BETTER THAN YOUR GEAR!"; }
    if(q_type==Q_BRING && !q_done && g->it==bring_it[q_floor&3]) return "YOUR QUEST NEEDS THIS!";
    if(g->it==IT_FISH && g->sub>=5) return "A RARE FISH!";
    return 0; }
static int bz_sell(volatile u16 *pg, int s){                                         // returns 1 if sold
    Gear g=bag[s]; int v=item_value(&g); char nm[40], l2[40]; gear_name(&g,nm); nm[24]=0;
    const char *why=bz_risky(&g);
    if(why){ scpy(l2,"SELL "); scat(l2,nm); l2[30]=0; if(!confirm(pg,why,l2)) return 0; }
    bz_push(&g); gold=sadd(gold,v); drop_at(s); hud_now(); sfx(7);
    scpy(l2,"SOLD FOR "); ncat(l2,v); scat(l2,"G"); say(l2); return 1; }
static void bazaar(volatile u16 *pg, int tab){
    static const char *const tn[4]={"SUPPLY","GEAR","SELL","BUYBACK"};
    static const char *const sd[6]={"FOOD +40","HEALTH BACK","MANA BACK","A RANDOM BERRY. TRY IT TO LEARN IT","A RANDOM SEED. TRY IT TO LEARN IT","A PORTAL HOME FROM ANY DUNGEON FLOOR"};
    int sel[4]={0,0,0,0}, top[4]={0,0,0,0}, dirty=1;
    menu_msg[0]=0; wait_release();
    while(1){
        int n = tab<2 ? 6 : tab==2 ? bag_n : bz_bbn, rr=30+dlv()*10;
        if(sel[tab]>=n) sel[tab]=n?n-1:0;
        if(sel[tab]<top[tab]) top[tab]=sel[tab];
        if(sel[tab]>=top[tab]+6) top[tab]=sel[tab]-5;
        if(top[tab]<0) top[tab]=0;
        int s=sel[tab];
        if(dirty){ dirty=0; char b[64]; int c;
            panel(pg,12,20,216,136,"MARKET");
            { char g[16]=""; ncat(g,gold); scat(g,"G"); int gx=222-textlen(g)*4; rect(pg,gx-9,26,5,5,C_GOLD); rect(pg,gx-8,26,2,1,U_GLGOLD); stext(pg,gx,25,g,C_GOLD); }
            for(int t=0;t<4;t++){ int x=16+t*52; if(t==tab) ui_sel(pg,x,34,50,11,U_SEL); ctext(pg,x+25,37,tn[t],t==tab?C_WHITE:C_GREY); }
            rect(pg,14,47,212,1,U_RAISE);
            ui_well(pg,14,49,112,58);
            for(int i=0;i<6 && top[tab]+i<n;i++){ int idx=top[tab]+i, y=51+i*9, price=0, pc=C_GOLD; c=C_WHITE;
                if(tab==0){ scpy(b,sup_name[idx]); price=sup_cost[idx]; }
                else if(tab==1){ if(!stock[idx].it){ scpy(b,"SOLD OUT"); c=C_DGREY; price=0; } else { gear_name(&stock[idx],b); c=rar_color(&stock[idx]); price=item_value(&stock[idx])*2; } }
                else if(tab==2){ gear_name(&bag[idx],b); c=rar_color(&bag[idx]); price=item_value(&bag[idx]); }
                else { gear_name(&bz_bb[idx],b); c=rar_color(&bz_bb[idx]); price=bz_back_cost(&bz_bb[idx]); }
                b[19]=0; if(tab!=2 && price>gold) pc=C_RED;
                if(idx==s){ ui_sel(pg,15,y-1,108,9,U_SEL); }
                text(pg,19,y,b,c,1);
                if(price){ char pb[12]; pb[0]=0; ncat(pb,price); scat(pb,"G"); rtext(pg,118,y,pb,pc); } }
            if(!n) text(pg,20,53,tab==2?"YOUR BAG IS EMPTY":"NOTHING SOLD YET",C_DGREY,1);
            if(top[tab]>0){ rect(pg,122,50,1,1,C_GREY); rect(pg,121,51,3,1,C_GREY); }
            if(top[tab]+6<n){ rect(pg,121,102,3,1,C_GREY); rect(pg,122,103,1,1,C_GREY); }
            ui_well(pg,128,49,98,58);
            if(n){ Gear tg={0,0,0,0,0,0}; const Gear *cg=0; int ico, pc2=C_WHITE; char desc[56];
                if(tab==0){ ico=bz_sico[s]; scpy(b,sup_name[s]); scpy(desc,sd[s]); }
                else { cg = tab==1 ? &stock[s] : tab==2 ? &bag[s] : &bz_bb[s]; if(!cg->it) cg=&tg; ico=bz_icon(cg); gear_name(cg,b); pc2=rar_color(cg); describe(cg,desc); }
                ico_draw(pg,132,53,ico); wrap_text(pg,152,53,18,b,tab==0?C_WHITE:pc2,2);
                if(tab==0){ scpy(b,"IN BAG "); ncat(b,bz_have(s)); }
                else if(cg && cg->it){ scpy(b,bz_rar[cg->rar&3]); if(is_gear(cg)){ scat(b,"  LV "); ncat(b,cg->lvl); } } else b[0]=0;
                text(pg,152,71,b,U_SOFT,1);
                if(desc[0]) wrap_text(pg,132,81,23,desc,C_WHITE,3);
                if(cg && cg->it && is_gear(cg)){ char dt[48]; int sc=delta_text(cg,dt); text(pg,16,110,"VS NOW:",U_SOFT,1); text(pg,60,110,dt,sc>0?C_GREEN:sc<0?C_RED:C_GREY,1); }
                int price = tab==0 ? sup_cost[s] : tab==1 ? (stock[s].it?item_value(&stock[s])*2:0) : tab==2 ? item_value(&bag[s]) : bz_back_cost(&bz_bb[s]);
                if(price){ char pb[32]; pb[0]=0;
                    if(tab==2){ scpy(pb,"SELL FOR "); ncat(pb,price); scat(pb,"G"); text(pg,16,120,pb,C_GOLD,1); scpy(pb,"YOU WILL HAVE "); ncat(pb,sadd(gold,price)); scat(pb,"G"); rtext(pg,224,120,pb,C_GREY); }
                    else { scpy(pb,"PRICE "); ncat(pb,price); scat(pb,"G"); text(pg,16,120,pb,price>gold?C_RED:C_GOLD,1);
                        if(price>gold){ scpy(pb,"NEED "); ncat(pb,price-gold); scat(pb," MORE"); rtext(pg,224,120,pb,C_RED); } else { scpy(pb,"LEFT "); ncat(pb,gold-price); scat(pb,"G"); rtext(pg,224,120,pb,C_GREY); } } } }
            if(menu_msg[0]) text(pg,16,130,menu_msg,C_GREEN,1);
            else if(tab==1){ scpy(b,"NEW STOCK COSTS "); ncat(b,rr); scat(b,"G"); text(pg,16,130,b,C_GREY,1); }
            else if(tab==2 && n) text(pg,16,130,"SEL SELLS ALL COMMON GEAR",C_GREY,1);
            rect(pg,14,141,212,1,U_RAISE);
            ui_lhint(pg,20,145, tab==0||tab==3 ? "A: BUY  L/R: TAB  B: LEAVE" : tab==1 ? "A: BUY  SEL: NEW  L/R: TAB  B: LEAVE" : "A: SELL  SEL: COMMON  L/R: TAB  B: BACK", U_SOFT); }
        vsync(); read_keys(); if(keys!=keys_old) dirty=1;
        if(n){ if(HIT(K_UP)){ sel[tab]=(sel[tab]+n-1)%n; menu_msg[0]=0; } if(HIT(K_DOWN)){ sel[tab]=(sel[tab]+1)%n; menu_msg[0]=0; } }
        if(HIT(K_R)||HIT(K_RIGHT)){ tab=(tab+1)&3; menu_msg[0]=0; sfx(7); dirty=1; }
        if(HIT(K_L)||HIT(K_LEFT)){ tab=(tab+3)&3; menu_msg[0]=0; sfx(7); dirty=1; }
        if(HIT(K_B)){ menu_msg[0]=0; wait_release(); return; }
        // Never apply this frame's old index/count to a different tab, or
        // sell a second item underneath a simultaneous navigation press.
        if((keys & ~keys_old) & (K_L|K_R|K_LEFT|K_RIGHT|K_UP|K_DOWN)) continue;
        if(HIT(K_SEL) && tab==1){                                                // a new stock, for gold
            if(gold<rr) say("NOT ENOUGH GOLD"); else if(confirm(pg,"BUY A NEW STOCK OF GEAR?","THE OLD STOCK IS GONE")){ gold-=rr; restock(); sfx(6); say("THE STALL HAS NEW GEAR"); hud_now(); }
            dirty=1; }
        if(HIT(K_SEL) && tab==2){                                                // every common piece of gear at once
            int cnt=0, tot=0; for(int k=0;k<bag_n;k++) if(bulk_eligible(&bag[k],0)){ cnt++; tot+=item_value(&bag[k]); }
            if(!cnt) say("NO COMMON GEAR TO SELL");
            else { char l1[40], l2[40]; scpy(l1,"SELL "); ncat(l1,cnt); scat(l1," COMMON ITEMS?"); scpy(l2,"FOR "); ncat(l2,tot); scat(l2,"G");
                if(confirm(pg,l1,l2)){ bulk_remove(0); gold=sadd(gold,tot); hud_now(); sfx(7); scpy(l1,"SOLD FOR "); ncat(l1,tot); scat(l1,"G"); say(l1); } }
            dirty=1; }
        if(HIT(K_A) && !HIT(K_SEL) && n){
            if(tab==0){ int cost=sup_cost[s];
                if(gold<cost) say("NOT ENOUGH GOLD");
                else if(cost>=60 && cost*2>gold && !confirm(pg,"THAT IS MOST OF YOUR GOLD",sup_name[s])) { }
                else { Gear g=bz_sup(s); if(add_gear(g)){ gold-=cost; hud_now(); sfx(7); } } }
            else if(tab==1){ if(!stock[s].it) say("SOLD OUT"); else { int cost=item_value(&stock[s])*2; char nm[40]; gear_name(&stock[s],nm); nm[28]=0;
                if(gold<cost) say("NOT ENOUGH GOLD");
                else if(cost>=60 && cost*2>gold && !confirm(pg,"THAT IS MOST OF YOUR GOLD",nm)) { }
                else if(add_gear(stock[s])){ gold-=cost; stock[s].it=0; hud_now(); sfx(7); } } }
            else if(tab==2){ bz_sell(pg,s); }
            else { Gear g=bz_bb[s]; int cost=bz_back_cost(&g);
                if(gold<cost) say("NOT ENOUGH GOLD");
                else if(add_gear(g)){ gold-=cost; for(int k=s;k<bz_bbn-1;k++) bz_bb[k]=bz_bb[k+1]; bz_bbn--; hud_now(); sfx(7); } }
            dirty=1; }
    }
}
static int shop_menu_(void);
static int shop_menu(void){ int sh=shd_begin(); int r=shop_menu_(); shd_end(sh); return r; }
static int shop_menu_(void){   // returns 1 to fly on, 2 for autopilot
    volatile u16 *pg=VISPG;
    oam_hide_all(); oam_flush();
    int sel=0, tab=0, row[4]={0,0,0,0}, mspin=0, mt=0; in_menu++; menu_msg[0]=0; ship_build_model();
    while(1){
        int can_fly = 1, next_ok = !endless && zone_cleared && zone<5 && cluster_no==0; char nxt[40];
        if(next_ok){ scpy(nxt,"AUTOPILOT TO "); scat(nxt,tint_name[zone+1]); }
        int dirty=1; wait_release();
        while(1){
            int cid=shop_tab_id[tab][row[tab]];
            if(dirty){ dirty=0; char b[48]; int lowf = fuel*4<fuel_max(), low = lowf || hull<40;
                panel(pg,12,20,216,136,"YOUR SHIP");
                { char g[16]=""; ncat(g,gold); scat(g,"G"); int gx=222-textlen(g)*4; rect(pg,gx-9,26,5,5,C_GOLD); rect(pg,gx-8,26,2,1,U_GLGOLD); stext(pg,gx,25,g,C_GOLD); }
                for(int t=0;t<4;t++){ int x=16+t*52; if(t==tab) ui_sel(pg,x,34,50,11,U_SEL); ctext(pg,x+25,37,shop_tab_nm[t],t==tab?C_WHITE:C_GREY);
                    if(t==1 && q_type!=Q_NONE && q_done) text(pg,x+41,37,"!",C_GREEN,1);                     // a finished quest waits on the SHOP tab
                    if(t==0 && low) text(pg,x+41,37,"!",C_RED,1); }                                          // low fuel or a damaged hull: look at the ship card
                rect(pg,14,48,212,1,U_RAISE);
                for(int i=0;i<shop_tab_n[tab];i++){ int n5=shop_tab_n[tab]>4, id=shop_tab_id[tab][i], y=52+i*(n5?10:13), c=C_GREY, vc=C_GREY; const char *v=0; char vb[16]; vb[0]=0;
                    const char *lab = (id==0 && next_ok) ? nxt : shop_nm[id];
                    switch(id){
                        case 0: if(next_ok) c=C_GREEN; else if(lowf){ v="LOW FUEL"; vc=C_RED; } else if(hull<40){ v="DAMAGED"; vc=C_RED; } break;
                        case 3: if(bag_n){ ncat(vb,bag_n); scat(vb," ITEMS"); v=vb; } else { v="EMPTY"; vc=C_DGREY; } break;
                        case 4: if(q_type!=Q_NONE && q_done){ v="! DONE"; vc=C_GREEN; } else if(q_type>0){ v="ACTIVE"; vc=C_GOLD; } else { v="NEW"; vc=C_CYAN; } break;
                        case 5: if(hearts>=maxh && mp>=maxmp && pet_hp>=pet_maxhp){ v="FULL"; vc=C_DGREY; } else { v="25G"; vc=gold>=25?C_GOLD:C_RED; } break;
                        case 6: { int u=0; for(int k=0;k<bag_n;k++) if((bag[k].it==IT_BERRY && !berry_known[bag[k].sub]) || (bag[k].it==IT_SEED && !seed_known[bag[k].sub])) u++;
                                  if(u){ v="30G"; vc=gold>=30?C_GOLD:C_RED; } else { v="NOTHING NEW"; vc=C_DGREY; } } break;
                        case 10: scpy(vb,hull_name[ship.hull]); v=vb; vc=C_CYAN; break;
                        case 11: c=C_CYAN; break;
                        case 15: { int k2=0; for(int k=SP_CORE;k<NSPELL;k++) if(!spell_known[k]) k2++; if(k2){ ncat(vb,k2); scat(vb," TO BUY"); v=vb; vc=C_CYAN; } else { v="ALL OWNED"; vc=C_DGREY; } } break;
                        case 16: if(ore_bagn()){ ncat(vb,ore_bagn()); scat(vb," ORE"); v=vb; vc=C_CYAN; } else { v="EMPTY"; vc=C_DGREY; } break;
                        case 12: scpy(vb, form==FORM_CREATURE ? body_name[form_body] : form_name[form]); v=vb; vc=C_CYAN; break;
                        case 13: if(!ant_king){ v="LOCKED"; vc=C_RED; } break;
                        default: break; }
                    if(i==row[tab]){ ui_sel(pg,16,y,130,n5?10:12,U_SEL); if(c==C_GREY) c=C_WHITE; }
                    text(pg,24,y+(n5?2:3),lab,c,1); if(v) rtext(pg,142,y+(n5?2:3),v,vc); }
                rect(pg,14,106,134,1,U_RAISE);
                if(cid==13 && !ant_king) wrap_text(pg,20,108,31,"BEAT THE ANT KING TO OPEN THE FORGE",C_GREY,2);
                else if(cid==0 && next_ok) wrap_text(pg,20,108,31,"ZONE CLEARED! TAP A FOR AUTOPILOT, OR HOLD A TO FLY IT YOURSELF",C_GREY,2);
                else wrap_text(pg,20,108,31,shop_ds[cid],C_GREY,2);
                if(menu_msg[0]) wrap_text(pg,20,126,31,menu_msg,C_GREEN,2);
                ui_well(pg,SK_X,SK_Y,SK_W,SK_H); ctext(pg,SK_X+SK_W/2,98,ship.name,C_GOLD);
                vbar(pg,171,107,53,fuel,fuel_max(),lowf?C_RED:C_CYAN,"FUEL");
                vbar(pg,171,115,53,hull,100,hull<40?C_RED:hull<70?C_GOLD:C_GREEN,"HULL");
                vbar(pg,171,123,53,shield,shield_max(),C_CYAN,"SHLD");
                vbar(pg,171,131,53,cargo_n(),cargo_cap+ship_hold_bonus(),C_GOLD,"HOLD");
                rect(pg,14,141,212,1,U_RAISE); ui_lhint(pg,20,145,"A: CHOOSE  L/R: TAB  START: LAUNCH  B: LEAVE",U_SOFT);
                if(mt) shop_prev_copy(pg,(volatile u16*)(0x06000000 + ((REG_DISPCNT&0x10)?0:0xA000))); }         // keep the last picture of the ship while the menu repaints
            { volatile u16 *bp=(volatile u16*)(0x06000000 + ((REG_DISPCNT&0x10)?0:0xA000));                          // the little ship is drawn on the hidden page, then copied over after the vertical blank
              ui_well(bp,SK_X,SK_Y,SK_W,SK_H); for(int k=0;k<8;k++) pix(bp,SK_X+3+((k*29+mt/5)%68),SK_Y+3+((k*17)%38),(k&3)?U_RAISE:U_SOFT);
              { int hs=27*256/sh_rad; if(hs<50) hs=50; if(hs>110) hs=110; frames++; mt++; mspin+=3; mspin&=1023; sh_flame=1; ship_draw(bp,SK_X+SK_W/2,SK_Y+SK_H/2+3,hs,mspin,26+(sinx((mt*2)&255)>>11),0,0,SK_X+1,SK_Y+1,SK_X+SK_W-1,SK_Y+SK_H-1); sh_flame=0; }
              vsync(); shop_prev_copy(pg,bp); }
            read_keys(); if(keys!=keys_old) dirty=1;
            int n=shop_tab_n[tab];
            if(HIT(K_UP)){ row[tab]=(row[tab]+n-1)%n; menu_msg[0]=0; } if(HIT(K_DOWN)){ row[tab]=(row[tab]+1)%n; menu_msg[0]=0; }
            if(HIT(K_R)||HIT(K_RIGHT)){ tab=(tab+1)&3; menu_msg[0]=0; sfx(7); dirty=1; } if(HIT(K_L)||HIT(K_LEFT)){ tab=(tab+3)&3; menu_msg[0]=0; sfx(7); dirty=1; }
            if(HIT(K_B)){ in_menu--; wait_release(); return 0; }
            if(HIT(K_START)){ sel=0; break; }
            if(HIT(K_A)){ sel=shop_tab_id[tab][row[tab]]; break; }
        }
        if(sel==17){ field_guide(pg); box(pg,12,20,216,136); continue; }
        if(sel==15){ spell_shop(pg); continue; }
        if(sel==16){ mining_menu(pg); continue; }
        if(sel==14){ kart_req=1; in_menu--; wait_release(); return 0; }
        if(sel==13){ if(!ant_king){ say("BEAT THE ANT KING TO OPEN THE FORGE"); continue; }
            if(forge_menu(pg)){ enter_dungeon_flag=3; in_menu--; wait_release(); return 0; } box(pg,12,20,216,136); continue; }
        if(sel==12){ if(forms_open<=1){ say("A WEIRD WORLD MIGHT RESHAPE YOU ONE DAY"); continue; }      // switch between shapes you have been
            do form=(form+1)%3; while(!((forms_open>>form)&1)); form_t=0; recalc(); form_palette(); char b[40]; scpy(b,"YOU ARE NOW A "); scat(b,form==FORM_CREATURE?body_name[form_body]:form_name[form]); say(b); sfx(6); continue; }
        if(sel==11){ bolt_talk(pg); box(pg,12,20,216,136); continue; }
        if(sel==10){ make_ship(pg,0); box(pg,12,20,216,136); continue; }
        if(sel==9){ if(form==FORM_HUMAN) human_creator(pg,0); else make_bug(pg,0); box(pg,12,20,216,136); continue; }
        if(sel==8){ workbench(pg); continue; }
        if(sel==7){ trophy_case(pg); continue; }
        if(sel==0){ if(can_fly){ in_menu--; int held=0; for(int t=0;t<20 && HELD(K_A);t++){ vsync(); read_keys(); held=t; } wait_release(); return (next_ok && held<19) ? 2 : 1; } continue; }
        if(sel>=1 && sel<=3){ list_desc=0; bazaar(pg,sel-1); box(pg,12,20,216,136); continue; }
        list_desc=0;
        if(sel==4){
            char b[48]; int dirty2=1; wait_release();
            if(q_type==Q_NONE) make_quest(), q_type=-q_type;     // an offer, not taken yet
            while(1){
                if(dirty2){ dirty2=0; quest_refresh(); box(pg,12,20,216,136); text(pg,20,24,"QUEST BOARD",C_GOLD,1);
                    int t = q_type<0 ? -q_type : q_type;
                    text(pg,20,40,q_name,C_WHITE,1);
                    scpy(b,"REWARD "); ncat(b,q_gold); scat(b,"G, "); ncat(b,q_fame); scat(b," FAME, A PRIZE"); text(pg,20,50,b,C_GOLD,1);
                    if(q_type<0){
                        ui_lhint(pg,20,70,"A: TAKE THIS QUEST   B: NOT NOW",C_CYAN);
                        ui_lhint(pg,20,81,"L/R: BROWSE OTHER JOBS",C_CYAN);
                    }
                    else if(q_done) text(pg,20,70,"DONE! A: CLAIM YOUR REWARD",C_GREEN,1);
                    else { scpy(b,"IN PROGRESS"); if(q_counted(t)){ scat(b," "); ncat(b,q_have); scat(b,"/"); ncat(b,q_need); } text(pg,20,70,b,C_WHITE,1); ui_lhint(pg,20,80,"A: GIVE UP   B: BACK",C_CYAN); }
                    if(t==Q_RESCUE){ scpy(b,"EXTRA CAGES ON B"); ncat(b,q_floor); text(pg,20,99,b,C_CYAN,1); }
                    else if(t==Q_SHARDS && !q_done){ scpy(b,"NEXT SHARD: B"); ncat(b,q_floor-q_need+q_have+1); text(pg,20,99,b,C_CYAN,1); }
                    if(q_type>0 && t!=Q_BRING && t!=Q_GOODS && !quest_home()){
                        scpy(b,"RETURN TO ");
                        if(q_world==0 && q_zone>=0 && q_zone<6) scat(b,tint_name[q_zone]);
                        else { scat(b,"WORLD "); ncat(b,(u16)q_world); }
                        text(pg,20,110,b,C_GOLD,1);
                    }
                    scpy(b,"YOUR FAME: "); ncat(b,fame); scat(b,"  "); scat(b,fame_rank()); text(pg,20,140,b,C_GOLD,1); }
                vsync(); read_keys(); if(keys!=keys_old) dirty2=1;
                if(HIT(K_B)){ if(q_type<0) q_type=Q_NONE; break; }
                if(q_type<0 && (HIT(K_L)||HIT(K_R))){
                    int t=quest_offer_next(-q_type,HIT(K_R)?1:-1,endless);
                    make_quest_type(t); q_type=-q_type; dirty2=1; sfx(7); continue;
                }
                if(HIT(K_A)){
                    if(q_type<0){ q_type=-q_type; say("QUEST TAKEN"); save_game(); break; }
                    if(q_done){
                        // Claim is atomic: a delivery can make its own prize space.
                        if(!quest_prize_room()){ say("BAG FULL! MAKE ROOM FOR YOUR PRIZE"); dirty2=1; continue; }
                        Gear pz=roll_gear(rndi(3)==0?IT_CHARM:rndi(2)?IT_THORN:IT_SHELL, dlv()*3+clampi(level)+2, 30);
                        if(!quest_claim_prize(pz)){ dirty2=1; continue; }
                        gold=sadd(gold,q_gold); fame+=q_fame; q_type=Q_NONE;
                        say("REWARD CLAIMED!"); sfx(6); save_game(); hud_now(); break;
                    }
                    if(confirm(pg,"ABANDON THIS QUEST?","ALL QUEST PROGRESS WILL BE LOST")){
                        q_type=Q_NONE; say("QUEST DROPPED"); break;
                    }
                    dirty2=1;
                }
            }
        }
        if(sel==5){ if(gold<25) say("NOT ENOUGH GOLD"); else { gold-=25; hearts=maxh; mp=maxmp; pet_hp=pet_maxhp; pet_down_t=0; say("YOU AND BUDDY FEEL GREAT"); hud_now(); sfx(6); } }
        if(sel==6){ if(gold<30){ say("NOT ENOUGH GOLD"); continue; } int ok=0;
            for(int k=0;k<bag_n && !ok;k++){ if(bag[k].it==IT_BERRY && !berry_known[bag[k].sub]){ berry_known[bag[k].sub]=1; ok=1; } else if(bag[k].it==IT_SEED && !seed_known[bag[k].sub]){ seed_known[bag[k].sub]=1; ok=1; } }
            if(ok){ gold-=30; say("IDENTIFIED"); hud_now(); } else say("NOTHING TO IDENTIFY"); }
    }
}

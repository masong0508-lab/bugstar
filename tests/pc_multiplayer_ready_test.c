/* Independent UDP sockets: preflight Ready, no premature combat,
 * explicit dual confirmation, BYE and clean reconnect/Ready reset.
 * Build on POSIX with pc_net.c, pc_duel.c, pc_coop.c and net/session.c.
 */
#include "../pc/platform/pc_net.h"
#include <assert.h>
#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "../net/session.h"

static void step_both(PcNetSession *host,PcNetSession *guest,
                      const PcNetShip *h,const PcNetShip *g,unsigned start,
                      unsigned finish){
    for(unsigned t=start;t<=finish;t++){
        pcnet_step(guest,t,g);
        pcnet_step(host,t,h);
        pcnet_step(guest,t,g);
    }
}
/* Capture genuine wire packets to exercise packet loss and late retransmission. */
static int take_packet(PcNetSession *s,uint8_t type,uint8_t *wire,int peek){
    BsNetPacket packet;
    int n=(int)recv((int)s->sock,wire,BSNET_MAX_FRAME,peek?MSG_PEEK:0);
    assert(n>0 && !bsnet_unpack(&packet,wire,(uint8_t)n) && packet.type==type);
    return n;
}
static void deliver(PcNetSession *from,PcNetSession *to,const uint8_t *wire,int n){
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(to->local_port);
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(sendto((int)from->sock,wire,(size_t)n,0,(struct sockaddr*)&addr,sizeof addr)==n);
}
static void lost_bye(void){
    PcNetSession host,guest;
    PcNetShip pose={0,0,0,0xA987u,0,0};
    uint8_t old_hello[BSNET_MAX_FRAME],old_ready[BSNET_MAX_FRAME],new_hello[BSNET_MAX_FRAME],drop[BSNET_MAX_FRAME];
    assert(pcnet_host(&host,0) && pcnet_join(&guest,"127.0.0.1",host.local_port));
    pcnet_set_ready(&host,1);pcnet_set_ready(&guest,1);
    pcnet_step(&guest,1,&pose);
    int nh=take_packet(&host,BSNET_HELLO,old_hello,1);
    pcnet_step(&host,1,&pose);
    int nr=take_packet(&guest,BSNET_READY,old_ready,1);
    step_both(&host,&guest,&pose,&pose,2,90);
    assert(pcnet_match_ready(&host) && pcnet_match_ready(&guest));
    pcnet_suspend(&guest);
    int nb=take_packet(&host,BSNET_BYE,drop,0); /* Wi-Fi discarded the only BYE */
    pcnet_set_active(&guest,1);pcnet_step(&guest,91,&pose);
    int nn=take_packet(&host,BSNET_HELLO,new_hello,0); /* lose the first retry too */
    deliver(&host,&guest,old_ready,nr);
    pcnet_step(&guest,92,&pose);
    assert(!guest.connected);
    step_both(&host,&guest,&pose,&pose,93,147);
    assert(host.connected && guest.connected && !host.local_ready && !host.peer_ready);
    pcnet_set_ready(&guest,1);
    step_both(&host,&guest,&pose,&pose,148,170);
    assert(!pcnet_match_ready(&host) && !pcnet_match_ready(&guest));
    pcnet_set_ready(&host,1);
    step_both(&host,&guest,&pose,&pose,171,200);
    assert(pcnet_match_ready(&host) && pcnet_match_ready(&guest));
    deliver(&guest,&host,new_hello,nn); /* duplicate current HELLO */
    deliver(&guest,&host,old_hello,nh); /* delayed previous HELLO */
    deliver(&guest,&host,drop,nb); /* a retired BYE cannot disconnect the replacement */
    step_both(&host,&guest,&pose,&pose,201,220);
    assert(pcnet_match_ready(&host) && pcnet_match_ready(&guest));
    pcnet_close(&guest);pcnet_close(&host);
}
int main(void){
    PcNetSession h,g;
    PcNetShip hs={0,0,0,0xA987u,0,0};
    PcNetShip gs={128,0,1720,0xA987u,0,0};
    assert(pcnet_host(&h,0));
    pcnet_set_coop(&h,1);
    pcnet_set_ready(&h,0);
    assert(pcnet_join(&g,"127.0.0.1",h.local_port));
    pcnet_set_coop(&g,1);
    pcnet_set_ready(&g,0);
    step_both(&h,&g,&hs,&gs,1,90);
    assert(h.connected && g.connected && h.received && g.received);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    pcnet_fire(&h);pcnet_fire(&g);
    step_both(&h,&g,&hs,&gs,91,110);
    assert(h.coop_enemy.phase==0 && h.local_shots==0 && g.local_shots==0);
    /* One side can confirm first. Neither engine advances combat yet. */
    pcnet_set_ready(&h,1);
    step_both(&h,&g,&hs,&gs,111,150);
    assert(g.peer_ready && !h.peer_ready);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==0);
    pcnet_set_ready(&g,1);
    step_both(&h,&g,&hs,&gs,151,190);
    assert(pcnet_match_ready(&h) && pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==1 && h.coop_enemy.hp==100);
    assert(g.coop_enemy.phase==1 && g.coop_enemy.hp==100);
    /* Opening either real lobby pauses both pilots without dropping UDP.
     * Host must not advance waves or accept new hits during the pause. */
    /* A guest's buffered A-laser must not damage the raider after host
     * enters its options menu, even before the guest sees ACTIVE=false. */
    uint8_t hp_live=h.coop_enemy.hp;
    uint32_t sim_before=h.combat_tick;
    pcnet_set_active(&h,0);
    pcnet_fire(&g);
    step_both(&h,&g,&hs,&gs,191,210);
    assert(h.coop_enemy.phase==1 && h.coop_enemy.hp==hp_live);
    assert(h.combat_tick==sim_before);
    /* Exercise the wave-clear hold specifically: a paused menu must not
     * consume any of the 150 combat ticks before the following wave. */
    h.coop_enemy.phase=2;
    h.coop_enemy.down_tick=h.combat_tick;
    uint8_t phase=h.coop_enemy.phase, hp=h.coop_enemy.hp;
    uint32_t down_tick=h.coop_enemy.down_tick;
    step_both(&h,&g,&hs,&gs,211,238);
    assert(h.connected && g.connected);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==phase && h.coop_enemy.hp==hp);
    assert(h.coop_enemy.down_tick==down_tick);
    assert(h.combat_tick==sim_before);
    pcnet_set_active(&h,1);
    step_both(&h,&g,&hs,&gs,239,260);
    assert(pcnet_match_ready(&h) && pcnet_match_ready(&g));
    assert(h.combat_tick>sim_before && h.combat_tick-sim_before<40u);
    assert(h.coop_enemy.phase==2); /* not the next wave after a menu pause */

    /* Leave is never a save write and must reopen the host for new peers.
     * A reconnection must not re-arm either manually confirmed pilot. */
    uint16_t port=h.local_port;
    pcnet_close(&g);
    pcnet_step(&h,261,&hs);
    assert(!h.connected && h.reconnecting && !h.local_ready && !h.peer_ready);
    assert(pcnet_join(&g,"127.0.0.1",port));
    pcnet_set_coop(&g,1);
    pcnet_set_ready(&g,0);
    step_both(&h,&g,&hs,&gs,262,350);
    assert(h.connected && g.connected && h.received && g.received);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==0);
    pcnet_set_ready(&g,1);
    step_both(&h,&g,&hs,&gs,351,380);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    pcnet_set_ready(&h,1);
    step_both(&h,&g,&hs,&gs,381,410);
    assert(pcnet_match_ready(&h) && pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==1);
    /* Android background keeps the socket, sends BYE, invalidates Ready,
     * then must resume through HELLO and both explicit confirmations. */
    uint16_t guest_port=g.local_port;
    pcnet_suspend(&g);
    assert(!g.connected && !g.local_ready && !g.local_active);
    assert(g.local_port==guest_port && g.reconnecting);
    pcnet_step(&h,411,&hs);
    assert(!h.connected && !h.local_ready);
    pcnet_set_active(&g,1);
    step_both(&h,&g,&hs,&gs,412,490);
    assert(h.connected && g.connected);
    assert(!pcnet_match_ready(&h) && !pcnet_match_ready(&g));
    pcnet_set_ready(&g,1);
    pcnet_set_ready(&h,1);
    step_both(&h,&g,&hs,&gs,491,530);
    assert(pcnet_match_ready(&h) && pcnet_match_ready(&g));
    assert(h.coop_enemy.phase==1);
    pcnet_close(&g);pcnet_close(&h);
    lost_bye();
    puts("LAN ready: pause, both confirmations, BYE/rejoin and Android suspend/resume PASS");
    return 0;
}

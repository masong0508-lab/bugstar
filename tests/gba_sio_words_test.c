/* Exercise the driver's IRQ-to-tick handoff using ordinary host memory. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static volatile uint16_t registers[0x204 / 2];
#define REG16(address) registers[((address) - 0x04000000u) / 2]
#include "../link/gba_sio.c"

static void transfer(uint16_t word, uint16_t *tick){
    SIO_MULTI1 = word;
    gba_sio_irq();
    gba_sio_tick(++*tick);
}

int main(void){
    uint16_t tick = 0;
    GbaLinkPacket packet = {0xffffffffu, 0xffffu, 1, GBAL_MODE_COOP | GBAL_FLAG_HELLO};
    uint16_t words[GBAL_WORDS];
    gba_sio_begin(1, GBAL_MODE_COOP, packet.seed);
    gba_sio_enable_irq();
    /* An absent slave reads as all ones. No valid header or CRC is possible. */
    for(unsigned i = 0; i < GBAL_WORDS * 2; ++i) transfer(0xffffu, &tick);
    assert(!gba_sio_session()->connected);
    /* A real packet may contain the very same word in its tick, seed or CRC. */
    assert(gbal_pack(words, &packet) == 0);
    for(unsigned i = 0; i < GBAL_WORDS; ++i) transfer(words[i], &tick);
    assert(gba_sio_session()->connected);
    gba_sio_end();
    puts("GBA SIO receiver accepts all 16-bit payload values and ignores idle words");
    return 0;
}

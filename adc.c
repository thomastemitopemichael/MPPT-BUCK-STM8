#include "adc.h"
#include "config.h"
#include "pwm.h"
#include "regs.h"

#define A_VOUT 0
#define A_IOUT 1
#define A_VIN  2

// 16 slots per frame: current 8x, output voltage 4x, input voltage 4x.
static const uint8_t sched[FRAME_BLOCKS] = {
    A_IOUT, A_VOUT, A_IOUT, A_VIN, A_IOUT, A_VOUT, A_IOUT, A_VIN,
    A_IOUT, A_VOUT, A_IOUT, A_VIN, A_IOUT, A_VOUT, A_IOUT, A_VIN,
};
static const uint8_t hwch[3] = { CH_VOUT, CH_IOUT, CH_VIN };

static uint16_t acc[3];
static volatile uint16_t snap[3];
static volatile uint8_t seq;
static uint8_t last_seq;
static uint8_t pend = 0xFF;
static uint8_t ocp_hits;

volatile uint16_t adc_ocp_raw = 1023;

#ifdef HOST_TEST
static uint8_t cur_ch;
#endif

static void adc_start(uint8_t ch) {
#ifdef HOST_TEST
    cur_ch = ch;
#else
    ADC_CSR = ch;                // selects the channel and clears EOC
    ADC_CR1 = 0x21;              // ADON written again: start one conversion
#endif
}

static uint16_t adc_read(void) {
#ifdef HOST_TEST
    return host_adc(cur_ch);
#else
    uint16_t v = ADC_DRL;        // right aligned: low byte first
    v |= (uint16_t)ADC_DRH << 8;
    return v;
#endif
}

void adc_init(void) {
    volatile uint8_t i;
    PC_DDR &= ~0x10; PC_CR1 &= ~0x10; PC_CR2 &= ~0x10;     // PC4 floating input
    PD_DDR &= ~0x0C; PD_CR1 &= ~0x0C; PD_CR2 &= ~0x0C;     // PD2, PD3 floating inputs
    ADC_TDRL = 0x1C;             // digital input buffers off on AIN2..AIN4
    ADC_CR2 = 0x08;              // right aligned
    ADC_CR1 = 0x20;              // fADC = 16 MHz / 4 = 4 MHz, single conversions
    ADC_CR1 = 0x21;              // power up
    for (i = 0; i < 100; i++) { }
}

void adc_isr_step(uint8_t slot) {
    uint16_t raw;
    if (pend != 0xFF) {
        raw = adc_read();
        acc[pend] += raw;
        if (pend == A_IOUT) {
            if (raw > adc_ocp_raw) {
                if (++ocp_hits >= 2) { pwm_cutoff_isr(FAULT_OCP); ocp_hits = 0; }
            } else {
                ocp_hits = 0;
            }
        }
    }
    if (slot == 0) {             // a frame is complete
        snap[0] = acc[0]; snap[1] = acc[1]; snap[2] = acc[2];
        acc[0] = acc[1] = acc[2] = 0;
        seq++;
    }
    pend = sched[slot];
    adc_start(hwch[pend]);
}

uint8_t adc_get_frame(AdcFrame *f) {
    uint8_t s;
    do {
        s = seq;
        f->vout = snap[A_VOUT];
        f->iout = snap[A_IOUT];
        f->vin = snap[A_VIN];
    } while (s != seq);
    if (s == last_seq) return 0;
    last_seq = s;
    return 1;
}

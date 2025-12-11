/*
 * pwm_dual_atmega328.c
 * Génère 2 PWM sur PB1(OC1A) et PD6(OC2B) avec fréquences réglables 0..10kHz
 * Pour ATmega328P @ 8 MHz
 *
 * Timer1 (16-bit) -> PB1 / OC1A
 *   Mode: Fast PWM, TOP = ICR1 (WGM = 14)
 * Timer2 (8-bit)  -> PD6 / OC2B
 *   Mode: Fast PWM, TOP = OCR2A (WGM = 7)
 *
 * Utilise un algorithme simple pour choisir le préscaler et le TOP adéquat.
 *
 * Compile avec avr-gcc, flasher via avrdude.
 */

#include <avr/io.h>
#include <stdint.h>

#define F_CPU 8000000UL

/* ----- Helper: prescaler tables ----- */
/* Timer1 prescalers and CS10..CS12 bits */
typedef struct { uint16_t div; uint8_t cs_bits; } presc1_t;
static const presc1_t presc1[] = {
    {1,   (1<<CS10)},
    {8,   (1<<CS11)},
    {64,  (1<<CS11)|(1<<CS10)},
    {256, (1<<CS12)},
    {1024,(1<<CS12)|(1<<CS10)}
};
#define PRESC1_COUNT (sizeof(presc1)/sizeof(presc1[0]))

/* Timer2 prescalers and CS22..CS20 bits */
typedef struct { uint16_t div; uint8_t cs_bits; } presc2_t;
static const presc2_t presc2[] = {
    {1,    (1<<CS20)},
    {8,    (1<<CS21)},
    {32,   (1<<CS21)|(1<<CS20)}, /* Timer2 supports /32 on many AVRs */
    {64,   (1<<CS22)},
    {128,  (1<<CS22)|(1<<CS20)},
    {256,  (1<<CS22)|(1<<CS21)},
    {1024, (1<<CS22)|(1<<CS21)|(1<<CS20)}
};
#define PRESC2_COUNT (sizeof(presc2)/sizeof(presc2[0]))

/* ----- Utility: clamp and 64-bit math safe compute ----- */
static uint32_t safe_div_round(uint64_t num, uint64_t den) {
    if (den == 0) return 0;
    return (uint32_t)(num / den);
}

/* ----- Channel APIs ----- */

/* Channel 1 (PB1 / OC1A) - Timer1, ICR1 top (16-bit) */
void pwm1_init_default(void) {
    /* set PB1 as output */
    DDRB |= (1<<PB1);

    /* Fast PWM, TOP = ICR1 -> WGM13:0 = 14
       COM1A1:0 = 2 -> non-inverting on OC1A (clear on compare, set at BOTTOM)
    */
    TCCR1A = (1<<COM1A1); /* COM1A1=1, COM1A0=0 ; WGM11=0 for now */
    TCCR1B = (1<<WGM13) | (1<<WGM12); /* WGM13=1 WGM12=1 -> combined with WGM11 in TCCR1A => mode 14 */
    /* leave prescaler cleared; will be set in set_freq_ch1 */
    ICR1 = 0xFFFF; /* default large top */
    OCR1A = ICR1/2; /* 50% duty by default */
}

int set_freq_ch1(uint32_t freq_hz) {
    /* freq 0 -> disable PWM output on OC1A, set PB1 LOW */
    if (freq_hz == 0) {
        /* disconnect OC1A and drive pin low */
        TCCR1A &= ~( (1<<COM1A1) | (1<<COM1A0) );
        DDRB |= (1<<PB1);
        PORTB &= ~(1<<PB1);
        /* stop timer */
        TCCR1B &= ~((1<<CS12)|(1<<CS11)|(1<<CS10));
        return 0;
    }

    if (freq_hz > 10000UL) freq_hz = 10000UL; /* clamp to 10kHz */

    /* Try prescalers to find ICR1 in 1..65535 */
    for (uint8_t i=0; i<PRESC1_COUNT; ++i) {
        uint32_t div = presc1[i].div;
        /* TOP = F_CPU/(div*freq) - 1 */
        uint64_t denom = (uint64_t)div * (uint64_t)freq_hz;
        if (denom == 0) continue;
        uint64_t top64 = (uint64_t)F_CPU / denom;
        if (top64 == 0) continue;
        uint64_t top = top64 - 1;
        if (top <= 0xFFFF) {
            /* configure */
            ICR1 = (uint16_t)top;
            /* default non-inverting */
            TCCR1A = (1<<COM1A1);
            /* WGM bits kept as init */
            /* set prescaler */
            TCCR1B &= ~((1<<CS12)|(1<<CS11)|(1<<CS10));
            TCCR1B |= presc1[i].cs_bits;
            /* ensure pin is output */
            DDRB |= (1<<PB1);
            return 1; /* success */
        }
    }
    /* If we get here, couldn't produce requested freq (shouldn't for <=10k on 8MHz) */
    return 0;
}

void set_duty_ch1_percent(uint8_t percent) {
    if (percent > 100) percent = 100;
    /* If ICR1==0 => nothing configured; handle safely */
    uint32_t top = (ICR1 == 0) ? 1 : (uint32_t)ICR1;
    uint32_t val = (uint32_t)percent * (top + 1) / 100;
    if (val > top) val = top;
    OCR1A = (uint16_t)val;
}

/* Channel 2 (PD6 / OC2B) - Timer2, Fast PWM, TOP = OCR2A (mode 7) */
void pwm2_init_default(void) {
    /* set PD6 as output */
    DDRD |= (1<<PD6);

    /* Fast PWM, TOP = OCR2A -> WGM22:0 = 7 (WGM22=1 in TCCR2B, WGM21=1,WGM20=1 in TCCR2A)
       COM2B1:0 = 2 -> non-inverting on OC2B (clear on compare, set at BOTTOM)
    */
    TCCR2A = (1<<WGM21)|(1<<WGM20) | (1<<COM2B1); /* WGM21=1 WGM20=1, non-inverting OC2B */
    TCCR2B = (1<<WGM22); /* WGM22=1 -> mode 7 */
    /* leave prescaler cleared; will set in set_freq_ch2 */
    OCR2A = 0xFF;
    OCR2B = OCR2A/2;
}

int set_freq_ch2(uint32_t freq_hz) {
    /* freq 0 -> disable PWM output on OC2B, set PD6 LOW */
    if (freq_hz == 0) {
        TCCR2A &= ~( (1<<COM2B1) | (1<<COM2B0) );
        DDRD |= (1<<PD6);
        PORTD &= ~(1<<PD6);
        TCCR2B &= ~((1<<CS22)|(1<<CS21)|(1<<CS20));
        return 0;
    }

    if (freq_hz > 10000UL) freq_hz = 10000UL; /* clamp */

    /* Try Timer2 prescalers to find OCR2A in 1..255 */
    for (uint8_t i=0; i<PRESC2_COUNT; ++i) {
        uint32_t div = presc2[i].div;
        uint64_t denom = (uint64_t)div * (uint64_t)freq_hz;
        if (denom == 0) continue;
        uint64_t top64 = (uint64_t)F_CPU / denom;
        if (top64 == 0) continue;
        uint64_t top = top64 - 1;
        if (top <= 0xFF && top >= 1) {
            OCR2A = (uint8_t)top;
            /* ensure non-inverting OC2B */
            TCCR2A = (TCCR2A & ~((1<<COM2B1)|(1<<COM2B0))) | (1<<COM2B1);
            /* set prescaler */
            TCCR2B &= ~((1<<CS22)|(1<<CS21)|(1<<CS20));
            TCCR2B |= presc2[i].cs_bits;
            /* ensure pin output */
            DDRD |= (1<<PD6);
            return 1; /* success */
        }
    }
    /* couldn't match */
    return 0;
}

void set_duty_ch2_percent(uint8_t percent) {
    if (percent > 100) percent = 100;
    uint32_t top = (OCR2A == 0) ? 1 : (uint32_t)OCR2A;
    uint32_t val = (uint32_t)percent * (top + 1) / 100;
    if (val > top) val = top;
    OCR2B = (uint8_t)val;
}

/* ----- Example main ----- */
int main(void) {
    /* init channels (pins + modes) */
    pwm1_init_default();
    pwm2_init_default();

    /* Example: set frequencies and duties */
    set_freq_ch1(2000);    /* 2 kHz on PB1 */
    set_duty_ch1_percent(50);

    set_freq_ch2(3000);    /* 3 kHz on PD6 */
    set_duty_ch2_percent(25);

    /* main loop - do nothing, PWM generated in hardware */
    while (1) {
        /* nothing */
    }
    return 0;
}

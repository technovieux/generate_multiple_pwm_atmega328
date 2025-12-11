#include <avr/io.h>

// ----------------------
//  TIMER0 → PD6 (OC0A)
// ----------------------
void pwm0_init(uint16_t freq)
{
    DDRD |= (1 << PD6);          // PD6 en sortie

    // Fast PWM mode, TOP = OCR0A
    // WGM00=1 WGM01=1 WGM02=1 → mode 7 (Fast PWM TOP=OCR0A)
    TCCR0A = (1 << WGM01) | (1 << WGM00);
    TCCR0B = (1 << WGM02);

    // NON-inverting mode sur OC0A
    TCCR0A |= (1 << COM0A1);

    // calcul du TOP pour Timer0
    // freq = Fcpu / (prescaler * (1 + TOP))
    uint16_t top = (8000000UL / (1UL * freq)) - 1;
    if (top > 255) top = 255;    // limite 8-bit

    OCR0A = top;                 // fixe la fréquence
    OCR0B = top / 2;             // duty 50%

    // prescaler = 1
    TCCR0B |= (1 << CS00);
}


// ----------------------
//  TIMER1 → PB1 (OC1A)
// ----------------------
void pwm1_init(uint16_t freq)
{
    DDRB |= (1 << PB1);          // PB1 en sortie

    // Fast PWM 8-bit (TOP = 0x00FF)
    TCCR1A = (1 << WGM10);
    TCCR1B = (1 << WGM12);

    // NON-inverting sur OC1A
    TCCR1A |= (1 << COM1A1);

    // freq = Fcpu / (prescaler * 256)
    // On ajuste le prescaler pour tomber proche
    uint16_t presc;

    if (freq > 4000) presc = 1;
    else if (freq > 500) presc = 8;
    else presc = 64;

    switch (presc) {
        case 1:  TCCR1B |= (1 << CS10); break;
        case 8:  TCCR1B |= (1 << CS11); break;
        case 64: TCCR1B |= (1 << CS11) | (1 << CS10); break;
    }

    OCR1A = 128;  // duty 50%
}


int main()
{
    pwm0_init(5000);   // PD6 → 5 kHz
    pwm1_init(2000);   // PB1 → 2 kHz

    while (1) { }
}

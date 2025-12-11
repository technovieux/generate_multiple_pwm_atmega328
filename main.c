#include <avr/io.h>

void pwm_set_frequency(uint16_t freq_hz)
{
    // Timer0 Fast PWM with OCR0A as TOP
    // freq = F_CPU / (prescaler * (1 + OCR0A))
    uint32_t top = (8000000UL / (64UL * freq_hz)) - 1;

    if(top > 255) top = 255;   // Timer0 = 8 bits
    OCR0A = (uint8_t)top;
}

void pwm_set_duty(uint8_t duty_percent)
{
    // duty = (OCR0B / OCR0A) * 100%
    OCR0B = (OCR0A * duty_percent) / 100;
}

int main(void)
{
    DDRD |= (1<<DDD6);   // PD6 = OC0A output

    // Fast PWM, TOP = OCR0A
    TCCR0A = (1<<WGM00) | (1<<WGM01) | (1<<COM0B1);
    TCCR0B = (1<<WGM02) | (1<<CS01) | (1<<CS00); // prescaler = 64

    pwm_set_frequency(5000);   // 👉 Mettre ici la fréquence voulue (1–10 kHz)
    pwm_set_duty(50);          // 50% duty

    while(1);
}

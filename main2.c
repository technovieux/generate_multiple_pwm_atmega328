#include <avr/io.h>

void pwm_pb1_init(uint16_t freq) {
    // Calcul du TOP pour la fréquence désirée
    // Timer1 en mode Fast PWM 10 bits
    // f_PWM = F_CPU / (N * (1 + TOP))
    // On choisit N = 1 (prescaler = 1) pour avoir max resolution
    uint16_t top = (F_CPU / freq) - 1;
    if(top > 0xFFFF) top = 0xFFFF; // limite pour 16 bits

    // Configure PB1/OC1A comme sortie
    DDRB |= (1 << PB1);

    // Timer1 mode 14 Fast PWM, TOP = ICR1
    TCCR1A = (1 << COM1A1) | (0 << COM1A0) | (1 << WGM11);
    TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS10); // prescaler = 1

    ICR1 = top;          // définit la fréquence
    OCR1A = top / 2;     // 50% duty cycle par défaut
}

void pwm_pb1_set_duty(uint8_t duty) {
    // duty en pourcentage 0-100
    OCR1A = (ICR1 * duty) / 100;
}

int main(void) {
    pwm_pb1_init(5000); // exemple: 5 kHz

    while(1) {
        // Exemple: varier le duty cycle
        for(uint8_t d=0; d<=100; d++) {
            pwm_pb1_set_duty(d);
            for(volatile uint32_t i=0; i<10000; i++); // simple delay
        }
    }
}

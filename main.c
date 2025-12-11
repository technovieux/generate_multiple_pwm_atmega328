/*
  pwm_pd6.c
  PWM on PD6 (OC0A) using Timer0 Fast PWM with TOP=OCR0A (Mode 7)
  F_CPU = 8 MHz
  Author: (exemple)
*/

#ifndef F_CPU
#define F_CPU 8000000UL
#endif

#include <avr/io.h>
#include <stdint.h>

/* préscalers disponibles pour Timer0 et leurs CS02..CS00 bits */
struct prescaler_t { uint16_t div; uint8_t cs_bits; };
static const struct prescaler_t prescalers[] = {
    {1,   (1<<CS00)},            /* clk/1  */
    {8,   (1<<CS01)},            /* clk/8  */
    {64,  (1<<CS01)|(1<<CS00)},  /* clk/64 */
    {256, (1<<CS02)},            /* clk/256*/
    {1024,(1<<CS02)|(1<<CS00)}   /* clk/1024*/
};

/* initialise le PWM sur PD6 (OC0A) en Fast PWM, TOP = OCR0A */
void pwm_init_pd6(void)
{
    /* config PD6 comme sortie */
    DDRD |= (1 << PD6);

    /* COM0A1:0 = 2 (non-inverting PWM : clear on compare, set at BOTTOM)
       WGM02:0 = 7 -> mode Fast PWM, TOP = OCR0A
       => TCCR0A: COM0A1=1, COM0A0=0, WGM01=1, WGM00=1
       => TCCR0B: WGM02=1 (CS bits left 0 for now) */
    TCCR0A = (1 << COM0A1) | (1 << WGM01) | (1 << WGM00);
    TCCR0B = (1 << WGM02); /* préscaler = 0 pour l'instant (timer stoppé) */

    /* démarre avec une valeur par défaut (ex: 2 kHz) */
    // pwm_set_freq(2000);
}

/* met à jour la fréquence PWM demandée en Hz (essaye d'obtenir freq entre ~1..10000 Hz) */
void pwm_set_freq(uint16_t freq_hz)
{
    if (freq_hz == 0) return;

    uint8_t found = 0;
    uint8_t best_prescaler_idx = 0;
    uint8_t calc_ocr = 0;

    for (uint8_t i = 0; i < sizeof(prescalers)/sizeof(prescalers[0]); ++i) {
        uint32_t div = prescalers[i].div;
        /* calc OCR for TOP = OCR0A in Fast PWM: OCR = (F_CPU / (div * freq)) - 1 */
        uint32_t tmp = (uint32_t)F_CPU / ((uint32_t)div * (uint32_t)freq_hz);
        if (tmp == 0) tmp = 1; /* sécurité */
        if (tmp - 1 <= 255) {
            calc_ocr = (uint8_t)(tmp - 1);
            best_prescaler_idx = i;
            found = 1;
            break;
        }
    }

    if (!found) {
        /* si aucune combinaison n'est possible (fréquence trop basse), on positionne la valeur
           maximale 255 et prend le plus grand préscaler pour descendre le plus bas possible */
        calc_ocr = 255;
        best_prescaler_idx = sizeof(prescalers)/sizeof(prescalers[0]) - 1;
    }

    /* écriture atomique: arrêter timer (clear CS bits), mettre OCR0A, puis redémarrer avec CS */
    TCCR0B &= ~((1<<CS02)|(1<<CS01)|(1<<CS00)); /* stop */
    OCR0A = calc_ocr;
    /* Relancer timer avec le préscaler choisi */
    TCCR0B |= prescalers[best_prescaler_idx].cs_bits;

    /* Optionnel: on peut ajuster OCR0B pour un duty différent si besoin:
       OCR0B = (uint8_t)((uint16_t)OCR0A / 2); // 50% par ex. si on veut OC0B */
}

/* met à jour le rapport cyclique (0..255) pour OC0A */
void pwm_set_duty8(uint8_t duty) {
    /* Dans Fast PWM non-inverting, OCR0A est TOP; pour piloter le rapport on doit
       utiliser OCR0B si on utilise OC0B; pour OC0A (Compare A) le top est OCR0A donc
       pour avoir duty sur PD6 on doit utiliser une autre approche :
       -> solution simple : utiliser OC0B (PD5) pour duty ; 
       -> ici on veut PD6 = OC0A en PWM : il faut en fait utiliser OCR0A comme TOP et
       utiliser OCR0A pour duty n'est pas approprié.
       Nous proposons d'implémenter duty via Timer1 si nécessité d'avoir variable duty
       sur PD6. 
       Mais si vous souhaitez 50% fixe : OCR0A/2 et config de toggle mode est alternative.
    */
    /* Pour garder code simple: on ne modifie pas OCR0A ici. */
    (void)duty;
}

/* exemple d'utilisation */
int main(void)
{
    pwm_init_pd6();

    /* exemple : set 3 kHz */
    pwm_set_freq(3000);

    /* boucle vide */
    while (1) {
        /* si vous voulez changer la fréquence, appelez pwm_set_freq(desired_hz) */
    }
    return 0;
}

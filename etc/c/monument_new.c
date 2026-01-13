/*
 * monument.c
 * ATtiny13A @ 1.2 MHz (default internal RC)
 * WinAVR-20100110
 *
 * Function:
 * - PB1 = 1 → power to potentiometer
 * - Read ADC from PB4 (ADC2)
 * - PB2 = 0 (unused output, forced low)
 * - PB0 = 1 for time = 30..120 min (set by potentiometer)
 * - After timeout → PB0 = 0 → sleep forever
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>


// --- Manual WDT bit definitions (for compatibility with old WinAVR) ---
#ifndef WDIE
  #define WDIE    6   // Watchdog Interrupt Enable
#endif
#ifndef WDP2
  #define WDP2    2
#endif
#ifndef WDP1
  #define WDP1    1
#endif
#ifndef WDP0
  #define WDP0    0
#endif

// Time range in seconds
#define MIN_TIME_SEC 1800UL   // 30 min
#define MAX_TIME_SEC 7200UL   // 120 min
#define TIME_RANGE    (MAX_TIME_SEC - MIN_TIME_SEC) // 5400 sec

volatile uint32_t wdt_counter = 0;
volatile uint32_t target_seconds = MIN_TIME_SEC; // will be set from ADC

// WDT ~1.0 sec interrupt
ISR(WDT_vect) {
    if (wdt_counter < target_seconds) {
        wdt_counter++;
    } else {
        // Time is up!
        PORTB &= ~(1 << PB0); // Turn off load
        wdt_disable();
        set_sleep_mode(SLEEP_MODE_PWR_DOWN);
        cli();
        sleep_enable();
        sleep_cpu(); // Deep sleep forever
    }
}

int main(void) {
    // --- I/O Setup ---
    DDRB  = (1 << PB0) | (1 << PB1) | (1 << PB2); // PB0, PB1, PB2 as outputs
    PORTB = (1 << PB1);                            // PB1 = 1 (power to pot), others = 0
    PORTB &= ~(1 << PB2);                          // PB2 = 0

    // --- ADC Setup: read PB4 (ADC2) ---
    ADMUX = (1 << REFS0) | (1 << MUX1); // AVcc ref, ADC2 (PB4)
    // Prescaler 128 → ADC clock = 1.2 MHz / 128 ≈ 9.4 kHz (within 50–200 kHz spec)
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
    ADCSRA |= (1 << ADSC);              // Start conversion
    while (ADCSRA & (1 << ADSC));       // Wait for completion

    uint8_t adc_val = ADCH; // Right-aligned, so ADCH = high 8 bits (0–255)

    // --- Calculate time: map adc_val (0–255) → 1800–7200 sec ---
    // Use 32-bit arithmetic to avoid overflow
    target_seconds = MIN_TIME_SEC + ((uint32_t)adc_val * TIME_RANGE) / 255UL;

    // Safety: ensure bounds (optional, but good practice)
    if (target_seconds < MIN_TIME_SEC) target_seconds = MIN_TIME_SEC;
    if (target_seconds > MAX_TIME_SEC) target_seconds = MAX_TIME_SEC;

    // --- Activate load ---
    PORTB |= (1 << PB0); // Turn on PB0

    // --- Configure WDT for ~1.0 sec interrupts ---
    // WDP2..0 = 110 → 1.0 sec (typical at 3V–5V, 128 kHz WDT oscillator)
    WDTCR = (1 << WDIE) | (1 << WDP2) | (1 << WDP1); // ~1.0 sec

    wdt_counter = 0;
    sei(); // Enable interrupts

    // --- Main loop: sleep between WDT ticks ---
    set_sleep_mode(SLEEP_MODE_IDLE);
    while (1) {
        sleep_enable();
        sleep_cpu();
        sleep_disable();
    }
}
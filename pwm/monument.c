#define F_CPU 9600000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>

volatile uint16_t wdt_wake_count = 0;
volatile uint8_t reached = 0;

#ifndef WDIE
  #define WDIE    6   // Watchdog Interrupt Enable
#endif
#ifndef WDP2
  #define WDP2    2
#endif
#ifndef WDP3
  #define WDP3    3
#endif
#ifndef WDP1
  #define WDP1    1
#endif

#define top_pwm   47 // (F_CPU/(2*prescaler*f_pwm)) - 1 = 47

ISR(WDT_vect)
{ // Будем просыпаться каждые ~8 с
  wdt_wake_count++;
  if (!reached && wdt_wake_count >= (1800UL / 8UL)) { // 1800s / 8s = 225
    // Установим ~5% скважность:
    uint8_t duty5 = (uint16_t)(top_pwm + 1) * 5;
    duty5 = (duty5 + 50) / 100;
    if (duty5 < 1) duty5 = 1;
    OCR0B = duty5;
    reached = 1; // сигнализируем main о достижении
                 // не отключаем WDT здесь — это сделает main (в безопасной секции)
  } // if
} // ISR(WDT_vect

static void wdt_enable_interrupt_8s(void)
{ // Enable WDT interrupt only (8s). Timed sequence required.
  cli();
  wdt_reset();
  MCUSR &= ~(1<<WDRF);
  // timed sequence to change WDTCR
  WDTCR |= (1<<WDCE) | (1<<WDE);
  // WDP3:0 = 1001 -> 8s ; enable WDIE, clear WDE
  WDTCR = (1<<WDIE) | (1<<WDP3) | (1<<WDP0);
  sei();
} // wdt_enable_interrupt_8s

static void wdt_disabl(void)
{ // Disable WDT (timed sequence)
  cli();
  wdt_reset();
  MCUSR &= ~(1<<WDRF);
  WDTCR |= (1<<WDCE) | (1<<WDE);
  WDTCR = 0x00;
  sei();
} // wdt_disabl

int main(void)
{
// Настройка выводов
DDRB |= (1<<PB1); // PB1 (OC0B) — выход для LED

// Отключаем лишние модули для экономии:
ADCSRA &= ~(1<<ADEN); // отключить ADC
ACSR |= (1<<ACD); // отключить аналоговый компаратор

// Настройка Timer0 для Phase Correct PWM с TOP = OCR0A
// Для ~100 kHz при F_CPU=9.6MHz и prescaler=1:
// OCR0A = 
OCR0A = top_pwm;
OCR0B = OCR0A; // 100% сразу
// WGM02:0 = 101 -> Phase Correct, TOP = OCR0A
// COM0B1:0 = 10 -> Non-inverting on OC0B
TCCR0A = (1<<WGM00) | (1<<COM0B1);
TCCR0B = (1<<WGM02) | (1<<CS00); // prescaler = 1

wdt_enable_interrupt_8s();

// Настройка режима сна — Idle (таймер будет работать)
set_sleep_mode(SLEEP_MODE_IDLE);
sleep_enable();

sei();

// Основной цикл: спим в Idle, просыпаемся по WDT прерыванию
for (;;) {
  sleep_cpu(); // засыпает, Timer0 и WDT продолжают работать
  // После пробуждения выполняется код здесь
  if (reached) {
    // Отключаем WDT, чтобы не пробуждался лишний раз
    wdt_disabl();

    // Можно дополнительно отключить ненужные прерывания/модули
    // и затем снова перейти в Idle — PWM сохранится
    // sleep_cpu() можно вызывать в бесконечном цикле
    for (;;) {
      sleep_cpu();
    } // for
  } // if reached
// Иначе вернёмся в сон и дождёмся следующего WDT
} // for

return 0;
}
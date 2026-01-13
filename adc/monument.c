#define F_CPU 9600000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <util/delay.h>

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

volatile uint32_t wdt_wake_count = 0;
volatile uint8_t time_reached = 0;

static void wdt_enable_interrupt_8s(void)
{
cli();
wdt_reset();
MCUSR &= ~(1<<WDRF);
// timed sequence
WDTCR |= (1<<WDCE) | (1<<WDE);
// WDP3:0 = 1001 -> 8s ; enable WDIE, clear WDE
WDTCR = (1<<WDIE) | (1<<WDP3) | (1<<WDP0);
sei();
}

// Отключить WDT
static void wdt_disabl(void)
{
cli();
wdt_reset();
MCUSR &= ~(1<<WDRF);
WDTCR |= (1<<WDCE) | (1<<WDE);
WDTCR = 0x00;
sei();
}

ISR(WDT_vect)
{
wdt_wake_count++;
}

int main(void)
{
// PB1 — LED (active HIGH)
DDRB |= (1<<PB1);
PORTB &= ~(1<<PB1);
PORTB |= (1<<PB1);

ACSR |= (1<<ACD);     // Comparator disable
ADCSRA &= ~(1<<ADEN);

// Подготовка к чтению ADC на ADC2 (PB4).
// Подключим PB0 к VCC только на время чтения:
// PB0 = output HIGH
DDRB |= (1<<PB0);
PORTB |= (1<<PB0);
_delay_ms(5);

// Отключаем цифровой вход на ADC2 для экономии (DIDR0)
DIDR0 |= (1<<ADC2D);

// Настройка ADC:
// Vref = Vcc (REFS0 = 1), канал ADC2 (MUX = 010)
ADMUX = (1<<REFS0) | (1<<MUX1); // REFS0=1 (AVcc), MUX1=1 -> ADC2
// Prescaler = 128 (ADPS2..0 = 111) при F_CPU=9.6MHz -> ~75kHz ADC clock
ADCSRA = (1<<ADEN) | (1<<ADPS2) | (1<<ADPS1) | (1<<ADPS0);

_delay_us(10); // небольшой прогрев ADC / входа

// Одно преобразование
ADCSRA |= (1<<ADSC);
while (ADCSRA & (1<<ADSC)) ; // дождаться окончания
uint16_t adc = ADC; // прочитать 10-bit результат

ADCSRA &= ~(1<<ADEN);

PORTB &= ~(1<<PB0);
DDRB &= ~(1<<PB0); // PB0 = Hi-Z

// Можно оставить DIDR0 установленным (цифровой вход выключен) — это экономит ток


adc = 0;
// Преобразуем ADC (0..1023) в минуты (30..120)
// minutes = 30 + round(adc * 90 / 1023)
uint32_t minutes = 30 + ( (uint32_t)adc * 90 + 511 ) / 1023;
if (minutes < 30) minutes = 30;
if (minutes > 120) minutes = 120;

// Вычислим необходимое число шагов WDT (~8s) для total_seconds
uint32_t total_seconds = minutes * 60UL;
uint32_t wdt_counts_needed = (total_seconds + 7) / 8; // округление вверх

// Настроим режим сна Power-Down (WDT может пробудить)
set_sleep_mode(SLEEP_MODE_PWR_DOWN);
sleep_enable();

// Включаем WDT прерывание 8s
wdt_wake_count = 0;
time_reached = 0;
wdt_enable_interrupt_8s();
sei();

// Основной цикл: ложимся в Power-Down и считаем пробуждения
while (!time_reached) {
sleep_cpu(); // уходим в сон, проснёмся по WDT
// После пробуждения
if (wdt_wake_count >= wdt_counts_needed) {
time_reached = 1;
}
}

// Время истекло: выключаем LED, отключаем WDT и уходим в глубокий сон навсегда
PORTB &= ~(1<<PB1); // LED off
wdt_disabl();

// Можно дополнительно отключить DIDR0 = 0 (оставим для экономии)
// Уйдём в Power-Down навсегда
for (;;) {
sleep_cpu();
}

return 0;
}
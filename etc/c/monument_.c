/*
* monument.c
* WinAVR-20100110
* Tiny13
*
* Created: 02.01.2016
*  Author: Eduardo
*
*/ 

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <util/delay.h>
#include <stdint.h>

#ifndef BV
#define BV(b) (1UL << (b))
#endif

volatile uint32_t wdt_ticks = 0;

/* WDT ISR: примерно каждые ~8 секунд */
ISR(WDT_vect)
{
++wdt_ticks;
}

/* Включить WDT в режим прерывания ~8s */
static void wdt_enable_interrupt_8s(void)
{
cli();
wdt_reset();
MCUSR &= ~(1 << WDRF);
WDTCR |= (1 << WDCE) | (1 << WDE);
WDTCR = (1 << WDIE) | (1 << WDP3) | (1 << WDP0);
sei();
}

/* Отключаем WDT безопасно */
static void wdt_disable_safe(void)
{
cli();
wdt_reset();
WDTCR |= (1 << WDCE) | (1 << WDE);
WDTCR = 0x00;
sei();
}

/* Одноразовое 8-бит чтение ADC с PB4 (ADC2 на ATtiny13).
Перед чтением кратко включает PB1 как питание потенциометра.
Отключает ADC и цифровой вход после измерения. */
static uint8_t adc_read_pb4_powered_by_pb1(void)
{
uint8_t v;

/* Включаем PB1 как выход и ставим в 1 — питать потенциометр */
PORTB |= BV(PB1);
DDRB |= BV(PB1);

/* Отключаем цифровой вход для ADC2 (PB4) — уменьшает потребление */
DIDR0 |= (1 << ADC2D);

/* Настройка ADC: ADLAR=1 -> ADCH содержит 8-бит результат; MUX=010 -> ADC2 (PB4) */
ADMUX = (1 << ADLAR) | (0 << REFS0) | (1 << MUX1) | (0 << MUX0);

/* Enable ADC + prescaler 128 */
ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

_delay_ms(5); /* стабилизация напряжения на потенциометре */

/* Старт преобразования и ожидание */
ADCSRA |= (1 << ADSC);
while (ADCSRA & (1 << ADSC)) { /* wait */ }

v = ADCH; /* 8-бит результат */

/* Отключаем ADC и сбрасываем конфигурацию ADCSRA для экономии */
ADCSRA = 0x00;

/* Можно оставить DIDR0 с установленным битом (цифровой вход отключён), это экономит ток.
Если требуется вернуть цифровой вход — сбросьте бит: DIDR0 &= ~(1<<ADC2D); */

/* Снимаем питание с потенциометра: делаем PB1 входом и отключаем подтяжку */
DDRB &= ~BV(PB1); /* PB1 как вход (Hi-Z) */
PORTB &= ~BV(PB1); /* отключаем pull-up */

return v;
}

int main(void)
{
uint8_t adc8;
uint32_t seconds;
uint32_t target_ticks;

/* Настройка портов:
PB0 - силовой ключ (выход)
PB1 - питание потенциометра (будет включаться только при чтении)
PB2 - выход, установим в 0
PB4 - ADC вход
*/
DDRB |= BV(PB0) | BV(PB2); /* PB0, PB2 как выходы; PB1 оставляем входом */
PORTB &= ~(BV(PB0) | BV(PB1) | BV(PB2)); /* PB0=0, PB2=0, PB1 pull-up off */

/* Одноразовое чтение ADC, кратковременно включая PB1 */
adc8 = adc_read_pb4_powered_by_pb1();

/* Преобразуем adc8 (0..255) в секунды: 30мин (1800s) .. 120мин (7200s) */
seconds = 1800UL + ((uint32_t)adc8 * 5400UL) / 255UL;
target_ticks = (seconds + 4UL) / 8UL; /* округл. до WDT-таков (~8с) */

/* Включаем WDT-прерывания */
wdt_enable_interrupt_8s();

/* Включаем силовой ключ (PB0 = 1) */
PORTB |= BV(PB0);

/* Ждём target_ticks прерываний WDT, при этом спим в Power-down */
while (wdt_ticks < target_ticks) {
set_sleep_mode(SLEEP_MODE_PWR_DOWN);
sleep_enable();
sleep_cpu(); /* проснётся по WDT_vect */
sleep_disable();
}

/* Выключаем силовой ключ */
PORTB &= ~BV(PB0);

/* Выключаем WDT */
wdt_disable_safe();

/* Переводим MCU в окончательный Power-down */
set_sleep_mode(SLEEP_MODE_PWR_DOWN);
sleep_enable();
sleep_cpu();

for (;;); /* не должно вернуться сюда */
return 0;
}
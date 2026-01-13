//тобы получить 9.6 MHz — отключите CKDIV8 в настройках фьюзов программой программатора 

#define F_CPU 9600000UL // если у вас внутренний RC 9.6 MHz и CKDIV8 отключён
#include <avr/io.h>
#include <util/delay.h>

int main(void)
{
// Настроим PB1 (OC0B) как выход
DDRB |= (1<<PB1);

// Настройка Timer0:
// Режим: PWM, Phase Correct, TOP = OCR0A (WGM02:0 = 101)
// Non-inverting on OC0B (COM0B1:0 = 10)
// prescaler = 1 (CS02:0 = 001)
//
// В коде используем именные биты из <avr/io.h>
OCR0A = 159; // 30 kHz 217; // TOP для ~22 kHz при F_CPU = 9.6 MHz
OCR0B = 80; // 108; // стартовая скважность (пример 50%)
TCCR0A = (1<<WGM00) | (0<<WGM01) | (1<<COM0B1); // WGM00=1, WGM01=0, COM0B1=1 (non-inverting)
TCCR0B = (1<<WGM02) | (1<<CS00); // WGM02=1, prescaler = 1

while (1)
{
/*
  // 50% brightness
  OCR0B = (OCR0A + 1) / 2; // ≈50%
  for (uint8_t i=0; i<10; i++) _delay_ms(1000);

  // 1% brightness
  OCR0B = (OCR0A + 1) / 100; // ≈1%
  if (OCR0B < 1) OCR0B = 1; // минимум 1
  for (uint8_t i=0; i<30; i++) _delay_ms(1000);
*/  
  // 100% brightness
  // В non-inverting режиме значение == TOP даёт максимально возможную скважность.
  OCR0B = OCR0A;
  for (uint8_t i=0; i<10; i++) _delay_ms(1000);


} // while
return 0;
} // main


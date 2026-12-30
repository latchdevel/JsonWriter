/*
   Example code for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on bare-metal AVR.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   avr-gcc -std=c++11 -Os -mmcu=atmega328p -I../../src AVRBareMetal.cpp -o AVRBareMetal.elf
   avr-objcopy -O ihex -R .eeprom AVRBareMetal.elf AVRBareMetal.hex

   Expected UART0 output:
   {"mcu":"ATmega328P","count":0,"vcc":4.985}
*/

#ifndef F_CPU
  #define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <util/delay.h>

#include <JsonWriter.h>

// Bare-metal UART0 driver for ATmega328P (9600 bps @ 16 MHz)
class UartStream : public Print {
   public:
      void begin(uint32_t baud) {
         uint16_t ubrr = (F_CPU / (16UL * baud)) - 1;
         UBRR0H = static_cast<uint8_t>(ubrr >> 8);
         UBRR0L = static_cast<uint8_t>(ubrr);
         UCSR0B = (1 << TXEN0);                  // Enable transmitter
         UCSR0C = (1 << UCSZ01) | (1 << UCSZ00); // 8-bit data, 1 stop bit, no parity
      }

      size_t write(uint8_t b) override {
         while (!(UCSR0A & (1 << UDRE0))); // Wait until transmit buffer is empty
         UDR0 = b;
         return 1;
      }
};

int main(void) {
   UartStream uart;
   uart.begin(9600);

   uint32_t counter = 0;

   while (1) {
      // RAII scope opens '{' and automatically closes '}' with newline
      {
         JsonWriter json(uart); // Compact mode (0 spaces) for minimal UART traffic

         json.field(F("mcu"), F("ATmega328P"))
             .field(F("count"), counter++)
             .fieldFixed(F("vcc"), 4985, 1000); // 4.985 V without float math
      }

      _delay_ms(1000);
   }

   return 0;
}

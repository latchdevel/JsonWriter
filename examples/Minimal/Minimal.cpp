/*
   Example code for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on portable C++.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   g++ -std=c++11 -Wall -Wextra -I../../src Minimal.cpp -o Minimal && ./Minimal

   Expected output:
   {
     "status": "ok"
   }

   {"pulses_per_liter":1.0,"datetime":"2026-12-13T00:20:00+01:00","error":null}

   {
     "sensor": "BME280",
     "temp": 22.5,
     "liters": 27.050,
     "error": null
   }
*/

#include <stdio.h>
#include <JsonWriter.h>

// Minimal Print implementation redirecting output to standard console (stdout).
class ConsolePrint : public Print {
   public:
      size_t write(uint8_t c) override {
         putchar(c);
         return 1;
      }
};

int main() {
   ConsolePrint out;

   // One-liner using a temporary object: automatically closes ('}') at the semicolon
   JsonWriter(out,2).field(F("status"), "ok");

   out.println();

   // Explicit closure with .close(): closes the JSON object immediately without extra braces
   JsonWriter json(out);
   json.field(F("pulses_per_liter"), 1.0f, 1);
   json.field(F("datetime"), "2026-12-13T00:20:00+01:00");
   json.field(F("error"),nullptr);
   json.close(true);

   out.println();

   // Scoped RAII block with 2-space pretty-printing: automatically closes ('}') at block exit
   {
      JsonWriter json(out, 2);
      json.field(F("sensor"), "BME280")
          .field(F("temp"), 22.5f, 1)
          .fieldFixed(F("liters"), 27050, 1000)
          .fieldNull(F("error"));
   }

   return 0;

}

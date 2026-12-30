/* 
   Example sketch for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on Arduino.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   Expected Serial output:
   {"device":"arduino-uno","uptime_ms":12,"active":true}
*/

#include <JsonWriter.h>

void setup() {
   Serial.begin(115200);
   while (!Serial) { ; }

   // Enclosing JsonWriter in a block { ... } automatically closes the JSON '}' at the end
   {
      JsonWriter json(Serial); // Compact single-line output (default indent = 0)

      json.field(F("device"), F("arduino-uno"))
          .field(F("uptime_ms"), millis())
          .field(F("active"), true);
   }
}

void loop() {
   // Nothing to do
}

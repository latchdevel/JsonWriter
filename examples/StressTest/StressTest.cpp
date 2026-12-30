/*
   Example code for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on portable C++.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   g++ -std=c++11 -Wall -Wextra -I../../src StressTest.cpp -o StressTest && ./StressTest

   Stress test for JsonWriter covering mismatched container closes, root over-closing,
   long arrays (> MAX_DEPTH items), deep alternating nesting, auto-closing in close(),
   and ignored writes after closing.

   See 'StressTest.json' file for the expected output.
*/

#include <stdio.h>
#include <JsonWriter.h>

const char KEY_SENSORS[] PROGMEM = "sensors";

// Minimal Print implementation redirecting output to standard console (stdout).
class StdoutPrint : public Print {
   public:
      size_t write(uint8_t c) override {
         putchar(c);
         return 1;
      }
};

int main() {

   StdoutPrint console;
   JsonWriter json(console, 2);

   // Base case + attempts to over-close at root and mismatch container types
   json.beginObject(flashKey(KEY_SENSORS))
       .field(F("temperature"), 23.456f, 2)
       .field(F("humidity"), 58)
       .endArray()   // Ignored: open container is an object, not an array
       .endObject()
       .endArray();  // Ignored: already at root level (depth == 1)

   // Mixed array with unnamed objects and mismatched close attempts
   json.beginArray(F("readings"))
       .item(100)
       .item(200.5f, 1)
       .item(F("ok"))
       .itemNull()
       .beginObject()
         .field(F("ch"), 1)
         .field(F("mv"), 3300)
         .endArray() // Ignored: currently inside an unnamed object
       .endObject()
       .endObject()  // Ignored: current container is now the "readings" array
       .endArray();

   // Long array (> 32 items) confirming MAX_DEPTH only limits nesting depth
   json.beginArray(F("bulk_samples"));
   for (uint16_t i = 0; i < 120; ++i) {
      json.beginObject()
          .field(F("idx"), i)
          .field(F("val"), i * 0.25f, 2)
          .endObject();
   }
   json.endArray();

   // Alternating object/array nesting across 28 levels (within MAX_DEPTH = 32)
   json.beginObject(F("deep_tree")); // depth: 1 -> 2
   uint8_t openedLevels = 1;
   for (uint8_t level = 0; level < 27; ++level) {
      if (level % 2 == 0) {
         json.beginArray(F("next"));
      } else {
         json.beginObject();
      }
      openedLevels++;
   }
   json.beginObject().field(F("leaf"), F("reached")).endObject();

   // Close in exact reverse order matching how each level was opened
   for (int8_t level = 26; level >= 0; --level) {
      if (level % 2 == 0) {
         json.endArray();
      } else {
         json.endObject();
      }
      openedLevels--;
   }
   json.endObject(); // Closes "deep_tree" (returns to depth == 1)

   // Containers left open intentionally to test auto-closing in close()
   json.beginObject(F("unclosed_branch"))
       .field(F("status"), F("partial"))
       .beginArray(F("pending_items"))
       .item(1)
       .item(2)
       .beginObject()
         .field(F("orphan"), true);
   // Skip endObject() and endArray(): close() must emit '}', ']', and '}' in that order

   json.close();
   json.close(); // Second call ignored

   // Writes after close(): must be ignored completely
   json.field(F("after_close"), 999);
   json.beginObject(F("ghost")).field(F("x"), 1).endObject();

   return 0;
}

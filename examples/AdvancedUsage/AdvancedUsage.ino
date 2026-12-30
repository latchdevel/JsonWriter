/*
   Example sketch for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on Arduino.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   Expected Serial output:
   {
     "node_id": 42,
     "firmware": "1.0.0",
     "online": true,
     "last_error": null,
     "total_liters": 27.050,
     "sensors": {
       "temperature": 23.46,
       "humidity": 58
     },
     "readings": [
       100,
       200.5,
       "ok",
       null,
       {
         "ch": 1,
         "mv": 3300
       }
     ],
     "log": "Boot 15ms"
   }
*/

#include <JsonWriter.h>

// Keys stored in Flash (PROGMEM) to save RAM on AVR
const char KEY_FIRMWARE[] PROGMEM = "firmware";
const char KEY_SENSORS[]  PROGMEM = "sensors";

void setup() {
  	Serial.begin(115200);
  	while (!Serial) { ; }

  	// Pretty-printed JSON with 2 spaces of indentation
  	{
      JsonWriter json(Serial, 2);

      // 1. Standard fields & PROGMEM keys
      json.field(F("node_id"), 42)
          .field(flashKey(KEY_FIRMWARE), F("1.0.0"))
          .field(F("online"), true)
          .fieldNull(F("last_error"));

      // 2. Fixed-point decimal without float overhead (saves ~1.5 KB Flash on AVR)
      // 27050 with scale 1000 -> 27.050
      json.fieldFixed(F("total_liters"), 27050, 1000);

      // 3. Nested object
      json.beginObject(flashKey(KEY_SENSORS))
          .field(F("temperature"), 23.456f, 2)
          .field(F("humidity"), 58)
          .endObject();

      // 4. Array with mixed types and nested unnamed objects
      json.beginArray(F("readings"))
          .item(100)
          .item(200.5f, 1)
          .item(F("ok"))
          .itemNull()
          .beginObject()
            .field(F("ch"), 1)
            .field(F("mv"), 3300)
          .endObject()
          .endArray();

      // 5. Streamed string built in chunks without temporary buffers
      json.beginString(F("log"));
      Serial.print(F("Boot "));
      Serial.print(millis());
      Serial.print(F("ms"));
      json.endString();
  	}
}

void loop() {
  	// Nothing to do
}

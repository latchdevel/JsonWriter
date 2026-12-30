/*
   Example code for the JsonWriter library.
   Demonstrates zero-allocation JSON streaming serialization on portable C++.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter
   This example code is subject to the terms of the Mozilla Public License 2.0

   g++ -std=c++11 -Wall -Wextra -I../../src Standalone.cpp -o Standalone && ./Standalone

   Expected output:
   --- Console Output (Indented) ---
   {
     "platform": "Standalone C++",
     "version": 1,
     "voltage": 3.315,
     "status": [
       "ok",
       true,
       null
     ]
   }
   
   --- Fixed Buffer Output (Compact) ---
   Captured (31 bytes): {"sensor":"PT100","temp":21.85}
*/


#include <cstdio>
#include <cstring>
#include <JsonWriter.h>

// Minimal Print implementation writing directly to standard output (console)
class StdoutPrint : public Print {
   public:
      size_t write(uint8_t c) override {
         return (std::putchar(c) != EOF) ? 1 : 0;
      }
};

// Minimal Print implementation writing into a fixed-size RAM buffer (no heap)
class BufferPrint : public Print {
   private:
      char* buffer;
      size_t capacity;
      size_t index = 0;

   public:
      BufferPrint(char* buf, size_t cap) : buffer(buf), capacity(cap) {
         if (capacity > 0) buffer[0] = '\0';
      }

      size_t write(uint8_t c) override {
         if (index + 1 >= capacity) return 0; // Prevent buffer overflow
         buffer[index++] = static_cast<char>(c);
         buffer[index] = '\0';
         return 1;
      }

      const char* c_str() const { return buffer; }
};

int main() {
   // Example A: Pretty-printed output to console
   std::printf("--- Console Output (Indented) ---\n");
   {
      StdoutPrint console;
      JsonWriter json(console, 2);
      json.field(F("platform"), "Standalone C++")
          .field(F("version"), 1)
          .fieldFixed(F("voltage"), 3315, 1000)
          .beginArray(F("status"))
             .item("ok")
             .item(true)
             .itemNull()
          .endArray();
   }

   // Example B: Compact output captured into a fixed stack buffer
   std::printf("\n--- Fixed Buffer Output (Compact) ---\n");
   char rawJson[128];
   {
      BufferPrint memOut(rawJson, sizeof(rawJson));
      JsonWriter json(memOut); // indent = 0 (compact)
      json.field("sensor", "PT100")
          .field("temp", 21.85, 2);
   }
   std::printf("Captured (%zu bytes): %s\n", std::strlen(rawJson), rawJson);

   return 0;
}

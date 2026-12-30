/*
   Ultra-lightweight, zero-allocation JSON streaming serializer for portable C++.

   Copyright (c) 2026 Jorge Rivera. https://github.com/latchdevel/JsonWriter

   This Source Code Form is subject to the terms of the Mozilla Public
   License, v. 2.0. If a copy of the MPL was not distributed with this
   file, You can obtain one at https://mozilla.org/MPL/2.0/
*/

#ifndef JSON_WRITER_H_INCLUDED
#define JSON_WRITER_H_INCLUDED

#ifdef ARDUINO
   #include <Arduino.h>       // Native Arduino Core (Print, PROGMEM, F(), __FlashStringHelper).
#else
   #include <stddef.h>        // Required for size_t.
   #include <stdint.h>        // Required for uint8_t, uint16_t, uint32_t.
   #include <math.h>          // Required for isnan, isinf.

   class __FlashStringHelper; // Forward declaration for Flash-resident string type compatibility.

   #ifdef __AVR__
      #include <avr/pgmspace.h>
      #ifndef F
         // Stores a string literal in AVR Flash memory (PROGMEM) in bare-metal builds.
         #define F(str) (reinterpret_cast<const __FlashStringHelper*>(PSTR(str)))
      #endif
   #else
      #ifndef F
         // No-op Flash string macro for unified-memory architectures (PC, ARM, etc.).
         #define F(str) (reinterpret_cast<const __FlashStringHelper*>(str))
      #endif
      #ifndef PROGMEM
         // No-op storage qualifier on targets without separate Flash address space.
         #define PROGMEM
      #endif
      #ifndef pgm_read_byte
         // Direct memory read on targets without separate Flash address space.
         #define pgm_read_byte(addr) (*(reinterpret_cast<const uint8_t*>(addr)))
      #endif
   #endif

   /**
    * @brief Minimal fallback Print interface for standalone and bare-metal C++ environments.
    */
   class Print {
      public:
         virtual ~Print() = default;

         /**
          * @brief Writes a single byte to the underlying output stream.
          * @param[in] b Byte to transmit.
          * @return Number of bytes written (typically 1 on success, 0 on error).
          */
         virtual size_t write(uint8_t c) = 0;

         /**
          * @brief Prints a Flash-resident string (AVR PROGMEM or standard pointer on non-AVR).
          * @param str Pointer wrapped as __FlashStringHelper*.
          * @return Number of bytes written.
          */
         size_t print(const __FlashStringHelper *str) {
            #ifdef __AVR__
               const char *p = reinterpret_cast<const char *>(str);
               size_t count = 0;
               while (uint8_t c = pgm_read_byte(p++)) {
                  count += write(c);
               }
               return count;
            #else
               return print(reinterpret_cast<const char*>(str));
            #endif
         }

         size_t print(char c) {
            return write(static_cast<uint8_t>(c));
         }

         size_t print(const char *str) {
            size_t count = 0;
            while (str && *str) {
               count += write(static_cast<uint8_t>(*str++));
            }
            return count;
         }

         size_t print(unsigned long n) {
            char buf[11];
            char *str = &buf[sizeof(buf) - 1];
            *str = '\0';
            do {
               *--str = (n % 10) + '0';
               n /= 10;
            } while (n > 0);
            return print(str);
         }

         size_t print(long n) {
            if (n < 0) {
               return print('-') + print(static_cast<unsigned long>(-n));
            }
            return print(static_cast<unsigned long>(n));
         }

         size_t print(int n) { 
            return print(static_cast<long>(n));
         }

         size_t print(unsigned int n) {
            return print(static_cast<unsigned long>(n));
         }

         size_t print(double number, uint8_t digits = 2) {
            size_t n = 0;
            if (number < 0.0) {
               n += print('-');
               number = -number;
            }
            double rounding = 0.5;
            for (uint8_t i = 0; i < digits; ++i) rounding /= 10.0;
            number += rounding;

            unsigned long int_part = static_cast<unsigned long>(number);
            double remainder = number - static_cast<double>(int_part);
            n += print(int_part);

            if (digits > 0) {
               n += print('.');
               while (digits-- > 0) {
                  remainder *= 10.0;
                  uint8_t toPrint = static_cast<uint8_t>(remainder);
                  n += print(static_cast<unsigned int>(toPrint));
                  remainder -= toPrint;
               }
            }
            return n;
         }

         size_t println() {
            return print("\r\n");
         }

         template <typename T>
         size_t println(const T& val) {
            return print(val) + println();
         }
   };
#endif

/**
 * @brief Ultra-lightweight, zero-allocation JSON streaming serializer for portable C++.
 */
class JsonWriter {
   protected:
      /** @brief True after close() has emitted the closing root delimiter. */                 
      bool isClosed = false;        // Guard flag to prevent closing the JSON object twice 

      /** @brief Returns the configured indentation width in spaces (0 = compact). */
      uint8_t getIndentSpaces() const { return indentSpaces; }

      /** @brief Returns current container nesting depth (0 = unstarted/closed root, 1 = root). */
      uint8_t getDepth() const { return depth; }

      /** @brief Unwinds open containers down to targetDepth (e.g., 1 to return to the root container). */
      void unwindTo(uint8_t targetDepth) {
         if (inString) {
            endString();
         }
         while (depth > targetDepth) {
            closeContainer(currentIsArray());
         }
      }

   private:
      /** @brief Maximum simultaneous container nesting depth (root = 1). */
      static constexpr uint8_t MAX_DEPTH = 32; 

      Print& out;                   // Output stream target (e.g., Serial, File, Client).
      uint8_t indentSpaces;         // Spaces per indentation level (0 = compact single-line output).

      uint32_t containerMask = 0;   // bit 0 = object ('}'), bit 1 = array (']').
      uint8_t depth = 0;            // Current nesting depth (0 = root container not yet started).
      bool firstField = true;       // Tracks whether the next element is the first in the current scope.
      bool hasRoot = false;         // True once the root container has been opened.
      bool inString = false;        // True while streaming a string value between beginString() and endString().

      /** @brief Internal wrapper to handle both RAM and Flash string keys uniformly. */
      struct JsonKey {
         const void* ptr;        // Pointer to the string data in RAM or Flash.
         bool isFlash;           // True if the pointer resides in Flash memory.

         /** @brief Constructs a key from a standard RAM C-string. */
         JsonKey(const char* str)                : ptr(str), isFlash(false) {}

         /** @brief Constructs a key from a Flash-resident string (F() macro). */
         JsonKey(const __FlashStringHelper* str) : ptr(str), isFlash(true)  {}
      };

      /**
       * @brief Records a newly opened nested container in the container bitmask and advances depth.
       *        Calls that would reach or exceed MAX_DEPTH are ignored.
       * @param isArray true for a JSON array ('[' / ']'), false for a JSON object ('{' / '}').
       */
      void pushContainer(bool isArray) {
         if (depth >= MAX_DEPTH) return;
         if (isArray) {
            containerMask |= (1UL << depth);
         } else {
            containerMask &= ~(1UL << depth);
         }
         depth++;
      }

      /**
       * @brief Checks whether the innermost open container is a JSON array.
       * @return true if depth > 0 and the current container bit is set (array); false otherwise.
       */
      bool currentIsArray() const {
         return depth > 0 && ((containerMask & (1UL << (depth - 1))) != 0);
      }

      /**
       * @brief Closes the innermost open JSON container if its type matches expectArray.
       *        Ignored if the writer is already closed, no container is open (depth == 0), or the type mismatches.
       * @param expectArray true to close a JSON array (']'), false to close a JSON object ('}').
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& closeContainer(bool expectArray) {
         if (isClosed || inString || depth == 0 || currentIsArray() != expectArray) {
            return *this;
         }
         depth--;
         writeNewLineAndIndent(depth);
         out.print(expectArray ? ']' : '}');
         firstField = false;
         return *this;
      }

      /**
       * @brief Prints a newline and indentation spaces for the given nesting level.
       * @param level Target indentation depth level (ignored if indentSpaces is 0).
       */
      void writeNewLineAndIndent(uint8_t level) {
         if (indentSpaces == 0) return;
         out.print('\n');
         uint16_t totalSpaces = static_cast<uint16_t>(level) * indentSpaces;
         for (uint16_t i = 0; i < totalSpaces; i++) {
            out.print(' ');
         }
      }

      /**
       * @brief Writes a comma separator if needed, updates field state, and indents for the next item.
       */
      void writeComma() {
         if (!firstField) out.print(',');
         firstField = false;
         writeNewLineAndIndent(depth);
      }

      /**
       * @brief Writes a single byte escaped according to RFC 8259 JSON string rules.
       * @param c Character byte to emit.
       */
      void printEscapedChar(char c) {
         switch (c) {
            case '"':  out.print(F("\\\"")); break;
            case '\\': out.print(F("\\\\")); break;
            case '\b': out.print(F("\\b"));  break;
            case '\f': out.print(F("\\f"));  break;
            case '\n': out.print(F("\\n"));  break;
            case '\r': out.print(F("\\r"));  break;
            case '\t': out.print(F("\\t"));  break;
            default: {
               const uint8_t u = static_cast<uint8_t>(c);
               if (u < 0x20) {
                  static const char HEX_DIGITS[] = "0123456789abcdef";
                  out.print(F("\\u00"));
                  out.print(HEX_DIGITS[(u >> 4) & 0x0F]);
                  out.print(HEX_DIGITS[u & 0x0F]);
               } else {
                  out.print(c);
               }
               break;
            }
         }
      }

      /** @brief Writes a null-terminated RAM C-string with JSON escaping. */
      void printEscaped(const char* str) {
         if (str == nullptr) return;
         while (*str != '\0') {
            printEscapedChar(*str++);
         }
      }

      /** @brief Writes a null-terminated Flash string with JSON escaping. */
      void printEscaped(const __FlashStringHelper* str) {
         if (str == nullptr) return;
         const char* p = reinterpret_cast<const char*>(str);
         while (true) {
            const char c = static_cast<char>(pgm_read_byte(p++));
            if (c == '\0') break;
            printEscapedChar(c);
         }
      }

      /**
       * @brief Writes a formatted JSON object key followed by a colon separator.
       *        Skipped when the writer is closed, unstarted, or inside an array.
       * @param key Wrapper containing the key string pointer (RAM or Flash).
       */
      void writeKey(JsonKey key) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return; // Skip key output when closed, unstarted, or inside an array
         writeComma();
         out.print('"');
         if (key.ptr != nullptr) {
            if (key.isFlash) {
               printEscaped(static_cast<const __FlashStringHelper*>(key.ptr));
            } else {
               printEscaped(static_cast<const char*>(key.ptr));
            }
         }
         out.print(indentSpaces > 0 ? F("\": ") : F("\":"));
      }

      /**
       * @brief Writes a key-value pair without enclosing quotes (e.g., numbers, booleans, null).
       *        Skipped when the writer is closed, unstarted, or inside an array.
       * @tparam T Value type supported by the Print interface.
       * @param key Wrapper containing the key string.
       * @param val Value to print directly.
       */
      template <typename T>
      void writeRaw(JsonKey key, const T& val) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return; // Skip keyed write when closed, unstarted, or inside an array
         writeKey(key);
         out.print(val);
      }

      /**
       * @brief Writes a key-value pair with the value enclosed in double quotes and RFC 8259 escaping.
       *        Skipped when the writer is closed, unstarted, or inside an array.
       * @tparam T String pointer type supported by printEscaped (const char* or const __FlashStringHelper*).
       * @param key Wrapper containing the key string.
       * @param val String pointer to escape and print inside quotes.
       */
      template <typename T>
      void writeQuoted(JsonKey key, const T& val) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return; // Skip keyed string when closed, unstarted, or inside an array
         writeKey(key);
         out.print('"');
         printEscaped(val);
         out.print('"');
      }

      /**
       * @brief Checks whether a float cannot be emitted as a valid RFC 8259 JSON number.
       *        On Arduino AVR, Print::print emits "ovf" outside [-4294967040.0, 4294967040.0].
       */
      static bool isInvalidJsonFloat(float val) {
         if (isnan(val) || isinf(val)) return true;
         #if defined(ARDUINO_ARCH_AVR)
            return val > 4294967040.0f || val < -4294967040.0f;
         #else
            return false;
         #endif
      }

      /**
       * @brief Checks whether a double cannot be emitted as a valid RFC 8259 JSON number.
       *        On Arduino AVR, Print::print emits "ovf" outside [-4294967040.0, 4294967040.0].
       */
      static bool isInvalidJsonFloat(double val) {
         if (isnan(val) || isinf(val)) return true;
         #if defined(ARDUINO_ARCH_AVR)
            return val > 4294967040.0 || val < -4294967040.0;
         #else
            return false;
         #endif
      }

      /**
       * @brief Prints an unsigned fixed-point scaled integer as a decimal number.
       * @param scaledVal Scaled unsigned integer value.
       * @param scale Power-of-10 scaling factor (e.g., 10, 100, 1000).
       */
      void printFixed(uint32_t scaledVal, uint16_t scale) {
         if (scale <= 1) {
            out.print(scaledVal);
            return;
         }
         out.print(scaledVal / scale);
         out.print('.');

         uint32_t frac = scaledVal % scale;
         for (uint16_t div = scale / 10; div > 1 && frac < div; div /= 10) {
            out.print('0');
         }
         out.print(frac);
      }

   public:
      /** @brief Specifies the initial root JSON container opened by the constructor. */
      enum class RootType : uint8_t {
         Object,  // Opens the root JSON object ('{') automatically (default).
         Array,   // Opens the root JSON array ('[') automatically.
         None     // Leaves the writer unstarted until beginObject() or beginArray() is called.
      };

      /**
       * @brief Initializes the JSON writer and optionally opens the root container.
       * @param output Target Print stream (e.g., Serial, File, WiFiClient).
       * @param indent Number of spaces per indentation level (0 = compact single-line output).
       * @param root Initial root container to open (defaults to JsonRoot::Object).
       */
      explicit JsonWriter(Print& output, uint8_t indent = 0, RootType root = RootType::Object)
         : out(output), indentSpaces(indent) {
         if (root == RootType::Object) {
            beginObject();
         } else if (root == RootType::Array) {
            beginArray();
         }
      }

      /**
       * @brief Closes any open nested containers and the root JSON object ('}')
       *        upon destruction if not already closed.
       */
      ~JsonWriter() {
         close();
      }

      /** @brief Copy construction is disabled because JsonWriter owns an active output stream session. */
      JsonWriter(const JsonWriter&) = delete;

      /** @brief Copy assignment is disabled because JsonWriter holds a Print reference and stream state. */
      JsonWriter& operator=(const JsonWriter&) = delete;

      /** @brief Move construction is disabled so a moved-from instance cannot close the JSON stream early. */
      JsonWriter(JsonWriter&&) = delete;

      /** @brief Move assignment is disabled so a moved-from instance cannot close the JSON stream early. */
      JsonWriter& operator=(JsonWriter&&) = delete;

      /**
       * @brief Closes any open nested containers and the root JSON object ('}').
       *        Appends a trailing newline ('\n') only when indentation is enabled (indentSpaces > 0).
       *        Safe to call multiple times; subsequent calls are ignored.
       */
      void close() {
         close(indentSpaces > 0);
      }

      /**
       * @brief Closes any open streamed string and JSON containers (including the root object '}' or array ']').
       *        Safe to call multiple times; subsequent calls are ignored.
       * @param trailingNewline If true, appends a newline ('\n') after closing a non-empty root.
       */
      void close(bool trailingNewline) {
         if (isClosed) return;
         unwindTo(0);
         if (trailingNewline && hasRoot) {
            out.print('\n');
         }
         isClosed = true;
      }

      /** @brief Rejects non-bool arguments (e.g., 0, 1, nullptr, pointers) instead of converting them to bool. */
      template <typename T>
      void close(T) = delete;

      /**
       * @brief Casts a PROGMEM string pointer to __FlashStringHelper* for Flash-aware printing.
       * @param progmemStr Pointer to a string stored in Flash (PROGMEM).
       * @return Flash string helper pointer compatible with Print methods.
       */
      static inline const __FlashStringHelper* fromFlash(const char* progmemStr) {
         return reinterpret_cast<const __FlashStringHelper*>(progmemStr);
      }

      /**
       * @brief Begins a nested JSON object with the specified key.
       *        Ignored when the writer is closed, before root is opened, inside an array, or at MAX_DEPTH.
       * @param key Object key name (RAM or Flash string).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginObject(JsonKey key) {
         if (isClosed || inString || depth == 0 || currentIsArray() || depth >= MAX_DEPTH) return *this; // Ignore keyed object when closed, unstarted, inside an array, or at max depth
         writeKey(key);
         out.print('{');
         pushContainer(false);
         firstField = true;
         return *this;
      }

      /**
       * @brief Begins the root JSON object (when depth == 0 and no root was opened yet)
       *        or an unnamed nested JSON object inside an array.
       *        Ignored when closed, if root already ended, inside another JSON object, or at MAX_DEPTH.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginObject() {
         if (isClosed || inString || depth >= MAX_DEPTH) return *this; // Ignore when closed or at max depth
         if (depth == 0) {
            if (hasRoot) return *this; // Ignore second root value after the first root closed
            hasRoot = true;
         } else {
            if (!currentIsArray()) return *this; // Unnamed object inside another object is invalid JSON
            writeComma();
         }
         out.print('{');
         pushContainer(false);
         firstField = true;
         return *this;
      }

      /**
       * @brief Closes the current nested JSON object ('}') opened by beginObject().
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& endObject() {
         return closeContainer(false);
      }

      /**
       * @brief Begins a nested JSON array with the specified key ('[').
       *        Ignored when the writer is closed, before root is opened, inside an array, or at MAX_DEPTH.
       * @param key Array key name (RAM or Flash string).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginArray(JsonKey key) {
         if (isClosed || inString || depth == 0 || currentIsArray() || depth >= MAX_DEPTH) return *this; // Ignore keyed array when closed, unstarted, inside an array, or at max depth
         writeKey(key);
         out.print('[');
         pushContainer(true);
         firstField = true;
         return *this;
      }

      /**
       * @brief Begins the root JSON array (when depth == 0 and no root was opened yet)
       *        or an unnamed nested JSON array inside another array.
       *        Ignored when closed, if root already ended, inside a JSON object, or at MAX_DEPTH.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginArray() {
         if (isClosed || inString || depth >= MAX_DEPTH) return *this; // Ignore when closed or at max depth
         if (depth == 0) {
            if (hasRoot) return *this; // Ignore second root value after the first root closed
            hasRoot = true;
         } else {
            if (!currentIsArray()) return *this; // Unnamed array directly inside an object is invalid JSON
            writeComma();
         }
         out.print('[');
         pushContainer(true);
         firstField = true;
         return *this;
      }

      /**
       * @brief Closes the current nested JSON array (']') opened by beginArray().
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& endArray() {
         return closeContainer(true);
      }

      /**
       * @brief Appends a numeric or raw value to the current JSON array.
       * @tparam T Value type supported by the Print interface.
       * @param val Value to append without quotes.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      template <typename T>
      JsonWriter& item(const T& val) {
         if (isClosed || inString || !currentIsArray()) return *this; // Skip array item when closed or outside an array
         writeComma();
         out.print(val);
         return *this;
      }

      /**
       * @brief Appends a boolean value ('true' or 'false') to the current JSON array.
       * @param val Boolean value to append.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(bool val) {
         if (isClosed || inString || !currentIsArray()) return *this; // Skip array item when closed or outside an array
         writeComma();
         out.print(val ? F("true") : F("false"));
         return *this;
      }

      /**
       * @brief Appends a string element to the current JSON array, or null if val is nullptr.
       *        Ignored when the writer is closed or outside an array.
       * @param val Null-terminated C-string (if nullptr, emits JSON null).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(const char* val) {
         if (isClosed || inString || !currentIsArray()) return *this; // Ignore array item when closed or outside an array
         writeComma();
         if (val == nullptr) {
            out.print(F("null"));
         } else {
            out.print('"');
            printEscaped(val);
            out.print('"');
         }
         return *this;
      }

      /**
       * @brief Appends a mutable C-string element to the current JSON array, or null if val is nullptr.
       *        Forwards to item(const char*) to avoid matching the generic item template.
       * @param val Null-terminated mutable C-string (if nullptr, emits JSON null).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(char* val) {
         return item(static_cast<const char*>(val));
      }

      /**
       * @brief Appends a Flash string value enclosed in double quotes to the current JSON array.
       * @param val String stored in Flash memory (F() macro).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(const __FlashStringHelper* val) {
         if (isClosed || inString || !currentIsArray()) return *this; // Ignore array item when closed or outside an array
         writeComma();
         if (val == nullptr) {
            out.print(F("null"));
         } else {
            out.print('"');
            printEscaped(val);
            out.print('"');
         }
         return *this;
      }

      /**
       * @brief Appends a floating-point value with fixed decimal places to the current JSON array.
       *        Emits JSON null if val is NaN or infinite.
       * @param val Floating-point value to append.
       * @param decimals Number of decimal places (defaults to 2).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(float val, uint8_t decimals = 2) {
         if (isClosed || inString || !currentIsArray()) return *this; // Skip array item when closed or outside an array
         writeComma();
         if (isInvalidJsonFloat(val)) {
            out.print(F("null"));
         } else {
            out.print(val, decimals);
         }
         return *this;
      }

      /**
       * @brief Appends a double-precision floating-point value with fixed decimal places to the current JSON array.
       *        Emits JSON null if val is NaN or infinite.
       * @param val Double-precision value to append.
       * @param decimals Number of decimal places (defaults to 2).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(double val, uint8_t decimals = 2) {
         if (isClosed || inString || !currentIsArray()) return *this; // Skip array item when closed or outside an array
         writeComma();
         if (isInvalidJsonFloat(val)) {
            out.print(F("null"));
         } else {
            out.print(val, decimals);
         }
         return *this;
      }

      /**
       * @brief Appends a fixed-point scaled integer element to the current JSON array without floating-point math.
       * @details Example: itemFixed(27050, 1000) appends 27.050 to the array.
       * @param scaledVal Scaled unsigned integer value.
       * @param scale Power-of-10 scaling factor (e.g., 10, 100, 1000).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& itemFixed(uint32_t scaledVal, uint16_t scale) {
         if (isClosed || inString || !currentIsArray()) return *this;
         writeComma();
         printFixed(scaledVal, scale);
         return *this;
      }

      /**
       * @brief Appends a null value ('null') to the current JSON array.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& itemNull() {
         if (isClosed || inString || !currentIsArray()) return *this; // Ignore array item when closed or outside an array
         writeComma();
         out.print(F("null"));
         return *this;
      }

      /**
       * @brief Appends a null value ('null') to the current JSON array when passed nullptr.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& item(decltype(nullptr)) {
         return itemNull();
      }

      /**
       * @brief Starts a streamed string field ('"key":"').
       *        Use print() / write() to append escaped chunks, then call endString().
       * @param key Field key name (RAM or Flash string).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginString(JsonKey key) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return *this;
         writeKey(key);
         out.print('"');
         inString = true;
         return *this;
      }

      /**
       * @brief Starts a streamed string element ('"') inside a JSON array.
       *        Use print() / write() to append escaped chunks, then call endString().
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& beginString() {
         if (isClosed || inString || !currentIsArray()) return *this;
         writeComma();
         out.print('"');
         inString = true;
         return *this;
      }

      /**
       * @brief Appends an escaped string chunk while inside beginString() / endString().
       * @param str Null-terminated RAM string chunk (ignored if nullptr or not inString).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& print(const char* str) {
         if (!isClosed && inString && str != nullptr) {
            printEscaped(str);
         }
         return *this;
      }

      /**
       * @brief Appends an escaped Flash string chunk while inside beginString() / endString().
       * @param str Flash string chunk (ignored if nullptr or not inString).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& print(const __FlashStringHelper* str) {
         if (!isClosed && inString && str != nullptr) {
            printEscaped(str);
         }
         return *this;
      }

      /**
       * @brief Appends a single escaped character while inside beginString() / endString().
       * @param c Character to escape and append.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& write(char c) {
         if (!isClosed && inString) {
            printEscapedChar(static_cast<uint8_t>(c));
         }
         return *this;
      }

      /**
       * @brief Appends a buffer of bytes (escaped) while inside beginString() / endString().
       * @param buffer Pointer to character buffer.
       * @param size Number of bytes to append.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& write(const uint8_t* buffer, size_t size) {
         if (!isClosed && inString && buffer != nullptr) {
            for (size_t i = 0; i < size; ++i) {
               printEscapedChar(buffer[i]);
            }
         }
         return *this;
      }

      /**
       * @brief Appends a numeric or Printable value inside an active beginString() / endString().
       * @tparam T Value type supported by Print::print (e.g., int, float, IPAddress).
       * @param val Value to format inside the string.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      template <typename T>
      JsonWriter& print(const T& val) {
         if (!isClosed && inString) {
            out.print(val);
         }
         return *this;
      }

      /**
       * @brief Appends a byte formatted as two hexadecimal characters (e.g., 0x0A -> "0A" or "0a")
       *        while inside an active beginString() / endString().
       * @param val Byte value to format in hexadecimal.
       * @param uppercase If true (default), uses 'A'-'F'; otherwise uses 'a'-'f'.
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& printHex(uint8_t val, bool uppercase = true) {
         if (!isClosed && inString) {
            const char base = uppercase ? 'A' : 'a';
            const uint8_t hi = val >> 4;
            const uint8_t lo = val & 0x0F;
            out.print(static_cast<char>(hi < 10 ? ('0' + hi) : (base + hi - 10)));
            out.print(static_cast<char>(lo < 10 ? ('0' + lo) : (base + lo - 10)));
         }
         return *this;
      }

      /**
       * @brief Closes the active streamed string with a double quote ('"').
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& endString() {
         if (isClosed || !inString) return *this;
         out.print('"');
         inString = false;
         return *this;
      }

      /** @brief Writes an integer key-value field. */
      JsonWriter& field(JsonKey key, int val)                        { writeRaw(key, val); return *this; }

      /** @brief Writes an unsigned integer key-value field. */
      JsonWriter& field(JsonKey key, unsigned int val)               { writeRaw(key, val); return *this; }

      /** @brief Writes a long integer key-value field. */
      JsonWriter& field(JsonKey key, long val)                       { writeRaw(key, val); return *this; }

      /** @brief Writes an unsigned long integer key-value field. */
      JsonWriter& field(JsonKey key, unsigned long val)              { writeRaw(key, val); return *this; }

      /** @brief Writes a boolean key-value field ('true' or 'false'). */
      JsonWriter& field(JsonKey key, bool val)                       { writeRaw(key, val ? F("true") : F("false")); return *this; }

      /**
       * @brief Writes a string key-value field ('"key":"val"'), or null if val is nullptr.
       * @param key Field key name (RAM or Flash string).
       * @param val Null-terminated C-string (if nullptr, emits JSON null).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& field(JsonKey key, const char* val) {
         if (val == nullptr) {
            writeRaw(key, F("null"));
         } else {
            writeQuoted(key, val);
         }
         return *this;
      }

      /**
       * @brief Writes a Flash string key-value field ('"key":"val"'), or null if val is nullptr.
       * @param key Field key name (RAM or Flash string).
       * @param val Flash string pointer (if nullptr, emits JSON null).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& field(JsonKey key, const __FlashStringHelper* val) {
         if (val == nullptr) {
            writeRaw(key, F("null"));
         } else {
            writeQuoted(key, val);
         }
         return *this;
      }

      /**
       * @brief Writes a null key-value field ('"key":null').
       * @param key Field key name (RAM or Flash string).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& fieldNull(JsonKey key) {
         writeRaw(key, F("null"));
         return *this;
      }

      /**
       * @brief Writes a null key-value field ('"key":null') when passed nullptr.
       * @param key Field key name (RAM or Flash string).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& field(JsonKey key, decltype(nullptr)) {
         return fieldNull(key);
      }

      /**
       * @brief Writes a floating-point key-value field with fixed decimal places.
       *        Emits JSON null if val is NaN, infinite, or overflows AVR Print limits.
       * @param key Field key name (RAM or Flash string).
       * @param val Floating-point value to print.
       * @param decimals Number of decimal places (defaults to 2).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& field(JsonKey key, float val, uint8_t decimals = 2) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return *this;
         writeKey(key);
         if (isInvalidJsonFloat(val)) {
            out.print(F("null"));
         } else {
            out.print(val, decimals);
         }
         return *this;
      }

      /**
       * @brief Writes a double-precision floating-point key-value field with fixed decimal places.
       *        Emits JSON null if val is NaN, infinite, or overflows AVR Print limits.
       * @param key Field key name (RAM or Flash string).
       * @param val Double-precision value to print.
       * @param decimals Number of decimal places (defaults to 2).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& field(JsonKey key, double val, uint8_t decimals = 2) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return *this;
         writeKey(key);
         if (isInvalidJsonFloat(val)) {
            out.print(F("null"));
         } else {
            out.print(val, decimals);
         }
         return *this;
      }

      /**
       * @brief Writes a fixed-point scaled integer field as a decimal number without floating-point math.
       * @details Example: fieldFixed(F("total_liters"), 27050, 1000) outputs "total_liters":27.050.
       * @param key Field key name (RAM or Flash string).
       * @param scaledVal Scaled unsigned integer value.
       * @param scale Power-of-10 scaling factor (e.g., 10, 100, 1000).
       * @return Reference to this JsonWriter instance for method chaining.
       */
      JsonWriter& fieldFixed(JsonKey key, uint32_t scaledVal, uint16_t scale) {
         if (isClosed || inString || depth == 0 || currentIsArray()) return *this;
         writeKey(key);
         printFixed(scaledVal, scale);
         return *this;
      }
};

/**
 * @brief Shorthand helper to cast a PROGMEM string pointer to __FlashStringHelper*.
 * @param progmemStr Pointer to a string stored in Flash (PROGMEM).
 * @return Flash string helper pointer compatible with Print methods.
 */
inline const __FlashStringHelper* flashKey(const char* progmemStr) {
   return JsonWriter::fromFlash(progmemStr);
}

/** @brief Shorthand alias for JsonWriter::RootType. */
using RootType = JsonWriter::RootType;

#endif // JSON_WRITER_H_INCLUDED

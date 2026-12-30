# JsonWriter

An Ultra-lightweight, zero-allocation, RFC 8259-compliant JSON streaming serializer for Arduino, AVR, ESP8266, ESP32, RP2040, STM32, and portable C++.

JsonWriter streams compact or pretty-printed JSON directly to any Print-compatible output (`Serial`, `File`, `WiFiClient`, or custom C++ streams) without building an in-memory DOM or allocating heap memory.
Supports PROGMEM/Flash strings, chunked string streaming, and float-free fixed-point decimals.

---

## Why JsonWriter?

On memory-constrained microcontrollers like the Arduino Uno/Nano (2 KB SRAM), building a JSON document in memory with a DOM parser or concatenating `String` objects fragments the heap and risks stack/heap collisions.

`JsonWriter` emits bytes straight to the output stream as you call methods:
- **Zero heap allocations:** Uses only a few bytes of stack state (`~12–16 bytes` per instance).
- **No payload size limit:** Stream multi-kilobyte JSON payloads to SD cards or HTTP clients using almost no RAM.
- **Pay-for-what-you-use:** Header-only design allows the compiler and linker (`--gc-sections`) to discard any unused helper methods, saving Flash memory.

---

## Features

- **Zero Dynamic Memory:** No `new`, `malloc`, or `Arduino String` allocations.
- **RFC 8259 Escaping:** Automatically escapes quotes (`\"`), backslashes (`\\`), control characters (`\b`, `\f`, `\n`, `\r`, `\t`), and `\u00XX` sequences in keys, strings, and streamed chunks.
- **Full Flash (`PROGMEM`) Support:** Accepts both RAM (`const char*`) and Flash (`F("...")` / `const __FlashStringHelper*`) keys and values.
- **Fluent Chaining API:** Clean, readable method chaining (`writer.field(...).beginArray(...).item(...).endArray()`).
- **RAII Auto-Closing:** Destructor automatically closes open strings, nested containers, and the root container—even on early returns.
- **Chunked String Streaming:** Build large strings piecewise (e.g., MAC addresses, UUIDs, sensor logs, hex dumps) directly into a JSON field or array item without an intermediate `char[]` buffer.
- **Float-Free Fixed-Point Output:** Format scaled integers as decimals (`27050` with scale `1000` $\rightarrow$ `27.050`) without pulling in `dtostrf` or floating-point math.
- **Compact or Pretty-Printed:** Configure 0 spaces (compact single-line) or custom indentation width at construction time.

---

## Installation

### Arduino IDE
1. Download the latest release `.zip` from the [Releases](https://github.com/latchdevel/JsonWriter/releases) page.
2. Open the Arduino IDE and go to **Sketch $\rightarrow$ Include Library $\rightarrow$ Add .ZIP Library...**
3. Select the downloaded `.zip` file.

### Manual / Header-Only
Copy `JsonWriter.h` directly into your project's `src/` or `include/` folder and `#include "JsonWriter.h"`.

---

## Quick Start

```cpp
#include <Arduino.h>
#include <JsonWriter.h>

void setup() {
  Serial.begin(115200);

  // Opens root '{' automatically in compact mode (indent = 0)
  JsonWriter json(Serial);

  json.field(F("device"), F("sensor-01"))
      .field(F("uptime_ms"), millis())
      .field(F("temp_c"), 23.456f, 2)
      .field(F("active"), true)
      .beginArray(F("readings"))
        .item(101)
        .item(104)
        .item(99)
      .endArray();

  json.close(); // Emits closing '}'
}

void loop() {}
```

**Output:**
```json
{"device":"sensor-01","uptime_ms":12,"temp_c":23.46,"active":true,"readings":[101,104,99]}
```

---

## Usage Examples

### Pretty-Printed Output

Pass an indentation width (in spaces) as the second constructor argument. When indentation is enabled (`indent > 0`), `close()` automatically appends a trailing newline (`\n`).

```cpp
JsonWriter json(Serial, 2); // 2 spaces per nesting level

json.field(F("status"), F("ok"))
    .beginObject(F("network"))
      .field(F("ip"), F("192.168.1.42"))
      .field(F("rssi"), -61)
    .endObject();

json.close();
```

**Output:**
```json
{
  "status": "ok",
  "network": {
    "ip": "192.168.1.42",
    "rssi": -61
  }
}
```

### Root Arrays & Unstarted Streams

By default, `JsonWriter` opens a root object (`RootType::Object`). You can also start with a root array or defer opening the root container:

```cpp
// Root Array: [...]
{
  JsonWriter arr(Serial, 0, RootType::Array);
  arr.item(F("alpha")).item(F("beta")).item(42);
} // Destructor closes ']' automatically

// Unstarted Stream (choose root dynamically)
{
  JsonWriter dynamicJson(Serial, 0, RootType::None);
  if (sendAsList) {
    dynamicJson.beginArray().item(1).item(2);
  } else {
    dynamicJson.beginObject().field(F("value"), 1);
  }
} // Destructor closes the active root container
```

### Flash Strings (`F()` and `PROGMEM`)

Avoid wasting SRAM on static JSON keys and string values using Arduino's `F()` macro or `PROGMEM` lookup tables with `flashKey()`:

```cpp
const char KEY_FIRMWARE[] PROGMEM = "firmware_version";

void printInfo(Print& out) {
  JsonWriter json(out);
  json.field(flashKey(KEY_FIRMWARE), F("1.4.2"))
      .field(F("board"), F("AVR_UNO"));
}
```

### Streaming Strings (`beginString` / `endString`)

Build complex string fields or array elements without allocating a temporary buffer. Everything written between `beginString()` and `endString()` is escaped on the fly:

```cpp
uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x0A};

JsonWriter json(Serial);
json.beginString(F("mac"));
for (uint8_t i = 0; i < 6; i++) {
  if (i > 0) json.write(':');
  json.printHex(mac[i]); // Emits "DE", "AD", ...
}
json.endString();

// Also works for unnamed string items inside arrays:
json.beginArray(F("paths"))
      .beginString().print(F("C:\\Logs\\")).print(2026).print(F(".txt")).endString()
    .endArray();

json.close();
```

**Output:**
```json
{"mac":"DE:AD:BE:EF:01:0A","paths":["C:\\Logs\\2026.txt"]}
```

### Fixed-Point Numbers Without Floats

On 8-bit microcontrollers, floating-point math adds ~1.5–2 KB of Flash overhead. Use `fieldFixed()` and `itemFixed()` to emit decimal numbers directly from scaled unsigned integers:

```cpp
uint32_t totalMilliliters = 27050; // 27.050 liters
uint32_t voltageMillivolts = 3300; // 3.300 V

JsonWriter json(Serial);
json.fieldFixed(F("total_liters"), totalMilliliters, 1000)
    .beginArray(F("voltages"))
      .itemFixed(voltageMillivolts, 1000)
      .itemFixed(500, 100) // 5.00
    .endArray();
json.close();
```

**Output:**
```json
{"total_liters":27.050,"voltages":[3.300,5.00]}
```

### Extending via Inheritance

`JsonWriter` exposes `protected` state and helpers (`isClosed`, `getIndentSpaces()`, `getDepth()`, `unwindTo()`) so you can build domain-specific writers or custom envelope protocols:

```cpp
class TelemetryWriter : public JsonWriter {
public:
  explicit TelemetryWriter(Print& out) : JsonWriter(out, 0, RootType::Object) {
    field(F("schema"), 1);
    beginObject(F("data")); // Leaves writer positioned inside "data": { ... }
  }

  void finish(uint16_t crc) {
    unwindTo(1);          // Safely closes any open strings/arrays/objects back to root
    field(F("crc"), crc); // Appends top-level metadata field
    close();              // Closes root '}'
  }
};
```

---

## API Reference

### Constructor & Lifecycle

| Signature | Description |
| :--- | :--- |
| `JsonWriter(Print& output, uint8_t indent = 0, RootType root = RootType::Object)` | Initializes the writer on `output` with optional `indent` spaces and initial `RootType` (`Object`, `Array`, or `None`). |
| `~JsonWriter()` | Automatically closes any open string, nested containers, and the root container if not already closed. |
| `void close()` | Closes all open containers and emits a trailing `\n` only if `indent > 0`. Idempotent (safe to call multiple times). |
| `void close(bool trailingNewline)` | Closes all open containers and explicitly controls whether a trailing `\n` is appended. |

> **Note:** Copy and move constructors/assignments are deleted (`= delete`) because `JsonWriter` owns an active output stream session. Pass `JsonWriter&` by reference to helper functions.

---

### Containers (Objects & Arrays)

All container and value methods return `JsonWriter&` for method chaining.

| Method | Description |
| :--- | :--- |
| `beginObject(JsonKey key)` | Opens a named nested object (`"key":{`) inside the current JSON object. |
| `beginObject()` | Opens the root object (when `RootType::None` and unstarted) or an anonymous object (`{`) inside an array. |
| `endObject()` | Closes the current JSON object (`}`). |
| `beginArray(JsonKey key)` | Opens a named nested array (`"key":[`) inside the current JSON object. |
| `beginArray()` | Opens the root array (when `RootType::None` and unstarted) or an anonymous array (`[`) inside an array. |
| `endArray()` | Closes the current JSON array (`]`). |

---

### Object Fields (`field` / `fieldNull` / `fieldFixed`)

`JsonKey` accepts both `const char*` (RAM) and `const __FlashStringHelper*` (Flash `F()`).

| Method | Output Example | Notes |
| :--- | :--- | :--- |
| `field(key, int / unsigned int / long / unsigned long)` | `"count":42` | Emits unquoted integer value. |
| `field(key, bool)` | `"ok":true` | Emits `true` or `false`. |
| `field(key, const char* val)` | `"msg":"hi"` | Escapes characters; emits `null` if `val == nullptr`. |
| `field(key, const __FlashStringHelper* val)` | `"msg":"hi"` | Reads from Flash and escapes; emits `null` if `val == nullptr`. |
| `field(key, float / double, uint8_t decimals = 2)` | `"temp":21.50` | Emits `null` if `NaN`, `Inf`, or outside AVR `Print` limits. |
| `fieldFixed(key, uint32_t scaledVal, uint16_t scale)` | `"val":27.050` | Integer-only decimal formatting (`scale` = `10`, `100`, `1000`, etc.). |
| `fieldNull(key)` / `field(key, nullptr)` | `"err":null` | Emits explicit JSON `null`. |

---

### Array Elements (`item` / `itemNull` / `itemFixed`)

| Method | Output Example | Notes |
| :--- | :--- | :--- |
| `item(const T& val)` | `42` | Emits any numeric or `Print`-supported type unquoted. |
| `item(bool val)` | `false` | Emits `true` or `false`. |
| `item(const char* / char* val)` | `"abc"` | Escapes characters; emits `null` if `val == nullptr`. |
| `item(const __FlashStringHelper* val)` | `"abc"` | Reads from Flash and escapes; emits `null` if `val == nullptr`. |
| `item(float / double, uint8_t decimals = 2)` | `3.14` | Emits `null` if `NaN` or `Inf`. |
| `itemFixed(uint32_t scaledVal, uint16_t scale)` | `27.050` | Integer-only decimal formatting without floats. |
| `itemNull()` / `item(nullptr)` | `null` | Emits explicit JSON `null`. |

---

### String Streaming (`beginString` / `print` / `write` / `printHex` / `endString`)

| Method | Description |
| :--- | :--- |
| `beginString(JsonKey key)` | Opens a streamed string field (`"key":"`) inside an object. |
| `beginString()` | Opens a streamed string element (`"`) inside an array. |
| `print(const char* str)` | Appends an escaped RAM string chunk. |
| `print(const __FlashStringHelper* str)` | Appends an escaped Flash string chunk. |
| `print(const T& val)` | Formats any `Print`-compatible value (`int`, `float`, `IPAddress`, `Printable`) inside the string. |
| `write(char c)` | Escapes and appends a single character. |
| `write(const uint8_t* buffer, size_t size)` | Escapes and appends `size` bytes from `buffer`. |
| `printHex(uint8_t val, bool uppercase = true)` | Formats a byte as two hex digits (`0x0A` → `"0A"` or `"0a"`). |
| `endString()` | Emits the closing double quote (`"`). |

---

### Flash Helpers & Protected Hooks

| Symbol | Scope | Description |
| :--- | :--- | :--- |
| `JsonWriter::fromFlash(const char* progmemStr)` | `public static` | Casts a `PROGMEM` pointer to `const __FlashStringHelper*`. |
| `flashKey(const char* progmemStr)` | `namespace / global` | Shorthand helper calling `JsonWriter::fromFlash(progmemStr)`. |
| `RootType` | `namespace / global` | Type alias for `JsonWriter::RootType` (`Object`, `Array`, `None`). |
| `isClosed` | `protected` | `true` once `close()` has finalized the root container. |
| `getIndentSpaces()` | `protected` | Returns the configured indentation width (`0` = compact). |
| `getDepth()` | `protected` | Returns current container depth (`0` = unstarted/closed, `1` = root). |
| `unwindTo(uint8_t targetDepth)` | `protected` | Closes any active streamed string and containers down to `targetDepth`. |

---

## Safety & Edge Cases

- **Invalid JSON Float Protection:** Standard JSON (RFC 8259) does not allow `NaN` or `Infinity`. `JsonWriter` detects non-finite `float`/`double` values (as well as AVR `Print::print(float)` overflow values `> 4294967040.0`) and safely emits `null` instead of producing invalid JSON.
- **Null Pointer Safety:** Passing `nullptr` to `field()` or `item()` emits `null` instead of dereferencing a null pointer.
- **Misuse Guards:** Calling `field()` inside an array, calling `item()` inside an object, nesting beyond maximum depth, or calling methods after `close()` are safely ignored without corrupting the output stream.
- **Accidental Overload Protection:** `close(T) = delete` prevents accidental implicit conversions such as `close(0)` or `close(nullptr)` from calling `close(bool)`.

---

## License

Copyright (c) 2026 Jorge Rivera.

This project is subject to the terms of the Mozilla Public License 2.0 (MPL-2.0) — see the [LICENSE](LICENSE) file for details.


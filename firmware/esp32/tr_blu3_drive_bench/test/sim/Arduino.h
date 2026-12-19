// Minimal fake Arduino API so the bench sketch can be compiled and run on a PC.
// Only what tr_blu3_drive_bench.ino uses. Pin levels and serial input are controlled by the test.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <string>
#include <map>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define ESP_ARDUINO_VERSION_MAJOR 3

struct FakeWorld {
  uint32_t ms = 0;
  std::map<int, int> level;      // digital levels (inputs set by the test, outputs set by the sketch)
  std::map<int, uint32_t> duty;  // ledc duty per pin
  std::string serialIn;
  size_t serialPos = 0;
};
inline FakeWorld& world() { static FakeWorld w; return w; }

inline void pinMode(int, int) {}
inline void digitalWrite(int pin, int v) { world().level[pin] = v; }
inline int digitalRead(int pin) { auto it = world().level.find(pin); return it == world().level.end() ? 1 : it->second; }
inline uint32_t millis() { return world().ms; }
inline void delay(uint32_t) {}
inline bool ledcAttach(int, uint32_t, uint8_t) { return true; }
inline void ledcWrite(int pin, uint32_t d) { world().duty[pin] = d; }

struct FakeSerial {
  void begin(unsigned long) {}
  int available() { return (int)(world().serialIn.size() - world().serialPos); }
  int read() { return available() ? world().serialIn[world().serialPos++] : -1; }
  void println() { ::printf("\n"); }
  void println(const char* s) { ::printf("[%6u] %s\n", (unsigned)world().ms, s); }
  int printf(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    ::printf("[%6u] ", (unsigned)world().ms);
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
  }
};
static FakeSerial Serial;

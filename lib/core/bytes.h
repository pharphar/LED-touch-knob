#pragma once
#include <cstddef>
#include <cstdint>

namespace mtg {

// Little-endian cursors for the saved records. The caller checks the buffer length.
struct Writer {
  uint8_t* b;
  size_t n = 0;
  void u8(uint8_t v) { b[n++] = v; }
  void u16(uint16_t v) { u8(static_cast<uint8_t>(v)); u8(static_cast<uint8_t>(v >> 8)); }
  void u32(uint32_t v) { u16(static_cast<uint16_t>(v)); u16(static_cast<uint16_t>(v >> 16)); }
};

struct Reader {
  const uint8_t* b;
  size_t n = 0;
  uint8_t u8() { return b[n++]; }
  uint16_t u16() { uint16_t lo = u8(); return static_cast<uint16_t>(lo | (u8() << 8)); }
  uint32_t u32() { uint32_t lo = u16(); return lo | (static_cast<uint32_t>(u16()) << 16); }
};

}  // namespace mtg

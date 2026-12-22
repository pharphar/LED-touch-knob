#include "pomo_persist.h"

#include "bytes.h"

namespace mtg {

namespace {

constexpr uint16_t kPomoVersion = 1;

bool validMinutes(uint8_t m) { return m >= kPomoMinMinutes && m <= kPomoMaxMinutes; }

}  // namespace

size_t encodePomo(const PomoSaved& s, uint8_t* buf, size_t cap) {
  if (cap < kPomoEncodedSize) return 0;
  Writer w{buf};
  w.u16(kPomoVersion);
  w.u8(s.config.focusMin);
  w.u8(s.config.breakMin);
  w.u8(s.config.longMin);
  w.u8(s.config.rounds);
  w.u8(s.config.alarm ? 1 : 0);
  w.u8(static_cast<uint8_t>(s.phase));
  w.u8(static_cast<uint8_t>(s.state));
  w.u32(s.remainingMs);
  w.u8(s.roundDone);
  w.u16(s.completed);
  w.u32(crc32(buf, w.n));
  return w.n;
}

bool decodePomo(const uint8_t* buf, size_t len, PomoSaved& out) {
  if (buf == nullptr || len != kPomoEncodedSize) return false;
  if (crc32(buf, len - 4) != Reader{buf, len - 4}.u32()) return false;
  Reader r{buf};
  if (r.u16() != kPomoVersion) return false;
  PomoSaved t{};
  t.config.focusMin = r.u8();
  t.config.breakMin = r.u8();
  t.config.longMin = r.u8();
  t.config.rounds = r.u8();
  const uint8_t alarm = r.u8();
  const uint8_t phase = r.u8();
  const uint8_t state = r.u8();
  t.remainingMs = r.u32();
  t.roundDone = r.u8();
  t.completed = r.u16();
  if (!validMinutes(t.config.focusMin) || !validMinutes(t.config.breakMin) || !validMinutes(t.config.longMin))
    return false;
  if (t.config.rounds < kPomoMinRounds || t.config.rounds > kPomoMaxRounds || alarm > 1) return false;
  if (phase > static_cast<uint8_t>(Phase::LongBreak) || state > static_cast<uint8_t>(PomoState::Alarm)) return false;
  if (t.remainingMs > kPomoMaxMinutes * 60000u || t.roundDone > t.config.rounds) return false;
  t.config.alarm = alarm == 1;
  t.phase = static_cast<Phase>(phase);
  t.state = static_cast<PomoState>(state);
  out = t;
  return true;
}

}  // namespace mtg

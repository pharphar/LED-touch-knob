#include "persist.h"

#include "bytes.h"

namespace mtg {

uint8_t brightnessPercent(uint8_t step) {
  if (step >= kBrightnessSteps) step = kBrightnessSteps - 1;
  return static_cast<uint8_t>(20 * (step + 1));
}

SavedData defaultSaved() {
  SavedData d{};
  d.settings = {kDefaultBrightnessStep, true};
  d.lastConfig = makeConfig(Format::Commander, 4);
  d.hasGame = false;
  d.game = newGame(d.lastConfig);
  return d;
}

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; i++) {
    c ^= data[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

namespace {

void writeConfig(Writer& w, const GameConfig& c) {
  w.u8(static_cast<uint8_t>(c.format));
  w.u8(c.startLife);
  w.u8(c.players);
}

bool readConfig(Reader& r, GameConfig& c) {
  uint8_t f = r.u8();
  c.startLife = r.u8();
  c.players = r.u8();
  if (f > 2) return false;
  c.format = static_cast<Format>(f);
  return c.players >= 2 && c.players <= kMaxPlayers && c.startLife >= 1 && c.startLife <= 99;
}

}  // namespace

size_t encode(const SavedData& d, uint8_t* buf, size_t cap) {
  if (cap < kEncodedSize) return 0;
  Writer w{buf};
  w.u16(kSchemaVersion);
  w.u8(d.settings.brightnessStep);
  w.u8(d.settings.haptics ? 1 : 0);
  writeConfig(w, d.lastConfig);
  w.u8(d.hasGame ? 1 : 0);
  writeConfig(w, d.game.config);
  for (const Player& p : d.game.p) {
    w.u16(static_cast<uint16_t>(p.life));
    w.u8(p.poison);
    for (uint8_t c : p.cmd) w.u8(c);
  }
  w.u32(crc32(buf, w.n));
  return w.n;
}

bool decode(const uint8_t* buf, size_t len, SavedData& out) {
  if (buf == nullptr || len != kEncodedSize) return false;
  if (crc32(buf, len - 4) != Reader{buf, len - 4}.u32()) return false;
  Reader r{buf};
  SavedData t{};
  if (r.u16() != kSchemaVersion) return false;
  t.settings.brightnessStep = r.u8();
  uint8_t hap = r.u8();
  if (t.settings.brightnessStep > kBrightnessSteps - 1 || hap > 1) return false;
  t.settings.haptics = hap == 1;
  if (!readConfig(r, t.lastConfig)) return false;
  uint8_t hg = r.u8();
  if (hg > 1) return false;
  t.hasGame = hg == 1;
  if (!readConfig(r, t.game.config)) return false;
  for (Player& p : t.game.p) {
    p.life = static_cast<int16_t>(r.u16());
    p.poison = r.u8();
    if (p.life < kLifeMin || p.life > kLifeMax || p.poison > kCounterMax) return false;
    for (uint8_t& c : p.cmd) {
      c = r.u8();
      if (c > kCounterMax) return false;
    }
  }
  out = t;
  return true;
}

void SaveThrottle::markDirty(uint32_t) { dirty_ = true; }
void SaveThrottle::forceNow() { dirty_ = true; forced_ = true; }
bool SaveThrottle::due(uint32_t nowMs) const {
  if (!dirty_) return false;
  return forced_ || !everSaved_ || static_cast<uint32_t>(nowMs - lastSave_) >= kMinSaveIntervalMs;
}
void SaveThrottle::saved(uint32_t nowMs) {
  dirty_ = false;
  forced_ = false;
  everSaved_ = true;
  lastSave_ = nowMs;
}

}  // namespace mtg

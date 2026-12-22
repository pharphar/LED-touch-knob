#include <Preferences.h>

#include "hw/hw.h"

namespace hw {
namespace {
constexpr const char* kNs = "mtg";
constexpr const char* kKey = "state";
}  // namespace

size_t blobLoad(const char* ns, const char* key, uint8_t* buf, size_t cap) {
  if (buf == nullptr || cap == 0) return 0;  // ellers svarer getBytes med den gemte længde
  Preferences p;
  if (!p.begin(ns, true)) return 0;
  const size_t n = p.getBytes(key, buf, cap);  // 0 også når det gemte er større end cap
  p.end();
  return n;
}

bool blobSave(const char* ns, const char* key, const uint8_t* buf, size_t len) {
  Preferences p;
  if (!p.begin(ns, false)) return false;
  const bool ok = len > 0 && p.putBytes(key, buf, len) == len;
  p.end();
  return ok;
}

bool storeLoad(mtg::SavedData& out) {
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = blobLoad(kNs, kKey, buf, sizeof buf);
  return n > 0 && mtg::decode(buf, n, out);
}

bool storeSave(const mtg::SavedData& d) {
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = mtg::encode(d, buf, sizeof buf);
  return n > 0 && blobSave(kNs, kKey, buf, n);
}

}  // namespace hw

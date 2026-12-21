#include <Preferences.h>

#include "hw/hw.h"

namespace hw {
namespace {
constexpr const char* kNs = "mtg";
constexpr const char* kKey = "state";
}  // namespace

bool storeLoad(mtg::SavedData& out) {
  Preferences p;
  if (!p.begin(kNs, true)) return false;
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = p.getBytes(kKey, buf, sizeof buf);
  p.end();
  return n > 0 && mtg::decode(buf, n, out);
}

bool storeSave(const mtg::SavedData& d) {
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = mtg::encode(d, buf, sizeof buf);
  if (n == 0) return false;
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  const bool ok = p.putBytes(kKey, buf, n) == n;
  p.end();
  return ok;
}

}  // namespace hw

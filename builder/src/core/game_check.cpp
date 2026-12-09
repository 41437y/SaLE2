#include "core/game_check.h"

#include <cstdio>
#include <cstring>

#include "core/gdfx.h"
#include "core/sha1.h"

namespace builder {
namespace {

std::uint32_t Be32(const std::uint8_t* p) {
  return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) |
         std::uint32_t(p[3]);
}

constexpr std::uint32_t kExecutionInfoKey = 0x00040006;

}  // namespace

GameCheck CheckXex(const std::vector<std::uint8_t>& xex) {
  GameCheck c;
  c.sha1 = Sha1::HexOf(xex);
  for (const auto& v : kKnownVersions) {
    if (c.sha1 == v.sha1) c.known = &v;
  }
  if (xex.size() < 0x18 || std::memcmp(xex.data(), "XEX2", 4) != 0) return c;
  c.is_xex = true;
  const std::uint32_t count = Be32(xex.data() + 0x14);
  for (std::uint32_t i = 0; i < count && 0x18 + i * 8 + 8 <= xex.size(); ++i) {
    const std::uint8_t* h = xex.data() + 0x18 + i * 8;
    if (Be32(h) != kExecutionInfoKey) continue;
    const std::uint32_t off = Be32(h + 4);
    if (off + 16 <= xex.size()) {
      c.media_id = Be32(xex.data() + off);
      c.title_id = Be32(xex.data() + off + 12);
    }
  }
  return c;
}

IsoCheck CheckIso(const std::filesystem::path& iso) {
  IsoCheck r;
  GdfxImage image;
  if (!image.Open(iso, r.error)) return r;
  auto entry = image.FindInRoot("default.xex", r.error);
  if (!entry) {
    if (r.error.empty()) r.error = "Ce disque ne contient pas de default.xex.";
    return r;
  }
  if (!image.ReadFile(*entry, r.xex, r.error)) return r;
  r.game = CheckXex(r.xex);
  if (!r.game.is_xex) {
    r.error = "Le default.xex de ce disque est illisible.";
    return r;
  }
  if (r.game.title_id != kDirt2TitleId) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "Ce disque n'est pas DiRT 2 (Title ID %08X).", r.game.title_id);
    r.error = buf;
    return r;
  }
  r.ok = true;
  return r;
}

}  // namespace builder

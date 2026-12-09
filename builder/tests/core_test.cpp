#include <cstdio>
#include <string>
#include "core/game_check.h"
#include "core/gdfx.h"
#include "core/sha1.h"
int main(int argc, char** argv) {
  int fails = 0;
  auto expect = [&](bool c, const char* what) { std::printf("%s %s\n", c ? "OK  " : "FAIL", what); fails += !c; };
  const std::string abc(reinterpret_cast<const char*>(u8"abc"));
  expect(builder::Sha1::HexOf({reinterpret_cast<const std::uint8_t*>(abc.data()), abc.size()}) ==
             "a9993e364706816aba3e25717850c26c9cd0d89d", "SHA-1 de \"abc\"");
  for (int i = 1; i < argc; ++i) {
    auto r = builder::CheckIso(argv[i]);
    std::printf("-- %s : ok=%d err='%s' title=%08X media=%08X sha1=%s known=%s\n", argv[i], r.ok,
                r.error.c_str(), r.game.title_id, r.game.media_id, r.game.sha1.c_str(),
                r.game.known ? r.game.known->label : "(non)");
    builder::GdfxImage img; std::string e;
    if (img.Open(argv[i], e)) { auto l = img.ListRoot(e); std::printf("   partition 0x%llx, %zu entrées\n", (unsigned long long)img.PartitionOffset(), l.size()); }
  }
  return fails;
}

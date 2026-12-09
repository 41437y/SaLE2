// SHA-1, pour identifier la version du jeu à partir de son default.xex.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace builder {

class Sha1 {
 public:
  Sha1();
  void Update(std::span<const std::uint8_t> data);
  std::array<std::uint8_t, 20> Finish();

  static std::string Hex(const std::array<std::uint8_t, 20>& digest);
  static std::string HexOf(std::span<const std::uint8_t> data);

 private:
  void Block(const std::uint8_t* p);

  std::uint32_t h_[5];
  std::uint8_t buffer_[64];
  std::size_t buffered_ = 0;
  std::uint64_t length_ = 0;
};

}  // namespace builder

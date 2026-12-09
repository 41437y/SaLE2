#include "core/sha1.h"

#include <cstring>

namespace builder {
namespace {

std::uint32_t Rol(std::uint32_t v, int n) {
  return (v << n) | (v >> (32 - n));
}

}  // namespace

Sha1::Sha1() : h_{0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u} {}

void Sha1::Block(const std::uint8_t* p) {
  std::uint32_t w[80];
  for (int i = 0; i < 16; ++i) {
    w[i] = (std::uint32_t(p[i * 4]) << 24) | (std::uint32_t(p[i * 4 + 1]) << 16) |
           (std::uint32_t(p[i * 4 + 2]) << 8) | std::uint32_t(p[i * 4 + 3]);
  }
  for (int i = 16; i < 80; ++i) {
    w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  }
  std::uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
  for (int i = 0; i < 80; ++i) {
    std::uint32_t f, k;
    if (i < 20) {
      f = (b & c) | (~b & d);
      k = 0x5A827999u;
    } else if (i < 40) {
      f = b ^ c ^ d;
      k = 0x6ED9EBA1u;
    } else if (i < 60) {
      f = (b & c) | (b & d) | (c & d);
      k = 0x8F1BBCDCu;
    } else {
      f = b ^ c ^ d;
      k = 0xCA62C1D6u;
    }
    const std::uint32_t t = Rol(a, 5) + f + e + k + w[i];
    e = d;
    d = c;
    c = Rol(b, 30);
    b = a;
    a = t;
  }
  h_[0] += a;
  h_[1] += b;
  h_[2] += c;
  h_[3] += d;
  h_[4] += e;
}

void Sha1::Update(std::span<const std::uint8_t> data) {
  length_ += data.size();
  std::size_t i = 0;
  if (buffered_) {
    while (buffered_ < 64 && i < data.size()) buffer_[buffered_++] = data[i++];
    if (buffered_ < 64) return;
    Block(buffer_);
    buffered_ = 0;
  }
  for (; i + 64 <= data.size(); i += 64) Block(data.data() + i);
  while (i < data.size()) buffer_[buffered_++] = data[i++];
}

std::array<std::uint8_t, 20> Sha1::Finish() {
  const std::uint64_t bits = length_ * 8;
  const std::uint8_t pad = 0x80;
  Update({&pad, 1});
  const std::uint8_t zero = 0;
  while (buffered_ != 56) Update({&zero, 1});
  std::uint8_t len[8];
  for (int i = 0; i < 8; ++i) len[i] = std::uint8_t(bits >> (56 - 8 * i));
  Update({len, 8});
  std::array<std::uint8_t, 20> out{};
  for (int i = 0; i < 5; ++i) {
    out[i * 4] = std::uint8_t(h_[i] >> 24);
    out[i * 4 + 1] = std::uint8_t(h_[i] >> 16);
    out[i * 4 + 2] = std::uint8_t(h_[i] >> 8);
    out[i * 4 + 3] = std::uint8_t(h_[i]);
  }
  return out;
}

std::string Sha1::Hex(const std::array<std::uint8_t, 20>& digest) {
  static const char* kDigits = "0123456789abcdef";
  std::string s;
  s.reserve(40);
  for (auto b : digest) {
    s.push_back(kDigits[b >> 4]);
    s.push_back(kDigits[b & 15]);
  }
  return s;
}

std::string Sha1::HexOf(std::span<const std::uint8_t> data) {
  Sha1 h;
  h.Update(data);
  return Hex(h.Finish());
}

}  // namespace builder

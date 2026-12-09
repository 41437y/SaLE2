#include "core/gdfx.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <unordered_set>

namespace builder {
namespace {

constexpr std::uint32_t kSectorSize = 2048;
constexpr std::uint32_t kVolumeSector = 32;
constexpr char kMagic[] = "MICROSOFT*XBOX*MEDIA";
constexpr std::size_t kMagicSize = 20;

// Début de la partition de jeu selon le type de disque.
constexpr std::uint64_t kPartitionOffsets[] = {
    0x00000000ull,  // ISO réduite (xiso), partition de jeu seule
    0x0FD90000ull,  // XGD2 (la plupart des jeux Xbox 360, dont DiRT 2)
    0x02080000ull,  // XGD3
    0x18300000ull,  // XGD1 (Xbox d'origine)
};

std::uint16_t Le16(const std::uint8_t* p) {
  return std::uint16_t(p[0] | (p[1] << 8));
}
std::uint32_t Le32(const std::uint8_t* p) {
  return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
         (std::uint32_t(p[3]) << 24);
}

bool SameName(const std::string& a, const std::string& b) {
  return a.size() == b.size() &&
         std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}

}  // namespace

bool GdfxImage::ReadAt(std::uint64_t offset, void* dst, std::size_t size) {
  if (offset + size > file_size_) return false;
  file_.clear();
  file_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  file_.read(static_cast<char*>(dst), static_cast<std::streamsize>(size));
  return static_cast<std::size_t>(file_.gcount()) == size;
}

bool GdfxImage::Open(const std::filesystem::path& path, std::string& error) {
  std::error_code ec;
  file_size_ = std::filesystem::file_size(path, ec);
  if (ec) {
    error = "Fichier introuvable ou illisible.";
    return false;
  }
  file_.open(path, std::ios::binary);
  if (!file_) {
    error = "Impossible d'ouvrir le fichier.";
    return false;
  }
  for (const auto base : kPartitionOffsets) {
    std::uint8_t vd[kSectorSize];
    if (!ReadAt(base + std::uint64_t(kVolumeSector) * kSectorSize, vd, sizeof vd)) continue;
    if (std::memcmp(vd, kMagic, kMagicSize) != 0) continue;
    if (std::memcmp(vd + 0x7EC, kMagic, kMagicSize) != 0) continue;
    partition_ = base;
    root_sector_ = Le32(vd + 20);
    root_size_ = Le32(vd + 24);
    return true;
  }
  error = "Ce fichier n'est pas une image disque Xbox 360 reconnue.";
  return false;
}

std::vector<GdfxEntry> GdfxImage::ListDirectory(std::uint32_t sector, std::uint32_t size,
                                                std::string& error) {
  std::vector<GdfxEntry> entries;
  if (size == 0) return entries;
  if (size > 64u * 1024 * 1024) {
    error = "Dossier du disque invalide.";
    return entries;
  }
  std::vector<std::uint8_t> dir(size);
  if (!ReadAt(partition_ + std::uint64_t(sector) * kSectorSize, dir.data(), dir.size())) {
    error = "Lecture du disque impossible (fichier tronqué ?).";
    return entries;
  }
  // Arbre binaire : chaque entrée donne le décalage (en mots de 4 octets) de ses sous-arbres.
  std::vector<std::uint32_t> stack{0};
  std::unordered_set<std::uint32_t> seen;
  while (!stack.empty()) {
    const std::uint32_t off = stack.back() * 4;
    stack.pop_back();
    if (!seen.insert(off).second) continue;
    if (off + 14 > dir.size()) continue;
    const std::uint8_t* e = dir.data() + off;
    if (Le16(e) == 0xFFFF && Le16(e + 2) == 0xFFFF) continue;  // remplissage
    const std::uint16_t left = Le16(e);
    const std::uint16_t right = Le16(e + 2);
    GdfxEntry entry;
    entry.sector = Le32(e + 4);
    entry.size = Le32(e + 8);
    entry.attributes = e[12];
    const std::uint8_t name_len = e[13];
    if (off + 14 + name_len > dir.size()) continue;
    entry.name.assign(reinterpret_cast<const char*>(e + 14), name_len);
    entries.push_back(std::move(entry));
    if (left) stack.push_back(left);
    if (right) stack.push_back(right);
  }
  return entries;
}

std::vector<GdfxEntry> GdfxImage::ListRoot(std::string& error) {
  return ListDirectory(root_sector_, root_size_, error);
}

std::optional<GdfxEntry> GdfxImage::FindInRoot(const std::string& name, std::string& error) {
  for (auto& e : ListRoot(error)) {
    if (!e.IsDirectory() && SameName(e.name, name)) return e;
  }
  return std::nullopt;
}

bool GdfxImage::ReadFile(const GdfxEntry& entry, std::vector<std::uint8_t>& out,
                         std::string& error) {
  out.resize(entry.size);
  if (!ReadAt(partition_ + std::uint64_t(entry.sector) * kSectorSize, out.data(), out.size())) {
    error = "Lecture de " + entry.name + " impossible.";
    return false;
  }
  return true;
}

}  // namespace builder

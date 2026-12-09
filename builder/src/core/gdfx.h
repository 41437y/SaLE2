// Lecture d'une image disque Xbox 360 (système de fichiers GDFX / XDVDFS), en lecture seule.
// Sert à extraire default.xex de l'ISO du joueur sans décompresser le disque entier.
#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace builder {

struct GdfxEntry {
  std::string name;
  std::uint32_t sector = 0;
  std::uint32_t size = 0;
  std::uint8_t attributes = 0;
  bool IsDirectory() const { return (attributes & 0x10) != 0; }
};

class GdfxImage {
 public:
  // Ouvre l'image et cherche la partition de jeu (ISO réduite, XGD1, XGD2 ou XGD3).
  // Renvoie false et remplit error si ce n'est pas une image Xbox valide.
  bool Open(const std::filesystem::path& path, std::string& error);

  // Liste le dossier racine du disque.
  std::vector<GdfxEntry> ListRoot(std::string& error);

  // Cherche un fichier du dossier racine (sans tenir compte de la casse).
  std::optional<GdfxEntry> FindInRoot(const std::string& name, std::string& error);

  // Lit tout le contenu d'un fichier.
  bool ReadFile(const GdfxEntry& entry, std::vector<std::uint8_t>& out, std::string& error);

  std::uint64_t PartitionOffset() const { return partition_; }

 private:
  bool ReadAt(std::uint64_t offset, void* dst, std::size_t size);
  std::vector<GdfxEntry> ListDirectory(std::uint32_t sector, std::uint32_t size, std::string& error);

  std::ifstream file_;
  std::uint64_t file_size_ = 0;
  std::uint64_t partition_ = 0;
  std::uint32_t root_sector_ = 0;
  std::uint32_t root_size_ = 0;
};

}  // namespace builder

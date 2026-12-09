// Fichiers NVIDIA DLSS que le builder télécharge chez le joueur, après acceptation de la licence de
// NVIDIA : jamais fournis avec le kit (licence de NVIDIA, pas GPL), pris dans le dépôt officiel à
// une version figée, et vérifiés.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace builder::dlss {

// Dépôt officiel https://github.com/NVIDIA/DLSS, DLSS 310.9.16.
inline constexpr const char* kCommit = "9981c6350dc58c0ce21f024fd65e31e851c31689";
inline constexpr const wchar_t* kLicenseUrl =
    L"https://github.com/NVIDIA/DLSS/blob/9981c6350dc58c0ce21f024fd65e31e851c31689/LICENSE.txt";

struct File {
  const char* repo_path;  // chemin dans le dépôt de NVIDIA
  const char* name;       // nom dans le dossier du jeu
  std::uint64_t size;
  const char* git_blob_sha1;  // empreinte git du fichier : SHA-1 de « blob <taille>\0 » + contenu
};

inline constexpr File kFiles[] = {
    {"lib/Windows_x86_64/rel/nvngx_dlss.dll", "nvngx_dlss.dll", 58956912,
     "23c4672e4a31ef303e8f98ff4f0d146bd1718ccf"},
    {"LICENSE.txt", "nvngx_dlss_LICENSE.txt", 26620, "80756566d773cdac55179c5ae16c4495df7f73b5"},
};

std::string RawUrl(const File& file);

// Empreinte git d'un fichier (comme « git hash-object »), en hexadécimal, ou vide s'il est illisible.
std::string GitBlobSha1(const std::filesystem::path& path);

// Vrai si le fichier a la taille et l'empreinte attendues ; sinon error dit pourquoi.
bool Verify(const std::filesystem::path& path, const File& file, std::string& error);

}  // namespace builder::dlss

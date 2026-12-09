// Identification du jeu à partir de default.xex : titre, version, empreinte.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace builder {

constexpr std::uint32_t kDirt2TitleId = 0x434D0819;

// Versions dont la recompilation a été testée. Les deux joueurs d'une partie à deux doivent
// avoir la même.
struct KnownVersion {
  const char* sha1;
  const char* label;
};

inline constexpr KnownVersion kKnownVersions[] = {
    {"cdcbe29702fbf18e3e63002096d94d081cbf488f",
     "Colin McRae: DiRT 2 — disque Xbox 360 sans zone (Media ID 2B669ED7)"},
};

struct GameCheck {
  bool is_xex = false;
  std::uint32_t title_id = 0;
  std::uint32_t media_id = 0;
  std::string sha1;
  const KnownVersion* known = nullptr;  // null : version non testée
};

// Analyse un default.xex en mémoire.
GameCheck CheckXex(const std::vector<std::uint8_t>& xex);

// Résultat de l'analyse d'un ISO.
struct IsoCheck {
  bool ok = false;           // default.xex trouvé et c'est bien DiRT 2
  std::string error;         // message pour le joueur si !ok
  GameCheck game;
  std::vector<std::uint8_t> xex;
};

IsoCheck CheckIso(const std::filesystem::path& iso);

}  // namespace builder

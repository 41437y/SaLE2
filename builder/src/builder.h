// Enchaînement des étapes de construction du jeu chez le joueur, dans un thread de travail.
#pragma once

#include <atomic>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/game_check.h"

namespace builder {

// Réglages mémorisés entre deux lancements (DiRT2Recomp.cfg, à côté de l'exe).
struct Settings {
  std::filesystem::path iso;
  std::filesystem::path game_dir;   // le jeu et sa construction ; vide : Program Files\DiRT2PC
  std::filesystem::path cache_dir;  // fichiers temporaires du jeu en marche ; vide : %LOCALAPPDATA%\DiRT2PC
  bool clean_after = false;         // effacer les fichiers de compilation après une construction réussie
  std::string sha1;                 // empreinte du default.xex construit
  std::string kit_built;            // version du kit qui a construit le jeu
  std::string dlss;                 // NVIDIA DLSS : "yes" (licence acceptée), "no", vide si pas encore choisi

  static Settings Load(const std::filesystem::path& file);
  void Save(const std::filesystem::path& file) const;
};

// Disposition des dossiers. Le kit (à côté de l'exe) n'est jamais modifié.
//   <jeu>\\dirt2.exe, DLL                         le jeu installé
//   <Parties enregistrées>\\DiRT2 Recomp          sauvegardes, hors du dossier du jeu et du kit
//   %APPDATA%\\DiRT2 Recomp\\DiRT2Recomp.cfg      choix du joueur, conservés d'un kit à l'autre
//   <jeu>\\construction\\msvc                     CRT + SDK Windows (xwin)
//   <jeu>\\construction\\project                  projet, default.xex extrait, code recompilé
//   <jeu>\\construction\\objets                   objets de compilation
//   <jeu>\\construction\\dlss                     fichiers NVIDIA DLSS téléchargés (si acceptés)
//   <cache>                                     fichiers temporaires du jeu en marche
struct Layout {
  std::filesystem::path root;
  std::filesystem::path kit, kit_project, sdk, llvm, cmake, ninja, xwin, redist;
  std::filesystem::path game, work, msvc, project, build, dlss;
  std::filesystem::path cache, saves;
  std::filesystem::path config_file, log_file;

  static std::filesystem::path DefaultGameDir(const std::filesystem::path& root);
  static std::filesystem::path DefaultCacheDir(const std::filesystem::path& root);
  // Sauvegardes : Parties enregistrées\\DiRT2 Recomp, sinon <jeu>\\user (emplacement d'avant 0.2.3).
  static std::filesystem::path SavesDir(const std::filesystem::path& game);
  // Fichier des choix du joueur, hors du kit : un nouveau kit les retrouve. Au premier lancement
  // d'un kit qui le gère, l'ancien DiRT2Recomp.cfg à côté de l'exe y est recopié.
  static std::filesystem::path ConfigFile(const std::filesystem::path& root);
  static Layout From(const std::filesystem::path& root, const Settings& settings);
  bool KitPresent(std::string& missing) const;
  bool MsvcPresent() const;
  bool GamePresent() const;
  // Le SDK du kit a été compilé avec NVIDIA DLSS (kit\\sdk\\DLSS.txt).
  bool KitHasDlss() const;
  // nvngx_dlss.dll est installée à côté du jeu.
  bool DlssInstalled() const;
};

// Écrit l'ISO, le cache et le dossier des sauvegardes dans <jeu>\\dirt2.toml (fichier de
// configuration du jeu), pour que dirt2.exe fonctionne aussi lancé directement. Les autres réglages
// du fichier sont conservés. Recopie d'abord les sauvegardes de <jeu>\\user si le nouveau dossier
// n'en a pas encore (l'ancien dossier reste intact).
bool WriteGameConfig(const Layout& layout, const std::filesystem::path& iso, std::string& error);

enum class StepId { kExtract, kMsvc, kDlss, kConfigure, kCompile, kInstall, kCount };

const char* StepTitle(StepId id);

enum class StepState { kPending, kRunning, kDone, kSkipped, kFailed };

class Builder {
 public:
  explicit Builder(Layout layout);
  ~Builder();

  const Layout& GetLayout() const { return layout_; }
  std::string KitVersion() const;

  // Démarre la construction. L'interface ne l'appelle qu'après acceptation de la licence Microsoft.
  void Start(const IsoCheck& iso_check, const Settings& settings);
  // Installe ou retire seulement NVIDIA DLSS, selon settings.dlss, sans reconstruire le jeu.
  void StartDlssOnly(const Settings& settings);
  void Cancel() { cancel_ = true; }
  bool Running() const { return running_; }

  struct Snapshot {
    StepState steps[int(StepId::kCount)] = {};
    StepId current = StepId::kExtract;
    float progress = 0.0f;  // 0..1 de l'étape en cours, < 0 si indéterminé
    std::string status;
    std::vector<std::string> log;  // dernières lignes
    bool finished = false;
    bool succeeded = false;
    bool cancelled = false;
    std::string error;
    double elapsed_seconds = 0;
  };
  Snapshot GetSnapshot() const;

 private:
  void Run(std::vector<std::uint8_t> xex, Settings settings, bool dlss_only);
  // Télécharge et vérifie les fichiers DLSS dans layout_.dlss. Faux en cas d'échec (journalisé).
  bool DownloadDlss();
  // Copie les fichiers DLSS dans le jeu si settings.dlss vaut "yes", les retire sinon.
  int InstallDlss(const Settings& settings);
  bool RunTool(const std::vector<std::wstring>& args, const std::filesystem::path& cwd, bool parse_ninja);
  void SetStep(StepId id, StepState state);
  void SetStatus(const std::string& text, float progress);
  void Log(const std::string& line);
  void Fail(const std::string& error);

  Layout layout_;
  std::thread worker_;
  std::atomic<bool> running_{false};
  std::atomic<bool> cancel_{false};

  mutable std::mutex mutex_;
  Snapshot snap_;
  std::deque<std::string> log_;
  double started_at_ = 0;
};

}  // namespace builder

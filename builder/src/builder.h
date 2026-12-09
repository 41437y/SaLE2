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

// Disposition des dossiers, relative au dossier de DiRT2Recomp.exe.
struct Layout {
  std::filesystem::path root;
  std::filesystem::path kit, project, sdk, llvm, cmake, ninja, xwin;
  std::filesystem::path data, msvc, build;
  std::filesystem::path game;
  std::filesystem::path config_file, log_file;

  static Layout From(const std::filesystem::path& root);
  bool KitPresent(std::string& missing) const;
  bool MsvcPresent() const;
  bool GamePresent() const;
};

// Réglages mémorisés entre deux lancements.
struct Settings {
  std::filesystem::path iso;
  std::string sha1;       // empreinte du default.xex construit
  std::string kit_built;  // version du kit qui a construit game/

  static Settings Load(const std::filesystem::path& file);
  void Save(const std::filesystem::path& file) const;
};

enum class StepId { kExtract, kMsvc, kConfigure, kCompile, kInstall, kCount };

const char* StepTitle(StepId id);

enum class StepState { kPending, kRunning, kDone, kSkipped, kFailed };

class Builder {
 public:
  explicit Builder(Layout layout);
  ~Builder();

  const Layout& GetLayout() const { return layout_; }
  std::string KitVersion() const;

  // Démarre la construction. L'interface ne l'appelle qu'après acceptation de la licence Microsoft.
  void Start(const IsoCheck& iso_check, const std::filesystem::path& iso);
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
  void Run(std::vector<std::uint8_t> xex, std::filesystem::path iso, std::string sha1);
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

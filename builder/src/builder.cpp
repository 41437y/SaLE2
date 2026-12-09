#include "builder.h"

#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <regex>
#include <sstream>

#include "core/dlss.h"
#include "core/sha1.h"
#include "win/process.h"

namespace fs = std::filesystem;

namespace builder {
namespace {

constexpr std::size_t kMaxLogLines = 2000;
constexpr unsigned long long kGameFreeBytes = 6ull * 1024 * 1024 * 1024;   // jeu + construction
constexpr unsigned long long kCacheFreeBytes = 1ull * 1024 * 1024 * 1024;  // fichiers temporaires du jeu
const wchar_t* kMicrosoftManifests[] = {L"18", L"17"};

double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string Slashes(const fs::path& p) {
  return p.generic_string();
}

Environment ToolEnvironment(const Layout& l) {
  Environment env = CurrentEnvironment();
  // Rien de Visual Studio ne doit servir : la chaîne fournie et le CRT/SDK de xwin uniquement.
  for (const wchar_t* v : {L"INCLUDE", L"LIB", L"LIBPATH", L"EXTERNAL_INCLUDE", L"VCINSTALLDIR",
                           L"VCTOOLSINSTALLDIR", L"VCTOOLSREDISTDIR", L"VCTOOLSVERSION", L"VSINSTALLDIR",
                           L"VISUALSTUDIOVERSION", L"DEVENVDIR", L"WINDOWSSDKDIR", L"WINDOWSSDKVERSION",
                           L"WINDOWSSDKLIBVERSION", L"WINDOWSSDKBINPATH", L"WINDOWSSDKVERBINPATH",
                           L"UNIVERSALCRTSDKDIR", L"UCRTVERSION", L"PLATFORM", L"CC", L"CXX",
                           L"CMAKE_PREFIX_PATH", L"CMAKE_GENERATOR"}) {
    env.erase(v);
  }
  const std::wstring windows = env.count(L"SYSTEMROOT") ? env[L"SYSTEMROOT"] : L"C:\\Windows";
  env[L"PATH"] = (l.llvm / "bin").wstring() + L";" + (l.cmake / "bin").wstring() + L";" + l.ninja.wstring() +
                 L";" + windows + L"\\System32;" + windows + L";" + windows +
                 L"\\System32\\WindowsPowerShell\\v1.0";
  // llvm-rc cherche les en-têtes des fichiers .rc dans INCLUDE.
  std::wstring include;
  std::error_code ec;
  for (const auto& vc : fs::directory_iterator(l.msvc / "VC" / "Tools" / "MSVC", ec)) {
    include += (vc.path() / "include").wstring() + L";";
    break;
  }
  for (const auto& sdk : fs::directory_iterator(l.msvc / "Windows Kits" / "10" / "Include", ec)) {
    for (const char* sub : {"ucrt", "um", "shared", "winrt"}) include += (sdk.path() / sub).wstring() + L";";
    break;
  }
  env[L"INCLUDE"] = include;
  // Bibliothèques : celles de xwin seulement. Sans LIB, lld-link va chercher tout seul une
  // installation de Visual Studio et y prend ce qui manque (dont le CRT de débogage) : la
  // construction marchait alors chez qui a Visual Studio et échouait chez les autres.
  std::wstring lib;
  for (const auto& vc : fs::directory_iterator(l.msvc / "VC" / "Tools" / "MSVC", ec)) {
    lib += (vc.path() / "lib" / "x64").wstring() + L";";
    break;
  }
  for (const auto& sdk : fs::directory_iterator(l.msvc / "Windows Kits" / "10" / "Lib", ec)) {
    for (const char* sub : {"ucrt", "um"}) lib += (sdk.path() / sub / "x64").wstring() + L";";
    break;
  }
  env[L"LIB"] = lib;
  return env;
}

// Cherche dans un fichier de construction un chemin vers un Visual Studio ou un SDK Windows
// installés. La construction ne doit utiliser que la chaîne du kit : sinon elle marche chez qui a
// Visual Studio et échoue chez les autres (msvcrtd.lib manquant chez un testeur, v0.1.0).
// Les dossiers de xwin s'appellent aussi « Windows Kits », d'où les chemins complets.
bool UsesInstalledVisualStudio(const fs::path& file, std::string& hit) {
  std::ifstream in(file);
  if (!in) return false;
  static const char* const kMarkers[] = {
      "microsoft visual studio",           "program files (x86)/windows kits",
      "program files (x86)\\windows kits", "program files/windows kits",
      "program files\\windows kits",
  };
  std::string line;
  while (std::getline(in, line)) {
    std::string lower = line;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char* marker : kMarkers) {
      if (lower.find(marker) != std::string::npos) {
        hit = line.size() > 200 ? line.substr(0, 200) + "..." : line;
        return true;
      }
    }
  }
  return false;
}

// Valeur d'une entrée du cache CMake (« NOM:TYPE=valeur »), vide si absente.
std::string CachedValue(const fs::path& file, const std::string& name) {
  std::ifstream in(file);
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind(name + ":", 0) != 0) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return {};
    std::string value = line.substr(eq + 1);
    while (!value.empty() && (value.back() == '\r' || value.back() == ' ')) value.pop_back();
    return value;
  }
  return {};
}

bool SamePath(std::string a, std::string b) {
  for (std::string* s : {&a, &b}) {
    for (char& c : *s) {
      c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
  }
  return a == b;
}

}  // namespace

const char* StepTitle(StepId id) {
  switch (id) {
    case StepId::kExtract: return "Lecture du jeu dans ton ISO";
    case StepId::kMsvc: return "Bibliothèques Microsoft (téléchargement)";
    case StepId::kDlss: return "NVIDIA DLSS (téléchargement)";
    case StepId::kConfigure: return "Préparation de la compilation";
    case StepId::kCompile: return "Recompilation et compilation du jeu";
    case StepId::kInstall: return "Installation";
    default: return "";
  }
}

fs::path Layout::DefaultGameDir(const fs::path& root) {
  const fs::path base = ProgramFilesDirectory();
  return base.empty() ? root / "game" : base / "DiRT2PC";
}

fs::path Layout::DefaultCacheDir(const fs::path& root) {
  const fs::path base = LocalAppDataDirectory();
  return base.empty() ? root / "cache" : base / "DiRT2PC";
}

fs::path Layout::SavesDir(const fs::path& game) {
  const fs::path base = SavedGamesDirectory();
  return base.empty() ? game / "user" : base / "DiRT2 Recomp";
}

fs::path Layout::ConfigFile(const fs::path& root) {
  const fs::path old_file = root / "DiRT2Recomp.cfg";
  const fs::path base = RoamingAppDataDirectory();
  if (base.empty()) return old_file;
  const fs::path file = base / "DiRT2 Recomp" / "DiRT2Recomp.cfg";
  std::error_code ec;
  if (!fs::exists(file, ec) && fs::exists(old_file, ec)) {
    fs::create_directories(file.parent_path(), ec);
    fs::copy_file(old_file, file, ec);
  }
  if (!fs::exists(file.parent_path(), ec)) fs::create_directories(file.parent_path(), ec);
  return fs::is_directory(file.parent_path(), ec) ? file : old_file;
}

Layout Layout::From(const fs::path& root, const Settings& settings) {
  Layout l;
  l.root = root;
  l.kit = root / "kit";
  l.kit_project = l.kit / "project";
  l.sdk = l.kit / "sdk";
  l.llvm = l.kit / "tools" / "llvm";
  l.cmake = l.kit / "tools" / "cmake";
  l.ninja = l.kit / "tools" / "ninja";
  l.xwin = l.kit / "tools" / "xwin";
  l.redist = l.kit / "redist";
  l.game = settings.game_dir.empty() ? DefaultGameDir(root) : settings.game_dir;
  l.work = l.game / "construction";
  l.msvc = l.work / "msvc";
  l.project = l.work / "project";
  l.build = l.work / "objets";
  l.dlss = l.work / "dlss";
  l.cache = settings.cache_dir.empty() ? DefaultCacheDir(root) : settings.cache_dir;
  l.saves = SavesDir(l.game);
  l.config_file = ConfigFile(root);
  l.log_file = l.work / "builder.log";
  return l;
}

bool Layout::KitPresent(std::string& missing) const {
  const fs::path required[] = {kit_project / "CMakeLists.txt", kit_project / "dirt2_manifest.toml",
                               sdk / "bin" / "rexglue.exe", llvm / "bin" / "clang++.exe",
                               llvm / "bin" / "lld-link.exe", cmake / "bin" / "cmake.exe",
                               ninja / "ninja.exe", xwin / "xwin.exe"};
  for (const auto& p : required) {
    if (!fs::exists(p)) {
      missing = Slashes(fs::relative(p, root));
      return false;
    }
  }
  return true;
}

bool Layout::MsvcPresent() const {
  std::error_code ec;
  return fs::exists(msvc / "VC" / "Tools" / "MSVC", ec) && fs::exists(msvc / "Windows Kits" / "10" / "Lib", ec);
}

bool Layout::GamePresent() const {
  return fs::exists(game / "dirt2.exe");
}

bool Layout::KitHasDlss() const {
  std::error_code ec;
  return fs::exists(sdk / "DLSS.txt", ec);
}

bool Layout::DlssInstalled() const {
  std::error_code ec;
  return fs::exists(game / dlss::kFiles[0].name, ec);
}

Settings Settings::Load(const fs::path& file) {
  Settings s;
  std::ifstream in(file, std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
    if (k == "iso") s.iso = fs::path(Widen(v));
    if (k == "game_dir") s.game_dir = fs::path(Widen(v));
    if (k == "cache_dir") s.cache_dir = fs::path(Widen(v));
    if (k == "clean_after") s.clean_after = (v == "1");
    if (k == "sha1") s.sha1 = v;
    if (k == "kit_built") s.kit_built = v;
    if (k == "dlss") s.dlss = v;
  }
  return s;
}

void Settings::Save(const fs::path& file) const {
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  out << "iso=" << Narrow(iso.wstring()) << "\n";
  out << "game_dir=" << Narrow(game_dir.wstring()) << "\n";
  out << "cache_dir=" << Narrow(cache_dir.wstring()) << "\n";
  out << "clean_after=" << (clean_after ? "1" : "0") << "\n";
  out << "sha1=" << sha1 << "\n";
  out << "kit_built=" << kit_built << "\n";
  out << "dlss=" << dlss << "\n";
}

namespace {

std::string TomlString(const std::string& v) {
  std::string out = "\"";
  for (char c : v) {
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  return out + "\"";
}

// Remplace ou ajoute « key = value » dans la table [table] d'un fichier TOML simple.
void SetTomlValue(std::vector<std::string>& lines, const std::string& table, const std::string& key,
                  const std::string& value) {
  const std::string header = "[" + table + "]";
  const std::string assignment = key + " = " + value;
  std::string current;
  int table_line = -1;
  for (int i = 0; i < int(lines.size()); ++i) {
    std::string t = lines[i];
    t.erase(0, t.find_first_not_of(" \t"));
    if (!t.empty() && t[0] == '[') {
      current = t.substr(0, t.find(']') + 1);
      if (current == header) table_line = i;
      continue;
    }
    if (current == header && t.rfind(key, 0) == 0) {
      const auto rest = t.substr(key.size());
      const auto eq = rest.find_first_not_of(" \t");
      if (eq != std::string::npos && rest[eq] == '=') {
        lines[i] = assignment;
        return;
      }
    }
  }
  if (table_line < 0) {
    if (!lines.empty() && !lines.back().empty()) lines.push_back("");
    lines.push_back(header);
    lines.push_back(assignment);
    return;
  }
  // Fin de la table : ligne de la table suivante, ou fin du fichier.
  int insert_at = int(lines.size());
  for (int i = table_line + 1; i < int(lines.size()); ++i) {
    std::string t = lines[i];
    t.erase(0, t.find_first_not_of(" \t"));
    if (!t.empty() && t[0] == '[') {
      insert_at = i;
      break;
    }
  }
  while (insert_at > table_line + 1 && lines[insert_at - 1].empty()) --insert_at;
  lines.insert(lines.begin() + insert_at, assignment);
}

}  // namespace

namespace {

bool HasEntries(const fs::path& dir) {
  std::error_code ec;
  return fs::is_directory(dir, ec) && fs::directory_iterator(dir, ec) != fs::directory_iterator();
}

// Jusqu'à la 0.2.2, les sauvegardes étaient dans <jeu>\user. Elles sont recopiées une fois dans le
// nouveau dossier, s'il est encore vide ; l'ancien dossier n'est pas touché.
bool MigrateSaves(const Layout& layout, std::string& error) {
  const fs::path old_dir = layout.game / "user";
  std::error_code ec;
  if (fs::equivalent(old_dir, layout.saves, ec) || !HasEntries(old_dir)) return true;
  if (HasEntries(layout.saves)) return true;
  fs::create_directories(layout.saves, ec);
  fs::copy(old_dir, layout.saves, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
  if (ec) {
    error = "Impossible de recopier les sauvegardes de " + Slashes(old_dir) + " vers " +
            Slashes(layout.saves) + " : " + ec.message();
    return false;
  }
  return true;
}

}  // namespace

bool WriteGameConfig(const Layout& layout, const fs::path& iso, std::string& error) {
  if (!MigrateSaves(layout, error)) return false;
  std::error_code ec;
  fs::create_directories(layout.saves, ec);
  const fs::path file = layout.game / "dirt2.toml";
  std::vector<std::string> lines;
  {
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      lines.push_back(line);
    }
  }
  SetTomlValue(lines, "title", "game_root", TomlString(Narrow(iso.wstring())));
  SetTomlValue(lines, "app", "cache_root", TomlString(Narrow(layout.cache.wstring())));
  SetTomlValue(lines, "app", "user_root", TomlString(Narrow(layout.saves.wstring())));
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  for (const auto& l : lines) out << l << "\n";
  if (!out) {
    error = "Impossible d'écrire " + Slashes(file);
    return false;
  }
  return true;
}

Builder::Builder(Layout layout) : layout_(std::move(layout)) {}

Builder::~Builder() {
  cancel_ = true;
  if (worker_.joinable()) worker_.join();
}

std::string Builder::KitVersion() const {
  std::ifstream in(layout_.kit / "VERSION.txt");
  std::string line, version;
  while (std::getline(in, line)) {
    if (line.rfind("Commit", 0) == 0) {
      version = line.substr(line.find(':') + 1);
      while (!version.empty() && (version.front() == ' ')) version.erase(0, 1);
      while (!version.empty() && (version.back() == '\r' || version.back() == ' ')) version.pop_back();
    }
  }
  return version.empty() ? "inconnue" : version;
}

void Builder::Start(const IsoCheck& iso_check, const Settings& settings) {
  if (running_) return;
  if (worker_.joinable()) worker_.join();
  layout_ = Layout::From(layout_.root, settings);
  {
    std::lock_guard lock(mutex_);
    snap_ = Snapshot{};
    log_.clear();
    started_at_ = Now();
  }
  cancel_ = false;
  running_ = true;
  worker_ = std::thread(&Builder::Run, this, iso_check.xex, settings, false);
}

void Builder::StartDlssOnly(const Settings& settings) {
  if (running_) return;
  if (worker_.joinable()) worker_.join();
  layout_ = Layout::From(layout_.root, settings);
  {
    std::lock_guard lock(mutex_);
    snap_ = Snapshot{};
    log_.clear();
    started_at_ = Now();
  }
  cancel_ = false;
  running_ = true;
  worker_ = std::thread(&Builder::Run, this, std::vector<std::uint8_t>{}, settings, true);
}

bool Builder::DownloadDlss() {
  const Layout& l = layout_;
  std::error_code ec;
  fs::create_directories(l.dlss, ec);
  for (const dlss::File& file : dlss::kFiles) {
    const fs::path dest = l.dlss / file.name;
    std::string error;
    if (dlss::Verify(dest, file, error)) {
      Log(std::string(file.name) + " déjà téléchargé et vérifié.");
      continue;
    }
    SetStatus(std::string("Téléchargement de ") + file.name + " depuis le dépôt de NVIDIA…", -1.0f);
    const fs::path part = l.dlss / (std::string(file.name) + ".part");
    fs::remove(part, ec);
    // curl.exe est fourni avec Windows 10 et 11.
    if (!RunTool({L"curl.exe", L"-L", L"--fail", L"--retry", L"3", L"--silent", L"--show-error", L"-o",
                  part.wstring(), Widen(dlss::RawUrl(file))},
                 l.work, false)) {
      return false;
    }
    if (!dlss::Verify(part, file, error)) {
      Log("ERREUR : " + error);
      fs::remove(part, ec);
      return false;
    }
    fs::rename(part, dest, ec);
    if (ec) {
      Log("ERREUR : impossible de renommer " + Slashes(part) + " : " + ec.message());
      return false;
    }
    Log(std::string(file.name) + " téléchargé et vérifié (fichier officiel de NVIDIA).");
  }
  return true;
}

int Builder::InstallDlss(const Settings& settings) {
  const Layout& l = layout_;
  std::error_code ec;
  int copied = 0;
  for (const dlss::File& file : dlss::kFiles) {
    const fs::path installed = l.game / file.name;
    if (settings.dlss != "yes") {
      if (fs::remove(installed, ec)) Log(std::string(file.name) + " retiré du dossier du jeu.");
      continue;
    }
    std::string error;
    if (!dlss::Verify(l.dlss / file.name, file, error)) continue;
    fs::copy_file(l.dlss / file.name, installed, fs::copy_options::overwrite_existing, ec);
    if (ec) {
      Log("ERREUR : copie impossible de " + std::string(file.name) + " : " + ec.message());
      continue;
    }
    ++copied;
  }
  return copied;
}

Builder::Snapshot Builder::GetSnapshot() const {
  std::lock_guard lock(mutex_);
  Snapshot s = snap_;
  s.log.assign(log_.begin(), log_.end());
  s.elapsed_seconds = (snap_.finished ? snap_.elapsed_seconds : Now() - started_at_);
  return s;
}

void Builder::SetStep(StepId id, StepState state) {
  std::lock_guard lock(mutex_);
  snap_.steps[int(id)] = state;
  if (state == StepState::kRunning) {
    snap_.current = id;
    snap_.progress = -1.0f;
  }
}

void Builder::SetStatus(const std::string& text, float progress) {
  std::lock_guard lock(mutex_);
  snap_.status = text;
  snap_.progress = progress;
}

void Builder::Log(const std::string& line) {
  {
    std::lock_guard lock(mutex_);
    log_.push_back(line);
    while (log_.size() > kMaxLogLines) log_.pop_front();
  }
  std::ofstream(layout_.log_file, std::ios::app | std::ios::binary) << line << "\n";
}

void Builder::Fail(const std::string& error) {
  Log("ERREUR : " + error);
  std::lock_guard lock(mutex_);
  snap_.steps[int(snap_.current)] = StepState::kFailed;
  snap_.error = error;
}

bool Builder::RunTool(const std::vector<std::wstring>& args, const fs::path& cwd, bool parse_ninja) {
  static const std::regex kNinja(R"(^\[(\d+)/(\d+)\])");
  Log("> " + Narrow(QuoteCommandLine(args)));
  auto result = RunProcess(
      args, cwd, ToolEnvironment(layout_),
      [&](const std::string& line) {
        Log(line);
        std::smatch m;
        if (parse_ninja && std::regex_search(line, m, kNinja)) {
          const float done = std::stof(m[1].str()), total = std::stof(m[2].str());
          SetStatus(line.substr(m[0].length()), total > 0 ? done / total : -1.0f);
        }
      },
      cancel_);
  if (!result.started) {
    Fail(result.error);
    return false;
  }
  if (result.cancelled) return false;
  if (result.exit_code != 0) {
    Fail("La commande a échoué (code " + std::to_string(result.exit_code) + "). Le journal complet est dans " +
         Slashes(layout_.log_file) + ".");
    return false;
  }
  return true;
}

void Builder::Run(std::vector<std::uint8_t> xex, Settings settings, bool dlss_only) {
  const Layout& l = layout_;
  const std::string sha1 = dlss_only ? settings.sha1 : Sha1::HexOf(xex);
  std::error_code ec;
  fs::create_directories(l.work, ec);
  Log("=== DiRT 2 Recomp — construction (kit " + KitVersion() + ") ===");
  Log("Jeu : " + Slashes(l.game) + " ; cache : " + Slashes(l.cache));

  auto finish = [&](bool ok) {
    std::lock_guard lock(mutex_);
    snap_.finished = true;
    snap_.succeeded = ok;
    snap_.cancelled = cancel_.load() && !ok;
    snap_.elapsed_seconds = Now() - started_at_;
    running_ = false;
  };
  auto cancelled = [&] {
    if (!cancel_) return false;
    Log("Construction annulée.");
    finish(false);
    return true;
  };

  // NVIDIA DLSS seul, depuis l'accueil : rien n'est recompilé.
  if (dlss_only) {
    for (StepId id : {StepId::kExtract, StepId::kMsvc, StepId::kConfigure, StepId::kCompile}) {
      SetStep(id, StepState::kSkipped);
    }
    SetStep(StepId::kDlss, StepState::kRunning);
    if (settings.dlss == "yes" && !DownloadDlss()) {
      if (cancelled()) return;
      Fail("Le téléchargement de NVIDIA DLSS a échoué. Le journal complet est dans " +
           Slashes(l.log_file) + ".");
      return finish(false);
    }
    SetStep(StepId::kDlss, settings.dlss == "yes" ? StepState::kDone : StepState::kSkipped);
    SetStep(StepId::kInstall, StepState::kRunning);
    Log("NVIDIA DLSS : " + std::to_string(InstallDlss(settings)) + " fichier(s) installé(s).");
    SetStep(StepId::kInstall, StepState::kDone);
    settings.Save(l.config_file);
    Log("Terminé.");
    return finish(true);
  }

  std::string missing;
  if (!l.KitPresent(missing)) {
    Fail("Fichier du kit manquant : " + missing + ". Décompresse à nouveau tout le .zip.");
    return finish(false);
  }
  for (const auto& [dir, label] : {std::pair{l.game, "du jeu"}, std::pair{l.cache, "du cache"}}) {
    fs::create_directories(dir, ec);
    if (!IsWritable(dir)) {
      Fail(std::string("Impossible d'écrire dans le dossier ") + label + " : " + Slashes(dir) +
           ". Retourne à la page des dossiers pour l'autoriser ou en choisir un autre.");
      return finish(false);
    }
  }
  if (!l.GamePresent() && FreeSpace(l.game) < kGameFreeBytes) {
    Fail("Il faut au moins 6 Go d'espace libre pour le dossier du jeu (construction comprise).");
    return finish(false);
  }
  if (FreeSpace(l.cache) < kCacheFreeBytes) {
    Fail("Il faut au moins 1 Go d'espace libre pour le dossier du cache.");
    return finish(false);
  }

  // 1. Copie de travail du projet (le kit reste intact) et default.xex lu dans l'ISO.
  SetStep(StepId::kExtract, StepState::kRunning);
  {
    fs::create_directories(l.project, ec);
    fs::copy(l.kit_project, l.project, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (ec) {
      Fail("Copie du projet impossible : " + ec.message());
      return finish(false);
    }
    const fs::path dest = l.project / "assets" / "default.xex";
    fs::create_directories(dest.parent_path(), ec);
    std::ofstream out(dest, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(xex.data()), std::streamsize(xex.size()));
    if (!out) {
      Fail("Impossible d'écrire " + Slashes(dest) + ".");
      return finish(false);
    }
    Log("default.xex : " + std::to_string(xex.size()) + " octets, SHA-1 " + sha1);
  }
  SetStep(StepId::kExtract, StepState::kDone);
  if (cancelled()) return;

  // 2. CRT MSVC et SDK Windows, téléchargés depuis Microsoft par xwin (licence acceptée par le joueur).
  if (l.MsvcPresent()) {
    SetStep(StepId::kMsvc, StepState::kSkipped);
    Log("Bibliothèques Microsoft déjà présentes.");
  } else {
    SetStep(StepId::kMsvc, StepState::kRunning);
    SetStatus("Téléchargement depuis les serveurs de Microsoft…", -1.0f);
    bool ok = false;
    for (const wchar_t* manifest : kMicrosoftManifests) {
      fs::remove_all(l.msvc, ec);
      ok = RunTool({(l.xwin / "xwin.exe").wstring(), L"--accept-license", L"--manifest-version", manifest, L"--temp",
                    L"splat", L"--output", l.msvc.wstring(), L"--use-winsysroot-style",
                    L"--preserve-ms-arch-notation", L"--disable-symlinks"},
                   l.work, false);
      if (ok || cancel_) break;
      Log("Nouvel essai avec une autre version des bibliothèques…");
      std::lock_guard lock(mutex_);
      snap_.error.clear();
      snap_.steps[int(StepId::kMsvc)] = StepState::kRunning;
    }
    if (cancelled()) return;
    if (!ok || !l.MsvcPresent()) {
      bool has_error;
      {
        std::lock_guard lock(mutex_);
        has_error = !snap_.error.empty();
      }
      if (!has_error) Fail("Le téléchargement des bibliothèques Microsoft a échoué.");
      return finish(false);
    }
    SetStep(StepId::kMsvc, StepState::kDone);
  }

  // 2 bis. NVIDIA DLSS, si le kit le gère et que le joueur a accepté la licence de NVIDIA.
  // Facultatif : un échec est signalé mais n'arrête pas la construction.
  if (settings.dlss == "yes" && l.KitHasDlss()) {
    SetStep(StepId::kDlss, StepState::kRunning);
    if (DownloadDlss()) {
      SetStep(StepId::kDlss, StepState::kDone);
    } else {
      if (cancelled()) return;
      {
        std::lock_guard lock(mutex_);
        snap_.error.clear();
      }
      Log("NVIDIA DLSS ne sera pas installé ; le jeu fonctionne sans.");
      SetStep(StepId::kDlss, StepState::kFailed);
    }
  } else {
    SetStep(StepId::kDlss, StepState::kSkipped);
  }
  if (cancelled()) return;

  // 3. Configuration CMake avec la chaîne fournie.
  SetStep(StepId::kConfigure, StepState::kRunning);
  SetStatus("Configuration…", -1.0f);
  {
    std::string root_path = Slashes(ShortPath(l.msvc));
    if (root_path.find(' ') != std::string::npos) root_path = "\"" + root_path + "\"";
    const std::string sysroot = "-Xmicrosoft-windows-sys-root " + root_path;
    const std::string link = sysroot + " -fuse-ld=lld";
    const fs::path bin = l.llvm / "bin";
    // Une construction faite avec un autre kit (autre dossier, autre SDK) laisse dans le
    // cache CMake les chemins de l'ancien kit, que CMake ne remplace pas : on repart de zéro.
    const fs::path cache = l.build / "CMakeCache.txt";
    if (fs::exists(cache)) {
      const std::string old_cxx = CachedValue(cache, "CMAKE_CXX_COMPILER");
      const std::string old_sdk = CachedValue(cache, "CMAKE_PREFIX_PATH");
      if (!SamePath(old_cxx, Slashes(bin / "clang++.exe")) ||
          !SamePath(old_sdk, Slashes(l.sdk))) {
        Log("Construction précédente faite avec un autre kit (" + old_cxx +
            ") : les fichiers de compilation sont refaits.");
        std::error_code ec;
        fs::remove_all(l.build, ec);
        if (ec) {
          Fail("Impossible de vider " + Slashes(l.build) + " : " + ec.message() +
               ". Ferme le jeu s'il est ouvert, puis réessaie.");
          return finish(false);
        }
      }
    }
    std::vector<std::wstring> args = {
        (l.cmake / "bin" / "cmake.exe").wstring(),
        L"-S", l.project.wstring(),
        L"-B", l.build.wstring(),
        L"-G", L"Ninja",
        L"-DCMAKE_BUILD_TYPE=Release",
        // Les essais de compilation de CMake se font sinon en Debug, avec le CRT de débogage
        // (msvcrtd.lib) que xwin ne fournit pas.
        L"-DCMAKE_TRY_COMPILE_CONFIGURATION=Release",
        L"-DCMAKE_MAKE_PROGRAM=" + Widen(Slashes(l.ninja / "ninja.exe")),
        L"-DCMAKE_C_COMPILER=" + Widen(Slashes(bin / "clang.exe")),
        L"-DCMAKE_CXX_COMPILER=" + Widen(Slashes(bin / "clang++.exe")),
        L"-DCMAKE_RC_COMPILER=" + Widen(Slashes(bin / "llvm-rc.exe")),
        L"-DCMAKE_AR=" + Widen(Slashes(bin / "llvm-ar.exe")),
        L"-DCMAKE_LINKER=" + Widen(Slashes(bin / "lld-link.exe")),
        L"-DCMAKE_C_FLAGS=" + Widen(sysroot),
        L"-DCMAKE_CXX_FLAGS=" + Widen(sysroot),
        L"-DCMAKE_EXE_LINKER_FLAGS=" + Widen(link),
        L"-DCMAKE_SHARED_LINKER_FLAGS=" + Widen(link),
        L"-DCMAKE_MODULE_LINKER_FLAGS=" + Widen(link),
        L"-DCMAKE_PREFIX_PATH=" + Widen(Slashes(l.sdk)),
    };
    if (!RunTool(args, l.project, false)) {
      if (cancelled()) return;
      return finish(false);
    }
  }
  {
    std::string hit;
    if (UsesInstalledVisualStudio(l.build / "CMakeCache.txt", hit)) {
      Log("Visual Studio ou SDK Windows installé détecté : " + hit);
      Fail("La configuration utilise un Visual Studio ou un SDK Windows installé au lieu des "
           "outils du kit. Envoie construction\\builder.log au mainteneur.");
      return finish(false);
    }
  }
  SetStep(StepId::kConfigure, StepState::kDone);
  if (cancelled()) return;

  // 4. Recompilation du XEX puis compilation (ninja affiche [n/total]).
  SetStep(StepId::kCompile, StepState::kRunning);
  SetStatus("Recompilation du code du jeu…", -1.0f);
  if (!RunTool({(l.cmake / "bin" / "cmake.exe").wstring(), L"--build", l.build.wstring()}, l.project, true)) {
    if (cancelled()) return;
    return finish(false);
  }
  SetStep(StepId::kCompile, StepState::kDone);
  if (cancelled()) return;

  // 5. Copie de l'exécutable et de ses fichiers dans game/ (les sauvegardes de game/user restent).
  SetStep(StepId::kInstall, StepState::kRunning);
  SetStatus("Installation…", -1.0f);
  {
    fs::path exe_dir;
    for (auto it = fs::recursive_directory_iterator(l.build, ec); it != fs::recursive_directory_iterator(); ++it) {
      if (it->path().filename() == "CMakeFiles") {
        it.disable_recursion_pending();
        continue;
      }
      if (it->path().filename() == "dirt2.exe") {
        exe_dir = it->path().parent_path();
        break;
      }
    }
    if (exe_dir.empty()) {
      Fail("dirt2.exe introuvable après la compilation.");
      return finish(false);
    }
    fs::create_directories(l.game, ec);
    int copied = 0;
    for (const auto& e : fs::directory_iterator(exe_dir, ec)) {
      const auto ext = e.path().extension().string();
      const auto name = e.path().filename().string();
      if (!e.is_regular_file()) continue;
      if (ext == ".exe" || ext == ".dll" || name == "gamecontrollerdb.txt") {
        fs::copy_file(e.path(), l.game / e.path().filename(), fs::copy_options::overwrite_existing, ec);
        if (ec) {
          Fail("Copie impossible de " + name + " : " + ec.message() +
               ". Le jeu est peut-être encore ouvert ?");
          return finish(false);
        }
        ++copied;
      }
    }
    // Runtime Visual C++ fourni avec le kit, à côté du jeu.
    for (const auto& e : fs::directory_iterator(l.redist, ec)) {
      if (e.path().extension() == ".dll") {
        fs::copy_file(e.path(), l.game / e.path().filename(), fs::copy_options::overwrite_existing, ec);
        if (!ec) ++copied;
      }
    }
    copied += InstallDlss(settings);
    Log("Installé : " + std::to_string(copied) + " fichiers dans " + Slashes(l.game));
  }
  SetStep(StepId::kInstall, StepState::kDone);

  {
    std::string error;
    if (!WriteGameConfig(l, settings.iso, error)) {
      Fail(error);
      return finish(false);
    }
    Log("Configuration du jeu écrite : " + Slashes(l.game / "dirt2.toml"));
  }
  if (settings.clean_after) {
    // Les bibliothèques Microsoft restent : la prochaine construction n'aura pas à les retélécharger.
    fs::remove_all(l.build, ec);
    fs::remove_all(l.project / "generated", ec);
    Log("Objets de compilation effacés.");
  }
  settings.sha1 = sha1;
  settings.kit_built = KitVersion();
  settings.Save(l.config_file);
  Log("Construction terminée.");
  finish(true);
}

}  // namespace builder

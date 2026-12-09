// Lancement de processus Windows avec capture de la sortie ligne par ligne.
// Tous les processus enfants (ninja, clang…) appartiennent à un job : une annulation les arrête tous.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace builder {

std::wstring Widen(const std::string& utf8);
std::string Narrow(const std::wstring& wide);

// Construit une ligne de commande Windows en citant chaque argument correctement.
std::wstring QuoteCommandLine(const std::vector<std::wstring>& args);

using Environment = std::map<std::wstring, std::wstring>;  // clés en majuscules

Environment CurrentEnvironment();

struct ProcessResult {
  bool started = false;
  bool cancelled = false;
  unsigned long exit_code = 1;
  std::string error;  // si !started
};

// Lance args[0] avec ses arguments, attend la fin. on_line reçoit chaque ligne (UTF-8) de stdout
// et stderr mélangés. cancel peut être positionné depuis un autre thread.
ProcessResult RunProcess(const std::vector<std::wstring>& args, const std::filesystem::path& cwd,
                         const Environment& env, const std::function<void(const std::string&)>& on_line,
                         const std::atomic<bool>& cancel);

// Chemin court 8.3 (sans espaces) quand le système le fournit, sinon le chemin tel quel.
std::filesystem::path ShortPath(const std::filesystem::path& p);

// Lance un programme sans attendre (le jeu).
bool LaunchDetached(const std::vector<std::wstring>& args, const std::filesystem::path& cwd);

// Ouvre une URL ou un dossier avec l'application par défaut.
void OpenWithShell(const std::wstring& target);

// Fenêtre « Ouvrir » limitée aux ISO. Renvoie un chemin vide si annulée.
std::filesystem::path AskForIso(void* owner_hwnd);

// Fenêtre de choix d'un dossier. Renvoie un chemin vide si annulée.
std::filesystem::path AskForFolder(void* owner_hwnd, const std::wstring& title,
                                   const std::filesystem::path& initial);

// Dossiers Windows standard.
std::filesystem::path ProgramFilesDirectory();   // C:\\Program Files
std::filesystem::path LocalAppDataDirectory();   // %LOCALAPPDATA%
std::filesystem::path RoamingAppDataDirectory(); // %APPDATA%
std::filesystem::path SavedGamesDirectory();     // %USERPROFILE%\\Saved Games (vide si introuvable)

// Crée le dossier et donne aux utilisateurs le droit d'y écrire (icacls). À lancer en administrateur.
int PrepareDirectoryElevated(const std::filesystem::path& dir);

// Relance cet exécutable en administrateur (UAC) avec --prepare-dir <dir> et attend la fin.
// Renvoie false si le joueur refuse ou si la préparation échoue.
bool RequestPreparedDirectory(void* owner_hwnd, const std::filesystem::path& dir);

// Vrai si l'on peut créer un fichier dans ce dossier.
bool IsWritable(const std::filesystem::path& dir);

// Espace libre sur le volume qui contient p, en octets.
unsigned long long FreeSpace(const std::filesystem::path& p);

// Dossier de l'exécutable courant.
std::filesystem::path ExecutableDirectory();

}  // namespace builder

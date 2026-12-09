#include "win/process.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <thread>

namespace builder {

std::wstring Widen(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
  return w;
}

std::string Narrow(const std::wstring& w) {
  if (w.empty()) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
  std::string s(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
  return s;
}

std::wstring QuoteCommandLine(const std::vector<std::wstring>& args) {
  std::wstring line;
  for (const auto& a : args) {
    if (!line.empty()) line += L' ';
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) {
      line += a;
      continue;
    }
    // Règles de CommandLineToArgvW : antislashs doublés devant un guillemet.
    line += L'"';
    std::size_t backslashes = 0;
    for (wchar_t c : a) {
      if (c == L'\\') {
        ++backslashes;
      } else if (c == L'"') {
        line.append(backslashes * 2 + 1, L'\\');
        line += L'"';
        backslashes = 0;
      } else {
        line.append(backslashes, L'\\');
        line += c;
        backslashes = 0;
      }
    }
    line.append(backslashes * 2, L'\\');
    line += L'"';
  }
  return line;
}

Environment CurrentEnvironment() {
  Environment env;
  wchar_t* block = GetEnvironmentStringsW();
  if (!block) return env;
  for (const wchar_t* p = block; *p; p += wcslen(p) + 1) {
    std::wstring entry(p);
    const auto eq = entry.find(L'=', 1);  // les entrées « =C: » commencent par '='
    if (eq == std::wstring::npos || entry[0] == L'=') continue;
    std::wstring key = entry.substr(0, eq);
    std::transform(key.begin(), key.end(), key.begin(), [](wchar_t c) { return wchar_t(std::towupper(c)); });
    env[key] = entry.substr(eq + 1);
  }
  FreeEnvironmentStringsW(block);
  return env;
}

namespace {

std::vector<wchar_t> EnvironmentBlock(const Environment& env) {
  std::vector<wchar_t> block;
  for (const auto& [k, v] : env) {
    block.insert(block.end(), k.begin(), k.end());
    block.push_back(L'=');
    block.insert(block.end(), v.begin(), v.end());
    block.push_back(L'\0');
  }
  block.push_back(L'\0');
  return block;
}

}  // namespace

ProcessResult RunProcess(const std::vector<std::wstring>& args, const std::filesystem::path& cwd,
                         const Environment& env, const std::function<void(const std::string&)>& on_line,
                         const std::atomic<bool>& cancel) {
  ProcessResult result;

  SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
  HANDLE read_pipe = nullptr, write_pipe = nullptr;
  if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) {
    result.error = "CreatePipe a échoué";
    return result;
  }
  SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);

  STARTUPINFOW si{};
  si.cb = sizeof si;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = write_pipe;
  si.hStdError = write_pipe;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

  std::wstring cmdline = QuoteCommandLine(args);
  auto block = EnvironmentBlock(env);
  std::wstring dir = cwd.wstring();
  PROCESS_INFORMATION pi{};
  const BOOL ok = CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, TRUE,
                                 CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED,
                                 block.data(), dir.empty() ? nullptr : dir.c_str(), &si, &pi);
  CloseHandle(write_pipe);
  if (!ok) {
    result.error = "Impossible de lancer " + Narrow(args.empty() ? L"" : args[0]) + " (erreur " +
                   std::to_string(GetLastError()) + ")";
    CloseHandle(read_pipe);
    CloseHandle(job);
    return result;
  }
  AssignProcessToJobObject(job, pi.hProcess);
  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  result.started = true;

  // Lecture de la sortie dans un thread : ReadFile bloque.
  std::thread reader([&] {
    std::string pending;
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(read_pipe, buf, sizeof buf, &n, nullptr) && n > 0) {
      pending.append(buf, n);
      std::size_t pos;
      while ((pos = pending.find_first_of("\r\n")) != std::string::npos) {
        std::string line = pending.substr(0, pos);
        pending.erase(0, pos + 1);
        if (!line.empty()) on_line(line);
      }
    }
    if (!pending.empty()) on_line(pending);
  });

  while (WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT) {
    if (cancel.load()) {
      result.cancelled = true;
      TerminateJobObject(job, 1);
    }
  }
  GetExitCodeProcess(pi.hProcess, &result.exit_code);
  CloseHandle(pi.hProcess);
  CloseHandle(job);  // tue les éventuels processus restants
  reader.join();
  CloseHandle(read_pipe);
  return result;
}

std::filesystem::path ShortPath(const std::filesystem::path& p) {
  const std::wstring w = p.wstring();
  const DWORD n = GetShortPathNameW(w.c_str(), nullptr, 0);
  if (n == 0) return p;
  std::wstring out(n, L'\0');
  const DWORD m = GetShortPathNameW(w.c_str(), out.data(), n);
  if (m == 0 || m >= n) return p;
  out.resize(m);
  return out;
}

bool LaunchDetached(const std::vector<std::wstring>& args, const std::filesystem::path& cwd) {
  std::wstring cmdline = QuoteCommandLine(args);
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  const std::wstring dir = cwd.wstring();
  if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si,
                      &pi)) {
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

void OpenWithShell(const std::wstring& target) {
  ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

std::filesystem::path AskForIso(void* owner_hwnd) {
  wchar_t file[4096] = L"";
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof ofn;
  ofn.hwndOwner = static_cast<HWND>(owner_hwnd);
  ofn.lpstrFilter = L"Image disque Xbox 360 (*.iso)\0*.iso\0Tous les fichiers (*.*)\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = static_cast<DWORD>(std::size(file));
  ofn.lpstrTitle = L"Choisis l'ISO de ton DiRT 2 (Xbox 360)";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
  if (!GetOpenFileNameW(&ofn)) return {};
  return file;
}

std::filesystem::path AskForFolder(void* owner_hwnd, const std::wstring& title,
                                   const std::filesystem::path& initial) {
  std::filesystem::path result;
  IFileOpenDialog* dialog = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
    return result;
  }
  DWORD options = 0;
  dialog->GetOptions(&options);
  dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
  dialog->SetTitle(title.c_str());
  // Ouvre sur le dossier existant le plus proche du chemin actuel.
  std::filesystem::path start = initial;
  std::error_code ec;
  while (!start.empty() && !std::filesystem::is_directory(start, ec) && start.has_parent_path() &&
         start.parent_path() != start) {
    start = start.parent_path();
  }
  IShellItem* folder = nullptr;
  if (!start.empty() &&
      SUCCEEDED(SHCreateItemFromParsingName(start.wstring().c_str(), nullptr, IID_PPV_ARGS(&folder)))) {
    dialog->SetFolder(folder);
    folder->Release();
  }
  if (SUCCEEDED(dialog->Show(static_cast<HWND>(owner_hwnd)))) {
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->GetResult(&item))) {
      PWSTR path = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        result = path;
        CoTaskMemFree(path);
      }
      item->Release();
    }
  }
  dialog->Release();
  return result;
}

namespace {

std::filesystem::path KnownFolder(REFKNOWNFOLDERID id, const wchar_t* fallback_env) {
  PWSTR path = nullptr;
  std::filesystem::path result;
  if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path))) result = path;
  if (path) CoTaskMemFree(path);
  if (result.empty()) {
    wchar_t buf[MAX_PATH];
    if (GetEnvironmentVariableW(fallback_env, buf, MAX_PATH)) result = buf;
  }
  return result;
}

}  // namespace

std::filesystem::path ProgramFilesDirectory() {
  return KnownFolder(FOLDERID_ProgramFiles, L"ProgramFiles");
}

std::filesystem::path LocalAppDataDirectory() {
  return KnownFolder(FOLDERID_LocalAppData, L"LOCALAPPDATA");
}

std::filesystem::path RoamingAppDataDirectory() {
  return KnownFolder(FOLDERID_RoamingAppData, L"APPDATA");
}

std::filesystem::path SavedGamesDirectory() {
  std::filesystem::path dir = KnownFolder(FOLDERID_SavedGames, L"");
  if (dir.empty()) {
    const std::filesystem::path profile = KnownFolder(FOLDERID_Profile, L"USERPROFILE");
    if (!profile.empty()) dir = profile / L"Saved Games";
  }
  return dir;
}

int PrepareDirectoryElevated(const std::filesystem::path& dir) {
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  if (!std::filesystem::is_directory(dir, ec)) return 2;
  // *S-1-5-32-545 = groupe « Utilisateurs », quelle que soit la langue de Windows.
  // (OI)(CI)M : modification, héritée par les fichiers et sous-dossiers.
  wchar_t system[MAX_PATH] = L"C:\\Windows\\System32";
  GetSystemDirectoryW(system, MAX_PATH);
  const std::wstring icacls = std::wstring(system) + L"\\icacls.exe";
  std::wstring cmd = QuoteCommandLine({icacls, dir.wstring(), L"/grant", L"*S-1-5-32-545:(OI)(CI)M", L"/T", L"/Q"});
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    return 3;
  }
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return int(code);
}

bool RequestPreparedDirectory(void* owner_hwnd, const std::filesystem::path& dir) {
  wchar_t self[32768];
  const DWORD n = GetModuleFileNameW(nullptr, self, DWORD(std::size(self)));
  if (n == 0 || n >= std::size(self)) return false;
  const std::wstring params = QuoteCommandLine({L"--prepare-dir", dir.wstring()});
  SHELLEXECUTEINFOW info{};
  info.cbSize = sizeof info;
  info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
  info.hwnd = static_cast<HWND>(owner_hwnd);
  info.lpVerb = L"runas";
  info.lpFile = self;
  info.lpParameters = params.c_str();
  info.nShow = SW_HIDE;
  if (!ShellExecuteExW(&info) || !info.hProcess) return false;  // refus de l'UAC
  WaitForSingleObject(info.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(info.hProcess, &code);
  CloseHandle(info.hProcess);
  return code == 0 && IsWritable(dir);
}

bool IsWritable(const std::filesystem::path& dir) {
  const std::filesystem::path probe = dir / L".dirt2recomp_ecriture.tmp";
  HANDLE h = CreateFileW(probe.wstring().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  CloseHandle(h);
  return true;
}

unsigned long long FreeSpace(const std::filesystem::path& p) {
  ULARGE_INTEGER free{};
  std::filesystem::path q = p;
  std::error_code ec;
  while (!q.empty() && !std::filesystem::exists(q, ec) && q.has_parent_path() && q.parent_path() != q) {
    q = q.parent_path();
  }
  if (!GetDiskFreeSpaceExW(q.wstring().c_str(), &free, nullptr, nullptr)) return 0;
  return free.QuadPart;
}

std::filesystem::path ExecutableDirectory() {
  std::wstring buf(32768, L'\0');
  const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
  buf.resize(n);
  return std::filesystem::path(buf).parent_path();
}

}  // namespace builder

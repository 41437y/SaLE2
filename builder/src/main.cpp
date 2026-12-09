// DiRT 2 Recomp — builder et lanceur.
// Construit le jeu sur le PC du joueur à partir de son propre ISO, puis le lance.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <shellapi.h>

#include <cmath>
#include <cstdio>
#include <future>
#include <optional>
#include <string>

#include "builder.h"
#include "core/dlss.h"
#include "core/game_check.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "win/process.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace fs = std::filesystem;
using namespace builder;

namespace {

// --- Direct3D 11 ----------------------------------------------------------------------------

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swap = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
UINT g_resize_w = 0, g_resize_h = 0;

void CreateRenderTarget() {
  ID3D11Texture2D* back = nullptr;
  g_swap->GetBuffer(0, IID_PPV_ARGS(&back));
  g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
  back->Release();
}

void CleanupRenderTarget() {
  if (g_rtv) {
    g_rtv->Release();
    g_rtv = nullptr;
  }
}

bool CreateDevice(HWND hwnd) {
  DXGI_SWAP_CHAIN_DESC sd{};
  sd.BufferCount = 2;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hwnd;
  sd.SampleDesc.Count = 1;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
  sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  D3D_FEATURE_LEVEL got;
  HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                             D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &got, &g_context);
  if (hr == DXGI_ERROR_UNSUPPORTED) {  // pas de GPU utilisable : rendu logiciel
    hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
                                       &sd, &g_swap, &g_device, &got, &g_context);
  }
  if (FAILED(hr)) return false;
  CreateRenderTarget();
  return true;
}

void CleanupDevice() {
  CleanupRenderTarget();
  if (g_swap) g_swap->Release();
  if (g_context) g_context->Release();
  if (g_device) g_device->Release();
}

LRESULT WINAPI WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) return true;
  switch (msg) {
    case WM_SIZE:
      if (wparam != SIZE_MINIMIZED) {
        g_resize_w = LOWORD(lparam);
        g_resize_h = HIWORD(lparam);
      }
      return 0;
    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
      info->ptMinTrackSize = {640, 480};
      return 0;
    }
    case WM_SYSCOMMAND:
      if ((wparam & 0xfff0) == SC_KEYMENU) return 0;
      break;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

// --- Interface ------------------------------------------------------------------------------

const ImVec4 kAccent(0.94f, 0.45f, 0.12f, 1.0f);
const ImVec4 kGood(0.35f, 0.78f, 0.42f, 1.0f);
const ImVec4 kWarn(0.96f, 0.72f, 0.22f, 1.0f);
const ImVec4 kBad(0.92f, 0.33f, 0.30f, 1.0f);
const ImVec4 kDim(0.62f, 0.64f, 0.68f, 1.0f);
constexpr const wchar_t* kLicenseUrl = L"https://go.microsoft.com/fwlink/?LinkId=2086102";

enum class Page { kHome, kFolders, kIso, kDlss, kLicense, kBuild };

struct Ui {
  HWND hwnd = nullptr;
  fs::path root;
  Layout layout;
  Builder* builder = nullptr;
  Settings settings;
  Page page = Page::kIso;
  ImFont* bold = nullptr;
  float base = 17.0f;

  fs::path iso;
  std::future<IsoCheck> checking;
  std::optional<IsoCheck> check;
  bool accept_unknown = false;
  bool license_accepted = false;
  bool dlss_accepted = false;
  bool dlss_from_home = false;  // page DLSS ouverte depuis l'accueil : installer sans reconstruire
  std::string kit_missing;
  std::string message;         // information ponctuelle sur l'accueil
  std::string folders_error;   // échec de préparation d'un dossier
};

std::string FormatDuration(double s) {
  const int total = int(s);
  char buf[32];
  if (total >= 3600) {
    std::snprintf(buf, sizeof buf, "%d h %02d min", total / 3600, (total / 60) % 60);
  } else {
    std::snprintf(buf, sizeof buf, "%d min %02d s", total / 60, total % 60);
  }
  return buf;
}

std::string FormatBytes(unsigned long long b) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.1f Go", double(b) / (1024.0 * 1024 * 1024));
  return buf;
}

bool HasNonAscii(const fs::path& p) {
  for (wchar_t c : p.wstring()) {
    if (c > 127) return true;
  }
  return false;
}

void Title(Ui& ui, const char* text) {
  ImGui::PushFont(ui.bold, ui.base * 1.6f);
  ImGui::TextUnformatted(text);
  ImGui::PopFont();
  ImGui::Spacing();
}

void Paragraph(const char* text) {
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(text);
  ImGui::PopTextWrapPos();
}

void ColoredParagraph(const ImVec4& color, const std::string& text) {
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  Paragraph(text.c_str());
  ImGui::PopStyleColor();
}

bool BigButton(Ui& ui, const char* label, bool primary = true, float width = 0.0f) {
  if (primary) {
    ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.56f, 0.25f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.82f, 0.38f, 0.08f, 1.0f));
  }
  ImGui::PushFont(ui.bold, ui.base * 1.15f);
  const float h = ImGui::GetFontSize() * 2.2f;
  const bool pressed = ImGui::Button(label, ImVec2(width, h));
  ImGui::PopFont();
  if (primary) ImGui::PopStyleColor(3);
  return pressed;
}

void StepMarker(StepState state, float t) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float r = ImGui::GetFontSize() * 0.36f;
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const ImVec2 c(p.x + r + 2, p.y + ImGui::GetFontSize() * 0.5f + 1);
  switch (state) {
    case StepState::kDone:
    case StepState::kSkipped:
      dl->AddCircleFilled(c, r, ImGui::GetColorU32(kGood));
      dl->AddLine(ImVec2(c.x - r * 0.45f, c.y), ImVec2(c.x - r * 0.1f, c.y + r * 0.4f), IM_COL32_WHITE, 2.0f);
      dl->AddLine(ImVec2(c.x - r * 0.1f, c.y + r * 0.4f), ImVec2(c.x + r * 0.5f, c.y - r * 0.4f), IM_COL32_WHITE,
                  2.0f);
      break;
    case StepState::kRunning: {
      const float a = t * 5.0f;
      dl->PathArcTo(c, r, a, a + 4.2f, 20);
      dl->PathStroke(ImGui::GetColorU32(kAccent), 0, 2.5f);
      break;
    }
    case StepState::kFailed:
      dl->AddCircleFilled(c, r, ImGui::GetColorU32(kBad));
      dl->AddLine(ImVec2(c.x - r * 0.4f, c.y - r * 0.4f), ImVec2(c.x + r * 0.4f, c.y + r * 0.4f), IM_COL32_WHITE,
                  2.0f);
      dl->AddLine(ImVec2(c.x + r * 0.4f, c.y - r * 0.4f), ImVec2(c.x - r * 0.4f, c.y + r * 0.4f), IM_COL32_WHITE,
                  2.0f);
      break;
    default:
      dl->AddCircle(c, r, ImGui::GetColorU32(kDim), 0, 1.5f);
  }
  ImGui::Dummy(ImVec2(r * 2 + 10, ImGui::GetFontSize()));
  ImGui::SameLine();
}

void StartBuild(Ui& ui) {
  ui.settings.iso = ui.iso;
  ui.builder->Start(*ui.check, ui.settings);
  ui.page = Page::kBuild;
}

void GoToMicrosoftOrBuild(Ui& ui) {
  ui.page = ui.layout.MsvcPresent() ? Page::kBuild : Page::kLicense;
  if (ui.page == Page::kBuild) StartBuild(ui);
}

void GoAfterIso(Ui& ui) {
  ui.layout = Layout::From(ui.root, ui.settings);
  ui.dlss_from_home = false;
  // NVIDIA DLSS est proposé une fois, avant la construction, si le kit le gère.
  if (ui.layout.KitHasDlss() && ui.settings.dlss.empty()) {
    ui.page = Page::kDlss;
    return;
  }
  GoToMicrosoftOrBuild(ui);
}

void ChooseDlss(Ui& ui, bool install) {
  ui.settings.dlss = install ? "yes" : "no";
  ui.settings.Save(ui.layout.config_file);
  if (ui.dlss_from_home) {
    ui.builder->StartDlssOnly(ui.settings);
    ui.page = Page::kBuild;
    return;
  }
  GoToMicrosoftOrBuild(ui);
}

void PlayGame(Ui& ui) {
  if (!fs::exists(ui.settings.iso)) {
    ui.message = "L'ISO enregistré est introuvable : choisis-le à nouveau.";
    ui.page = Page::kIso;
    return;
  }
  std::string config_error;
  // Garde dirt2.toml à jour pour un lancement direct, et recopie les anciennes sauvegardes.
  if (!WriteGameConfig(ui.layout, ui.settings.iso, config_error)) {
    ui.message = config_error;  // sans les sauvegardes recopiées, le jeu repartirait de zéro
    return;
  }
  const std::wstring root = L"--title.game_root=" + ui.settings.iso.wstring();
  std::error_code ec;
  fs::create_directories(ui.layout.cache, ec);
  const std::wstring cache = L"--app.cache_root=" + ui.layout.cache.wstring();
  const std::wstring saves = L"--app.user_root=" + ui.layout.saves.wstring();
  if (!LaunchDetached({(ui.layout.game / "dirt2.exe").wstring(), root, cache, saves}, ui.layout.game)) {
    ui.message = "Impossible de lancer le jeu.";
    return;
  }
  ui.message = "Bonne course !";
}

void PageHome(Ui& ui) {
  Title(ui, "Prêt à jouer");
  ImGui::TextColored(kDim, "ISO : %s", Narrow(ui.settings.iso.wstring()).c_str());
  ImGui::TextColored(kDim, "Jeu : %s", Narrow(ui.layout.game.wstring()).c_str());
  ImGui::TextColored(kDim, "Cache : %s", Narrow(ui.layout.cache.wstring()).c_str());
  ImGui::TextColored(kDim, "Sauvegardes : %s", Narrow(ui.layout.saves.wstring()).c_str());
  const std::string kit = ui.builder->KitVersion();
  if (!ui.settings.kit_built.empty() && ui.settings.kit_built != kit) {
    ImGui::Spacing();
    ColoredParagraph(kWarn, "Une nouvelle version du projet est installée (" + kit +
                                "). Reconstruis le jeu pour en profiter ; tes sauvegardes sont conservées.");
  }
  ImGui::Spacing();
  ImGui::Spacing();
  if (BigButton(ui, "JOUER", true, ImGui::GetContentRegionAvail().x)) PlayGame(ui);
  if (!ui.message.empty()) {
    ImGui::Spacing();
    ImGui::TextColored(kDim, "%s", ui.message.c_str());
  }
  ImGui::Spacing();
  ImGui::Separator();
  ImGui::Spacing();
  if (ImGui::Button("Reconstruire le jeu")) {
    ui.iso = ui.settings.iso;
    ui.check.reset();
    ui.checking = std::async(std::launch::async, [p = ui.iso] { return CheckIso(p); });
    ui.page = Page::kIso;
  }
  ImGui::SameLine();
  if (ImGui::Button("Changer d'ISO")) {
    ui.iso.clear();
    ui.check.reset();
    ui.page = Page::kIso;
  }
  ImGui::SameLine();
  if (ImGui::Button("Dossiers…")) ui.page = Page::kFolders;
  ImGui::SameLine();
  if (ImGui::Button("Ouvrir le dossier du jeu")) OpenWithShell(ui.layout.game.wstring());
  if (ui.layout.KitHasDlss()) {
    ImGui::Spacing();
    ImGui::TextColored(kDim, "NVIDIA DLSS : %s", ui.layout.DlssInstalled() ? "installé" : "non installé");
    ImGui::SameLine();
    if (ImGui::SmallButton("NVIDIA DLSS…")) {
      ui.dlss_from_home = true;
      ui.dlss_accepted = ui.settings.dlss == "yes";
      ui.page = Page::kDlss;
    }
  }
}

bool FolderRow(Ui& ui, const char* id, const char* label, const char* help, fs::path& value, const fs::path& fallback,
               unsigned long long needed) {
  bool changed = false;
  const fs::path shown = value.empty() ? fallback : value;
  ImGui::PushFont(ui.bold, ui.base * 1.05f);
  ImGui::TextUnformatted(label);
  ImGui::PopFont();
  ImGui::TextColored(kDim, "%s", help);
  ImGui::PushID(id);
  ImGui::TextUnformatted(Narrow(shown.wstring()).c_str());
  ImGui::SameLine();
  if (ImGui::SmallButton("Changer…")) {
    fs::path p = AskForFolder(ui.hwnd, Widen(label), shown);
    if (!p.empty()) {
      value = p;
      changed = true;
    }
  }
  if (!value.empty()) {
    ImGui::SameLine();
    if (ImGui::SmallButton("Par défaut")) {
      value.clear();
      changed = true;
    }
  }
  ImGui::PopID();
  const unsigned long long free = FreeSpace(shown);
  const bool enough = free >= needed;
  ImGui::TextColored(enough ? kDim : kBad, "Espace libre : %s (il faut %s)", FormatBytes(free).c_str(),
                     FormatBytes(needed).c_str());
  std::error_code ec;
  if (!fs::exists(shown, ec) || !IsWritable(shown)) {
    ImGui::TextColored(kDim, "%s", fs::exists(shown, ec)
                                     ? "Dossier protégé : Windows demandera une autorisation administrateur, une seule fois."
                                     : "Ce dossier sera créé (avec une autorisation administrateur si Windows l'exige).");
  }
  if (HasNonAscii(shown)) {
    ColoredParagraph(kWarn, "Ce chemin contient des accents ou des caractères spéciaux : certains outils de "
                            "compilation les gèrent mal. Préfère un chemin simple, comme C:\\Jeux\\DiRT2.");
  }
  ImGui::Spacing();
  ImGui::Spacing();
  return changed;
}

void PageFolders(Ui& ui) {
  Title(ui, "Où installer ?");
  FolderRow(ui, "game", "Dossier du jeu",
            "Le jeu, tes sauvegardes, et ce qui sert à le construire (bibliothèques Microsoft, code recompilé).",
            ui.settings.game_dir, Layout::DefaultGameDir(ui.root), 6ull * 1024 * 1024 * 1024);
  FolderRow(ui, "cache", "Dossier du cache", "Les fichiers temporaires du jeu pendant qu'il tourne (shaders…).",
            ui.settings.cache_dir, Layout::DefaultCacheDir(ui.root), 1ull * 1024 * 1024 * 1024);
  ImGui::Checkbox("Effacer les objets de compilation à la fin (libère environ 3 Go ; une reconstruction sera "
                  "plus longue)",
                  &ui.settings.clean_after);
  ImGui::Spacing();
  ImGui::Spacing();
  if (!ui.folders_error.empty()) {
    ColoredParagraph(kBad, ui.folders_error);
    ImGui::Spacing();
  }
  if (BigButton(ui, "Continuer")) {
    ui.folders_error.clear();
    const Layout next = Layout::From(ui.root, ui.settings);
    for (const auto& [dir, label] : {std::pair{next.game, "du jeu"}, std::pair{next.cache, "du cache"}}) {
      std::error_code ec;
      fs::create_directories(dir, ec);
      if (fs::is_directory(dir, ec) && IsWritable(dir)) continue;
      // Dossier protégé (Program Files…) : création et droits d'écriture accordés une fois, en administrateur.
      if (!RequestPreparedDirectory(ui.hwnd, dir)) {
        ui.folders_error = std::string("Le dossier ") + label + " n'a pas pu être préparé : " + Narrow(dir.wstring()) +
                           ". Accepte la demande d'autorisation de Windows, ou choisis un autre dossier.";
        break;
      }
    }
    if (!ui.folders_error.empty()) return;
    ui.settings.Save(ui.layout.config_file);
    ui.layout = Layout::From(ui.root, ui.settings);
    const bool ready = ui.layout.GamePresent() && !ui.settings.iso.empty();
    if (ready) {
      std::string config_error;
      WriteGameConfig(ui.layout, ui.settings.iso, config_error);
    }
    ui.page = ready ? Page::kHome : Page::kIso;
  }
}

void PageIso(Ui& ui) {
  Title(ui, "Ton exemplaire de DiRT 2");
  Paragraph(
      "Le jeu est construit sur ton PC à partir de TON disque Xbox 360 : aucun fichier du jeu n'est fourni. "
      "Choisis l'image ISO de ton disque. Elle n'est ni modifiée ni copiée, et le jeu la lira directement.");
  ImGui::Spacing();
  if (!ui.message.empty()) {
    ColoredParagraph(kWarn, ui.message);
    ImGui::Spacing();
  }
  if (ImGui::Button("Choisir l'ISO…")) {
    fs::path p = AskForIso(ui.hwnd);
    if (!p.empty()) {
      ui.iso = p;
      ui.check.reset();
      ui.accept_unknown = false;
      ui.message.clear();
      ui.checking = std::async(std::launch::async, [p] { return CheckIso(p); });
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Retour")) {
    ui.page = (ui.layout.GamePresent() && !ui.settings.iso.empty()) ? Page::kHome : Page::kFolders;
  }
  if (!ui.iso.empty()) {
    ImGui::Spacing();
    ImGui::TextColored(kDim, "%s", Narrow(ui.iso.wstring()).c_str());
  }
  if (ui.checking.valid() && ui.checking.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    ui.check = ui.checking.get();
  }
  ImGui::Spacing();
  if (ui.checking.valid()) {
    ImGui::TextColored(kDim, "Lecture du disque…");
    return;
  }
  if (!ui.check) return;
  const IsoCheck& c = *ui.check;
  if (!c.ok) {
    ColoredParagraph(kBad, c.error);
    return;
  }
  if (c.game.known) {
    ColoredParagraph(kGood, std::string("Version reconnue : ") + c.game.known->label);
  } else {
    ColoredParagraph(kWarn,
                     "C'est bien DiRT 2, mais cette version n'a pas encore été testée (empreinte " +
                         c.game.sha1.substr(0, 12) +
                         "…). La construction peut échouer, et pour jouer à deux il faut la même version.");
    ImGui::Checkbox("Continuer quand même", &ui.accept_unknown);
  }
  ImGui::Spacing();
  ImGui::Spacing();
  ImGui::BeginDisabled(!c.game.known && !ui.accept_unknown);
  if (BigButton(ui, "Continuer")) GoAfterIso(ui);
  ImGui::EndDisabled();
}

void PageDlss(Ui& ui) {
  Title(ui, "NVIDIA DLSS (facultatif)");
  Paragraph(
      "Sur les cartes NVIDIA GeForce RTX, NVIDIA DLSS lisse les bords de l'image (mode DLAA), à activer "
      "ensuite dans le menu du jeu (F10, onglet Upscaling). Les autres cartes n'en ont pas besoin : choisis "
      "« Continuer sans DLSS ».");
  ImGui::Spacing();
  Paragraph(
      "Les fichiers de NVIDIA ne sont pas fournis avec le projet : ils sont téléchargés depuis le dépôt "
      "officiel de NVIDIA (environ 60 Mo), puis vérifiés. Ils sont soumis à la licence de NVIDIA, et non à "
      "celle du projet. Lis-la avant de l'accepter :");
  ImGui::Spacing();
  if (ImGui::Button("Lire la licence de NVIDIA")) OpenWithShell(dlss::kLicenseUrl);
  ImGui::Spacing();
  ImGui::Checkbox("J'ai lu la licence de NVIDIA (NVIDIA RTX SDKs License) et je l'accepte", &ui.dlss_accepted);
  ImGui::Spacing();
  ImGui::Spacing();
  ImGui::BeginDisabled(!ui.dlss_accepted);
  if (BigButton(ui, ui.dlss_from_home ? "Installer DLSS" : "Installer DLSS et continuer")) ChooseDlss(ui, true);
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button(ui.dlss_from_home ? "Retirer DLSS" : "Continuer sans DLSS",
                    ImVec2(0, ImGui::GetFontSize() * 2.5f))) {
    ChooseDlss(ui, false);
  }
  ImGui::SameLine();
  if (ImGui::Button("Retour", ImVec2(0, ImGui::GetFontSize() * 2.5f))) {
    ui.page = ui.dlss_from_home ? Page::kHome : Page::kIso;
  }
  ImGui::Spacing();
  ImGui::TextColored(kDim, "NVIDIA, GeForce RTX et DLSS sont des marques de NVIDIA Corporation.");
}

void PageLicense(Ui& ui) {
  Title(ui, "Bibliothèques Microsoft");
  Paragraph(
      "Pour compiler le jeu, il faut les bibliothèques C++ et le SDK Windows de Microsoft. Elles ne peuvent pas "
      "être fournies avec le projet : elles vont être téléchargées directement depuis les serveurs de Microsoft "
      "(environ 1,5 Go), une seule fois.");
  ImGui::Spacing();
  Paragraph("Ce téléchargement est soumis à la licence de Microsoft. Lis-la avant de l'accepter :");
  ImGui::Spacing();
  if (ImGui::Button("Lire la licence de Microsoft")) OpenWithShell(kLicenseUrl);
  ImGui::Spacing();
  ColoredParagraph(kWarn,
                   "Tu vas construire ta propre copie de DiRT 2, à partir de ton disque, sur ton PC et pour ton "
                   "usage personnel. Tu en es seul responsable ; le projet ne fournit aucun fichier du jeu.");
  ImGui::Spacing();
  ImGui::Checkbox("J'ai lu la licence de Microsoft, je l'accepte, et je construis ma copie sous ma responsabilité",
                  &ui.license_accepted);
  ImGui::Spacing();
  ImGui::Spacing();
  ImGui::BeginDisabled(!ui.license_accepted);
  if (BigButton(ui, "Lancer la construction")) StartBuild(ui);
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (ImGui::Button("Retour", ImVec2(0, ImGui::GetFontSize() * 2.5f))) ui.page = Page::kIso;
}

void PageBuild(Ui& ui) {
  const auto s = ui.builder->GetSnapshot();
  const float t = float(ImGui::GetTime());
  if (!s.finished) {
    Title(ui, "Construction du jeu");
    Paragraph("Compte 10 à 30 minutes selon ton processeur. Tu peux réduire la fenêtre, mais ne la ferme pas.");
  } else if (s.succeeded) {
    Title(ui, "Le jeu est prêt !");
  } else if (s.cancelled) {
    Title(ui, "Construction annulée");
  } else {
    Title(ui, "La construction a échoué");
  }
  ImGui::Spacing();

  for (int i = 0; i < int(StepId::kCount); ++i) {
    StepMarker(s.steps[i], t);
    const bool active = s.steps[i] == StepState::kRunning;
    const char* skipped = "";
    if (s.steps[i] == StepState::kSkipped) {
      skipped = StepId(i) == StepId::kMsvc ? " (déjà présentes)" : " (sans objet)";
    } else if (s.steps[i] == StepState::kFailed && StepId(i) == StepId::kDlss) {
      skipped = " (échec : le jeu sera construit sans DLSS)";
    }
    ImGui::TextColored(active ? ImVec4(1, 1, 1, 1) : (s.steps[i] == StepState::kPending ? kDim : ImVec4(0.85f, 0.86f, 0.88f, 1)),
                       "%s%s", StepTitle(StepId(i)), skipped);
  }
  ImGui::Spacing();

  if (!s.finished) {
    const float progress = s.progress >= 0 ? s.progress : std::fmod(t * 0.35f, 1.0f);
    char overlay[64];
    if (s.progress >= 0) std::snprintf(overlay, sizeof overlay, "%d %%", int(s.progress * 100));
    ImGui::ProgressBar(progress, ImVec2(-1, 0), s.progress >= 0 ? overlay : "");
    ImGui::TextColored(kDim, "%s — %s", FormatDuration(s.elapsed_seconds).c_str(), s.status.c_str());
  } else if (s.succeeded) {
    ColoredParagraph(kGood, "Construit en " + FormatDuration(s.elapsed_seconds) + ".");
  } else if (!s.error.empty()) {
    ColoredParagraph(kBad, s.error);
  }
  ImGui::Spacing();

  if (s.finished && s.succeeded) {
    ui.settings = Settings::Load(ui.layout.config_file);
    ui.layout = Layout::From(ui.root, ui.settings);
    if (BigButton(ui, "JOUER", true, ImGui::GetContentRegionAvail().x * 0.5f)) PlayGame(ui);
    ImGui::SameLine();
    if (ImGui::Button("Accueil", ImVec2(0, ImGui::GetFontSize() * 2.5f))) ui.page = Page::kHome;
  } else if (s.finished) {
    if (BigButton(ui, "Réessayer")) {
      if (ui.dlss_from_home) {
        ui.builder->StartDlssOnly(ui.settings);
      } else {
        StartBuild(ui);
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Ouvrir le journal", ImVec2(0, ImGui::GetFontSize() * 2.5f)))
      OpenWithShell(ui.layout.log_file.wstring());
    ImGui::SameLine();
    if (ImGui::Button("Retour", ImVec2(0, ImGui::GetFontSize() * 2.5f))) ui.page = Page::kIso;
  } else {
    if (ImGui::Button("Annuler")) ui.builder->Cancel();
  }

  ImGui::Spacing();
  if (ImGui::CollapsingHeader("Détails", s.finished && !s.succeeded ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
    ImGui::BeginChild("log", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImGuiListClipper clipper;
    clipper.Begin(int(s.log.size()));
    while (clipper.Step()) {
      for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) ImGui::TextUnformatted(s.log[i].c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 5) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
  }
}

void Draw(Ui& ui) {
  const ImGuiViewport* vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(vp->WorkPos);
  ImGui::SetNextWindowSize(vp->WorkSize);
  ImGui::Begin("##main", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);

  ImGui::PushFont(ui.bold, ui.base * 2.2f);
  ImGui::TextColored(kAccent, "DiRT 2");
  ImGui::SameLine();
  ImGui::TextUnformatted("Recomp");
  ImGui::PopFont();
  ImGui::TextColored(kDim, "Projet de fans non officiel — kit %s", ui.builder->KitVersion().c_str());
  ImGui::Separator();
  ImGui::Spacing();

  if (!ui.kit_missing.empty()) {
    Title(ui, "Installation incomplète");
    ColoredParagraph(kBad, "Fichier manquant : " + ui.kit_missing +
                               ". Décompresse à nouveau tout le .zip dans un dossier, puis relance DiRT2Recomp.exe.");
  } else {
    switch (ui.page) {
      case Page::kHome: PageHome(ui); break;
      case Page::kFolders: PageFolders(ui); break;
      case Page::kIso: PageIso(ui); break;
      case Page::kDlss: PageDlss(ui); break;
      case Page::kLicense: PageLicense(ui); break;
      case Page::kBuild: PageBuild(ui); break;
    }
  }
  ImGui::End();
}

void ApplyStyle(float scale) {
  ImGuiStyle& st = ImGui::GetStyle();
  ImGui::StyleColorsDark(&st);
  st.WindowPadding = ImVec2(28, 22);
  st.FramePadding = ImVec2(14, 8);
  st.ItemSpacing = ImVec2(10, 9);
  st.FrameRounding = 6;
  st.GrabRounding = 6;
  st.ChildRounding = 6;
  st.WindowRounding = 0;
  ImVec4* c = st.Colors;
  c[ImGuiCol_WindowBg] = ImVec4(0.09f, 0.10f, 0.11f, 1);
  c[ImGuiCol_ChildBg] = ImVec4(0.06f, 0.065f, 0.07f, 1);
  c[ImGuiCol_Button] = ImVec4(0.20f, 0.21f, 0.23f, 1);
  c[ImGuiCol_ButtonHovered] = ImVec4(0.27f, 0.28f, 0.31f, 1);
  c[ImGuiCol_ButtonActive] = ImVec4(0.16f, 0.17f, 0.19f, 1);
  c[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.17f, 0.19f, 1);
  c[ImGuiCol_CheckMark] = kAccent;
  c[ImGuiCol_PlotHistogram] = kAccent;
  c[ImGuiCol_Header] = ImVec4(0.16f, 0.17f, 0.19f, 1);
  c[ImGuiCol_HeaderHovered] = ImVec4(0.22f, 0.23f, 0.26f, 1);
  c[ImGuiCol_Separator] = ImVec4(0.22f, 0.23f, 0.26f, 1);
  st.ScaleAllSizes(scale);
  st.FontScaleDpi = scale;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  // Mode administrateur à usage unique : préparer un dossier protégé, puis quitter.
  {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 3 && std::wstring(argv[1]) == L"--prepare-dir") {
      const int code = PrepareDirectoryElevated(argv[2]);
      LocalFree(argv);
      return code;
    }
    if (argv) LocalFree(argv);
  }
  ImGui_ImplWin32_EnableDpiAwareness();
  const float scale = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));

  WNDCLASSEXW wc{sizeof wc, CS_CLASSDC, WndProc, 0, 0, instance, nullptr, LoadCursorW(nullptr, IDC_ARROW),
                 nullptr, nullptr, L"DiRT2Recomp", nullptr};
  wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
  RegisterClassExW(&wc);
  HWND hwnd = CreateWindowW(wc.lpszClassName, L"DiRT 2 Recomp", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                            int(880 * scale), int(680 * scale), nullptr, nullptr, instance, nullptr);
  if (!CreateDevice(hwnd)) {
    CleanupDevice();
    MessageBoxW(nullptr, L"DirectX 11 est indisponible sur ce PC.", L"DiRT 2 Recomp", MB_ICONERROR);
    return 1;
  }
  ShowWindow(hwnd, SW_SHOWDEFAULT);
  UpdateWindow(hwnd);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ApplyStyle(scale);

  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  Ui ui;
  ui.hwnd = hwnd;
  ui.root = ExecutableDirectory();
  ui.layout = Layout::From(ui.root, Settings::Load(Layout::ConfigFile(ui.root)));
  wchar_t windows[MAX_PATH] = L"C:\\Windows";
  GetWindowsDirectoryW(windows, MAX_PATH);
  const fs::path fonts = fs::path(windows) / "Fonts";
  ImFont* regular = nullptr;
  if (fs::exists(fonts / "segoeui.ttf")) regular = io.Fonts->AddFontFromFileTTF((fonts / "segoeui.ttf").string().c_str(), ui.base);
  if (!regular) io.Fonts->AddFontDefault();
  if (fs::exists(fonts / "segoeuib.ttf")) ui.bold = io.Fonts->AddFontFromFileTTF((fonts / "segoeuib.ttf").string().c_str(), ui.base);
  if (!ui.bold) ui.bold = regular;

  ImGui_ImplWin32_Init(hwnd);
  ImGui_ImplDX11_Init(g_device, g_context);

  Builder builder(ui.layout);
  ui.builder = &builder;
  ui.settings = Settings::Load(ui.layout.config_file);
  if (ui.layout.KitPresent(ui.kit_missing)) ui.kit_missing.clear();
  if (ui.layout.GamePresent() && !ui.settings.iso.empty()) {
    ui.page = Page::kHome;
  } else if (!fs::exists(ui.layout.config_file)) {
    ui.page = Page::kFolders;  // premier lancement : choisir les dossiers d'abord
  }

  bool done = false;
  while (!done) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
      if (msg.message == WM_QUIT) done = true;
    }
    if (done) break;
    if (IsIconic(hwnd)) {
      Sleep(50);
      continue;
    }
    if (g_resize_w != 0 && g_resize_h != 0) {
      CleanupRenderTarget();
      g_swap->ResizeBuffers(0, g_resize_w, g_resize_h, DXGI_FORMAT_UNKNOWN, 0);
      g_resize_w = g_resize_h = 0;
      CreateRenderTarget();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    Draw(ui);
    ImGui::Render();
    const float clear[4] = {0.09f, 0.10f, 0.11f, 1.0f};
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_context->ClearRenderTargetView(g_rtv, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_swap->Present(1, 0);
  }

  if (builder.Running()) builder.Cancel();
  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
  CleanupDevice();
  CoUninitialize();
  DestroyWindow(hwnd);
  UnregisterClassW(wc.lpszClassName, wc.hInstance);
  return 0;
}

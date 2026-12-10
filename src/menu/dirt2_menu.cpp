// dirt2 - Menu en surimpression (F10, ou Back + Start à la manette)

#include "menu/dirt2_menu.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <string_view>
#include <vector>

#include <imgui.h>

#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/input_keys.h>
#include <rex/path_settings.h>
#include <rex/settings_registry.h>

namespace dirt2 {
namespace {

using namespace std::chrono_literals;

// --- Palette -------------------------------------------------------------------------------
// Ambiance « rallye » : fond anthracite, accents ambre et orange, angles vifs.

constexpr ImU32 Rgba(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }

const ImVec4 kBackground = ImVec4(0.07f, 0.07f, 0.08f, 0.96f);
const ImVec4 kPanel = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
const ImVec4 kPanelHover = ImVec4(0.20f, 0.18f, 0.15f, 1.00f);
const ImVec4 kAmber = ImVec4(0.96f, 0.66f, 0.05f, 1.00f);
const ImVec4 kAmberDim = ImVec4(0.96f, 0.66f, 0.05f, 0.55f);
const ImVec4 kOrange = ImVec4(0.91f, 0.35f, 0.05f, 1.00f);
const ImVec4 kText = ImVec4(0.95f, 0.95f, 0.93f, 1.00f);
const ImVec4 kTextDim = ImVec4(0.62f, 0.62f, 0.60f, 1.00f);
const ImVec4 kInk = ImVec4(0.06f, 0.06f, 0.06f, 1.00f);

class StyleScope {
 public:
  explicit StyleScope(float scale) {
    auto color = [this](ImGuiCol idx, const ImVec4& value) {
      ImGui::PushStyleColor(idx, value);
      ++colors_;
    };
    auto var = [this](ImGuiStyleVar idx, auto value) {
      ImGui::PushStyleVar(idx, value);
      ++vars_;
    };
    color(ImGuiCol_WindowBg, kBackground);
    color(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    color(ImGuiCol_PopupBg, kPanel);
    color(ImGuiCol_Border, ImVec4(0.96f, 0.66f, 0.05f, 0.35f));
    color(ImGuiCol_Text, kText);
    color(ImGuiCol_TextDisabled, kTextDim);
    color(ImGuiCol_FrameBg, kPanel);
    color(ImGuiCol_FrameBgHovered, kPanelHover);
    color(ImGuiCol_FrameBgActive, kPanelHover);
    color(ImGuiCol_Button, kPanel);
    color(ImGuiCol_ButtonHovered, kOrange);
    color(ImGuiCol_ButtonActive, kAmber);
    color(ImGuiCol_Header, kPanelHover);
    color(ImGuiCol_HeaderHovered, kOrange);
    color(ImGuiCol_HeaderActive, kAmber);
    color(ImGuiCol_CheckMark, kAmber);
    color(ImGuiCol_SliderGrab, kAmber);
    color(ImGuiCol_SliderGrabActive, kOrange);
    color(ImGuiCol_NavCursor, kAmber);
    color(ImGuiCol_Separator, ImVec4(1, 1, 1, 0.08f));
    color(ImGuiCol_ScrollbarGrab, kAmberDim);
    var(ImGuiStyleVar_WindowRounding, 0.0f);
    var(ImGuiStyleVar_FrameRounding, 0.0f);
    var(ImGuiStyleVar_PopupRounding, 0.0f);
    var(ImGuiStyleVar_GrabRounding, 0.0f);
    var(ImGuiStyleVar_WindowBorderSize, 1.0f);
    var(ImGuiStyleVar_FramePadding, ImVec2(12.0f * scale, 7.0f * scale));
    var(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f * scale, 9.0f * scale));
    var(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
  }
  ~StyleScope() {
    ImGui::PopStyleVar(vars_);
    ImGui::PopStyleColor(colors_);
  }

 private:
  int colors_ = 0;
  int vars_ = 0;
};

// --- Données des réglages ------------------------------------------------------------------

struct Choice {
  const char* label;
  const char* value;
};

constexpr std::array kLanguages = {
    Choice{"Automatique (langue de Windows)", "auto"},
    Choice{"Français", "fr"},
    Choice{"English", "en"},
    Choice{"Deutsch", "de"},
    Choice{"Español", "es"},
    Choice{"Italiano", "it"},
};

constexpr std::array kWindowSizes = {
    Choice{"1280 x 720", "1280x720"},   Choice{"1600 x 900", "1600x900"},
    Choice{"1920 x 1080", "1920x1080"}, Choice{"2560 x 1440", "2560x1440"},
    Choice{"3440 x 1440", "3440x1440"}, Choice{"3840 x 2160", "3840x2160"},
};

constexpr std::array kFrameGeneration = {
    Choice{"Désactivée", "off"},
    Choice{"AMD FSR Frame Generation", "fsr"},
};

constexpr std::array kEffects = {
    Choice{"Bilinéaire (d'origine)", "bilinear"},
    Choice{"AMD FidelityFX CAS", "cas"},
    Choice{"AMD FidelityFX FSR 1", "fsr"},
};


constexpr std::array kFrameLimits = {
    Choice{"Aucune", "0"},     Choice{"30 images/s", "30"},   Choice{"60 images/s", "60"},
    Choice{"120 images/s", "120"}, Choice{"144 images/s", "144"}, Choice{"165 images/s", "165"},
    Choice{"240 images/s", "240"},
};

enum class Tab { kDisplay, kUpscaling, kPerformance, kLanguage, kCount };
constexpr std::array<const char*, static_cast<size_t>(Tab::kCount)> kTabNames = {
    "AFFICHAGE", "UPSCALING", "PERFORMANCES", "LANGUE"};

// Boutons de la manette relayés à ImGui pour la navigation.
struct PadKeyMap {
  rex::u16 button;
  ImGuiKey key;
};
constexpr std::array kPadKeys = {
    PadKeyMap{rex::hid::kPadDPadUp, ImGuiKey_GamepadDpadUp},
    PadKeyMap{rex::hid::kPadDPadDown, ImGuiKey_GamepadDpadDown},
    PadKeyMap{rex::hid::kPadDPadLeft, ImGuiKey_GamepadDpadLeft},
    PadKeyMap{rex::hid::kPadDPadRight, ImGuiKey_GamepadDpadRight},
    PadKeyMap{rex::hid::kPadA, ImGuiKey_GamepadFaceDown},
    PadKeyMap{rex::hid::kPadB, ImGuiKey_GamepadFaceRight},
    PadKeyMap{rex::hid::kPadX, ImGuiKey_GamepadFaceLeft},
    PadKeyMap{rex::hid::kPadY, ImGuiKey_GamepadFaceUp},
};

constexpr rex::u16 kMenuChord = rex::hid::kPadBack | rex::hid::kPadStart;

/** Combine les manettes des quatre joueurs : n'importe laquelle pilote le menu. */
rex::hid::PadState ReadAllPads(rex::hid::IInputSystem& input, bool ui_blocked) {
  rex::hid::PadState merged;
  for (rex::u32 user = 0; user < rex::hid::IInputSystem::kMaxUsers; ++user) {
    rex::hid::PadState state;
    if (ui_blocked) {
      auto reading = input.GetUIState(user);
      if (!reading) continue;
      state = *reading;
    } else {
      auto reading = input.GetState(user);
      if (!reading) continue;
      state = reading->state;
    }
    merged.buttons |= state.buttons;
    if (std::abs(state.thumb_lx) > std::abs(merged.thumb_lx)) merged.thumb_lx = state.thumb_lx;
    if (std::abs(state.thumb_ly) > std::abs(merged.thumb_ly)) merged.thumb_ly = state.thumb_ly;
  }
  return merged;
}

// --- Le menu -------------------------------------------------------------------------------

class MenuContext;
MenuContext* g_context = nullptr;

/**
 * Dernier état des manettes, écrit par le fil de surveillance et lu par le menu.
 *
 * Le menu ne lit jamais les manettes lui-même : il est dessiné sur le fil de l'interface, et la
 * lecture des manettes peut attendre ce même fil pendant qu'un fil du jeu tient le verrou des
 * manettes. Le jeu se figeait.
 */
struct PadSnapshot {
  std::atomic<rex::u16> buttons{0};
  std::atomic<rex::i16> thumb_lx{0};
  std::atomic<rex::i16> thumb_ly{0};
};

/** Ce dont le menu a besoin, partagé avec la fabrique de l'overlay (pointeur de fonction). */
class MenuContext {
 public:
  rex::ui::IUISystem& ui;
  rex::ISettingsRegistry& settings;
  std::function<void()> request_restart;
  PadSnapshot pad;
};

class MenuDialog final : public rex::ui::DialogBase {
 public:
  explicit MenuDialog(MenuContext& context) : ctx_(context) {}

  bool WantsExclusiveInput() const override { return true; }

  void OnShow() override {
    status_.clear();
    close_requested_ = false;
    focus_pending_ = true;
    previous_buttons_ = kMenuChord;  // Ignore la combinaison qui vient d'ouvrir le menu.
  }

  bool Draw(ImGuiIO& io) override {
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    FeedPad(io);

    const ImVec2 display = io.DisplaySize;
    scale_ = std::clamp(display.y / 1080.0f, 1.0f, 2.5f);
    StyleScope style(scale_);
    const ImVec2 size(std::min(S(820.0f), display.x * 0.92f), std::min(S(600.0f), display.y * 0.90f));
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    // Le focus n'est donné qu'à l'ouverture : le redonner à chaque image refermait les listes
    // déroulantes et remettait la navigation à zéro.
    if (focus_pending_) {
      ImGui::SetNextWindowFocus();
      focus_pending_ = false;
    }
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoScrollWithMouse;
    const bool open = ImGui::Begin("##dirt2_menu", nullptr, kFlags);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * scale_ * 1.15f);
    if (open) {
      DrawHeader();
      DrawTabs();
      const float footer_height = S(86.0f);
      ImGui::SetCursorPosX(S(28.0f));
      ImGui::BeginChild("##content", ImVec2(size.x - S(56.0f), -footer_height),
                        ImGuiChildFlags_NavFlattened);
      switch (tab_) {
        case Tab::kDisplay: DrawDisplay(io); break;
        case Tab::kUpscaling: DrawUpscaling(io); break;
        case Tab::kPerformance: DrawPerformance(); break;
        case Tab::kLanguage: DrawLanguage(); break;
        default: break;
      }
      ImGui::EndChild();
      DrawFooter();
    }
    ImGui::PopFont();
    ImGui::End();

    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
        (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) && !ImGui::IsAnyItemActive() &&
         !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))) {
      close_requested_ = true;
    }
    if (close_requested_) {
      ReleasePadKeys(io);
      return false;
    }
    return true;
  }

 private:
  float S(float pixels) const { return pixels * scale_; }

  // --- Manette -----------------------------------------------------------------------------

  void FeedPad(ImGuiIO& io) {
    rex::hid::PadState pad;
    pad.buttons = ctx_.pad.buttons.load(std::memory_order_relaxed);
    pad.thumb_lx = ctx_.pad.thumb_lx.load(std::memory_order_relaxed);
    pad.thumb_ly = ctx_.pad.thumb_ly.load(std::memory_order_relaxed);
    const rex::u16 pressed = static_cast<rex::u16>(pad.buttons & ~previous_buttons_);
    for (const PadKeyMap& map : kPadKeys) {
      io.AddKeyEvent(map.key, (pad.buttons & map.button) != 0);
    }
    constexpr float kDead = 9000.0f;
    auto axis = [&](ImGuiKey negative, ImGuiKey positive, rex::i16 value) {
      const float v = std::clamp((std::abs(value) - kDead) / (32767.0f - kDead), 0.0f, 1.0f);
      io.AddKeyAnalogEvent(negative, value < 0 && v > 0, value < 0 ? v : 0.0f);
      io.AddKeyAnalogEvent(positive, value > 0 && v > 0, value > 0 ? v : 0.0f);
    };
    axis(ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight, pad.thumb_lx);
    axis(ImGuiKey_GamepadLStickDown, ImGuiKey_GamepadLStickUp, pad.thumb_ly);

    // LB / RB : onglet précédent / suivant.
    const int count = static_cast<int>(Tab::kCount);
    if (pressed & rex::hid::kPadLeftShoulder) {
      tab_ = static_cast<Tab>((static_cast<int>(tab_) + count - 1) % count);
    }
    if (pressed & rex::hid::kPadRightShoulder) {
      tab_ = static_cast<Tab>((static_cast<int>(tab_) + 1) % count);
    }
    if ((pad.buttons & kMenuChord) == kMenuChord && (previous_buttons_ & kMenuChord) != kMenuChord) {
      close_requested_ = true;
    }
    previous_buttons_ = pad.buttons;
  }

  void ReleasePadKeys(ImGuiIO& io) {
    for (const PadKeyMap& map : kPadKeys) io.AddKeyEvent(map.key, false);
    for (ImGuiKey key : {ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight,
                         ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown}) {
      io.AddKeyAnalogEvent(key, false, 0.0f);
    }
  }

  // --- Lecture et écriture des réglages ----------------------------------------------------

  std::string Get(std::string_view name) const {
    auto setting = ctx_.settings.Find(name);
    return setting ? (*setting)->GetText() : std::string();
  }

  int trace_requests_ = 0;

  void Set(std::string_view name, std::string_view value) {
    if (auto result = ctx_.settings.SetText(name, value); !result) {
      status_ = std::format("Impossible de changer {} : {}", name, result.error().message);
      status_error_ = true;
    }
  }

  bool GetBool(std::string_view name) const { return Get(name) == "true"; }
  void SetBool(std::string_view name, bool value) { Set(name, value ? "true" : "false"); }

  int GetInt(std::string_view name, int fallback) const {
    const std::string text = Get(name);
    int value = fallback;
    std::sscanf(text.c_str(), "%d", &value);
    return value;
  }

  float GetFloat(std::string_view name, float fallback) const {
    const std::string text = Get(name);
    float value = fallback;
    std::sscanf(text.c_str(), "%f", &value);
    return value;
  }

  // --- Mise en page ------------------------------------------------------------------------

  void DrawHeader() {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    // Bandeau : bloc ambre en biais, puis deux fines bandes orange.
    const float h = S(74.0f);
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + h), Rgba(18, 18, 20));
    draw->AddQuadFilled(ImVec2(origin.x, origin.y), ImVec2(origin.x + S(22.0f), origin.y),
                        ImVec2(origin.x + S(8.0f), origin.y + h), ImVec2(origin.x, origin.y + h),
                        ImGui::GetColorU32(kAmber));
    for (int i = 0; i < 2; ++i) {
      const float x = origin.x + S(30.0f + i * 12.0f);
      draw->AddQuadFilled(ImVec2(x, origin.y), ImVec2(x + S(6.0f), origin.y),
                          ImVec2(x - S(8.0f), origin.y + h), ImVec2(x - S(14.0f), origin.y + h),
                          ImGui::GetColorU32(kOrange));
    }
    draw->AddLine(ImVec2(origin.x, origin.y + h), ImVec2(origin.x + width, origin.y + h),
                  ImGui::GetColorU32(kAmber), S(2.0f));

    // La police intégrée n'a pas de majuscules accentuées : titres sans accent.
    ImGui::SetCursorPos(ImVec2(S(64.0f), S(10.0f)));
    ImGui::PushFont(nullptr, ImGui::GetFontSize() * 1.9f);
    ImGui::TextColored(kText, "REGLAGES");
    ImGui::PopFont();
    ImGui::SetCursorPos(ImVec2(S(66.0f), S(48.0f)));
    ImGui::TextColored(kTextDim, "DiRT 2 PC  -  recompilation");
    ImGui::SetCursorPosY(S(90.0f));
  }

  void DrawTabs() {
    const float spacing = S(6.0f);
    const float available = ImGui::GetWindowWidth() - S(56.0f);
    const float tab_width = (available - spacing * (kTabNames.size() - 1)) / kTabNames.size();
    ImGui::SetCursorPosX(S(28.0f));
    for (size_t i = 0; i < kTabNames.size(); ++i) {
      const bool active = static_cast<size_t>(tab_) == i;
      if (i) ImGui::SameLine(0.0f, spacing);
      ImGui::PushStyleColor(ImGuiCol_Button, active ? kAmber : kPanel);
      ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? kAmber : kPanelHover);
      ImGui::PushStyleColor(ImGuiCol_Text, active ? kInk : kTextDim);
      if (ImGui::Button(kTabNames[i], ImVec2(tab_width, S(34.0f)))) {
        tab_ = static_cast<Tab>(i);
      }
      ImGui::PopStyleColor(3);
    }
    ImGui::SetCursorPosX(S(28.0f));
    ImGui::TextColored(kTextDim, "LB / RB : changer d'onglet");
    ImGui::Spacing();
  }

  /** Ligne « libellé à gauche, commande à droite ». Renvoie la largeur de la commande. */
  float Row(const char* label, const char* help = nullptr) {
    const float full = ImGui::GetContentRegionAvail().x;
    const float column = full * 0.46f;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (help && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", help);
    ImGui::SameLine(column);
    return full - column;
  }

  void Section(const char* title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kAmber);
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::Separator();
  }

  void Note(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kTextDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
  }

  template <size_t N>
  void ChoiceRow(const char* label, const char* id, const std::array<Choice, N>& choices,
                 std::string_view setting, const char* help = nullptr) {
    const std::string current = Get(setting);
    size_t index = N;
    for (size_t i = 0; i < N; ++i) {
      if (current == choices[i].value) index = i;
    }
    ImGui::SetNextItemWidth(Row(label, help));
    const char* preview = index < N ? choices[index].label : current.c_str();
    if (ImGui::BeginCombo(id, preview)) {
      for (size_t i = 0; i < N; ++i) {
        if (ImGui::Selectable(choices[i].label, i == index)) Set(setting, choices[i].value);
        if (i == index) ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }
  }

  void CheckRow(const char* label, const char* id, std::string_view setting,
                const char* help = nullptr) {
    Row(label, help);
    bool value = GetBool(setting);
    if (ImGui::Checkbox(id, &value)) SetBool(setting, value);
  }

  // --- Onglets -----------------------------------------------------------------------------

  void DrawDisplay(const ImGuiIO& io) {
    Section("Fenêtre");
    const bool fullscreen = GetBool("ui.fullscreen");
    const bool exclusive = GetBool("ui.fullscreen_exclusive");
    int mode = !fullscreen ? 2 : (exclusive ? 1 : 0);
    constexpr const char* kModes[] = {"Plein écran (sans bordure)", "Plein écran exclusif",
                                      "Fenêtré"};
    ImGui::SetNextItemWidth(Row("Mode d'affichage"));
    if (ImGui::Combo("##mode", &mode, kModes, IM_ARRAYSIZE(kModes))) {
      SetBool("ui.fullscreen", mode != 2);
      SetBool("ui.fullscreen_exclusive", mode == 1);
    }
    if (mode == 2) {
      const std::string current =
          std::format("{}x{}", GetInt("ui.window_width", 0), GetInt("ui.window_height", 0));
      size_t index = kWindowSizes.size();
      for (size_t i = 0; i < kWindowSizes.size(); ++i) {
        if (current == kWindowSizes[i].value) index = i;
      }
      ImGui::SetNextItemWidth(Row("Taille de la fenêtre"));
      if (ImGui::BeginCombo("##window_size",
                            index < kWindowSizes.size() ? kWindowSizes[index].label : "Personnalisée")) {
        for (size_t i = 0; i < kWindowSizes.size(); ++i) {
          if (ImGui::Selectable(kWindowSizes[i].label, i == index)) {
            int w = 0, h = 0;
            std::sscanf(kWindowSizes[i].value, "%dx%d", &w, &h);
            Set("ui.window_width", std::to_string(w));
            Set("ui.window_height", std::to_string(h));
          }
        }
        ImGui::EndCombo();
      }
    }

    Section("Rendu");
    const int base_w = GetInt("ui.video_mode_width", 1280);
    const int base_h = GetInt("ui.video_mode_height", 720);
    int scale = std::clamp(GetInt("gpu.resolution_scale_x", 1), 1, 4);
    std::array<std::string, 4> labels;
    for (int i = 0; i < 4; ++i) {
      labels[i] = std::format("{}x  -  {} x {}{}", i + 1, base_w * (i + 1), base_h * (i + 1),
                              i == 0 ? "  (d'origine)" : "");
    }
    ImGui::SetNextItemWidth(Row("Résolution de rendu", "Taille à laquelle le jeu dessine l'image."));
    if (ImGui::BeginCombo("##render_scale", labels[scale - 1].c_str())) {
      for (int i = 0; i < 4; ++i) {
        if (ImGui::Selectable(labels[i].c_str(), scale == i + 1)) {
          Set("gpu.resolution_scale_x", std::to_string(i + 1));
          Set("gpu.resolution_scale_y", std::to_string(i + 1));
        }
      }
      ImGui::EndCombo();
    }
    CheckRow("Bandes noires (garder le 16:9)", "##letterbox", "gpu.xenos.present_letterbox");
    Note(std::format("Taille de l'écran : {:.0f} x {:.0f}. La résolution de rendu s'applique au prochain "
                     "lancement. Le vrai ultrawide (image élargie) arrivera avec la phase 3.",
                     io.DisplaySize.x * io.DisplayFramebufferScale.x,
                     io.DisplaySize.y * io.DisplayFramebufferScale.y));
  }

  // Une seule liste de méthodes : celles du présentateur (bilinéaire, CAS, FSR 1) et NVIDIA DLSS,
  // proposé seulement là où il fonctionne (le pilote D3D12 écrit gpu.d3d12.dlss_status).
  void DrawUpscaling(const ImGuiIO& io) {
    const std::string dlss_status = Get("gpu.d3d12.dlss_status");
    const bool dlss_available = dlss_status == "available";
    // Un ancien réglage « dlaa » (v0.2.2) passe à Super Resolution, qui le couvre.
    if (dlss_available && Get("gpu.d3d12.dlss") == "dlaa") Set("gpu.d3d12.dlss", "upscale");
    const bool dlss_on = dlss_available && Get("gpu.d3d12.dlss") == "upscale";
    const std::string effect = Get("gpu.xenos.present_effect");

    Section("Méthode");
    const char* kDlssLabel = "NVIDIA DLSS Super Resolution";
    const char* preview = kDlssLabel;
    if (!dlss_on) {
      preview = effect.c_str();
      for (const Choice& choice : kEffects) {
        if (effect == choice.value) preview = choice.label;
      }
    }
    ImGui::SetNextItemWidth(Row("Upscaling", "S'applique tout de suite. FSR, CAS et DLSS "
                                             "demandent le rendu Direct3D 12."));
    if (ImGui::BeginCombo("##upscaler", preview)) {
      for (const Choice& choice : kEffects) {
        const bool selected = !dlss_on && effect == choice.value;
        if (ImGui::Selectable(choice.label, selected)) {
          Set("gpu.d3d12.dlss", "off");
          Set("gpu.xenos.present_effect", choice.value);
        }
        if (selected) ImGui::SetItemDefaultFocus();
      }
      if (dlss_available) {
        if (ImGui::Selectable(kDlssLabel, dlss_on)) {
          // DLSS sort à la taille de l'écran : le présentateur n'a plus rien à agrandir.
          Set("gpu.xenos.present_effect", "bilinear");
          Set("gpu.d3d12.dlss", "upscale");
        }
        if (dlss_on) ImGui::SetItemDefaultFocus();
      }
      ImGui::EndCombo();
    }

    const int scale = std::clamp(GetInt("gpu.resolution_scale_x", 1), 1, 8);
    const float render_h = static_cast<float>(GetInt("ui.video_mode_height", 720) * scale);
    const float screen_h = io.DisplaySize.y * io.DisplayFramebufferScale.y;

    if (dlss_on) {
      DrawDlss(render_h, screen_h);
    } else if (effect == "cas") {
      Section("CAS");
      float sharpness = GetFloat("gpu.xenos.present_cas_sharpness", 0.0f);
      ImGui::SetNextItemWidth(Row("Netteté supplémentaire"));
      if (ImGui::SliderFloat("##cas_sharpness", &sharpness, 0.0f, 1.0f, "%.2f")) {
        Set("gpu.xenos.present_cas_sharpness", std::format("{:.2f}", sharpness));
      }
    } else if (effect == "fsr") {
      Section("FSR 1");
      // Le réglage du SDK est une atténuation (0 = le plus net) : on l'affiche en netteté.
      const float reduction = GetFloat("gpu.xenos.present_fsr_sharpness_reduction", 0.2f);
      int sharpness = static_cast<int>(std::lround((1.0f - reduction / 2.0f) * 100.0f));
      ImGui::SetNextItemWidth(Row("Netteté"));
      if (ImGui::SliderInt("##fsr_sharpness", &sharpness, 0, 100, "%d %%")) {
        Set("gpu.xenos.present_fsr_sharpness_reduction",
            std::format("{:.2f}", (1.0f - sharpness / 100.0f) * 2.0f));
      }
      int passes = std::clamp(GetInt("gpu.xenos.present_fsr_max_passes", 4), 1, 4);
      ImGui::SetNextItemWidth(Row("Passes maximales", "Chaque passe agrandit jusqu'à 2x."));
      if (ImGui::SliderInt("##fsr_passes", &passes, 1, 4)) {
        Set("gpu.xenos.present_fsr_max_passes", std::to_string(passes));
      }
    }

    if (!dlss_on) {
      ImGui::Spacing();
      if (screen_h > render_h * 1.05f) {
        Note(std::format("Image du jeu en {:.0f}p agrandie à {:.0f}p : l'upscaling agit.",
                         render_h, screen_h));
      } else {
        Note(std::format("Image du jeu en {:.0f}p sur un écran de {:.0f}p : rien à agrandir, "
                         "CAS ne fera qu'accentuer la netteté. Baissez la résolution de rendu "
                         "(onglet Affichage) pour profiter de l'upscaling.",
                         render_h, screen_h));
      }
      // Pourquoi DLSS n'est pas dans la liste.
      if (dlss_status == "needs_driver") {
        Note("NVIDIA DLSS : votre carte le permet, mais son pilote est trop ancien. Mettez à jour "
             "le pilote NVIDIA pour l'ajouter à la liste.");
      } else if (dlss_status == "not_installed") {
        Note("NVIDIA DLSS n'est pas installé. Relancez DiRT2Recomp.exe, puis « NVIDIA DLSS… » sur "
             "l'écran d'accueil (licence de NVIDIA à accepter, environ 60 Mo).");
      } else if (dlss_status == "not_built") {
        Note("NVIDIA DLSS : cette version a été compilée sans le SDK NVIDIA DLSS "
             "(tools\\dlss\\get-dlss.ps1, puis recompiler).");
      }
    }
    if (dlss_available || dlss_status == "needs_driver") {
      Note("Utilise NVIDIA DLSS. NVIDIA, GeForce RTX et DLSS sont des marques de NVIDIA "
           "Corporation.");
    }
  }

  void DrawDlss(float render_h, float screen_h) {
    Section("NVIDIA DLSS Super Resolution");
    const float ratio = std::min(screen_h / render_h, 3.0f);
    if (ratio < 1.05f) {
      Note(std::format("Rendu en {:.0f}p sur un écran de {:.0f}p : rien à agrandir, DLSS lisse "
                       "seulement les bords (DLAA). Baissez la résolution de rendu (onglet "
                       "Affichage) pour l'agrandissement.",
                       render_h, screen_h));
    } else {
      const char* mode = ratio >= 2.6f   ? "Ultra Performance"
                         : ratio >= 1.85f ? "Performance"
                         : ratio >= 1.6f  ? "Équilibré"
                                          : "Qualité";
      // Biais de mip : le SDK prend déjà log2(rendu / écran) ; ceci s'y ajoute (0 conseillé).
      float lod = -GetFloat("gpu.d3d12.dlss_texture_lod_bias", 0.0f);
      ImGui::SetNextItemWidth(Row("Finesse des textures",
                                  "0 = réglage conseillé par NVIDIA. Plus haut : textures plus "
                                  "fines mais risque de scintillement ; plus bas : plus douces."));
      if (ImGui::SliderFloat("##dlss_lod", &lod, -1.0f, 1.0f, "%+.2f")) {
        Set("gpu.d3d12.dlss_texture_lod_bias", std::format("{:.2f}", -lod));
      }
      Note(std::format("Rendu en {:.0f}p agrandi à {:.0f}p (x{:.2f}, mode {}), l'interface du jeu "
                       "restant en {:.0f}p. Moins de rendu = plus d'images par seconde : réglez la "
                       "résolution de rendu dans l'onglet Affichage.",
                       render_h, render_h * ratio, ratio, mode, render_h));
    }
    // Mise au point : une trace des dessins de 2 images dans le journal, sur l'écran en cours
    // (chaque nouvelle valeur arme une trace ; réglage jamais enregistré).
    ImGui::Spacing();
    if (ImGui::Button("Tracer 2 images dans le journal (mise au point)")) {
      trace_requests_ = trace_requests_ % 2 + 1;
      Set("gpu.d3d12.trace_memory_in_frames", std::to_string(30 + trace_requests_));
      status_ = "Trace dans environ une demi-seconde : le journal grossit de quelques Mo.";
      status_error_ = false;
    }
    // Le jeu se met en pause quand le menu s'ouvre : pour tracer une image en mouvement, la trace
    // part environ 10 secondes plus tard, le temps de reprendre la course.
    if (ImGui::Button("Tracer 2 images dans 10 secondes (en roulant)")) {
      trace_requests_ = trace_requests_ % 2 + 1;
      Set("gpu.d3d12.trace_memory_in_frames", std::to_string(600 + trace_requests_));
      status_ = "Trace dans environ 10 secondes : ferme le menu, reprends la course et roule.";
      status_error_ = false;
    }
  }

  void DrawPerformance() {
    Section("Images par seconde");
    CheckRow("Compteur d'images", "##fps", "dirt2.show_fps");
    CheckRow("Synchronisation verticale", "##vsync", "gpu.vsync");
    ChoiceRow("Limite d'images", "##frame_limit", kFrameLimits, "gpu.frame_limit");
    CheckRow("Taux variable (G-Sync / FreeSync)", "##tearing", "gpu.d3d12.allow_tearing",
             "Autorise le déchirement et le VRR quand la synchro verticale est coupée.");
    Note("Le jeu n'est plus bloqué à 30 images/s comme sur Xbox 360 : la limite ci-dessus "
         "fixe le maximum. Le compteur montre les images réellement affichées.");

    // La génération d'images n'est proposée que si les DLL d'AMD sont là (le pilote D3D12 écrit
    // gpu.d3d12.frame_generation_status).
    Section("Génération d'images");
    const std::string fg_status = Get("gpu.d3d12.frame_generation_status");
    if (fg_status == "available") {
      ChoiceRow("Génération d'images", "##frame_generation", kFrameGeneration,
                "gpu.d3d12.frame_generation",
                "Insère une image calculée entre deux images du jeu : plus fluide, un peu plus de "
                "latence. S'applique au prochain lancement (Enregistrer et relancer).");
      if (Get("gpu.d3d12.frame_generation") == "fsr") {
        CheckRow("Lignes de mise au point", "##fg_debug", "gpu.d3d12.frame_generation_debug",
                 "Dessine les repères d'AMD (déchirement et rythme des images).");
        Note("Version de test : l'interface du jeu (chrono, carte) peut encore se déformer en "
             "mouvement.");
      }
    } else if (fg_status == "not_installed") {
      Note("Génération d'images : les DLL d'AMD ne sont pas à côté du jeu "
           "(tools\\fidelityfx\\get-fidelityfx.ps1, puis recompiler).");
    } else if (fg_status == "failed") {
      Note("Génération d'images : les DLL d'AMD n'ont pas pu être chargées (voir le journal).");
    } else {
      Note("Génération d'images : demande le rendu Direct3D 12.");
    }
  }

  void DrawLanguage() {
    Section("Langue du jeu");
    ChoiceRow("Langue", "##language", kLanguages, "dirt2.language");
    Note("Comme sur la console, le jeu lit la langue au démarrage : elle change au prochain "
         "lancement. Une langue absente du disque est remplacée par l'anglais.");
  }

  void DrawFooter() {
    const float width = ImGui::GetWindowWidth();
    ImGui::SetCursorPos(ImVec2(S(28.0f), ImGui::GetWindowHeight() - S(78.0f)));
    ImGui::Separator();
    ImGui::SetCursorPosX(S(28.0f));

    const bool restart_pending = !ctx_.settings.GetRestartPending().empty() || language_changed();
    if (ImGui::Button("ENREGISTRER", ImVec2(S(170.0f), 0.0f))) Save();
    ImGui::SameLine();
    if (restart_pending) {
      ImGui::PushStyleColor(ImGuiCol_Button, kOrange);
      if (ImGui::Button("ENREGISTRER ET RELANCER", ImVec2(S(250.0f), 0.0f))) {
        if (Save()) ctx_.request_restart();
      }
      ImGui::PopStyleColor();
      ImGui::SameLine();
    }
    if (ImGui::Button("FERMER", ImVec2(S(120.0f), 0.0f))) close_requested_ = true;

    ImGui::SetCursorPosX(S(28.0f));
    if (!status_.empty()) {
      ImGui::TextColored(status_error_ ? kOrange : kAmber, "%s", status_.c_str());
    } else if (restart_pending) {
      ImGui::TextColored(kAmber, "Certains changements demandent de relancer le jeu.");
    } else {
      ImGui::TextColored(kTextDim, "A valider   B retour   F10 ou Back + Start fermer");
    }
    (void)width;
  }

  bool language_changed() const { return Get("dirt2.language") != language_at_start(); }

  static const std::string& language_at_start() {
    static const std::string language = [] {
      auto setting = rex::GetSettingsRegistry().Find("dirt2.language");
      return setting ? (*setting)->GetText() : std::string("auto");
    }();
    return language;
  }

  bool Save() {
    const auto path = REX_PATHS().config_file.Get();
    if (auto result = ctx_.settings.Save(path); !result) {
      status_ = std::format("Erreur d'enregistrement : {}", result.error().message);
      status_error_ = true;
      return false;
    }
    status_ = "Réglages enregistrés dans dirt2.toml.";
    status_error_ = false;
    return true;
  }

  MenuContext& ctx_;
  Tab tab_ = Tab::kDisplay;
  rex::u16 previous_buttons_ = 0;
  bool close_requested_ = false;
  bool focus_pending_ = true;
  float scale_ = 1.0f;
  std::string status_;
  bool status_error_ = false;
};

/** Compteur d'images discret, en haut à gauche. */
class FpsCounterDialog final : public rex::ui::DialogBase {
 public:
  bool NeedsContinuousPaint() const override { return false; }

  bool Draw(ImGuiIO& io) override {
    ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 5.0f));
    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##dirt2_fps", nullptr, kFlags)) {
      // Avec la génération d'images, une partie des images affichées est générée entre deux
      // images du jeu : le pilote publie la part des présentations suivies d'une image générée.
      if (!generated_percent_setting_) {
        if (auto setting =
                rex::GetSettingsRegistry().Find("gpu.d3d12.frame_generation_generated_percent")) {
          generated_percent_setting_ = *setting;
        }
      }
      int generated_percent = 0;
      if (generated_percent_setting_) {
        generated_percent = std::atoi(generated_percent_setting_->GetText().c_str());
      }
      const float game_rate = io.Framerate;
      if (generated_percent > 0) {
        const float shown_rate = game_rate * (1.0f + float(generated_percent) / 100.0f);
        ImGui::TextColored(kAmber, "%.0f", shown_rate);
        ImGui::SameLine();
        ImGui::TextColored(kTextDim, "images/s affichées");
        ImGui::TextColored(kTextDim, "%.0f images/s du jeu   %.1f ms", game_rate,
                           1000.0f / std::max(game_rate, 1.0f));
      } else {
        ImGui::TextColored(kAmber, "%.0f", game_rate);
        ImGui::SameLine();
        ImGui::TextColored(kTextDim, "images/s   %.1f ms", 1000.0f / std::max(game_rate, 1.0f));
      }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    return true;
  }

 private:
  // Réglage gpu.d3d12.frame_generation_generated_percent, cherché une fois.
  rex::SettingBase* generated_percent_setting_ = nullptr;
};

std::unique_ptr<rex::ui::IDialog> CreateMenu(rex::ui::IUISystem&) {
  return g_context ? std::make_unique<MenuDialog>(*g_context) : nullptr;
}

}  // namespace

// --- MenuSystem ----------------------------------------------------------------------------

MenuSystem::MenuSystem(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input,
                       rex::ISettingsRegistry& settings, Dirt2Settings& dirt2_settings,
                       std::function<void()> request_restart)
    : ui_(ui),
      input_(input),
      settings_(settings),
      dirt2_settings_(dirt2_settings),
      request_restart_(std::move(request_restart)) {}

MenuSystem::~MenuSystem() {
  pad_watch_thread_ = {};  // Arrête et attend le fil de la manette.
  show_fps_watch_.Reset();
  fps_counter_guard_.Reset();
  fps_counter_.reset();
  delete g_context;
  g_context = nullptr;
}

rex::Result<void> MenuSystem::Install() {
  delete g_context;
  g_context = new MenuContext{ui_, settings_, request_restart_, {}};

  const rex::ui::OverlayConfig overlays[] = {
      {kMenuOverlayName, rex::KeyChord{rex::VirtualKey::kF10, rex::KeyModifiers::kNone},
       &CreateMenu},
  };
  if (auto added = ui_.AddOverlays(overlays); !added) {
    return added;
  }

  fps_counter_ = std::make_unique<FpsCounterDialog>();
  SetFpsCounterVisible(dirt2_settings_.show_fps.Get());
  show_fps_watch_ = dirt2_settings_.show_fps.OnChange([this](const bool& visible) {
    ui_.PostTask([this, visible] { SetFpsCounterVisible(visible); });
  });

  pad_watch_thread_ = std::jthread([this](std::stop_token stop) { PadWatchLoop(stop); });
  return rex::Ok();
}

void MenuSystem::SetFpsCounterVisible(bool visible) {
  if (!fps_counter_) return;
  if (visible) {
    fps_counter_guard_ = ui_.AddDialog(*fps_counter_);
  } else {
    fps_counter_guard_.Reset();
  }
}

void MenuSystem::PadWatchLoop(std::stop_token stop) {
  bool chord_was_down = true;  // Pas d'ouverture si la combinaison est tenue au lancement.
  while (!stop.stop_requested()) {
    std::this_thread::sleep_for(16ms);
    if (stop.stop_requested()) break;
    // Hors du fil de l'interface : la lecture peut attendre ce fil sans risque.
    const bool blocked = ui_.IsExclusiveInputActive();
    const rex::hid::PadState pad = ReadAllPads(input_, blocked);
    if (g_context) {
      g_context->pad.buttons.store(pad.buttons, std::memory_order_relaxed);
      g_context->pad.thumb_lx.store(pad.thumb_lx, std::memory_order_relaxed);
      g_context->pad.thumb_ly.store(pad.thumb_ly, std::memory_order_relaxed);
    }
    // Menu ouvert : il gère lui-même la fermeture à partir de cet état.
    if (blocked) {
      chord_was_down = true;
      continue;
    }
    const bool chord_down = (pad.buttons & kMenuChord) == kMenuChord;
    if (chord_down && !chord_was_down) {
      ui_.PostTask([&ui = ui_] { ui.ShowOverlay(kMenuOverlayName, true); });
    }
    chord_was_down = chord_down;
  }
}

/** Code XLanguage de la console pour dirt2.language, 0 suit la langue de Windows. */
rex::u32 LanguageToXLanguage(std::string_view language) {
  if (language == "en") return 1;
  if (language == "de") return 3;
  if (language == "fr") return 4;
  if (language == "es") return 5;
  if (language == "it") return 6;
  return 0;
}

}  // namespace dirt2

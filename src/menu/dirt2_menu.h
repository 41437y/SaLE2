// dirt2 - Menu en surimpression (F10, ou Back + Start à la manette)
//
// Menu propre au projet : affichage, upscaling et performances. Les réglages s'appliquent
// à chaud quand le SDK le permet ; les autres demandent un redémarrage, proposé dans le menu.

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

#include <rex/setting.h>
#include <rex/ui/ui_system.h>
#include <rex/utility.h>

namespace rex {
class ISettingsRegistry;
namespace hid {
class IInputSystem;
}  // namespace hid
}  // namespace rex

namespace dirt2 {

/** Réglages propres au projet, dans la table [dirt2] de dirt2.toml. */
class Dirt2Settings final : public rex::SettingOwner {
 public:
  Dirt2Settings() : rex::SettingOwner("dirt2") {}

  REX_SETTING(bool, show_fps, false, "Afficher le compteur d'images par seconde");
  REX_SETTING(std::string, language, "auto",
              "Langue du jeu : auto suit Windows. Lue au lancement, comme sur la console",
              rex::Allowed("auto", "fr", "en", "de", "es", "it"));
};

/** Code XLanguage de la console pour dirt2.language ; 0 suit la langue de Windows. */
rex::u32 LanguageToXLanguage(std::string_view language);

/** Nom de l'overlay, pour ui.ToggleOverlay et la touche ui.bind.overlay_dirt2_menu. */
inline constexpr std::string_view kMenuOverlayName = "dirt2_menu";

/** Branche le menu, le compteur d'images et le raccourci manette. À créer dans OnInit. */
class MenuSystem {
 public:
  MenuSystem(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input,
             rex::ISettingsRegistry& settings, Dirt2Settings& dirt2_settings,
             std::function<void()> request_restart);
  ~MenuSystem();

  MenuSystem(const MenuSystem&) = delete;
  MenuSystem& operator=(const MenuSystem&) = delete;

  /** Ajoute l'overlay au système d'interface. */
  [[nodiscard]] rex::Result<void> Install();

 private:
  void PadWatchLoop(std::stop_token stop);
  void SetFpsCounterVisible(bool visible);

  rex::ui::IUISystem& ui_;
  rex::hid::IInputSystem& input_;
  rex::ISettingsRegistry& settings_;
  Dirt2Settings& dirt2_settings_;
  std::function<void()> request_restart_;

  std::unique_ptr<rex::ui::IDialog> fps_counter_;
  rex::ScopeGuard fps_counter_guard_;
  rex::ScopeGuard show_fps_watch_;
  std::jthread pad_watch_thread_;
};

}  // namespace dirt2

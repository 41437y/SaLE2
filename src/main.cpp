// dirt2 - ReXGlue Recompiled Project

#include <memory>
#include <string>
#include <utility>

#include <rex/app/title_app.h>
#include <rex/settings_registry.h>

#include "menu/dirt2_menu.h"

#include "generated/default/dirt2_init.h"

class Dirt2App : public rex::app::TitleApp {
 public:
  Dirt2App() : TitleApp("dirt2", kPPCImageConfig) {}

 protected:
  // Valeurs par défaut propres à DiRT 2, posées au niveau « title » : le fichier de
  // configuration, l'environnement et la ligne de commande du joueur restent prioritaires.
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    // Le jeu relit sur le CPU des images qu'il vient de rendre (éclairage, reflets de l'eau).
    // Sans relecture : lumières manquantes et eau multicolore. « fast » relit avec une image
    // de retard, sans attendre le GPU : testé à 30 fps stables sur RTX 3060.
    REX_TRY_VOID(settings.SetText(rex::SettingLayer::kTitle, "gpu.xenos.readback_resolve", "fast"));

    // DLSS (gpu.d3d12.dlss = 'dlaa' pour l'activer) : branché juste après la composition finale
    // (pixel shader A8658349E7515F4A, avant le HUD), qui lit les vecteurs de mouvement de la
    // pré-passe au fetch 1 et sa profondeur au fetch 2. Vecteurs : R = vertical, G = horizontal,
    // 128/255 = immobile (0,5 arrondi par la texture 8 bits), pas de 40/255 pixel, actuel moins
    // précédent (voir docs/upscaling.md). Le jitter est passé à DLSS dans l'autre sens (mesuré :
    // le SDK décale l'image de +x à droite et +y vers le bas). Le masque d'ombre plein écran (pixel shader 18753C34E1722B93)
    // lit la profondeur déjà décalée : il n'est pas décalé lui-même, sinon les ombres vibrent.
    // Seule la scène 4xMSAA est décalée : la pré-passe (1x) reste en place, sinon les ombres
    // calculées depuis sa profondeur changent à chaque image et clignotent.
    // Ignorés sans le pilote D3D12 : (void) plutôt que REX_TRY_VOID.
    const std::pair<const char*, const char*> dlss_defaults[] = {
        // En course, la composition est une variante (0A8C8EB54656A139) qui lit les vecteurs au
        // fetch 1 mais pas la profondeur : la profondeur est copiée au masque d'ombre plein écran
        // (18753C34E1722B93, fetch 0), dessiné avant dans les deux cas.
        {"gpu.d3d12.dlss_after_pixel_shader", "A8658349E7515F4A,0A8C8EB54656A139"},
        {"gpu.d3d12.dlss_depth_pixel_shader", "18753C34E1722B93"},
        {"gpu.d3d12.dlss_depth_pixel_shader_fetch", "0"},
        {"gpu.d3d12.dlss_motion_fetch", "1"},
        {"gpu.d3d12.dlss_depth_fetch", "2"},
        {"gpu.d3d12.dlss_motion_swap_xy", "true"},
        {"gpu.d3d12.dlss_motion_bias", "0.50196"},
        {"gpu.d3d12.dlss_jitter_scale_x", "-1"},
        {"gpu.d3d12.dlss_jitter_scale_y", "-1"},
        {"gpu.d3d12.temporal_jitter_exclude_shaders", "18753C34E1722B93"},
        {"gpu.d3d12.temporal_jitter_msaa_only", "true"},
        {"gpu.d3d12.dlss_motion_scale_x", "-40"},
        {"gpu.d3d12.dlss_motion_scale_y", "-40"},
        // Génération d'images AMD FSR : la caméra vient de la vue-projection de l'image en cours,
        // dans les vertex shaders de la pré-passe des vecteurs de mouvement : menus c133 (image
        // précédente c137), course c8 ou c4 (précédente c64), relevés sur des traces.
        {"gpu.d3d12.frame_generation_camera_vertex_shader",
         "902A2C3CB2AE4E22:133:137,C819EAF35E58EC27:8:64,C82DDC1DEB79EF29:4:64"},
        // La profondeur vaut 1 - profondeur de l'espace de découpe (1 près, 0 loin) : vérifié en
        // course, la reprojection avec les deux matrices retrouve les vecteurs du jeu à 0,2 pixel
        // près (médiane).
        {"gpu.d3d12.dlss_depth_inverted", "true"},
        // Les vecteurs du jeu sont plafonnés à 20 pixels par image (0,5 du codage) ; en course le
        // sol près de la voiture va jusqu'à 80. Au plafond, le mouvement de la caméra calculé
        // depuis la profondeur prend le relais.
        {"gpu.d3d12.dlss_motion_saturated", "0.48"},
        {"gpu.d3d12.frame_generation_camera_constant", "133"},
    };
    for (const auto& [name, value] : dlss_defaults) {
      (void)settings.SetText(rex::SettingLayer::kTitle, name, value);
    }

    // Réglages du projet ([dirt2] dans dirt2.toml) : compteur d'images, langue.
    REX_TRY_VOID(settings.Register(dirt2_settings_));
    // La langue choisie devient la langue de la « console » (kernel.user_language), au niveau
    // title : une valeur kernel.user_language écrite à la main dans dirt2.toml reste prioritaire.
    // Le fichier n'est lu qu'après OnConfigure, d'où la surveillance du réglage.
    auto apply_language = [&settings](const std::string& language) {
      (void)settings.SetText(rex::SettingLayer::kTitle, "kernel.user_language",
                             std::to_string(dirt2::LanguageToXLanguage(language)));
    };
    apply_language(dirt2_settings_.language.Get());
    language_watch_ = dirt2_settings_.language.OnChange(apply_language);
    return rex::app::TitleApp::OnConfigure(settings);
  }

  // Menu en surimpression : F10, ou Back + Start à la manette.
  rex::Result<void> OnInit() override {
    REX_TRY_VOID(rex::app::TitleApp::OnInit());
    menu_ = std::make_unique<dirt2::MenuSystem>(GetUI(), GetInput(), rex::GetSettingsRegistry(),
                                                dirt2_settings_, [this] { RequestRestart(); });
    return menu_->Install();
  }

  void OnShutdown() override {
    menu_.reset();
    rex::app::TitleApp::OnShutdown();
  }

 private:
  dirt2::Dirt2Settings dirt2_settings_;
  rex::ScopeGuard language_watch_;
  std::unique_ptr<dirt2::MenuSystem> menu_;
};

REX_TITLE_APP(Dirt2App)

// dirt2 - ReXGlue Recompiled Project

#include <rex/app/title_app.h>
#include <rex/settings_registry.h>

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
    return rex::app::TitleApp::OnConfigure(settings);
  }
};

REX_TITLE_APP(Dirt2App)

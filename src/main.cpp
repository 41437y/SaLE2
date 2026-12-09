// dirt2 - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "generated/default/dirt2_init.h"

class Dirt2App : public rex::app::TitleApp {
 public:
  Dirt2App() : TitleApp("dirt2", kPPCImageConfig) {}
};

REX_TITLE_APP(Dirt2App)

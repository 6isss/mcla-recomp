// Example integration point for a full Android runtime build. Not compiled by
// default: it requires the generated/default sources (from the user's own
// disc image) and an Android cross-build of ReXGlue SDK. See port/README.md.
//
// Return 0 when the game exits normally, non-zero on error. The caller holds
// an ANativeWindow* obtained from the Java Surface and releases it after this
// function returns.

#include <android/native_window.h>

#include "mcla_android_core.h"

// These SDK APIs exist in ReXGlue v0.10.0; enabling the code below also needs
// the Android surface/window/entry-point patches described in port/README.md.
#if defined(MCLA_ANDROID_RUNTIME_EXAMPLE_BUILD)
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/windowed_app.h>
#include <rex/ui/windowed_app_context_sdl.h>

extern "C" int MclaAndroidRunGame(ANativeWindow* window, const char* game_dir,
                                  const char* config_path) {
  using namespace mcla::android;
  if (!window || !game_dir || !config_path) return 2;

  // 1. Validate user-supplied game data before starting the guest.
  GameDataReport report = ValidateGameDirectory(game_dir);
  if (!report.ok) return 3;

  // 2. Initialize cvars from the Android config path. On Android the SDK
  //    expects the host to hand it the path (OnConfigurePaths in MclaApp).
  const char* argv[] = {"mcla", "--config", config_path};
  rex::cvar::Init(3, const_cast<char**>(argv));
  rex::cvar::ApplyEnvironment();
  rex::InitLoggingEarly();

  // 3. Bind the Java Surface's ANativeWindow to the SDL/ReXGlue window layer
  //    (needs the Android window patch), then run the registered app:
  //      auto creator = rex::ui::WindowedApp::GetCreator("mcla");
  //      auto app = creator(context);
  //      if (!app->OnInitialize()) return 4;
  //      int result = context.RunMainMessageLoop();
  //      app->InvokeOnDestroy();
  //    Return result; destroy the Android-specific window/surface glue.
  (void)config_path;
  return 5;
}
#endif

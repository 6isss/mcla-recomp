// Android runtime integration point for the full recompiled build. Compiled into
// libmcla_android_runtime.so when the root project is configured for Android
// (MCLA_ANDROID_RUNTIME_EXAMPLE_BUILD=1) with generated/default sources from the
// user's own disc image and an Android cross-build of the patched ReXGlue SDK.
//
// Return 0 when the game exits normally, non-zero on error. The caller holds
// an ANativeWindow* obtained from the Java Surface and releases it after this
// function returns.

#include <android/log.h>
#include <android/native_window.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#if defined(MCLA_ANDROID_RUNTIME_EXAMPLE_BUILD)
#include <rex/ui/android_entrypoint.h>
#endif

namespace {

constexpr const char* kLogTag = "MclaAndroidRuntime";
constexpr uint32_t kExpectedTitleId = 0x545407F8u;

constexpr const char* kRequiredGameFiles[] = {
    "default.xex", "xarchive_audio.rpf", "xarchive_audlo.rpf", "xarchive_cache.rpf",
    "xarchive_music.rpf"};

uint32_t ReadBe32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

uint32_t ReadXexTitleId(const std::filesystem::path& xex_path) {
  std::ifstream in(xex_path, std::ios::binary);
  if (!in) return 0;
  std::array<uint8_t, 0x4000> head{};
  in.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
  const std::streamsize got = in.gcount();
  if (got < 0x18 || std::memcmp(head.data(), "XEX2", 4) != 0) return 0;
  const uint32_t count = ReadBe32(head.data() + 0x14);
  for (uint32_t i = 0; i < count; ++i) {
    const std::size_t entry = 0x18u + std::size_t(i) * 8u;
    if (entry + 8 > static_cast<std::size_t>(got)) break;
    const uint32_t key = ReadBe32(head.data() + entry);
    const uint32_t value = ReadBe32(head.data() + entry + 4);
    if (key != 0x00040006u) continue;
    if (static_cast<std::size_t>(value) + 16 > static_cast<std::size_t>(got)) return 0;
    return ReadBe32(head.data() + value + 12);
  }
  return 0;
}

bool ValidateGameDirectory(const std::string& game_dir) {
  if (game_dir.empty()) return false;
  const std::filesystem::path root(game_dir);
  std::error_code ec;
  if (!std::filesystem::is_directory(root, ec)) return false;
  for (const char* name : kRequiredGameFiles) {
    if (!std::filesystem::is_regular_file(root / name, ec)) return false;
  }
  const std::filesystem::path xex = root / "default.xex";
  return std::filesystem::is_regular_file(xex, ec) && ReadXexTitleId(xex) == kExpectedTitleId;
}

void SetEnvIfUnset(const char* name, const std::string& value) {
  const char* existing = std::getenv(name);
  if (existing && *existing) return;
  setenv(name, value.c_str(), 1);
}

}  // namespace

#if defined(MCLA_ANDROID_RUNTIME_EXAMPLE_BUILD)

extern "C" int MclaAndroidRunGame(ANativeWindow* window, const char* game_dir,
                                  const char* config_path) {
  if (!window || !game_dir || !*game_dir || !config_path || !*config_path) {
    __android_log_print(ANDROID_LOG_ERROR, kLogTag, "invalid arguments");
    return 2;
  }

  // Validate the user-supplied game data before starting the guest.
  if (!ValidateGameDirectory(game_dir)) {
    __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                        "game data validation failed for %s (need title 545407F8)", game_dir);
    return 3;
  }

  std::filesystem::path config_file(config_path);
  std::filesystem::path app_data = config_file.parent_path();
  if (app_data.empty()) {
    app_data = std::filesystem::path(".");
  }
  std::error_code ec;
  std::filesystem::create_directories(app_data, ec);
  std::filesystem::create_directories(app_data / "cache", ec);
  std::filesystem::create_directories(app_data / "logs", ec);

  // ReXApp reads the path cvars from REX_* environment variables and the
  // Android config path from REX_ANDROID_CONFIG_PATH. Do not duplicate
  // cvar::Init/ApplyEnvironment here; AndroidRunWindowedApp runs them.
  setenv("REX_GAME_DATA_ROOT", game_dir, 1);
  setenv("REX_ANDROID_CONFIG_PATH", config_path, 1);
  SetEnvIfUnset("REX_USER_DATA_ROOT", app_data.string());
  SetEnvIfUnset("REX_CACHE_ROOT", (app_data / "cache").string());

  char arg0[] = "mcla";
  char* argv[] = {arg0, nullptr};
  __android_log_print(ANDROID_LOG_INFO, kLogTag, "starting runtime: game=%s config=%s", game_dir,
                      config_path);
  const int result = rex::ui::AndroidRunWindowedApp(window, "mcla", 1, argv);
  __android_log_print(ANDROID_LOG_INFO, kLogTag, "runtime exited with code %d", result);
  return result;
}

#endif  // MCLA_ANDROID_RUNTIME_EXAMPLE_BUILD

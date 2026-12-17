#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mcla::android {

struct GameFileStatus {
  std::string name;
  bool present = false;
  uint64_t size = 0;
};

struct GameDataReport {
  bool ok = false;
  bool title_ok = false;
  uint32_t title_id = 0;
  std::vector<GameFileStatus> required_files;
  std::vector<std::string> messages;
};

constexpr uint32_t kExpectedTitleId = 0x545407F8u;

std::vector<std::string> RequiredGameFiles();
GameDataReport ValidateGameDirectory(const std::string& game_dir);
std::string FormatGameDataReport(const GameDataReport& report);

// Returns the default settings as key/value pairs, ordered for mcla.toml.
std::vector<std::pair<std::string, std::string>> DefaultSettings();

// Writes a mcla.toml file. Keys and values are validated so the output is
// always a flat TOML table of scalars. Returns an empty string on success,
// otherwise a human-readable error.
std::string WriteMclaToml(const std::string& path,
                          const std::vector<std::pair<std::string, std::string>>& settings);

struct AspectResult {
  uint32_t guest_width = 1280;
  uint32_t guest_height = 720;
  bool wide = false;
  double hud_correction = 1.0;
  std::string source;
};

// Port of MclaApplyAspectRatio() from src/aspect_ratio.cpp: picks the guest
// render width (1280..4095 at 720 lines) from the selected mode and the
// display size, then derives the HUD safe-area correction.
AspectResult ComputeAspect(const std::string& selection, uint32_t display_width,
                           uint32_t display_height);

const char* RuntimeBuildStatus();

}  // namespace mcla::android

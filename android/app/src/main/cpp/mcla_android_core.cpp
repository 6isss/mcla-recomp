#include "mcla_android_core.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace mcla::android {
namespace {

constexpr const char* kRequiredGameFiles[] = {
    "default.xex", "xarchive_audio.rpf", "xarchive_audlo.rpf", "xarchive_cache.rpf",
    "xarchive_music.rpf"};

uint32_t ReadBe32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// Mirrors xex_title_id() in scripts/extract_game.py.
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

bool IsValidKey(const std::string& key) {
  if (key.empty()) return false;
  for (unsigned char c : key) {
    if (!(std::isalnum(c) || c == '_')) return false;
  }
  return true;
}

bool IsSafeValue(const std::string& value) {
  for (unsigned char c : value) {
    if (c < 0x20 && c != '\t') return false;
    if (c == '\r' || c == '\n' || c == 0x7f) return false;
  }
  return true;
}

std::string QuoteTomlString(const std::string& value) {
  std::string out = "\"";
  for (char c : value) {
    if (c == '\\' || c == '"') {
      out.push_back('\\');
      out.push_back(c);
    } else {
      out.push_back(c);
    }
  }
  out.push_back('"');
  return out;
}

bool LooksLikeTomlScalar(const std::string& value) {
  if (value.empty()) return false;
  if (value == "true" || value == "false") return true;
  char* end = nullptr;
  std::strtod(value.c_str(), &end);
  if (end && *end == '\0' && end != value.c_str()) return true;
  return false;
}

}  // namespace

std::vector<std::string> RequiredGameFiles() {
  return std::vector<std::string>(std::begin(kRequiredGameFiles), std::end(kRequiredGameFiles));
}

GameDataReport ValidateGameDirectory(const std::string& game_dir) {
  GameDataReport report;
  if (game_dir.empty()) {
    report.messages.push_back("游戏目录为空");
    return report;
  }
  const std::filesystem::path root(game_dir);
  std::error_code ec;
  if (!std::filesystem::is_directory(root, ec)) {
    report.messages.push_back("目录不存在或无法读取: " + game_dir);
    return report;
  }

  bool all_present = true;
  for (const char* name : kRequiredGameFiles) {
    GameFileStatus status;
    status.name = name;
    const std::filesystem::path file = root / name;
    ec.clear();
    status.present = std::filesystem::is_regular_file(file, ec);
    if (status.present) {
      status.size = std::filesystem::file_size(file, ec);
      if (ec) status.size = 0;
    } else {
      all_present = false;
    }
    report.required_files.push_back(std::move(status));
  }

  const std::filesystem::path xex = root / "default.xex";
  if (std::filesystem::is_regular_file(xex, ec)) {
    report.title_id = ReadXexTitleId(xex);
    if (report.title_id == kExpectedTitleId) {
      report.title_ok = true;
    } else if (report.title_id == 0) {
      report.messages.push_back("default.xex 不是有效的 XEX2 文件");
    } else {
      char buf[128];
      std::snprintf(buf, sizeof(buf), "Title ID %08X，与目标版本 545407F8 不一致",
                    report.title_id);
      report.messages.push_back(buf);
    }
  } else {
    report.messages.push_back("缺少 default.xex");
  }

  report.ok = all_present && report.title_ok;
  if (all_present && report.title_ok) {
    report.messages.push_back("游戏数据检查通过 (Title 545407F8)");
  } else {
    for (const auto& file : report.required_files) {
      if (!file.present) {
        report.messages.push_back("缺少文件: " + file.name);
      }
    }
  }
  return report;
}

std::string FormatGameDataReport(const GameDataReport& report) {
  std::string out;
  out += report.ok ? "状态: OK — 游戏数据完整\n" : "状态: 未就绪\n";
  for (const auto& file : report.required_files) {
    char buf[64];
    if (file.present) {
      std::snprintf(buf, sizeof(buf), "%.1f MiB", double(file.size) / (1024.0 * 1024.0));
      out += "  [✓] " + file.name + "  (" + buf + ")\n";
    } else {
      out += "  [ ] " + file.name + "  (缺失)\n";
    }
  }
  if (report.title_id != 0) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "  Title ID: %08X", report.title_id);
    out += buf;
    out += report.title_ok ? " (匹配)" : " (不匹配)";
    out += "\n";
  }
  for (const auto& message : report.messages) {
    out += "  · " + message + "\n";
  }
  return out;
}

std::vector<std::pair<std::string, std::string>> DefaultSettings() {
  // Keys and defaults follow docs/settings.md, with Android overrides:
  //   mcla_gpu_backend = "vulkan" (the Android host has no Direct3D 12),
  //   hdr = "off" (SDR swapchain unless an HDR surface is configured).
  return {
      {"resolution_scale", "1"},
      {"mcla_fps", "30"},
      {"frame_generation", "\"off\""},
      {"mcla_gpu_backend", "\"vulkan\""},
      {"fullscreen", "true"},
      {"mcla_aspect_ratio", "\"auto\""},
      {"present_effect", "\"bilinear\""},
      {"mcla_display_gamma", "\"tv\""},
      {"hdr", "\"off\""},
      {"mcla_anti_aliasing", "\"msaa\""},
      {"mcla_upscaling", "\"off\""},
      {"anisotropic_override", "5"},
      {"mcla_single_tile", "true"},
      {"mcla_preset", "\"custom\""},
      {"mcla_far_shadow_interval", "0"},
      {"mcla_env_map_interval", "0"},
      {"mcla_reflection_interval", "0"},
      {"mcla_ui_interpolate", "true"},
      {"mcla_intro", "\"normal\""},
      {"mcla_button_prompts", "\"auto\""},
      {"mcla_vibration", "true"},
      {"mcla_left_stick_deadzone", "0"},
      {"mcla_right_stick_deadzone", "0"},
      {"mcla_adaptive_triggers", "true"},
      {"user_language", "1"},
      {"user_name", "\"User\""},
  };
}

std::string WriteMclaToml(const std::string& path,
                          const std::vector<std::pair<std::string, std::string>>& settings) {
  if (path.empty()) return "配置路径为空";
  for (const auto& [key, value] : settings) {
    if (!IsValidKey(key)) return "无效的配置键: " + key;
    if (!IsSafeValue(value)) return "配置值包含非法字符: " + key;
  }

  const std::filesystem::path file(path);
  std::error_code ec;
  if (file.has_parent_path()) {
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return "无法创建配置目录: " + ec.message();
  }
  const std::filesystem::path tmp = file.string() + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return "无法写入配置文件: " + path;
    out << "# Generated by the MCLA Android port (mcla-recomp/android).\n";
    out << "# Keys match the PC fork's mcla.toml (docs/settings.md).\n";
    for (const auto& [key, value] : settings) {
      out << key << " = ";
      if (LooksLikeTomlScalar(value)) {
        out << value;
      } else if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        out << value;
      } else {
        out << QuoteTomlString(value);
      }
      out << "\n";
    }
    out.flush();
    if (!out) return "写入配置失败: " + path;
  }
  std::filesystem::rename(tmp, file, ec);
  if (ec) {
    std::filesystem::remove(file, ec);
    ec.clear();
    std::filesystem::rename(tmp, file, ec);
    if (ec) {
      std::filesystem::remove(tmp, ec);
      return "无法保存配置文件: " + ec.message();
    }
  }
  return {};
}

AspectResult ComputeAspect(const std::string& selection, uint32_t display_width,
                           uint32_t display_height) {
  AspectResult result;
  result.guest_height = 720;
  if (selection == "43:18") {
    result.guest_width = 1720;
    result.source = "manual 43:18";
  } else if (selection == "16:9") {
    result.guest_width = 1280;
    result.source = "manual 16:9";
  } else {
    if (display_width > 0 && display_height > 0) {
      const double ratio = double(display_width) / double(display_height);
      long width = std::lround(ratio * double(result.guest_height));
      width = std::clamp(width, 1280L, 4095L);
      result.guest_width = uint32_t(width);
      result.source = "display";
    } else {
      result.guest_width = 1280;
      result.source = "fallback 16:9";
    }
  }
  result.wide = result.guest_width > 1280;
  result.hud_correction = 1280.0 / double(result.guest_width);
  return result;
}

const char* RuntimeBuildStatus() {
#if defined(MCLA_ANDROID_WITH_RUNTIME) && MCLA_ANDROID_WITH_RUNTIME
  return "LINKED";
#else
  return "NOT_BUILT";
#endif
}

}  // namespace mcla::android

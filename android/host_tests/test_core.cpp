#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "../app/src/main/cpp/mcla_android_core.h"

using namespace mcla::android;
namespace fs = std::filesystem;

static void WriteFakeXex(const fs::path& path, uint32_t title_id) {
  // Minimal XEX2 header with one execution-info optional header at 0x200.
  char header[0x4000] = {};
  std::memcpy(header, "XEX2", 4);
  auto put_be = [&](size_t off, uint32_t v) {
    header[off] = char(v >> 24);
    header[off + 1] = char(v >> 16);
    header[off + 2] = char(v >> 8);
    header[off + 3] = char(v);
  };
  put_be(0x14, 1);                 // header count
  put_be(0x18, 0x00040006);        // execution info key
  put_be(0x1C, 0x200);             // value offset
  put_be(0x200 + 12, title_id);    // title id at +12
  std::ofstream out(path, std::ios::binary);
  out.write(header, sizeof(header));
}

int main() {
  const fs::path root = fs::temp_directory_path() / "mcla_android_core_test";
  fs::remove_all(root);
  fs::create_directories(root / "good");
  for (const auto& name : RequiredGameFiles()) {
    if (name == "default.xex") {
      WriteFakeXex(root / "good" / name, kExpectedTitleId);
    } else {
      std::ofstream(root / "good" / name) << "fixture";
    }
  }

  auto good = ValidateGameDirectory((root / "good").string());
  assert(good.ok);
  assert(good.title_ok);
  assert(good.title_id == kExpectedTitleId);
  assert(good.required_files.size() == 5);
  printf("%s", FormatGameDataReport(good).c_str());

  // Wrong title id must fail.
  fs::create_directories(root / "badtid");
  for (const auto& name : RequiredGameFiles()) {
    if (name == "default.xex") {
      WriteFakeXex(root / "badtid" / name, 0x12345678u);
    } else {
      std::ofstream(root / "badtid" / name) << "fixture";
    }
  }
  auto bad_tid = ValidateGameDirectory((root / "badtid").string());
  assert(!bad_tid.ok);
  assert(!bad_tid.title_ok);
  assert(bad_tid.title_id == 0x12345678u);

  // Missing files must fail.
  fs::create_directories(root / "missing");
  std::ofstream(root / "missing" / "default.xex") << "XEX2";
  auto missing = ValidateGameDirectory((root / "missing").string());
  assert(!missing.ok);

  auto nonexistent = ValidateGameDirectory((root / "nope").string());
  assert(!nonexistent.ok);

  // Aspect ratio: mirrors src/aspect_ratio.cpp clamps.
  auto a169 = ComputeAspect("16:9", 2400, 1080);
  assert(a169.guest_width == 1280 && !a169.wide && a169.hud_correction == 1.0);
  auto a43 = ComputeAspect("43:18", 2400, 1080);
  assert(a43.guest_width == 1720 && a43.wide);
  assert(std::fabs(a43.hud_correction - 1280.0 / 1720.0) < 1e-9);
  auto auto_phone = ComputeAspect("auto", 2400, 1080);
  assert(auto_phone.guest_width == 1600 && auto_phone.wide);
  assert(std::fabs(auto_phone.hud_correction - 0.8) < 1e-6);
  auto auto_ultra = ComputeAspect("auto", 3440, 1440);
  assert(auto_ultra.guest_width == 1720);
  auto auto_32_9 = ComputeAspect("auto", 3840, 1080);
  assert(auto_32_9.guest_width == 2560);
  auto auto_portrait = ComputeAspect("auto", 1080, 2400);
  assert(auto_portrait.guest_width == 1280 && !auto_portrait.wide);
  auto auto_unknown = ComputeAspect("auto", 0, 0);
  assert(auto_unknown.guest_width == 1280 && auto_unknown.source == "fallback 16:9");

  // TOML writer.
  const fs::path toml = root / "mcla.toml";
  auto defaults = DefaultSettings();
  defaults.emplace_back("user_name", "Ace \"Driver\"");
  const std::string error = WriteMclaToml(toml.string(), defaults);
  assert(error.empty());
  std::ifstream in(toml);
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  assert(content.find("resolution_scale = 1\n") != std::string::npos);
  assert(content.find("mcla_gpu_backend = \"vulkan\"\n") != std::string::npos);
  assert(content.find("hdr = \"off\"\n") != std::string::npos);
  assert(content.find("user_name = \"Ace \\\"Driver\\\"\"\n") != std::string::npos);
  printf("mcla.toml fixture:\n%s\n", content.c_str());

  // Invalid key / value injection attempts must be rejected.
  assert(!WriteMclaToml(toml.string(), {{"bad key", "1"}}).empty());
  assert(!WriteMclaToml(toml.string(), {{"valid_key", "1\n[evil]"}}).empty());

  fs::remove_all(root);
  printf("ALL HOST TESTS PASSED\n");
  return 0;
}

#pragma once

#include <string>

struct ANativeWindow;

namespace mcla::android {

struct VulkanDeviceInfo {
  bool available = false;
  std::string loader_version;
  std::string device_name;
  std::string api_version;
  std::string driver_version;
  std::string error;
};

VulkanDeviceInfo QueryVulkanInfo();
std::string FormatVulkanInfo(const VulkanDeviceInfo& info);

// Presents a short animated clear to an Android surface through the
// VK_KHR_android_surface path that the ReXGlue Vulkan presenter uses.
// Returns "OK: ..." on success or "ERROR: ..." on failure.
std::string RunVulkanSurfaceProbe(ANativeWindow* window, int frames);

}  // namespace mcla::android

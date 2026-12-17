#define VK_USE_PLATFORM_ANDROID_KHR 1

#include "android_vulkan.h"

#include <android/native_window.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mcla::android {
namespace {

std::string VersionText(uint32_t v) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%u.%u.%u", VK_VERSION_MAJOR(v), VK_VERSION_MINOR(v),
                VK_VERSION_PATCH(v));
  return buf;
}

std::string ResultText(VkResult r) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "VkResult %d", int(r));
  return buf;
}

bool CreateInstance(const std::vector<const char*>& extensions, VkInstance* out_instance,
                    std::string* error) {
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "MCLA Android";
  app.applicationVersion = 1;
  app.pEngineName = "mcla-recomp";
  app.engineVersion = 1;
  app.apiVersion = VK_API_VERSION_1_0;

  VkInstanceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  ci.pApplicationInfo = &app;
  ci.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
  ci.ppEnabledExtensionNames = extensions.empty() ? nullptr : extensions.data();
  const VkResult r = vkCreateInstance(&ci, nullptr, out_instance);
  if (r != VK_SUCCESS) {
    *error = "vkCreateInstance 失败: " + ResultText(r);
    return false;
  }
  return true;
}

}  // namespace

VulkanDeviceInfo QueryVulkanInfo() {
  VulkanDeviceInfo info;
  uint32_t loader_version = VK_API_VERSION_1_0;
  if (auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
          vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"))) {
    if (enumerate_version(&loader_version) != VK_SUCCESS) {
      loader_version = VK_API_VERSION_1_0;
    }
  }
  info.loader_version = VersionText(loader_version);

  VkInstance instance = VK_NULL_HANDLE;
  std::string error;
  if (!CreateInstance({}, &instance, &error)) {
    info.error = error;
    return info;
  }

  uint32_t count = 0;
  VkResult r = vkEnumeratePhysicalDevices(instance, &count, nullptr);
  if (r != VK_SUCCESS || count == 0) {
    info.error = "未发现 Vulkan 物理设备 (" + ResultText(r) + ")";
    vkDestroyInstance(instance, nullptr);
    return info;
  }
  std::vector<VkPhysicalDevice> devices(count);
  r = vkEnumeratePhysicalDevices(instance, &count, devices.data());
  if (r != VK_SUCCESS || count == 0) {
    info.error = "vkEnumeratePhysicalDevices 失败: " + ResultText(r);
    vkDestroyInstance(instance, nullptr);
    return info;
  }

  VkPhysicalDeviceProperties props{};
  vkGetPhysicalDeviceProperties(devices[0], &props);
  info.available = true;
  info.device_name = props.deviceName;
  info.api_version = VersionText(props.apiVersion);
  char driver[48];
  std::snprintf(driver, sizeof(driver), "0x%08X", props.driverVersion);
  info.driver_version = driver;
  vkDestroyInstance(instance, nullptr);
  return info;
}

std::string FormatVulkanInfo(const VulkanDeviceInfo& info) {
  if (!info.available) {
    return "Vulkan: 不可用 (" + (info.error.empty() ? "unknown" : info.error) + ")";
  }
  return "Vulkan: loader " + info.loader_version + " | " + info.device_name + " | API " +
         info.api_version + " | driver " + info.driver_version;
}

std::string RunVulkanSurfaceProbe(ANativeWindow* window, int frames) {
  if (!window) return "ERROR: 没有可用的 Surface";
  frames = std::clamp(frames, 1, 600);

  const int win_width = ANativeWindow_getWidth(window);
  const int win_height = ANativeWindow_getHeight(window);

  PFN_vkGetInstanceProcAddr get_instance_proc = &vkGetInstanceProcAddr;

  VkInstance instance = VK_NULL_HANDLE;
  const std::vector<const char*> extensions = {VK_KHR_SURFACE_EXTENSION_NAME,
                                               VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
  std::string error;
  if (!CreateInstance(extensions, &instance, &error)) return "ERROR: " + error;

  auto destroy_instance = reinterpret_cast<PFN_vkDestroyInstance>(
      get_instance_proc(instance, "vkDestroyInstance"));
  auto create_android_surface = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
      get_instance_proc(instance, "vkCreateAndroidSurfaceKHR"));
  auto destroy_surface =
      reinterpret_cast<PFN_vkDestroySurfaceKHR>(get_instance_proc(instance, "vkDestroySurfaceKHR"));
  auto get_surface_support = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(
      get_instance_proc(instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
  auto get_surface_caps = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR>(
      get_instance_proc(instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
  auto get_surface_formats = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceFormatsKHR>(
      get_instance_proc(instance, "vkGetPhysicalDeviceSurfaceFormatsKHR"));
  auto get_surface_modes = reinterpret_cast<PFN_vkGetPhysicalDeviceSurfacePresentModesKHR>(
      get_instance_proc(instance, "vkGetPhysicalDeviceSurfacePresentModesKHR"));
  auto destroy_swapchain = reinterpret_cast<PFN_vkDestroySwapchainKHR>(
      get_instance_proc(instance, "vkDestroySwapchainKHR"));
  auto create_swapchain = reinterpret_cast<PFN_vkCreateSwapchainKHR>(
      get_instance_proc(instance, "vkCreateSwapchainKHR"));
  auto get_swapchain_images = reinterpret_cast<PFN_vkGetSwapchainImagesKHR>(
      get_instance_proc(instance, "vkGetSwapchainImagesKHR"));
  auto acquire_next_image = reinterpret_cast<PFN_vkAcquireNextImageKHR>(
      get_instance_proc(instance, "vkAcquireNextImageKHR"));
  auto queue_present = reinterpret_cast<PFN_vkQueuePresentKHR>(
      get_instance_proc(instance, "vkQueuePresentKHR"));

  if (!create_android_surface || !destroy_surface || !get_surface_support || !get_surface_caps ||
      !get_surface_formats || !get_surface_modes || !create_swapchain || !destroy_swapchain ||
      !get_swapchain_images || !acquire_next_image || !queue_present) {
    if (destroy_instance) destroy_instance(instance, nullptr);
    return "ERROR: Vulkan surface/swapchain 函数未找到";
  }

  auto finish = [&](const std::string& message) {
    if (destroy_instance) destroy_instance(instance, nullptr);
    return message;
  };

  VkAndroidSurfaceCreateInfoKHR surface_ci{};
  surface_ci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
  surface_ci.window = window;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  VkResult r = create_android_surface(instance, &surface_ci, nullptr, &surface);
  if (r != VK_SUCCESS) return finish("ERROR: vkCreateAndroidSurfaceKHR 失败: " + ResultText(r));

  uint32_t device_count = 0;
  r = vkEnumeratePhysicalDevices(instance, &device_count, nullptr);
  if (r != VK_SUCCESS || device_count == 0) {
    destroy_surface(instance, surface, nullptr);
    return finish("ERROR: 没有 Vulkan 物理设备");
  }
  std::vector<VkPhysicalDevice> devices(device_count);
  vkEnumeratePhysicalDevices(instance, &device_count, devices.data());

  VkPhysicalDevice physical_device = VK_NULL_HANDLE;
  uint32_t queue_family = 0;
  bool found = false;
  for (VkPhysicalDevice dev : devices) {
    uint32_t ext_count = 0;
    vkEnumerateDeviceExtensionProperties(dev, nullptr, &ext_count, nullptr);
    std::vector<VkExtensionProperties> ext(ext_count);
    vkEnumerateDeviceExtensionProperties(dev, nullptr, &ext_count, ext.data());
    bool has_swapchain = false;
    for (const auto& e : ext) {
      if (std::strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) has_swapchain = true;
    }
    if (!has_swapchain) continue;

    uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(dev, &family_count, nullptr);
    std::vector<VkQueueFamilyProperties> families(family_count);
    vkGetPhysicalDeviceQueueFamilyProperties(dev, &family_count, families.data());
    for (uint32_t i = 0; i < family_count; ++i) {
      if (!(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
      VkBool32 present = VK_FALSE;
      if (get_surface_support(dev, i, surface, &present) == VK_SUCCESS && present) {
        physical_device = dev;
        queue_family = i;
        found = true;
        break;
      }
    }
    if (found) break;
  }
  if (!found) {
    destroy_surface(instance, surface, nullptr);
    return finish("ERROR: 没有同时支持图形与呈现的 Vulkan 队列");
  }

  VkPhysicalDeviceProperties props{};
  vkGetPhysicalDeviceProperties(physical_device, &props);

  float priority = 1.0f;
  VkDeviceQueueCreateInfo queue_ci{};
  queue_ci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  queue_ci.queueFamilyIndex = queue_family;
  queue_ci.queueCount = 1;
  queue_ci.pQueuePriorities = &priority;

  const char* device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
  VkDeviceCreateInfo device_ci{};
  device_ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  device_ci.queueCreateInfoCount = 1;
  device_ci.pQueueCreateInfos = &queue_ci;
  device_ci.enabledExtensionCount = 1;
  device_ci.ppEnabledExtensionNames = device_extensions;

  VkDevice device = VK_NULL_HANDLE;
  r = vkCreateDevice(physical_device, &device_ci, nullptr, &device);
  if (r != VK_SUCCESS) {
    destroy_surface(instance, surface, nullptr);
    return finish("ERROR: vkCreateDevice 失败: " + ResultText(r));
  }
  VkQueue queue = VK_NULL_HANDLE;
  vkGetDeviceQueue(device, queue_family, 0, &queue);

  auto fail_device = [&](const std::string& message) {
    vkDestroyDevice(device, nullptr);
    destroy_surface(instance, surface, nullptr);
    return finish(message);
  };

  VkSurfaceCapabilitiesKHR caps{};
  r = get_surface_caps(physical_device, surface, &caps);
  if (r != VK_SUCCESS) return fail_device("ERROR: 读取 surface 能力失败: " + ResultText(r));

  VkExtent2D extent = caps.currentExtent;
  if (extent.width == 0xFFFFFFFFu || extent.height == 0xFFFFFFFFu) {
    extent.width = static_cast<uint32_t>(std::clamp(win_width > 0 ? win_width : 1280, 64, 8192));
    extent.height = static_cast<uint32_t>(std::clamp(win_height > 0 ? win_height : 720, 64, 8192));
    extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    extent.height =
        std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);
  }
  if (extent.width == 0 || extent.height == 0) {
    return fail_device("ERROR: surface 尺寸为 0");
  }

  uint32_t format_count = 0;
  get_surface_formats(physical_device, surface, &format_count, nullptr);
  if (format_count == 0) return fail_device("ERROR: surface 没有可用格式");
  std::vector<VkSurfaceFormatKHR> formats(format_count);
  get_surface_formats(physical_device, surface, &format_count, formats.data());
  VkSurfaceFormatKHR chosen_format = formats[0];
  for (const auto& f : formats) {
    if (f.format == VK_FORMAT_R8G8B8A8_UNORM ||
        f.format == VK_FORMAT_B8G8R8A8_UNORM) {
      chosen_format = f;
      if (f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) break;
    }
  }

  uint32_t mode_count = 0;
  get_surface_modes(physical_device, surface, &mode_count, nullptr);
  std::vector<VkPresentModeKHR> modes(mode_count);
  if (mode_count > 0) get_surface_modes(physical_device, surface, &mode_count, modes.data());
  VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
  for (auto m : modes) {
    if (m == VK_PRESENT_MODE_FIFO_KHR) {
      present_mode = m;
      break;
    }
  }

  VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
    if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) {
      composite = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
    } else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) {
      composite = VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
    } else {
      composite = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    }
  }

  uint32_t image_count = std::max(caps.minImageCount + 1, 3u);
  if (caps.maxImageCount > 0) image_count = std::min(image_count, caps.maxImageCount);

  VkSwapchainCreateInfoKHR swap_ci{};
  swap_ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  swap_ci.surface = surface;
  swap_ci.minImageCount = image_count;
  swap_ci.imageFormat = chosen_format.format;
  swap_ci.imageColorSpace = chosen_format.colorSpace;
  swap_ci.imageExtent = extent;
  swap_ci.imageArrayLayers = 1;
  swap_ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  swap_ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  swap_ci.preTransform = caps.currentTransform;
  swap_ci.compositeAlpha = composite;
  swap_ci.presentMode = present_mode;
  swap_ci.clipped = VK_TRUE;

  VkSwapchainKHR swapchain = VK_NULL_HANDLE;
  r = create_swapchain(device, &swap_ci, nullptr, &swapchain);
  if (r != VK_SUCCESS) return fail_device("ERROR: vkCreateSwapchainKHR 失败: " + ResultText(r));

  auto fail_swapchain = [&](const std::string& message) {
    destroy_swapchain(device, swapchain, nullptr);
    return fail_device(message);
  };

  uint32_t swap_images = 0;
  get_swapchain_images(device, swapchain, &swap_images, nullptr);
  std::vector<VkImage> images(swap_images);
  get_swapchain_images(device, swapchain, &swap_images, images.data());

  std::vector<VkImageView> image_views;
  for (VkImage image : images) {
    VkImageViewCreateInfo view_ci{};
    view_ci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view_ci.image = image;
    view_ci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_ci.format = chosen_format.format;
    view_ci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view_ci.subresourceRange.levelCount = 1;
    view_ci.subresourceRange.layerCount = 1;
    VkImageView view = VK_NULL_HANDLE;
    r = vkCreateImageView(device, &view_ci, nullptr, &view);
    if (r != VK_SUCCESS) {
      for (auto v : image_views) vkDestroyImageView(device, v, nullptr);
      return fail_swapchain("ERROR: vkCreateImageView 失败: " + ResultText(r));
    }
    image_views.push_back(view);
  }

  auto destroy_views = [&]() {
    for (auto v : image_views) vkDestroyImageView(device, v, nullptr);
  };

  VkAttachmentDescription attachment{};
  attachment.format = chosen_format.format;
  attachment.samples = VK_SAMPLE_COUNT_1_BIT;
  attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

  VkAttachmentReference attachment_ref{};
  attachment_ref.attachment = 0;
  attachment_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

  VkSubpassDescription subpass{};
  subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  subpass.colorAttachmentCount = 1;
  subpass.pColorAttachments = &attachment_ref;

  VkSubpassDependency dependency{};
  dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
  dependency.dstSubpass = 0;
  dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

  VkRenderPassCreateInfo render_pass_ci{};
  render_pass_ci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
  render_pass_ci.attachmentCount = 1;
  render_pass_ci.pAttachments = &attachment;
  render_pass_ci.subpassCount = 1;
  render_pass_ci.pSubpasses = &subpass;
  render_pass_ci.dependencyCount = 1;
  render_pass_ci.pDependencies = &dependency;

  VkRenderPass render_pass = VK_NULL_HANDLE;
  r = vkCreateRenderPass(device, &render_pass_ci, nullptr, &render_pass);
  if (r != VK_SUCCESS) {
    destroy_views();
    return fail_swapchain("ERROR: vkCreateRenderPass 失败: " + ResultText(r));
  }

  std::vector<VkFramebuffer> framebuffers;
  for (auto view : image_views) {
    VkFramebufferCreateInfo fb_ci{};
    fb_ci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fb_ci.renderPass = render_pass;
    fb_ci.attachmentCount = 1;
    fb_ci.pAttachments = &view;
    fb_ci.width = extent.width;
    fb_ci.height = extent.height;
    fb_ci.layers = 1;
    VkFramebuffer fb = VK_NULL_HANDLE;
    r = vkCreateFramebuffer(device, &fb_ci, nullptr, &fb);
    if (r != VK_SUCCESS) {
      for (auto f : framebuffers) vkDestroyFramebuffer(device, f, nullptr);
      vkDestroyRenderPass(device, render_pass, nullptr);
      destroy_views();
      return fail_swapchain("ERROR: vkCreateFramebuffer 失败: " + ResultText(r));
    }
    framebuffers.push_back(fb);
  }

  auto destroy_render_targets = [&]() {
    for (auto f : framebuffers) vkDestroyFramebuffer(device, f, nullptr);
    vkDestroyRenderPass(device, render_pass, nullptr);
    destroy_views();
  };

  VkCommandPoolCreateInfo pool_ci{};
  pool_ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pool_ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  pool_ci.queueFamilyIndex = queue_family;
  VkCommandPool command_pool = VK_NULL_HANDLE;
  r = vkCreateCommandPool(device, &pool_ci, nullptr, &command_pool);
  if (r != VK_SUCCESS) {
    destroy_render_targets();
    return fail_swapchain("ERROR: vkCreateCommandPool 失败: " + ResultText(r));
  }

  VkCommandBufferAllocateInfo alloc_ci{};
  alloc_ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  alloc_ci.commandPool = command_pool;
  alloc_ci.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc_ci.commandBufferCount = 1;
  VkCommandBuffer command_buffer = VK_NULL_HANDLE;
  r = vkAllocateCommandBuffers(device, &alloc_ci, &command_buffer);
  if (r != VK_SUCCESS) {
    vkDestroyCommandPool(device, command_pool, nullptr);
    destroy_render_targets();
    return fail_swapchain("ERROR: vkAllocateCommandBuffers 失败: " + ResultText(r));
  }

  VkSemaphoreCreateInfo sem_ci{};
  sem_ci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  VkSemaphore image_available = VK_NULL_HANDLE;
  VkSemaphore render_finished = VK_NULL_HANDLE;
  r = vkCreateSemaphore(device, &sem_ci, nullptr, &image_available);
  if (r == VK_SUCCESS) r = vkCreateSemaphore(device, &sem_ci, nullptr, &render_finished);
  if (r != VK_SUCCESS) {
    if (image_available) vkDestroySemaphore(device, image_available, nullptr);
    vkDestroyCommandPool(device, command_pool, nullptr);
    destroy_render_targets();
    return fail_swapchain("ERROR: vkCreateSemaphore 失败: " + ResultText(r));
  }

  int presented = 0;
  std::string frame_error;
  for (int frame = 0; frame < frames; ++frame) {
    uint32_t image_index = 0;
    r = acquire_next_image(device, swapchain, UINT64_MAX, image_available, VK_NULL_HANDLE,
                           &image_index);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) {
      frame_error = "surface 已变化 (" + ResultText(r) + ")";
      break;
    }
    if (r != VK_SUCCESS) {
      frame_error = "vkAcquireNextImageKHR 失败: " + ResultText(r);
      break;
    }
    if (image_index >= framebuffers.size()) {
      frame_error = "swapchain 图像索引越界";
      break;
    }

    vkResetCommandBuffer(command_buffer, 0);
    VkCommandBufferBeginInfo begin_ci{};
    begin_ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin_ci.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(command_buffer, &begin_ci);

    const float t = float(frame) / float(std::max(1, frames - 1));
    VkClearValue clear{};
    clear.color.float32[0] = 0.05f + 0.18f * t;
    clear.color.float32[1] = 0.07f + 0.10f * t;
    clear.color.float32[2] = 0.12f + 0.05f * (1.0f - t);
    clear.color.float32[3] = 1.0f;

    VkRenderPassBeginInfo rp_begin{};
    rp_begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rp_begin.renderPass = render_pass;
    rp_begin.framebuffer = framebuffers[image_index];
    rp_begin.renderArea.offset = {0, 0};
    rp_begin.renderArea.extent = extent;
    rp_begin.clearValueCount = 1;
    rp_begin.pClearValues = &clear;
    vkCmdBeginRenderPass(command_buffer, &rp_begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdEndRenderPass(command_buffer);
    vkEndCommandBuffer(command_buffer);

    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &image_available;
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_buffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &render_finished;
    r = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
    if (r != VK_SUCCESS) {
      frame_error = "vkQueueSubmit 失败: " + ResultText(r);
      break;
    }
    vkQueueWaitIdle(queue);

    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &render_finished;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain;
    present.pImageIndices = &image_index;
    r = queue_present(queue, &present);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) {
      ++presented;
      frame_error = "surface 在呈现时变化 (" + ResultText(r) + ")";
      break;
    }
    if (r != VK_SUCCESS) {
      frame_error = "vkQueuePresentKHR 失败: " + ResultText(r);
      break;
    }
    vkQueueWaitIdle(queue);
    ++presented;
  }

  vkDeviceWaitIdle(device);
  vkDestroySemaphore(device, render_finished, nullptr);
  vkDestroySemaphore(device, image_available, nullptr);
  vkDestroyCommandPool(device, command_pool, nullptr);
  destroy_render_targets();
  destroy_swapchain(device, swapchain, nullptr);
  vkDestroyDevice(device, nullptr);
  destroy_surface(instance, surface, nullptr);
  destroy_instance(instance, nullptr);

  char summary[256];
  std::snprintf(summary, sizeof(summary), " (设备: %s, %ux%u, %d/%d 帧)", props.deviceName,
                extent.width, extent.height, presented, frames);
  if (!frame_error.empty()) {
    return "ERROR: Vulkan 呈现测试中断: " + frame_error + summary;
  }
  if (presented == 0) {
    return std::string("ERROR: Vulkan 未呈现任何帧") + summary;
  }
  return "OK: Vulkan 呈现测试通过" + std::string(summary);
}

}  // namespace mcla::android

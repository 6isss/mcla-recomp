#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <sys/sysinfo.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "android_vulkan.h"
#include "mcla_android_core.h"

#if defined(MCLA_ANDROID_WITH_RUNTIME) && MCLA_ANDROID_WITH_RUNTIME
extern "C" int MclaAndroidRunGame(ANativeWindow* window, const char* game_dir,
                                  const char* config_path);
#endif

namespace {

constexpr const char* kLogTag = "MclaAndroid";

std::string FromJString(JNIEnv* env, jstring value) {
  if (!value) return {};
  const char* chars = env->GetStringUTFChars(value, nullptr);
  if (!chars) return {};
  std::string out(chars);
  env->ReleaseStringUTFChars(value, chars);
  return out;
}

jstring ToJString(JNIEnv* env, const std::string& value) {
  return env->NewStringUTF(value.c_str());
}

std::string AbiName() {
#if defined(__arm64__) || defined(__aarch64__)
  return "arm64-v8a";
#elif defined(__x86_64__)
  return "x86_64";
#elif defined(__arm__)
  return "armeabi-v7a";
#elif defined(__i386__)
  return "x86";
#else
  return "unknown";
#endif
}

std::string BuildDiagnostics() {
  std::string out;
  out += "MCLA Android 移植 0.1.0 (native core)\n";
  out += "ABI: " + AbiName() + " (" + (sizeof(void*) == 8 ? "64-bit" : "32-bit") + ")\n";
  const unsigned cores = std::thread::hardware_concurrency();
  out += "CPU: " + std::to_string(cores) + " 核 | 页大小: " +
         std::to_string(sysconf(_SC_PAGESIZE)) + " 字节\n";

  struct sysinfo info {};
  if (sysinfo(&info) == 0) {
    const double unit = 1024.0 * 1024.0;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "内存: %.2f GiB (可用 %.2f GiB)\n",
                  double(info.totalram) * info.mem_unit / unit / 1024.0,
                  double(info.freeram) * info.mem_unit / unit / 1024.0);
    out += buf;
  }

  out += mcla::android::FormatVulkanInfo(mcla::android::QueryVulkanInfo());
  out += "\n";
  if (mcla::android::RuntimeBuildStatus() == std::string("LINKED")) {
    out += "ReXGlue 运行时: 已链接 (MCLA_ANDROID_WITH_RUNTIME=ON)";
  } else {
    out += "ReXGlue 运行时: 未链接 (需用户 ISO 生成代码与 SDK 交叉编译)";
  }
  return out;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeDiagnostics(JNIEnv* env, jclass) {
  return ToJString(env, BuildDiagnostics());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeRuntimeStatus(JNIEnv* env, jclass) {
  std::string out;
  if (mcla::android::RuntimeBuildStatus() == std::string("LINKED")) {
    out += "ReXGlue Android 运行时: 已链接\n";
  } else {
    out += "ReXGlue Android 运行时: NOT_BUILT\n";
    out +=
        "原因: 仓库本身不含游戏代码或资源；recompiled 代码必须在构建机用用户自己的\n"
        "Xbox 360 光盘镜像 (Midnight Club: Los Angeles Complete Edition, 545407F8)\n"
        "通过 ReXGlue codegen 生成，并以 Android NDK 交叉编译 SDK 后链接进本 APK。\n"
        "当前 APK 包含 Android 宿主层、配置/数据校验、画面适配计算与 Vulkan 呈现探针。\n";
  }
  out += "原生核心: 0.1.0 | ABI: " + AbiName() + "\n";
  return ToJString(env, out);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_mcla_android_NativeBridge_nativeRuntimeAvailable(JNIEnv*, jclass) {
  return mcla::android::RuntimeBuildStatus() == std::string("LINKED") ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_mcla_android_NativeBridge_nativeDefaultConfig(JNIEnv* env, jclass) {
  const auto settings = mcla::android::DefaultSettings();
  jclass string_class = env->FindClass("java/lang/String");
  if (!string_class) return nullptr;
  jobjectArray result = env->NewObjectArray(static_cast<jsize>(settings.size()), string_class,
                                            nullptr);
  if (!result) return nullptr;
  for (jsize i = 0; i < static_cast<jsize>(settings.size()); ++i) {
    const std::string line = settings[static_cast<size_t>(i)].first + "=" +
                             settings[static_cast<size_t>(i)].second;
    jstring item = ToJString(env, line);
    env->SetObjectArrayElement(result, i, item);
    env->DeleteLocalRef(item);
  }
  return result;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeValidateGameDir(JNIEnv* env, jclass, jstring jdir) {
  const std::string dir = FromJString(env, jdir);
  return ToJString(env, mcla::android::FormatGameDataReport(
                            mcla::android::ValidateGameDirectory(dir)));
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeWriteConfig(JNIEnv* env, jclass, jstring jpath,
                                                     jobjectArray jkeys, jobjectArray jvalues) {
  const std::string path = FromJString(env, jpath);
  if (!jkeys || !jvalues) return ToJString(env, "配置参数为空");
  const jsize key_count = env->GetArrayLength(jkeys);
  const jsize value_count = env->GetArrayLength(jvalues);
  if (key_count != value_count) return ToJString(env, "配置键与值数量不一致");
  std::vector<std::pair<std::string, std::string>> settings;
  settings.reserve(static_cast<size_t>(key_count));
  for (jsize i = 0; i < key_count; ++i) {
    auto key_obj = static_cast<jstring>(env->GetObjectArrayElement(jkeys, i));
    auto value_obj = static_cast<jstring>(env->GetObjectArrayElement(jvalues, i));
    std::string key = FromJString(env, key_obj);
    std::string value = FromJString(env, value_obj);
    if (key_obj) env->DeleteLocalRef(key_obj);
    if (value_obj) env->DeleteLocalRef(value_obj);
    settings.emplace_back(std::move(key), std::move(value));
  }
  const std::string error = mcla::android::WriteMclaToml(path, settings);
  __android_log_print(error.empty() ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, kLogTag,
                      "write config %s: %s", path.c_str(),
                      error.empty() ? "ok" : error.c_str());
  return ToJString(env, error);
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_mcla_android_NativeBridge_nativeComputeAspect(JNIEnv* env, jclass, jstring jselection,
                                                       jint display_width, jint display_height) {
  const std::string selection = FromJString(env, jselection);
  const auto aspect = mcla::android::ComputeAspect(
      selection, display_width > 0 ? uint32_t(display_width) : 0,
      display_height > 0 ? uint32_t(display_height) : 0);
  jfloatArray result = env->NewFloatArray(4);
  if (!result) return nullptr;
  const jfloat values[4] = {static_cast<jfloat>(aspect.guest_width),
                            static_cast<jfloat>(aspect.guest_height),
                            aspect.wide ? 1.0f : 0.0f,
                            static_cast<jfloat>(aspect.hud_correction)};
  env->SetFloatArrayRegion(result, 0, 4, values);
  return result;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeRunVulkanProbe(JNIEnv* env, jclass, jobject jsurface,
                                                        jint frames) {
  if (!jsurface) return ToJString(env, "ERROR: 没有可用的 Surface");
  ANativeWindow* window = ANativeWindow_fromSurface(env, jsurface);
  if (!window) return ToJString(env, "ERROR: ANativeWindow_fromSurface 失败");
  const std::string result = mcla::android::RunVulkanSurfaceProbe(window, frames);
  ANativeWindow_release(window);
  __android_log_print(ANDROID_LOG_INFO, kLogTag, "vulkan probe: %s", result.c_str());
  return ToJString(env, result);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_mcla_android_NativeBridge_nativeRunGame(JNIEnv* env, jclass, jobject jsurface,
                                                 jstring jgame_dir, jstring jconfig_path) {
  const std::string game_dir = FromJString(env, jgame_dir);
  const std::string config_path = FromJString(env, jconfig_path);
  const auto data = mcla::android::ValidateGameDirectory(game_dir);
  if (!data.ok) {
    return ToJString(env, std::string("错误: 游戏数据未就绪\n") +
                              mcla::android::FormatGameDataReport(data));
  }
#if defined(MCLA_ANDROID_WITH_RUNTIME) && MCLA_ANDROID_WITH_RUNTIME
  if (!jsurface) return ToJString(env, "错误: Surface 尚未创建");
  ANativeWindow* window = ANativeWindow_fromSurface(env, jsurface);
  if (!window) return ToJString(env, "错误: ANativeWindow_fromSurface 失败");
  const int code = MclaAndroidRunGame(window, game_dir.c_str(), config_path.c_str());
  ANativeWindow_release(window);
  return ToJString(env, code == 0 ? std::string("游戏运行时已正常退出")
                                  : "游戏运行时退出，代码 " + std::to_string(code));
#else
  (void)jsurface;
  (void)config_path;
  std::string out =
      "无法启动游戏: 本 APK 未链接 ReXGlue Android 生成代码与运行时 (MCLA_ANDROID_WITH_RUNTIME=OFF)。\n"
      "游戏数据检查通过，说明安装目录与 Title ID 正确。\n"
      "请按 android/README.md 的说明用自有 ISO 生成代码并重新构建；\n"
      "在此之前可在下方运行 Vulkan 呈现探针验证 Android 显示链路。\n";
  return ToJString(env, out);
#endif
}

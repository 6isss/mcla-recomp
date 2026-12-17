plugins {
    id("com.android.application")
}

val mclaWithRuntime =
    (project.findProperty("mcla.android.withRuntime") as String?)?.toBoolean() ?: false
val mclaRexsdkDir = project.findProperty("mcla.android.rexsdkDir") as String?
val mclaRuntimeLib = project.findProperty("mcla.android.runtimeLib") as String?
val mclaRuntimeExtraLibs = project.findProperty("mcla.android.runtimeExtraLibs") as String?
val mclaCmakeVersion =
    (project.findProperty("mcla.android.cmakeVersion") as String?) ?: "3.22.1"
val mclaAbisProperty = project.findProperty("mcla.android.abis") as String?
val mclaAbis = mclaAbisProperty?.split(",")?.map { it.trim() }?.filter { it.isNotEmpty() }
    ?: if (mclaWithRuntime && !mclaRuntimeLib.isNullOrBlank()) {
        // A prebuilt runtime library has one ABI; default to arm64-v8a and let
        // -Pmcla.android.abis=... override it.
        listOf("arm64-v8a")
    } else {
        listOf("arm64-v8a", "x86_64")
    }
val mclaCmakeArguments = mutableListOf("-DANDROID_STL=c++_shared")
if (mclaWithRuntime) {
    mclaCmakeArguments += "-DMCLA_ANDROID_WITH_RUNTIME=ON"
    if (!mclaRexsdkDir.isNullOrBlank()) {
        mclaCmakeArguments += "-DREXSDK_DIR=$mclaRexsdkDir"
    }
    if (!mclaRuntimeLib.isNullOrBlank()) {
        mclaCmakeArguments += "-DREXGLUE_ANDROID_RUNTIME_LIB=$mclaRuntimeLib"
    }
    if (!mclaRuntimeExtraLibs.isNullOrBlank()) {
        mclaCmakeArguments += "-DREXGLUE_ANDROID_RUNTIME_EXTRA_LIBS=$mclaRuntimeExtraLibs"
    }
}

android {
    namespace = "com.mcla.android"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.mcla.android"
        minSdk = 26
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0-android"

        ndk {
            abiFilters += mclaAbis
        }

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++20", "-Wall", "-Wextra", "-Wpedantic")
                arguments += mclaCmakeArguments
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = mclaCmakeVersion
        }
    }

    buildTypes {
        debug {
            isMinifyEnabled = false
        }
        release {
            isMinifyEnabled = false
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
    }
}

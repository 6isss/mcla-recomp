package com.mcla.android;

import android.view.Surface;

final class NativeBridge {
    static {
        System.loadLibrary("mcla_android");
    }

    private NativeBridge() {}

    static native String nativeDiagnostics();
    static native String nativeRuntimeStatus();
    static native boolean nativeRuntimeAvailable();
    static native String[] nativeDefaultConfig();
    static native String nativeValidateGameDir(String dir);
    static native String nativeWriteConfig(String path, String[] keys, String[] values);
    static native float[] nativeComputeAspect(String selection, int displayWidth, int displayHeight);
    static native String nativeRunVulkanProbe(Surface surface, int frames);
    static native String nativeRunGame(Surface surface, String gameDir, String configPath);
}

package com.mcla.android;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

public class GameActivity extends Activity {
    static final String EXTRA_GAME_DIR = "game_dir";
    static final String EXTRA_CONFIG_PATH = "config_path";

    private TextView statusText;
    private TextView probeResultText;
    private SurfaceView surfaceView;
    private Button probeButton;
    private Button runButton;

    private volatile Surface currentSurface;
    private volatile boolean surfaceReady;
    private String gameDir = "";
    private String configPath = "";
    private boolean busy;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        gameDir = getIntent().getStringExtra(EXTRA_GAME_DIR);
        configPath = getIntent().getStringExtra(EXTRA_CONFIG_PATH);
        if (gameDir == null) gameDir = "";
        if (configPath == null) configPath = "";

        setContentView(buildUi());
        refreshStatus();
    }

    private int dp(int value) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value,
                getResources().getDisplayMetrics()));
    }

    private View buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(MainActivity.BG);
        int pad = dp(16);
        root.setPadding(pad, pad, pad, pad);

        LinearLayout header = new LinearLayout(this);
        header.setOrientation(LinearLayout.HORIZONTAL);
        header.setGravity(Gravity.CENTER_VERTICAL);

        Button back = new Button(this);
        back.setText("‹ 返回");
        back.setTextColor(MainActivity.TEXT_PRIMARY);
        back.setAllCaps(false);
        back.setOnClickListener(v -> finish());
        header.addView(back);

        TextView title = new TextView(this);
        title.setText("游戏运行时 / Vulkan 显示测试");
        title.setTextColor(MainActivity.TEXT_PRIMARY);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setPadding(dp(8), 0, 0, 0);
        header.addView(title);
        root.addView(header);

        ScrollView scroll = new ScrollView(this);
        LinearLayout.LayoutParams scrollLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1.0f);
        scrollLp.topMargin = dp(8);
        root.addView(scroll, scrollLp);

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(content);

        statusText = new TextView(this);
        statusText.setTextColor(MainActivity.TEXT_PRIMARY);
        statusText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        statusText.setTypeface(Typeface.MONOSPACE);
        statusText.setTextIsSelectable(true);
        statusText.setLineSpacing(0f, 1.15f);
        content.addView(statusText);

        surfaceView = new SurfaceView(this);
        LinearLayout.LayoutParams surfaceLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(180));
        surfaceLp.topMargin = dp(10);
        surfaceView.setLayoutParams(surfaceLp);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.BLACK);
        bg.setCornerRadius(dp(8));
        surfaceView.setBackground(bg);
        surfaceView.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override
            public void surfaceCreated(SurfaceHolder holder) {
                currentSurface = holder.getSurface();
                surfaceReady = true;
                updateButtons();
            }

            @Override
            public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                currentSurface = holder.getSurface();
                surfaceReady = true;
                updateButtons();
            }

            @Override
            public void surfaceDestroyed(SurfaceHolder holder) {
                surfaceReady = false;
                currentSurface = null;
                updateButtons();
            }
        });
        content.addView(surfaceView);

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams btnRowLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        btnRowLp.topMargin = dp(10);
        buttons.setLayoutParams(btnRowLp);

        probeButton = makeButton("运行 Vulkan 呈现测试");
        probeButton.setOnClickListener(v -> runVulkanProbe());
        buttons.addView(probeButton);

        runButton = makeButton("尝试启动游戏运行时");
        LinearLayout.LayoutParams runLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        runLp.leftMargin = dp(8);
        runButton.setLayoutParams(runLp);
        runButton.setOnClickListener(v -> runGame());
        buttons.addView(runButton);
        content.addView(buttons);

        probeResultText = new TextView(this);
        probeResultText.setText("显示测试结果将出现在这里。");
        probeResultText.setTextColor(MainActivity.TEXT_SECONDARY);
        probeResultText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        probeResultText.setTypeface(Typeface.MONOSPACE);
        probeResultText.setPadding(0, dp(10), 0, dp(24));
        probeResultText.setTextIsSelectable(true);
        content.addView(probeResultText);
        updateButtons();

        return root;
    }

    private Button makeButton(String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextColor(Color.BLACK);
        b.setAllCaps(false);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(MainActivity.ACCENT);
        bg.setCornerRadius(dp(8));
        b.setBackground(bg);
        b.setPadding(dp(12), dp(8), dp(12), dp(8));
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        return b;
    }

    private void updateButtons() {
        boolean enabled = surfaceReady && !busy;
        if (probeButton != null) probeButton.setEnabled(enabled);
        if (runButton != null) runButton.setEnabled(enabled);
    }

    private void refreshStatus() {
        StringBuilder out = new StringBuilder();
        out.append(NativeBridge.nativeRuntimeStatus()).append("\n");
        out.append("游戏目录: ").append(gameDir).append("\n");
        out.append("配置文件: ").append(configPath).append("\n\n");
        out.append(NativeBridge.nativeValidateGameDir(gameDir));
        statusText.setText(out.toString());
    }

    private void runVulkanProbe() {
        Surface surface = currentSurface;
        if (surface == null || !surfaceReady) {
            Toast.makeText(this, "Surface 尚未就绪", Toast.LENGTH_SHORT).show();
            return;
        }
        if (busy) return;
        busy = true;
        updateButtons();
        probeResultText.setTextColor(MainActivity.TEXT_SECONDARY);
        probeResultText.setText("Vulkan 呈现测试中… (12 帧，使用 VK_KHR_android_surface + swapchain)");
        new Thread(() -> {
            final String result = NativeBridge.nativeRunVulkanProbe(surface, 12);
            runOnUiThread(() -> {
                busy = false;
                updateButtons();
                if (result != null && result.startsWith("OK:")) {
                    probeResultText.setTextColor(MainActivity.OK_COLOR);
                } else {
                    probeResultText.setTextColor(MainActivity.ERR_COLOR);
                }
                probeResultText.setText(result == null ? "无返回结果" : result);
            });
        }, "mcla-vulkan-probe").start();
    }

    private void runGame() {
        Surface surface = currentSurface;
        if (surface == null || !surfaceReady) {
            Toast.makeText(this, "Surface 尚未就绪", Toast.LENGTH_SHORT).show();
            return;
        }
        if (busy) return;
        busy = true;
        updateButtons();
        statusText.setText("检查并尝试启动游戏运行时…");
        new Thread(() -> {
            final String result = NativeBridge.nativeRunGame(surface, gameDir, configPath);
            runOnUiThread(() -> {
                busy = false;
                updateButtons();
                refreshStatus();
                probeResultText.setTextColor(MainActivity.TEXT_PRIMARY);
                probeResultText.setText(result == null ? "无返回结果" : result);
            });
        }, "mcla-run-game").start();
    }
}

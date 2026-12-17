package com.mcla.android;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.database.Cursor;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

public class MainActivity extends Activity {
    static final int BG = Color.parseColor("#0E1116");
    static final int CARD = Color.parseColor("#171C24");
    static final int CARD_STROKE = Color.parseColor("#26303D");
    static final int TEXT_PRIMARY = Color.parseColor("#E6EAF0");
    static final int TEXT_SECONDARY = Color.parseColor("#9AA4B2");
    static final int ACCENT = Color.parseColor("#FFB300");
    static final int OK_COLOR = Color.parseColor("#7CD992");
    static final int ERR_COLOR = Color.parseColor("#FF7A7A");

    private static final int REQUEST_PICK_GAME_TREE = 1001;

    private final LinkedHashMap<String, String> settings = new LinkedHashMap<>();
    private final Map<String, Spinner> spinners = new LinkedHashMap<>();
    private final Map<String, CheckBox> checkboxes = new LinkedHashMap<>();
    private final Map<String, EditText> textFields = new LinkedHashMap<>();

    private File configFile;
    private File defaultGameDir;

    private TextView diagnosticsText;
    private EditText gameDirEdit;
    private TextView gameReportText;
    private TextView aspectSummaryText;
    private TextView saveStatusText;
    private Spinner aspectSpinner;

    private int displayWidth;
    private int displayHeight;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        configFile = new File(getFilesDir(), "mcla.toml");
        File external = getExternalFilesDir(null);
        defaultGameDir = new File(external != null ? external : getFilesDir(), "game");

        loadDefaultSettings();
        loadSettingsFromToml();

        displayWidth = getResources().getDisplayMetrics().widthPixels;
        displayHeight = getResources().getDisplayMetrics().heightPixels;

        setContentView(buildUi());
        refreshDiagnostics();
        refreshAspectSummary();
    }

    private void loadDefaultSettings() {
        settings.clear();
        String[] defaults = NativeBridge.nativeDefaultConfig();
        if (defaults == null) return;
        for (String line : defaults) {
            int eq = line.indexOf('=');
            if (eq <= 0) continue;
            settings.put(line.substring(0, eq), line.substring(eq + 1));
        }
    }

    private void loadSettingsFromToml() {
        if (!configFile.isFile()) return;
        try (BufferedReader reader = new BufferedReader(new FileReader(configFile))) {
            String line;
            while ((line = reader.readLine()) != null) {
                line = line.trim();
                if (line.isEmpty() || line.startsWith("#")) continue;
                int eq = line.indexOf('=');
                if (eq <= 0) continue;
                String key = line.substring(0, eq).trim();
                String value = line.substring(eq + 1).trim();
                if (key.matches("[A-Za-z0-9_]+") && !value.isEmpty()) {
                    settings.put(key, value);
                }
            }
        } catch (IOException ignored) {
        }
    }

    private static String unquote(String value) {
        if (value == null) return "";
        String v = value.trim();
        if (v.length() >= 2 && v.startsWith("\"") && v.endsWith("\"")) {
            return v.substring(1, v.length() - 1).replace("\\\"", "\"").replace("\\\\", "\\");
        }
        return v;
    }

    private static String tomlString(String value) {
        return "\"" + value.replace("\\", "\\\\").replace("\"", "\\\"") + "\"";
    }

    private static int dp(Activity activity, int value) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value,
                activity.getResources().getDisplayMetrics()));
    }

    private View buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(BG);
        scroll.setFillViewport(true);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(this, 16);
        root.setPadding(pad, pad, pad, pad);
        scroll.addView(root);

        TextView title = new TextView(this);
        title.setText("MCLA Android");
        title.setTextColor(TEXT_PRIMARY);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Midnight Club: Los Angeles — Android 移植宿主 (mcla-recomp)");
        subtitle.setTextColor(TEXT_SECONDARY);
        subtitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        subtitle.setPadding(0, dp(this, 2), 0, dp(this, 12));
        root.addView(subtitle);

        root.addView(buildDiagnosticsCard());
        root.addView(buildGameDataCard());
        root.addView(buildAspectCard());
        root.addView(buildSettingsCard());
        root.addView(buildLaunchCard());

        TextView footer = new TextView(this);
        footer.setText("说明: 本仓库不包含游戏代码、资源或密钥。可运行的游戏需用户在构建机用自有 Xbox 360 光盘镜像生成 recompiled 代码并交叉编译 ReXGlue 运行时；本 APK 不含游戏数据。");
        footer.setTextColor(TEXT_SECONDARY);
        footer.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
        footer.setPadding(dp(this, 4), dp(this, 14), dp(this, 4), dp(this, 24));
        root.addView(footer);

        return scroll;
    }

    private LinearLayout makeCard(String heading) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(CARD);
        bg.setCornerRadius(dp(this, 12));
        bg.setStroke(dp(this, 1), CARD_STROKE);
        card.setBackground(bg);
        int pad = dp(this, 14);
        card.setPadding(pad, pad, pad, pad);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(this, 12);
        card.setLayoutParams(lp);

        TextView headingView = new TextView(this);
        headingView.setText(heading);
        headingView.setTextColor(ACCENT);
        headingView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        headingView.setTypeface(Typeface.DEFAULT_BOLD);
        headingView.setPadding(0, 0, 0, dp(this, 8));
        card.addView(headingView);
        return card;
    }

    private TextView makeMonoText(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(TEXT_PRIMARY);
        tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        tv.setTypeface(Typeface.MONOSPACE);
        tv.setTextIsSelectable(true);
        tv.setLineSpacing(0f, 1.15f);
        return tv;
    }

    private Button makeButton(String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextColor(Color.BLACK);
        b.setAllCaps(false);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(ACCENT);
        bg.setCornerRadius(dp(this, 8));
        b.setBackground(bg);
        b.setPadding(dp(this, 14), dp(this, 8), dp(this, 14), dp(this, 8));
        return b;
    }

    private View buildDiagnosticsCard() {
        LinearLayout card = makeCard("运行状态");
        diagnosticsText = makeMonoText("读取中…");
        card.addView(diagnosticsText);

        Button refresh = makeButton("刷新诊断");
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(this, 10);
        refresh.setLayoutParams(lp);
        refresh.setOnClickListener(v -> refreshDiagnostics());
        card.addView(refresh);
        return card;
    }

    private View buildGameDataCard() {
        LinearLayout card = makeCard("游戏数据");
        TextView hint = new TextView(this);
        hint.setText("将自有光盘镜像用 scripts/extract_game.py 解包后的 game/ 目录放入下方路径（建议应用专属目录，Android 11+ 无需额外存储权限）。");
        hint.setTextColor(TEXT_SECONDARY);
        hint.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        hint.setPadding(0, 0, 0, dp(this, 8));
        card.addView(hint);

        gameDirEdit = new EditText(this);
        gameDirEdit.setText(defaultGameDir.getAbsolutePath());
        gameDirEdit.setTextColor(TEXT_PRIMARY);
        gameDirEdit.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        gameDirEdit.setTypeface(Typeface.MONOSPACE);
        gameDirEdit.setSingleLine(true);
        gameDirEdit.setInputType(InputType.TYPE_TEXT_VARIATION_URI);
        gameDirEdit.setHintTextColor(TEXT_SECONDARY);
        card.addView(gameDirEdit);

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams rowLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rowLp.topMargin = dp(this, 8);
        buttons.setLayoutParams(rowLp);

        Button check = makeButton("检查游戏目录");
        check.setOnClickListener(v -> checkGameDirectory());
        buttons.addView(check);

        Button pick = makeButton("系统文件夹");
        LinearLayout.LayoutParams pickLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        pickLp.leftMargin = dp(this, 8);
        pick.setLayoutParams(pickLp);
        pick.setOnClickListener(v -> openTreePicker());
        buttons.addView(pick);
        card.addView(buttons);

        gameReportText = makeMonoText("尚未检查");
        LinearLayout.LayoutParams reportLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        reportLp.topMargin = dp(this, 10);
        gameReportText.setLayoutParams(reportLp);
        card.addView(gameReportText);
        return card;
    }

    private LinearLayout makeRow(String label) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(this, 4), 0, dp(this, 4));

        TextView labelView = new TextView(this);
        labelView.setText(label);
        labelView.setTextColor(TEXT_PRIMARY);
        labelView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        LinearLayout.LayoutParams labelLp = new LinearLayout.LayoutParams(
                0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.0f);
        row.addView(labelView, labelLp);
        return row;
    }

    private Spinner addSpinnerRow(LinearLayout parent, String key, String label, String[] labels,
                                  String[] values, boolean numeric) {
        LinearLayout row = makeRow(label);
        Spinner spinner = new Spinner(this);
        SpinnerAdapter adapter = new SpinnerAdapter(this, labels);
        spinner.setAdapter(adapter);

        String current = unquote(settings.get(key));
        int selected = 0;
        for (int i = 0; i < values.length; i++) {
            if (values[i].equals(current)) {
                selected = i;
                break;
            }
        }
        spinner.setSelection(selected);
        spinner.setTag(values);
        LinearLayout.LayoutParams spinnerLp = new LinearLayout.LayoutParams(
                dp(this, 170), ViewGroup.LayoutParams.WRAP_CONTENT);
        row.addView(spinner, spinnerLp);
        parent.addView(row);

        spinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(AdapterView<?> parentView, View view, int position, long id) {
                String[] vals = (String[]) spinner.getTag();
                if (numeric) {
                    settings.put(key, vals[position]);
                } else {
                    settings.put(key, tomlString(vals[position]));
                }
                if (key.equals("mcla_aspect_ratio")) refreshAspectSummary();
            }

            @Override
            public void onNothingSelected(AdapterView<?> parentView) {
            }
        });
        spinners.put(key, spinner);
        return spinner;
    }

    private void addCheckboxRow(LinearLayout parent, String key, String label) {
        LinearLayout row = makeRow(label);
        CheckBox box = new CheckBox(this);
        box.setChecked("true".equals(settings.get(key)));
        box.setOnCheckedChangeListener((buttonView, isChecked) ->
                settings.put(key, isChecked ? "true" : "false"));
        row.addView(box);
        parent.addView(row);
        checkboxes.put(key, box);
    }

    private View buildAspectCard() {
        LinearLayout card = makeCard("画面适配 (Android 屏幕)");
        TextView info = new TextView(this);
        info.setText(String.format(Locale.US, "当前屏幕: %d × %d px", displayWidth, displayHeight));
        info.setTextColor(TEXT_SECONDARY);
        info.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        info.setPadding(0, 0, 0, dp(this, 6));
        card.addView(info);

        aspectSpinner = addSpinnerRow(card, "mcla_aspect_ratio", "画幅模式 (mcla_aspect_ratio)",
                new String[]{"自动 (按屏幕)", "16:9", "21:9 (43:18)"},
                new String[]{"auto", "16:9", "43:18"}, false);

        aspectSummaryText = makeMonoText("");
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(this, 8);
        aspectSummaryText.setLayoutParams(lp);
        card.addView(aspectSummaryText);
        return card;
    }

    private View buildSettingsCard() {
        LinearLayout card = makeCard("设置 (mcla.toml)");

        addSpinnerRow(card, "resolution_scale", "分辨率 (resolution_scale)",
                new String[]{"原生 720p (1×)", "2× (1440p)", "3× (2160p)"},
                new String[]{"1", "2", "3"}, true);

        addSpinnerRow(card, "mcla_fps", "帧率上限 (mcla_fps)",
                new String[]{"30 FPS", "40 FPS", "45 FPS", "50 FPS", "60 FPS", "120 FPS", "不限制"},
                new String[]{"30", "40", "45", "50", "60", "120", "0"}, true);

        addSpinnerRow(card, "mcla_gpu_backend", "图形 API (mcla_gpu_backend)",
                new String[]{"Vulkan (Android 唯一后端)"},
                new String[]{"vulkan"}, false);

        addSpinnerRow(card, "mcla_anti_aliasing", "抗锯齿 (mcla_anti_aliasing)",
                new String[]{"MSAA 2× (默认)", "FSR 3.1 原生 AA", "关闭"},
                new String[]{"msaa", "fsr", "off"}, false);

        addSpinnerRow(card, "mcla_upscaling", "FSR 超分 (mcla_upscaling)",
                new String[]{"关闭", "超高质量", "质量", "均衡", "性能"},
                new String[]{"off", "ultra_quality", "quality", "balanced", "performance"}, false);

        addSpinnerRow(card, "mcla_display_gamma", "显示伽马 (mcla_display_gamma)",
                new String[]{"TV (主机默认)", "PC 显示器 (sRGB)"},
                new String[]{"tv", "pc"}, false);

        addSpinnerRow(card, "anisotropic_override", "各向异性过滤 (anisotropic_override)",
                new String[]{"游戏默认 (-1)", "关闭 (0)", "2×", "4×", "8×", "16× (默认)"},
                new String[]{"-1", "0", "2", "3", "4", "5"}, true);

        addSpinnerRow(card, "present_effect", "屏幕缩放滤镜 (present_effect)",
                new String[]{"Bilinear", "FSR 1", "CAS"},
                new String[]{"bilinear", "fsr", "cas"}, false);

        addSpinnerRow(card, "mcla_intro", "开场动画 (mcla_intro)",
                new String[]{"正常", "快速", "跳过"},
                new String[]{"normal", "fast", "skip"}, false);

        addSpinnerRow(card, "mcla_button_prompts", "按键提示 (mcla_button_prompts)",
                new String[]{"跟随手柄", "Xbox", "PlayStation"},
                new String[]{"auto", "xbox", "playstation"}, false);

        addSpinnerRow(card, "user_language", "语言 (user_language)",
                new String[]{"English", "Français", "Deutsch", "Italiano", "Español"},
                new String[]{"1", "4", "3", "6", "5"}, true);

        addCheckboxRow(card, "mcla_ui_interpolate", "平滑 UI (mcla_ui_interpolate)");
        addCheckboxRow(card, "mcla_vibration", "控制器振动 (mcla_vibration)");
        addCheckboxRow(card, "mcla_adaptive_triggers", "DualSense 自适应扳机");
        addCheckboxRow(card, "mcla_single_tile", "单瓦片渲染 (mcla_single_tile)");

        LinearLayout nameRow = makeRow("玩家名称 (user_name)");
        EditText nameEdit = new EditText(this);
        nameEdit.setText(unquote(settings.get("user_name")));
        nameEdit.setTextColor(TEXT_PRIMARY);
        nameEdit.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        nameEdit.setSingleLine(true);
        nameEdit.setInputType(InputType.TYPE_CLASS_TEXT);
        nameEdit.setHintTextColor(TEXT_SECONDARY);
        LinearLayout.LayoutParams nameLp = new LinearLayout.LayoutParams(
                dp(this, 170), ViewGroup.LayoutParams.WRAP_CONTENT);
        nameRow.addView(nameEdit, nameLp);
        card.addView(nameRow);
        textFields.put("user_name", nameEdit);

        Button save = makeButton("保存到 mcla.toml");
        LinearLayout.LayoutParams saveLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        saveLp.topMargin = dp(this, 10);
        save.setLayoutParams(saveLp);
        save.setOnClickListener(v -> saveSettings(true));
        card.addView(save);

        saveStatusText = makeMonoText("配置文件: " + configFile.getAbsolutePath());
        saveStatusText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
        saveStatusText.setTextColor(TEXT_SECONDARY);
        LinearLayout.LayoutParams statusLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        statusLp.topMargin = dp(this, 8);
        saveStatusText.setLayoutParams(statusLp);
        card.addView(saveStatusText);
        return card;
    }

    private View buildLaunchCard() {
        LinearLayout card = makeCard("启动");
        TextView note = new TextView(this);
        note.setText("进入运行时会检查游戏数据与原生运行时状态，并可运行 Vulkan 呈现探针验证 Android Surface/Swapchain 链路。");
        note.setTextColor(TEXT_SECONDARY);
        note.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        note.setPadding(0, 0, 0, dp(this, 8));
        card.addView(note);

        Button launch = makeButton("保存设置并进入游戏运行时");
        launch.setOnClickListener(v -> {
            if (saveSettings(false)) launchGame();
        });
        card.addView(launch);
        return card;
    }

    private boolean saveSettings(boolean showToast) {
        for (Map.Entry<String, EditText> entry : textFields.entrySet()) {
            String key = entry.getKey();
            String value = entry.getValue().getText().toString();
            if (key.equals("user_name")) {
                if (value.length() > 15) value = value.substring(0, 15);
                settings.put(key, tomlString(value));
            } else {
                settings.put(key, value);
            }
        }
        settings.put("mcla_gpu_backend", "\"vulkan\"");

        String[] keys = new String[settings.size()];
        String[] values = new String[settings.size()];
        int i = 0;
        for (Map.Entry<String, String> entry : settings.entrySet()) {
            keys[i] = entry.getKey();
            values[i] = entry.getValue();
            i++;
        }
        String error = NativeBridge.nativeWriteConfig(configFile.getAbsolutePath(), keys, values);
        if (error == null || error.isEmpty()) {
            saveStatusText.setTextColor(OK_COLOR);
            saveStatusText.setText("已保存: " + configFile.getAbsolutePath() + " (" + keys.length + " 项)");
            if (showToast) Toast.makeText(this, "设置已保存到 mcla.toml", Toast.LENGTH_SHORT).show();
            return true;
        }
        saveStatusText.setTextColor(ERR_COLOR);
        saveStatusText.setText("保存失败: " + error);
        Toast.makeText(this, "保存失败: " + error, Toast.LENGTH_LONG).show();
        return false;
    }

    private void launchGame() {
        Intent intent = new Intent(this, GameActivity.class);
        intent.putExtra(GameActivity.EXTRA_GAME_DIR, gameDirEdit.getText().toString().trim());
        intent.putExtra(GameActivity.EXTRA_CONFIG_PATH, configFile.getAbsolutePath());
        startActivity(intent);
    }

    private void refreshDiagnostics() {
        new Thread(() -> {
            final String text = NativeBridge.nativeDiagnostics();
            runOnUiThread(() -> diagnosticsText.setText(text));
        }, "mcla-diag").start();
    }

    private void checkGameDirectory() {
        String path = gameDirEdit.getText().toString().trim();
        String report = NativeBridge.nativeValidateGameDir(path);
        gameReportText.setText(report);
        gameReportText.setTextColor(report.startsWith("状态: OK") ? OK_COLOR : TEXT_PRIMARY);
    }

    private void refreshAspectSummary() {
        if (aspectSpinner == null || aspectSummaryText == null) return;
        Object selected = aspectSpinner.getSelectedItem();
        String mode = selected == null ? "auto" : selected.toString();
        String value;
        if (mode.startsWith("16:9")) {
            value = "16:9";
        } else if (mode.startsWith("21:9")) {
            value = "43:18";
        } else {
            value = "auto";
        }
        float[] result = NativeBridge.nativeComputeAspect(value, displayWidth, displayHeight);
        if (result == null || result.length < 4) {
            aspectSummaryText.setText("无法计算画幅");
            return;
        }
        int gw = Math.round(result[0]);
        int gh = Math.round(result[1]);
        boolean wide = result[2] > 0.5f;
        float hud = result[3];
        aspectSummaryText.setText(String.format(Locale.US,
                "模式 %s → 内部画幅 %d×%d (%.2f:1)%n超宽模式: %s | HUD 比例修正: %.3f%n" +
                        "说明: Android 全屏显示由 Vulkan swapchain 按屏幕尺寸呈现；此值对应 MclaApplyAspectRatio 的 720p 基准宽度。",
                value, gw, gh, (double) gw / gh, wide ? "是" : "否", hud));
    }

    private void openTreePicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        try {
            startActivityForResult(intent, REQUEST_PICK_GAME_TREE);
        } catch (Exception e) {
            Toast.makeText(this, "系统不支持文件夹选择: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_PICK_GAME_TREE || resultCode != RESULT_OK || data == null) return;
        Uri uri = data.getData();
        if (uri == null) return;
        try {
            getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (Exception ignored) {
        }
        gameReportText.setText(inspectTreeUri(uri));
    }

    private String inspectTreeUri(Uri uri) {
        StringBuilder out = new StringBuilder();
        out.append("SAF 文件夹: ").append(uri).append("\n");
        String treeId = DocumentsContract.getTreeDocumentId(uri);
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(uri, treeId);
        String[] projection = {DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE};
        List<String> names = new ArrayList<>();
        try (Cursor cursor = getContentResolver().query(childrenUri, projection, null, null, null)) {
            if (cursor != null) {
                while (cursor.moveToNext()) {
                    names.add(cursor.getString(0));
                }
            }
        } catch (Exception e) {
            out.append("无法读取文件夹: ").append(e.getMessage());
            return out.toString();
        }
        String[] required = {"default.xex", "xarchive_audio.rpf", "xarchive_audlo.rpf",
                "xarchive_cache.rpf", "xarchive_music.rpf"};
        int present = 0;
        for (String name : required) {
            boolean found = names.contains(name);
            if (found) present++;
            out.append("  ").append(found ? "[✓] " : "[ ] ").append(name).append("\n");
        }
        out.append("检查结果: ").append(present).append("/").append(required.length).append(" 个关键文件\n");
        out.append("提示: Android 11+ 不能直接按路径读取 SAF 文件夹，请将其中的文件复制到应用专属目录 (")
                .append(defaultGameDir.getAbsolutePath())
                .append(") 或下方填入可直接访问的路径后再检查。");
        return out.toString();
    }

    private static class SpinnerAdapter extends ArrayAdapter<String> {
        private final Activity activity;

        SpinnerAdapter(Activity activity, String[] items) {
            super(activity, android.R.layout.simple_spinner_item, items);
            this.activity = activity;
        }

        private TextView makeView(String text, boolean dropdown) {
            TextView tv = new TextView(activity);
            tv.setText(text);
            tv.setTextColor(dropdown ? TEXT_PRIMARY : TEXT_PRIMARY);
            tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
            int h = MainActivity.dp(activity, 8);
            int w = MainActivity.dp(activity, 10);
            tv.setPadding(w, h, w, h);
            if (dropdown) {
                tv.setBackgroundColor(CARD);
            }
            return tv;
        }

        @Override
        public View getView(int position, View convertView, ViewGroup parent) {
            TextView tv = convertView instanceof TextView
                    ? (TextView) convertView
                    : makeView("", false);
            tv.setText(getItem(position));
            return tv;
        }

        @Override
        public View getDropDownView(int position, View convertView, ViewGroup parent) {
            TextView tv = convertView instanceof TextView
                    ? (TextView) convertView
                    : makeView("", true);
            tv.setText(getItem(position));
            tv.setBackgroundColor(CARD);
            return tv;
        }
    }
}

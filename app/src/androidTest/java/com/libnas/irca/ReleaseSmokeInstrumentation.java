package com.libnas.irca;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ApplicationInfo;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.accessibility.AccessibilityNodeInfo;

import org.json.JSONObject;

import java.io.File;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.nio.file.Files;
import java.util.LinkedHashMap;
import java.util.Map;

/** SDK-only checks against the actual optimized APK, without shared AndroidX test internals. */
public final class ReleaseSmokeInstrumentation extends Instrumentation {
    private MainActivity activity;
    private int checks;
    private final StringBuilder report = new StringBuilder();
    private final Map<File, byte[]> originalConfig = new LinkedHashMap<>();
    private String originalTheme;
    private boolean configurationBackedUp;

    @Override public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        start();
    }

    @Override public void onStart() {
        Bundle result = new Bundle();
        Throwable failure = null;
        try {
            backupConfiguration();
            check((getTargetContext().getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) == 0,
                    "Release application is not debuggable");
            check("1.0.1".equals(getTargetContext().getPackageManager()
                    .getPackageInfo(getTargetContext().getPackageName(), 0).versionName), "Release version is 1.0.1");
            testLocalOnlyStartupInitializers();
            activity = (MainActivity) startActivitySync(new Intent(Intent.ACTION_MAIN)
                    .setClassName(getTargetContext(), MainActivity.class.getName())
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
            waitForNative();
            testLocalizedIdentity();
            testEmulatorUdpRouting();
            check(true, "Optimized Activity and native callback initialized");
            testAccessibleNavigationAndThemes();
            testAboutDialog();
            testQuickSwapState();
            testEditedPhysicalPercentages();
            testCompactMappingTableAfterHomeRemoval();
            testControllerInput();
            testSettingsAndUdp();
            testRecreation();
        } catch (Throwable error) {
            failure = error;
        } finally {
            try {
                closeActivity();
                restoreConfiguration();
            } catch (Throwable error) {
                if (failure == null) failure = error;
                else failure.addSuppressed(error);
            }
        }
        result.putInt("numchecks", checks);
        result.putString("status", failure == null ? "PASS" : "FAIL");
        if (failure != null) {
            StringWriter stack = new StringWriter();
            failure.printStackTrace(new PrintWriter(stack));
            report.append(stack);
        }
        result.putString("stream", "\n" + report);
        finish(failure == null ? Activity.RESULT_OK : Activity.RESULT_CANCELED, result);
    }

    private void testLocalOnlyStartupInitializers() throws Exception {
        Context context = getTargetContext();
        android.content.pm.ProviderInfo provider = context.getPackageManager().getProviderInfo(
                new android.content.ComponentName(context, "androidx.startup.InitializationProvider"),
                android.content.pm.PackageManager.GET_META_DATA);
        Bundle metadata = provider.metaData;
        check(metadata != null && !metadata.containsKey("androidx.emoji2.text.EmojiCompatInitializer"),
                "Startup does not request downloadable emoji fonts");
        check(metadata != null && "androidx.startup".equals(metadata.getString(
                "androidx.lifecycle.ProcessLifecycleInitializer")), "Process lifecycle initialization is retained");
        check(metadata != null && "androidx.startup".equals(metadata.getString(
                "androidx.profileinstaller.ProfileInstallerInitializer")), "Local profile installation is retained");
        boolean automaticEmojiInitializerAbsent = false;
        try {
            Class.forName("androidx.emoji2.text.EmojiCompatInitializer", false, context.getClassLoader());
        } catch (ClassNotFoundException expected) {
            automaticEmojiInitializerAbsent = true;
        }
        check(automaticEmojiInitializerAbsent, "Unused automatic emoji font initializer is absent from the APK");
    }

    private void testLocalizedIdentity() throws Exception {
        Context context = getTargetContext();
        android.content.pm.ActivityInfo launcher = context.getPackageManager().getActivityInfo(
                new android.content.ComponentName(context, MainActivity.class), 0);
        check("com.libnas.irca".equals(context.getPackageName()), "Application uses the new package");
        check(launcher.labelRes != 0, "Desktop name has a dedicated localized activity label");
        for (String tag : new String[]{"zh", "zh-CN", "zh-SG", "zh-TW", "zh-HK", "zh-MO",
                "zh-Hans", "zh-Hant", "en", "ja", "fr"}) {
            android.content.res.Configuration config = new android.content.res.Configuration(
                    context.getResources().getConfiguration());
            config.setLocales(new android.os.LocaleList(java.util.Locale.forLanguageTag(tag)));
            android.content.res.Resources resources = context.createConfigurationContext(config).getResources();
            boolean chinese = tag.startsWith("zh");
            check((chinese ? "3DS手柄映射" : "3DS controller remapping")
                    .equals(resources.getString(launcher.labelRes)), "Desktop name locale " + tag);
            int statusId = resources.getIdentifier("ui_status", "string", context.getPackageName());
            check((chinese ? "状态" : "3DS Status").equals(resources.getString(statusId)),
                    "Status translation locale " + tag);
        }
    }

    private void testEmulatorUdpRouting() throws Exception {
        if (!"ranchu".equals(android.os.Build.HARDWARE)
                && !"goldfish".equals(android.os.Build.HARDWARE)) return;
        Context context = getTargetContext();
        android.net.ConnectivityManager connectivity = context.getSystemService(android.net.ConnectivityManager.class);
        boolean cellular = false, wifi = false, ethernet = false;
        for (android.net.Network network : connectivity.getAllNetworks()) {
            android.net.NetworkCapabilities capabilities = connectivity.getNetworkCapabilities(network);
            if (capabilities == null) continue;
            cellular |= capabilities.hasTransport(android.net.NetworkCapabilities.TRANSPORT_CELLULAR);
            wifi |= capabilities.hasTransport(android.net.NetworkCapabilities.TRANSPORT_WIFI);
            ethernet |= capabilities.hasTransport(android.net.NetworkCapabilities.TRANSPORT_ETHERNET);
        }
        if (!cellular || ethernet) return;
        String originalIp = activity.getCfgIP();
        try {
            // Emulator-local host alias, never an external Internet/modem probe.
            activity.saveIPAddress("10.0.2.2");
            SystemClock.sleep(1_500);
            int uid = context.getApplicationInfo().uid;
            long before = android.net.TrafficStats.getUidTxBytes(uid);
            if (before == android.net.TrafficStats.UNSUPPORTED) return;
            runOnMainSync(() -> {
                activity.dispatchKeyEvent(new KeyEvent(0, 0, KeyEvent.ACTION_DOWN,
                        KeyEvent.KEYCODE_BUTTON_A, 0, 0, 7, 0, 0, InputDevice.SOURCE_GAMEPAD));
                activity.dispatchKeyEvent(new KeyEvent(0, 0, KeyEvent.ACTION_UP,
                        KeyEvent.KEYCODE_BUTTON_A, 0, 0, 7, 0, 0, InputDevice.SOURCE_GAMEPAD));
            });
            SystemClock.sleep(2_000);
            long delta = android.net.TrafficStats.getUidTxBytes(uid) - before;
            if (wifi) {
                check(delta > 0, "Wi-Fi and cellular connected: local UDP remains active");
            } else {
                check(delta == 0, "Cellular-only controller input: zero transmitted bytes (actual " + delta + ")");
            }
        } finally {
            activity.saveIPAddress(originalIp);
        }
    }

    private void testAccessibleNavigationAndThemes() throws Exception {
        clickResourceLabel("ui_mapping");
        await(() -> activity.getKeyMapMode() == 1, "Unified custom mapping mode");
        check(true, "Accessible Key Mapping page uses the unified native Custom mode");
        clickResourceLabel("ui_sticks");
        clickResourceLabel("ui_dpad_mode");
        await(() -> activity.getRightStickMode() == 1, "Accessible D-pad conversion");
        check(activity.getDisableCStick(), "Accessible Stick Settings enable conversion");
        clickResourceLabel("ui_normal_mode");
        await(() -> activity.getRightStickMode() == 0, "Normal stick mode");
        clickResourceLabel("ui_status");
        for (String[] theme : new String[][] {
                {"ui_dark", "DARK"}, {"ui_light", "LIGHT"}, {"ui_system", "SYSTEM"}}) {
            clickResourceLabel("ui_theme");
            clickResourceLabel(theme[0]);
            await(() -> theme[1].equals(preferences().getString("theme", "")), "Theme " + theme[1]);
            check(true, "Accessible appearance menu selected " + theme[1]);
        }
    }

    private void testAboutDialog() throws Exception {
        clickResourceLabel("about_title");
        String projectName = "InputRedirectionClient-Android";
        await(() -> findTextStartingWith(getUiAutomation().getRootInActiveWindow(),
                projectName + "\n") != null, "About dialog content");
        AccessibilityNodeInfo message = findTextStartingWith(
                getUiAutomation().getRootInActiveWindow(), projectName + "\n");
        check(message != null, "About dialog displays the current project name");
        CharSequence text = message.getText();
        int versionId = getTargetContext().getResources().getIdentifier(
                "about_version", "string", getTargetContext().getPackageName());
        String versionName = getTargetContext().getPackageManager()
                .getPackageInfo(getTargetContext().getPackageName(), 0).versionName;
        String version = getTargetContext().getString(versionId, versionName);
        check(text.toString().contains("\n\n" + version + "\n\n"),
                "About version is separated from both adjacent paragraphs");
        String[] credits = {projectName, "InputRedirection", "Luma3DS",
                "InputRedirectionClient-Qt", "InputRedirectionClient-Raylib"};
        java.util.List<String> lines = java.util.Arrays.asList(text.toString().split("\n"));
        lines.replaceAll(String::trim);
        for (String credit : credits) {
            check(lines.contains("• " + credit), "About credits include " + credit);
        }
        if (text instanceof android.text.Spanned) {
            android.text.Spanned styled = (android.text.Spanned) text;
            android.text.style.URLSpan[] links = styled.getSpans(
                    0, styled.length(), android.text.style.URLSpan.class);
            if (links.length > 0) {
                check(links.length == 5, "About accessibility text retains five credit links");
                for (android.text.style.URLSpan link : links) {
                    if (link.getURL().equals("https://github.com/OrangeGLC/InputRedirectionClient-Android")) {
                        check(projectName.contentEquals(styled.subSequence(
                                styled.getSpanStart(link), styled.getSpanEnd(link))),
                                "First credit uses only its project name");
                    }
                }
            }
        }
        sendKeyDownUpSync(KeyEvent.KEYCODE_BACK);
        waitForIdleSync();
    }

    private AccessibilityNodeInfo findTextStartingWith(AccessibilityNodeInfo node, String prefix) {
        if (node == null) return null;
        CharSequence text = node.getText();
        if (text != null && text.toString().startsWith(prefix)) return node;
        for (int i = 0; i < node.getChildCount(); i++) {
            AccessibilityNodeInfo match = findTextStartingWith(node.getChild(i), prefix);
            if (match != null) return match;
        }
        return null;
    }

    private void testCompactMappingTableAfterHomeRemoval() {
        int session = activity.getCaptureSessionId();
        check("SHARE".equals(activity.getInputKeyName(16))
                && "SHARE".equals(activity.getInputKeyName(17))
                && activity.getInputKeyName(18).isEmpty(), "Physical mapping indices are compact");
        check(activity.getKeyMapping(12) == 11 && activity.getKeyMapping(15) == 14
                && activity.getKeyMapping(16) == 10 && activity.getKeyMapping(17) == 10,
                "D-pad and special keys retain their meanings after compaction");
        activity.selectKeyMapping(0, 18);
        activity.enterKeyCapture(16);
        check(activity.getCaptureSessionId() == session && activity.getKeyMapping(18) == 16,
                "Mapping APIs reject indices beyond the compact tables");
    }

    private void testControllerInput() throws Exception {
        if (activity.getKeyMapMode() != 1) activity.setKeyMapMode(1);
        activity.setInvertAB(false);
        activity.setInvertXY(false);
        activity.setSwapJoysticks(false);
        activity.setRightStickMode(0);
        activity.setDisableCStick(false);
        activity.setInvertY(false);
        activity.setInvertCppY(false);
        runOnMainSync(() -> {
            dispatchKey(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_DOWN);
            dispatchKey(KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.ACTION_DOWN);
        });
        awaitMonitor(json -> json.getString("held").contains("A") && json.getString("held").contains("+→")
                && json.getString("sent").contains("A") && json.getString("sent").contains("+→"));
        check(true, "GameActivity routed A and D-pad through the optimized Compose host");
        runOnMainSync(() -> {
            dispatchKey(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_UP);
            dispatchKey(KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.ACTION_UP);
            dispatchStick(0.75f, -0.5f);
        });
        awaitMonitor(json -> "-".equals(json.getString("held"))
                && Math.abs(json.getDouble("leftX") - 0.75) < 0.001
                && Math.abs(json.getDouble("leftY") - 0.5) < 0.001);
        check(true, "Controller releases and joystick axes reached native state");
        runOnMainSync(() -> dispatchStick(0f, 0f));
        awaitMonitor(json -> json.getDouble("leftX") == 0 && json.getDouble("leftY") == 0);
        check(true, "Joystick recentered without stuck output");
    }

    private void testQuickSwapState() throws Exception {
        for (int first : new int[]{0, 2}) {
            int second = first + 1;
            setPair(first, true);
            check(pairEnabled(first) && activity.getKeyMapping(first) == second
                    && activity.getKeyMapping(second) == first, "Quick swap establishes the exact crossed pair " + first);
            activity.selectKeyMapping(first, -1);
            await(() -> !pairEnabled(first), "Manual mapping disables quick swap");
            check(true, "Manual mapping break disables the quick-swap state " + first);
            activity.selectKeyMapping(first, second);
            await(() -> pairEnabled(first), "Manual crossed pair enables quick swap");
            check(true, "Manual exact crossed pair enables the quick-swap state " + first);
            setPair(first, false);
            check(!pairEnabled(first) && activity.getKeyMapping(first) == first
                    && activity.getKeyMapping(second) == second, "Quick-swap off restores defaults " + first);
        }
    }

    private void setPair(int first, boolean enabled) {
        if (first == 0) activity.setInvertAB(enabled); else activity.setInvertXY(enabled);
    }

    private boolean pairEnabled(int first) {
        return first == 0 ? activity.getInvertAB() : activity.getInvertXY();
    }

    private void testEditedPhysicalPercentages() {
        activity.setSwapJoysticks(false);
        activity.setStickRangePercent(731);
        activity.setCppRangePercent(655);
        activity.setSwapJoysticks(true);
        check(activity.getStickRangePercent() == 655 && activity.getCppRangePercent() == 731,
                "Stick swap exchanges only the percentage settings");
        activity.setSwapJoysticks(true);
        check(activity.getStickRangePercent() == 655 && activity.getCppRangePercent() == 731,
                "Repeated swap state does not exchange percentages again");
        activity.setStickRangePercent(812);
        activity.setCppRangePercent(684);
        activity.setSwapJoysticks(false);
        check(activity.getStickRangePercent() == 684 && activity.getCppRangePercent() == 812,
                "Disabling swap exchanges the current edited X/Y percentages");
    }

    private void testSettingsAndUdp() throws Exception {
        activity.setDisableCStick(false);
        activity.setRightStickMode(1);
        check(activity.getDisableCStick(), "Conversion forces C-Stick output off");
        activity.setRightStickMode(0);
        check(!activity.getDisableCStick(), "Normal mode restores manual C-Stick preference");
        activity.setDisableCStick(true);
        activity.setRightStickMode(1);
        activity.setRightStickMode(0);
        check(activity.getDisableCStick(), "Manual disabled preference also survives conversion");
        activity.setDisableCStick(false);
        activity.setStickRangePercent(753);
        activity.setCppRangePercent(655);
        check(activity.getStickRangePercent() == 753 && activity.getCppRangePercent() == 655,
                "Live native ranges retain 0.1 percent precision");
        activity.saveInputSettings();
        if (activity.getKeyMapMode() != 1) activity.setKeyMapMode(1);
        activity.selectKeyMapping(0, -1);
        await(() -> outputAIsUnmapped(), "Unmapped A callback");
        check(true, "Offline None mapping and native capture callback completed");
        try (DatagramSocket socket = new DatagramSocket(4950, InetAddress.getByName("127.0.0.1"))) {
            socket.setSoTimeout(2_000);
            check("Saved Successfully.".equals(activity.saveIPAddress("127.0.0.1")), "Loopback IP saved");
            runOnMainSync(() -> dispatchKey(KeyEvent.KEYCODE_BUTTON_MODE, KeyEvent.ACTION_DOWN));
            try {
                for (int i = 0; i < 8; i++) {
                    DatagramPacket packet = new DatagramPacket(new byte[64], 64);
                    socket.receive(packet);
                    check(packet.getLength() == 20, "UDP frame " + (i + 1) + " is 20 bytes");
                    check((packet.getData()[packet.getOffset() + 16] & 1) == 0,
                            "UDP frame " + (i + 1) + " never outputs HOME");
                }
            } finally {
                runOnMainSync(() -> dispatchKey(KeyEvent.KEYCODE_BUTTON_MODE, KeyEvent.ACTION_UP));
            }
        }
    }

    private void testRecreation() throws Exception {
        ActivityMonitor monitor = addMonitor(MainActivity.class.getName(), null, false);
        try {
            runOnMainSync(() -> activity.recreate());
            Activity recreated = waitForMonitorWithTimeout(monitor, 5_000);
            check(recreated instanceof MainActivity, "Activity recreated with optimized class names");
            activity = (MainActivity) recreated;
        } finally {
            removeMonitor(monitor);
        }
        waitForNative();
        check(activity.getStickRangePercent() == 753 && activity.getCppRangePercent() == 655,
                "Both saved ranges survived Activity recreation");
        check(activity.getKeyMapMode() == 1 && outputAIsUnmapped(), "Custom None mapping survived recreation");
        check(!activity.getDisableCStick(), "C-Stick preference survived recreation");
        runOnMainSync(() -> dispatchKey(KeyEvent.KEYCODE_BUTTON_B, KeyEvent.ACTION_DOWN));
        awaitMonitor(json -> json.getString("held").contains("B") && json.getString("sent").contains("B"));
        check(true, "Controller input remains functional after native teardown and recreation");
        runOnMainSync(() -> dispatchKey(KeyEvent.KEYCODE_BUTTON_B, KeyEvent.ACTION_UP));
        awaitMonitor(json -> "-".equals(json.getString("held")));
        check(true, "Post-recreation controller release completed");
    }

    private boolean outputAIsUnmapped() {
        for (int key = 0; key < 18; key++) if (activity.getKeyMapping(key) == 0) return false;
        return true;
    }

    private void dispatchKey(int code, int action) {
        long now = SystemClock.uptimeMillis();
        activity.dispatchKeyEvent(new KeyEvent(now, now, action, code, 0, 0, 7, 0, 0, InputDevice.SOURCE_GAMEPAD));
    }

    private void dispatchStick(float x, float y) {
        long now = SystemClock.uptimeMillis();
        MotionEvent.PointerProperties properties = new MotionEvent.PointerProperties();
        properties.id = 0;
        MotionEvent.PointerCoords coordinates = new MotionEvent.PointerCoords();
        coordinates.setAxisValue(MotionEvent.AXIS_X, x);
        coordinates.setAxisValue(MotionEvent.AXIS_Y, y);
        MotionEvent event = MotionEvent.obtain(now, now, MotionEvent.ACTION_MOVE, 1,
                new MotionEvent.PointerProperties[]{properties}, new MotionEvent.PointerCoords[]{coordinates},
                0, 0, 1f, 1f, 7, 0, InputDevice.SOURCE_JOYSTICK, 0);
        try { activity.dispatchGenericMotionEvent(event); }
        finally { event.recycle(); }
    }

    private void waitForNative() throws Exception {
        await(() -> new JSONObject(activity.getInputMonitor()).has("lastButton"), "Native initialization");
    }

    private void awaitMonitor(JsonCondition condition) throws Exception {
        await(() -> condition.matches(new JSONObject(activity.getInputMonitor())), "Native input monitor");
    }

    private void await(Condition condition, String description) throws Exception {
        long deadline = SystemClock.elapsedRealtime() + 5_000;
        while (SystemClock.elapsedRealtime() < deadline) {
            if (condition.matches()) return;
            SystemClock.sleep(20);
        }
        throw new AssertionError(description + " did not settle within 5 seconds");
    }

    private void clickResourceLabel(String resourceName) throws Exception {
        int id = getTargetContext().getResources().getIdentifier(resourceName, "string", getTargetContext().getPackageName());
        if (id == 0) throw new AssertionError("Missing UI label " + resourceName);
        String label = getTargetContext().getString(id);
        try {
            await(() -> clickNode(getUiAutomation().getRootInActiveWindow(), label), "Accessible control " + resourceName);
        } catch (AssertionError failure) {
            dumpAccessibilityFailure(resourceName, label);
            throw failure;
        }
        waitForIdleSync();
    }

    private void dumpAccessibilityFailure(String resourceName, String label) {
        report.append("ACCESSIBILITY FAILURE resource=").append(resourceName)
                .append(" expected=").append(quoted(label)).append('\n');
        runOnMainSync(() -> report.append("Activity windowFocus=").append(activity.hasWindowFocus())
                .append(" rightStickMode=").append(activity.getRightStickMode())
                .append(" width=").append(activity.getWindow().getDecorView().getWidth())
                .append(" height=").append(activity.getWindow().getDecorView().getHeight()).append('\n'));
        try {
            report.append("ACTIVE ROOT\n");
            dumpAccessibilityNode(getUiAutomation().getRootInActiveWindow(), 0);
            for (android.view.accessibility.AccessibilityWindowInfo window : getUiAutomation().getWindows()) {
                report.append("WINDOW ").append(window).append('\n');
                dumpAccessibilityNode(window.getRoot(), 0);
            }
        } catch (Throwable error) {
            report.append("Accessibility dump error: ").append(error).append('\n');
        }
    }

    private void dumpAccessibilityNode(AccessibilityNodeInfo node, int depth) {
        if (node == null) { report.append("  null\n"); return; }
        if (depth > 30 || report.length() > 60_000) return;
        for (int i = 0; i < depth; ++i) report.append("  ");
        android.graphics.Rect bounds = new android.graphics.Rect();
        node.getBoundsInScreen(bounds);
        report.append("class=").append(node.getClassName()).append(" package=").append(node.getPackageName())
                .append(" id=").append(node.getViewIdResourceName()).append(" window=").append(node.getWindowId())
                .append(" text=").append(quoted(node.getText())).append(" description=").append(quoted(node.getContentDescription()))
                .append(" enabled=").append(node.isEnabled()).append(" clickable=").append(node.isClickable())
                .append(" visible=").append(node.isVisibleToUser()).append(" selected=").append(node.isSelected())
                .append(" focused=").append(node.isFocused()).append(" bounds=").append(bounds)
                .append(" actions=").append(node.getActionList()).append('\n');
        for (int i = 0; i < node.getChildCount(); ++i) dumpAccessibilityNode(node.getChild(i), depth + 1);
    }

    private String quoted(CharSequence value) {
        return value == null ? "null" : "\"" + value.toString().replace("\\", "\\\\")
                .replace("\n", "\\n").replace("\r", "\\r").replace("\t", "\\t") + "\"";
    }

    private boolean clickNode(AccessibilityNodeInfo node, String label) {
        if (node == null) return false;
        if (label.contentEquals(node.getText() == null ? "" : node.getText())
                || label.contentEquals(node.getContentDescription() == null ? "" : node.getContentDescription())) {
            AccessibilityNodeInfo candidate = node;
            for (int depth = 0; candidate != null && depth < 8; depth++, candidate = candidate.getParent()) {
                boolean wasClickable = candidate.isClickable();
                boolean wasSelected = candidate.isSelected();
                if (!candidate.refresh()) break;
                if (wasClickable != candidate.isClickable() || wasSelected != candidate.isSelected()) {
                    report.append("REFRESHED ACCESSIBILITY label=").append(quoted(label))
                            .append(" clickable=").append(wasClickable).append("->").append(candidate.isClickable())
                            .append(" selected=").append(wasSelected).append("->").append(candidate.isSelected())
                            .append('\n');
                }
                if (candidate.isEnabled() && candidate.isClickable()
                        && candidate.performAction(AccessibilityNodeInfo.ACTION_CLICK)) return true;
            }
        }
        for (int i = 0; i < node.getChildCount(); i++) if (clickNode(node.getChild(i), label)) return true;
        return false;
    }

    private void check(boolean condition, String description) {
        if (!condition) throw new AssertionError(description);
        checks++;
        report.append("PASS ").append(description).append('\n');
    }

    private SharedPreferences preferences() {
        return getTargetContext().getSharedPreferences("appearance", Context.MODE_PRIVATE);
    }

    private void backupConfiguration() throws Exception {
        for (String name : new String[]{"config.json"}) {
            File file = new File(getTargetContext().getFilesDir(), name);
            originalConfig.put(file, file.exists() ? Files.readAllBytes(file.toPath()) : null);
        }
        originalTheme = preferences().getString("theme", null);
        configurationBackedUp = true;
        for (File file : originalConfig.keySet()) Files.deleteIfExists(file.toPath());
    }

    private void restoreConfiguration() throws Exception {
        if (!configurationBackedUp) return;
        for (Map.Entry<File, byte[]> entry : originalConfig.entrySet()) {
            if (entry.getValue() == null) Files.deleteIfExists(entry.getKey().toPath());
            else Files.write(entry.getKey().toPath(), entry.getValue());
        }
        SharedPreferences.Editor editor = preferences().edit();
        if (originalTheme == null) editor.remove("theme"); else editor.putString("theme", originalTheme);
        editor.commit();
    }

    private void closeActivity() throws Exception {
        if (activity == null) return;
        MainActivity closing = activity;
        runOnMainSync(closing::finish);
        await(closing::isDestroyed, "Activity shutdown before configuration restoration");
    }

    private interface Condition { boolean matches() throws Exception; }
    private interface JsonCondition { boolean matches(JSONObject json) throws Exception; }
}

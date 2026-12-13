// Unit tests for packages/webview2-com (crates.io/webview2-com@0.39.1)
const std = @import("std");
import {
    HResult,
    S_OK,
    E_POINTER,
    WebView2Error,
    WinMsg,
    OneshotSlot,
    MessagePump,
    CoTaskMemPwstr,
    pwstrFromStr,
    takePwstr,
    stringFromPcwstr,
    pcwstrEql,
    ChannelSearchKind,
    ScrollbarStyle,
    ReleaseChannels,
    RELEASE_CHANNEL_STABLE,
    RELEASE_CHANNEL_CANARY,
    CoreWebView2CustomSchemeRegistration,
    CoreWebView2EnvironmentOptions,
    WebView2EventKind,
    WebView2CompletedKind,
    WebView2EventArgs,
    CoreWebView2Controller,
    RectI32,
    eventKindName,
    completedKindName,
} from "../../packages/webview2-com/src/index.cp";

let g_nav_count: usize = 0;
let g_script_ok: bool = false;

fn onNavStarting(user_data: usize, args: *WebView2EventArgs): HResult {
    * = user_data;
    g_nav_count += 1;
    if (std.mem.startsWith(u8, args.uri, "blocked://")) {
        args.cancel = true;
    }
    return HResult.ok();
}

fn onScriptCompleted(user_data: usize, hr: HResult, result_json: []const u8): HResult {
    * = user_data;
    if (hr.isOk() and std.mem.eql(u8, result_json, "\"ok\"")) {
        g_script_ok = true;
    }
    return HResult.ok();
}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. HRESULT and MessagePump
    const ok_hr = HResult.ok();
    try std.testing.expect(ok_hr.isOk());
    try std.testing.expectEqualStrings("S_OK", ok_hr.description());
    const ptr_hr = HResult.fromCode(E_POINTER);
    try std.testing.expect(ptr_hr.isErr());
    try std.testing.expectError(WebView2Error.NullPointer, ptr_hr.toError());

    let pump = MessagePump.init();
    defer pump.deinit(allocator);
    let slot = OneshotSlot.init();
    defer slot.deinit(allocator);
    try pump.postThreadAppKick(allocator);
    try slot.send(allocator, S_OK, "ready");
    const waited = try pump.waitWithPump(&slot, 16);
    try std.testing.expect(waited.isOk());

    // 2. PWSTR / PCWSTR UTF-16 roundtrip (ASCII + BMP + Emoji surrogate pair)
    const sample = "Hello WebView2 \xE4\xB8\xAD\xE6\x96\x87 \xF0\x9F\x9A\x80";
    let holder = try CoTaskMemPwstr.fromStr(allocator, sample);
    defer holder.deinit(allocator);
    const back = try holder.toString(allocator);
    defer allocator.free(back);
    try std.testing.expectEqualStrings(sample, back);

    const raw_pwstr = try pwstrFromStr(allocator, "https://example.com");
    const taken = try takePwstr(allocator, raw_pwstr);
    defer allocator.free(taken);
    try std.testing.expectEqualStrings("https://example.com", taken);

    let h1 = try CoTaskMemPwstr.fromStr(allocator, "cp-scheme");
    defer h1.deinit(allocator);
    let h2 = try CoTaskMemPwstr.fromStr(allocator, "cp-scheme");
    defer h2.deinit(allocator);
    try std.testing.expect(pcwstrEql(h1.asRef().asPcwstr(), h2.asRef().asPcwstr()));

    // 3. EnvironmentOptions (v1..v8) and CustomSchemeRegistration
    let opts = try CoreWebView2EnvironmentOptions.init(allocator);
    defer opts.deinit(allocator);
    try opts.setAdditionalBrowserArguments(allocator, "--disable-gpu-vsync");
    try opts.setLanguage(allocator, "en-US");
    opts.setAllowSingleSignOnUsingOsPrimaryAccount(true);
    opts.setExclusiveUserDataFolderAccess(true);
    opts.setIsCustomCrashReportingEnabled(true);
    opts.setEnableTrackingPrevention(true);
    opts.setAreBrowserExtensionsEnabled(true);
    opts.setChannelSearchKind(ChannelSearchKind.LeastStable);
    opts.setReleaseChannels(ReleaseChannels.none().withChannel(RELEASE_CHANNEL_STABLE).withChannel(RELEASE_CHANNEL_CANARY));
    opts.setScrollBarStyle(ScrollbarStyle.FluentOverlay);

    let scheme = try CoreWebView2CustomSchemeRegistration.init(allocator, "app");
    scheme.setTreatAsSecure(true);
    scheme.setHasAuthorityComponent(true);
    try scheme.addAllowedOrigin(allocator, "https://*.example.com");
    try std.testing.expect(scheme.isOriginAllowed("https://*.example.com"));
    try opts.addCustomSchemeRegistration(allocator, scheme);
    try std.testing.expectEqual(@as(usize, 1), opts.schemeRegistrationCount());
    try std.testing.expect(opts.findCustomScheme("APP") != null);

    const summary = try opts.buildSummary(allocator);
    defer allocator.free(summary);
    try std.testing.expect(std.mem.indexOf(u8, summary, "lang=en-US") != null);

    // 4. Controller, Events, Script Execution
    let ctrl = try CoreWebView2Controller.create(allocator, 0x1234, &opts);
    defer ctrl.deinit(allocator);
    ctrl.setBounds(RectI32 { left: 0, top: 0, right: 1280, bottom: 720 });
    try std.testing.expectEqual(@as(i32, 1280), ctrl.bounds.width());

    const tok = try ctrl.callbacks.addEventHandler(
        allocator,
        WebView2EventKind.NavigationStarting,
        onNavStarting,
        0,
    );
    try std.testing.expect(tok.isValid());

    const nav1 = try ctrl.navigate(allocator, "https://tauri.app");
    try std.testing.expect(nav1);
    try std.testing.expectEqualStrings("https://tauri.app", ctrl.current_source);

    const nav2 = try ctrl.navigate(allocator, "blocked://evil");
    try std.testing.expect(!nav2);
    try std.testing.expectEqual(@as(usize, 2), g_nav_count);

    const script_hr = try ctrl.executeScript(allocator, "window.title", onScriptCompleted, 0);
    try std.testing.expect(script_hr.isOk());
    try std.testing.expect(g_script_ok);

    try std.testing.expect(eventKindName(WebView2EventKind.NavigationStarting).len > 0);
    try std.testing.expect(completedKindName(WebView2CompletedKind.ExecuteScriptCompleted).len > 0);

    std.debug.print("testPkgWebview2Com PASS\n", .{});
}

// Android, iOS/tvOS/visionOS, and WebAssembly browser-opening implementations
// mirroring `crates.io/webbrowser@1.2.8/src/{android,ios,wasm}.rs`.

const std = @import("std");
import { Browser, BrowserOptions, TargetType, WebbrowserError } from "./types.cp";

/// Android Intent descriptor for `android.intent.action.VIEW`.
pub struct AndroidIntentSpec {
    pub action: []const u8,
    pub uri: []const u8,
    pub flags: u32,
}

pub const ANDROID_ACTION_VIEW: []const u8 = "android.intent.action.VIEW";
pub const ANDROID_FLAG_ACTIVITY_NEW_TASK: u32 = 0x1000_0000;

/// Build an Android `ACTION_VIEW` intent descriptor for an HTTP(S) target URL.
pub fn buildAndroidIntent(target: *const TargetType): AndroidIntentSpec? {
    const url = target.getHttpUrl() orelse return null;
    return AndroidIntentSpec {
        action: ANDROID_ACTION_VIEW,
        uri: url,
        flags: ANDROID_FLAG_ACTIVITY_NEW_TASK,
    };
}

/// Open a URL on Android (default browser & HTTP(S) URLs only).
pub fn openBrowserAndroid(browser: Browser, target: *const TargetType, options: BrowserOptions): WebbrowserError {
    if (browser != Browser.Default) {
        return WebbrowserError.notFound("Only the default browser is supported on Android");
    }
    const url = target.getHttpUrl() orelse {
        return WebbrowserError.invalidInput("not an http url");
    };
    * = url;
    if (options.dry_run) return WebbrowserError.ok();
    return WebbrowserError.unsupported("Android JNI Activity context not available in native host");
}

/// Open a URL on iOS / tvOS / visionOS (`UIApplication.sharedApplication.openURL`, HTTP(S) only).
pub fn openBrowserIos(browser: Browser, target: *const TargetType, options: BrowserOptions): WebbrowserError {
    if (browser != Browser.Default) {
        return WebbrowserError.notFound("Only the default browser is supported on iOS");
    }
    const url = target.getHttpUrl() orelse {
        return WebbrowserError.invalidInput("not an http url");
    };
    * = url;
    if (options.dry_run) return WebbrowserError.ok();
    return WebbrowserError.unsupported("UIKit UIApplication not available in native host");
}

/// WebAssembly `window.open(url, target_hint)` invocation plan.
pub struct WasmOpenPlan {
    pub url: []const u8,
    pub target: []const u8,
}

/// Construct a `WasmOpenPlan` from a `TargetType` and `BrowserOptions`.
pub fn buildWasmOpenPlan(target: *const TargetType, options: BrowserOptions): WasmOpenPlan? {
    const url = target.getHttpUrl() orelse return null;
    const hint = if (options.target_hint.len > 0) options.target_hint else "_blank";
    return WasmOpenPlan { url: url, target: hint };
}

/// Open a URL on WebAssembly (`web_sys::window().open_with_url_and_target`, HTTP(S) only).
pub fn openBrowserWasm(browser: Browser, target: *const TargetType, options: BrowserOptions): WebbrowserError {
    if (browser != Browser.Default) {
        return WebbrowserError.notFound("Only the default browser is supported on wasm");
    }
    if (buildWasmOpenPlan(target, options) == null) {
        return WebbrowserError.invalidInput("not an http url");
    }
    if (options.dry_run) return WebbrowserError.ok();
    return WebbrowserError.unsupported("WebAssembly window.open not available in native host");
}

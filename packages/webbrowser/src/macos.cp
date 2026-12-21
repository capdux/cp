// macOS browser resolution & launching mirroring `crates.io/webbrowser@1.2.8/src/macos.rs`.

const std = @import("std");
import { Browser, BrowserOptions, TargetType, WebbrowserError, WebbrowserErrorKind } from "./types.cp";
import { CommandSpec, runCommand, findExecutableInPath } from "./common.cp";

/// Fallback macOS browser bundle identifier when default resolution fails.
pub const SAFARI_BUNDLE_ID: []const u8 = "com.apple.Safari";

/// Maps a `Browser` variant to its macOS bundle identifier (`null` if unsupported on macOS).
pub fn bundleIdForBrowser(browser: Browser): ([]const u8)? {
    if (browser == Browser.Firefox) return "org.mozilla.firefox";
    if (browser == Browser.Chrome) return "com.google.Chrome";
    if (browser == Browser.Opera) return "com.operasoftware.Opera";
    if (browser == Browser.Safari) return SAFARI_BUNDLE_ID;
    return null;
}

/// Maps macOS Launch Services `OSStatus` error codes to `WebbrowserErrorKind`
/// (preserving `-43` / `-10814` -> `NotFound`, `-10826` -> `PermissionDenied`).
pub fn mapLaunchOsStatus(code: i32): WebbrowserErrorKind {
    if (code == -43 or code == -10814) return WebbrowserErrorKind.NotFound;
    if (code == -10826) return WebbrowserErrorKind.PermissionDenied;
    return WebbrowserErrorKind.Other;
}

/// Build the macOS `open` command specification for a target URL & options.
/// Uses `-g` (do not bring application to foreground) when `options.dont_switch` is true,
/// and `-b <bundle_id>` when a specific browser is requested.
pub fn buildMacosOpenCmd(
    alloc: std.mem.Allocator,
    browser: Browser,
    target_url: []const u8,
    options: BrowserOptions,
): !(CommandSpec?) {
    let spec = try CommandSpec.init(alloc, "/usr/bin/open");
    errdefer spec.deinit();

    if (options.dont_switch) {
        try spec.pushArg("-g");
    }

    if (browser != Browser.Default) {
        const bid = bundleIdForBrowser(browser) orelse {
            spec.deinit();
            return null;
        };
        try spec.pushArg("-b");
        try spec.pushArg(bid);
    }

    try spec.pushArg(target_url);
    return spec;
}

/// Open a URL on macOS via Launch Services / `/usr/bin/open`.
pub fn openBrowserMacos(
    alloc: std.mem.Allocator,
    browser: Browser,
    target: *const TargetType,
    options: BrowserOptions,
): WebbrowserError {
    if (browser != Browser.Default and bundleIdForBrowser(browser) == null) {
        return WebbrowserError.notFound("browser not supported on macos");
    }
    const spec_opt = buildMacosOpenCmd(alloc, browser, target.asStr(), options) catch {
        return WebbrowserError.other("oom");
    };
    let spec = spec_opt orelse return WebbrowserError.notFound("browser not supported on macos");
    defer spec.deinit();

    if (options.dry_run) {
        if (p := findExecutableInPath(alloc, "/usr/bin/open")) {
            unsafe { alloc.free(p); }
            return WebbrowserError.ok();
        }
        return WebbrowserError.notFound("open utility not found");
    }

    return runCommand(alloc, &spec, true, options);
}

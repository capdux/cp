// Source: crates.io/webbrowser@1.2.8 (https://github.com/amodm/webbrowser-rs, MIT OR Apache-2.0) | Upstream LOC: 2128 -> CP LOC: 1734 (81.5%)
//
// Cross-platform library to open URLs and local files in web browsers with consistent behavior:
// non-blocking GUI launch, blocking text-browser launch, suppressed stdout/stderr by default,
// dry-run availability checks, hardened HTTP(S)-only mode, WSL PowerShell encoding, and XDG/.desktop parsing.

const std = @import("std");
const builtin = @import("builtin");

import { Browser, ParseBrowserError, WebbrowserErrorKind, WebbrowserError, BrowserOptions, TargetType, TargetTypeResult } from "./types.cp";
import { openBrowserUnix } from "./unix.cp";
import { openBrowserMacos } from "./macos.cp";
import { openBrowserWindows } from "./windows.cp";
import { openBrowserAndroid, openBrowserIos, openBrowserWasm } from "./mobile_wasm.cp";

export {
    Browser,
    ParseBrowserError,
    WebbrowserErrorKind,
    WebbrowserError,
    BrowserOptions,
    TargetType,
    TargetTypeResult,
} from "./types.cp";

export {
    tokenizeWindowsCommand,
    freeTokenList,
    CommandSpec,
    runCommand,
    isExecutableFile,
    findExecutableInPath,
    captureCommandStdout,
} from "./common.cp";

export {
    isTextBrowser,
    FieldCodeResult,
    expandFieldCodes,
    browserEnvCmdArr,
    isWsl,
    isWslReleaseString,
    isFlatpak,
    guessDesktopEnv,
    classifyDesktopEnv,
    base64Encode,
    wslPsEncodedStart,
    wslPathToWindows,
    parseRegQueryValue,
    buildFlatpakPortalArgs,
    tryFlatpak,
    tryHaiku,
    parseMimeappsDefaultBrowser,
    desktopOpenersForEnv,
    getMimeappsPaths,
    getXdgDirs,
    parseDesktopExec,
    tryWithBrowserEnv,
    openBrowserUnix,
} from "./unix.cp";

export {
    SAFARI_BUNDLE_ID,
    bundleIdForBrowser,
    mapLaunchOsStatus,
    buildMacosOpenCmd,
    openBrowserMacos,
} from "./macos.cp";

export {
    ASSOCF_IS_PROTOCOL,
    ASSOCSTR_COMMAND,
    ensureCmdQuotes,
    uncAwareUrlArg,
    getBrowserCmd,
    openBrowserWindows,
} from "./windows.cp";

export {
    AndroidIntentSpec,
    ANDROID_ACTION_VIEW,
    ANDROID_FLAG_ACTIVITY_NEW_TASK,
    buildAndroidIntent,
    openBrowserAndroid,
    openBrowserIos,
    WasmOpenPlan,
    buildWasmOpenPlan,
    openBrowserWasm,
} from "./mobile_wasm.cp";

/// Opens `url` in the operating system's default browser.
pub fn open(alloc: std.mem.Allocator, url: []const u8): WebbrowserError {
    return openBrowser(alloc, Browser.Default, url);
}

/// Opens `url` in the specified `browser` using default options.
pub fn openBrowser(alloc: std.mem.Allocator, browser: Browser, url: []const u8): WebbrowserError {
    return openBrowserWithOptions(alloc, browser, url, BrowserOptions.defaultOptions());
}

/// Opens `url` in the specified `browser` with custom `BrowserOptions`.
pub fn openBrowserWithOptions(
    alloc: std.mem.Allocator,
    browser: Browser,
    url: []const u8,
    options: BrowserOptions,
): WebbrowserError {
    let parsed = TargetType.parse(alloc, url);
    if (!parsed.ok) return parsed.err;
    defer parsed.target.deinit();

    if (options.hardened and !parsed.target.isHttp()) {
        return WebbrowserError.invalidInput("only http/https urls allowed");
    }

    const os_tag = builtin.os.tag;
    if (os_tag == .macos) {
        return openBrowserMacos(alloc, browser, &parsed.target, options);
    } else if (os_tag == .windows) {
        return openBrowserWindows(alloc, browser, &parsed.target, options);
    } else if (os_tag == .ios) {
        return openBrowserIos(browser, &parsed.target, options);
    } else if (os_tag == .freestanding or os_tag == .wasi) {
        return openBrowserWasm(browser, &parsed.target, options);
    } else {
        return openBrowserUnix(alloc, browser, &parsed.target, options);
    }
}

/// Returns true if a specific browser is detected on the system (via dry-run check).
pub fn browserExists(alloc: std.mem.Allocator, browser: Browser): bool {
    const opts = BrowserOptions.new().withDryRun(true);
    return openBrowserWithOptions(alloc, browser, "https://rootnet.in", opts).isOk();
}

/// Returns true if any default browser is detected on the system.
pub fn isBrowserAvailable(alloc: std.mem.Allocator): bool {
    return browserExists(alloc, Browser.Default);
}

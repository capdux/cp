// Unix/Linux/WSL/Flatpak/Haiku/XDG browser discovery & launching mirroring `crates.io/webbrowser@1.2.8/src/unix.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Browser, BrowserOptions, TargetType, WebbrowserError } from "./types.cp";
import { CommandSpec, runCommand, findExecutableInPath, captureCommandStdout, getEnvVar, fileExists, readFileAlloc } from "./common.cp";

/// Known terminal/text-mode browsers that must run in the foreground without suppressing stdio.
const TEXT_BROWSERS: [5][]const u8 = [
    "lynx",
    "w3m",
    "links",
    "links2",
    "elinks",
];

/// Returns true if the executable basename is a known text-mode browser.
pub fn isTextBrowser(path: []const u8): bool {
    const base = std.fs.path.basename(path);
    for (tb of TEXT_BROWSERS) {
        if (std.mem.eql(u8, base, tb)) return true;
    }
    return false;
}

/// Expand `$BROWSER` field codes: `%s` -> `url`, `%%` -> `%`.
pub struct FieldCodeResult {
    pub text: []u8,
    pub substituted: bool,
}

pub fn expandFieldCodes(alloc: std.mem.Allocator, opt: []const u8, url: []const u8): !FieldCodeResult {
    let out = OwnedBytes.init(alloc);
    let substituted = false;
    let i: usize = 0;
    while (i < opt.len) {
        if (opt[i] == '%' and i + 1 < opt.len) {
            const next = opt[i + 1];
            if (next == 's') {
                try out.appendSlice(url);
                substituted = true;
                i += 2;
                continue;
            } else if (next == '%') {
                try out.appendByte('%');
                i += 2;
                continue;
            }
        }
        try out.appendByte(opt[i]);
        i += 1;
    }
    return FieldCodeResult {
        text: try out.toOwnedSlice(),
        substituted: substituted,
    };
}

/// Parse a single `$BROWSER` entry (whitespace-separated command with optional `%s` placeholder)
/// into an argv array ready for execution.
pub fn browserEnvCmdArr(alloc: std.mem.Allocator, browser_env: []const u8, url: []const u8): !std.ArrayList([]u8) {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (a of out.items) unsafe { alloc.free(a); }
        out.deinit(alloc);
    }

    let url_added = false;
    let i: usize = 0;
    while (i < browser_env.len) {
        while (i < browser_env.len and (browser_env[i] == ' ' or browser_env[i] == '\t')) i += 1;
        if (i >= browser_env.len) break;
        const start = i;
        while (i < browser_env.len and browser_env[i] != ' ' and browser_env[i] != '\t') i += 1;
        const tok = browser_env[start..i];
        const expanded = try expandFieldCodes(alloc, tok, url);
        if (expanded.substituted) url_added = true;
        try out.append(alloc, expanded.text);
    }

    if (!url_added and out.items.len > 0) {
        try out.append(alloc, try unsafe { alloc.dupe(u8, url) });
    }
    return out;
}

/// Detect whether the current Linux kernel is running under Windows Subsystem for Linux (WSL).
pub fn isWsl(): bool {
    const raw = readFileAlloc(std.heap.page_allocator, "/proc/sys/kernel/osrelease", 512) orelse return false;
    defer { unsafe { std.heap.page_allocator.free(raw); } }
    return isWslReleaseString(raw);
}

/// Pure helper to classify a `/proc/sys/kernel/osrelease` string as WSL.
pub fn isWslReleaseString(release: []const u8): bool {
    let lower: [512]u8 = undefined;
    const len = @min(release.len, 512);
    let i: usize = 0;
    while (i < len) {
        lower[i] = std.ascii.toLower(release[i]);
        i += 1;
    }
    const s = lower[0..len];
    return std.mem.indexOf(u8, s, "microsoft") != null or std.mem.indexOf(u8, s, "wsl") != null;
}

/// Detect whether the process is running inside a Flatpak sandbox (`/.flatpak-info` exists).
pub fn isFlatpak(): bool {
    return fileExists("/.flatpak-info");
}

/// Guess the desktop environment from `XDG_CURRENT_DESKTOP` / `DESKTOP_SESSION` / `KDE_FULL_SESSION`.
pub fn guessDesktopEnv(): []const u8 {
    const xdg = getEnvVar("XDG_CURRENT_DESKTOP");
    const sess = getEnvVar("DESKTOP_SESSION");
    const kde = getEnvVar("KDE_FULL_SESSION");
    return classifyDesktopEnv(xdg, sess, kde != null);
}

/// Pure desktop-environment classifier matching upstream `guess_desktop_env`.
pub fn classifyDesktopEnv(xdg_desktop: ([]const u8)?, desktop_session: ([]const u8)?, kde_full: bool): []const u8 {
    if (d := xdg_desktop) {
        if (containsIgnoreCase(d, "kde")) return "kde";
        if (containsIgnoreCase(d, "gnome") or containsIgnoreCase(d, "unity") or containsIgnoreCase(d, "cinnamon")) return "gnome";
        if (containsIgnoreCase(d, "xfce")) return "xfce";
        if (containsIgnoreCase(d, "lxde")) return "lxde";
        if (containsIgnoreCase(d, "lxqt")) return "lxqt";
        if (containsIgnoreCase(d, "mate")) return "mate";
        if (containsIgnoreCase(d, "enlightenment")) return "enlightenment";
        if (containsIgnoreCase(d, "sway") or containsIgnoreCase(d, "hyprland")) return "generic";
    }
    if (kde_full) return "kde";
    if (s := desktop_session) {
        if (containsIgnoreCase(s, "kde") or containsIgnoreCase(s, "plasma")) return "kde";
        if (containsIgnoreCase(s, "gnome") or containsIgnoreCase(s, "ubuntu")) return "gnome";
        if (containsIgnoreCase(s, "xfce")) return "xfce";
        if (containsIgnoreCase(s, "lxde")) return "lxde";
        if (containsIgnoreCase(s, "mate")) return "mate";
    }
    return "generic";
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        let ok = true;
        let j: usize = 0;
        while (j < needle.len) {
            if (std.ascii.toLower(haystack[i + j]) != std.ascii.toLower(needle[j])) {
                ok = false;
                break;
            }
            j += 1;
        }
        if (ok) return true;
        i += 1;
    }
    return false;
}

/// Standard Base64 encoder (RFC 4648) used for PowerShell `-EncodedCommand` on WSL.
pub fn base64Encode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const TABLE = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const out_len = ((input.len + 2) / 3) * 4;
    let out = try unsafe { alloc.alloc(u8, out_len) };
    let i: usize = 0;
    let o: usize = 0;
    while (i < input.len) {
        const b0: u32 = input[i];
        const b1: u32 = if (i + 1 < input.len) input[i + 1] else 0;
        const b2: u32 = if (i + 2 < input.len) input[i + 2] else 0;
        const triple: u32 = (b0 << 16) | (b1 << 8) | b2;
        out[o] = TABLE[@as(usize, (triple >> 18) & 0x3F)];
        out[o + 1] = TABLE[@as(usize, (triple >> 12) & 0x3F)];
        out[o + 2] = if (i + 1 < input.len) TABLE[@as(usize, (triple >> 6) & 0x3F)] else '=';
        out[o + 3] = if (i + 2 < input.len) TABLE[@as(usize, triple & 0x3F)] else '=';
        i += 3;
        o += 4;
    }
    return out;
}

/// Build a UTF-16LE Base64-encoded PowerShell `Start-Process '<escaped_url>'` payload for WSL.
/// Single quotes inside `url` are doubled (`''`) per PowerShell single-quoted string rules.
pub fn wslPsEncodedStart(alloc: std.mem.Allocator, url: []const u8): ![]u8 {
    let script = OwnedBytes.init(alloc);
    try script.appendSlice("Start-Process '");
    for (c of url) {
        if (c == '\'') {
            try script.appendSlice("''");
        } else {
            try script.appendByte(c);
        }
    }
    try script.appendByte('\'');

    // Encode UTF-8 script as UTF-16LE bytes (PowerShell -EncodedCommand requirement)
    let utf16_bytes = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < script.items.len) {
        const cp_len = std.unicode.utf8ByteSequenceLength(script.items[i]) catch 1;
        const end = @min(script.items.len, i + cp_len);
        const cp: u21 = std.unicode.utf8Decode(script.items[i..end]) catch @as(u21, script.items[i]);
        if (cp <= 0xFFFF) {
            const u16v: u16 = @as(u16, @intCast(cp));
            try utf16_bytes.appendByte(@as(u8, @intCast(u16v & 0xFF)));
            try utf16_bytes.appendByte(@as(u8, @intCast((u16v >> 8) & 0xFF)));
        } else {
            const v: u32 = @as(u32, cp) - 0x10000;
            const hi: u16 = @as(u16, @intCast(0xD800 + (v >> 10)));
            const lo: u16 = @as(u16, @intCast(0xDC00 + (v & 0x3FF)));
            try utf16_bytes.appendByte(@as(u8, @intCast(hi & 0xFF)));
            try utf16_bytes.appendByte(@as(u8, @intCast((hi >> 8) & 0xFF)));
            try utf16_bytes.appendByte(@as(u8, @intCast(lo & 0xFF)));
            try utf16_bytes.appendByte(@as(u8, @intCast((lo >> 8) & 0xFF)));
        }
        i = end;
    }
    return try base64Encode(alloc, utf16_bytes.items);
}

/// Collect XDG application directories (`$XDG_DATA_HOME/applications`, `~/.local/share/applications`,
/// `$XDG_DATA_DIRS/*/applications`, `/usr/local/share/applications`, `/usr/share/applications`).
pub fn getXdgDirs(alloc: std.mem.Allocator): !std.ArrayList([]u8) {
    let dirs = std.ArrayList([]u8).empty;
    errdefer {
        for (d of dirs.items) unsafe { alloc.free(d); }
        dirs.deinit(alloc);
    }

    if (data_home := getEnvVar("XDG_DATA_HOME")) {
        if (data_home.len > 0) {
            try dirs.append(alloc, try std.fs.path.join(alloc, &.{ data_home, "applications" }));
        }
    } else if (home := getEnvVar("HOME")) {
        if (home.len > 0) {
            try dirs.append(alloc, try std.fs.path.join(alloc, &.{ home, ".local", "share", "applications" }));
        }
    }

    if (data_dirs := getEnvVar("XDG_DATA_DIRS")) {
        let start: usize = 0;
        while (start <= data_dirs.len) {
            let end = start;
            while (end < data_dirs.len and data_dirs[end] != ':') end += 1;
            const entry = data_dirs[start..end];
            if (entry.len > 0) {
                try dirs.append(alloc, try std.fs.path.join(alloc, &.{ entry, "applications" }));
            }
            if (end >= data_dirs.len) break;
            start = end + 1;
        }
    } else {
        try dirs.append(alloc, try unsafe { alloc.dupe(u8, "/usr/local/share/applications") });
        try dirs.append(alloc, try unsafe { alloc.dupe(u8, "/usr/share/applications") });
    }
    return dirs;
}

/// Extract the `Exec=` line from a Freedesktop `.desktop` file's `[Desktop Entry]` section,
/// expanding `%u` / `%U` / `%f` / `%F` field codes with `url`.
pub fn parseDesktopExec(alloc: std.mem.Allocator, content: []const u8, url: []const u8): !(std.ArrayList([]u8)?) {
    let in_desktop_entry = false;
    let exec_line: ([]const u8)? = null;

    let start: usize = 0;
    while (start < content.len) {
        let end = start;
        while (end < content.len and content[end] != '\n') end += 1;
        const line = std.mem.trim(u8, content[start..end], " \t\r");
        if (line.len > 0 and line[0] == '[') {
            in_desktop_entry = std.mem.eql(u8, line, "[Desktop Entry]");
        } else if (in_desktop_entry and std.mem.startsWith(u8, line, "Exec=")) {
            exec_line = std.mem.trim(u8, line[5..], " \t");
            break;
        }
        start = if (end < content.len) end + 1 else content.len;
    }

    const raw_exec = exec_line orelse return null;
    let args = std.ArrayList([]u8).empty;
    errdefer {
        for (a of args.items) unsafe { alloc.free(a); }
        args.deinit(alloc);
    }

    let url_inserted = false;
    let i: usize = 0;
    while (i < raw_exec.len) {
        while (i < raw_exec.len and (raw_exec[i] == ' ' or raw_exec[i] == '\t')) i += 1;
        if (i >= raw_exec.len) break;
        let tok = std.ArrayList(u8).empty;
        defer tok.deinit(alloc);
        let in_q = false;
        while (i < raw_exec.len) {
            const c = raw_exec[i];
            if (c == '"') {
                in_q = !in_q;
                i += 1;
                continue;
            }
            if (!in_q and (c == ' ' or c == '\t')) break;
            if (c == '\\' and i + 1 < raw_exec.len) {
                i += 1;
                try tok.append(alloc, raw_exec[i]);
                i += 1;
                continue;
            }
            try tok.append(alloc, c);
            i += 1;
        }
        const t = tok.items;
        if (std.mem.eql(u8, t, "%u") or std.mem.eql(u8, t, "%U") or std.mem.eql(u8, t, "%f") or std.mem.eql(u8, t, "%F")) {
            try args.append(alloc, try unsafe { alloc.dupe(u8, url) });
            url_inserted = true;
        } else if (t.len == 2 and t[0] == '%') {
            // Skip other desktop field codes (%i, %c, %k, etc.)
        } else if (t.len > 0) {
            try args.append(alloc, try unsafe { alloc.dupe(u8, t) });
        }
    }

    if (!url_inserted and args.items.len > 0) {
        try args.append(alloc, try unsafe { alloc.dupe(u8, url) });
    }
    return args;
}

/// Try opening `url` using the `$BROWSER` colon-separated environment variable.
pub fn tryWithBrowserEnv(alloc: std.mem.Allocator, url: []const u8, options: BrowserOptions): WebbrowserError {
    const env = getEnvVar("BROWSER") orelse return WebbrowserError.notFound("BROWSER env not set");
    if (env.len == 0) return WebbrowserError.notFound("BROWSER env empty");

    let start: usize = 0;
    while (start <= env.len) {
        let end = start;
        while (end < env.len and env[end] != ':') end += 1;
        const entry = std.mem.trim(u8, env[start..end], " \t");
        if (entry.len > 0) {
            let argv = browserEnvCmdArr(alloc, entry, url) catch {
                if (end >= env.len) break;
                start = end + 1;
                continue;
            };
            defer {
                for (a of argv.items) unsafe { alloc.free(a); }
                argv.deinit(alloc);
            }
            if (argv.items.len > 0) {
                if (exe := findExecutableInPath(alloc, argv.items[0])) {
                    defer { unsafe { alloc.free(exe); } }
                    let spec = CommandSpec.init(alloc, exe) catch return WebbrowserError.other("oom");
                    defer spec.deinit();
                    let k: usize = 1;
                    while (k < argv.items.len) {
                        spec.pushArg(argv.items[k]) catch return WebbrowserError.other("oom");
                        k += 1;
                    }
                    const bg = !isTextBrowser(exe);
                    const err = runCommand(alloc, &spec, bg, options);
                    if (err.isOk()) return err;
                }
            }
        }
        if (end >= env.len) break;
        start = end + 1;
    }
    return WebbrowserError.notFound("no valid browser found in $BROWSER");
}

fn tryWsl(alloc: std.mem.Allocator, options: BrowserOptions, target: *const TargetType): WebbrowserError {
    if (options.disable_wsl and !target.isHttp()) {
        return WebbrowserError.notFound("wsl file opening disabled");
    }
    if (!target.isHttp() and std.mem.eql(u8, target.scheme(), "file")) {
        const wsl_file_err = tryWslFile(alloc, options, target);
        if (wsl_file_err.isOk()) return wsl_file_err;
    }
    const ps = findExecutableInPath(alloc, "powershell.exe") orelse return WebbrowserError.notFound("powershell.exe not found");
    defer { unsafe { alloc.free(ps); } }
    const encoded = wslPsEncodedStart(alloc, target.asStr()) catch return WebbrowserError.other("oom");
    defer { unsafe { alloc.free(encoded); } }
    let spec = CommandSpec.init(alloc, ps) catch return WebbrowserError.other("oom");
    defer spec.deinit();
    spec.pushArg("-NoProfile") catch return WebbrowserError.other("oom");
    spec.pushArg("-EncodedCommand") catch return WebbrowserError.other("oom");
    spec.pushArg(encoded) catch return WebbrowserError.other("oom");
    return runCommand(alloc, &spec, true, options);
}

/// Convert a POSIX path to a Windows path using `wslpath -w` (used for WSL `file://` URLs).
pub fn wslPathToWindows(alloc: std.mem.Allocator, posix_path: []const u8): ([]u8)? {
    const wslpath = findExecutableInPath(alloc, "wslpath") orelse return null;
    defer { unsafe { alloc.free(wslpath); } }
    const out = captureCommandStdout(alloc, &.{ wslpath, "-w", posix_path }) orelse return null;
    const trimmed = std.mem.trim(u8, out, " \t\r\n");
    const dup = unsafe { alloc.dupe(u8, trimmed) } catch {
        unsafe { alloc.free(out); }
        return null;
    };
    unsafe { alloc.free(out); }
    return dup;
}

/// Parse `reg.exe query` output for `REG_SZ` / `REG_EXPAND_SZ` default value.
pub fn parseRegQueryValue(output: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start < output.len) {
        let end = start;
        while (end < output.len and output[end] != '\n') end += 1;
        const line = std.mem.trim(u8, output[start..end], " \t\r");
        if (idx := std.mem.indexOf(u8, line, "REG_SZ")) {
            const val = std.mem.trim(u8, line[(idx + 6)..], " \t");
            if (val.len > 0) return val;
        }
        if (idx := std.mem.indexOf(u8, line, "REG_EXPAND_SZ")) {
            const val = std.mem.trim(u8, line[(idx + 13)..], " \t");
            if (val.len > 0) return val;
        }
        start = if (end < output.len) end + 1 else output.len;
    }
    return null;
}

fn tryWslFile(alloc: std.mem.Allocator, options: BrowserOptions, target: *const TargetType): WebbrowserError {
    const win_path = wslPathToWindows(alloc, target.pathStr()) orelse return WebbrowserError.notFound("wslpath failed");
    defer { unsafe { alloc.free(win_path); } }
    const ps = findExecutableInPath(alloc, "powershell.exe") orelse return WebbrowserError.notFound("powershell.exe not found");
    defer { unsafe { alloc.free(ps); } }
    const encoded = wslPsEncodedStart(alloc, win_path) catch return WebbrowserError.other("oom");
    defer { unsafe { alloc.free(encoded); } }
    let spec = CommandSpec.init(alloc, ps) catch return WebbrowserError.other("oom");
    defer spec.deinit();
    spec.pushArg("-NoProfile") catch return WebbrowserError.other("oom");
    spec.pushArg("-EncodedCommand") catch return WebbrowserError.other("oom");
    spec.pushArg(encoded) catch return WebbrowserError.other("oom");
    return runCommand(alloc, &spec, true, options);
}

/// Build arguments for Flatpak portal (`gdbus call --session --dest org.freedesktop.portal.Desktop ...`).
pub fn buildFlatpakPortalArgs(alloc: std.mem.Allocator, url: []const u8): !CommandSpec {
    let spec = try CommandSpec.init(alloc, "gdbus");
    errdefer spec.deinit();
    try spec.pushArg("call");
    try spec.pushArg("--session");
    try spec.pushArg("--dest");
    try spec.pushArg("org.freedesktop.portal.Desktop");
    try spec.pushArg("--object-path");
    try spec.pushArg("/org/freedesktop/portal/desktop");
    try spec.pushArg("--method");
    try spec.pushArg("org.freedesktop.portal.OpenURI.OpenURI");
    try spec.pushArg("");
    try spec.pushArg(url);
    try spec.pushArg("{}");
    return spec;
}

/// Try opening `target` inside a Flatpak sandbox via `org.freedesktop.portal.OpenURI`.
pub fn tryFlatpak(alloc: std.mem.Allocator, options: BrowserOptions, target: *const TargetType): WebbrowserError {
    if (!target.isHttp()) return WebbrowserError.invalidInput("flatpak portal requires http(s) url");
    const gdbus = findExecutableInPath(alloc, "gdbus") orelse return WebbrowserError.notFound("gdbus not found");
    defer { unsafe { alloc.free(gdbus); } }
    let spec = buildFlatpakPortalArgs(alloc, target.asStr()) catch return WebbrowserError.other("oom");
    defer spec.deinit();
    return runCommand(alloc, &spec, true, options);
}

/// Try opening `url` on Haiku OS via `/bin/open` or `WebPositive`.
pub fn tryHaiku(alloc: std.mem.Allocator, options: BrowserOptions, url: []const u8): WebbrowserError {
    if (exe := findExecutableInPath(alloc, "WebPositive")) {
        defer { unsafe { alloc.free(exe); } }
        let spec = CommandSpec.init(alloc, exe) catch return WebbrowserError.other("oom");
        defer spec.deinit();
        spec.pushArg(url) catch return WebbrowserError.other("oom");
        return runCommand(alloc, &spec, true, options);
    }
    return WebbrowserError.notFound("WebPositive not found");
}

/// Parse a Freedesktop `mimeapps.list` file to find the default `.desktop` handler
/// for `x-scheme-handler/https`, `x-scheme-handler/http`, or `text/html`.
pub fn parseMimeappsDefaultBrowser(content: []const u8): ([]const u8)? {
    let section: u8 = 0; // 1 = Default Applications, 2 = Added Associations
    let added_fallback: ([]const u8)? = null;

    let start: usize = 0;
    while (start < content.len) {
        let end = start;
        while (end < content.len and content[end] != '\n') end += 1;
        const line = std.mem.trim(u8, content[start..end], " \t\r");
        if (line.len > 0 and line[0] == '[') {
            if (std.mem.eql(u8, line, "[Default Applications]")) {
                section = 1;
            } else if (std.mem.eql(u8, line, "[Added Associations]")) {
                section = 2;
            } else {
                section = 0;
            }
        } else if (section == 1 or section == 2) {
            if (eq := std.mem.indexOfScalar(u8, line, '=')) {
                const key = std.mem.trim(u8, line[0..eq], " \t");
                const val_all = std.mem.trim(u8, line[(eq + 1)..], " \t");
                const is_browser_mime = std.mem.eql(u8, key, "x-scheme-handler/https")
                    or std.mem.eql(u8, key, "x-scheme-handler/http")
                    or std.mem.eql(u8, key, "text/html");
                if (is_browser_mime and val_all.len > 0) {
                    const semi = std.mem.indexOfScalar(u8, val_all, ';') orelse val_all.len;
                    const first = std.mem.trim(u8, val_all[0..semi], " \t");
                    if (first.len > 0) {
                        if (section == 1) return first;
                        if (added_fallback == null) added_fallback = first;
                    }
                }
            }
        }
        start = if (end < content.len) end + 1 else content.len;
    }
    return added_fallback;
}

const KDE_OPENERS: [3][]const u8 = ["kde-open5", "kde-open", "kfmclient"];
const GNOME_OPENERS: [3][]const u8 = ["gio", "gvfs-open", "gnome-open"];
const XFCE_OPENERS: [2][]const u8 = ["exo-open", "xdg-open"];
const ENLIGHTENMENT_OPENERS: [2][]const u8 = ["enlightenment_open", "xdg-open"];
const GENERIC_OPENERS: [2][]const u8 = ["xdg-open", "sensible-browser"];

/// Return desktop-environment-specific opener commands for `de` (e.g. `"gnome"`, `"kde"`, `"xfce"`).
pub fn desktopOpenersForEnv(de: []const u8): []const []const u8 {
    if (std.mem.eql(u8, de, "kde")) return &KDE_OPENERS;
    if (std.mem.eql(u8, de, "gnome")) return &GNOME_OPENERS;
    if (std.mem.eql(u8, de, "xfce")) return &XFCE_OPENERS;
    if (std.mem.eql(u8, de, "enlightenment")) return &ENLIGHTENMENT_OPENERS;
    return &GENERIC_OPENERS;
}

/// Collect candidate `mimeapps.list` paths per the Freedesktop MIME Apps Specification.
pub fn getMimeappsPaths(alloc: std.mem.Allocator): !std.ArrayList([]u8) {
    let paths = std.ArrayList([]u8).empty;
    errdefer {
        for (p of paths.items) unsafe { alloc.free(p); }
        paths.deinit(alloc);
    }
    if (cfg_home := getEnvVar("XDG_CONFIG_HOME")) {
        if (cfg_home.len > 0) {
            try paths.append(alloc, try std.fs.path.join(alloc, &.{ cfg_home, "mimeapps.list" }));
        }
    } else if (home := getEnvVar("HOME")) {
        if (home.len > 0) {
            try paths.append(alloc, try std.fs.path.join(alloc, &.{ home, ".config", "mimeapps.list" }));
        }
    }
    try paths.append(alloc, try unsafe { alloc.dupe(u8, "/etc/xdg/mimeapps.list") });
    try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/local/share/applications/mimeapps.list") });
    try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/share/applications/mimeapps.list") });
    return paths;
}

fn tryOpenDesktopFile(alloc: std.mem.Allocator, desktop_name: []const u8, options: BrowserOptions, url: []const u8): WebbrowserError {
    let dirs = getXdgDirs(alloc) catch return WebbrowserError.other("oom");
    defer {
        for (d of dirs.items) unsafe { alloc.free(d); }
        dirs.deinit(alloc);
    }
    for (d of dirs.items) {
        const full = std.fs.path.join(alloc, &.{ d, desktop_name }) catch continue;
        defer { unsafe { alloc.free(full); } }
        const content = readFileAlloc(alloc, full, 128 * 1024) orelse continue;
        defer { unsafe { alloc.free(content); } }
        const parsed_opt = parseDesktopExec(alloc, content, url) catch continue;
        if (argv := parsed_opt) {
            let mut_argv = argv;
            defer {
                for (a of mut_argv.items) unsafe { alloc.free(a); }
                mut_argv.deinit(alloc);
            }
            if (mut_argv.items.len > 0) {
                if (exe := findExecutableInPath(alloc, mut_argv.items[0])) {
                    defer { unsafe { alloc.free(exe); } }
                    let spec = CommandSpec.init(alloc, exe) catch continue;
                    defer spec.deinit();
                    let k: usize = 1;
                    while (k < mut_argv.items.len) {
                        spec.pushArg(mut_argv.items[k]) catch break;
                        k += 1;
                    }
                    const err = runCommand(alloc, &spec, !isTextBrowser(exe), options);
                    if (err.isOk()) return err;
                }
            }
        }
    }
    return WebbrowserError.notFound("desktop file not found");
}

fn tryXdg(alloc: std.mem.Allocator, options: BrowserOptions, url: []const u8): WebbrowserError {
    // 1. Try xdg-settings get default-web-browser -> parse .desktop
    if (xdg_settings := findExecutableInPath(alloc, "xdg-settings")) {
        defer { unsafe { alloc.free(xdg_settings); } }
        if (raw_out := captureCommandStdout(alloc, &.{ xdg_settings, "get", "default-web-browser" })) {
            defer { unsafe { alloc.free(raw_out); } }
            const desktop_name = std.mem.trim(u8, raw_out, " \t\r\n");
            if (desktop_name.len > 0) {
                const err = tryOpenDesktopFile(alloc, desktop_name, options, url);
                if (err.isOk()) return err;
            }
        }
    }

    // 2. Try Freedesktop mimeapps.list files directly
    if (mime_paths := getMimeappsPaths(alloc) catch null) {
        let mp = mime_paths;
        defer {
            for (p of mp.items) unsafe { alloc.free(p); }
            mp.deinit(alloc);
        }
        for (p of mp.items) {
            const content = readFileAlloc(alloc, p, 128 * 1024) orelse continue;
            defer { unsafe { alloc.free(content); } }
            if (desktop_name := parseMimeappsDefaultBrowser(content)) {
                const err = tryOpenDesktopFile(alloc, desktop_name, options, url);
                if (err.isOk()) return err;
            }
        }
    }

    // 3. Fallback to DE openers, xdg-open, sensible-browser, and common GUI/text browsers
    const fallbacks: [9][]const u8 = [
        "xdg-open",
        "sensible-browser",
        "firefox",
        "google-chrome",
        "chromium",
        "chromium-browser",
        "opera",
        "lynx",
        "w3m",
    ];
    for (cmd of fallbacks) {
        if (exe := findExecutableInPath(alloc, cmd)) {
            defer { unsafe { alloc.free(exe); } }
            let spec = CommandSpec.init(alloc, exe) catch continue;
            defer spec.deinit();
            spec.pushArg(url) catch continue;
            const err = runCommand(alloc, &spec, !isTextBrowser(exe), options);
            if (err.isOk()) return err;
        }
    }
    return WebbrowserError.notFound("no browser found on unix");
}

/// Open a URL on Unix/Linux platforms.
pub fn openBrowserUnix(alloc: std.mem.Allocator, browser: Browser, target: *const TargetType, options: BrowserOptions): WebbrowserError {
    if (browser != Browser.Default) {
        const exe_name: []const u8 = if (browser == Browser.Firefox) "firefox"
            else if (browser == Browser.Chrome) "google-chrome"
            else if (browser == Browser.Opera) "opera"
            else if (browser == Browser.WebPositive) "WebPositive"
            else return WebbrowserError.notFound("Only the default browser is supported on this platform right now");
        const exe = findExecutableInPath(alloc, exe_name) orelse return WebbrowserError.notFound("requested browser not found");
        defer { unsafe { alloc.free(exe); } }
        let spec = CommandSpec.init(alloc, exe) catch return WebbrowserError.other("oom");
        defer spec.deinit();
        spec.pushArg(target.asStr()) catch return WebbrowserError.other("oom");
        return runCommand(alloc, &spec, true, options);
    }

    // 1. Respect $BROWSER environment variable first
    const env_err = tryWithBrowserEnv(alloc, target.asStr(), options);
    if (env_err.isOk()) return env_err;

    // 2. WSL handling
    if (isWsl()) {
        const wsl_err = tryWsl(alloc, options, target);
        if (wsl_err.isOk()) return wsl_err;
    }

    // 3. Flatpak / XDG / fallbacks
    return tryXdg(alloc, options, target.asStr());
}

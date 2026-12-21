// Core types for `webbrowser` mirroring `crates.io/webbrowser@1.2.8/src/lib.rs`:
// `Browser`, `ParseBrowserError`, `WebbrowserError`, `BrowserOptions`, and `TargetType`.

const std = @import("std");

/// Browser types available across platforms.
pub enum Browser {
    /// Operating system's default browser.
    Default,
    /// Mozilla Firefox.
    Firefox,
    /// Microsoft Internet Explorer.
    InternetExplorer,
    /// Google Chrome.
    Chrome,
    /// Opera.
    Opera,
    /// macOS Safari.
    Safari,
    /// Haiku's WebPositive.
    WebPositive,

    /// Human-readable display name matching `fmt::Display for Browser`.
    pub fn displayName(): []const u8 {
        if (_ == Browser.Default) return "Default";
        if (_ == Browser.Firefox) return "Firefox";
        if (_ == Browser.InternetExplorer) return "Internet Explorer";
        if (_ == Browser.Chrome) return "Chrome";
        if (_ == Browser.Opera) return "Opera";
        if (_ == Browser.Safari) return "Safari";
        return "WebPositive";
    }

    /// Parse a lowercase browser name (matching `FromStr for Browser`).
    pub static fn fromStr(s: []const u8): Browser? {
        if (std.mem.eql(u8, s, "firefox")) return Browser.Firefox;
        if (std.mem.eql(u8, s, "default")) return Browser.Default;
        if (std.mem.eql(u8, s, "ie") or std.mem.eql(u8, s, "internet explorer") or std.mem.eql(u8, s, "internetexplorer")) {
            return Browser.InternetExplorer;
        }
        if (std.mem.eql(u8, s, "chrome")) return Browser.Chrome;
        if (std.mem.eql(u8, s, "opera")) return Browser.Opera;
        if (std.mem.eql(u8, s, "safari")) return Browser.Safari;
        if (std.mem.eql(u8, s, "webpositive")) return Browser.WebPositive;
        return null;
    }

    /// Case-insensitive browser name parser convenience helper.
    pub static fn fromStrIgnoreCase(s: []const u8): Browser? {
        if (s.len == 0 or s.len > 32) return null;
        let buf: [32]u8 = undefined;
        let i: usize = 0;
        while (i < s.len) {
            buf[i] = std.ascii.toLower(s[i]);
            i += 1;
        }
        return Browser.fromStr(buf[0..s.len]);
    }
}

/// Error returned when parsing a browser name fails.
pub struct ParseBrowserError {
    pub fn description(): []const u8 {
        return "invalid browser";
    }
    pub fn display(): []const u8 {
        return "Invalid browser given";
    }
}

/// Error categories mirroring `std::io::ErrorKind` used by `webbrowser`.
pub enum WebbrowserErrorKind {
    None,
    NotFound,
    PermissionDenied,
    InvalidInput,
    Unsupported,
    Other,
}

/// Result status returned by `webbrowser` open functions.
pub struct WebbrowserError {
    pub kind: WebbrowserErrorKind,
    pub msg: []const u8,

    pub static fn ok(): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.None, msg: "" };
    }

    pub static fn notFound(msg: []const u8): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.NotFound, msg: msg };
    }

    pub static fn permissionDenied(msg: []const u8): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.PermissionDenied, msg: msg };
    }

    pub static fn invalidInput(msg: []const u8): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.InvalidInput, msg: msg };
    }

    pub static fn unsupported(msg: []const u8): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.Unsupported, msg: msg };
    }

    pub static fn other(msg: []const u8): WebbrowserError {
        return WebbrowserError { kind: WebbrowserErrorKind.Other, msg: msg };
    }

    pub fn isOk(): bool {
        return _.kind == WebbrowserErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != WebbrowserErrorKind.None;
    }
}

/// Configuration options to override default browser-opening behavior.
pub struct BrowserOptions {
    pub suppress_output: bool,
    pub target_hint: []const u8,
    pub dry_run: bool,
    pub dont_switch: bool,
    pub hardened: bool,
    pub disable_wsl: bool,

    pub static fn new(): BrowserOptions {
        return BrowserOptions {
            suppress_output: true,
            target_hint: "_blank",
            dry_run: false,
            dont_switch: false,
            hardened: false,
            disable_wsl: false,
        };
    }

    pub static fn defaultOptions(): BrowserOptions {
        return BrowserOptions.new();
    }

    pub fn clone(): BrowserOptions {
        return BrowserOptions {
            suppress_output: _.suppress_output,
            target_hint: _.target_hint,
            dry_run: _.dry_run,
            dont_switch: _.dont_switch,
            hardened: _.hardened,
            disable_wsl: _.disable_wsl,
        };
    }

    pub fn withSuppressOutput(suppress_output: bool): BrowserOptions {
        let next = _.clone();
        next.suppress_output = suppress_output;
        return next;
    }

    pub fn withTargetHint(target_hint: []const u8): BrowserOptions {
        let next = _.clone();
        next.target_hint = target_hint;
        return next;
    }

    pub fn withDryRun(dry_run: bool): BrowserOptions {
        let next = _.clone();
        next.dry_run = dry_run;
        return next;
    }

    pub fn withDontSwitch(dont_switch: bool): BrowserOptions {
        let next = _.clone();
        next.dont_switch = dont_switch;
        return next;
    }

    pub fn withHardened(hardened: bool): BrowserOptions {
        let next = _.clone();
        next.hardened = hardened;
        return next;
    }

    pub fn withDisableWsl(disable_wsl: bool): BrowserOptions {
        let next = _.clone();
        next.disable_wsl = disable_wsl;
        return next;
    }
}

/// Result of parsing a URL or local file path into `TargetType`.
pub struct TargetTypeResult {
    pub ok: bool,
    pub target: TargetType,
    pub err: WebbrowserError,
}

/// Normalized target URL (HTTP/HTTPS, `file://`, or custom scheme).
/// Local file paths are normalized into `file://...` URLs.
pub struct TargetType {
    alloc: std.mem.Allocator,
    raw: []u8,
    scheme_len: usize,
    host_start: usize,
    host_len: usize,
    path_start: usize,

    pub static fn empty(alloc: std.mem.Allocator): TargetType {
        return TargetType {
            alloc: alloc,
            raw: &.{},
            scheme_len: 0,
            host_start: 0,
            host_len: 0,
            path_start: 0,
        };
    }

    pub fn deinit(*_) {
        if (_.raw.len > 0) {
            unsafe { _.alloc.free(_.raw); }
            _.raw = _.raw[0..0];
        }
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn scheme(): []const u8 {
        return _.raw[0.._.scheme_len];
    }

    pub fn hostStr(): ([]const u8)? {
        if (_.host_len == 0) return null;
        return _.raw[_.host_start..(_.host_start + _.host_len)];
    }

    pub fn pathStr(): []const u8 {
        if (_.path_start >= _.raw.len) return "";
        return _.raw[_.path_start..];
    }

    /// Returns true if this target represents an `http` or `https` URL.
    pub fn isHttp(): bool {
        const s = _.scheme();
        return std.mem.eql(u8, s, "http") or std.mem.eql(u8, s, "https");
    }

    /// Returns the URL string if HTTP(S), else `null`.
    pub fn getHttpUrl(): ([]const u8)? {
        if (_.isHttp()) return _.asStr();
        return null;
    }

    /// Parse a URL or local file path into a `TargetType`.
    /// Single-letter schemes (e.g. `C:\path\file.html`) are treated as Windows drive file paths.
    pub static fn parse(alloc: std.mem.Allocator, value: []const u8): TargetTypeResult {
        if (value.len == 0) {
            return TargetTypeResult {
                ok: false,
                target: TargetType.empty(alloc),
                err: WebbrowserError.invalidInput("empty url"),
            };
        }
        // Check for valid RFC 3986 scheme followed by ':'
        if (colon := findSchemeColon(value)) {
            if (colon == 1 and value.len >= 3 and (value[2] == '\\' or value[2] == '/')) {
                return TargetType.fromFilePath(alloc, value);
            }
            if (colon >= 2) {
                return TargetType.fromUrlSlice(alloc, value, colon);
            }
        }
        // Handle UNC paths `\\server\share\path`
        if (value.len >= 2 and value[0] == '\\' and value[1] == '\\') {
            return TargetType.fromUncPath(alloc, value);
        }
        return TargetType.fromFilePath(alloc, value);
    }

    static fn fromUrlSlice(alloc: std.mem.Allocator, value: []const u8, colon: usize): TargetTypeResult {
        let buf = unsafe { alloc.alloc(u8, value.len) } catch {
            return TargetTypeResult { ok: false, target: TargetType.empty(alloc), err: WebbrowserError.other("oom") };
        };
        let i: usize = 0;
        while (i < value.len) {
            buf[i] = if (i < colon) std.ascii.toLower(value[i]) else value[i];
            i += 1;
        }
        let host_start: usize = 0;
        let host_len: usize = 0;
        let path_start: usize = colon + 1;
        if (colon + 3 <= value.len and value[colon + 1] == '/' and value[colon + 2] == '/') {
            const after_slashes = colon + 3;
            let p = after_slashes;
            while (p < value.len and value[p] != '/' and value[p] != '?' and value[p] != '#') {
                p += 1;
            }
            host_start = after_slashes;
            host_len = p - after_slashes;
            path_start = p;
        }
        return TargetTypeResult {
            ok: true,
            target: TargetType {
                alloc: alloc,
                raw: buf,
                scheme_len: colon,
                host_start: host_start,
                host_len: host_len,
                path_start: path_start,
            },
            err: WebbrowserError.ok(),
        };
    }

    static fn fromUncPath(alloc: std.mem.Allocator, value: []const u8): TargetTypeResult {
        // `\\server\share\file.html` -> `file://server/share/file.html`
        let out = std.ArrayList(u8).empty;
        out.appendSlice(alloc, "file://") catch {
            return TargetTypeResult { ok: false, target: TargetType.empty(alloc), err: WebbrowserError.other("oom") };
        };
        let i: usize = 2;
        while (i < value.len) {
            const c = if (value[i] == '\\') '/' else value[i];
            appendPercentEncodedChar(alloc, &out, c);
            i += 1;
        }
        const owned = out.toOwnedSlice(alloc) catch {
            out.deinit(alloc);
            return TargetTypeResult { ok: false, target: TargetType.empty(alloc), err: WebbrowserError.other("oom") };
        };
        const res = TargetType.fromUrlSlice(alloc, owned, 4);
        unsafe { alloc.free(owned); }
        return res;
    }

    /// Convert a local file path (absolute or relative) to a `file://` URL.
    pub static fn fromFilePath(alloc: std.mem.Allocator, value: []const u8): TargetTypeResult {
        let out = std.ArrayList(u8).empty;
        defer out.deinit(alloc);
        out.appendSlice(alloc, "file://") catch {
            return TargetTypeResult { ok: false, target: TargetType.empty(alloc), err: WebbrowserError.other("oom") };
        };
        const is_win_drive = value.len >= 2 and std.ascii.isAlphabetic(value[0]) and value[1] == ':';
        const is_abs_posix = value.len >= 1 and value[0] == '/';
        if (is_win_drive) {
            out.append(alloc, '/') catch {};
            let i: usize = 0;
            while (i < value.len) {
                const c = if (value[i] == '\\') '/' else value[i];
                appendPercentEncodedChar(alloc, &out, c);
                i += 1;
            }
        } else if (is_abs_posix) {
            let i: usize = 0;
            while (i < value.len) {
                appendPercentEncodedChar(alloc, &out, value[i]);
                i += 1;
            }
        } else {
            let cwd_buf: [1024]u8 = undefined;
            const cwd_ptr = std.c.getcwd(&cwd_buf, cwd_buf.len);
            let cwd: []const u8 = "/";
            if (cwd_ptr != null) {
                unsafe {
                    cwd = std.mem.span(@as([*:0]const u8, @ptrCast(cwd_ptr.?)));
                }
            }
            let j: usize = 0;
            while (j < cwd.len) {
                appendPercentEncodedChar(alloc, &out, cwd[j]);
                j += 1;
            }
            if (cwd.len == 0 or cwd[cwd.len - 1] != '/') out.append(alloc, '/') catch {};
            let i: usize = 0;
            while (i < value.len) {
                const c = if (value[i] == '\\') '/' else value[i];
                appendPercentEncodedChar(alloc, &out, c);
                i += 1;
            }
        }
        return TargetType.fromUrlSlice(alloc, out.items, 4);
    }
}

fn findSchemeColon(s: []const u8): usize? {
    if (s.len == 0 or !std.ascii.isAlphabetic(s[0])) return null;
    let i: usize = 1;
    while (i < s.len) {
        const c = s[i];
        if (c == ':') return i;
        const ok = std.ascii.isAlphabetic(c) or (c >= '0' and c <= '9') or c == '+' or c == '-' or c == '.';
        if (!ok) return null;
        i += 1;
    }
    return null;
}

fn appendPercentEncodedChar(alloc: std.mem.Allocator, out: *std.ArrayList(u8), c: u8) {
    if (c == ' ') {
        out.appendSlice(alloc, "%20") catch {};
    } else if (c == '#') {
        out.appendSlice(alloc, "%23") catch {};
    } else if (c == '?') {
        out.appendSlice(alloc, "%3F") catch {};
    } else if (c == '%') {
        out.appendSlice(alloc, "%25") catch {};
    } else {
        out.append(alloc, c) catch {};
    }
}

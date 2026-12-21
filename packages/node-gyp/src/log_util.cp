// packages/node-gyp/src/log_util.cp
// Logger, registry/path utilities, Node release URL resolution, and download/CA helpers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, trim } from "cap:ascii";
import { sha256 } from "cap:crypto";

/// Log severity levels matching npmlog / node-gyp Logger.
pub enum LogLevel {
    Silly = 0,
    Verbose = 1,
    Info = 2,
    Timing = 3,
    Http = 4,
    Notice = 5,
    Warn = 6,
    Error = 7,
    Silent = 8,
}

pub fn parseLogLevel(name: string): LogLevel {
    if (eqIgnoreCase(name, "silly")) return LogLevel.Silly;
    if (eqIgnoreCase(name, "verbose")) return LogLevel.Verbose;
    if (eqIgnoreCase(name, "info")) return LogLevel.Info;
    if (eqIgnoreCase(name, "timing")) return LogLevel.Timing;
    if (eqIgnoreCase(name, "http")) return LogLevel.Http;
    if (eqIgnoreCase(name, "notice")) return LogLevel.Notice;
    if (eqIgnoreCase(name, "warn")) return LogLevel.Warn;
    if (eqIgnoreCase(name, "error")) return LogLevel.Error;
    if (eqIgnoreCase(name, "silent")) return LogLevel.Silent;
    return LogLevel.Info;
}

pub fn logLevelName(lvl: LogLevel): string {
    return switch (lvl) {
        LogLevel.Silly => "sill",
        LogLevel.Verbose => "verb",
        LogLevel.Info => "info",
        LogLevel.Timing => "timing",
        LogLevel.Http => "http",
        LogLevel.Notice => "notice",
        LogLevel.Warn => "WARN",
        LogLevel.Error => "ERR!",
        LogLevel.Silent => "silent",
    };
}

/// Captured log entry for deterministic testing and buffered output.
pub struct LogRecord {
    pub level: LogLevel = LogLevel.Info;
    pub heading: string = "gyp";
    pub prefix: string = "";
    pub message: string = "";
}

/// Pure-CP port of `lib/log.js` Logger.
pub struct Logger {
    pub level: LogLevel;
    pub heading: string;
    pub paused: bool;
    pub records: std.ArrayListUnmanaged(LogRecord);

    pub static fn init(): Logger {
        return Logger{
            level: LogLevel.Info,
            heading: "gyp",
            paused: false,
            records: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    pub fn setLevel(*_, name: string) {
        _.level = parseLogLevel(name);
    }

    pub fn shouldLog(lvl: LogLevel): bool {
        if (_.level == LogLevel.Silent) return false;
        return @intFromEnum(lvl) >= @intFromEnum(_.level);
    }

    pub fn emit(*_, alloc: std.mem.Allocator, lvl: LogLevel, prefix: string, message: string): void! {
        if (!_.shouldLog(lvl)) return;
        try _.records.append(alloc, LogRecord{
            level: lvl,
            heading: _.heading,
            prefix: prefix,
            message: message,
        });
    }

    pub fn silly(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Silly, prefix, msg);
    }

    pub fn verbose(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Verbose, prefix, msg);
    }

    pub fn info(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Info, prefix, msg);
    }

    pub fn http(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Http, prefix, msg);
    }

    pub fn warn(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Warn, prefix, msg);
    }

    pub fn err(*_, alloc: std.mem.Allocator, prefix: string, msg: string): void! {
        try _.emit(alloc, LogLevel.Error, prefix, msg);
    }

    pub fn pause(*_) {
        _.paused = true;
    }

    pub fn resumeLog(*_) {
        _.paused = false;
    }

    pub fn clear(*_) {
        _.records.clearRetainingCapacity();
    }

    pub fn formatRecord(alloc: std.mem.Allocator, rec: LogRecord): []u8! {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(rec.heading);
        try out.appendByte(' ');
        try out.appendSlice(logLevelName(rec.level));
        if (rec.prefix.len > 0) {
            try out.appendByte(' ');
            try out.appendSlice(rec.prefix);
        }
        try out.appendByte(' ');
        try out.appendSlice(rec.message);
        return out.toOwnedSlice();
    }

    pub fn countByLevel(lvl: LogLevel): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (_.records.items[i].level == lvl) count += 1;
            i += 1;
        }
        return count;
    }
}

/// Semver triple used across node-gyp release and toolchain checks.
pub struct SemverTriple {
    pub major: u32 = 0;
    pub minor: u32 = 0;
    pub patch: u32 = 0;
    pub prerelease: string = "";
    pub valid: bool = false;
}

pub fn parseSemver(raw: string): SemverTriple {
    let s = trim(raw);
    if (s.len > 0 && (s[0] == 'v' || s[0] == 'V')) {
        s = s[1..];
    }
    let pre: string = "";
    if (dash := std.mem.indexOfScalar(u8, s, '-')) {
        pre = s[dash + 1 ..];
        s = s[0..dash];
    }
    let it = std.mem.splitScalar(u8, s, '.');
    const p1 = it.next() orelse return SemverTriple{};
    const p2 = it.next() orelse return SemverTriple{};
    const p3 = it.next() orelse return SemverTriple{};
    const maj = std.fmt.parseInt(u32, p1, 10) catch return SemverTriple{};
    const min = std.fmt.parseInt(u32, p2, 10) catch return SemverTriple{};
    const pat = std.fmt.parseInt(u32, p3, 10) catch return SemverTriple{};
    return SemverTriple{
        major: maj,
        minor: min,
        patch: pat,
        prerelease: pre,
        valid: true,
    };
}

pub fn semverGte(a: SemverTriple, b: SemverTriple): bool {
    if (a.major != b.major) return a.major > b.major;
    if (a.minor != b.minor) return a.minor > b.minor;
    return a.patch >= b.patch;
}

/// Normalize backslashes to forward slashes and ensure trailing slash (`lib/process-release.js`).
pub fn normalizeUrlPath(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        try out.appendByte(if (ch == '\\') '/' else ch);
        i += 1;
    }
    if (out.items.len == 0 || out.items[out.items.len - 1] != '/') {
        try out.appendByte('/');
    }
    return out.toOwnedSlice();
}

/// Resolve Windows `node.lib` URL for a given arch and dist base URL (`resolveLibUrl`).
pub fn resolveLibUrl(alloc: std.mem.Allocator, name: string, defaultUrl: string, arch: string, major: u32): []u8! {
    const base = try normalizeUrlPath(alloc, defaultUrl);
    defer { unsafe { alloc.free(base); } }
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(base);
    if (major >= 4) {
        try out.appendSlice("win-");
        try out.appendSlice(arch);
        try out.appendByte('/');
        try out.appendSlice(name);
        try out.appendSlice(".lib");
    } else if (std.mem.eql(u8, arch, "x64")) {
        try out.appendSlice("x64/");
        try out.appendSlice(name);
        try out.appendSlice(".lib");
    } else {
        try out.appendSlice(name);
        try out.appendSlice(".lib");
    }
    return out.toOwnedSlice();
}

/// Parsed Node.js release metadata (`lib/process-release.js`).
pub struct ReleaseInfo {
    pub version: string = "";
    pub semver: SemverTriple = SemverTriple{};
    pub versionDir: string = "";
    pub name: string = "node";
    pub baseUrl: []u8 = "";
    pub tarballUrl: []u8 = "";
    pub shasumsUrl: []u8 = "";
    pub libUrl32: []u8 = "";
    pub libUrl64: []u8 = "";
    pub libUrlArm64: []u8 = "";
    pub libPath32: string = "win-x86/node.lib";
    pub libPath64: string = "win-x64/node.lib";
    pub libPathArm64: string = "win-arm64/node.lib";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.baseUrl.len > 0) unsafe { alloc.free(_.baseUrl); }
        if (_.tarballUrl.len > 0) unsafe { alloc.free(_.tarballUrl); }
        if (_.shasumsUrl.len > 0) unsafe { alloc.free(_.shasumsUrl); }
        if (_.libUrl32.len > 0) unsafe { alloc.free(_.libUrl32); }
        if (_.libUrl64.len > 0) unsafe { alloc.free(_.libUrl64); }
        if (_.libUrlArm64.len > 0) unsafe { alloc.free(_.libUrlArm64); }
    }
}

/// Compute release URLs and lib paths for a target Node.js version (`processRelease`).
pub fn processRelease(
    alloc: std.mem.Allocator,
    targetVersion: string,
    distUrlOpt: string,
    headersUrlOpt: string,
    releaseName: string,
): ReleaseInfo! {
    const sv = parseSemver(targetVersion);
    const name = if (releaseName.len > 0) releaseName else "node";
    let cleanVer = targetVersion;
    if (cleanVer.len > 0 && (cleanVer[0] == 'v' || cleanVer[0] == 'V')) {
        cleanVer = cleanVer[1..];
    }

    const rootUrl = if (distUrlOpt.len > 0) distUrlOpt else "https://nodejs.org/download/release";
    const normRoot = try normalizeUrlPath(alloc, rootUrl);
    defer { unsafe { alloc.free(normRoot); } }

    const baseUrl = try std.fmt.allocPrint(alloc, "{s}v{s}/", .{ normRoot, cleanVer });
    errdefer { unsafe { alloc.free(baseUrl); } }

    const tarballUrl = if (headersUrlOpt.len > 0)
        try unsafe { alloc.dupe(u8, headersUrlOpt) }
    else
        try std.fmt.allocPrint(alloc, "{s}{s}-v{s}-headers.tar.gz", .{ baseUrl, name, cleanVer });
    errdefer { unsafe { alloc.free(tarballUrl); } }

    const shasumsUrl = try std.fmt.allocPrint(alloc, "{s}SHASUMS256.txt", .{ baseUrl });
    errdefer { unsafe { alloc.free(shasumsUrl); } }

    const libUrl32 = try resolveLibUrl(alloc, name, baseUrl, "x86", sv.major);
    errdefer { unsafe { alloc.free(libUrl32); } }
    const libUrl64 = try resolveLibUrl(alloc, name, baseUrl, "x64", sv.major);
    errdefer { unsafe { alloc.free(libUrl64); } }
    const libUrlArm64 = try resolveLibUrl(alloc, name, baseUrl, "arm64", sv.major);
    errdefer { unsafe { alloc.free(libUrlArm64); } }

    return ReleaseInfo{
        version: cleanVer,
        semver: sv,
        versionDir: cleanVer,
        name: name,
        baseUrl: baseUrl,
        tarballUrl: tarballUrl,
        shasumsUrl: shasumsUrl,
        libUrl32: libUrl32,
        libUrl64: libUrl64,
        libUrlArm64: libUrlArm64,
    };
}

/// Find Node.js root directory given `execPath` (`lib/find-node-directory.js`).
pub fn findNodeDirectory(alloc: std.mem.Allocator, execPath: string, isWindows: bool): []u8! {
    const dir = std.fs.path.dirname(execPath) orelse return unsafe { alloc.dupe(u8, "") };
    const base = std.fs.path.basename(dir);
    if (std.mem.eql(u8, base, "bin") || (isWindows && eqIgnoreCase(base, "Release")) || (isWindows && eqIgnoreCase(base, "Debug"))) {
        const parent = std.fs.path.dirname(dir) orelse dir;
        if (isWindows && (eqIgnoreCase(base, "Release") || eqIgnoreCase(base, "Debug"))) {
            const pbase = std.fs.path.basename(parent);
            if (eqIgnoreCase(pbase, "out")) {
                return unsafe { alloc.dupe(u8, std.fs.path.dirname(parent) orelse parent) };
            }
        }
        return unsafe { alloc.dupe(u8, parent) };
    }
    return unsafe { alloc.dupe(u8, dir) };
}

/// Windows registry key-value entry (`lib/util.js`).
pub struct RegEntry {
    pub key: string = "";
    pub valueName: string = "";
    pub value: string = "";
}

/// Search an in-memory registry table by key prefix and value name (`regGetValue` / `regSearchKeys`).
pub fn regGetValue(entries: []const RegEntry, key: string, valueName: string): string? {
    let i: usize = 0;
    while (i < entries.len) {
        if (eqIgnoreCase(entries[i].key, key) && eqIgnoreCase(entries[i].valueName, valueName)) {
            return entries[i].value;
        }
        i += 1;
    }
    return null;
}

pub fn regSearchKeys(
    alloc: std.mem.Allocator,
    entries: []const RegEntry,
    keys: []const string,
    valueName: string,
    addOpts: []const string,
): string? {
    * = alloc;
    * = addOpts;
    let ki: usize = 0;
    while (ki < keys.len) {
        if (v := regGetValue(entries, keys[ki], valueName)) {
            return v;
        }
        ki += 1;
    }
    return null;
}

/// Download & proxy configuration (`lib/download.js`).
pub struct DownloadConfig {
    pub url: string = "";
    pub proxy: string = "";
    pub noproxy: string = "";
    pub cafile: string = "";
    pub strictSsl: bool = true;
    pub timeoutMs: u32 = 30000;
}

/// Parse PEM certificate blocks from CA bundle text (`readCAFile`).
pub fn parsePemCertBlocks(alloc: std.mem.Allocator, content: string): std.ArrayListUnmanaged(string)! {
    let certs: std.ArrayListUnmanaged(string) = .empty;
    errdefer certs.deinit(alloc);
    const beginMarker = "-----BEGIN CERTIFICATE-----";
    const endMarker = "-----END CERTIFICATE-----";
    let pos: usize = 0;
    while (pos < content.len) {
        const start = std.mem.indexOfPos(u8, content, pos, beginMarker) orelse break;
        const endPos = std.mem.indexOfPos(u8, content, start, endMarker) orelse break;
        const certEnd = endPos + endMarker.len;
        try certs.append(alloc, content[start..certEnd]);
        pos = certEnd;
    }
    return certs;
}

/// Compute lowercase hex SHA-256 digest of bytes (`ShaSum` in `lib/install.js`).
pub fn sha256Hex(data: []const u8): [64]u8 {
    const digest = sha256(data);
    const hexChars = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i * 2] = hexChars[(digest[i] >> 4) & 0x0f];
        out[i * 2 + 1] = hexChars[digest[i] & 0x0f];
        i += 1;
    }
    return out;
}

/// Check whether a URL host matches a comma-separated NO_PROXY list.
pub fn shouldBypassProxy(host: string, noproxy: string): bool {
    if (noproxy.len == 0) return false;
    let it = std.mem.splitScalar(u8, noproxy, ',');
    while (entryRaw := it.next()) {
        const entry = trim(entryRaw);
        if (entry.len == 0) continue;
        if (std.mem.eql(u8, entry, "*")) return true;
        if (eqIgnoreCase(host, entry)) return true;
        if (entry[0] == '.' && host.len > entry.len) {
            if (eqIgnoreCase(host[host.len - entry.len ..], entry)) return true;
        }
    }
    return false;
}

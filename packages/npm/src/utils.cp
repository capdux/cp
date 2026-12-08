// Formatting, bytes/duration display, UUID validation, engine validation, timers, update notifier, and path helpers.
// Ported from npm@12.2.3 (lib/utils/format-bytes.js, validate-uuid.js, timers.js, cli/validate-engines.js, cli/update-notifier.js, key-values.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    NPM_VERSION,
    trimAscii,
    isAsciiDigit,
    eqlIgnoreCase,
} from "./types.cp";
import { parseSemVer, compareSemVer, satisfies, diffSemVer } from "./semver_util.cp";

// ============================================================================
// Byte & Duration Formatting (lib/utils/format-bytes.js)
// ============================================================================

/// Formats byte sizes matching npm's `format-bytes.js` (B, kB, MB, GB, TB).
pub fn formatBytes(bytes: u64, out: *SmallStr) {
    out.clear();
    if (bytes < 1000) {
        out.appendU64(bytes);
        out.append(" B");
        return;
    }
    let tmp: [32]u8 = undefined;
    if (bytes < 1_000_000) {
        const val = @as(f64, @floatFromInt(bytes)) / 1000.0;
        const s = std.fmt.bufPrint(&tmp, "{d:.1} kB", .{val}) catch return;
        out.set(s);
        return;
    }
    if (bytes < 1_000_000_000) {
        const val = @as(f64, @floatFromInt(bytes)) / 1_000_000.0;
        const s = std.fmt.bufPrint(&tmp, "{d:.1} MB", .{val}) catch return;
        out.set(s);
        return;
    }
    const val = @as(f64, @floatFromInt(bytes)) / 1_000_000_000.0;
    const s = std.fmt.bufPrint(&tmp, "{d:.2} GB", .{val}) catch return;
    out.set(s);
}

/// Formats elapsed milliseconds as human-readable npm duration (e.g. "245ms", "2s", "1m 12s").
pub fn formatDurationMs(ms: u64, out: *SmallStr) {
    out.clear();
    if (ms < 1000) {
        out.appendU64(ms);
        out.append("ms");
        return;
    }
    const secs = ms / 1000;
    if (secs < 60) {
        out.appendU64(secs);
        out.appendByte('s');
        return;
    }
    const mins = secs / 60;
    const rem_secs = secs % 60;
    out.appendU64(mins);
    out.append("m ");
    out.appendU64(rem_secs);
    out.appendByte('s');
}

// ============================================================================
// UUID Validation (lib/utils/validate-uuid.js)
// ============================================================================

fn isHexChar(c: u8): bool {
    return (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
}

/// Validates a canonical RFC 4122 UUID (8-4-4-4-12 hex format).
pub fn isValidUuid(s: []const u8): bool {
    if (s.len != 36) return false;
    let i: usize = 0;
    while (i < 36) {
        if (i == 8 or i == 13 or i == 18 or i == 23) {
            if (s[i] != '-') return false;
        } else {
            if (!isHexChar(s[i])) return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// Engine Validation (lib/cli/validate-engines.js)
// ============================================================================

pub struct EngineValidationResult {
    pub supported: bool = true,
    pub node_version: SmallStr = SmallStr{},
    pub required_range: SmallStr = SmallStr{},
    pub message: LongStr = LongStr{},
}

/// Validates current Node.js runtime version against npm@12.2.3 engine requirements (`^20.17.0 || >=22.9.0`).
pub fn validateNodeEngine(node_version: []const u8, required_range: []const u8): EngineValidationResult {
    let res = EngineValidationResult{};
    res.node_version.set(node_version);
    const req = if (required_range.len > 0) required_range else "^20.17.0 || >=22.9.0";
    res.required_range.set(req);
    if (satisfies(node_version, req)) {
        res.supported = true;
        res.message.set("Node.js engine version is supported.");
    } else {
        res.supported = false;
        res.message.set("npm v");
        res.message.append(NPM_VERSION);
        res.message.append(" does not support Node.js ");
        res.message.append(node_version);
        res.message.append(" (requires ");
        res.message.append(req);
        res.message.appendByte(')');
    }
    return res;
}

// ============================================================================
// Update Notifier (lib/cli/update-notifier.js)
// ============================================================================

pub struct UpdateNotice {
    pub has_update: bool = false,
    pub current_version: SmallStr = SmallStr{},
    pub latest_version: SmallStr = SmallStr{},
    pub diff_type: TinyStr = TinyStr{},
    pub message: LongStr = LongStr{},
}

/// Checks whether a newer version of npm is available and formats the standard update notice.
pub fn checkUpdateNotifier(current_ver: []const u8, latest_ver: []const u8): UpdateNotice {
    let notice = UpdateNotice{};
    notice.current_version.set(current_ver);
    notice.latest_version.set(latest_ver);
    const cur = parseSemVer(current_ver) orelse return notice;
    const lat = parseSemVer(latest_ver) orelse return notice;
    if (compareSemVer(lat, cur) <= 0) return notice;

    notice.has_update = true;
    if (d := diffSemVer(cur, lat)) {
        notice.diff_type.set(d);
    }
    notice.message.set("New ");
    notice.message.append(notice.diff_type.slice());
    notice.message.append(" version of npm available! ");
    notice.message.append(current_ver);
    notice.message.append(" -> ");
    notice.message.append(latest_ver);
    notice.message.append("\nRun `npm install -g npm@");
    notice.message.append(latest_ver);
    notice.message.append("` to update!");
    return notice;
}

// ============================================================================
// Timers Tracker (lib/utils/timers.js)
// ============================================================================

pub const MAX_TIMERS: usize = 32;

pub struct TimerEntry {
    pub name: SmallStr = SmallStr{},
    pub start_ms: u64 = 0,
    pub end_ms: u64 = 0,
    pub finished: bool = false,

    pub fn elapsedMs(): u64 {
        if (!_.finished or _.end_ms < _.start_ms) return 0;
        return _.end_ms - _.start_ms;
    }
}

pub struct TimerTracker {
    pub entries: [MAX_TIMERS]TimerEntry = std.mem.zeroes([MAX_TIMERS]TimerEntry),
    pub count: usize = 0,

    pub fn start(*_, name: []const u8, now_ms: u64): bool {
        if (_.count >= MAX_TIMERS) return false;
        let t = TimerEntry{};
        t.name.set(name);
        t.start_ms = now_ms;
        _.entries[_.count] = t;
        _.count += 1;
        return true;
    }

    pub fn finish(*_, name: []const u8, now_ms: u64): u64 {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].name.eql(name) and !_.entries[i].finished) {
                _.entries[i].end_ms = now_ms;
                _.entries[i].finished = true;
                return _.entries[i].elapsedMs();
            }
            i += 1;
        }
        return 0;
    }

    pub fn totalElapsedMs(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.count) {
            sum += _.entries[i].elapsedMs();
            i += 1;
        }
        return sum;
    }
}

// ============================================================================
// JSON Escaping, Key-Value Formatting, and Path Helpers
// ============================================================================

pub fn jsonEscapeAppend(s: []const u8, out: *HugeStr) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.append("\\\""),
            '\\' => out.append("\\\\"),
            '\n' => out.append("\\n"),
            '\r' => out.append("\\r"),
            '\t' => out.append("\\t"),
            else => out.appendByte(c),
        }
        i += 1;
    }
}

pub fn joinPosixPath(a: []const u8, b: []const u8, out: *PathStr) {
    out.clear();
    if (a.len == 0) {
        out.set(b);
        return;
    }
    if (b.len == 0) {
        out.set(a);
        return;
    }
    if (b[0] == '/') {
        out.set(b);
        return;
    }
    out.set(a);
    if (!std.mem.endsWith(u8, out.slice(), "/")) out.appendByte('/');
    let b_clean = b;
    while (std.mem.startsWith(u8, b_clean, "./")) {
        b_clean = b_clean[2..];
    }
    out.append(b_clean);
}

pub fn isWindowsPath(p: []const u8): bool {
    if (p.len >= 3 and ((p[0] >= 'A' and p[0] <= 'Z') or (p[0] >= 'a' and p[0] <= 'z')) and p[1] == ':' and (p[2] == '\\' or p[2] == '/')) {
        return true;
    }
    return std.mem.indexOfScalar(u8, p, '\\') != null;
}

/// Formats a single tree branch prefix (`├── ` or `└── `) for `npm ls` / `npm fund`.
pub fn formatTreePrefix(depth: u32, is_last: bool, out: *SmallStr) {
    out.clear();
    let d: u32 = 1;
    while (d < depth) {
        out.append("│   ");
        d += 1;
    }
    if (depth > 0) {
        out.append(if (is_last) "└── " else "├── ");
    }
}

/// Formats a `key = value` line for `npm config list` / `npm profile get`.
pub fn formatKeyValueLine(key: []const u8, val: []const u8, width: usize, out: *LongStr) {
    out.clear();
    out.append(key);
    let pad = if (width > key.len) width - key.len else 1;
    while (pad > 0) {
        out.appendByte(' ');
        pad -= 1;
    }
    out.append(val);
}

/// Resolves the platform-specific command to open a URL (`open`, `xdg-open`, `start`).
pub fn openUrlCommandForOs(os_name: []const u8): []const u8 {
    if (eqlIgnoreCase(os_name, "darwin") or eqlIgnoreCase(os_name, "macos")) return "open";
    if (eqlIgnoreCase(os_name, "win32") or eqlIgnoreCase(os_name, "windows")) return "start";
    return "xdg-open";
}

// cap_cp/src/semver.cp
// Strict-RAII Semver 2.0 parser, comparator & range matcher (^, ~, >=, <=, >, <, *, latest).

import std from "std";

pub struct Semver {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,
    pub is_prerelease: bool,
}

/// Parses `MAJOR.MINOR.PATCH[-pre][+build]` (optional leading `v`). Returns null if invalid.
pub fn parseSemver(raw: []const u8): Semver? {
    let s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (s[0] == 'v' || s[0] == 'V') s = s[1..];

    let is_pre = false;
    // Strip +build metadata
    if (plus_idx := std.mem.indexOfScalar(u8, s, '+')) {
        s = s[0..plus_idx];
    }
    // Strip -prerelease suffix
    if (dash_idx := std.mem.indexOfScalar(u8, s, '-')) {
        is_pre = true;
        s = s[0..dash_idx];
    }

    const dot1 = std.mem.indexOfScalar(u8, s, '.') ?? return null;
    const rest1 = s[dot1 + 1 ..];
    const dot2 = std.mem.indexOfScalar(u8, rest1, '.') ?? return null;

    const major = std.fmt.parseInt(u32, s[0..dot1], 10) catch return null;
    const minor = std.fmt.parseInt(u32, rest1[0..dot2], 10) catch return null;
    const patch = std.fmt.parseInt(u32, rest1[dot2 + 1 ..], 10) catch return null;

    return Semver{
        major: major,
        minor: minor,
        patch: patch,
        is_prerelease: is_pre,
    };
}

/// Returns -1 if a < b, 0 if a == b, +1 if a > b.
pub fn compareSemver(a: Semver, b: Semver): i8 {
    if (a.major != b.major) return if (a.major < b.major) -1 else 1;
    if (a.minor != b.minor) return if (a.minor < b.minor) -1 else 1;
    if (a.patch != b.patch) return if (a.patch < b.patch) -1 else 1;
    if (a.is_prerelease != b.is_prerelease) return if (a.is_prerelease) -1 else 1;
    return 0;
}

/// Evaluates whether `ver` satisfies a Semver range expression (`*`, `latest`, `^1.2.3`, `~1.2.3`, `>=1.0.0`, etc.).
pub fn satisfiesRange(ver: Semver, range_raw: []const u8): bool {
    const r = std.mem.trim(u8, range_raw, " \t\r\n");
    if (r.len == 0 || std.mem.eql(u8, r, "*") || std.mem.eql(u8, r, "latest")) return true;

    if (std.mem.startsWith(u8, r, ">=")) {
        const base = parseSemver(r[2..]) ?? return false;
        return compareSemver(ver, base) >= 0;
    }
    if (std.mem.startsWith(u8, r, "<=")) {
        const base = parseSemver(r[2..]) ?? return false;
        return compareSemver(ver, base) <= 0;
    }
    if (std.mem.startsWith(u8, r, ">")) {
        const base = parseSemver(r[1..]) ?? return false;
        return compareSemver(ver, base) > 0;
    }
    if (std.mem.startsWith(u8, r, "<")) {
        const base = parseSemver(r[1..]) ?? return false;
        return compareSemver(ver, base) < 0;
    }
    if (std.mem.startsWith(u8, r, "^")) {
        const base = parseSemver(r[1..]) ?? return false;
        if (compareSemver(ver, base) < 0) return false;
        if (base.major > 0) return ver.major == base.major;
        if (base.minor > 0) return ver.major == 0 && ver.minor == base.minor;
        return ver.major == 0 && ver.minor == 0 && ver.patch == base.patch;
    }
    if (std.mem.startsWith(u8, r, "~")) {
        const base = parseSemver(r[1..]) ?? return false;
        if (compareSemver(ver, base) < 0) return false;
        return ver.major == base.major && ver.minor == base.minor;
    }
    if (std.mem.startsWith(u8, r, "=")) {
        const base = parseSemver(r[1..]) ?? return false;
        return compareSemver(ver, base) == 0;
    }

    const exact = parseSemver(r) ?? return false;
    return compareSemver(ver, exact) == 0;
}

/// Selects the highest Semver index from `candidates` matching `range_raw` (returns null if none match).
pub fn selectBestVersionIdx(candidates: []const []const u8, range_raw: []const u8): usize? {
    let best_idx: usize? = null;
    let best_ver = Semver{ major: 0, minor: 0, patch: 0, is_prerelease: true };

    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        const v_opt = parseSemver(candidates[i]);
        if (v_opt == null) continue;
        const v = v_opt.?;
        if (!satisfiesRange(v, range_raw)) continue;
        if (best_idx == null || compareSemver(v, best_ver) > 0) {
            best_idx = i;
            best_ver = v;
        }
    }
    return best_idx;
}

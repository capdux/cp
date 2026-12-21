// Source: npm/napi-build-utils@2.0.0 (https://github.com/inspiredware/napi-build-utils, MIT) | Upstream LOC: 214 -> CP LOC: 194 (90.7%)
// N-API native addon build utilities: runtime check, version negotiation, and prebuild diagnostics.

const std = @import("std");

/// Prebuild target entry (`{ runtime: "napi", target: "8" }`).
pub struct PrebuildTarget {
    pub runtime: []const u8;
    pub target: []const u8;
}

/// Diagnostic log collector capturing warnings and errors emitted by N-API checks.
pub struct LogCollector {
    pub warnings: std.ArrayList([]u8);
    pub errors: std.ArrayList([]u8);

    pub static fn init(): LogCollector {
        return LogCollector{
            warnings: std.ArrayList([]u8).empty,
            errors: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (w of _.warnings.items) unsafe { allocator.free(w); }
        _.warnings.deinit(allocator);
        for (e of _.errors.items) unsafe { allocator.free(e); }
        _.errors.deinit(allocator);
    }

    pub fn warn(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        try _.warnings.append(allocator, try unsafe { allocator.dupe(u8, msg) });
    }

    pub fn logError(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        try _.errors.append(allocator, try unsafe { allocator.dupe(u8, msg) });
    }
}

/// Package & Node runtime environment for N-API version resolution.
pub struct NapiEnv {
    pub node_version: []const u8;
    pub process_napi_version: u32? = null;
    pub package_napi_versions: []const u32;

    /// Parse Node major/minor from `vX.Y.Z` string.
    pub fn parseNodeMajorMinor(): struct { major: u32, minor: u32 } {
        let s = _.node_version;
        if (s.len > 0 && (s[0] == 'v' || s[0] == 'V')) s = s[1..];
        if (dash := std.mem.indexOfScalar(u8, s, '-')) s = s[0..dash];
        let it = std.mem.splitScalar(u8, s, '.');
        const maj_s = it.next() orelse "0";
        const min_s = it.next() orelse "0";
        const maj = std.fmt.parseInt(u32, maj_s, 10) catch 0;
        const min = std.fmt.parseInt(u32, min_s, 10) catch 0;
        return .{ .major = maj, .minor = min };
    }

    /// Return the highest N-API version supported by the Node instance, or `null` if unsupported.
    pub fn getNapiVersion(): u32? {
        if (v := _.process_napi_version) return v;
        const mm = _.parseNodeMajorMinor();
        if (mm.major == 9 && mm.minor >= 3) return 2;
        if (mm.major == 8) return 1;
        return null;
    }

    /// Return true if `napi_version` is listed in `package.json`'s `binary.napi_versions`.
    pub fn packageSupportsVersion(napi_version: u32): bool {
        for (v of _.package_napi_versions) {
            if (v == napi_version) return true;
        }
        return false;
    }

    /// Return true if `napi_version` is supported by both the current Node instance and the package.
    pub fn isSupportedVersion(napi_version: u32): bool {
        const node_napi = _.getNapiVersion() orelse return false;
        return napi_version <= node_napi && _.packageSupportsVersion(napi_version);
    }

    /// Collect deduplicated N-API build version integers from the package config.
    pub fn getNapiBuildVersions(allocator: std.mem.Allocator): !std.ArrayList(u32) {
        let out = std.ArrayList(u32).empty;
        errdefer out.deinit(allocator);
        for (v of _.package_napi_versions) {
            let dup = false;
            for (existing of out.items) {
                if (existing == v) {
                    dup = true;
                    break;
                }
            }
            if (!dup) try out.append(allocator, v);
        }
        return out;
    }

    /// Return the greatest N-API version supported by both package and current Node instance.
    pub fn getBestNapiBuildVersion(): u32? {
        const node_napi = _.getNapiVersion() orelse return null;
        let best: u32 = 0;
        for (v of _.package_napi_versions) {
            if (v > best && v <= node_napi) best = v;
        }
        return if (best == 0) null else best;
    }

    /// Log a warning if `napi_version` is unsupported by Node or the package.
    pub fn logUnsupportedVersion(allocator: std.mem.Allocator, napi_version: u32, log: *LogCollector): !void {
        if (_.isSupportedVersion(napi_version)) return;
        let buf: [128]u8 = undefined;
        const msg = if (_.packageSupportsVersion(napi_version))
            try std.fmt.bufPrint(&buf, "This Node instance does not support N-API version {d}", .{napi_version})
        else
            try std.fmt.bufPrint(&buf, "This package does not support N-API version {d}", .{napi_version});
        try log.warn(allocator, msg);
    }

    /// Log warnings for any targets missing from `prebuilds`, or error if package lacks `napi_versions`.
    pub fn logMissingNapiVersions(
        allocator: std.mem.Allocator,
        targets: []const []const u8,
        prebuilds: []const PrebuildTarget,
        log: *LogCollector,
    ): !void {
        if (_.package_napi_versions.len == 0) {
            try log.logError(
                allocator,
                "Builds with runtime 'napi' require a binary.napi_versions property on the package.json file",
            );
            return;
        }
        for (t of targets) {
            if (!prebuildExists(prebuilds, t)) {
                const ver = std.fmt.parseInt(u32, t, 10) catch 0;
                let buf: [128]u8 = undefined;
                const msg = if (_.packageSupportsVersion(ver))
                    try std.fmt.bufPrint(&buf, "This Node instance does not support N-API version {s}", .{t})
                else
                    try std.fmt.bufPrint(&buf, "This package does not support N-API version {s}", .{t});
                try log.warn(allocator, msg);
            }
        }
    }
}

/// Return true if `runtime` equals `"napi"`.
pub fn isNapiRuntime(runtime: []const u8): bool {
    return std.mem.eql(u8, runtime, "napi");
}

/// Return true if any entry in `prebuilds` matches `napi_version`.
pub fn prebuildExists(prebuilds: []const PrebuildTarget, napi_version: []const u8): bool {
    for (p of prebuilds) {
        if (std.mem.eql(u8, p.target, napi_version)) return true;
    }
    return false;
}

/// Filter `prebuilds` to those whose N-API target is supported by both `env` and the package.
pub fn filterSupportedPrebuilds(
    allocator: std.mem.Allocator,
    env: NapiEnv,
    prebuilds: []const PrebuildTarget,
): !std.ArrayList(PrebuildTarget) {
    let out = std.ArrayList(PrebuildTarget).empty;
    errdefer out.deinit(allocator);
    for (p of prebuilds) {
        if (!isNapiRuntime(p.runtime)) continue;
        const ver = std.fmt.parseInt(u32, p.target, 10) catch continue;
        if (env.isSupportedVersion(ver)) {
            try out.append(allocator, p);
        }
    }
    return out;
}

/// Format all deduplicated package N-API build versions as decimal strings.
pub fn getNapiBuildVersionStrings(allocator: std.mem.Allocator, env: NapiEnv): !std.ArrayList([]u8) {
    let vers = try env.getNapiBuildVersions(allocator);
    defer vers.deinit(allocator);
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    for (v of vers.items) {
        let buf: [16]u8 = undefined;
        const txt = try std.fmt.bufPrint(&buf, "{d}", .{v});
        try out.append(allocator, try unsafe { allocator.dupe(u8, txt) });
    }
    return out;
}

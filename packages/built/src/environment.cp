// built/src/environment.cp — EnvironmentMap, override tracking, and build metadata emission
const std = @import("std");
import { CIPlatform, EnvPair, detectCiFromPairs } from "./ci.cp";
import {
    BuiltError,
    BUILT_OVERRIDE_PREFIX,
    fmtOptionStr,
    fmtStrArray,
    writeVariable,
    writeStrVariable,
    parseEnvBool,
    parseEnvU8,
    parseEnvOptionStr,
    parseEnvStrList,
    sortStrings,
} from "./util.cp";

pub enum EnvironmentValueState {
    Unused,
    Queried,
    Used,

    pub fn upgradeToQueried(*_) {
        if (_.* == EnvironmentValueState.Unused) {
            _.* = EnvironmentValueState.Queried;
        }
    }

    pub fn upgradeToUsed(*_) {
        _.* = EnvironmentValueState.Used;
    }

    pub fn isUnused(): bool { return _ == EnvironmentValueState.Unused; }
    pub fn isUsed(): bool { return _ == EnvironmentValueState.Used; }
}

pub struct EnvironmentEntry {
    key: []u8,
    val: []u8,
    state: EnvironmentValueState,
}

/// Environment variable container with `BUILT_OVERRIDE_<PKG>_<VAR>` tracking.
pub struct EnvironmentMap {
    entries: std.ArrayListUnmanaged(EnvironmentEntry),
    override_prefix: []u8,

    pub static fn init(alloc: std.mem.Allocator, pkg_name: []const u8): !EnvironmentMap {
        let sanitized = try unsafe { alloc.dupe(u8, pkg_name) };
        defer { unsafe { alloc.free(sanitized); } }
        let si: usize = 0;
        while (si < sanitized.len) {
            if (sanitized[si] == '-') sanitized[si] = '_';
            si += 1;
        }
        const prefix = try std.fmt.allocPrint(alloc, "{s}{s}_", .{ BUILT_OVERRIDE_PREFIX, sanitized });
        return EnvironmentMap {
            entries: std.ArrayListUnmanaged(EnvironmentEntry).empty,
            override_prefix: prefix,
        };
    }

    pub static fn fromPairs(alloc: std.mem.Allocator, pairs: []const EnvPair): !EnvironmentMap {
        let pkg_name: []const u8 = "unknown";
        for (p of pairs) {
            if (std.mem.eql(u8, p.key, "CARGO_PKG_NAME")) {
                pkg_name = p.val;
                break;
            }
        }
        let map = try EnvironmentMap.init(alloc, pkg_name);
        errdefer map.deinit(alloc);
        for (p of pairs) {
            try map.set(alloc, p.key, p.val);
        }
        return map;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.val); }
        }
        _.entries.deinit(alloc);
        if (_.override_prefix.len > 0) {
            unsafe { alloc.free(_.override_prefix); }
            _.override_prefix = "";
        }
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                const new_val = try unsafe { alloc.dupe(u8, val) };
                unsafe { alloc.free(e.val); }
                e.val = new_val;
                return;
            }
        }
        const k = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, val) };
        errdefer { unsafe { alloc.free(v); } }
        try _.entries.append(alloc, EnvironmentEntry {
            key: k,
            val: v,
            state: EnvironmentValueState.Unused,
        });
    }

    pub fn get(*_, key: []const u8): ([]const u8)? {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                e.state.upgradeToQueried();
                return e.val;
            }
        }
        return null;
    }

    pub fn overrideKey(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ _.override_prefix, key });
    }

    pub fn getOverrideStr(*_, alloc: std.mem.Allocator, key: []const u8): !([]const u8)? {
        const ov_key = try _.overrideKey(alloc, key);
        defer { unsafe { alloc.free(ov_key); } }
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, ov_key)) {
                e.state.upgradeToUsed();
                return e.val;
            }
        }
        return null;
    }

    pub fn getOverrideBool(*_, alloc: std.mem.Allocator, key: []const u8): !bool? {
        const raw = (try _.getOverrideStr(alloc, key)) orelse return null;
        return try parseEnvBool(raw);
    }

    pub fn getOverrideU8(*_, alloc: std.mem.Allocator, key: []const u8): !u8? {
        const raw = (try _.getOverrideStr(alloc, key)) orelse return null;
        return try parseEnvU8(raw);
    }

    pub fn getOverrideOptionStr(*_, alloc: std.mem.Allocator, key: []const u8): !(([]const u8)?)? {
        const raw = (try _.getOverrideStr(alloc, key)) orelse return null;
        return parseEnvOptionStr(raw);
    }

    /// Return all override variable names (without prefix) that were actually used.
    pub fn usedOverrideVars(alloc: std.mem.Allocator): ![][]const u8 {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            if (e.state.isUsed() && std.mem.startsWith(u8, e.key, _.override_prefix)) {
                try out.append(alloc, e.key[_.override_prefix.len..]);
            }
        }
        const slice = try out.toOwnedSlice(alloc);
        sortStrings(slice);
        return slice;
    }

    /// Return all full override variable names that looked like overrides but were never used.
    pub fn unusedOverrideVars(alloc: std.mem.Allocator): ![][]const u8 {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            if (e.state.isUnused() && std.mem.startsWith(u8, e.key, _.override_prefix)) {
                try out.append(alloc, e.key);
            }
        }
        const slice = try out.toOwnedSlice(alloc);
        sortStrings(slice);
        return slice;
    }

    /// Detect CI platform using this map's entries.
    pub fn detectCiPlatform(alloc: std.mem.Allocator): !CIPlatform? {
        let pairs = try unsafe { alloc.alloc(EnvPair, _.entries.items.len) };
        defer { unsafe { alloc.free(pairs); } }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            pairs[i] = EnvPair { key: _.entries.items[i].key, val: _.entries.items[i].val };
            i += 1;
        }
        return detectCiFromPairs(pairs);
    }

    /// Emit `CI_PLATFORM`.
    pub fn writeCi(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let ci_str: ([]const u8)? = null;
        if (ov := try _.getOverrideOptionStr(alloc, "CI_PLATFORM")) {
            ci_str = ov;
        } else if (plat := try _.detectCiPlatform(alloc)) {
            ci_str = plat.displayName();
        }
        const formatted = try fmtOptionStr(alloc, ci_str);
        defer { unsafe { alloc.free(formatted); } }
        try writeVariable(
            alloc,
            out,
            "CI_PLATFORM",
            "Option<&str>",
            formatted,
            "The Continuous Integration platform detected during compilation.",
        );
    }

    fn emitEnvStr(
        *_,
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        var_name: []const u8,
        env_key: []const u8,
        doc: []const u8,
        default_val: []const u8,
    ): !void {
        let val: []const u8 = default_val;
        if (ov := try _.getOverrideStr(alloc, var_name)) {
            val = ov;
        } else if (ev := _.get(env_key)) {
            val = ev;
        }
        try writeStrVariable(alloc, out, var_name, val, doc);
    }

    /// Emit standard Cargo/Cap package and target environment variables.
    pub fn writeEnv(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.emitEnvStr(alloc, out, "PKG_VERSION", "CARGO_PKG_VERSION", "The full version.", "0.0.0");
        try _.emitEnvStr(alloc, out, "PKG_VERSION_MAJOR", "CARGO_PKG_VERSION_MAJOR", "The major version.", "0");
        try _.emitEnvStr(alloc, out, "PKG_VERSION_MINOR", "CARGO_PKG_VERSION_MINOR", "The minor version.", "0");
        try _.emitEnvStr(alloc, out, "PKG_VERSION_PATCH", "CARGO_PKG_VERSION_PATCH", "The patch version.", "0");
        try _.emitEnvStr(alloc, out, "PKG_VERSION_PRE", "CARGO_PKG_VERSION_PRE", "The pre-release version.", "");
        try _.emitEnvStr(alloc, out, "PKG_AUTHORS", "CARGO_PKG_AUTHORS", "A colon-separated list of authors.", "");
        try _.emitEnvStr(alloc, out, "PKG_NAME", "CARGO_PKG_NAME", "The name of the package.", "");
        try _.emitEnvStr(alloc, out, "PKG_DESCRIPTION", "CARGO_PKG_DESCRIPTION", "The description.", "");
        try _.emitEnvStr(alloc, out, "PKG_HOMEPAGE", "CARGO_PKG_HOMEPAGE", "The homepage.", "");
        try _.emitEnvStr(alloc, out, "PKG_LICENSE", "CARGO_PKG_LICENSE", "The license.", "");
        try _.emitEnvStr(alloc, out, "PKG_REPOSITORY", "CARGO_PKG_REPOSITORY", "The source repository as advertised in Cargo.toml.", "");
        try _.emitEnvStr(alloc, out, "TARGET", "TARGET", "The target triple that was being compiled for.", "unknown");
        try _.emitEnvStr(alloc, out, "HOST", "HOST", "The host triple of the rust compiler.", "unknown");
        try _.emitEnvStr(alloc, out, "PROFILE", "PROFILE", "`release` for release builds, `debug` for other builds.", "debug");
        try _.emitEnvStr(alloc, out, "OPT_LEVEL", "OPT_LEVEL", "Value of OPT_LEVEL for the profile used during compilation.", "0");

        let num_jobs: u8 = 1;
        if (ov_jobs := try _.getOverrideU8(alloc, "NUM_JOBS")) {
            num_jobs = ov_jobs;
        } else if (env_jobs := _.get("NUM_JOBS")) {
            num_jobs = std.fmt.parseInt(u8, env_jobs, 10) catch 1;
        }
        const jobs_str = try std.fmt.allocPrint(alloc, "{d}", .{num_jobs});
        defer { unsafe { alloc.free(jobs_str); } }
        try writeVariable(alloc, out, "NUM_JOBS", "u32", jobs_str, "The parallelism that was specified during compilation.");

        let is_debug = true;
        if (ov_dbg := try _.getOverrideBool(alloc, "DEBUG")) {
            is_debug = ov_dbg;
        } else if (env_dbg := _.get("DEBUG")) {
            is_debug = std.mem.eql(u8, env_dbg, "true") || std.mem.eql(u8, env_dbg, "1");
        }
        try writeVariable(
            alloc,
            out,
            "DEBUG",
            "bool",
            if (is_debug) "true" else "false",
            "Value of DEBUG for the profile used during compilation.",
        );
    }

    /// Emit `FEATURES`, `FEATURES_STR`, `FEATURES_LOWERCASE`, `FEATURES_LOWERCASE_STR`.
    pub fn writeFeatures(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        let feats = std.ArrayListUnmanaged([]const u8).empty;
        defer feats.deinit(alloc);

        if (ov := try _.getOverrideStr(alloc, "FEATURES")) {
            const parsed = try parseEnvStrList(alloc, ov);
            defer { unsafe { alloc.free(parsed); } }
            for (item of parsed) {
                if (item.len > 0) try feats.append(alloc, item);
            }
        } else {
            const prefix = "CARGO_FEATURE_";
            for (*e of _.entries.items) {
                if (std.mem.startsWith(u8, e.key, prefix)) {
                    e.state.upgradeToQueried();
                    try feats.append(alloc, e.key[prefix.len..]);
                }
            }
        }
        sortStrings(feats.items);

        const arr_type = try std.fmt.allocPrint(alloc, "[&str; {d}]", .{feats.items.len});
        defer { unsafe { alloc.free(arr_type); } }
        const arr_val = try fmtStrArray(alloc, feats.items);
        defer { unsafe { alloc.free(arr_val); } }
        try writeVariable(alloc, out, "FEATURES", arr_type, arr_val, "The features that were enabled during compilation.");

        const joined = try std.mem.join(alloc, ", ", feats.items);
        defer { unsafe { alloc.free(joined); } }
        try writeStrVariable(alloc, out, "FEATURES_STR", joined, "The features as a comma-separated string.");

        let lower_owned = std.ArrayListUnmanaged([]u8).empty;
        defer {
            for (s of lower_owned.items) unsafe { alloc.free(s); }
            lower_owned.deinit(alloc);
        }
        let lower_slices = try unsafe { alloc.alloc([]const u8, feats.items.len) };
        defer { unsafe { alloc.free(lower_slices); } }
        let i: usize = 0;
        while (i < feats.items.len) {
            let low = try unsafe { alloc.dupe(u8, feats.items[i]) };
            let li: usize = 0;
            while (li < low.len) {
                low[li] = std.ascii.toLower(low[li]);
                li += 1;
            }
            try lower_owned.append(alloc, low);
            lower_slices[i] = low;
            i += 1;
        }
        const low_arr = try fmtStrArray(alloc, lower_slices);
        defer { unsafe { alloc.free(low_arr); } }
        try writeVariable(alloc, out, "FEATURES_LOWERCASE", arr_type, low_arr, "The features that were enabled during compilation, in lowercase.");
        const low_joined = try std.mem.join(alloc, ", ", lower_slices);
        defer { unsafe { alloc.free(low_joined); } }
        try writeStrVariable(alloc, out, "FEATURES_LOWERCASE_STR", low_joined, "The features as a comma-separated lowercase string.");
    }

    /// Emit `RUSTC`, `RUSTDOC`, `RUSTC_VERSION`, `RUSTDOC_VERSION`.
    pub fn writeCompilerVersion(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.emitEnvStr(alloc, out, "RUSTC", "RUSTC", "The compiler that cargo resolved to use.", "rustc");
        try _.emitEnvStr(alloc, out, "RUSTDOC", "RUSTDOC", "The documentation generator that cargo resolved to use.", "rustdoc");
        try _.emitEnvStr(alloc, out, "RUSTC_VERSION", "RUSTC_VERSION", "The output of `rustc -V`.", "rustc 1.0.0");
        try _.emitEnvStr(alloc, out, "RUSTDOC_VERSION", "RUSTDOC_VERSION", "The output of `rustdoc -V`.", "rustdoc 1.0.0");
    }

    /// Emit `CFG_TARGET_ARCH`, `CFG_ENDIAN`, `CFG_ENV`, `CFG_FAMILY`, `CFG_OS`, `CFG_POINTER_WIDTH`.
    pub fn writeCfg(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.emitEnvStr(alloc, out, "CFG_TARGET_ARCH", "CARGO_CFG_TARGET_ARCH", "The target architecture, given by `CARGO_CFG_TARGET_ARCH`.", "x86_64");
        try _.emitEnvStr(alloc, out, "CFG_ENDIAN", "CARGO_CFG_TARGET_ENDIAN", "The endianness, given by `CARGO_CFG_TARGET_ENDIAN`.", "little");
        try _.emitEnvStr(alloc, out, "CFG_ENV", "CARGO_CFG_TARGET_ENV", "The toolchain-environment, given by `CARGO_CFG_TARGET_ENV`.", "gnu");
        try _.emitEnvStr(alloc, out, "CFG_FAMILY", "CARGO_CFG_TARGET_FAMILY", "The OS-family, given by `CARGO_CFG_TARGET_FAMILY`.", "unix");
        try _.emitEnvStr(alloc, out, "CFG_OS", "CARGO_CFG_TARGET_OS", "The operating system, given by `CARGO_CFG_TARGET_OS`.", "linux");
        try _.emitEnvStr(alloc, out, "CFG_POINTER_WIDTH", "CARGO_CFG_TARGET_POINTER_WIDTH", "The pointer width, given by `CARGO_CFG_TARGET_POINTER_WIDTH`.", "64");
    }
}

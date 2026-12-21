// Constraint strategies: accept-host, accept-version (SemVerStore), http-method, and custom
// Port of find-my-way lib/strategies/{accept-host,accept-version,http-method}.js
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const HTTP_METHOD_STRATEGY_NAME: []const u8 = "__fmw_internal_strategy_merged_tree_http_method__";
pub const REGEX_CACHE_MAX_SIZE: usize = 1000;
pub const REGEX_CACHE_EVICTION_SIZE: usize = 500;

pub const StrategyError = error {
    InvalidHost,
    InvalidVersion,
    InvalidMajorVersion,
    InvalidConstraintValue,
    DuplicateStrategy,
    UnknownStrategy,
};

pub const StrategyKind = enum(u8) {
    Host = 0,
    Version = 1,
    HttpMethod = 2,
    Custom = 3,
};

/// Simple wildcard/pattern host matcher supporting `*` (any chars) and `?` (single char)
/// as well as regex-style prefix/suffix anchors `^` and `$`.
pub fn matchHostPattern(pattern: []const u8, host: []const u8): bool {
    let pat = pattern;
    if (pat.len > 0 && pat[0] == '^') pat = pat[1..];
    if (pat.len > 0 && pat[pat.len - 1] == '$') pat = pat[0 .. pat.len - 1];
    return wildcardMatch(pat, host);
}

fn wildcardMatch(pat: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pat.len && (pat[pi] == '?' || std.ascii.toLower(pat[pi]) == std.ascii.toLower(text[ti]))) {
            pi += 1;
            ti += 1;
        } else if (pi < pat.len && pat[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pat.len && pat[pi] == '*') pi += 1;
    return pi == pat.len;
}

pub struct PatternHostEntry {
    pub pattern: []u8,
    pub mask: u32,
}

/// Host constraint store supporting exact host lookup, wildcard/pattern host matching,
/// and bounded cache eviction matching `lib/strategies/accept-host.js`.
pub struct HostStorage {
    pub alloc: std.mem.Allocator,
    pub exact_hosts: std.StringHashMap(u32),
    pub pattern_hosts: std.ArrayList(PatternHostEntry),
    pub pattern_cache: std.StringHashMap(u32),

    pub static fn init(alloc: std.mem.Allocator): HostStorage {
        return HostStorage {
            alloc: alloc,
            exact_hosts: std.StringHashMap(u32).init(alloc),
            pattern_hosts: std.ArrayList(PatternHostEntry).empty,
            pattern_cache: std.StringHashMap(u32).init(alloc),
        };
    }

    pub fn deinit(*_) {
        let it1 = _.exact_hosts.keyIterator();
        while (k := it1.next()) unsafe { _.alloc.free(k.*); }
        _.exact_hosts.deinit();

        for (p of _.pattern_hosts.items) unsafe { _.alloc.free(p.pattern); }
        _.pattern_hosts.deinit(_.alloc);

        let it2 = _.pattern_cache.keyIterator();
        while (k := it2.next()) unsafe { _.alloc.free(k.*); }
        _.pattern_cache.deinit();
    }

    fn clearPatternCache(*_) {
        let it = _.pattern_cache.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.pattern_cache.clearRetainingCapacity();
    }

    fn cacheResult(*_, host: []const u8, mask: u32) {
        if (_.pattern_cache.count() >= REGEX_CACHE_MAX_SIZE) {
            let removed: usize = 0;
            let keys_to_rm = ManagedVec<[]const u8>.init(_.alloc);
            let it = _.pattern_cache.keyIterator();
            while (k := it.next()) {
                if (removed >= REGEX_CACHE_EVICTION_SIZE) break;
                keys_to_rm.push(k.*) catch break;
                removed += 1;
            }
            for (k of keys_to_rm.items) {
                if (kv := _.pattern_cache.fetchRemove(k)) unsafe { _.alloc.free(kv.key); }
            }
        }
        const dup = unsafe { _.alloc.dupe(u8, host) } catch return;
        _.pattern_cache.put(dup, mask) catch {
            unsafe { _.alloc.free(dup); }
        };
    }

    pub fn set(*_, host: []const u8, mask: u32): !void {
        const is_pattern = std.mem.indexOfAny(u8, host, "*?^$") != null;
        if (is_pattern) {
            for (i of 0.._.pattern_hosts.items.len) {
                if (std.mem.eql(u8, _.pattern_hosts.items[i].pattern, host)) {
                    _.pattern_hosts.items[i].mask = mask;
                    _.clearPatternCache();
                    return;
                }
            }
            const dup = try unsafe { _.alloc.dupe(u8, host) };
            errdefer { unsafe { _.alloc.free(dup); } }
            try _.pattern_hosts.append(_.alloc, PatternHostEntry { pattern: dup, mask: mask });
            _.clearPatternCache();
            return;
        }
        if (entry := _.exact_hosts.getEntry(host)) {
            entry.value_ptr.* = mask;
            return;
        }
        const dup = try unsafe { _.alloc.dupe(u8, host) };
        errdefer { unsafe { _.alloc.free(dup); } }
        try _.exact_hosts.put(dup, mask);
    }

    pub fn get(*_, host: []const u8): u32 {
        if (exact := _.exact_hosts.get(host)) return exact;
        if (_.pattern_hosts.items.len == 0) return 0;
        if (cached := _.pattern_cache.get(host)) return cached;
        let combined: u32 = 0;
        for (p of _.pattern_hosts.items) {
            if (matchHostPattern(p.pattern, host)) {
                combined |= p.mask;
            }
        }
        _.cacheResult(host, combined);
        return combined;
    }

    pub fn getExact(host: []const u8): u32 {
        if (exact := _.exact_hosts.get(host)) return exact;
        for (p of _.pattern_hosts.items) {
            if (std.mem.eql(u8, p.pattern, host)) return p.mask;
        }
        return 0;
    }
}

/// SemVer version constraint store matching `lib/strategies/accept-version.js`.
/// Supports exact (`1.2.3`), minor-wildcard (`1.2.x`), major-wildcard (`1.x`, `1.x.x`),
/// and full-wildcard (`x`, `*`, `x.x`, `x.x.x`) lookups.
pub struct SemVerStore {
    pub alloc: std.mem.Allocator,
    pub store: std.StringHashMap(u32),
    pub max_major: u32 = 0,
    pub has_any: bool = false,
    pub max_minors: std.AutoHashMap(u32, u32),
    pub max_patches: std.StringHashMap(u32),

    pub static fn init(alloc: std.mem.Allocator): SemVerStore {
        return SemVerStore {
            alloc: alloc,
            store: std.StringHashMap(u32).init(alloc),
            max_minors: std.AutoHashMap(u32, u32).init(alloc),
            max_patches: std.StringHashMap(u32).init(alloc),
        };
    }

    pub fn deinit(*_) {
        let it1 = _.store.keyIterator();
        while (k := it1.next()) unsafe { _.alloc.free(k.*); }
        _.store.deinit();
        _.max_minors.deinit();
        let it2 = _.max_patches.keyIterator();
        while (k := it2.next()) unsafe { _.alloc.free(k.*); }
        _.max_patches.deinit();
    }

    fn putOwned(*_, key: []const u8, mask: u32): !void {
        if (entry := _.store.getEntry(key)) {
            entry.value_ptr.* = mask;
            return;
        }
        const dup = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(dup); } }
        try _.store.put(dup, mask);
    }

    pub fn set(*_, version: []const u8, mask: u32): !void {
        if (version.len == 0) return StrategyError.InvalidVersion;
        let it = std.mem.splitScalar(u8, version, '.');
        const major_s = it.next() ?? return StrategyError.InvalidMajorVersion;
        const major = std.fmt.parseInt(u32, major_s, 10) catch return StrategyError.InvalidMajorVersion;
        const minor_s = it.next() ?? "0";
        const minor = std.fmt.parseInt(u32, minor_s, 10) catch 0;
        const patch_s = it.next() ?? "0";
        const patch = std.fmt.parseInt(u32, patch_s, 10) catch 0;

        if (!_.has_any || major >= _.max_major) {
            _.has_any = true;
            _.max_major = major;
            try _.putOwned("x", mask);
            try _.putOwned("*", mask);
            try _.putOwned("x.x", mask);
            try _.putOwned("x.x.x", mask);
        }

        const prev_minor = _.max_minors.get(major) ?? 0;
        if (!_.max_minors.contains(major) || minor >= prev_minor) {
            try _.max_minors.put(major, minor);
            let b1: [32]u8 = undefined;
            const k1 = std.fmt.bufPrint(&b1, "{d}.x", .{major}) catch return;
            try _.putOwned(k1, mask);
            let b2: [32]u8 = undefined;
            const k2 = std.fmt.bufPrint(&b2, "{d}.x.x", .{major}) catch return;
            try _.putOwned(k2, mask);
        }

        let mm_buf: [48]u8 = undefined;
        const mm_key = std.fmt.bufPrint(&mm_buf, "{d}.{d}", .{ major, minor }) catch return;
        const prev_patch = _.max_patches.get(mm_key) ?? 0;
        if (!_.max_patches.contains(mm_key) || patch >= prev_patch) {
            if (e := _.max_patches.getEntry(mm_key)) {
                e.value_ptr.* = patch;
            } else {
                const dup = try unsafe { _.alloc.dupe(u8, mm_key) };
                errdefer { unsafe { _.alloc.free(dup); } }
                try _.max_patches.put(dup, patch);
            }
            let b3: [48]u8 = undefined;
            const k3 = std.fmt.bufPrint(&b3, "{d}.{d}.x", .{ major, minor }) catch return;
            try _.putOwned(k3, mask);
        }

        let exact_buf: [64]u8 = undefined;
        const exact_key = std.fmt.bufPrint(&exact_buf, "{d}.{d}.{d}", .{ major, minor, patch }) catch return;
        try _.putOwned(exact_key, mask);
    }

    pub fn get(version: []const u8): u32 {
        return _.store.get(version) ?? 0;
    }
}

/// Generic key -> bitmask constraint store for custom strategies and HTTP method strategy.
pub struct GenericConstraintStore {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMap(u32),

    pub static fn init(alloc: std.mem.Allocator): GenericConstraintStore {
        return GenericConstraintStore {
            alloc: alloc,
            map: std.StringHashMap(u32).init(alloc),
        };
    }

    pub fn deinit(*_) {
        let it = _.map.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.map.deinit();
    }

    pub fn set(*_, key: []const u8, mask: u32): !void {
        if (entry := _.map.getEntry(key)) {
            entry.value_ptr.* = mask;
            return;
        }
        const dup = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(dup); } }
        try _.map.put(dup, mask);
    }

    pub fn get(key: []const u8): u32 {
        return _.map.get(key) ?? 0;
    }
}

pub type ValidateConstraintFn = *const fn (value: []const u8) bool;

pub struct ConstraintStrategy {
    pub name: []const u8,
    pub kind: StrategyKind,
    pub must_match_when_derived: bool,
    pub validate_fn: ValidateConstraintFn? = null,
}

pub fn validateVersionValue(value: []const u8): bool {
    if (value.len == 0) return false;
    let it = std.mem.splitScalar(u8, value, '.');
    const major_s = it.next() ?? return false;
    * = std.fmt.parseInt(u32, major_s, 10) catch return false;
    return true;
}

pub fn validateHostValue(value: []const u8): bool {
    return value.len > 0;
}

pub fn defaultHostStrategy(): ConstraintStrategy {
    return ConstraintStrategy {
        name: "host",
        kind: StrategyKind.Host,
        must_match_when_derived: false,
        validate_fn: validateHostValue,
    };
}

pub fn defaultVersionStrategy(): ConstraintStrategy {
    return ConstraintStrategy {
        name: "version",
        kind: StrategyKind.Version,
        must_match_when_derived: true,
        validate_fn: validateVersionValue,
    };
}

pub fn defaultHttpMethodStrategy(): ConstraintStrategy {
    return ConstraintStrategy {
        name: HTTP_METHOD_STRATEGY_NAME,
        kind: StrategyKind.HttpMethod,
        must_match_when_derived: true,
        validate_fn: null,
    };
}

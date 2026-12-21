// Environment variable name normalization and executable path helpers.
// Ported 1:1 from crates.io/duct@1.1.2 src/env_name_str.rs and path helpers in src/lib.rs.

import { bytesEq } from "cap:bin";
import { eqIgnoreCase } from "cap:ascii";

const std = @import("std");

/// Platform-aware environment variable name (`duct::env_name_str::EnvNameString`).
/// On Unix, comparison is case-sensitive; on Windows, ASCII case-insensitive.
pub struct EnvNameString {
    pub raw: []const u8,
    pub case_insensitive: bool,

    pub static fn init(name: []const u8): EnvNameString {
        const is_win = @import("builtin").os.tag == .windows;
        return EnvNameString { raw: name, case_insensitive: is_win };
    }

    pub static fn initWithMode(name: []const u8, case_insensitive: bool): EnvNameString {
        return EnvNameString { raw: name, case_insensitive: case_insensitive };
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn eql(other: EnvNameString): bool {
        if (_.case_insensitive or other.case_insensitive) {
            return eqIgnoreCase(_.raw, other.raw);
        }
        return bytesEq(_.raw, other.raw);
    }

    pub fn eqlStr(other: []const u8): bool {
        if (_.case_insensitive) {
            return eqIgnoreCase(_.raw, other);
        }
        return bytesEq(_.raw, other);
    }

    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        for (b of _.raw) {
            let c = b;
            if (_.case_insensitive and c >= 'A' and c <= 'Z') {
                c = c + 32;
            }
            h = (h ^ @as(u64, c)) *% 1099511628211;
        }
        return h;
    }
}

/// Single key-value entry in `EnvMap`.
pub struct EnvEntry {
    pub key: []u8,
    pub val: []u8,
}

/// Owned environment variable map supporting case-aware lookup, set, remove, and full replacement.
pub struct EnvMap {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(EnvEntry),
    pub case_insensitive: bool,

    pub static fn init(allocator: std.mem.Allocator): EnvMap {
        const is_win = @import("builtin").os.tag == .windows;
        return EnvMap {
            allocator: allocator,
            entries: std.ArrayListUnmanaged(EnvEntry).empty,
            case_insensitive: is_win,
        };
    }

    pub static fn initWithMode(allocator: std.mem.Allocator, case_insensitive: bool): EnvMap {
        return EnvMap {
            allocator: allocator,
            entries: std.ArrayListUnmanaged(EnvEntry).empty,
            case_insensitive: case_insensitive,
        };
    }

    pub fn deinit(*_) {
        for (e of _.entries.items) {
            unsafe { _.allocator.free(e.key); }
            unsafe { _.allocator.free(e.val); }
        }
        _.entries.deinit(_.allocator);
    }

    pub fn clear(*_) {
        for (e of _.entries.items) {
            unsafe { _.allocator.free(e.key); }
            unsafe { _.allocator.free(e.val); }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    fn findIndex(name: []const u8): usize? {
        const needle = EnvNameString.initWithMode(name, _.case_insensitive);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (needle.eqlStr(_.entries.items[i].key)) return i;
            i += 1;
        }
        return null;
    }

    pub fn get(name: []const u8): ([]const u8)? {
        if (idx := _.findIndex(name)) {
            return _.entries.items[idx].val;
        }
        return null;
    }

    pub fn set(*_, name: []const u8, val: []const u8): !void {
        if (idx := _.findIndex(name)) {
            const new_val = try unsafe { _.allocator.dupe(u8, val) };
            unsafe { _.allocator.free(_.entries.items[idx].val); }
            _.entries.items[idx].val = new_val;
            return;
        }
        const k = try unsafe { _.allocator.dupe(u8, name) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, val) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.entries.append(_.allocator, EnvEntry { key: k, val: v });
    }

    pub fn remove(*_, name: []const u8): bool {
        if (idx := _.findIndex(name)) {
            const old = _.entries.orderedRemove(idx);
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.val); }
            return true;
        }
        return false;
    }

    pub fn clone(allocator: std.mem.Allocator): !EnvMap {
        let out = EnvMap.initWithMode(allocator, _.case_insensitive);
        errdefer out.deinit();
        for (e of _.entries.items) {
            try out.set(e.key, e.val);
        }
        return out;
    }

    /// Build a null-terminated `KEY=VAL` environment block for POSIX `execve` / `std.process`.
    pub fn toPosixEnvp(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([:0]u8) {
        let out = std.ArrayListUnmanaged([:0]u8).empty;
        errdefer {
            for (s of out.items) unsafe { allocator.free(s); }
            out.deinit(allocator);
        }
        for (e of _.entries.items) {
            let line = try unsafe { allocator.allocSentinel(u8, e.key.len + 1 + e.val.len, 0) };
            std.mem.copyForwards(u8, line[0..e.key.len], e.key);
            line[e.key.len] = '=';
            std.mem.copyForwards(u8, line[e.key.len + 1 .. e.key.len + 1 + e.val.len], e.val);
            try out.append(allocator, line);
        }
        return out;
    }
}

/// Normalize a relative executable path containing a path separator by prepending `./`
/// so `execvp` resolves it relative to `cwd` instead of searching `PATH`.
pub fn dotifyRelativeExePath(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    if (path.len == 0) return try unsafe { allocator.dupe(u8, path) };
    if (path[0] == '/' or path[0] == '.') {
        return try unsafe { allocator.dupe(u8, path) };
    }
    const has_sep = std.mem.indexOfScalar(u8, path, '/') != null;
    if (!has_sep) {
        return try unsafe { allocator.dupe(u8, path) };
    }
    let out = try unsafe { allocator.alloc(u8, path.len + 2) };
    out[0] = '.';
    out[1] = '/';
    std.mem.copyForwards(u8, out[2..], path);
    return out;
}

/// Canonicalize an executable name when a custom working directory (`dir`) is configured.
/// Matches `duct::canonicalize_exe_path_for_dir`.
pub fn canonicalizeExePathForDir(allocator: std.mem.Allocator, exe_name: []const u8, dir: ([]const u8)?): ![]u8 {
    if (exe_name.len == 0) return try unsafe { allocator.dupe(u8, exe_name) };
    if (exe_name[0] == '/') return try unsafe { allocator.dupe(u8, exe_name) };
    const has_sep = std.mem.indexOfScalar(u8, exe_name, '/') != null;
    if (!has_sep) {
        return try unsafe { allocator.dupe(u8, exe_name) };
    }
    if (d := dir) {
        if (d.len > 0) {
            const need_slash = d[d.len - 1] != '/';
            const total = d.len + (if (need_slash) @as(usize, 1) else @as(usize, 0)) + exe_name.len;
            let out = try unsafe { allocator.alloc(u8, total) };
            std.mem.copyForwards(u8, out[0..d.len], d);
            let pos = d.len;
            if (need_slash) {
                out[pos] = '/';
                pos += 1;
            }
            std.mem.copyForwards(u8, out[pos..], exe_name);
            return out;
        }
    }
    return try dotifyRelativeExePath(allocator, exe_name);
}

/// Helper to validate that a program path is non-empty and free of interior NUL bytes.
pub fn validateExecutablePath(path: []const u8): ![]const u8 {
    if (path.len == 0) return error.EmptyExecutablePath;
    if (std.mem.indexOfScalar(u8, path, 0) != null) return error.InvalidExecutablePath;
    return path;
}

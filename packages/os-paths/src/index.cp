// Source: npm/os-paths@7.4.0 (https://github.com/rivy/js.os-paths, MIT) | Upstream LOC: 121 -> CP LOC: 128 (105.8%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");

pub enum Platform { posix, windows }
pub struct EnvEntry { key: []const u8, value: []const u8 }

pub struct OsPaths {
    platform: Platform,
    env_overrides: []const EnvEntry,
    homedir_override: ([]const u8)?,
    tmpdir_override: ([]const u8)?,

    pub static fn default(): OsPaths {
        const plat: Platform = if (builtin.os.tag == .windows) .windows else .posix;
        return .{ .platform = plat, .env_overrides = &.{}, .homedir_override = null, .tmpdir_override = null };
    }

    pub static fn withAdapter(platform: Platform, env_overrides: []const EnvEntry, homedir_override: ([]const u8)?, tmpdir_override: ([]const u8)?): OsPaths {
        return .{ .platform = platform, .env_overrides = env_overrides, .homedir_override = homedir_override, .tmpdir_override = tmpdir_override };
    }

    fn getEnv(name: [:0]const u8): ([]const u8)? {
        for (entry in _.env_overrides) {
            if (std.mem.eql(u8, entry.key, name)) return if (entry.value.len > 0) entry.value else null;
        }
        if (_.env_overrides.len > 0) return null;
        if (p := std.c.getenv(name.ptr)) {
            const v = std.mem.span(p);
            return if (v.len > 0) v else null;
        }
        return null;
    }

    fn sep(): u8 { return if (_.platform == .windows) '\\' else '/'; }

    pub fn normalizePath(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
        if (raw.len == 0) return unsafe { alloc.dupe(u8, "") };
        let out = OwnedBytes.init(alloc);
        const s = _.sep();
        let prev_sep = false;
        for (c in raw) {
            const ch: u8 = if (c == '/' || c == '\\') s else c;
            if (ch == s) {
                if (!prev_sep) try out.appendByte(ch);
                prev_sep = true;
            } else {
                try out.appendByte(ch);
                prev_sep = false;
            }
        }
        while (out.items.len > 1 && out.items[out.items.len - 1] == s) {
            if (_.platform == .windows && out.items.len == 3 && out.items[1] == ':') break;
            * = out.pop();
        }
        return out.toOwnedSlice();
    }

    fn joinSegments(alloc: std.mem.Allocator, base: []const u8, segs: []const []const u8): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(base);
        const s = _.sep();
        for (seg in segs) {
            if (seg.len == 0) continue;
            if (buf.items.len > 0 && buf.items[buf.items.len - 1] != s) try buf.appendByte(s);
            try buf.appendSlice(seg);
        }
        return _.normalizePath(alloc, buf.items);
    }

    pub fn home(alloc: std.mem.Allocator): !([]u8)? {
        if (_.platform == .posix) {
            const candidate = _.homedir_override ?? _.getEnv("HOME");
            if (p := candidate) {
                if (p.len > 0) return try _.normalizePath(alloc, p);
            }
            return null;
        }
        if (p := _.homedir_override) {
            if (p.len > 0) return try _.normalizePath(alloc, p);
        }
        if (p := _.getEnv("USERPROFILE")) return try _.normalizePath(alloc, p);
        if (p := _.getEnv("HOME")) return try _.normalizePath(alloc, p);
        const drive = _.getEnv("HOMEDRIVE");
        const hpath = _.getEnv("HOMEPATH");
        if (drive != null || hpath != null) {
            const joined = try std.mem.concat(alloc, u8, &.{ drive ?? "", hpath ?? "" });
            defer { unsafe { alloc.free(joined); } }
            if (joined.len > 0) return try _.normalizePath(alloc, joined);
        }
        return null;
    }

    pub fn temp(alloc: std.mem.Allocator): ![]u8 {
        if (_.platform == .posix) {
            const cand = _.tmpdir_override ?? _.getEnv("TMPDIR") ?? _.getEnv("TEMP") ?? _.getEnv("TMP");
            if (p := cand) {
                if (p.len > 0) return _.normalizePath(alloc, p);
            }
            return unsafe { alloc.dupe(u8, "/tmp") };
        }
        if (p := _.tmpdir_override) {
            if (p.len > 0) return _.normalizePath(alloc, p);
        }
        if (p := _.getEnv("TEMP")) return _.normalizePath(alloc, p);
        if (p := _.getEnv("TMP")) return _.normalizePath(alloc, p);
        if (p := _.getEnv("LOCALAPPDATA")) return _.joinSegments(alloc, p, &.{"Temp"});
        if (h := try _.home(alloc)) {
            defer { unsafe { alloc.free(h); } }
            return _.joinSegments(alloc, h, &.{ "AppData", "Local", "Temp" });
        }
        if (p := _.getEnv("ALLUSERSPROFILE")) return _.joinSegments(alloc, p, &.{"Temp"});
        if (p := _.getEnv("SystemRoot")) return _.joinSegments(alloc, p, &.{"Temp"});
        if (p := _.getEnv("windir")) return _.joinSegments(alloc, p, &.{"Temp"});
        if (p := _.getEnv("SystemDrive")) return _.joinSegments(alloc, p, &.{ "\\", "Temp" });
        return unsafe { alloc.dupe(u8, "C:\\Temp") };
    }
}

pub fn home(alloc: std.mem.Allocator): !([]u8)? {
    return OsPaths.default().home(alloc);
}

pub fn temp(alloc: std.mem.Allocator): ![]u8 {
    return OsPaths.default().temp(alloc);
}

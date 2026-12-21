// Source: npm/xdg-portable@10.6.0 (https://github.com/rivy/js.xdg-portable, MIT) | Upstream LOC: 122 -> CP LOC: 141 (115.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");

pub enum Platform { linux, macos, windows }
pub struct EnvEntry { key: []const u8, value: []const u8 }

pub struct Xdg {
    platform: Platform,
    env_overrides: []const EnvEntry,
    home_override: ([]const u8)?,
    temp_override: ([]const u8)?,

    pub static fn default(): Xdg {
        const plat: Platform = switch (builtin.os.tag) { .macos => .macos, .windows => .windows, else => .linux };
        return .{ .platform = plat, .env_overrides = &.{}, .home_override = null, .temp_override = null };
    }

    pub static fn withAdapter(platform: Platform, env_overrides: []const EnvEntry, home_override: ([]const u8)?, temp_override: ([]const u8)?): Xdg {
        return .{ .platform = platform, .env_overrides = env_overrides, .home_override = home_override, .temp_override = temp_override };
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
    fn delimiter(): u8 { return if (_.platform == .windows) ';' else ':'; }

    fn baseDir(): []const u8 {
        if (h := _.home_override) { if (h.len > 0) return h; }
        if (_.platform == .windows) { if (u := _.getEnv("USERPROFILE")) return u; }
        if (h := _.getEnv("HOME")) return h;
        if (t := _.temp_override) { if (t.len > 0) return t; }
        return if (_.platform == .windows) "C:\\Temp" else "/tmp";
    }

    fn joinPath(alloc: std.mem.Allocator, base: []const u8, segs: []const []const u8): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(base);
        const s = _.sep();
        for (seg in segs) {
            if (seg.len == 0) continue;
            if (out.items.len > 0 && out.items[out.items.len - 1] != s) try out.appendByte(s);
            try out.appendSlice(seg);
        }
        return out.toOwnedSlice();
    }

    fn valOrPath(alloc: std.mem.Allocator, env_name: [:0]const u8, base: []const u8, segs: []const []const u8): ![]u8 {
        if (v := _.getEnv(env_name)) return unsafe { alloc.dupe(u8, v) };
        return _.joinPath(alloc, base, segs);
    }

    fn winAppData(alloc: std.mem.Allocator): ![]u8 {
        return _.valOrPath(alloc, "APPDATA", _.baseDir(), &.{ "AppData", "Roaming" });
    }
    fn winLocalAppData(alloc: std.mem.Allocator): ![]u8 {
        return _.valOrPath(alloc, "LOCALAPPDATA", _.baseDir(), &.{ "AppData", "Local" });
    }

    pub fn cache(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.platform) {
            .linux => _.valOrPath(alloc, "XDG_CACHE_HOME", _.baseDir(), &.{".cache"}),
            .macos => _.valOrPath(alloc, "XDG_CACHE_HOME", _.baseDir(), &.{ "Library", "Caches" }),
            .windows => {
                if (v := _.getEnv("XDG_CACHE_HOME")) return unsafe { alloc.dupe(u8, v) };
                const local = try _.winLocalAppData(alloc);
                defer { unsafe { alloc.free(local); } }
                return _.joinPath(alloc, local, &.{"xdg.cache"});
            },
        };
    }

    pub fn config(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.platform) {
            .linux => _.valOrPath(alloc, "XDG_CONFIG_HOME", _.baseDir(), &.{".config"}),
            .macos => _.valOrPath(alloc, "XDG_CONFIG_HOME", _.baseDir(), &.{ "Library", "Preferences" }),
            .windows => {
                if (v := _.getEnv("XDG_CONFIG_HOME")) return unsafe { alloc.dupe(u8, v) };
                const app = try _.winAppData(alloc);
                defer { unsafe { alloc.free(app); } }
                return _.joinPath(alloc, app, &.{"xdg.config"});
            },
        };
    }

    pub fn data(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.platform) {
            .linux => _.valOrPath(alloc, "XDG_DATA_HOME", _.baseDir(), &.{ ".local", "share" }),
            .macos => _.valOrPath(alloc, "XDG_DATA_HOME", _.baseDir(), &.{ "Library", "Application Support" }),
            .windows => {
                if (v := _.getEnv("XDG_DATA_HOME")) return unsafe { alloc.dupe(u8, v) };
                const app = try _.winAppData(alloc);
                defer { unsafe { alloc.free(app); } }
                return _.joinPath(alloc, app, &.{"xdg.data"});
            },
        };
    }

    pub fn state(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.platform) {
            .linux => _.valOrPath(alloc, "XDG_STATE_HOME", _.baseDir(), &.{ ".local", "state" }),
            .macos => _.valOrPath(alloc, "XDG_STATE_HOME", _.baseDir(), &.{ "Library", "State" }),
            .windows => {
                if (v := _.getEnv("XDG_STATE_HOME")) return unsafe { alloc.dupe(u8, v) };
                const local = try _.winLocalAppData(alloc);
                defer { unsafe { alloc.free(local); } }
                return _.joinPath(alloc, local, &.{"xdg.state"});
            },
        };
    }

    pub fn runtime(alloc: std.mem.Allocator): !([]u8)? {
        if (v := _.getEnv("XDG_RUNTIME_DIR")) return try unsafe { alloc.dupe(u8, v) };
        return null;
    }

    fn dirList(alloc: std.mem.Allocator, first: []u8, env_name: [:0]const u8): ![][]u8 {
        let list = std.ArrayList([]u8).empty;
        errdefer { for (it in list.items) unsafe { alloc.free(it); } list.deinit(alloc); }
        try list.append(alloc, first);
        if (raw := _.getEnv(env_name)) {
            let it = std.mem.splitScalar(u8, raw, _.delimiter());
            while (seg := it.next()) { if (seg.len > 0) try list.append(alloc, try unsafe { alloc.dupe(u8, seg) }); }
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn configDirs(alloc: std.mem.Allocator): ![][]u8 { return _.dirList(alloc, try _.config(alloc), "XDG_CONFIG_DIRS"); }
    pub fn dataDirs(alloc: std.mem.Allocator): ![][]u8 { return _.dirList(alloc, try _.data(alloc), "XDG_DATA_DIRS"); }
}

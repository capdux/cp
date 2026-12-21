// Source: npm/upath@3.0.8 (https://github.com/anodynos/upath, MIT) | Upstream LOC: 169 -> CP LOC: 198 (117.2%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PosixPath, ParsedPath as CapParsedPath, MAX_PATH_BYTES } from "cap:path";
import { Glob } from "cap:glob";

pub const VERSION: []const u8 = "3.0.8";
pub const sep: []const u8 = "/";
pub const delimiter: []const u8 = ":";

pub struct ParsedPath {
    pub root: []u8, pub dir: []u8, pub base: []u8, pub ext: []u8, pub name: []u8,
    pub fn deinit(*_, a: std.mem.Allocator) {
        a.free(_.root); a.free(_.dir); a.free(_.base); a.free(_.ext); a.free(_.name);
    }
}

pub struct FormatInputPathObject {
    pub dir: ([]const u8)?, pub root: ([]const u8)?, pub base: ([]const u8)?,
    pub name: ([]const u8)?, pub ext: ([]const u8)?,
}

pub fn toUnix(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(alloc);
    if (p.len == 0) return out.toOwnedSlice();
    try out.appendByte(if (p[0] == '\\') '/' else p[0]);
    let prev_slash = false;
    let i: usize = 1;
    while (i < p.len) {
        const ch: u8 = if (p[i] == '\\') '/' else p[i];
        if (ch == '/') {
            if (!prev_slash) { try out.appendByte('/'); prev_slash = true; }
        } else { try out.appendByte(ch); prev_slash = false; }
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn isAbsolute(p: []const u8) -> bool { return p.len > 0 and (p[0] == '/' or p[0] == '\\'); }

pub fn normalize(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const u = try toUnix(alloc, p); defer unsafe { alloc.free(u); }
    let buf: [MAX_PATH_BYTES]u8 = undefined;
    return toUnix(alloc, PosixPath.normalize(u, &buf));
}

pub fn join(alloc: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    if (segments.len == 0) return unsafe { alloc.dupe(u8, ".") };
    let joined = OwnedBytes.init(alloc); defer joined.deinit();
    for (seg of segments) {
        if (seg.len == 0) continue;
        if (joined.items.len > 0) try joined.appendByte('/');
        const u = try toUnix(alloc, seg); defer unsafe { alloc.free(u); }
        try joined.appendSlice(u);
    }
    return if (joined.items.len == 0) unsafe { alloc.dupe(u8, ".") } else normalize(alloc, joined.items);
}

pub fn resolve(alloc: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    let unix_segs = try unsafe { alloc.alloc([]u8, segments.len) };
    let count: usize = 0;
    defer { let j: usize = 0; while (j < count) { unsafe { alloc.free(unix_segs[j]); } j += 1; } unsafe { alloc.free(unix_segs); } }
    for (seg of segments) { unix_segs[count] = try toUnix(alloc, seg); count += 1; }
    let buf: [MAX_PATH_BYTES]u8 = undefined;
    return toUnix(alloc, PosixPath.resolve(unix_segs, &buf));
}

pub fn relative(alloc: std.mem.Allocator, from_path: []const u8, to_path: []const u8) -> ![]u8 {
    const fu = try toUnix(alloc, from_path); defer unsafe { alloc.free(fu); }
    const tu = try toUnix(alloc, to_path); defer unsafe { alloc.free(tu); }
    let buf: [MAX_PATH_BYTES]u8 = undefined;
    return toUnix(alloc, PosixPath.relative(fu, tu, &buf));
}

pub fn dirname(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const u = try toUnix(alloc, p); defer unsafe { alloc.free(u); }
    return toUnix(alloc, PosixPath.dirname(u));
}

pub fn basename(alloc: std.mem.Allocator, p: []const u8, suffix: ([]const u8)?) -> ![]u8 {
    const u = try toUnix(alloc, p); defer unsafe { alloc.free(u); }
    const b = PosixPath.basename(u, suffix);
    if (std.mem.eql(u8, b, "/") or (suffix != null and suffix.?.len > 0 and std.mem.eql(u8, b, suffix.?))) return unsafe { alloc.dupe(u8, "") };
    return unsafe { alloc.dupe(u8, b) };
}

pub fn extnameSlice(p: []const u8) -> []const u8 { return PosixPath.extname(p); }

pub fn extname(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const u = try toUnix(alloc, p); defer unsafe { alloc.free(u); }
    return unsafe { alloc.dupe(u8, PosixPath.extname(u)) };
}

pub fn format(alloc: std.mem.Allocator, obj: FormatInputPathObject) -> ![]u8 {
    let ext_buf: [256]u8 = undefined;
    let ext_s: []const u8 = obj.ext orelse "";
    if (ext_s.len > 0 and ext_s[0] != '.') ext_s = std.fmt.bufPrint(&ext_buf, ".{s}", .{ext_s}) catch ext_s;
    let buf: [MAX_PATH_BYTES]u8 = undefined;
    const out = PosixPath.format(CapParsedPath{
        .root = obj.root orelse "", .dir = obj.dir orelse "",
        .base = obj.base orelse "", .name = obj.name orelse "", .ext = ext_s,
    }, &buf);
    return toUnix(alloc, out);
}

pub fn parse(alloc: std.mem.Allocator, p: []const u8) -> !ParsedPath {
    const u = try toUnix(alloc, p); defer unsafe { alloc.free(u); }
    const cp = PosixPath.parse(u);
    const r = try unsafe { alloc.dupe(u8, cp.root) }; errdefer unsafe { alloc.free(r); }
    const d = try unsafe { alloc.dupe(u8, cp.dir) }; errdefer unsafe { alloc.free(d); }
    const b = try unsafe { alloc.dupe(u8, cp.base) }; errdefer unsafe { alloc.free(b); }
    const e = try unsafe { alloc.dupe(u8, cp.ext) }; errdefer unsafe { alloc.free(e); }
    return ParsedPath{ .root = r, .dir = d, .base = b, .ext = e, .name = try unsafe { alloc.dupe(u8, cp.name) } };
}

pub fn toNamespacedPath(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 { return toUnix(alloc, p); }

pub fn matchesGlob(alloc: std.mem.Allocator, p: []const u8, pattern: []const u8) -> !bool {
    const up = try toUnix(alloc, p); defer unsafe { alloc.free(up); }
    const upat = try toUnix(alloc, pattern); defer unsafe { alloc.free(upat); }
    return Glob.match(upat, up);
}

fn isValidExt(ext: []const u8, ignore_exts: []const []const u8, max_size: usize) -> bool {
    if (ext.len == 0 or ext.len > max_size) return false;
    for (ign of ignore_exts) {
        if (ign.len == 0) continue;
        if (ign[0] == '.' and std.mem.eql(u8, ign, ext)) return false;
        if (ign[0] != '.' and ext.len == ign.len + 1 and ext[0] == '.' and std.mem.eql(u8, ext[1..], ign)) return false;
    }
    return true;
}

fn restorePrefix(alloc: std.mem.Allocator, orig: []const u8, result: []u8) -> ![]u8 {
    if (std.mem.startsWith(u8, orig, "./") and !std.mem.startsWith(u8, result, "./") and !std.mem.startsWith(u8, result, "..")) {
        defer { unsafe { alloc.free(result); } }
        return std.fmt.allocPrint(alloc, "./{s}", .{result});
    } else if (std.mem.startsWith(u8, orig, "//") and !std.mem.startsWith(u8, result, "//")) {
        defer { unsafe { alloc.free(result); } }
        if (std.mem.startsWith(u8, orig, "//./")) return std.fmt.allocPrint(alloc, "//.{s}", .{result}); return std.fmt.allocPrint(alloc, "/{s}", .{result});
    }
    return result;
}

pub fn normalizeSafe(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const unix = try toUnix(alloc, p); defer unsafe { alloc.free(unix); }
    return restorePrefix(alloc, unix, try normalize(alloc, unix));
}

pub fn normalizeTrim(alloc: std.mem.Allocator, p: []const u8) -> ![]u8 {
    const safe = try normalizeSafe(alloc, p);
    if (safe.len > 1 and safe[safe.len - 1] == '/' and !std.mem.eql(u8, safe, "//./")) {
        defer { unsafe { alloc.free(safe); } }
        return unsafe { alloc.dupe(u8, safe[0 .. safe.len - 1]) };
    }
    return safe;
}

pub fn joinSafe(alloc: std.mem.Allocator, segments: []const []const u8) -> ![]u8 {
    const result = try join(alloc, segments);
    if (segments.len == 0) return result;
    const p0 = try toUnix(alloc, segments[0]); defer unsafe { alloc.free(p0); }
    return restorePrefix(alloc, p0, result);
}

pub fn addExt(alloc: std.mem.Allocator, file: []const u8, ext: []const u8) -> ![]u8 {
    if (ext.len == 0) return unsafe { alloc.dupe(u8, file) };
    const dotted = if (ext[0] == '.') try unsafe { alloc.dupe(u8, ext) } else try std.fmt.allocPrint(alloc, ".{s}", .{ext});
    defer { unsafe { alloc.free(dotted); } }
    return if (std.mem.endsWith(u8, file, dotted)) unsafe { alloc.dupe(u8, file) } else std.fmt.allocPrint(alloc, "{s}{s}", .{ file, dotted });
}

pub fn trimExt(alloc: std.mem.Allocator, filename: []const u8, ignore_exts: ([]const []const u8)?, max_size: usize?) -> ![]u8 {
    const empty: [0][]const u8 = [];
    const old_ext = extnameSlice(filename);
    if (isValidExt(old_ext, ignore_exts orelse &empty, max_size orelse 7)) return unsafe { alloc.dupe(u8, filename[0 .. filename.len - old_ext.len]) };
    return unsafe { alloc.dupe(u8, filename) };
}

pub fn removeExt(alloc: std.mem.Allocator, filename: []const u8, ext: []const u8) -> ![]u8 {
    if (ext.len == 0) return unsafe { alloc.dupe(u8, filename) };
    const dotted = if (ext[0] == '.') try unsafe { alloc.dupe(u8, ext) } else try std.fmt.allocPrint(alloc, ".{s}", .{ext});
    defer { unsafe { alloc.free(dotted); } }
    return if (std.mem.eql(u8, extnameSlice(filename), dotted)) trimExt(alloc, filename, null, dotted.len) else unsafe { alloc.dupe(u8, filename) };
}

pub fn changeExt(alloc: std.mem.Allocator, filename: []const u8, ext: []const u8, ignore_exts: ([]const []const u8)?, max_size: usize?) -> ![]u8 {
    const trimmed = try trimExt(alloc, filename, ignore_exts, max_size);
    if (ext.len == 0) return trimmed;
    defer { unsafe { alloc.free(trimmed); } }
    if (ext[0] == '.') return std.fmt.allocPrint(alloc, "{s}{s}", .{ trimmed, ext }); return std.fmt.allocPrint(alloc, "{s}.{s}", .{ trimmed, ext });
}

pub fn defaultExt(alloc: std.mem.Allocator, filename: []const u8, ext: []const u8, ignore_exts: ([]const []const u8)?, max_size: usize?) -> ![]u8 {
    const empty: [0][]const u8 = [];
    if (isValidExt(extnameSlice(filename), ignore_exts orelse &empty, max_size orelse 7)) return unsafe { alloc.dupe(u8, filename) };
    return addExt(alloc, filename, ext);
}

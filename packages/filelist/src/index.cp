// Source: npm/filelist@2.0.2 (https://github.com/mde/filelist, Apache-2.0) | Upstream LOC: 496 -> CP LOC: 437 (88.1%)
import { exists, isDirectory } from "cap:fs";
import { Glob } from "cap:glob";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub fn escapeRegExpChars(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (c of input) {
        if (c == '^' || c == '$' || c == '/' || c == '.' || c == '*' || c == '+' || c == '?' ||
            c == '|' || c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}' || c == '\\')
        {
            try out.appendByte('\\');
        }
        try out.appendByte(c);
    }
    return try out.toOwnedSlice();
}

pub fn normalizeSlashes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try unsafe { allocator.dupe(u8, input) };
    for (i of 0..out.len) {
        const u = @as(usize, @intCast(i));
        if (out[u] == '\\') out[u] = '/';
    }
    return out;
}

pub fn basedir(allocator: std.mem.Allocator, pathParam: []const u8): ![]u8 {
    if (pathParam.len == 0) return try unsafe { allocator.dupe(u8, ".") };
    if (pathParam[0] == '*') return try unsafe { allocator.dupe(u8, ".") };

    let p = try normalizeSlashes(allocator, pathParam);
    defer { unsafe { allocator.free(p); } }

    let withSlash: []u8 = undefined;
    let ownsSlash = false;
    if (std.mem.eql(u8, p, "..") || std.mem.endsWith(u8, p, "/..")) {
        withSlash = try std.fmt.allocPrint(allocator, "{s}/", .{p});
        ownsSlash = true;
    } else {
        withSlash = p;
    }
    defer if (ownsSlash) unsafe { allocator.free(withSlash); }

    let parts = ManagedVec<[]const u8>.init(allocator);
    let it = std.mem.splitScalar(u8, withSlash, '/');
    while (seg := it.next()) {
        try parts.push(seg);
    }

    let bd = OwnedBytes.init(allocator);
    if (parts.items.len > 1) {
        for (i of 0..parts.items.len - 1) {
            const u = @as(usize, @intCast(i));
            const part = parts.items[u];
            if (std.mem.indexOfScalar(u8, part, '*') != null) break;
            try bd.appendSlice(part);
            try bd.appendByte('/');
        }
    }

    if (bd.items.len == 0) {
        bd.deinit();
        return try unsafe { allocator.dupe(u8, ".") };
    }
    if (bd.items.len > 1 && bd.items[bd.items.len - 1] == '/') {
        bd.items.len -= 1;
    }
    return try bd.toOwnedSlice();
}

fn readDirRec(allocator: std.mem.Allocator, dirPath: []const u8, out: *std.ArrayList([]u8)): !void {
    try out.append(allocator, try unsafe { allocator.dupe(u8, dirPath) });
    let cPath = try unsafe { allocator.alloc(u8, dirPath.len + 1) };
    defer { unsafe { allocator.free(cPath); } }
    @memcpy(cPath[0..dirPath.len], dirPath);
    cPath[dirPath.len] = 0;
    const dirPtr = std.c.opendir(unsafe { @ptrCast(cPath.ptr) }) orelse return;
    defer * = std.c.closedir(dirPtr);
    while (entry := std.c.readdir(dirPtr)) {
        const namePtr: [*:0]const u8 = unsafe { @ptrCast(&entry.name) };
        const name = std.mem.span(namePtr);
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        const joined = if (std.mem.eql(u8, dirPath, "."))
            try unsafe { allocator.dupe(u8, name) }
        else if (std.mem.endsWith(u8, dirPath, "/"))
            try std.fmt.allocPrint(allocator, "{s}{s}", .{ dirPath, name })
        else
            try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dirPath, name });
        if (exists(joined) && isDirectory(joined)) {
            try readDirRec(allocator, joined, out);
            unsafe { allocator.free(joined); }
        } else {
            try out.append(allocator, joined);
        }
    }
}

pub fn readdirR(allocator: std.mem.Allocator, dirPath: []const u8): ![][]u8 {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    try readDirRec(allocator, dirPath, &out);
    return try out.toOwnedSlice(allocator);
}

pub fn globSync(allocator: std.mem.Allocator, pat: []const u8): ![][]u8 {
    const normPat = try normalizeSlashes(allocator, pat);
    defer { unsafe { allocator.free(normPat); } }
    const dir = try basedir(allocator, normPat);
    defer { unsafe { allocator.free(dir); } }

    let matches = std.ArrayList([]u8).empty;
    errdefer {
        for (s of matches.items) unsafe { allocator.free(s); }
        matches.deinit(allocator);
    }
    if (!exists(dir)) return try matches.toOwnedSlice(allocator);

    const files = try readdirR(allocator, dir);
    defer {
        for (s of files) unsafe { allocator.free(s); }
        unsafe { allocator.free(files); }
    }

    for (f of files) {
        if (Glob.match(normPat, f)) {
            try matches.append(allocator, try unsafe { allocator.dupe(u8, f) });
        }
    }
    return try matches.toOwnedSlice(allocator);
}

fn hasGlobChar(s: []const u8): bool {
    for (c of s) {
        if (c == '*' || c == '?' || c == '[' || c == '{') return true;
    }
    return false;
}

fn hasSegment(path: []const u8, segName: []const u8): bool {
    let it = std.mem.splitScalar(u8, path, '/');
    while (seg := it.next()) {
        if (std.mem.eql(u8, seg, segName)) return true;
    }
    return false;
}

pub fn isDefaultIgnored(name: []const u8): bool {
    if (hasSegment(name, "CVS") || hasSegment(name, ".svn") || hasSegment(name, ".git")) return true;
    if (std.mem.endsWith(u8, name, ".bak") || std.mem.endsWith(u8, name, "~")) return true;
    if (std.mem.eql(u8, name, "core") || std.mem.endsWith(u8, name, "/core")) {
        const isDir = exists(name) && isDirectory(name);
        if (!isDir) return true;
    }
    return false;
}

pub struct IncludeItem {
    pub path: []u8,
}

pub struct ExcludeRule {
    pub pattern: []u8,
    pub isGlob: bool,
}

pub struct FileList {
    pub allocator: std.mem.Allocator,
    pub pendingAdd: std.ArrayList(IncludeItem),
    pub pending: bool,
    pub useDefaultExcludes: bool,
    pub excludeRules: std.ArrayList(ExcludeRule),
    pub excludeFuncs: std.ArrayList(*const fn ([]const u8) bool),
    pub items: std.ArrayList([]u8),
    pub verbose: bool,

    pub static fn init(allocator: std.mem.Allocator): FileList {
        return FileList {
            allocator: allocator,
            pendingAdd: std.ArrayList(IncludeItem).empty,
            pending: true,
            useDefaultExcludes: true,
            excludeRules: std.ArrayList(ExcludeRule).empty,
            excludeFuncs: std.ArrayList(*const fn ([]const u8) bool).empty,
            items: std.ArrayList([]u8).empty,
            verbose: true,
        };
    }

    pub fn deinit(*_) {
        for (it of _.pendingAdd.items) unsafe { _.allocator.free(it.path); }
        _.pendingAdd.deinit(_.allocator);
        for (r of _.excludeRules.items) unsafe { _.allocator.free(r.pattern); }
        _.excludeRules.deinit(_.allocator);
        _.excludeFuncs.deinit(_.allocator);
        for (s of _.items.items) unsafe { _.allocator.free(s); }
        _.items.deinit(_.allocator);
    }

    pub fn include(*_, pattern: []const u8): !void {
        if (pattern.len == 0) return;
        const copy = try unsafe { _.allocator.dupe(u8, pattern) };
        try _.pendingAdd.append(_.allocator, IncludeItem { path: copy });
        _.pending = true;
    }

    pub fn includeMany(*_, patterns: []const []const u8): !void {
        for (p of patterns) try _.include(p);
    }

    pub fn exclude(*_, pattern: []const u8): !void {
        if (pattern.len == 0) return;
        const copy = try unsafe { _.allocator.dupe(u8, pattern) };
        const isG = std.mem.indexOfScalar(u8, pattern, '*') != null || std.mem.indexOfScalar(u8, pattern, '?') != null;
        try _.excludeRules.append(_.allocator, ExcludeRule { pattern: copy, isGlob: isG });
        if (!_.pending) {
            _.resolveExclude();
        }
    }

    pub fn excludeFunc(*_, pred: *const fn ([]const u8) bool): !void {
        try _.excludeFuncs.append(_.allocator, pred);
        if (!_.pending) {
            _.resolveExclude();
        }
    }

    pub fn shouldExclude(name: []const u8): bool {
        if (_.useDefaultExcludes && isDefaultIgnored(name)) return true;
        for (rule of _.excludeRules.items) {
            if (rule.isGlob) {
                if (Glob.match(rule.pattern, name)) return true;
            } else {
                if (std.mem.indexOf(u8, name, rule.pattern) != null) return true;
            }
        }
        for (f of _.excludeFuncs.items) {
            const pred = f;
            if (pred(name)) return true;
        }
        return false;
    }

    fn resolveExclude(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.shouldExclude(_.items.items[i])) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.allocator.free(removed); }
            } else {
                i += 1;
            }
        }
    }

    fn appendUnique(*_, path: []const u8): !void {
        for (existing of _.items.items) {
            if (std.mem.eql(u8, existing, path)) return;
        }
        try _.items.append(_.allocator, try unsafe { _.allocator.dupe(u8, path) });
    }

    pub fn resolve(*_): !void {
        if (!_.pending) return;
        _.pending = false;
        for (item of _.pendingAdd.items) {
            if (hasGlobChar(item.path)) {
                const matched = try globSync(_.allocator, item.path);
                defer {
                    for (m of matched) unsafe { _.allocator.free(m); }
                    unsafe { _.allocator.free(matched); }
                }
                for (m of matched) {
                    try _.appendUnique(m);
                }
            } else {
                try _.appendUnique(item.path);
            }
            unsafe { _.allocator.free(item.path); }
        }
        _.pendingAdd.clearRetainingCapacity();
        _.resolveExclude();
    }

    pub fn toArray(*_): ![]const []u8 {
        if (_.pending) try _.resolve();
        return _.items.items;
    }

    pub fn length(*_): !usize {
        if (_.pending) try _.resolve();
        return _.items.items.len;
    }

    pub fn clearInclusions(*_) {
        for (it of _.pendingAdd.items) unsafe { _.allocator.free(it.path); }
        _.pendingAdd.clearRetainingCapacity();
    }

    pub fn clearExclusions(*_) {
        _.useDefaultExcludes = false;
        for (r of _.excludeRules.items) unsafe { _.allocator.free(r.pattern); }
        _.excludeRules.clearRetainingCapacity();
        _.excludeFuncs.clearRetainingCapacity();
    }

    pub fn clone(*_, allocator: std.mem.Allocator): !FileList {
        if (_.pending) try _.resolve();
        let copy = FileList.init(allocator);
        errdefer copy.deinit();
        copy.pending = false;
        copy.useDefaultExcludes = _.useDefaultExcludes;
        copy.verbose = _.verbose;
        for (s of _.items.items) {
            try copy.items.append(allocator, try unsafe { allocator.dupe(u8, s) });
        }
        for (r of _.excludeRules.items) {
            try copy.excludeRules.append(allocator, ExcludeRule {
                pattern: try unsafe { allocator.dupe(u8, r.pattern) },
                isGlob: r.isGlob,
            });
        }
        for (f of _.excludeFuncs.items) {
            try copy.excludeFuncs.append(allocator, f);
        }
        return copy;
    }

    pub fn push(*_, path: []const u8): !void {
        if (_.pending) try _.resolve();
        try _.items.append(_.allocator, try unsafe { _.allocator.dupe(u8, path) });
    }

    pub fn pop(*_): !([]u8)? {
        if (_.pending) try _.resolve();
        if (_.items.items.len == 0) return null;
        return _.items.pop();
    }

    pub fn shift(*_): !([]u8)? {
        if (_.pending) try _.resolve();
        if (_.items.items.len == 0) return null;
        return _.items.orderedRemove(0);
    }

    pub fn indexOf(*_, target: []const u8): !usize? {
        if (_.pending) try _.resolve();
        for (i of 0.._.items.items.len) {
            const u = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.items.items[u], target)) return u;
        }
        return null;
    }

    pub fn includes(*_, target: []const u8): !bool {
        return (try _.indexOf(target)) != null;
    }

    pub fn slice(*_, allocator: std.mem.Allocator, start: usize, end: usize?): !FileList {
        if (_.pending) try _.resolve();
        const len = _.items.items.len;
        const s = if (start > len) len else start;
        const eRaw = end orelse len;
        const e = if (eRaw > len) len else eRaw;
        let out = FileList.init(allocator);
        errdefer out.deinit();
        out.pending = false;
        out.useDefaultExcludes = _.useDefaultExcludes;
        out.verbose = _.verbose;
        if (s < e) {
            for (i of s..e) {
                const u = @as(usize, @intCast(i));
                try out.items.append(allocator, try unsafe { allocator.dupe(u8, _.items.items[u]) });
            }
        }
        return out;
    }

    pub fn filter(*_, allocator: std.mem.Allocator, pred: *const fn ([]const u8) bool): !FileList {
        if (_.pending) try _.resolve();
        let out = FileList.init(allocator);
        errdefer out.deinit();
        out.pending = false;
        out.useDefaultExcludes = _.useDefaultExcludes;
        out.verbose = _.verbose;
        for (s of _.items.items) {
            if (pred(s)) {
                try out.items.append(allocator, try unsafe { allocator.dupe(u8, s) });
            }
        }
        return out;
    }

    pub fn concat(*_, allocator: std.mem.Allocator, other: *FileList): !FileList {
        let out = try _.clone(allocator);
        errdefer out.deinit();
        const otherItems = try other.toArray();
        for (s of otherItems) {
            try out.items.append(allocator, try unsafe { allocator.dupe(u8, s) });
        }
        return out;
    }

    pub fn join(*_, allocator: std.mem.Allocator, sep: []const u8): ![]u8 {
        if (_.pending) try _.resolve();
        let buf = OwnedBytes.init(allocator);
        for (i of 0.._.items.items.len) {
            const u = @as(usize, @intCast(i));
            if (u > 0) try buf.appendSlice(sep);
            try buf.appendSlice(_.items.items[u]);
        }
        return try buf.toOwnedSlice();
    }
}

pub fn readdirRString(allocator: std.mem.Allocator, dirPath: []const u8): ![]u8 {
    const files = try readdirR(allocator, dirPath);
    defer {
        for (f of files) unsafe { allocator.free(f); }
        unsafe { allocator.free(files); }
    }
    let buf = OwnedBytes.init(allocator);
    for (i of 0..files.len) {
        const u = @as(usize, @intCast(i));
        if (u > 0) try buf.appendByte('\n');
        try buf.appendSlice(files[u]);
    }
    return try buf.toOwnedSlice();
}

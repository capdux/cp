// Source: npm/ignore-walk@9.0.1 (https://github.com/npm/ignore-walk, ISC) | Upstream LOC: 310 -> CP LOC: 342 (110.3%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { trim } from "cap:ascii";
import { readFileSync } from "cap:fs";
import { PosixPath } from "cap:path";
import { minimatchWithOptions, MinimatchOptions } from "minimatch";

pub const DEFAULT_IGNORE_FILES: [1][]const u8 = [".ignore"];

pub struct WalkOptions {
    pub path: []const u8 = ".",
    pub ignore_files: []const []const u8 = &DEFAULT_IGNORE_FILES,
    pub include_empty: bool = false,
    pub follow: bool = false,
}

struct IgnoreRule {
    pattern: []const u8,
    negate: bool,
    dir_only: bool,
    is_relative: bool,

    static fn parse(raw_line: []const u8): IgnoreRule? {
        let pat = trim(raw_line);
        if (pat.len == 0 || pat[0] == '#') return null;

        let negate = false;
        if (pat[0] == '!') {
            negate = true;
            pat = pat[1..pat.len];
            if (pat.len == 0) return null;
        }
        let anchored = false;
        if (pat[0] == '/') {
            anchored = true;
            pat = pat[1..pat.len];
            if (pat.len == 0) return null;
        }
        let dir_only = false;
        if (pat[pat.len - 1] == '/') {
            dir_only = true;
            pat = pat[0 .. pat.len - 1];
            if (pat.len == 0) return null;
        }
        const has_slash = std.mem.indexOfScalar(u8, pat, '/') != null;
        return IgnoreRule {
            pattern: pat,
            negate: negate,
            dir_only: dir_only,
            is_relative: !anchored && !has_slash,
        };
    }

    fn matchPattern(target: []const u8, match_base: bool): bool {
        let opts = MinimatchOptions.defaults();
        opts.dot = true;
        opts.nocase = true;
        opts.match_base = match_base;
        opts.nonegate = true;
        opts.nocomment = true;
        return minimatchWithOptions(target, _.pattern, opts);
    }

    fn matchesPrefixOfNegated(dir_entry: []const u8): bool {
        if (!_.negate || _.pattern.len <= dir_entry.len) return false;
        if (_.pattern[dir_entry.len] != '/') return false;
        return std.ascii.eqlIgnoreCase(_.pattern[0..dir_entry.len], dir_entry);
    }

    fn matches(entry: []const u8, partial: bool, entry_basename: ([]const u8)?): bool {
        if (_.dir_only && !partial) return false;
        if (_.matchPattern(entry, _.is_relative)) return true;
        if (partial) {
            if (_.matchesPrefixOfNegated(entry)) return true;
            if (base := entry_basename) {
                if (_.is_relative && _.matchPattern(base, true)) return true;
                if (_.matchesPrefixOfNegated(base)) return true;
            }
        }
        return false;
    }
}

struct IgnoreFileRules {
    file_name: []const u8,
    raw_content: []const u8,
    rules: std.ArrayListUnmanaged(IgnoreRule),
}

struct DirEntry {
    name: []u8,
    is_dir: bool,
    is_symlink: bool,
}

struct WalkerNode {
    alloc: std.mem.Allocator,
    path: []const u8,
    basename: []const u8,
    opts: WalkOptions,
    exact: bool,
    parent: (*const WalkerNode)?,
    rule_sets: std.ArrayListUnmanaged(IgnoreFileRules),
    results: *std.ArrayListUnmanaged([]u8),

    static fn init(
        alloc: std.mem.Allocator,
        path: []const u8,
        opts: WalkOptions,
        exact: bool,
        parent: (*const WalkerNode)?,
        results: *std.ArrayListUnmanaged([]u8),
    ): WalkerNode {
        return WalkerNode {
            alloc: alloc,
            path: path,
            basename: PosixPath.basename(path, null),
            opts: opts,
            exact: exact,
            parent: parent,
            rule_sets: .empty,
            results: results,
        };
    }

    fn deinit(*_) {
        for (i of 0.._.rule_sets.items.len) {
            _.rule_sets.items[i].rules.deinit(_.alloc);
        }
        _.rule_sets.deinit(_.alloc);
    }

    fn isIgnoreFile(name: []const u8): bool {
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) return false;
        for (ig of _.opts.ignore_files) {
            if (std.mem.eql(u8, ig, name)) return true;
        }
        return false;
    }

    fn loadIgnoreFile(*_, file_name: []const u8): !void {
        const full_path = try joinPath(_.alloc, _.path, file_name);
        defer { unsafe { _.alloc.free(full_path); } }

        const data = readFileSync(full_path);
        let rules = ManagedVec<IgnoreRule>.init(_.alloc);

        let start: usize = 0;
        let i: usize = 0;
        while (i <= data.len) {
            if (i == data.len || data[i] == '\n') {
                let end = i;
                if (end > start && data[end - 1] == '\r') end -= 1;
                if (rule := IgnoreRule.parse(data[start..end])) {
                    try rules.push(rule);
                }
                start = i + 1;
            }
            i += 1;
        }
        try _.rule_sets.append(_.alloc, IgnoreFileRules {
            file_name: file_name,
            raw_content: data,
            rules: rules,
        });
    }

    fn findRulesFor(file_name: []const u8): ([]const IgnoreRule)? {
        for (rs of _.rule_sets.items) {
            if (std.mem.eql(u8, rs.file_name, file_name)) return rs.rules.items;
        }
        return null;
    }

    fn filterEntry(entry: []const u8, partial: bool, entry_basename: ([]const u8)?): bool {
        let included = true;
        if (p := _.parent) {
            let buf: [4096]u8 = undefined;
            if (_.basename.len + 1 + entry.len <= buf.len) {
                @memcpy(buf[0.._.basename.len], _.basename);
                buf[_.basename.len] = '/';
                @memcpy(buf[_.basename.len + 1 .. _.basename.len + 1 + entry.len], entry);
                const parent_entry = buf[0 .. _.basename.len + 1 + entry.len];
                included = p.filterEntry(parent_entry, partial, entry_basename ?? entry);
                if (!included && !_.exact) return false;
            }
        }
        for (ig_name of _.opts.ignore_files) {
            if (rules := _.findRulesFor(ig_name)) {
                for (rule of rules) {
                    if (rule.negate != included && rule.matches(entry, partial, entry_basename)) {
                        included = rule.negate;
                    }
                }
            }
        }
        return included;
    }

    fn addRelativeResult(*_, abs_path: []const u8): !void {
        const rel = sliceRelative(_.opts.path, abs_path);
        if (rel.len == 0) return;
        if (rel[0] == '@') {
            try _.results.append(_.alloc, try std.fmt.allocPrint(_.alloc, "./{s}", .{rel}));
        } else {
            try _.results.append(_.alloc, try unsafe { _.alloc.dupe(u8, rel) });
        }
    }

    fn run(*_): !void {
        let entries = try readDirEntries(_.alloc, _.path, _.opts.follow);
        defer {
            for (ent of entries.items) unsafe { _.alloc.free(ent.name); }
            entries.deinit(_.alloc);
        }
        if (entries.items.len == 0) {
            if (_.opts.include_empty && _.path.len > _.opts.path.len) {
                try _.addRelativeResult(_.path);
            }
            return;
        }
        for (ent of entries.items) {
            if (!ent.is_dir && _.isIgnoreFile(ent.name)) try _.loadIgnoreFile(ent.name);
        }
        for (ent of entries.items) {
            const pass_file = _.filterEntry(ent.name, false, null);
            const pass_dir = _.filterEntry(ent.name, true, null);
            if (!pass_file && !pass_dir) continue;

            const child_abs = try joinPath(_.alloc, _.path, ent.name);
            defer { unsafe { _.alloc.free(child_abs); } }

            if (!ent.is_dir) {
                if (pass_file) try _.addRelativeResult(child_abs);
            } else if (pass_dir) {
                let child = WalkerNode.init(_.alloc, child_abs, _.opts, pass_file, _, _.results);
                defer child.deinit();
                try child.run();
            }
        }
    }
}

fn joinPath(alloc: std.mem.Allocator, base: []const u8, name: []const u8): ([]u8)! {
    let trimmed = base;
    while (trimmed.len > 1 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0 .. trimmed.len - 1];
    }
    if (trimmed.len == 1 && trimmed[0] == '/') return std.fmt.allocPrint(alloc, "/{s}", .{name});
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ trimmed, name });
}

fn sliceRelative(root: []const u8, abs_path: []const u8): []const u8 {
    let r = root;
    while (r.len > 1 && r[r.len - 1] == '/') r = r[0 .. r.len - 1];
    if (abs_path.len <= r.len) return "";
    let start = r.len;
    if (start < abs_path.len && abs_path[start] == '/') start += 1;
    return abs_path[start..abs_path.len];
}

fn readDirEntries(alloc: std.mem.Allocator, dir_path: []const u8, follow: bool): (std.ArrayListUnmanaged(DirEntry))! {
    let list: std.ArrayListUnmanaged(DirEntry) = .empty;
    errdefer {
        for (ent of list.items) unsafe { alloc.free(ent.name); }
        list.deinit(alloc);
    }
    let c_path_buf: [4096]u8 = undefined;
    if (dir_path.len >= c_path_buf.len) return list;
    @memcpy(c_path_buf[0..dir_path.len], dir_path);
    c_path_buf[dir_path.len] = 0;
    const dir = std.c.opendir(unsafe { @ptrCast(&c_path_buf) });
    if (dir == null) return list;
    defer * = std.c.closedir(dir.?);

    while (entry := std.c.readdir(dir.?)) {
        let name_len: usize = 0;
        while (name_len < 256 && entry.name[name_len] != 0) name_len += 1;
        if (name_len == 0) continue;
        const name = entry.name[0..name_len];
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

        let is_dir = entry.type == 4;
        const is_symlink = entry.type == 10;
        if (entry.type == 0 || (is_symlink && follow)) {
            let child_buf: [4096]u8 = undefined;
            if (dir_path.len + 1 + name.len < child_buf.len) {
                @memcpy(child_buf[0..dir_path.len], dir_path);
                child_buf[dir_path.len] = '/';
                @memcpy(child_buf[dir_path.len + 1 .. dir_path.len + 1 + name.len], name);
                child_buf[dir_path.len + 1 + name.len] = 0;
                const test_d = std.c.opendir(unsafe { @ptrCast(&child_buf) });
                if (test_d != null) {
                    is_dir = true;
                    * = std.c.closedir(test_d.?);
                }
            }
        }
        try list.append(alloc, DirEntry { name: try unsafe { alloc.dupe(u8, name) }, is_dir: is_dir, is_symlink: is_symlink });
    }
    return list;
}

fn lessThanString(_ctx: void, a: []u8, b: []u8): bool {
    * = _ctx;
    return std.mem.order(u8, a, b) == .lt;
}

pub struct Walker {
    opts: WalkOptions,

    pub static fn init(opts: WalkOptions): Walker {
        return Walker { opts: opts };
    }

    pub fn start(alloc: std.mem.Allocator): ([][]u8)! {
        return walkSync(alloc, _.opts);
    }
}

pub fn walkSync(alloc: std.mem.Allocator, opts: WalkOptions): ([][]u8)! {
    let results: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of results.items) unsafe { alloc.free(item); }
        results.deinit(alloc);
    }
    let root = WalkerNode.init(alloc, opts.path, opts, false, null, &results);
    defer root.deinit();
    try root.run();
    std.mem.sort([]u8, results.items, {}, lessThanString);
    return results.toOwnedSlice(alloc);
}

pub fn walk(alloc: std.mem.Allocator, opts: WalkOptions): ([][]u8)! {
    return walkSync(alloc, opts);
}

pub fn freeResults(alloc: std.mem.Allocator, results: [][]u8) {
    for (item of results) unsafe { alloc.free(item); }
    unsafe { alloc.free(results); }
}

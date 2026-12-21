// DependencyPlugin, dependencyExtractor, and FileDataPlugin for metro-file-map@0.88.1
// (ports of DependencyPlugin.js, dependencyExtractor.js, dependencies/worker.js, FileDataPlugin.js).

const std = @import("std");
import { DEPENDENCY_DELIM, FileEntry, FileMetaData } from "./constants.cp";
import { sortStrings } from "./pathUtils.cp";
import { extractDependenciesPacked } from "./fileProcessor.cp";

/// Extract unique dependency specifiers from JS/TS source code (port of `dependencyExtractor.js`).
/// Recognizes `require(...)`, `require.resolve(...)`, `import ... from ...`, `export ... from ...`,
/// dynamic `import(...)`, `jest.requireActual(...)`, and `jest.requireMock(...)`.
pub fn extractDependencies(allocator: std.mem.Allocator, code: []const u8): ([][]u8)! {
    const packed_str = try extractDependenciesPacked(allocator, code);
    defer { unsafe { allocator.free(packed_str); } }

    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    if (packed_str.len == 0) return out.toOwnedSlice(allocator);

    let it = std.mem.splitScalar(u8, packed_str, DEPENDENCY_DELIM);
    while (seg := it.next()) {
        if (seg.len > 0) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, seg) });
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Unpack a NUL-delimited dependency string from `FileMetaData.dependencies` into a slice of strings.
pub fn unpackDependencies(allocator: std.mem.Allocator, packed_deps: []const u8): ([][]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(allocator);
    if (packed_deps.len == 0) return out.toOwnedSlice(allocator);
    let it = std.mem.splitScalar(u8, packed_deps, DEPENDENCY_DELIM);
    while (seg := it.next()) {
        if (seg.len > 0) try out.append(allocator, seg);
    }
    return out.toOwnedSlice(allocator);
}

/// Tracks per-file dependency lists and reverse-dependency queries (port of `DependencyPlugin.js`).
pub struct DependencyPlugin {
    pub allocator: std.mem.Allocator = undefined;
    pub deps_by_file: std.StringHashMap([]const u8) = undefined;
    pub owned_strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub static fn init(allocator: std.mem.Allocator): DependencyPlugin {
        return DependencyPlugin{
            allocator: allocator,
            deps_by_file: std.StringHashMap([]const u8).init(allocator),
            owned_strings: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.deps_by_file.deinit();
        for (s of _.owned_strings.items) unsafe { _.allocator.free(s); }
        _.owned_strings.deinit(_.allocator);
    }

    fn intern(*_, s: []const u8): ([]const u8)! {
        const dup = try unsafe { _.allocator.dupe(u8, s) };
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    pub fn initialize(*_, entries: []const FileEntry)! {
        for (e of entries) {
            try _.onChanged(e.path, e.meta);
        }
    }

    pub fn onChanged(*_, normal_path: []const u8, meta: FileMetaData)! {
        if (meta.dependencies.len == 0) {
            * = _.deps_by_file.remove(normal_path);
            return;
        }
        const kp = try _.intern(normal_path);
        const kd = try _.intern(meta.dependencies);
        try _.deps_by_file.put(kp, kd);
    }

    pub fn onRemovedFile(*_, normal_path: []const u8) {
        * = _.deps_by_file.remove(normal_path);
    }

    pub fn getDependencies(allocator: std.mem.Allocator, normal_path: []const u8): ([][]const u8)! {
        const packed_str = _.deps_by_file.get(normal_path) orelse return unsafe { allocator.alloc([]const u8, 0) };
        return unpackDependencies(allocator, packed_str);
    }

    /// Return all files that directly depend on `target_specifier`.
    pub fn getDependents(allocator: std.mem.Allocator, target_specifier: []const u8): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.deps_by_file.iterator();
        while (kv := it.next()) {
            let dit = std.mem.splitScalar(u8, kv.value_ptr.*, DEPENDENCY_DELIM);
            while (seg := dit.next()) {
                if (std.mem.eql(u8, seg, target_specifier)) {
                    try out.append(allocator, kv.key_ptr.*);
                    break;
                }
            }
        }
        sortStrings(out.items);
        return out.toOwnedSlice(allocator);
    }

    pub fn trackedFileCount(): usize {
        return _.deps_by_file.count();
    }
}

/// Generic per-file key-value metadata plugin (port of `src/plugins/FileDataPlugin.js`).
pub struct FileDataPlugin {
    pub allocator: std.mem.Allocator = undefined;
    pub name: []const u8 = "file-data",
    pub data: std.StringHashMap([]const u8) = undefined;
    pub owned_strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub static fn init(allocator: std.mem.Allocator, name: []const u8): FileDataPlugin {
        return FileDataPlugin{
            allocator: allocator,
            name: name,
            data: std.StringHashMap([]const u8).init(allocator),
            owned_strings: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit();
        for (s of _.owned_strings.items) unsafe { _.allocator.free(s); }
        _.owned_strings.deinit(_.allocator);
    }

    fn intern(*_, s: []const u8): ([]const u8)! {
        const dup = try unsafe { _.allocator.dupe(u8, s) };
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    pub fn set(*_, normal_path: []const u8, payload: []const u8)! {
        const kp = try _.intern(normal_path);
        const kv = try _.intern(payload);
        try _.data.put(kp, kv);
    }

    pub fn get(normal_path: []const u8): ([]const u8)? {
        return _.data.get(normal_path);
    }

    pub fn remove(*_, normal_path: []const u8) {
        * = _.data.remove(normal_path);
    }

    pub fn count(): usize {
        return _.data.count();
    }
}

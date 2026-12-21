// MockPlugin and getMockName for metro-file-map@0.88.1
// (ports of src/plugins/MockPlugin.js and src/plugins/mocks/getMockName.js).

const std = @import("std");
import { FileEntry, FileMetaData } from "./constants.cp";
import { normalizePathSeparatorsToPosix, sortStrings } from "./pathUtils.cp";

pub const MOCKS_DIR_SEGMENT: []const u8 = "/__mocks__/";
pub const MOCKS_DIR_PREFIX: []const u8 = "__mocks__/";

/// Derive the canonical mock module name from a path inside a `__mocks__/` directory
/// (exact port of `src/plugins/mocks/getMockName.js`).
/// Example: `src/__mocks__/fs.js` -> `"fs"`, `src/__mocks__/@scope/pkg.ts` -> `"@scope/pkg"`.
pub fn getMockName(allocator: std.mem.Allocator, file_path: []const u8): ([]u8)?! {
    const posix = try normalizePathSeparatorsToPosix(allocator, file_path);
    defer { unsafe { allocator.free(posix); } }

    let after_mocks: []const u8 = "";
    if (idx := std.mem.lastIndexOf(u8, posix, MOCKS_DIR_SEGMENT)) {
        after_mocks = posix[idx + MOCKS_DIR_SEGMENT.len ..];
    } else if (std.mem.startsWith(u8, posix, MOCKS_DIR_PREFIX)) {
        after_mocks = posix[MOCKS_DIR_PREFIX.len ..];
    } else {
        return null;
    }

    if (after_mocks.len == 0) return null;

    // Strip file extension (last '.' after last '/')
    const last_slash = std.mem.lastIndexOfScalar(u8, after_mocks, '/');
    const last_dot = std.mem.lastIndexOfScalar(u8, after_mocks, '.');
    let stripped = after_mocks;
    if (ld := last_dot) {
        let after_slash = ld > 0;
        if (ls := last_slash) {
            after_slash = ld > ls + 1;
        }
        if (after_slash) {
            stripped = after_mocks[0..ld];
        }
    }
    if (stripped.len == 0) return null;
    return try unsafe { allocator.dupe(u8, stripped) };
}

pub struct DuplicateMockEntry {
    pub mock_name: []const u8 = "";
    pub existing_path: []const u8 = "";
    pub duplicate_path: []const u8 = "";
}

pub struct MockPluginOptions {
    pub root_dir: []const u8 = "/",
    pub mocks_pattern: []const u8 = "__mocks__",
    pub throw_on_module_collision: bool = false,
}

pub struct MockPlugin {
    pub allocator: std.mem.Allocator = undefined;
    pub options: MockPluginOptions = MockPluginOptions{},
    pub mocks: std.StringHashMap([]const u8) = undefined;
    pub path_to_mock: std.StringHashMap([]const u8) = undefined;
    pub duplicates: std.ArrayList(DuplicateMockEntry) = std.ArrayList(DuplicateMockEntry).empty;
    pub owned_strings: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub static fn init(allocator: std.mem.Allocator, options: MockPluginOptions): MockPlugin {
        return MockPlugin{
            allocator: allocator,
            options: options,
            mocks: std.StringHashMap([]const u8).init(allocator),
            path_to_mock: std.StringHashMap([]const u8).init(allocator),
            duplicates: std.ArrayList(DuplicateMockEntry).empty,
            owned_strings: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.mocks.deinit();
        _.path_to_mock.deinit();
        _.duplicates.deinit(_.allocator);
        for (s of _.owned_strings.items) unsafe { _.allocator.free(s); }
        _.owned_strings.deinit(_.allocator);
    }

    fn intern(*_, s: []const u8): ([]const u8)! {
        const dup = try unsafe { _.allocator.dupe(u8, s) };
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    pub fn isMockPath(normal_path: []const u8): bool {
        if (_.options.mocks_pattern.len == 0) return false;
        return std.mem.indexOf(u8, normal_path, _.options.mocks_pattern) != null;
    }

    pub fn initialize(*_, entries: []const FileEntry)! {
        for (e of entries) {
            try _.onChanged(e.path, e.meta);
        }
    }

    pub fn onChanged(*_, normal_path: []const u8, meta: FileMetaData)! {
        * = meta;
        if (!_.isMockPath(normal_path)) return;
        const mock_opt = try getMockName(_.allocator, normal_path);
        const mock_owned = mock_opt orelse return;
        defer { unsafe { _.allocator.free(mock_owned); } }

        const key_path = try _.intern(normal_path);
        const key_name = try _.intern(mock_owned);

        if (existing := _.mocks.get(key_name)) {
            if (!std.mem.eql(u8, existing, key_path)) {
                try _.duplicates.append(_.allocator, DuplicateMockEntry{
                    mock_name: key_name,
                    existing_path: existing,
                    duplicate_path: key_path,
                });
            }
        }
        try _.mocks.put(key_name, key_path);
        try _.path_to_mock.put(key_path, key_name);
    }

    pub fn onRemovedFile(*_, normal_path: []const u8) {
        if (kv := _.path_to_mock.fetchRemove(normal_path)) {
            const mock_name = kv.value;
            if (cur := _.mocks.get(mock_name)) {
                if (std.mem.eql(u8, cur, normal_path)) {
                    * = _.mocks.remove(mock_name);
                }
            }
        }
    }

    pub fn getMockModule(name: []const u8): ([]const u8)? {
        return _.mocks.get(name);
    }

    pub fn hasMock(name: []const u8): bool {
        return _.mocks.contains(name);
    }

    pub fn mockCount(): usize {
        return _.mocks.count();
    }

    pub fn getAllMockNames(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        let it = _.mocks.keyIterator();
        while (k := it.next()) {
            try out.append(allocator, k.*);
        }
        sortStrings(out.items);
        return out.toOwnedSlice(allocator);
    }

    pub fn getDuplicateWarnings(): []const DuplicateMockEntry {
        return _.duplicates.items;
    }
}

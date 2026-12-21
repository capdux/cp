// Source: npm/joycon@3.1.1 (https://github.com/egoist/joycon, MIT) | Upstream LOC: 286 -> CP LOC: 304 (106.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

pub const JoyConError = error {
    EmptyFiles,
    FileReadFailed,
    InvalidJson,
    PathTooLong,
};

pub const LoaderFn = *const fn (std.mem.Allocator, []const u8) anyerror![]u8;
pub const MatchFn = *const fn ([]const u8) bool;

pub struct Loader {
    pub name: []const u8,
    pub ext: ([]const u8)? = null,
    pub match_fn: MatchFn? = null,
    pub load_fn: LoaderFn,

    pub fn matches(filepath: []const u8): bool {
        if (_.match_fn != null) return _.match_fn.?(filepath);
        if (_.ext != null) {
            const e = std.fs.path.extension(filepath);
            return eqIgnoreCase(e, _.ext.?);
        }
        return false;
    }
}

pub struct JoyConOptions {
    pub files: []const []const u8 = &.{},
    pub cwd: ([]const u8)? = null,
    pub stop_dir: ([]const u8)? = null,
    pub package_key: ([]const u8)? = null,
    pub use_cache: bool = true,
}

pub struct NormalizedOptions {
    pub files: []const []const u8,
    pub cwd: []u8,
    pub stop_dir: []u8,
    pub package_key: ([]const u8)?,
    pub use_cache: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.cwd); }
        unsafe { alloc.free(_.stop_dir); }
    }
}

pub struct LoadResult {
    pub path: ([]u8)? = null,
    pub data: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path != null) unsafe { alloc.free(_.path.?); }
        if (_.data != null) unsafe { alloc.free(_.data.?); }
        _.path = null;
        _.data = null;
    }
}

pub fn pathExistsSync(filepath: []const u8): bool {
    if (filepath.len == 0 || filepath.len >= 4096) return false;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..filepath.len], filepath);
    buf[filepath.len] = 0;
    const path_z: [*:0]const u8 = buf[0..filepath.len :0].ptr;
    return std.c.access(path_z, 0) == 0;
}

pub fn readFileSync(alloc: std.mem.Allocator, filepath: []const u8): ![]u8 {
    if (filepath.len == 0 || filepath.len >= 4096) return JoyConError.PathTooLong;
    let path_buf: [4096]u8 = undefined;
    @memcpy(path_buf[0..filepath.len], filepath);
    path_buf[filepath.len] = 0;
    const path_z: [*:0]const u8 = path_buf[0..filepath.len :0].ptr;
    const z_flags = std.c.O{ .ACCMODE = .RDONLY, .CLOEXEC = true };
    const fd = std.c.open(path_z, z_flags, @as(std.c.mode_t, 0));
    if (fd < 0) return JoyConError.FileReadFailed;
    defer { * = std.c.close(fd); }

    let out = OwnedBytes.init(alloc);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &chunk, chunk.len);
        if (n < 0) return JoyConError.FileReadFailed;
        if (n == 0) break;
        try out.appendSlice(chunk[0..(n as usize)]);
    }
    return try out.toOwnedSlice();
}

fn extractPackageKeyJson(alloc: std.mem.Allocator, raw_json: []const u8, key: []const u8): !([]u8)? {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, raw_json, .{}) catch {
        return JoyConError.InvalidJson;
    };
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const val = parsed.value.object.get(key) orelse return null;
    return try std.json.Stringify.valueAlloc(alloc, val, .{});
}

fn getRootPath(alloc: std.mem.Allocator, p: []const u8): ![]u8 {
    if (p.len >= 2 && p[1] == ':') {
        return try unsafe { alloc.dupe(u8, p[0..2]) };
    }
    return try unsafe { alloc.dupe(u8, "/") };
}

pub struct JoyCon {
    pub allocator: std.mem.Allocator,
    pub options: JoyConOptions,
    pub exists_cache: std.StringHashMapUnmanaged(bool),
    pub package_json_cache: std.StringHashMapUnmanaged([]u8),
    pub load_cache: std.StringHashMapUnmanaged([]u8),
    pub loaders: std.ArrayListUnmanaged(Loader),

    pub static fn init(allocator: std.mem.Allocator, options: JoyConOptions): JoyCon {
        return JoyCon {
            allocator: allocator,
            options: options,
            exists_cache: .{},
            package_json_cache: .{},
            load_cache: .{},
            loaders: .empty,
        };
    }

    pub fn deinit(*_) {
        _.clearCache();
        _.exists_cache.deinit(_.allocator);
        _.package_json_cache.deinit(_.allocator);
        _.load_cache.deinit(_.allocator);
        _.loaders.deinit(_.allocator);
    }

    pub fn addLoader(*_, loader: Loader): !void {
        try _.loaders.append(_.allocator, loader);
    }

    pub fn removeLoader(*_, name: []const u8) {
        if (name.len == 0) return;
        let i: usize = 0;
        while (i < _.loaders.items.len) {
            if (std.mem.eql(u8, _.loaders.items[i].name, name)) {
                * = _.loaders.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn findLoader(filepath: []const u8): Loader? {
        for (i of 0.._.loaders.items.len) {
            if (_.loaders.items[i].matches(filepath)) {
                return _.loaders.items[i];
            }
        }
        return null;
    }

    pub fn clearCache(*_) {
        let it1 = _.exists_cache.keyIterator();
        while (k := it1.next()) unsafe { _.allocator.free(k.*); }
        _.exists_cache.clearRetainingCapacity();

        let it2 = _.package_json_cache.iterator();
        while (entry := it2.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            unsafe { _.allocator.free(entry.value_ptr.*); }
        }
        _.package_json_cache.clearRetainingCapacity();

        let it3 = _.load_cache.iterator();
        while (entry := it3.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            unsafe { _.allocator.free(entry.value_ptr.*); }
        }
        _.load_cache.clearRetainingCapacity();
    }

    pub fn normalizeOptions(override: JoyConOptions): !NormalizedOptions {
        const files = if (override.files.len > 0) override.files else _.options.files;
        if (files.len == 0) return JoyConError.EmptyFiles;

        const raw_cwd = if (override.cwd != null) override.cwd.? else (if (_.options.cwd != null) _.options.cwd.? else ".");
        const cwd_parts: [1][]const u8 = [raw_cwd];
        const cwd = try std.fs.path.resolve(_.allocator, &cwd_parts);
        errdefer { unsafe { _.allocator.free(cwd); } }

        const raw_stop = if (override.stop_dir != null) override.stop_dir else _.options.stop_dir;
        const stop_dir = if (raw_stop != null) blk: {
            const stop_parts: [1][]const u8 = [raw_stop.?];
            break :blk try std.fs.path.resolve(_.allocator, &stop_parts);
        } else try getRootPath(_.allocator, cwd);

        const pkg_key = if (override.package_key != null) override.package_key else _.options.package_key;
        const use_cache = override.use_cache && _.options.use_cache;

        return NormalizedOptions {
            files: files,
            cwd: cwd,
            stop_dir: stop_dir,
            package_key: pkg_key,
            use_cache: use_cache,
        };
    }

    fn recursivelyResolveSync(*_, cur_dir: []const u8, opts: NormalizedOptions): !([]u8)? {
        if (std.mem.eql(u8, cur_dir, opts.stop_dir) || std.mem.eql(u8, std.fs.path.basename(cur_dir), "node_modules")) {
            return null;
        }

        for (i of 0..opts.files.len) {
            const parts: [2][]const u8 = [cur_dir, opts.files[i]];
            const file = try std.fs.path.resolve(_.allocator, &parts);
            let keep_file = false;
            defer { if (!keep_file) unsafe { _.allocator.free(file); } }

            let exists = false;
            if (opts.use_cache && _.exists_cache.contains(file)) {
                exists = _.exists_cache.get(file).?;
            } else {
                exists = pathExistsSync(file);
                if (opts.use_cache) {
                    const key_dup = try unsafe { _.allocator.dupe(u8, file) };
                    try _.exists_cache.put(_.allocator, key_dup, exists);
                }
            }

            if (exists) {
                const is_pkg = std.mem.eql(u8, std.fs.path.basename(file), "package.json");
                if (opts.package_key == null || !is_pkg) {
                    keep_file = true;
                    return file;
                }
                const raw = try readFileSync(_.allocator, file);
                defer { unsafe { _.allocator.free(raw); } }
                const extracted = try extractPackageKeyJson(_.allocator, raw, opts.package_key.?);
                if (extracted != null) {
                    if (old := _.package_json_cache.fetchRemove(file)) {
                        unsafe { _.allocator.free(old.key); }
                        unsafe { _.allocator.free(old.value); }
                    }
                    const kdup = try unsafe { _.allocator.dupe(u8, file) };
                    try _.package_json_cache.put(_.allocator, kdup, extracted.?);
                    keep_file = true;
                    return file;
                }
            }
        }

        const parent = std.fs.path.dirname(cur_dir) orelse return null;
        if (std.mem.eql(u8, parent, cur_dir)) return null;
        return try _.recursivelyResolveSync(parent, opts);
    }

    pub fn resolveSync(*_, override: JoyConOptions): !([]u8)? {
        let opts = try _.normalizeOptions(override);
        defer opts.deinit(_.allocator);
        return try _.recursivelyResolveSync(opts.cwd, opts);
    }

    pub fn resolve(*_, override: JoyConOptions): !([]u8)? {
        return try _.resolveSync(override);
    }

    pub fn loadSync(*_, override: JoyConOptions): !LoadResult {
        let opts = try _.normalizeOptions(override);
        defer opts.deinit(_.allocator);
        const filepath_opt = try _.recursivelyResolveSync(opts.cwd, opts);
        if (filepath_opt == null) return LoadResult {};
        const filepath = filepath_opt.?;

        if (opts.use_cache && _.load_cache.contains(filepath)) {
            const cached = _.load_cache.get(filepath).?;
            return LoadResult { path: filepath, data: try unsafe { _.allocator.dupe(u8, cached) } };
        }

        let data: []u8 = undefined;
        const custom = _.findLoader(filepath);
        if (custom != null) {
            data = try custom.?.load_fn(_.allocator, filepath);
        } else if (pkg_val := _.package_json_cache.get(filepath)) {
            data = try unsafe { _.allocator.dupe(u8, pkg_val) };
        } else {
            data = try readFileSync(_.allocator, filepath);
        }

        if (opts.use_cache) {
            const kdup = try unsafe { _.allocator.dupe(u8, filepath) };
            const vdup = try unsafe { _.allocator.dupe(u8, data) };
            try _.load_cache.put(_.allocator, kdup, vdup);
        }
        return LoadResult { path: filepath, data: data };
    }

    pub fn load(*_, override: JoyConOptions): !LoadResult {
        return try _.loadSync(override);
    }
}

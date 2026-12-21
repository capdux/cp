// DiskCacheManager and NoopCacheManager for metro-file-map@0.88.1
// (ports of src/cache/DiskCacheManager.js and src/cache/NoopCacheManager.js).

const std = @import("std");
import { FileMetaData, FileEntry, FileMapError } from "./constants.cp";
import { computeRootRelativeCacheKey, CacheKeyConfig } from "./pathUtils.cp";

pub struct CacheClockEntry {
    pub root: []const u8 = "";
    pub clock: []const u8 = "";
}

pub struct CacheSnapshot {
    pub version: u32 = 1;
    pub root_dir: []const u8 = "";
    pub clocks: []CacheClockEntry = &.{};
    pub files: []FileEntry = &.{};
}

pub struct DiskCacheManagerOptions {
    pub cache_directory: []const u8 = "/tmp",
    pub cache_file_prefix: []const u8 = "metro-file-map",
    pub root_dir: []const u8 = "/",
    pub key_config: CacheKeyConfig = CacheKeyConfig{},
}

fn appendEscapedJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8)! {
    try out.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            0 => try out.appendSlice(allocator, "\\u0000"),
            else => try out.append(allocator, ch),
        }
    }
    try out.append(allocator, '"');
}

/// Serialize a CacheSnapshot into compact JSON.
pub fn serializeSnapshot(allocator: std.mem.Allocator, snap: CacheSnapshot): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const hdr = try std.fmt.allocPrint(allocator, "{{\"version\":{d},\"rootDir\":", .{snap.version});
    defer { unsafe { allocator.free(hdr); } }
    try out.appendSlice(allocator, hdr);
    try appendEscapedJson(allocator, &out, snap.root_dir);

    try out.appendSlice(allocator, ",\"clocks\":[");
    let i: usize = 0;
    while (i < snap.clocks.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        try out.appendSlice(allocator, "{\"root\":");
        try appendEscapedJson(allocator, &out, snap.clocks[i].root);
        try out.appendSlice(allocator, ",\"clock\":");
        try appendEscapedJson(allocator, &out, snap.clocks[i].clock);
        try out.append(allocator, '}');
    }

    try out.appendSlice(allocator, "],\"files\":[");
    i = 0;
    while (i < snap.files.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        const f = snap.files[i];
        try out.appendSlice(allocator, "{\"p\":");
        try appendEscapedJson(allocator, &out, f.path);
        try out.appendSlice(allocator, ",\"id\":");
        try appendEscapedJson(allocator, &out, f.meta.id);
        const nums = try std.fmt.allocPrint(
            allocator,
            ",\"m\":{d},\"s\":{d},\"v\":{}",
            .{ f.meta.mtime, f.meta.size, f.meta.visited },
        );
        defer { unsafe { allocator.free(nums); } }
        try out.appendSlice(allocator, nums);
        if (f.meta.dependencies.len > 0) {
            try out.appendSlice(allocator, ",\"d\":");
            try appendEscapedJson(allocator, &out, f.meta.dependencies);
        }
        if (sha := f.meta.sha1) {
            try out.appendSlice(allocator, ",\"h\":");
            try appendEscapedJson(allocator, &out, sha);
        }
        if (sym := f.meta.symlink_target) {
            try out.appendSlice(allocator, ",\"l\":");
            try appendEscapedJson(allocator, &out, sym);
        }
        try out.append(allocator, '}');
    }
    try out.appendSlice(allocator, "]}");
    return out.toOwnedSlice(allocator);
}

/// Deserialize a CacheSnapshot from JSON produced by `serializeSnapshot`.
pub fn deserializeSnapshot(allocator: std.mem.Allocator, json_bytes: []const u8): CacheSnapshot! {
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, json_bytes, .{}) catch return FileMapError.CacheCorrupted;
    defer parsed.deinit();

    if (parsed.value != .object) return FileMapError.CacheCorrupted;
    const obj = parsed.value.object;

    let version: u32 = 1;
    if (v := obj.get("version")) {
        if (v == .integer) version = @intCast(v.integer);
    }
    let root_dir: []u8 = try unsafe { allocator.dupe(u8, "") };
    if (rd := obj.get("rootDir")) {
        if (rd == .string) {
            unsafe { allocator.free(root_dir); }
            root_dir = try unsafe { allocator.dupe(u8, rd.string) };
        }
    }

    let clocks = std.ArrayList(CacheClockEntry).empty;
    if (clks := obj.get("clocks")) {
        if (clks == .array) {
            for (item of clks.array.items) {
                if (item != .object) continue;
                const r_val = item.object.get("root") orelse continue;
                const c_val = item.object.get("clock") orelse continue;
                if (r_val == .string && c_val == .string) {
                    try clocks.append(allocator, CacheClockEntry{
                        root: try unsafe { allocator.dupe(u8, r_val.string) },
                        clock: try unsafe { allocator.dupe(u8, c_val.string) },
                    });
                }
            }
        }
    }

    let files = std.ArrayList(FileEntry).empty;
    if (fls := obj.get("files")) {
        if (fls == .array) {
            for (item of fls.array.items) {
                if (item != .object) continue;
                const p_val = item.object.get("p") orelse continue;
                if (p_val != .string) continue;
                let meta = FileMetaData{};
                if (id_v := item.object.get("id")) {
                    if (id_v == .string) meta.id = try unsafe { allocator.dupe(u8, id_v.string) };
                }
                if (m_v := item.object.get("m")) {
                    if (m_v == .integer) meta.mtime = m_v.integer;
                }
                if (s_v := item.object.get("s")) {
                    if (s_v == .integer && s_v.integer >= 0) meta.size = @intCast(s_v.integer);
                }
                if (v_v := item.object.get("v")) {
                    if (v_v == .bool) meta.visited = v_v.bool;
                }
                if (d_v := item.object.get("d")) {
                    if (d_v == .string) meta.dependencies = try unsafe { allocator.dupe(u8, d_v.string) };
                }
                if (h_v := item.object.get("h")) {
                    if (h_v == .string) meta.sha1 = try unsafe { allocator.dupe(u8, h_v.string) };
                }
                if (l_v := item.object.get("l")) {
                    if (l_v == .string) meta.symlink_target = try unsafe { allocator.dupe(u8, l_v.string) };
                }
                try files.append(allocator, FileEntry{
                    path: try unsafe { allocator.dupe(u8, p_val.string) },
                    meta: meta,
                });
            }
        }
    }

    return CacheSnapshot{
        version: version,
        root_dir: root_dir,
        clocks: try clocks.toOwnedSlice(allocator),
        files: try files.toOwnedSlice(allocator),
    };
}

/// Persistent disk cache manager storing serialized TreeFS snapshots (port of `DiskCacheManager.js`).
pub struct DiskCacheManager {
    pub cache_path: []u8 = &.{};

    pub static fn init(allocator: std.mem.Allocator, opts: DiskCacheManagerOptions): DiskCacheManager! {
        const hash = try computeRootRelativeCacheKey(allocator, opts.root_dir, opts.key_config);
        defer { unsafe { allocator.free(hash); } }
        const path = try std.fmt.allocPrint(
            allocator,
            "{s}/{s}-{s}.json",
            .{ opts.cache_directory, opts.cache_file_prefix, hash },
        );
        return DiskCacheManager{ cache_path: path };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cache_path.len > 0) unsafe { allocator.free(_.cache_path); }
    }

    pub fn getCacheFilePath(): []const u8 {
        return _.cache_path;
    }

    pub fn read(allocator: std.mem.Allocator): CacheSnapshot?! {
        const io = std.Io.Threaded.global_single_threaded.io();
        const bytes = std.Io.Dir.readFileAlloc(.cwd(), io, _.cache_path, allocator, @enumFromInt(64 * 1024 * 1024)) catch return null;
        defer { unsafe { allocator.free(bytes); } }
        const snap = deserializeSnapshot(allocator, bytes) catch return null;
        return snap;
    }

    pub fn write(allocator: std.mem.Allocator, snap: CacheSnapshot)! {
        const io = std.Io.Threaded.global_single_threaded.io();
        const json_bytes = try serializeSnapshot(allocator, snap);
        defer { unsafe { allocator.free(json_bytes); } }
        const file = try std.Io.Dir.createFile(.cwd(), io, _.cache_path, .{ .truncate = true });
        defer file.close(io);
        try file.writeStreamingAll(io, json_bytes);
    }

    pub fn clear() {
        const io = std.Io.Threaded.global_single_threaded.io();
        std.Io.Dir.deleteFile(.cwd(), io, _.cache_path) catch {};
    }
}

/// No-op cache manager for testing or `--reset-cache` runs (port of `NoopCacheManager.js`).
pub struct NoopCacheManager {
    pub reads: usize = 0;
    pub writes: usize = 0;

    pub static fn init(): NoopCacheManager {
        return NoopCacheManager{};
    }

    pub fn read(*_): CacheSnapshot? {
        _.reads += 1;
        return null;
    }

    pub fn write(*_, snap: CacheSnapshot) {
        * = snap;
        _.writes += 1;
    }
}

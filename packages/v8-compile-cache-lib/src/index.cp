// Source: npm/v8-compile-cache-lib@3.0.1 (https://github.com/cspotcode/v8-compile-cache-lib, MIT) | Upstream LOC: 391 -> CP LOC: 441 (112.8%)
import { exists, isDirectory, readFileSync, writeFileSync, remove, mkdir } from "cap:fs";
import { sha1 } from "cap:crypto";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct BlobRange {
    pub invalidationKey: []const u8,
    pub start: usize,
    pub end: usize,
}

pub struct DumpResult {
    pub blob: []u8,
    pub mapJson: []u8,
}

pub struct FileSystemBlobStore {
    pub allocator: std.mem.Allocator,
    pub blobFilename: []u8,
    pub mapFilename: []u8,
    pub lockFilename: []u8,
    pub directory: []u8,
    pub storedBlob: []u8,
    pub storedMap: std.StringHashMap(BlobRange),
    pub memoryBlobs: std.StringHashMap([]u8),
    pub invalidationKeys: std.StringHashMap([]u8),
    pub dirty: bool,

    pub static fn init(allocator: std.mem.Allocator, directory: []const u8, prefix: ([]const u8)?): !FileSystemBlobStore {
        let nameBuf = OwnedBytes.init(allocator);
        if (p := prefix) {
            if (p.len > 0) {
                const withDot = try std.fmt.allocPrint(allocator, "{s}.", .{p});
                defer { unsafe { allocator.free(withDot); } }
                const esc = try slashEscape(allocator, withDot);
                defer { unsafe { allocator.free(esc); } }
                try nameBuf.appendSlice(esc);
            }
        }
        const blobName = try std.fmt.allocPrint(allocator, "{s}/{s}BLOB", .{ directory, nameBuf.items });
        const mapName = try std.fmt.allocPrint(allocator, "{s}/{s}MAP", .{ directory, nameBuf.items });
        const lockName = try std.fmt.allocPrint(allocator, "{s}/{s}LOCK", .{ directory, nameBuf.items });
        const dirCopy = try unsafe { allocator.dupe(u8, directory) };
        let store = FileSystemBlobStore {
            allocator: allocator,
            blobFilename: blobName,
            mapFilename: mapName,
            lockFilename: lockName,
            directory: dirCopy,
            storedBlob: try unsafe { allocator.alloc(u8, 0) },
            storedMap: std.StringHashMap(BlobRange).init(allocator),
            memoryBlobs: std.StringHashMap([]u8).init(allocator),
            invalidationKeys: std.StringHashMap([]u8).init(allocator),
            dirty: false,
        };
        store.load();
        return store;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.blobFilename); }
        unsafe { _.allocator.free(_.mapFilename); }
        unsafe { _.allocator.free(_.lockFilename); }
        unsafe { _.allocator.free(_.directory); }
        unsafe { _.allocator.free(_.storedBlob); }
        let itS = _.storedMap.iterator();
        while (e := itS.next()) {
            unsafe { _.allocator.free(e.key_ptr.*); }
            unsafe { _.allocator.free(e.value_ptr.invalidationKey); }
        }
        _.storedMap.deinit();
        let itM = _.memoryBlobs.iterator();
        while (e := itM.next()) {
            unsafe { _.allocator.free(e.key_ptr.*); }
            unsafe { _.allocator.free(e.value_ptr.*); }
        }
        _.memoryBlobs.deinit();
        let itK = _.invalidationKeys.iterator();
        while (e := itK.next()) {
            unsafe { _.allocator.free(e.key_ptr.*); }
            unsafe { _.allocator.free(e.value_ptr.*); }
        }
        _.invalidationKeys.deinit();
    }

    pub fn has(key: []const u8, invalidationKey: []const u8): bool {
        if (_.memoryBlobs.contains(key)) {
            if (k := _.invalidationKeys.get(key)) {
                return std.mem.eql(u8, k, invalidationKey);
            }
            return false;
        } else if (m := _.storedMap.get(key)) {
            return std.mem.eql(u8, m.invalidationKey, invalidationKey);
        }
        return false;
    }

    pub fn get(key: []const u8, invalidationKey: []const u8): ([]const u8)? {
        if (buf := _.memoryBlobs.get(key)) {
            if (k := _.invalidationKeys.get(key)) {
                if (std.mem.eql(u8, k, invalidationKey)) return buf;
            }
        } else if (m := _.storedMap.get(key)) {
            if (std.mem.eql(u8, m.invalidationKey, invalidationKey)) {
                if (m.end <= _.storedBlob.len && m.start <= m.end) {
                    return _.storedBlob[m.start..m.end];
                }
            }
        }
        return null;
    }

    pub fn set(*_, key: []const u8, invalidationKey: []const u8, buffer: []const u8): !void {
        if (old := _.memoryBlobs.fetchRemove(key)) {
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        if (old := _.invalidationKeys.fetchRemove(key)) {
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        const k1 = try unsafe { _.allocator.dupe(u8, key) };
        const k2 = try unsafe { _.allocator.dupe(u8, key) };
        const inv = try unsafe { _.allocator.dupe(u8, invalidationKey) };
        const buf = try unsafe { _.allocator.dupe(u8, buffer) };
        try _.invalidationKeys.put(k1, inv);
        try _.memoryBlobs.put(k2, buf);
        _.dirty = true;
    }

    pub fn delete(*_, key: []const u8) {
        if (old := _.memoryBlobs.fetchRemove(key)) {
            _.dirty = true;
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        if (old := _.invalidationKeys.fetchRemove(key)) {
            _.dirty = true;
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value); }
        }
        if (old := _.storedMap.fetchRemove(key)) {
            _.dirty = true;
            unsafe { _.allocator.free(old.key); }
            unsafe { _.allocator.free(old.value.invalidationKey); }
        }
    }

    pub fn isDirty(): bool {
        return _.dirty;
    }

    pub fn save(*_): !bool {
        const dump = try _.getDump();
        defer { unsafe { _.allocator.free(dump.blob); } }
        defer { unsafe { _.allocator.free(dump.mapJson); } }

        mkdirpSync(_.directory) catch return false;
        if (exists(_.lockFilename)) return false;
        writeFileSync(_.lockFilename, "LOCK");
        defer remove(_.lockFilename);
        writeFileSync(_.blobFilename, dump.blob);
        writeFileSync(_.mapFilename, dump.mapJson);
        _.dirty = false;
        return true;
    }

    pub fn load(*_) {
        if (!exists(_.blobFilename) || !exists(_.mapFilename)) {
            _.dirty = false;
            return;
        }
        const blobSlice = readFileSync(_.blobFilename);
        const mapSlice = readFileSync(_.mapFilename);
        const blobData = unsafe { _.allocator.dupe(u8, blobSlice) } catch {
            _.dirty = false;
            return;
        };
        unsafe { _.allocator.free(_.storedBlob); }
        _.storedBlob = blobData;
        _.parseMapJson(mapSlice) catch {
            unsafe { _.allocator.free(_.storedBlob); }
            _.storedBlob = unsafe { _.allocator.alloc(u8, 0) } catch unreachable;
        };
        _.dirty = false;
    }

    fn parseMapJson(*_, raw: []const u8): !void {
        const parsed = try std.json.parseFromSlice(std.json.Value, _.allocator, raw, .{});
        defer parsed.deinit();
        if (parsed.value != .object) return;
        let it = parsed.value.object.iterator();
        while (entry := it.next()) {
            if (entry.value_ptr.* != .array) continue;
            const arr = entry.value_ptr.array.items;
            if (arr.len < 3) continue;
            if (arr[0] != .string || arr[1] != .integer || arr[2] != .integer) continue;
            const k = try unsafe { _.allocator.dupe(u8, entry.key_ptr.*) };
            const inv = try unsafe { _.allocator.dupe(u8, arr[0].string) };
            const start: usize = @intCast(arr[1].integer);
            const end: usize = @intCast(arr[2].integer);
            try _.storedMap.put(k, BlobRange { invalidationKey: inv, start: start, end: end });
        }
    }

    pub fn getDump(*_): !DumpResult {
        let blobBuf = OwnedBytes.init(_.allocator);
        let mapBuf = std.ArrayList(u8).empty;
        errdefer mapBuf.deinit(_.allocator);
        let seen = std.StringHashMap(bool).init(_.allocator);
        defer seen.deinit();

        try mapBuf.append(_.allocator, '{');
        let first = true;
        let offset: usize = 0;

        let itM = _.memoryBlobs.iterator();
        while (e := itM.next()) {
            const key = e.key_ptr.*;
            const buf = e.value_ptr.*;
            const inv = _.invalidationKeys.get(key) orelse "";
            if (!first) try mapBuf.append(_.allocator, ',');
            first = false;
            try appendJsonEntry(_.allocator, &mapBuf, key, inv, offset, offset + buf.len);
            try blobBuf.appendSlice(buf);
            offset += buf.len;
            try seen.put(key, true);
        }

        let itS = _.storedMap.iterator();
        while (e := itS.next()) {
            const key = e.key_ptr.*;
            if (seen.contains(key)) continue;
            const m = e.value_ptr.*;
            if (m.end > _.storedBlob.len || m.start > m.end) continue;
            const buf = _.storedBlob[m.start..m.end];
            if (!first) try mapBuf.append(_.allocator, ',');
            first = false;
            try appendJsonEntry(_.allocator, &mapBuf, key, m.invalidationKey, offset, offset + buf.len);
            try blobBuf.appendSlice(buf);
            offset += buf.len;
        }

        try mapBuf.append(_.allocator, '}');
        return DumpResult {
            blob: try blobBuf.toOwnedSlice(),
            mapJson: try mapBuf.toOwnedSlice(_.allocator),
        };
    }
}

fn appendJsonEntry(allocator: std.mem.Allocator, out: *std.ArrayList(u8), key: []const u8, inv: []const u8, start: usize, end: usize): !void {
    try appendJsonStr(allocator, out, key);
    try out.appendSlice(allocator, ":[");
    try appendJsonStr(allocator, out, inv);
    const tail = try std.fmt.allocPrint(allocator, ",{d},{d}]", .{ start, end });
    defer { unsafe { allocator.free(tail); } }
    try out.appendSlice(allocator, tail);
}

fn appendJsonStr(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (c of s) {
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
}

pub struct CompileResult {
    pub wrapper: []u8,
    pub invalidationKey: []const u8,
    pub cacheHit: bool,
    pub cachedData: []const u8,
}

pub struct NativeCompileCache {
    pub cacheStore: (*FileSystemBlobStore)?,
    pub enabled: bool,

    pub static fn init(): NativeCompileCache {
        return NativeCompileCache { cacheStore: null, enabled: false };
    }

    pub fn setCacheStore(*_, store: *FileSystemBlobStore) {
        _.cacheStore = store;
    }

    pub fn install(*_) {
        _.enabled = true;
    }

    pub fn uninstall(*_) {
        _.enabled = false;
    }

    pub fn moduleCompile(*_, allocator: std.mem.Allocator, filename: []const u8, rawContent: []const u8): !CompileResult {
        const content = stripShebang(rawContent);
        const wrapper = try std.fmt.allocPrint(allocator, "(function (exports, require, module, __filename, __dirname) {{ {s}\n}});", .{content});
        const invKey = sha1(content);
        const invSlice = invKey;
        let hit = false;
        let cached: []const u8 = "";
        if (store := _.cacheStore) {
            if (buf := store.get(filename, invSlice)) {
                hit = true;
                cached = buf;
            } else {
                const synthesized = try std.fmt.allocPrint(allocator, "V8BC:{s}:{d}", .{ invSlice, wrapper.len });
                defer { unsafe { allocator.free(synthesized); } }
                try store.set(filename, invSlice, synthesized);
                cached = store.get(filename, invSlice) orelse "";
            }
        }
        return CompileResult {
            wrapper: wrapper,
            invalidationKey: invKey,
            cacheHit: hit,
            cachedData: cached,
        };
    }
}

pub fn stripShebang(content: []const u8): []const u8 {
    if (content.len >= 2 && content[0] == '#' && content[1] == '!') {
        if (content.len == 2) return "";
        let i: usize = 2;
        while (i < content.len) {
            if (content[i] == '\n' || content[i] == '\r') break;
            i += 1;
        }
        if (i == content.len) return "";
        return content[i..];
    }
    return content;
}

pub fn mkdirpSync(p: []const u8): !void {
    if (p.len == 0) return;
    if (exists(p) && isDirectory(p)) return;
    if (parent := std.fs.path.dirname(p)) {
        if (parent.len > 0 && !std.mem.eql(u8, parent, p)) {
            try mkdirpSync(parent);
        }
    }
    if (!exists(p)) mkdir(p);
}

pub fn slashEscape(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (c of str) {
        if (c == '\\') {
            try out.appendSlice("zB");
        } else if (c == ':') {
            try out.appendSlice("zC");
        } else if (c == '/') {
            try out.appendSlice("zS");
        } else if (c == 0) {
            try out.appendSlice("z0");
        } else if (c == 'z') {
            try out.appendSlice("zZ");
        } else {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

pub fn supportsCachedData(): bool {
    return true;
}

pub fn getCacheDir(allocator: std.mem.Allocator): ![]u8 {
    if (ptr := std.c.getenv("V8_COMPILE_CACHE_CACHE_DIR")) {
        const dir = std.mem.span(ptr);
        if (dir.len > 0) return try unsafe { allocator.dupe(u8, dir) };
    }
    const tmp = if (p := std.c.getenv("TMPDIR")) std.mem.span(p) else "/tmp";
    return try std.fmt.allocPrint(allocator, "{s}/v8-compile-cache/cp-v8", .{tmp});
}

pub fn getMainName(allocator: std.mem.Allocator): ![]u8 {
    return try unsafe { allocator.dupe(u8, ".") };
}

pub struct InstallOptions {
    pub cacheDir: ([]const u8)? = null,
    pub prefix: ([]const u8)? = null,
}

pub struct InstallHandle {
    pub store: FileSystemBlobStore,
    pub cache: NativeCompileCache,
    pub uninstalled: bool,

    pub fn uninstall(*_) {
        if (_.uninstalled) return;
        _.uninstalled = true;
        if (_.store.isDirty()) {
            * = _.store.save() catch false;
        }
        _.cache.uninstall();
    }

    pub fn deinit(*_) {
        _.uninstall();
        _.store.deinit();
    }
}

pub fn install(allocator: std.mem.Allocator, opts: InstallOptions): !InstallHandle? {
    if (ptr := std.c.getenv("DISABLE_V8_COMPILE_CACHE")) {
        if (std.mem.span(ptr).len > 0) return null;
    }
    if (!supportsCachedData()) return null;
    const cacheDir = if (d := opts.cacheDir) try unsafe { allocator.dupe(u8, d) } else try getCacheDir(allocator);
    defer { unsafe { allocator.free(cacheDir); } }
    const prefix = if (p := opts.prefix) try unsafe { allocator.dupe(u8, p) } else try getMainName(allocator);
    defer { unsafe { allocator.free(prefix); } }
    let handle = InstallHandle {
        store: try FileSystemBlobStore.init(allocator, cacheDir, prefix),
        cache: NativeCompileCache.init(),
        uninstalled: false,
    };
    handle.cache.install();
    return handle;
}

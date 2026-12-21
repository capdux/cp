// Source: npm/fs-monkey@1.1.0 (https://github.com/streamich/fs-monkey, Unlicense) | Upstream LOC: 346 -> CP LOC: 327 (94.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAbsolutePosix, resolvePosix } from "cap:path";
import { isAlpha } from "cap:ascii";

pub const FS_PROPS: [6][]const u8 = ["constants", "F_OK", "R_OK", "W_OK", "X_OK", "Stats"];
pub const FS_SYNC_METHODS: [39][]const u8 = [
    "renameSync", "ftruncateSync", "truncateSync", "chownSync", "fchownSync", "lchownSync",
    "chmodSync", "fchmodSync", "lchmodSync", "statSync", "lstatSync", "fstatSync",
    "linkSync", "symlinkSync", "readlinkSync", "realpathSync", "unlinkSync", "rmdirSync",
    "mkdirSync", "mkdirpSync", "readdirSync", "closeSync", "openSync", "utimesSync",
    "futimesSync", "fsyncSync", "writeSync", "readSync", "readFileSync", "writeFileSync",
    "appendFileSync", "existsSync", "accessSync", "fdatasyncSync", "mkdtempSync",
    "copyFileSync", "rmSync", "createReadStream", "createWriteStream",
];
pub const FS_ASYNC_METHODS: [40][]const u8 = [
    "rename", "ftruncate", "truncate", "chown", "fchown", "lchown",
    "chmod", "fchmod", "lchmod", "stat", "lstat", "fstat",
    "link", "symlink", "readlink", "realpath", "unlink", "rmdir",
    "mkdir", "mkdirp", "readdir", "close", "open", "utimes",
    "futimes", "fsync", "write", "read", "readFile", "writeFile",
    "appendFile", "exists", "access", "fdatasync", "mkdtemp",
    "copyFile", "rm", "watchFile", "unwatchFile", "watch",
];

pub const FsMonkeyError = error { NotFound, NotADirectory, InvalidJson, OutOfMemory };

pub fn isSeparator(str: []const u8, idx: usize, is_win: bool): bool {
    if (idx == 0 || idx >= str.len) return false;
    const ch = str[idx];
    return ch == '/' || (is_win && ch == '\\');
}

pub fn removeTrailingSeparator(str: []const u8, is_win: bool): []const u8 {
    if (str.len < 3) return str;
    let i: usize = str.len - 1;
    while (isSeparator(str, i, is_win)) {
        if (i == 0) break;
        i -= 1;
    }
    return str[0 .. i + 1];
}

pub fn normalizePath(alloc: std.mem.Allocator, input: []const u8, strip_trailing: bool, is_win: bool): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    let prev_sep = false;
    for (ch of input) {
        if (ch == '/' || ch == '\\') {
            if (!prev_sep) { try buf.appendByte('/'); prev_sep = true; }
        } else {
            try buf.appendByte(ch);
            prev_sep = false;
        }
    }
    const raw = try buf.toOwnedSlice();
    if (!strip_trailing) return raw;
    const trimmed_len = removeTrailingSeparator(raw, is_win).len;
    if (trimmed_len == raw.len) return raw;
    const out = try unsafe { alloc.dupe(u8, raw[0..trimmed_len]) };
    unsafe { alloc.free(raw); }
    return out;
}

pub fn unixify(alloc: std.mem.Allocator, filepath: []const u8, strip_trailing: bool, is_win: bool): ![]u8 {
    if (!is_win) return try unsafe { alloc.dupe(u8, filepath) };
    const norm = try normalizePath(alloc, filepath, strip_trailing, true);
    defer { unsafe { alloc.free(norm); } }
    let slice: []const u8 = norm;
    if (slice.len >= 2 && slice[0] == '.' && slice[1] == '/') {
        slice = slice[2..];
    } else {
        let k: usize = 0;
        while (k < slice.len && isAlpha(slice[k])) : (k += 1) {}
        if (k > 0 && k < slice.len && slice[k] == ':') slice = slice[k + 1 ..];
    }
    return try unsafe { alloc.dupe(u8, slice) };
}

pub fn correctPath(alloc: std.mem.Allocator, filepath: []const u8, is_win: bool): ![]u8 {
    if (filepath.len >= 7 && std.mem.startsWith(u8, filepath, "\\\\?\\") && filepath[5] == ':' && filepath[6] == '\\') {
        let stripped = try unsafe { alloc.alloc(u8, filepath.len - 6) };
        defer { unsafe { alloc.free(stripped); } }
        stripped[0] = '\\';
        @memcpy(stripped[1..], filepath[7..]);
        return try unixify(alloc, stripped, true, is_win);
    }
    return try unixify(alloc, filepath, true, is_win);
}

pub fn stripBom(content: []const u8): []const u8 {
    if (content.len >= 3 && content[0] == 0xEF && content[1] == 0xBB && content[2] == 0xBF) return content[3..];
    return content;
}

pub enum EntryKind { file, directory, symlink }
pub struct VolumeEntry {
    pub path: []u8,
    pub kind: EntryKind,
    pub content: []u8,
    pub target: []u8,
}

pub struct VirtualVolume {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(VolumeEntry) = .empty,
    pub has_promises: bool = true,
    pub volume_id: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, volume_id: u64): VirtualVolume {
        return VirtualVolume { alloc: alloc, volume_id: volume_id };
    }
    pub fn deinit(*_) {
        for (e of _.entries.items) { unsafe { _.alloc.free(e.path); } unsafe { _.alloc.free(e.content); } unsafe { _.alloc.free(e.target); } }
        _.entries.deinit(_.alloc);
    }
    fn findIndex(*_, p: []const u8): usize? {
        for (i of 0.._.entries.items.len) { if (std.mem.eql(u8, _.entries.items[i].path, p)) return i as usize; }
        return null;
    }
    pub fn mkdirSync(*_, p: []const u8): !void {
        if (_.findIndex(p) != null) return;
        const pcopy = try unsafe { _.alloc.dupe(u8, p) };
        errdefer { unsafe { _.alloc.free(pcopy); } }
        try _.entries.append(_.alloc, VolumeEntry { path: pcopy, kind: EntryKind.directory, content: try unsafe { _.alloc.alloc(u8, 0) }, target: try unsafe { _.alloc.alloc(u8, 0) } });
    }
    pub fn writeFileSync(*_, p: []const u8, data: []const u8): !void {
        if (idx := _.findIndex(p)) {
            unsafe { _.alloc.free(_.entries.items[idx].content); }
            _.entries.items[idx].content = try unsafe { _.alloc.dupe(u8, data) };
            _.entries.items[idx].kind = EntryKind.file;
            return;
        }
        const pcopy = try unsafe { _.alloc.dupe(u8, p) };
        errdefer { unsafe { _.alloc.free(pcopy); } }
        const dcopy = try unsafe { _.alloc.dupe(u8, data) };
        errdefer { unsafe { _.alloc.free(dcopy); } }
        try _.entries.append(_.alloc, VolumeEntry { path: pcopy, kind: EntryKind.file, content: dcopy, target: try unsafe { _.alloc.alloc(u8, 0) } });
    }
    pub fn symlinkSync(*_, target: []const u8, link_path: []const u8): !void {
        const pcopy = try unsafe { _.alloc.dupe(u8, link_path) };
        errdefer { unsafe { _.alloc.free(pcopy); } }
        const tcopy = try unsafe { _.alloc.dupe(u8, target) };
        errdefer { unsafe { _.alloc.free(tcopy); } }
        try _.entries.append(_.alloc, VolumeEntry { path: pcopy, kind: EntryKind.symlink, content: try unsafe { _.alloc.alloc(u8, 0) }, target: tcopy });
    }
    pub fn readFileSync(*_, p: []const u8): !([]const u8) {
        const resolved = _.realpathSync(p) catch return FsMonkeyError.NotFound;
        const idx = _.findIndex(resolved) ?? return FsMonkeyError.NotFound;
        if (_.entries.items[idx].kind != EntryKind.file) return FsMonkeyError.NotFound;
        return _.entries.items[idx].content;
    }
    pub fn realpathSync(*_, p: []const u8): !([]const u8) {
        let cur = p;
        let depth: usize = 0;
        while (depth < 16) : (depth += 1) {
            const idx = _.findIndex(cur) ?? return FsMonkeyError.NotFound;
            if (_.entries.items[idx].kind == EntryKind.symlink) { cur = _.entries.items[idx].target; }
            else { return _.entries.items[idx].path; }
        }
        return FsMonkeyError.NotFound;
    }
    pub fn statKind(*_, p: []const u8): i32 {
        const resolved = _.realpathSync(p) catch return -2;
        const idx = _.findIndex(resolved) ?? return -2;
        return if (_.entries.items[idx].kind == EntryKind.directory) 1 else 0;
    }
    pub fn existsSync(*_, p: []const u8): bool { return _.findIndex(p) != null; }
}

pub struct FsBinding { pub name: []const u8, pub owner_id: u64 }
pub struct FsTarget {
    pub alloc: std.mem.Allocator,
    pub bindings: std.ArrayListUnmanaged(FsBinding) = .empty,
    pub promises_owner: u64 = 0,

    pub static fn initDefault(alloc: std.mem.Allocator): !FsTarget {
        let fs = FsTarget { alloc: alloc };
        errdefer fs.deinit();
        for (m of FS_PROPS) try fs.bindings.append(alloc, FsBinding { name: m, owner_id: 0 });
        for (m of FS_SYNC_METHODS) try fs.bindings.append(alloc, FsBinding { name: m, owner_id: 0 });
        for (m of FS_ASYNC_METHODS) try fs.bindings.append(alloc, FsBinding { name: m, owner_id: 0 });
        return fs;
    }
    pub fn deinit(*_) { _.bindings.deinit(_.alloc); }
    pub fn ownerOf(*_, name: []const u8): u64? {
        for (b of _.bindings.items) { if (std.mem.eql(u8, b.name, name)) return b.owner_id; }
        return null;
    }
    fn setOwner(*_, name: []const u8, owner_id: u64) {
        for (i of 0.._.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].name, name)) { _.bindings.items[i].owner_id = owner_id; return; }
        }
    }
}

pub struct FsPatchGuard {
    pub alloc: std.mem.Allocator,
    pub target: *FsTarget,
    pub backups: std.ArrayListUnmanaged(FsBinding) = .empty,
    pub promises_backup: u64 = 0,
    pub active: bool = true,

    pub fn unpatch(*_) {
        if (!_.active) return;
        for (b of _.backups.items) _.target.setOwner(b.name, b.owner_id);
        _.target.promises_owner = _.promises_backup;
        _.active = false;
    }
    pub fn deinit(*_) { _.backups.deinit(_.alloc); }
}

pub fn patchFs(alloc: std.mem.Allocator, vol: *VirtualVolume, target: *FsTarget): !FsPatchGuard {
    let guard = FsPatchGuard { alloc: alloc, target: target, promises_backup: target.promises_owner };
    errdefer guard.deinit();
    for (i of 0..target.bindings.items.len) {
        try guard.backups.append(alloc, target.bindings.items[i]);
        target.bindings.items[i].owner_id = vol.volume_id;
    }
    if (vol.has_promises) target.promises_owner = vol.volume_id;
    return guard;
}

pub struct PathCacheEntry { pub key: []u8, pub resolved: []u8 }
pub struct ModuleResolver {
    pub alloc: std.mem.Allocator,
    pub vol: *VirtualVolume,
    pub unixify_paths: bool = false,
    pub is_win: bool = false,
    pub preserve_symlinks: bool = false,
    pub path_cache: std.ArrayListUnmanaged(PathCacheEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator, vol: *VirtualVolume, unixify_paths: bool): ModuleResolver {
        return ModuleResolver { alloc: alloc, vol: vol, unixify_paths: unixify_paths };
    }
    pub fn deinit(*_) {
        for (e of _.path_cache.items) { unsafe { _.alloc.free(e.key); } unsafe { _.alloc.free(e.resolved); } }
        _.path_cache.deinit(_.alloc);
    }
    fn resolvePair(*_, base: []const u8, rel: []const u8): ![]u8 {
        if (isAbsolutePosix(rel)) return try unsafe { _.alloc.dupe(u8, rel) };
        let buf: [4096]u8 = undefined;
        let parts: [2][]const u8 = [base, rel];
        return try unsafe { _.alloc.dupe(u8, resolvePosix(&parts, &buf)) };
    }
    fn tryFile(*_, req_path: []const u8, is_main: bool): !(([]u8)?) {
        if (_.vol.statKind(req_path) != 0) return null;
        if (_.preserve_symlinks && !is_main) return try unsafe { _.alloc.dupe(u8, req_path) };
        const rp = _.vol.realpathSync(req_path) catch return null;
        return try unsafe { _.alloc.dupe(u8, rp) };
    }
    fn tryExtensions(*_, base: []const u8, is_main: bool): !(([]u8)?) {
        const exts: [2][]const u8 = [".js", ".json"];
        for (ext of exts) {
            const cand = try std.fmt.allocPrint(_.alloc, "{s}{s}", .{ base, ext });
            defer { unsafe { _.alloc.free(cand); } }
            if (found := try _.tryFile(cand, is_main)) return found;
        }
        return null;
    }
    fn extractMainField(json_str: []const u8): ([]const u8)? {
        const needle = "\"main\"";
        const pos = std.mem.indexOf(u8, json_str, needle) ?? return null;
        let i = pos + needle.len;
        while (i < json_str.len && (json_str[i] == ' ' || json_str[i] == ':' || json_str[i] == '\t')) : (i += 1) {}
        if (i >= json_str.len || json_str[i] != '"') return null;
        i += 1;
        const start = i;
        while (i < json_str.len && json_str[i] != '"') : (i += 1) {}
        if (i > start) return json_str[start..i];
        return null;
    }
    fn tryPackage(*_, req_path: []const u8, is_main: bool): !(([]u8)?) {
        const pkg_path = try _.resolvePair(req_path, "package.json");
        defer { unsafe { _.alloc.free(pkg_path); } }
        const raw = _.vol.readFileSync(pkg_path) catch return null;
        const main_field = extractMainField(stripBom(raw)) ?? return null;
        const target = try _.resolvePair(req_path, main_field);
        defer { unsafe { _.alloc.free(target); } }
        if (f1 := try _.tryFile(target, is_main)) return f1;
        if (f2 := try _.tryExtensions(target, is_main)) return f2;
        const idx_path = try _.resolvePair(target, "index");
        defer { unsafe { _.alloc.free(idx_path); } }
        return try _.tryExtensions(idx_path, is_main);
    }
    pub fn findPath(*_, request: []const u8, search_paths: []const []const u8, is_main: bool): !(([]const u8)?) {
        const paths: []const []const u8 = if (isAbsolutePosix(request)) &.{""} else search_paths;
        if (paths.len == 0) return null;
        const cache_key = try std.fmt.allocPrint(_.alloc, "{s}\x00{s}", .{ request, paths[0] });
        defer { unsafe { _.alloc.free(cache_key); } }
        for (e of _.path_cache.items) { if (std.mem.eql(u8, e.key, cache_key)) return e.resolved; }
        const trailing_slash = request.len > 0 && request[request.len - 1] == '/';
        for (cur of paths) {
            if (cur.len > 0 && _.vol.statKind(cur) < 1) continue;
            const joined = try _.resolvePair(cur, request);
            defer { unsafe { _.alloc.free(joined); } }
            const base = if (_.unixify_paths) try correctPath(_.alloc, joined, _.is_win) else try unsafe { _.alloc.dupe(u8, joined) };
            defer { unsafe { _.alloc.free(base); } }
            const rc = _.vol.statKind(base);
            let found: ([]u8)? = null;
            if (!trailing_slash) {
                if (rc == 0) found = try _.tryFile(base, is_main);
                else if (rc == 1) found = try _.tryPackage(base, is_main);
                if (found == null) found = try _.tryExtensions(base, is_main);
            }
            if (found == null && rc == 1) found = try _.tryPackage(base, is_main);
            if (found == null && rc == 1) {
                const idx_base = try _.resolvePair(base, "index");
                defer { unsafe { _.alloc.free(idx_base); } }
                found = try _.tryExtensions(idx_base, is_main);
            }
            if (res := found) {
                const kcopy = try unsafe { _.alloc.dupe(u8, cache_key) };
                try _.path_cache.append(_.alloc, PathCacheEntry { key: kcopy, resolved: res });
                return _.path_cache.items[_.path_cache.items.len - 1].resolved;
            }
        }
        return null;
    }
    pub fn loadSource(*_, filename: []const u8): !([]const u8) {
        return stripBom(try _.vol.readFileSync(filename));
    }
}

pub fn patchRequire(alloc: std.mem.Allocator, vol: *VirtualVolume, unixify_paths: bool): ModuleResolver {
    return ModuleResolver.init(alloc, vol, unixify_paths);
}

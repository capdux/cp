const std = @import("std");
const main_mod = @import("../main.zig");

pub const FlatDagNode = struct {
    name: []u8,
    version: []u8,
    id: []u8, // "name@version"
    dir_path: ?[]u8,
    integrity: []u8,
    size: u64,

    pub fn deinit(self: *FlatDagNode, allocator: std.mem.Allocator) void {
        allocator.free(self.name);
        allocator.free(self.version);
        allocator.free(self.id);
        if (self.dir_path) |d| allocator.free(d);
        allocator.free(self.integrity);
    }
};

/// Standard DependencyVM protocol output (`dep-tree.json` + flattened `cap.dag.json`).
pub const DepTreeResult = struct {
    json: []u8,
    flat_dag_json: []u8,
    flat_nodes: []FlatDagNode,
    integrity: []u8,
    size: u64,
    direct_count: usize,
    total_count: usize,

    pub fn deinit(self: *DepTreeResult, allocator: std.mem.Allocator) void {
        allocator.free(self.json);
        allocator.free(self.flat_dag_json);
        for (self.flat_nodes) |*n| n.deinit(allocator);
        allocator.free(self.flat_nodes);
        allocator.free(self.integrity);
    }
};

pub const PkgManifestInfo = struct {
    name: []u8,
    version: []u8,
    main: ?[]u8 = null,
    license: ?[]u8 = null,
    description: ?[]u8 = null,
    registry: ?[]u8 = null,
    deps: std.StringHashMap([]u8),
    dev_deps: std.StringHashMap([]u8),
    peer_deps: std.StringHashMap([]u8),
    from_package_json: bool = false,

    pub fn deinit(self: *PkgManifestInfo, allocator: std.mem.Allocator) void {
        allocator.free(self.name);
        allocator.free(self.version);
        if (self.main) |m| allocator.free(m);
        if (self.license) |l| allocator.free(l);
        if (self.description) |d| allocator.free(d);
        if (self.registry) |r| allocator.free(r);
        var it1 = self.deps.iterator();
        while (it1.next()) |e| {
            allocator.free(e.key_ptr.*);
            allocator.free(e.value_ptr.*);
        }
        self.deps.deinit();
        var it2 = self.dev_deps.iterator();
        while (it2.next()) |e| {
            allocator.free(e.key_ptr.*);
            allocator.free(e.value_ptr.*);
        }
        self.dev_deps.deinit();
        var it3 = self.peer_deps.iterator();
        while (it3.next()) |e| {
            allocator.free(e.key_ptr.*);
            allocator.free(e.value_ptr.*);
        }
        self.peer_deps.deinit();
    }
};

fn readFileAny(allocator: std.mem.Allocator, path: []const u8, max_bytes: usize) ?[]u8 {
    const io = main_mod.global_io;
    if (std.Io.Dir.path.isAbsolute(path)) {
        const f = std.Io.Dir.openFileAbsolute(io, path, .{}) catch return null;
        defer f.close(io);
        var buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        var tmp: [8192]u8 = undefined;
        var total: usize = 0;
        var rdr = f.reader(io, &.{});
        while (true) {
            const n = rdr.interface.readSliceShort(&tmp) catch return null;
            if (n == 0) break;
            if (total + n > max_bytes) return null;
            buf.appendSlice(allocator, tmp[0..n]) catch return null;
            total += n;
        }
        return buf.toOwnedSlice(allocator) catch null;
    }
    return std.Io.Dir.readFileAlloc(.cwd(), io, path, allocator, @fromBackingInt(@intCast(max_bytes))) catch null;
}

fn openDirAny(path: []const u8, opts: std.Io.Dir.OpenOptions) !std.Io.Dir {
    const io = main_mod.global_io;
    if (std.Io.Dir.path.isAbsolute(path)) {
        return std.Io.Dir.openDirAbsolute(io, path, opts);
    }
    return std.Io.Dir.openDir(.cwd(), io, path, opts);
}

fn extractDepMap(allocator: std.mem.Allocator, obj: std.json.ObjectMap, key: []const u8, out: *std.StringHashMap([]u8)) void {
    const val = obj.get(key) orelse return;
    if (val != .object) return;
    var it = val.object.iterator();
    while (it.next()) |entry| {
        if (entry.value_ptr.* == .string) {
            const k = allocator.dupe(u8, entry.key_ptr.*) catch continue;
            const v = allocator.dupe(u8, entry.value_ptr.string) catch {
                allocator.free(k);
                continue;
            };
            const gop = out.getOrPut(k) catch {
                allocator.free(k);
                allocator.free(v);
                continue;
            };
            if (gop.found_existing) {
                allocator.free(k);
                allocator.free(gop.value_ptr.*);
            }
            gop.value_ptr.* = v;
        }
    }
}

/// Parses `package.json` in `pkg_dir` into `PkgManifestInfo`.
pub fn parsePackageJsonInDir(allocator: std.mem.Allocator, pkg_dir: []const u8) !?PkgManifestInfo {
    const pkg_path = try std.Io.Dir.path.join(allocator, &[_][]const u8{ pkg_dir, "package.json" });
    defer allocator.free(pkg_path);
    const content = readFileAny(allocator, pkg_path, 4 * 1024 * 1024) orelse return null;
    defer allocator.free(content);

    const parsed = std.json.parseFromSlice(std.json.Value, allocator, content, .{}) catch return null;
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const obj = parsed.value.object;

    const name_val = obj.get("name") orelse return null;
    if (name_val != .string or name_val.string.len == 0) return null;
    const ver_str = if (obj.get("version")) |v| (if (v == .string and v.string.len > 0) v.string else "0.0.0") else "0.0.0";

    var info = PkgManifestInfo{
        .name = try allocator.dupe(u8, name_val.string),
        .version = try allocator.dupe(u8, ver_str),
        .deps = std.StringHashMap([]u8).init(allocator),
        .dev_deps = std.StringHashMap([]u8).init(allocator),
        .peer_deps = std.StringHashMap([]u8).init(allocator),
        .from_package_json = true,
    };
    errdefer info.deinit(allocator);

    if (obj.get("module")) |m| {
        if (m == .string and m.string.len > 0) info.main = try allocator.dupe(u8, m.string);
    }
    if (info.main == null) {
        if (obj.get("main")) |m| {
            if (m == .string and m.string.len > 0) info.main = try allocator.dupe(u8, m.string);
        }
    }
    if (obj.get("license")) |l| {
        if (l == .string and l.string.len > 0) info.license = try allocator.dupe(u8, l.string);
    }
    if (obj.get("description")) |d| {
        if (d == .string and d.string.len > 0) info.description = try allocator.dupe(u8, d.string);
    }
    if (obj.get("publishConfig")) |pc| {
        if (pc == .object) {
            if (pc.object.get("registry")) |r| {
                if (r == .string and r.string.len > 0) info.registry = try allocator.dupe(u8, r.string);
            }
        }
    }
    extractDepMap(allocator, obj, "dependencies", &info.deps);
    extractDepMap(allocator, obj, "devDependencies", &info.dev_deps);
    extractDepMap(allocator, obj, "peerDependencies", &info.peer_deps);
    return info;
}

fn isNodeBuiltin(name: []const u8) bool {
    if (std.mem.startsWith(u8, name, "node:") or std.mem.startsWith(u8, name, "cap:")) return true;
    const builtins = [_][]const u8{
        "assert",         "async_hooks", "buffer",     "child_process", "cluster",
        "console",        "constants",   "crypto",     "dgram",         "diagnostics_channel",
        "dns",            "domain",      "events",     "fs",            "http",
        "http2",          "https",       "inspector",  "module",        "net",
        "os",             "path",        "perf_hooks", "process",       "punycode",
        "querystring",    "readline",    "repl",       "stream",        "string_decoder",
        "sys",            "timers",      "tls",        "trace_events",  "tty",
        "url",            "util",        "v8",         "vm",            "wasi",
        "worker_threads", "zlib",
    };
    for (builtins) |b| {
        if (std.mem.eql(u8, name, b)) return true;
    }
    return false;
}

/// Normalizes a JS/TS module specifier to its bare package name, or returns null for relative/URL/builtin specs.
pub fn normalizeBareSpecifier(raw: []const u8) ?[]const u8 {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (s[0] == '.' or s[0] == '/' or s[0] == '#' or s[0] == '~') return null;
    if (std.mem.indexOf(u8, s, "://") != null) return null;
    if (std.mem.startsWith(u8, s, "data:") or std.mem.startsWith(u8, s, "blob:") or std.mem.startsWith(u8, s, "virtual:")) return null;

    var pkg_name = s;
    if (s[0] == '@') {
        const first_slash = std.mem.indexOfScalar(u8, s, '/') orelse return null;
        if (first_slash <= 1 or first_slash + 1 >= s.len) return null;
        if (std.mem.indexOfScalarPos(u8, s, first_slash + 1, '/')) |second_slash| {
            pkg_name = s[0..second_slash];
        }
    } else {
        if (std.mem.indexOfScalar(u8, s, '/')) |slash| {
            pkg_name = s[0..slash];
        }
    }
    if (pkg_name.len == 0 or isNodeBuiltin(pkg_name)) return null;
    // Basic sanity: package name characters
    for (pkg_name) |c| {
        if (c == ' ' or c == '\t' or c == '\n' or c == '"' or c == '\'' or c == '`' or c == '$' or c == '{' or c == '}') {
            return null;
        }
    }
    return pkg_name;
}

fn isIdentChar(c: u8) bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '$';
}

fn skipWsAndComments(src: []const u8, start: usize) usize {
    var i = start;
    while (i < src.len) {
        const c = src[i];
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') {
            i += 1;
        } else if (c == '/' and i + 1 < src.len and src[i + 1] == '/') {
            i += 2;
            while (i < src.len and src[i] != '\n') : (i += 1) {}
        } else if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < src.len) i += 2;
        } else {
            break;
        }
    }
    return i;
}

fn readQuotedString(src: []const u8, pos: usize) ?struct { text: []const u8, next: usize } {
    if (pos >= src.len) return null;
    const q = src[pos];
    if (q != '\'' and q != '"') return null;
    var i = pos + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' and i + 1 < src.len) {
            i += 1;
            continue;
        }
        if (src[i] == '\n' or src[i] == '\r') return null;
        if (src[i] == q) {
            return .{ .text = src[pos + 1 .. i], .next = i + 1 };
        }
    }
    return null;
}

fn addUniqueSpec(allocator: std.mem.Allocator, out: *std.ArrayList([]u8), raw: []const u8) !void {
    const norm = normalizeBareSpecifier(raw) orelse return;
    for (out.items) |existing| {
        if (std.mem.eql(u8, existing, norm)) return;
    }
    try out.append(allocator, try allocator.dupe(u8, norm));
}

/// Static JS/TS ES-Module & CommonJS specifier extractor:
/// - `import ... from 'pkg'` / `import 'pkg'`
/// - `export ... from 'pkg'` / `export * from 'pkg'`
/// - dynamic `import('pkg')`
/// - CommonJS `require('pkg')`
pub fn scanJsTsImports(allocator: std.mem.Allocator, src: []const u8, out: *std.ArrayList([]u8)) !void {
    var i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        // Skip line & block comments
        if (c == '/' and i + 1 < src.len and src[i + 1] == '/') {
            i += 2;
            while (i < src.len and src[i] != '\n') : (i += 1) {}
            continue;
        }
        if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < src.len) i += 2;
            continue;
        }
        // Skip string & template literals so keywords inside strings are ignored
        if (c == '\'' or c == '"' or c == '`') {
            const q = c;
            i += 1;
            while (i < src.len) : (i += 1) {
                if (src[i] == '\\' and i + 1 < src.len) {
                    i += 1;
                    continue;
                }
                if (src[i] == q) {
                    i += 1;
                    break;
                }
            }
            continue;
        }

        const prev_is_ident = (i > 0 and (isIdentChar(src[i - 1]) or src[i - 1] == '.'));
        if (!prev_is_ident) {
            // 1. `import` (static import / side-effect import / dynamic import())
            if (std.mem.startsWith(u8, src[i..], "import") and (i + 6 >= src.len or !isIdentChar(src[i + 6]))) {
                const after = skipWsAndComments(src, i + 6);
                if (after < src.len and src[after] == '(') {
                    // Dynamic import('...')
                    const arg_pos = skipWsAndComments(src, after + 1);
                    if (readQuotedString(src, arg_pos)) |qs| {
                        try addUniqueSpec(allocator, out, qs.text);
                        i = qs.next;
                        continue;
                    }
                } else if (after < src.len and (src[after] == '\'' or src[after] == '"')) {
                    // Side-effect import '...'
                    if (readQuotedString(src, after)) |qs| {
                        try addUniqueSpec(allocator, out, qs.text);
                        i = qs.next;
                        continue;
                    }
                } else {
                    // Scan forward for `from '...'` up to `;` or max 2048 bytes
                    var j = after;
                    const limit = @min(src.len, after + 2048);
                    while (j < limit) {
                        if (src[j] == ';') break;
                        if (src[j] == '\'' or src[j] == '"') {
                            if (readQuotedString(src, j)) |qs| {
                                j = qs.next;
                                continue;
                            }
                        }
                        const p_id = (j > 0 and isIdentChar(src[j - 1]));
                        if (!p_id and std.mem.startsWith(u8, src[j..], "from") and (j + 4 >= src.len or !isIdentChar(src[j + 4]))) {
                            const str_pos = skipWsAndComments(src, j + 4);
                            if (readQuotedString(src, str_pos)) |qs| {
                                try addUniqueSpec(allocator, out, qs.text);
                                i = qs.next;
                                break;
                            }
                        }
                        j += 1;
                    }
                    if (i > after) continue;
                }
            }

            // 2. `export ... from '...'`
            if (std.mem.startsWith(u8, src[i..], "export") and (i + 6 >= src.len or !isIdentChar(src[i + 6]))) {
                const after = skipWsAndComments(src, i + 6);
                // Only `export * ... from` or `export { ... } from` or `export type { ... } from`
                if (after < src.len and (src[after] == '*' or src[after] == '{' or std.mem.startsWith(u8, src[after..], "type"))) {
                    var j = after;
                    const limit = @min(src.len, after + 2048);
                    while (j < limit) {
                        if (src[j] == ';') break;
                        const p_id = (j > 0 and isIdentChar(src[j - 1]));
                        if (!p_id and std.mem.startsWith(u8, src[j..], "from") and (j + 4 >= src.len or !isIdentChar(src[j + 4]))) {
                            const str_pos = skipWsAndComments(src, j + 4);
                            if (readQuotedString(src, str_pos)) |qs| {
                                try addUniqueSpec(allocator, out, qs.text);
                                i = qs.next;
                                break;
                            }
                        }
                        j += 1;
                    }
                    if (i > after) continue;
                }
            }

            // 3. CommonJS `require('...')`
            if (std.mem.startsWith(u8, src[i..], "require") and (i + 7 >= src.len or !isIdentChar(src[i + 7]))) {
                const after = skipWsAndComments(src, i + 7);
                if (after < src.len and src[after] == '(') {
                    const arg_pos = skipWsAndComments(src, after + 1);
                    if (readQuotedString(src, arg_pos)) |qs| {
                        try addUniqueSpec(allocator, out, qs.text);
                        i = qs.next;
                        continue;
                    }
                }
            }
        }
        i += 1;
    }
}

fn isJsTsSourceFile(name: []const u8) bool {
    if (std.mem.endsWith(u8, name, ".d.ts") or std.mem.endsWith(u8, name, ".d.mts") or std.mem.endsWith(u8, name, ".d.cts")) {
        return false;
    }
    return std.mem.endsWith(u8, name, ".js") or
        std.mem.endsWith(u8, name, ".mjs") or
        std.mem.endsWith(u8, name, ".cjs") or
        std.mem.endsWith(u8, name, ".ts") or
        std.mem.endsWith(u8, name, ".mts") or
        std.mem.endsWith(u8, name, ".tsx") or
        std.mem.endsWith(u8, name, ".jsx");
}

fn isExcludedScanDir(name: []const u8) bool {
    return std.mem.eql(u8, name, ".git") or
        std.mem.eql(u8, name, ".cap") or
        std.mem.eql(u8, name, "node_modules") or
        std.mem.eql(u8, name, "cap_modules") or
        std.mem.eql(u8, name, "test") or
        std.mem.eql(u8, name, "tests") or
        std.mem.eql(u8, name, "__tests__") or
        std.mem.eql(u8, name, "build") or
        std.mem.eql(u8, name, "script") or
        std.mem.eql(u8, name, "scripts") or
        std.mem.eql(u8, name, "prebuilt") or
        std.mem.eql(u8, name, "bin") or
        std.mem.eql(u8, name, "target") or
        std.mem.eql(u8, name, "zig-out") or
        std.mem.eql(u8, name, ".zig-cache");
}

fn collectFilesForIntegrity(allocator: std.mem.Allocator, root: []const u8, rel: []const u8, out: *std.ArrayList([]u8)) !void {
    const io = main_mod.global_io;
    const dir_path = if (rel.len == 0)
        try allocator.dupe(u8, root)
    else
        try std.Io.Dir.path.join(allocator, &[_][]const u8{ root, rel });
    defer allocator.free(dir_path);

    var dir = openDirAny(dir_path, .{ .iterate = true }) catch return;
    defer dir.close(io);

    var it = dir.iterate();
    while (try it.next(io)) |entry| {
        if (entry.kind == .directory) {
            if (isExcludedScanDir(entry.name)) continue;
            const child_rel = if (rel.len == 0)
                try allocator.dupe(u8, entry.name)
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ rel, entry.name });
            defer allocator.free(child_rel);
            try collectFilesForIntegrity(allocator, root, child_rel, out);
        } else if (entry.kind == .file) {
            if (std.mem.eql(u8, entry.name, "dep-tree.json") or std.mem.eql(u8, entry.name, ".DS_Store")) continue;
            if (std.mem.startsWith(u8, entry.name, ".env")) continue;
            const child_rel = if (rel.len == 0)
                try allocator.dupe(u8, entry.name)
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ rel, entry.name });
            try out.append(allocator, child_rel);
        }
    }
}

fn strLessThan(_: void, a: []u8, b: []u8) bool {
    return std.mem.order(u8, a, b) == .lt;
}

const DirDigest = struct {
    integrity: []u8,
    size: u64,
};

fn computeDirDigest(allocator: std.mem.Allocator, dir_path: []const u8) !DirDigest {
    var files: std.ArrayList([]u8) = .empty;
    defer {
        for (files.items) |f| allocator.free(f);
        files.deinit(allocator);
    }
    try collectFilesForIntegrity(allocator, dir_path, "", &files);
    std.mem.sort([]u8, files.items, {}, strLessThan);

    var hasher = std.crypto.hash.sha2.Sha256.init(.{});
    var total_size: u64 = 0;
    for (files.items) |rel| {
        const full = try std.Io.Dir.path.join(allocator, &[_][]const u8{ dir_path, rel });
        defer allocator.free(full);
        const bytes = readFileAny(allocator, full, 32 * 1024 * 1024) orelse continue;
        defer allocator.free(bytes);
        hasher.update(rel);
        hasher.update("\x00");
        hasher.update(bytes);
        total_size += @intCast(bytes.len);
    }
    var digest: [32]u8 = undefined;
    hasher.final(&digest);
    var b64_buf: [std.base64.standard.Encoder.calcSize(32)]u8 = undefined;
    const b64 = std.base64.standard.Encoder.encode(&b64_buf, &digest);
    return .{
        .integrity = try std.fmt.allocPrint(allocator, "sha256-{s}", .{b64}),
        .size = total_size,
    };
}

fn computeStringIntegrity(allocator: std.mem.Allocator, seed: []const u8) ![]u8 {
    var hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(seed);
    var digest: [32]u8 = undefined;
    hasher.final(&digest);
    var b64_buf: [std.base64.standard.Encoder.calcSize(32)]u8 = undefined;
    const b64 = std.base64.standard.Encoder.encode(&b64_buf, &digest);
    return try std.fmt.allocPrint(allocator, "sha256-{s}", .{b64});
}

fn scanDirectoryImports(allocator: std.mem.Allocator, dir_path: []const u8, out: *std.ArrayList([]u8)) !void {
    var files: std.ArrayList([]u8) = .empty;
    defer {
        for (files.items) |f| allocator.free(f);
        files.deinit(allocator);
    }
    try collectFilesForIntegrity(allocator, dir_path, "", &files);
    std.mem.sort([]u8, files.items, {}, strLessThan);

    for (files.items) |rel| {
        if (!isJsTsSourceFile(rel)) continue;
        // Skip build scripts like gulpfile.mjs / rollup.config.js / release.sh
        const base = std.Io.Dir.path.basename(rel);
        if (std.mem.startsWith(u8, base, "gulpfile.") or
            std.mem.indexOf(u8, base, ".config.") != null)
        {
            continue;
        }
        const full = try std.Io.Dir.path.join(allocator, &[_][]const u8{ dir_path, rel });
        defer allocator.free(full);
        const bytes = readFileAny(allocator, full, 8 * 1024 * 1024) orelse continue;
        defer allocator.free(bytes);
        try scanJsTsImports(allocator, bytes, out);
    }
    std.mem.sort([]u8, out.items, {}, strLessThan);
}

fn indexWorkspaceSiblings(allocator: std.mem.Allocator, pkg_dir: []const u8, ws_map: *std.StringHashMap([]u8)) void {
    const io = main_mod.global_io;
    const abs_pkg = if (std.Io.Dir.path.isAbsolute(pkg_dir))
        allocator.dupe(u8, pkg_dir) catch return
    else
        std.Io.Dir.realPathFileAlloc(.cwd(), io, pkg_dir, allocator) catch return;
    defer allocator.free(abs_pkg);

    const parent = std.Io.Dir.path.dirname(abs_pkg) orelse return;
    // Scan sibling directories under parent (e.g. packages/*)
    var dir = openDirAny(parent, .{ .iterate = true }) catch return;
    defer dir.close(io);

    var it = dir.iterate();
    while (it.next(io) catch null) |entry| {
        if (entry.kind != .directory) continue;
        const sib_dir = std.Io.Dir.path.join(allocator, &[_][]const u8{ parent, entry.name }) catch continue;
        const mf_opt = parsePackageJsonInDir(allocator, sib_dir) catch null;
        if (mf_opt) |mf_val| {
            var mf = mf_val;
            defer mf.deinit(allocator);
            const key = allocator.dupe(u8, mf.name) catch {
                allocator.free(sib_dir);
                continue;
            };
            const gop = ws_map.getOrPut(key) catch {
                allocator.free(key);
                allocator.free(sib_dir);
                continue;
            };
            if (gop.found_existing) {
                allocator.free(key);
                allocator.free(sib_dir);
            } else {
                gop.value_ptr.* = sib_dir;
            }
        } else {
            allocator.free(sib_dir);
        }
    }
}

fn resolveDepDir(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    ws_map: *const std.StringHashMap([]u8),
    dep_name: []const u8,
) ?[]u8 {
    if (ws_map.get(dep_name)) |ws_dir| {
        return allocator.dupe(u8, ws_dir) catch null;
    }
    const io = main_mod.global_io;
    const abs_pkg = if (std.Io.Dir.path.isAbsolute(pkg_dir))
        allocator.dupe(u8, pkg_dir) catch return null
    else
        std.Io.Dir.realPathFileAlloc(.cwd(), io, pkg_dir, allocator) catch return null;
    defer allocator.free(abs_pkg);

    var cur: []const u8 = abs_pkg;
    var depth: usize = 0;
    while (depth < 4) : (depth += 1) {
        const cand_nm = std.Io.Dir.path.join(allocator, &[_][]const u8{ cur, "node_modules", dep_name }) catch null;
        if (cand_nm) |c| {
            const pjson = std.Io.Dir.path.join(allocator, &[_][]const u8{ c, "package.json" }) catch null;
            if (pjson) |pj| {
                defer allocator.free(pj);
                if (std.Io.Dir.statFile(.cwd(), io, pj, .{}) catch null != null) {
                    return c;
                }
            }
            allocator.free(c);
        }
        cur = std.Io.Dir.path.dirname(cur) orelse break;
    }
    return null;
}

fn stripSemverPrefix(range: []const u8) []const u8 {
    var s = std.mem.trim(u8, range, " \t");
    if (std.mem.startsWith(u8, s, "workspace:")) {
        s = s["workspace:".len..];
    }
    while (s.len > 0 and (s[0] == '^' or s[0] == '~' or s[0] == '>' or s[0] == '<' or s[0] == '=' or s[0] == 'v')) {
        s = s[1..];
    }
    if (s.len == 0 or std.mem.eql(u8, s, "*") or std.mem.eql(u8, s, "latest")) return "0.0.0";
    return s;
}

fn buildDepNodeJson(
    allocator: std.mem.Allocator,
    aa: std.mem.Allocator,
    dep_name: []const u8,
    declared_range: ?[]const u8,
    parent_dir: []const u8,
    ws_map: *const std.StringHashMap([]u8),
    visited: *std.StringHashMap(void),
    seen_flat: *std.StringHashMap(void),
    flat_out: *std.ArrayList(FlatDagNode),
    depth: usize,
    total_counter: *usize,
) !std.json.Value {
    var obj = std.json.ObjectMap.empty;
    try obj.put(aa, "name", .{ .string = try aa.dupe(u8, dep_name) });

    var resolved_ver: []const u8 = if (declared_range) |r| stripSemverPrefix(r) else "0.0.0";
    var integrity_str: []const u8 = "";
    var byte_size: u64 = 0;
    var child_deps = std.json.Array.init(aa);

    const dep_dir_opt = resolveDepDir(allocator, parent_dir, ws_map, dep_name);
    defer if (dep_dir_opt) |d| allocator.free(d);

    if (dep_dir_opt) |dep_dir| {
        const digest = try computeDirDigest(allocator, dep_dir);
        defer allocator.free(digest.integrity);
        integrity_str = try aa.dupe(u8, digest.integrity);
        byte_size = digest.size;

        if (try parsePackageJsonInDir(allocator, dep_dir)) |mf_val| {
            var mf = mf_val;
            defer mf.deinit(allocator);
            resolved_ver = try aa.dupe(u8, mf.version);

            if (depth < 12 and !visited.contains(dep_name)) {
                const vkey = try allocator.dupe(u8, dep_name);
                try visited.put(vkey, {});
                defer {
                    if (visited.fetchRemove(dep_name)) |kv| allocator.free(kv.key);
                }

                // Collect transitive deps (manifest deps + static JS/TS imports)
                var child_names: std.ArrayList([]u8) = .empty;
                defer {
                    for (child_names.items) |cn| allocator.free(cn);
                    child_names.deinit(allocator);
                }
                try scanDirectoryImports(allocator, dep_dir, &child_names);
                var dit = mf.deps.iterator();
                while (dit.next()) |e| {
                    try addUniqueSpec(allocator, &child_names, e.key_ptr.*);
                }
                std.mem.sort([]u8, child_names.items, {}, strLessThan);

                for (child_names.items) |cname| {
                    if (std.mem.eql(u8, cname, dep_name)) continue;
                    const crange = mf.deps.get(cname) orelse mf.peer_deps.get(cname);
                    total_counter.* += 1;
                    const child_val = try buildDepNodeJson(
                        allocator,
                        aa,
                        cname,
                        crange,
                        dep_dir,
                        ws_map,
                        visited,
                        seen_flat,
                        flat_out,
                        depth + 1,
                        total_counter,
                    );
                    try child_deps.append(child_val);
                }
            }
        }
    } else {
        const seed = try std.fmt.allocPrint(allocator, "{s}@{s}", .{ dep_name, resolved_ver });
        defer allocator.free(seed);
        const h = try computeStringIntegrity(allocator, seed);
        defer allocator.free(h);
        integrity_str = try aa.dupe(u8, h);
    }

    // Post-order emission into flattened topological DAG (leaves first, deduplicated by name@ver)
    const flat_id = try std.fmt.allocPrint(allocator, "{s}@{s}", .{ dep_name, resolved_ver });
    if (!seen_flat.contains(flat_id)) {
        try seen_flat.put(try allocator.dupe(u8, flat_id), {});
        try flat_out.append(allocator, .{
            .name = try allocator.dupe(u8, dep_name),
            .version = try allocator.dupe(u8, resolved_ver),
            .id = flat_id,
            .dir_path = if (dep_dir_opt) |d| try allocator.dupe(u8, d) else null,
            .integrity = try allocator.dupe(u8, integrity_str),
            .size = byte_size,
        });
    } else {
        allocator.free(flat_id);
    }

    try obj.put(aa, "version", .{ .string = resolved_ver });
    if (declared_range) |r| {
        if (r.len > 0) try obj.put(aa, "range", .{ .string = try aa.dupe(u8, r) });
    }
    try obj.put(aa, "integrity", .{ .string = integrity_str });
    try obj.put(aa, "size", .{ .integer = @intCast(byte_size) });
    if (child_deps.items.len > 0) {
        try obj.put(aa, "deps", .{ .array = child_deps });
    }
    return .{ .object = obj };
}

/// Generates `dep-tree.json` + flattened topological `cap.dag.json` for a frontend Page / Card / JS/TS package.
pub fn generateDepTreeJson(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    pkg_name: []const u8,
    pkg_version: []const u8,
    manifest_deps: *const std.StringHashMap([]const u8),
    peer_deps: ?*const std.StringHashMap([]u8),
) !DepTreeResult {
    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();

    // 1. Index sibling workspace packages (e.g. packages/*)
    var ws_map = std.StringHashMap([]u8).init(allocator);
    defer {
        var it = ws_map.iterator();
        while (it.next()) |e| {
            allocator.free(e.key_ptr.*);
            allocator.free(e.value_ptr.*);
        }
        ws_map.deinit();
    }
    indexWorkspaceSiblings(allocator, pkg_dir, &ws_map);

    // 2. Compute root package integrity & size
    const root_digest = try computeDirDigest(allocator, pkg_dir);
    errdefer allocator.free(root_digest.integrity);

    // 3. Scan JS/TS static imports + merge manifest dependencies
    var direct_names: std.ArrayList([]u8) = .empty;
    defer {
        for (direct_names.items) |n| allocator.free(n);
        direct_names.deinit(allocator);
    }
    try scanDirectoryImports(allocator, pkg_dir, &direct_names);

    var dit = manifest_deps.iterator();
    while (dit.next()) |e| {
        try addUniqueSpec(allocator, &direct_names, e.key_ptr.*);
    }
    std.mem.sort([]u8, direct_names.items, {}, strLessThan);

    var visited = std.StringHashMap(void).init(allocator);
    defer {
        var vit = visited.keyIterator();
        while (vit.next()) |k| allocator.free(k.*);
        visited.deinit();
    }
    try visited.put(try allocator.dupe(u8, pkg_name), {});

    var seen_flat = std.StringHashMap(void).init(allocator);
    defer {
        var sfit = seen_flat.keyIterator();
        while (sfit.next()) |k| allocator.free(k.*);
        seen_flat.deinit();
    }
    var flat_nodes: std.ArrayList(FlatDagNode) = .empty;
    errdefer {
        for (flat_nodes.items) |*fn_item| fn_item.deinit(allocator);
        flat_nodes.deinit(allocator);
    }

    var deps_arr = std.json.Array.init(aa);
    var total_count: usize = 0;
    var direct_count: usize = 0;

    for (direct_names.items) |dname| {
        if (std.mem.eql(u8, dname, pkg_name)) continue;
        direct_count += 1;
        total_count += 1;
        const range = manifest_deps.get(dname) orelse (if (peer_deps) |pd| pd.get(dname) else null);
        const node = try buildDepNodeJson(
            allocator,
            aa,
            dname,
            range,
            pkg_dir,
            &ws_map,
            &visited,
            &seen_flat,
            &flat_nodes,
            1,
            &total_count,
        );
        try deps_arr.append(node);
    }

    var root_obj = std.json.ObjectMap.empty;
    try root_obj.put(aa, "package", .{ .string = try aa.dupe(u8, pkg_name) });
    try root_obj.put(aa, "version", .{ .string = try aa.dupe(u8, pkg_version) });
    try root_obj.put(aa, "integrity", .{ .string = try aa.dupe(u8, root_digest.integrity) });
    try root_obj.put(aa, "size", .{ .integer = @intCast(root_digest.size) });
    try root_obj.put(aa, "deps", .{ .array = deps_arr });

    var out: std.Io.Writer.Allocating = .init(allocator);
    defer out.deinit();
    try std.json.Stringify.value(std.json.Value{ .object = root_obj }, .{ .whitespace = .indent_2 }, &out.writer);
    try out.writer.writeByte('\n');

    // Serialize compact flattened post-order topological `cap.dag.json`
    var dag_tuples = std.json.Array.init(aa);
    for (flat_nodes.items) |fn_item| {
        var tup = std.json.Array.init(aa);
        try tup.append(.{ .string = try aa.dupe(u8, fn_item.id) });
        try tup.append(.{ .integer = @intCast(fn_item.size) });
        try tup.append(.{ .string = try aa.dupe(u8, fn_item.integrity) });
        try dag_tuples.append(.{ .array = tup });
    }
    var flat_root = std.json.ObjectMap.empty;
    try flat_root.put(aa, "v", .{ .integer = 1 });
    try flat_root.put(aa, "pkg", .{ .string = try std.fmt.allocPrint(aa, "{s}@{s}", .{ pkg_name, pkg_version }) });
    try flat_root.put(aa, "h", .{ .string = try aa.dupe(u8, root_digest.integrity) });
    try flat_root.put(aa, "dag", .{ .array = dag_tuples });

    var flat_out_w: std.Io.Writer.Allocating = .init(allocator);
    defer flat_out_w.deinit();
    try std.json.Stringify.value(std.json.Value{ .object = flat_root }, .{}, &flat_out_w.writer);
    try flat_out_w.writer.writeByte('\n');

    return .{
        .json = try out.toOwnedSlice(),
        .flat_dag_json = try flat_out_w.toOwnedSlice(),
        .flat_nodes = try flat_nodes.toOwnedSlice(allocator),
        .integrity = root_digest.integrity,
        .size = root_digest.size,
        .direct_count = direct_count,
        .total_count = total_count,
    };
}

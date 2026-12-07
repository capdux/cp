const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";

pub const NODE_BUILTINS: [52][]const u8 = [
    "assert", "assert/strict", "async_hooks", "buffer", "child_process",
    "cluster", "console", "constants", "crypto", "dgram",
    "diagnostics_channel", "dns", "dns/promises", "domain", "events",
    "fs", "fs/promises", "http", "http2", "https",
    "inspector", "inspector/promises", "module", "net", "os",
    "path", "path/posix", "path/win32", "perf_hooks", "process",
    "punycode", "querystring", "readline", "readline/promises", "repl",
    "stream", "stream/consumers", "stream/promises", "stream/web", "string_decoder",
    "sys", "timers", "timers/promises", "tls", "trace_events",
    "tty", "url", "util", "util/types", "v8",
    "vm", "zlib",
];

pub const DEFAULT_CONDITIONS: [2][]const u8 = ["node", "import"];
pub const DEFAULT_EXTENSIONS: [4][]const u8 = [".mjs", ".cjs", ".js", ".json"];

pub enum ModuleFormat {
    module,
    commonjs,
    json,
    wasm,
    builtin,
    unknown,
}

pub fn isNodeBuiltin(id: []const u8): bool {
    if (id.len == 0) return false;
    const stripped = if (std.mem.startsWith(u8, id, "node:")) id[5..id.len] else id;
    if (std.mem.eql(u8, stripped, "test") || std.mem.eql(u8, stripped, "sqlite") || std.mem.eql(u8, stripped, "sea")) {
        return std.mem.startsWith(u8, id, "node:");
    }
    for (i of 0..NODE_BUILTINS.len) {
        if (std.mem.eql(u8, stripped, NODE_BUILTINS[i])) return true;
    }
    return false;
}

pub fn normalizeSlash(alloc: std.mem.Allocator, p: []const u8): ![]u8 {
    let out = try alloc.dupe(u8, p);
    for (i of 0..out.len) {
        if (out[i] == '\\') out[i] = '/';
    }
    return out;
}

pub fn getProtocol(id: []const u8): ([]const u8)? {
    const colon = std.mem.indexOfScalar(u8, id, ':') orelse return null;
    if (colon == 0) return null;
    // Ignore Windows drive letters like C:\foo
    if (colon == 1 && ((id[0] >= 'a' && id[0] <= 'z') || (id[0] >= 'A' && id[0] <= 'Z'))) {
        if (id.len > 2 && (id[2] == '/' || id[2] == '\\')) return null;
    }
    for (i of 0..colon) {
        const c = id[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (i > 0 && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'));
        if (!ok) return null;
    }
    return id[0..colon];
}

pub fn isRelativeSpecifier(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (specifier[0] != '.') return false;
    if (specifier.len == 1 || specifier[1] == '/') return true;
    if (specifier[1] == '.' && (specifier.len == 2 || specifier[2] == '/')) return true;
    return false;
}

pub fn shouldBeTreatedAsRelativeOrAbsolutePath(specifier: []const u8): bool {
    if (specifier.len == 0) return false;
    if (specifier[0] == '/') return true;
    return isRelativeSpecifier(specifier);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn percentDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try out.append(alloc, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn fileURLToPath(alloc: std.mem.Allocator, id: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, id, "file://")) {
        let rest = id[7..id.len];
        if (std.mem.startsWith(u8, rest, "localhost/")) {
            rest = rest[9..rest.len];
        }
        return try percentDecode(alloc, rest);
    }
    return try normalizeSlash(alloc, id);
}

pub fn pathToFileURL(alloc: std.mem.Allocator, id: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, id, "file://")) {
        return try alloc.dupe(u8, id);
    }
    const norm = try normalizeSlash(alloc, id);
    defer alloc.free(norm);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "file://");
    if (norm.len == 0 || norm[0] != '/') {
        try out.append(alloc, '/');
    }
    const hex_chars = "0123456789ABCDEF";
    for (i of 0..norm.len) {
        const c = norm[i];
        if (c == '%' || c == '#' || c == '?' || c == ' ') {
            try out.append(alloc, '%');
            try out.append(alloc, hex_chars[c >> 4]);
            try out.append(alloc, hex_chars[c & 0x0F]);
        } else {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn isInvalidUriComponentChar(c: u8): bool {
    if (c <= 0x1F || c == 0x7F) return true;
    return c == '"' || c == '#' || c == '$' || c == '&' || c == '*' ||
        c == '+' || c == ',' || c == '/' || c == ':' || c == ';' ||
        c == '<' || c == '=' || c == '>' || c == '?' || c == '@' ||
        c == '[' || c == '\\' || c == ']' || c == '^' || c == '`' ||
        c == '{' || c == '|' || c == '}';
}

pub fn sanitizeURIComponent(alloc: std.mem.Allocator, name: []const u8, replacement: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < name.len) {
        if (isInvalidUriComponentChar(name[i])) {
            while (i < name.len && isInvalidUriComponentChar(name[i])) i += 1;
            try out.appendSlice(alloc, replacement);
        } else {
            try out.append(alloc, name[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn sanitizeFilePath(alloc: std.mem.Allocator, file_path: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, file_path, '/');
    let first = true;
    while (seg := it.next()) {
        if (!first) try out.append(alloc, '/');
        first = false;
        const clean = try sanitizeURIComponent(alloc, seg, "_");
        defer alloc.free(clean);
        try out.appendSlice(alloc, clean);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn normalizeid(alloc: std.mem.Allocator, id: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, id, "node:") ||
        std.mem.startsWith(u8, id, "file:") ||
        std.mem.startsWith(u8, id, "data:") ||
        std.mem.startsWith(u8, id, "http:") ||
        std.mem.startsWith(u8, id, "https:"))
    {
        return try alloc.dupe(u8, id);
    }
    if (isNodeBuiltin(id)) {
        return try std.fmt.allocPrint(alloc, "node:{s}", .{ id });
    }
    if (std.mem.startsWith(u8, id, "/")) {
        return try pathToFileURL(alloc, id);
    }
    return try alloc.dupe(u8, id);
}

pub fn toDataURL(alloc: std.mem.Allocator, code: []const u8): ![]u8 {
    const enc_len = std.base64.standard.Encoder.calcSize(code.len);
    const prefix = "data:text/javascript;base64,";
    let out = try alloc.alloc(u8, prefix.len + enc_len);
    @memcpy(out[0..prefix.len], prefix);
    * = std.base64.standard.Encoder.encode(out[prefix.len..], code);
    return out;
}

pub fn mimeToFormat(mime: []const u8): ModuleFormat {
    const t = trim(mime);
    if (eqIgnoreCase(t, "text/javascript") || eqIgnoreCase(t, "application/javascript") || eqIgnoreCase(t, "application/ecmascript")) {
        return ModuleFormat.module;
    }
    if (eqIgnoreCase(t, "application/json")) return ModuleFormat.json;
    if (eqIgnoreCase(t, "application/wasm")) return ModuleFormat.wasm;
    return ModuleFormat.unknown;
}

pub fn getDataProtocolModuleFormat(data_url: []const u8): ModuleFormat {
    if (!std.mem.startsWith(u8, data_url, "data:")) return ModuleFormat.unknown;
    const rest = data_url[5..data_url.len];
    const comma = std.mem.indexOfScalar(u8, rest, ',') orelse return ModuleFormat.unknown;
    const meta = rest[0..comma];
    const semi = std.mem.indexOfScalar(u8, meta, ';');
    const mime = if (semi != null) meta[0..semi.?] else meta;
    return mimeToFormat(mime);
}

pub fn getFileExtensionFormat(filepath: []const u8): ModuleFormat {
    const ext = std.fs.path.extension(filepath);
    if (std.mem.eql(u8, ext, ".mjs")) return ModuleFormat.module;
    if (std.mem.eql(u8, ext, ".cjs")) return ModuleFormat.commonjs;
    if (std.mem.eql(u8, ext, ".json")) return ModuleFormat.json;
    if (std.mem.eql(u8, ext, ".wasm")) return ModuleFormat.wasm;
    if (std.mem.eql(u8, ext, ".js")) return ModuleFormat.commonjs;
    return ModuleFormat.unknown;
}

pub struct NodeModulePath {
    pub dir: []const u8,
    pub name: []const u8,
    pub subpath: []const u8,
}

pub fn parseNodeModulePath(p: []const u8): NodeModulePath? {
    const marker = "/node_modules/";
    const idx = std.mem.lastIndexOf(u8, p, marker) orelse return null;
    const dir = p[0..idx + marker.len];
    const rest = p[idx + marker.len..p.len];
    if (rest.len == 0) return null;

    if (rest[0] == '@') {
        const s1 = std.mem.indexOfScalar(u8, rest, '/') orelse return null;
        const after1 = rest[s1 + 1..rest.len];
        const s2 = std.mem.indexOfScalar(u8, after1, '/');
        if (s2 != null) {
            const name_end = s1 + 1 + s2.?;
            return NodeModulePath { dir: dir, name: rest[0..name_end], subpath: rest[name_end..rest.len] };
        }
        return NodeModulePath { dir: dir, name: rest, subpath: "" };
    }

    const s1 = std.mem.indexOfScalar(u8, rest, '/');
    if (s1 != null) {
        return NodeModulePath { dir: dir, name: rest[0..s1.?], subpath: rest[s1.?..rest.len] };
    }
    return NodeModulePath { dir: dir, name: rest, subpath: "" };
}

pub fn fileExistsSync(filepath: []const u8): bool {
    if (filepath.len == 0 || filepath.len >= 4096) return false;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..filepath.len], filepath);
    buf[filepath.len] = 0;
    const path_z: [*:0]const u8 = buf[0..filepath.len :0].ptr;
    return std.c.access(path_z, 0) == 0;
}

pub fn readFileTextSync(alloc: std.mem.Allocator, filepath: []const u8): !([]u8)? {
    if (filepath.len == 0 || filepath.len >= 4096) return null;
    let path_buf: [4096]u8 = undefined;
    @memcpy(path_buf[0..filepath.len], filepath);
    path_buf[filepath.len] = 0;
    const path_z: [*:0]const u8 = path_buf[0..filepath.len :0].ptr;
    const z_flags = std.c.O{ .ACCMODE = .RDONLY, .CLOEXEC = true };
    const fd = std.c.open(path_z, z_flags, @as(std.c.mode_t, 0));
    if (fd < 0) return null;
    defer { * = std.c.close(fd); }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &chunk, chunk.len);
        if (n < 0) return null;
        if (n == 0) break;
        try out.appendSlice(alloc, chunk[0..(n as usize)]);
    }
    return try out.toOwnedSlice(alloc);
}

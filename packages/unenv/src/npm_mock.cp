// packages/unenv/src/npm_mock.cp
// unenv `runtime/node/url`, `runtime/node/module`, `runtime/mock/*`,
// and `runtime/npm/*` (mime, debug, consola, fsevents) shims.

import { isNodeBuiltin } from "./env.cp";

const std = @import("std");

// --- url (runtime/node/url) ---

pub fn fileURLToPath(alloc: std.mem.Allocator, url: []const u8): ![]u8 {
    if (!std.mem.startsWith(u8, url, "file://")) return error.InvalidFileUrl;
    let rest = url["file://".len..];
    if (std.mem.startsWith(u8, rest, "localhost/")) {
        rest = rest["localhost".len..];
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '%' and i + 2 < rest.len) {
            const hi = parseHexNibble(rest[i + 1]);
            const lo = parseHexNibble(rest[i + 2]);
            if (hi != null and lo != null) {
                try out.append(alloc, (hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.append(alloc, rest[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn pathToFileURL(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "file://");
    if (path.len == 0 or path[0] != '/') try out.append(alloc, '/');
    for (b of path) {
        if (b == ' ' or b == '%' or b == '#' or b == '?') {
            try out.append(alloc, '%');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        } else {
            try out.append(alloc, b);
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

// --- module (runtime/node/module) ---

pub fn isBuiltin(id: []const u8): bool {
    return isNodeBuiltin(id);
}

// --- mock (runtime/mock/*) ---

pub fn noop() {}

pub fn notImplemented(name: []const u8): !void {
    * = name;
    return error.NotImplemented;
}

pub struct MockProxy {
    name: []const u8,
    access_count: u64 = 0,

    pub static fn init(name: []const u8): MockProxy {
        return .{ name: name, access_count: 0 };
    }

    pub fn access(*_, prop: []const u8): []const u8 {
        _.access_count += 1;
        return prop;
    }
}

// --- npm/debug & npm/consola & npm/mime ---

pub struct DebugLogger {
    namespace: []const u8,
    enabled: bool = false,
    log_count: u64 = 0,

    pub static fn init(namespace: []const u8, enabled: bool): DebugLogger {
        return .{ namespace: namespace, enabled: enabled, log_count: 0 };
    }

    pub fn log(*_, msg: []const u8): bool {
        * = msg;
        if (!_.enabled) return false;
        _.log_count += 1;
        return true;
    }
}

pub fn lookupMimeExtension(ext: []const u8): ([]const u8)? {
    const clean = if (ext.len > 0 and ext[0] == '.') ext[1..] else ext;
    if (std.ascii.eqlIgnoreCase(clean, "html") or std.ascii.eqlIgnoreCase(clean, "htm")) return "text/html";
    if (std.ascii.eqlIgnoreCase(clean, "css")) return "text/css";
    if (std.ascii.eqlIgnoreCase(clean, "js") or std.ascii.eqlIgnoreCase(clean, "mjs")) return "text/javascript";
    if (std.ascii.eqlIgnoreCase(clean, "json")) return "application/json";
    if (std.ascii.eqlIgnoreCase(clean, "txt")) return "text/plain";
    if (std.ascii.eqlIgnoreCase(clean, "xml")) return "application/xml";
    if (std.ascii.eqlIgnoreCase(clean, "svg")) return "image/svg+xml";
    if (std.ascii.eqlIgnoreCase(clean, "png")) return "image/png";
    if (std.ascii.eqlIgnoreCase(clean, "jpg") or std.ascii.eqlIgnoreCase(clean, "jpeg")) return "image/jpeg";
    if (std.ascii.eqlIgnoreCase(clean, "gif")) return "image/gif";
    if (std.ascii.eqlIgnoreCase(clean, "webp")) return "image/webp";
    if (std.ascii.eqlIgnoreCase(clean, "wasm")) return "application/wasm";
    if (std.ascii.eqlIgnoreCase(clean, "pdf")) return "application/pdf";
    return null;
}

pub const ConsolaLevel = enum(u8) {
    fatal = 0,
    err = 0,
    warn = 1,
    log = 2,
    info = 3,
    debug = 4,
    trace = 5,
};

pub struct ConsolaShim {
    level: u8 = 3,
    messages_logged: u64 = 0,

    pub static fn init(level: u8): ConsolaShim {
        return .{ level: level, messages_logged: 0 };
    }

    pub fn emit(*_, lvl: u8, msg: []const u8): bool {
        * = msg;
        if (lvl > _.level) return false;
        _.messages_logged += 1;
        return true;
    }
}

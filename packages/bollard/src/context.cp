// Docker CLI context resolution.
// Mirrors `crates.io/bollard@0.22.0/src/context.rs`.
//
// Resolves the Docker daemon host using the same precedence as the Docker CLI:
// 1. `DOCKER_HOST` environment variable.
// 2. Context named by `DOCKER_CONTEXT`.
// 3. `currentContext` field of `$DOCKER_CONFIG/config.json` (defaulting to `~/.docker`).
// 4. Platform-specific default (`DEFAULT_DOCKER_HOST`).

const std = @import("std");
const builtin = @import("builtin");
import { BollardError } from "./errors.cp";

pub const DEFAULT_CONTEXT: []const u8 = "default";

/// Parsed `~/.docker/config.json` relevant context settings.
pub struct DockerCliConfig {
    pub current_context: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (c := _.current_context) {
            unsafe { alloc.free(c); }
            _.current_context = null;
        }
    }
}

/// Parsed `$DOCKER_CONFIG/contexts/meta/<hash>/meta.json` descriptor.
pub struct DockerContextMeta {
    pub name: []u8,
    pub docker_host: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (h := _.docker_host) unsafe { alloc.free(h); }
        _.name = [];
        _.docker_host = null;
    }
}

/// Result of resolving a Docker host string.
pub struct ResolveHostResult {
    pub ok: bool,
    pub host: []u8,
    pub err: BollardError,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) {
            unsafe { alloc.free(_.host); }
            _.host = [];
        }
    }
}

/// Locate the user home directory from environment variables (`HOME` on Unix, `USERPROFILE` on Windows).
pub fn homeDirAlloc(alloc: std.mem.Allocator): !([]u8)? {
    const key = if (builtin.os.tag == .windows) "USERPROFILE" else "HOME";
    const val = std.process.getEnvVarOwned(alloc, key) catch return null;
    if (val.len == 0) {
        unsafe { alloc.free(val); }
        return null;
    }
    return val;
}

/// Locate the Docker config directory: `$DOCKER_CONFIG` if non-empty, else `$HOME/.docker`.
pub fn dockerConfigDirAlloc(alloc: std.mem.Allocator): !([]u8)? {
    if (dir := std.process.getEnvVarOwned(alloc, "DOCKER_CONFIG") catch null) {
        if (dir.len > 0) {
            return dir;
        }
        unsafe { alloc.free(dir); }
    }

    const home = (try homeDirAlloc(alloc)) orelse return null;
    defer { unsafe { alloc.free(home); } }
    return try std.fs.path.join(alloc, &.{ home, ".docker" });
}

/// Extract a JSON string value for a given key name (lightweight zero-dependency JSON field extractor
/// supporting escaped quotes and nested objects).
pub fn extractJsonStringFieldAlloc(alloc: std.mem.Allocator, json_text: []const u8, field_name: []const u8): !([]u8)? {
    const needle = try std.fmt.allocPrint(alloc, "\"{s}\"", .{ field_name });
    defer { unsafe { alloc.free(needle); } }

    let search_pos: usize = 0;
    while (search_pos < json_text.len) {
        const idx = std.mem.indexOfPos(u8, json_text, search_pos, needle) orelse return null;
        let p = idx + needle.len;
        while (p < json_text.len && isJsonWs(json_text[p])) p += 1;
        if (p >= json_text.len || json_text[p] != ':') {
            search_pos = idx + needle.len;
            continue;
        }
        p += 1;
        while (p < json_text.len && isJsonWs(json_text[p])) p += 1;
        if (p >= json_text.len || json_text[p] != '"') {
            return null;
        }
        p += 1;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        while (p < json_text.len) {
            const c = json_text[p];
            if (c == '\\' && p + 1 < json_text.len) {
                const next_c = json_text[p + 1];
                if (next_c == '"' || next_c == '\\' || next_c == '/') {
                    try out.append(alloc, next_c);
                } else if (next_c == 'n') {
                    try out.append(alloc, '\n');
                } else if (next_c == 'r') {
                    try out.append(alloc, '\r');
                } else if (next_c == 't') {
                    try out.append(alloc, '\t');
                } else {
                    try out.append(alloc, next_c);
                }
                p += 2;
                continue;
            }
            if (c == '"') {
                return try out.toOwnedSlice(alloc);
            }
            try out.append(alloc, c);
            p += 1;
        }
        out.deinit(alloc);
        return null;
    }
    return null;
}

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/// Parse a Docker CLI `config.json` payload to extract `currentContext`.
pub fn parseDockerCliConfig(alloc: std.mem.Allocator, json_text: []const u8): !DockerCliConfig {
    let ctx = try extractJsonStringFieldAlloc(alloc, json_text, "currentContext");
    if (c := ctx) {
        if (c.len == 0) {
            unsafe { alloc.free(c); }
            ctx = null;
        }
    }
    return DockerCliConfig { current_context: ctx };
}

/// Parse a Docker context `meta.json` payload to extract `Name` and `Endpoints.docker.Host`.
pub fn parseContextMeta(alloc: std.mem.Allocator, json_text: []const u8): !DockerContextMeta? {
    const name = (try extractJsonStringFieldAlloc(alloc, json_text, "Name")) orelse return null;
    errdefer { unsafe { alloc.free(name); } }
    let host: ([]u8)? = null;
    if (docker_pos := std.mem.indexOf(u8, json_text, "\"docker\"")) {
        host = try extractJsonStringFieldAlloc(alloc, json_text[docker_pos..], "Host");
    } else {
        host = try extractJsonStringFieldAlloc(alloc, json_text, "Host");
    }
    return DockerContextMeta {
        name: name,
        docker_host: host,
    };
}

/// Read `currentContext` from a specific Docker config directory's `config.json`.
pub fn currentContextFromConfigDir(alloc: std.mem.Allocator, config_dir: []const u8): !([]u8)? {
    const path = try std.fs.path.join(alloc, &.{ config_dir, "config.json" });
    defer { unsafe { alloc.free(path); } }
    const contents = std.fs.cwd().readFileAlloc(alloc, path, 1024 * 1024) catch return null;
    defer { unsafe { alloc.free(contents); } }
    let cfg = try parseDockerCliConfig(alloc, contents);
    const result = cfg.current_context;
    cfg.current_context = null;
    return result;
}

/// Read `currentContext` from `$DOCKER_CONFIG/config.json` (or `~/.docker/config.json`).
pub fn currentContextFromConfig(alloc: std.mem.Allocator): !([]u8)? {
    const dir = (try dockerConfigDirAlloc(alloc)) orelse return null;
    defer { unsafe { alloc.free(dir); } }
    return currentContextFromConfigDir(alloc, dir);
}

/// Look up a named context under `<config_dir>/contexts/meta/*/meta.json` and return its `Endpoints.docker.Host`.
pub fn lookupContextHostInDir(alloc: std.mem.Allocator, config_dir: []const u8, name: []const u8): !([]u8)? {
    const meta_root = try std.fs.path.join(alloc, &.{ config_dir, "contexts", "meta" });
    defer { unsafe { alloc.free(meta_root); } }

    let dir = std.fs.cwd().openDir(meta_root, .{ .iterate = true }) catch return null;
    defer dir.close();

    let iter = dir.iterate();
    while (entry := iter.next() catch null) {
        if (entry.kind != .directory) continue;
        const meta_path = try std.fs.path.join(alloc, &.{ meta_root, entry.name, "meta.json" });
        defer { unsafe { alloc.free(meta_path); } }

        const contents = std.fs.cwd().readFileAlloc(alloc, meta_path, 1024 * 1024) catch continue;
        defer { unsafe { alloc.free(contents); } }

        if (parsed := try parseContextMeta(alloc, contents)) {
            let meta = parsed;
            if (std.mem.eql(u8, meta.name, name)) {
                const found_host = meta.docker_host;
                meta.docker_host = null;
                meta.deinit(alloc);
                return found_host;
            }
            meta.deinit(alloc);
        }
    }
    return null;
}

/// Look up a named context in the active `$DOCKER_CONFIG` directory.
pub fn lookupContextHost(alloc: std.mem.Allocator, name: []const u8): !([]u8)? {
    const dir = (try dockerConfigDirAlloc(alloc)) orelse return null;
    defer { unsafe { alloc.free(dir); } }
    return lookupContextHostInDir(alloc, dir, name);
}

/// Resolve a context name to its Docker endpoint host using a specific config directory.
pub fn hostForContextInDir(
    alloc: std.mem.Allocator,
    config_dir: ([]const u8)?,
    name: []const u8,
    default_host: []const u8,
): !ResolveHostResult {
    if (name.len == 0 || std.mem.eql(u8, name, DEFAULT_CONTEXT)) {
        return ResolveHostResult {
            ok: true,
            host: try unsafe { alloc.dupe(u8, default_host) },
            err: BollardError.ok(),
        };
    }
    const found = if (dir := config_dir)
        try lookupContextHostInDir(alloc, dir, name)
    else
        try lookupContextHost(alloc, name);

    if (h := found) {
        return ResolveHostResult {
            ok: true,
            host: h,
            err: BollardError.ok(),
        };
    }
    return ResolveHostResult {
        ok: false,
        host: [],
        err: BollardError.dockerContextNotFound(name),
    };
}

/// Resolve a context name to its Docker endpoint host.
pub fn hostForContext(alloc: std.mem.Allocator, name: []const u8, default_host: []const u8): !ResolveHostResult {
    return hostForContextInDir(alloc, null, name, default_host);
}

/// Return the name of the current Docker context (`DOCKER_CONTEXT` env, else `currentContext` in `config.json`).
pub fn currentContextName(alloc: std.mem.Allocator): !([]u8)? {
    if (val := std.process.getEnvVarOwned(alloc, "DOCKER_CONTEXT") catch null) {
        if (val.len > 0) return val;
        unsafe { alloc.free(val); }
    }
    return currentContextFromConfig(alloc);
}

/// Resolve the Docker daemon host using full Docker CLI precedence rules.
pub fn resolveHost(alloc: std.mem.Allocator, default_host: []const u8): !ResolveHostResult {
    if (host := std.process.getEnvVarOwned(alloc, "DOCKER_HOST") catch null) {
        if (host.len > 0) {
            return ResolveHostResult {
                ok: true,
                host: host,
                err: BollardError.ok(),
            };
        }
        unsafe { alloc.free(host); }
    }

    if (ctx_name := try currentContextName(alloc)) {
        defer { unsafe { alloc.free(ctx_name); } }
        return hostForContext(alloc, ctx_name, default_host);
    }

    return ResolveHostResult {
        ok: true,
        host: try unsafe { alloc.dupe(u8, default_host) },
        err: BollardError.ok(),
    };
}

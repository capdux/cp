import { sha512 } from "cap:crypto";
import { PackageMeta, RcConfig, EnvConfig } from "./types.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub const DEFAULT_PACKAGE_TEMPLATE: []const u8 = "{name}-v{version}-{runtime}-v{abi}-{platform}{libc}-{arch}.tar.gz";

pub fn stripScope(pkg_name: []const u8): []const u8 {
    if (pkg_name.len > 0 && pkg_name[0] == '@') {
        if (slash := std.mem.indexOfScalar(u8, pkg_name, '/')) {
            return pkg_name[slash + 1..];
        }
    }
    return pkg_name;
}

pub fn trimSlashes(str: []const u8): []const u8 {
    let s = str;
    if (std.mem.startsWith(u8, s, "./")) {
        s = s[2..];
    } else if (std.mem.startsWith(u8, s, "/")) {
        s = s[1..];
    }
    if (s.len > 0 && s[s.len - 1] == '/') {
        s = s[0..s.len - 1];
    }
    return s;
}

pub fn githubFromRepo(allocator: std.mem.Allocator, repo_url: ([]const u8)?): ![]u8 {
    const raw = repo_url orelse return try unsafe { allocator.dupe(u8, "") };
    let s = raw;
    if (std.mem.startsWith(u8, s, "git+")) s = s[4..];
    if (std.mem.startsWith(u8, s, "git://")) {
        let rest = s[6..];
        if (std.mem.endsWith(u8, rest, ".git")) rest = rest[0..rest.len - 4];
        return try std.fmt.allocPrint(allocator, "https://{s}", .{rest});
    }
    if (std.mem.endsWith(u8, s, ".git")) s = s[0..s.len - 4];
    if (std.mem.startsWith(u8, s, "github:")) {
        return try std.fmt.allocPrint(allocator, "https://github.com/{s}", .{s[7..]});
    }
    return try unsafe { allocator.dupe(u8, s) };
}

pub fn getEnvPrefix(allocator: std.mem.Allocator, pkg_name: []const u8): ![]u8 {
    let buf = OwnedBytes.init(allocator);
    try buf.appendSlice("npm_config_");
    let first = true;
    for (ch of pkg_name) {
        const is_alnum = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        const mapped: u8 = if (is_alnum) ch else '_';
        if (first && mapped == '_') {
            first = false;
            continue;
        }
        first = false;
        try buf.appendByte(mapped);
    }
    return try buf.toOwnedSlice();
}

pub fn urlTemplate(allocator: std.mem.Allocator, pkg: *const PackageMeta, opts: *const RcConfig, env: *const EnvConfig): ![]u8 {
    if (dl := opts.download) {
        if (dl.len > 0) return try unsafe { allocator.dupe(u8, dl) };
    }
    if (mirror := env.host_mirror) {
        if (mirror.len > 0) {
            return try std.fmt.allocPrint(allocator, "{s}/{{tag_prefix}}{{version}}/{s}", .{
                trimSlashes(mirror),
                DEFAULT_PACKAGE_TEMPLATE,
            });
        }
    }
    if (bin := pkg.binary) {
        if (host := bin.host) {
            let parts = ManagedVec<[]const u8>.init(allocator);
            const h = trimSlashes(host);
            if (h.len > 0) try parts.push(h);
            if (rp := bin.remote_path) {
                const r = trimSlashes(rp);
                if (r.len > 0) try parts.push(r);
            }
            const pn = if (custom_pn := bin.package_name) trimSlashes(custom_pn) else DEFAULT_PACKAGE_TEMPLATE;
            if (pn.len > 0) try parts.push(pn);
            return try std.mem.join(allocator, "/", parts.items);
        }
    }
    const gh = try githubFromRepo(allocator, pkg.repository);
    defer { unsafe { allocator.free(gh); } }
    return try std.fmt.allocPrint(allocator, "{s}/releases/download/{{tag_prefix}}{{version}}/{s}", .{
        gh,
        DEFAULT_PACKAGE_TEMPLATE,
    });
}

fn splitVersionPart(ver: []const u8, idx: usize): []const u8 {
    let core = ver;
    if (dash := std.mem.indexOfScalar(u8, core, '-')) core = core[0..dash];
    if (plus := std.mem.indexOfScalar(u8, core, '+')) core = core[0..plus];
    let it = std.mem.splitScalar(u8, core, '.');
    let cur: usize = 0;
    while (part := it.next()) {
        if (cur == idx) return part;
        cur += 1;
    }
    return "";
}

fn replaceToken(allocator: std.mem.Allocator, src: []const u8, key: []const u8, val: []const u8): ![]u8 {
    const needle = try std.fmt.allocPrint(allocator, "{{{s}}}", .{key});
    defer { unsafe { allocator.free(needle); } }
    return try std.mem.replaceOwned(u8, allocator, src, needle, val);
}

pub fn getDownloadUrl(allocator: std.mem.Allocator, pkg: *const PackageMeta, opts: *const RcConfig, env: *const EnvConfig): ![]u8 {
    let current = try urlTemplate(allocator, pkg, opts, env);
    errdefer { unsafe { allocator.free(current); } }

    const pkg_name = stripScope(pkg.name);
    const config_str: []const u8 = if (opts.debug) "Debug" else "Release";
    const mod_name: []const u8 = if (bin := pkg.binary) (bin.module_name orelse "") else "";
    const pre: []const u8 = if (d := std.mem.indexOfScalar(u8, pkg.version, '-')) pkg.version[d + 1..] else "";
    const build: []const u8 = if (p := std.mem.indexOfScalar(u8, pkg.version, '+')) pkg.version[p + 1..] else "";

    const pairs: [15][2][]const u8 = [
        [ "name", pkg_name ],
        [ "package_name", pkg_name ],
        [ "version", pkg.version ],
        [ "major", splitVersionPart(pkg.version, 0) ],
        [ "minor", splitVersionPart(pkg.version, 1) ],
        [ "patch", splitVersionPart(pkg.version, 2) ],
        [ "prerelease", pre ],
        [ "build", build ],
        [ "abi", if (opts.abi.len > 0) opts.abi else opts.node_abi ],
        [ "node_abi", opts.node_abi ],
        [ "runtime", if (opts.runtime.len > 0) opts.runtime else "node" ],
        [ "platform", opts.platform ],
        [ "arch", opts.arch ],
        [ "libc", opts.libc ],
        [ "configuration", config_str ],
    ];

    for (pair of pairs) {
        const next = try replaceToken(allocator, current, pair[0], pair[1]);
        unsafe { allocator.free(current); }
        current = next;
    }
    const next_mod = try replaceToken(allocator, current, "module_name", mod_name);
    unsafe { allocator.free(current); }
    current = next_mod;

    const next_tag = try replaceToken(allocator, current, "tag_prefix", opts.tag_prefix);
    unsafe { allocator.free(current); }
    return next_tag;
}

pub fn getApiUrl(allocator: std.mem.Allocator, pkg: *const PackageMeta): ![]u8 {
    const gh = try githubFromRepo(allocator, pkg.repository);
    defer { unsafe { allocator.free(gh); } }
    const replaced = try std.mem.replaceOwned(u8, allocator, gh, "github.com", "api.github.com/repos");
    defer { unsafe { allocator.free(replaced); } }
    return try std.fmt.allocPrint(allocator, "{s}/releases", .{replaced});
}

pub fn getAssetUrl(allocator: std.mem.Allocator, pkg: *const PackageMeta, asset_id: u64): ![]u8 {
    const api = try getApiUrl(allocator, pkg);
    defer { unsafe { allocator.free(api); } }
    return try std.fmt.allocPrint(allocator, "{s}/assets/{d}", .{ api, asset_id });
}

pub fn npmCache(allocator: std.mem.Allocator, env: *const EnvConfig): ![]u8 {
    if (c := env.npm_config_cache) {
        if (c.len > 0) return try unsafe { allocator.dupe(u8, c) };
    }
    if (app := env.appdata) {
        if (app.len > 0) return try std.fs.path.join(allocator, &.{ app, "npm-cache" });
    }
    return try std.fs.path.join(allocator, &.{ env.home_dir, ".npm" });
}

pub fn prebuildCache(allocator: std.mem.Allocator, env: *const EnvConfig): ![]u8 {
    const base = try npmCache(allocator, env);
    defer { unsafe { allocator.free(base); } }
    return try std.fs.path.join(allocator, &.{ base, "_prebuilds" });
}

fn sanitizeBasename(allocator: std.mem.Allocator, url: []const u8): ![]u8 {
    const base = std.fs.path.basename(url);
    let out = OwnedBytes.init(allocator);
    let in_dash = false;
    for (ch of base) {
        const ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.';
        if (ok) {
            try out.appendByte(ch);
            in_dash = false;
        } else if (!in_dash) {
            try out.appendByte('-');
            in_dash = true;
        }
    }
    return try out.toOwnedSlice();
}

pub fn cachedPrebuild(allocator: std.mem.Allocator, url: []const u8, env: *const EnvConfig): ![]u8 {
    const hex = sha512(url);
    const prefix = if (hex.len >= 6) hex[0..6] else hex;
    const clean = try sanitizeBasename(allocator, url);
    defer { unsafe { allocator.free(clean); } }
    const cache_dir = try prebuildCache(allocator, env);
    defer { unsafe { allocator.free(cache_dir); } }
    const fname = try std.fmt.allocPrint(allocator, "{s}-{s}", .{ prefix, clean });
    defer { unsafe { allocator.free(fname); } }
    return try std.fs.path.join(allocator, &.{ cache_dir, fname });
}

pub fn localPrebuild(allocator: std.mem.Allocator, url: []const u8, opts: *const RcConfig, env: *const EnvConfig): ![]u8 {
    const prefix = env.local_prebuilds_env orelse opts.local_prebuilds;
    const base = std.fs.path.basename(url);
    return try std.fs.path.join(allocator, &.{ prefix, base });
}

pub fn tempFile(allocator: std.mem.Allocator, cached: []const u8, pid: u32, rand_tag: u64): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s}.{d}-{x}.tmp", .{ cached, pid, rand_tag });
}

pub fn packageOrigin(env: *const EnvConfig, pkg: *const PackageMeta): ([]const u8)? {
    if (f := pkg.from) {
        if (f.len > 0) return f;
    }
    if (f := env.npm_package_from) {
        if (f.len > 0) return f;
    }
    if (r := env.npm_package_resolved) {
        if (r.len > 0) return r;
    }
    return null;
}

pub fn noPrebuiltsMessage(allocator: std.mem.Allocator, opts: *const RcConfig): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "No prebuilt binaries found (target={s} runtime={s} arch={s} libc={s} platform={s})",
        .{ opts.target, opts.runtime, opts.arch, opts.libc, opts.platform },
    );
}

pub fn invalidArchiveMessage(): []const u8 {
    return "Missing .node file in archive";
}

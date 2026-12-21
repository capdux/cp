// Source: npm/registry-auth-token@5.1.1 (https://github.com/rexxars/registry-auth-token, MIT) | Upstream LOC: 164 -> CP LOC: 191 (116.5%)
const std = @import("std");
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { IniDoc } from "cap:ini";

pub const DEFAULT_REGISTRY: []const u8 = "https://registry.npmjs.org/";

const TOKEN_KEY: []const u8 = ":_authToken";
const LEGACY_TOKEN_KEY: []const u8 = ":_auth";
const USER_KEY: []const u8 = ":username";
const PASSWORD_KEY: []const u8 = ":_password";

pub enum AuthType { Bearer, Basic }

pub struct KvEntry { key: []const u8; value: []const u8; }

pub struct AuthToken {
    token: []u8;
    kind: AuthType;
    username: ([]u8)?;
    password: ([]u8)?;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.token); }
        if (u := _.username) unsafe { alloc.free(u); }
        if (p := _.password) unsafe { alloc.free(p); }
    }
}

pub struct AuthOptions {
    npmrc: []const KvEntry = &.{};
    recursive: bool = false;
    env: []const KvEntry = &.{};
}

fn lookupEntry(entries: []const KvEntry, key: []const u8): ([]const u8)? {
    let i: usize = entries.len;
    while (i > 0) {
        i -= 1;
        if (std.mem.eql(u8, entries[i].key, key)) return entries[i].value;
    }
    return null;
}

pub fn parseNpmrc(alloc: std.mem.Allocator, content: []const u8): ![]KvEntry {
    let list: std.ArrayList(KvEntry) = .empty;
    errdefer {
        for (item of list.items) { unsafe { alloc.free(item.key); } unsafe { alloc.free(item.value); } }
        list.deinit(alloc);
    }
    let it = std.mem.splitScalar(u8, content, '\n');
    while (raw_line := it.next()) {
        const trimmed = std.mem.trim(u8, raw_line, " \t\r");
        if (trimmed.len == 0 || trimmed[0] == '#' || trimmed[0] == ';') continue;
        const eq = std.mem.indexOfScalar(u8, trimmed, '=') orelse continue;
        const k = try unsafe { alloc.dupe(u8, std.mem.trim(u8, trimmed[0..eq], " \t")) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, std.mem.trim(u8, trimmed[eq + 1 ..], " \t\"'")) };
        try list.append(alloc, KvEntry { key: k, value: v });
    }
    return list.toOwnedSlice(alloc);
}

pub fn freeNpmrc(alloc: std.mem.Allocator, entries: []KvEntry) {
    for (item of entries) { unsafe { alloc.free(item.key); } unsafe { alloc.free(item.value); } }
    unsafe { alloc.free(entries); }
}

fn replaceEnvVar(alloc: std.mem.Allocator, raw: []const u8, env: []const KvEntry): !([]u8)? {
    if (raw.len >= 2 && raw[0] == '$') {
        let name = raw[1..];
        if (name.len >= 2 && name[0] == '{' && name[name.len - 1] == '}') name = name[1..name.len - 1];
        if (val := lookupEntry(env, name)) return try unsafe { alloc.dupe(u8, val) };
        return null;
    }
    return try unsafe { alloc.dupe(u8, raw) };
}

fn lookupWithSlash(alloc: std.mem.Allocator, npmrc: []const KvEntry, reg_url: []const u8, suffix: []const u8): !([]const u8)? {
    const k1 = try std.mem.concat(alloc, u8, &.{ reg_url, suffix });
    defer { unsafe { alloc.free(k1); } }
    if (v1 := lookupEntry(npmrc, k1)) return v1;
    const k2 = try std.mem.concat(alloc, u8, &.{ reg_url, "/", suffix });
    defer { unsafe { alloc.free(k2); } }
    return lookupEntry(npmrc, k2);
}

fn getAuthInfoForUrl(alloc: std.mem.Allocator, reg_url: []const u8, npmrc: []const KvEntry, env: []const KvEntry): !(AuthToken?) {
    if (raw_tok := try lookupWithSlash(alloc, npmrc, reg_url, TOKEN_KEY)) {
        if (tok := try replaceEnvVar(alloc, raw_tok, env)) {
            return AuthToken { token: tok, kind: .Bearer, username: null, password: null };
        }
    }
    const raw_user = try lookupWithSlash(alloc, npmrc, reg_url, USER_KEY);
    const raw_pass = try lookupWithSlash(alloc, npmrc, reg_url, PASSWORD_KEY);
    if (raw_user != null && raw_pass != null) {
        const user = raw_user.?;
        if (pass_b64 := try replaceEnvVar(alloc, raw_pass.?, env)) {
            defer { unsafe { alloc.free(pass_b64); } }
            const pass = try decodeAlloc(alloc, pass_b64, Base64Variant.Standard);
            errdefer { unsafe { alloc.free(pass); } }
            const combined = try std.mem.concat(alloc, u8, &.{ user, ":", pass });
            defer { unsafe { alloc.free(combined); } }
            const tok = try encodeAlloc(alloc, combined, Base64Variant.Standard);
            errdefer { unsafe { alloc.free(tok); } }
            const user_copy = try unsafe { alloc.dupe(u8, user) };
            return AuthToken { token: tok, kind: .Basic, username: user_copy, password: pass };
        }
    }
    if (raw_legacy := try lookupWithSlash(alloc, npmrc, reg_url, LEGACY_TOKEN_KEY)) {
        if (tok := try replaceEnvVar(alloc, raw_legacy, env)) {
            return AuthToken { token: tok, kind: .Basic, username: null, password: null };
        }
    }
    return null;
}

struct HostPath { host: []const u8; path: []const u8; }

fn splitHostAndPath(raw_url: []const u8): HostPath {
    let rest = raw_url;
    if (idx := std.mem.indexOf(u8, rest, "://")) {
        rest = rest[idx + 3..];
    } else if (std.mem.startsWith(u8, rest, "//")) {
        rest = rest[2..];
    }
    if (q := std.mem.indexOfAny(u8, rest, "?#")) rest = rest[0..q];
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        return HostPath { host: rest[0..slash], path: rest[slash..] };
    }
    return HostPath { host: rest, path: "/" };
}

fn parentPathLen(path: []const u8, len: usize): usize {
    let p_len = len;
    while (p_len > 1 && path[p_len - 1] == '/') p_len -= 1;
    if (idx := std.mem.lastIndexOfScalar(u8, path[0..p_len], '/')) {
        if (idx == 0) return 1;
        return idx;
    }
    return 1;
}

fn getRegistryAuthInfo(alloc: std.mem.Allocator, check_url: []const u8, opts: AuthOptions): !(AuthToken?) {
    const parts = splitHostAndPath(check_url);
    let cur_len = parts.path.len;
    let first = true;
    while (true) {
        const cur_path = parts.path[0..cur_len];
        const trimmed = if (cur_path.len > 0 && cur_path[cur_path.len - 1] == '/') cur_path[0..cur_path.len - 1] else cur_path;
        const reg_url = try std.mem.concat(alloc, u8, &.{ "//", parts.host, trimmed });
        defer { unsafe { alloc.free(reg_url); } }
        if (auth := try getAuthInfoForUrl(alloc, reg_url, opts.npmrc, opts.env)) return auth;
        if (std.mem.eql(u8, cur_path, "/") || cur_len == 0) break;
        if (!opts.recursive) {
            if (!first || (check_url.len > 0 && check_url[check_url.len - 1] == '/')) break;
            first = false;
            cur_len = parentPathLen(parts.path, cur_len);
            continue;
        }
        const next_len = parentPathLen(parts.path, cur_len);
        if (next_len == cur_len) break;
        cur_len = next_len;
    }
    return null;
}

pub fn getRegistryAuthToken(alloc: std.mem.Allocator, check_url: ([]const u8)?, opts: AuthOptions): !(AuthToken?) {
    const url = check_url orelse lookupEntry(opts.npmrc, "registry") orelse DEFAULT_REGISTRY;
    if (auth := try getRegistryAuthInfo(alloc, url, opts)) return auth;
    if (legacy := lookupEntry(opts.npmrc, "_auth")) {
        if (tok := try replaceEnvVar(alloc, legacy, opts.env)) {
            return AuthToken { token: tok, kind: .Basic, username: null, password: null };
        }
    }
    return null;
}

pub fn getRegistryUrl(alloc: std.mem.Allocator, scope: ([]const u8)?, npmrc: []const KvEntry): ![]u8 {
    let found: ([]const u8)? = null;
    if (sc := scope) {
        if (sc.len > 0) {
            const key = try std.mem.concat(alloc, u8, &.{ sc, ":registry" });
            defer { unsafe { alloc.free(key); } }
            found = lookupEntry(npmrc, key);
        }
    }
    const url = found orelse lookupEntry(npmrc, "registry") orelse DEFAULT_REGISTRY;
    if (url.len > 0 && url[url.len - 1] == '/') return try unsafe { alloc.dupe(u8, url) };
    return try std.mem.concat(alloc, u8, &.{ url, "/" });
}

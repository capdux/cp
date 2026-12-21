// Docker config.json / Podman auth.json parser and registry normalization.
// Mirrors crates.io/docker_credential/src/config.rs.

const std = @import("std");

/// Per-registry authentication entry from `auths` in Docker config.json.
pub struct AuthConfig {
    auth: ([]u8)?,
    username: ([]u8)?,
    password: ([]u8)?,
    identitytoken: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.auth) unsafe { alloc.free(v); }
        if (v := _.username) unsafe { alloc.free(v); }
        if (v := _.password) unsafe { alloc.free(v); }
        if (v := _.identitytoken) unsafe { alloc.free(v); }
        _.auth = null;
        _.username = null;
        _.password = null;
        _.identitytoken = null;
    }
}

/// Pair of borrowed username and password slices from an AuthConfig entry.
pub struct UsernamePasswordRef {
    username: []const u8,
    password: []const u8,
}

/// Parsed Docker config.json structure.
pub struct DockerConfig {
    auths: std.StringHashMapUnmanaged(AuthConfig),
    has_auths: bool,
    creds_store: ([]u8)?,
    cred_helpers: std.StringHashMapUnmanaged([]u8),
    has_cred_helpers: bool,

    pub static fn empty(): DockerConfig {
        return DockerConfig {
            auths: std.StringHashMapUnmanaged(AuthConfig).empty,
            has_auths: false,
            creds_store: null,
            cred_helpers: std.StringHashMapUnmanaged([]u8).empty,
            has_cred_helpers: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let ait = _.auths.iterator();
        while (entry := ait.next()) {
            unsafe { alloc.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(alloc);
        }
        _.auths.deinit(alloc);
        if (cs := _.creds_store) unsafe { alloc.free(cs); }
        _.creds_store = null;
        let hit = _.cred_helpers.iterator();
        while (entry := hit.next()) {
            unsafe { alloc.free(entry.key_ptr.*); }
            unsafe { alloc.free(entry.value_ptr.*); }
        }
        _.cred_helpers.deinit(alloc);
    }

    pub fn getAuth(image_registry: []const u8): ([]const u8)? {
        if (!_.has_auths) return null;
        if (cred := _.auths.get(image_registry)) return cred.auth;
        const norm = normalizeRegistry(image_registry);
        let it = _.auths.iterator();
        while (entry := it.next()) {
            if (std.mem.eql(u8, normalizeKeyToRegistry(entry.key_ptr.*), norm)) return entry.value_ptr.auth;
        }
        return null;
    }

    pub fn getIdentityToken(image_registry: []const u8): ([]const u8)? {
        if (!_.has_auths) return null;
        if (cred := _.auths.get(image_registry)) return cred.identitytoken;
        const norm = normalizeRegistry(image_registry);
        let it = _.auths.iterator();
        while (entry := it.next()) {
            if (std.mem.eql(u8, normalizeKeyToRegistry(entry.key_ptr.*), norm)) return entry.value_ptr.identitytoken;
        }
        return null;
    }

    pub fn getUsernamePassword(image_registry: []const u8): UsernamePasswordRef? {
        if (!_.has_auths) return null;
        if (cred := _.auths.get(image_registry)) {
            if (u := cred.username) {
                if (p := cred.password) return UsernamePasswordRef { username: u, password: p };
            }
        }
        const norm = normalizeRegistry(image_registry);
        let it = _.auths.iterator();
        while (entry := it.next()) {
            if (std.mem.eql(u8, normalizeKeyToRegistry(entry.key_ptr.*), norm)) {
                if (u := entry.value_ptr.username) {
                    if (p := entry.value_ptr.password) return UsernamePasswordRef { username: u, password: p };
                }
            }
        }
        return null;
    }

    pub fn getHelper(server: []const u8): ([]const u8)? {
        if (!_.has_cred_helpers) return null;
        if (h := _.cred_helpers.get(server)) {
            if (h.len > 0) return h;
        }
        return null;
    }
}

/// Normalizes a given key (image reference / URL) into its resulting registry host.
pub fn normalizeKeyToRegistry(key: []const u8): []const u8 {
    let stripped = key;
    if (std.mem.startsWith(u8, key, "http://")) {
        stripped = key[7..];
    } else if (std.mem.startsWith(u8, key, "https://")) {
        stripped = key[8..];
    }
    if (stripped.len != key.len) {
        if (slash := std.mem.indexOfScalar(u8, stripped, '/')) {
            stripped = stripped[0..slash];
        }
    }
    return normalizeRegistry(stripped);
}

/// Converts known `docker.io` aliases to `index.docker.io`.
pub fn normalizeRegistry(registry: []const u8): []const u8 {
    if (std.mem.eql(u8, registry, "registry-1.docker.io") || std.mem.eql(u8, registry, "docker.io")) {
        return "index.docker.io";
    }
    return registry;
}

/// Parse a Docker config.json byte slice into a `DockerConfig`.
pub fn readConfig(alloc: std.mem.Allocator, json_bytes: []const u8): !DockerConfig {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, json_bytes, .{}) catch {
        return error.ConfigReadError;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return error.ConfigReadError;
    const root = parsed.value.object;

    let conf = DockerConfig.empty();
    errdefer conf.deinit(alloc);

    if (cs_val := root.get("credsStore")) {
        if (cs_val == .string) {
            conf.creds_store = try unsafe { alloc.dupe(u8, cs_val.string) };
        }
    }

    if (helpers_val := root.get("credHelpers")) {
        if (helpers_val == .object) {
            conf.has_cred_helpers = true;
            let it = helpers_val.object.iterator();
            while (kv := it.next()) {
                if (kv.value_ptr.* == .string) {
                    const k_dup = try unsafe { alloc.dupe(u8, kv.key_ptr.*) };
                    errdefer { unsafe { alloc.free(k_dup); } }
                    const v_dup = try unsafe { alloc.dupe(u8, kv.value_ptr.string) };
                    try conf.cred_helpers.put(alloc, k_dup, v_dup);
                }
            }
        }
    }

    if (auths_val := root.get("auths")) {
        if (auths_val == .object) {
            conf.has_auths = true;
            let it = auths_val.object.iterator();
            while (kv := it.next()) {
                if (kv.value_ptr.* == .object) {
                    const obj = kv.value_ptr.object;
                    let ac = AuthConfig { auth: null, username: null, password: null, identitytoken: null };
                    errdefer ac.deinit(alloc);
                    if (v := obj.get("auth")) { if (v == .string) ac.auth = try unsafe { alloc.dupe(u8, v.string) }; }
                    if (v := obj.get("username")) { if (v == .string) ac.username = try unsafe { alloc.dupe(u8, v.string) }; }
                    if (v := obj.get("password")) { if (v == .string) ac.password = try unsafe { alloc.dupe(u8, v.string) }; }
                    if (v := obj.get("identitytoken")) { if (v == .string) ac.identitytoken = try unsafe { alloc.dupe(u8, v.string) }; }
                    const k_dup = try unsafe { alloc.dupe(u8, kv.key_ptr.*) };
                    try conf.auths.put(alloc, k_dup, ac);
                }
            }
        }
    }

    return conf;
}

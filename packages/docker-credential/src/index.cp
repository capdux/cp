// Source: crates.io/docker_credential@1.4.0 (https://github.com/keirlawson/docker_credential, MIT OR Apache-2.0) | Upstream LOC: 405 -> CP LOC: 482 (119.0%)
// Retrieve Docker and Podman registry credentials from config.json, auth.json, and credential helpers.
// Pure CP port of crates.io/docker_credential@1.4.0.

const std = @import("std");
import { Base64Variant, decodeAlloc } from "cap:base64";
import { exists, readFileSync } from "cap:fs";
import { isValidUtf8 } from "cap:utf8";

export {
    AuthConfig,
    UsernamePasswordRef,
    DockerConfig,
    normalizeKeyToRegistry,
    normalizeRegistry,
    readConfig,
} from "./config.cp";

export {
    HelperResponse,
    parseHelperResponse,
    fullHelperName,
    isIdentityTokenUsername,
} from "./helper.cp";

import { DockerConfig, readConfig } from "./config.cp";
import { HelperResponse, parseHelperResponse, fullHelperName, isIdentityTokenUsername } from "./helper.cp";

/// Errors returned while retrieving a Docker/Podman registry credential.
pub const CredentialRetrievalError = error {
    HelperCommunicationError,
    MalformedHelperResponse,
    HelperFailure,
    CredentialDecodingError,
    CredentialMismatchError,
    NoCredentialConfigured,
    ConfigNotFound,
    ConfigReadError,
    OutOfMemory,
};

/// Human-readable diagnostic message for each `CredentialRetrievalError`.
pub fn errorMessage(e: CredentialRetrievalError): []const u8 {
    return switch (e) {
        error.HelperCommunicationError => "Unable to communicate with credential helper",
        error.MalformedHelperResponse => "Credential helper response malformed",
        error.HelperFailure => "Credential helper returned non-zero response code",
        error.CredentialDecodingError => "Unable to decode credential",
        error.CredentialMismatchError => "auth field does not match username and password fields",
        error.NoCredentialConfigured => "User has no credential configured",
        error.ConfigNotFound => "No config file found",
        error.ConfigReadError => "Unable to read config",
        error.OutOfMemory => "Out of memory",
    };
}

/// Owned username/password pair.
pub struct UsernamePassword {
    username: []u8,
    password: []u8,
}

/// A Docker credential: either a single identity token or a username/password pair.
pub union(enum) DockerCredential {
    identity_token: []u8,
    username_password: UsernamePassword,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .identity_token => |tok| unsafe { alloc.free(tok) },
            .username_password => |up| {
                unsafe { alloc.free(up.username); }
                unsafe { alloc.free(up.password); }
            },
        }
    }

    pub fn eql(other: DockerCredential): bool {
        return switch (_) {
            .identity_token => |a| switch (other) {
                .identity_token => |b| std.mem.eql(u8, a, b),
                .username_password => false,
            },
            .username_password => |a| switch (other) {
                .identity_token => false,
                .username_password => |b| std.mem.eql(u8, a.username, b.username) && std.mem.eql(u8, a.password, b.password),
            },
        };
    }
}

/// Function pointer type for invoking a credential helper.
pub type HelperFn = *const fn (alloc: std.mem.Allocator, server: []const u8, helper: []const u8) anyerror!DockerCredential;

/// Convert raw helper stdout JSON bytes into a `DockerCredential`.
pub fn credentialFromHelperStdout(alloc: std.mem.Allocator, stdout_bytes: []const u8): !DockerCredential {
    let resp = parseHelperResponse(alloc, stdout_bytes) catch return error.MalformedHelperResponse;
    if (isIdentityTokenUsername(resp.username)) {
        unsafe { alloc.free(resp.username); }
        return DockerCredential { .identity_token = resp.secret };
    }
    return DockerCredential { .username_password = UsernamePassword { username: resp.username, password: resp.secret } };
}

/// Default helper callback that reports helper communication unavailable when external binary cannot be spawned.
pub fn defaultHelperFallback(alloc: std.mem.Allocator, server: []const u8, helper: []const u8): !DockerCredential {
    * = alloc;
    * = server;
    * = helper;
    return error.HelperCommunicationError;
}

/// Resolve Docker config directory from `DOCKER_CONFIG` or `$HOME/.docker`.
pub fn configDir(alloc: std.mem.Allocator): !([]u8)? {
    if (dc := std.posix.getenv("DOCKER_CONFIG")) {
        return try unsafe { alloc.dupe(u8, dc) };
    }
    if (home := std.posix.getenv("HOME")) {
        return try std.fmt.allocPrint(alloc, "{s}/.docker", .{home});
    }
    return null;
}

/// Decode a base64-encoded `username:password` auth field (indifferent to `=` padding).
pub fn decodeAuth(alloc: std.mem.Allocator, encoded_auth: []const u8): !DockerCredential {
    let trimmed = encoded_auth;
    while (trimmed.len > 0 && trimmed[trimmed.len - 1] == '=') {
        trimmed = trimmed[0 .. trimmed.len - 1];
    }
    const decoded = decodeAlloc(alloc, trimmed, Base64Variant.StandardNoPad) catch {
        return error.CredentialDecodingError;
    };
    defer { unsafe { alloc.free(decoded); } }

    if (!isValidUtf8(decoded)) return error.CredentialDecodingError;
    const colon = std.mem.indexOfScalar(u8, decoded, ':') orelse return error.CredentialDecodingError;

    const u_dup = try unsafe { alloc.dupe(u8, decoded[0..colon]) };
    errdefer { unsafe { alloc.free(u_dup); } }
    const p_dup = try unsafe { alloc.dupe(u8, decoded[colon + 1 ..]) };
    return DockerCredential { .username_password = UsernamePassword { username: u_dup, password: p_dup } };
}

/// Extract a credential from a parsed `DockerConfig` for `server` using `from_helper`.
pub fn extractCredential(
    alloc: std.mem.Allocator,
    conf: *const DockerConfig,
    server: []const u8,
    from_helper: HelperFn,
): !DockerCredential {
    if (helper_name := conf.getHelper(server)) {
        return from_helper(alloc, server, helper_name);
    }

    if (identity_token := conf.getIdentityToken(server)) {
        const tok_dup = try unsafe { alloc.dupe(u8, identity_token) };
        return DockerCredential { .identity_token = tok_dup };
    }

    if (auth := conf.getAuth(server)) {
        let cred = try decodeAuth(alloc, auth);
        errdefer cred.deinit(alloc);
        if (up := conf.getUsernamePassword(server)) {
            switch (cred) {
                .username_password => |decoded_up| {
                    if (!std.mem.eql(u8, decoded_up.username, up.username) || !std.mem.eql(u8, decoded_up.password, up.password)) {
                        return error.CredentialMismatchError;
                    }
                },
                .identity_token => return error.CredentialMismatchError,
            }
        }
        return cred;
    }

    if (up := conf.getUsernamePassword(server)) {
        const u_dup = try unsafe { alloc.dupe(u8, up.username) };
        errdefer { unsafe { alloc.free(u_dup); } }
        const p_dup = try unsafe { alloc.dupe(u8, up.password) };
        return DockerCredential { .username_password = UsernamePassword { username: u_dup, password: p_dup } };
    }

    if (store_name := conf.creds_store) {
        return from_helper(alloc, server, store_name);
    }

    return error.NoCredentialConfigured;
}

/// Retrieve a user's Docker credential from raw JSON bytes with a custom helper callback.
pub fn getCredentialFromBytesWithHelper(
    alloc: std.mem.Allocator,
    json_bytes: []const u8,
    server: []const u8,
    from_helper: HelperFn,
): !DockerCredential {
    let conf = readConfig(alloc, json_bytes) catch return error.ConfigReadError;
    defer conf.deinit(alloc);
    return extractCredential(alloc, &conf, server, from_helper);
}

/// Retrieve a user's Docker credential from raw JSON bytes.
pub fn getCredentialFromBytes(alloc: std.mem.Allocator, json_bytes: []const u8, server: []const u8): !DockerCredential {
    return getCredentialFromBytesWithHelper(alloc, json_bytes, server, defaultHelperFallback);
}

/// Retrieve a user's Docker credential from `$DOCKER_CONFIG/config.json` or `$HOME/.docker/config.json`.
pub fn getCredential(alloc: std.mem.Allocator, server: []const u8): !DockerCredential {
    const dir = (try configDir(alloc)) orelse return error.ConfigNotFound;
    defer { unsafe { alloc.free(dir); } }
    const path = try std.fmt.allocPrint(alloc, "{s}/config.json", .{dir});
    defer { unsafe { alloc.free(path); } }
    if (!exists(path)) return error.ConfigReadError;
    const data = readFileSync(path);
    return getCredentialFromBytes(alloc, data, server);
}

/// Retrieve a user's Podman credential from `REGISTRY_AUTH_FILE`, `$XDG_RUNTIME_DIR/containers/auth.json`,
/// or `$DOCKER_CONFIG/containers/auth.json`.
pub fn getPodmanCredential(alloc: std.mem.Allocator, server: []const u8): !DockerCredential {
    let config_path: []u8 = undefined;
    if (auth_path := std.posix.getenv("REGISTRY_AUTH_FILE")) {
        config_path = try unsafe { alloc.dupe(u8, auth_path) };
    } else {
        const primary = if (xdg := std.posix.getenv("XDG_RUNTIME_DIR"))
            try std.fmt.allocPrint(alloc, "{s}/containers/auth.json", .{xdg})
        else
            return error.ConfigNotFound;
        if (exists(primary)) {
            config_path = primary;
        } else {
            unsafe { alloc.free(primary); }
            const dir = (try configDir(alloc)) orelse return error.ConfigNotFound;
            defer { unsafe { alloc.free(dir); } }
            config_path = try std.fmt.allocPrint(alloc, "{s}/containers/auth.json", .{dir});
        }
    }
    defer { unsafe { alloc.free(config_path); } }
    if (!exists(config_path)) return error.ConfigReadError;
    const data = readFileSync(config_path);
    return getCredentialFromBytes(alloc, data, server);
}

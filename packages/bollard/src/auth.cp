// Credentials management for access to Docker Hub or a custom Registry.
// Mirrors `crates.io/bollard@0.22.0/src/auth.rs`.

const std = @import("std");
import { url_safe, standard } from "cap:encoding";

/// DockerCredentials credentials and server URI to push or build images.
pub struct DockerCredentials {
    pub username: ([]const u8)? = null,
    pub password: ([]const u8)? = null,
    pub auth: ([]const u8)? = null,
    pub email: ([]const u8)? = null,
    pub serveraddress: ([]const u8)? = null,
    pub identitytoken: ([]const u8)? = null,
    pub registrytoken: ([]const u8)? = null,

    pub static fn defaultValue(): DockerCredentials {
        return DockerCredentials {};
    }

    pub static fn withUserPass(username: []const u8, password: []const u8, serveraddress: ([]const u8)?): DockerCredentials {
        return DockerCredentials {
            username: username,
            password: password,
            serveraddress: serveraddress,
        };
    }

    pub static fn withIdentityToken(token: []const u8, serveraddress: ([]const u8)?): DockerCredentials {
        return DockerCredentials {
            identitytoken: token,
            serveraddress: serveraddress,
        };
    }

    pub static fn withRegistryToken(token: []const u8, serveraddress: ([]const u8)?): DockerCredentials {
        return DockerCredentials {
            registrytoken: token,
            serveraddress: serveraddress,
        };
    }

    pub fn isEmpty(): bool {
        return _.username == null &&
            _.password == null &&
            _.auth == null &&
            _.email == null &&
            _.serveraddress == null &&
            _.identitytoken == null &&
            _.registrytoken == null;
    }

    /// Serialize credentials to a compact JSON object string.
    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try buf.append(alloc, '{');
        let first = true;
        if (v := _.username) {
            try appendJsonField(alloc, &buf, "username", v, &first);
        }
        if (v := _.password) {
            try appendJsonField(alloc, &buf, "password", v, &first);
        }
        if (v := _.auth) {
            try appendJsonField(alloc, &buf, "auth", v, &first);
        }
        if (v := _.email) {
            try appendJsonField(alloc, &buf, "email", v, &first);
        }
        if (v := _.serveraddress) {
            try appendJsonField(alloc, &buf, "serveraddress", v, &first);
        }
        if (v := _.identitytoken) {
            try appendJsonField(alloc, &buf, "identitytoken", v, &first);
        }
        if (v := _.registrytoken) {
            try appendJsonField(alloc, &buf, "registrytoken", v, &first);
        }
        try buf.append(alloc, '}');
        return buf.toOwnedSlice(alloc);
    }

    /// Encode this credential struct as the `X-Registry-Auth` base64-URL header value.
    pub fn encodeHeaderAlloc(alloc: std.mem.Allocator): ![]u8 {
        const json_payload = try _.toJsonAlloc(alloc);
        defer { unsafe { alloc.free(json_payload); } }
        return base64UrlEncodeAlloc(alloc, json_payload);
    }

    /// Compute standard base64 `"username:password"` auth token when username/password are present.
    pub fn computeBasicAuthAlloc(alloc: std.mem.Allocator): !([]u8)? {
        const u = _.username orelse return null;
        const p = _.password orelse "";
        const raw = try std.fmt.allocPrint(alloc, "{s}:{s}", .{ u, p });
        defer { unsafe { alloc.free(raw); } }
        return try base64StandardEncodeAlloc(alloc, raw);
    }
}

/// Entry pairing a registry host with its `DockerCredentials`.
pub struct RegistryCredentialEntry {
    pub registry: []const u8,
    pub credentials: DockerCredentials,
}

/// Header representation for single-registry or multi-registry credentials.
pub enum DockerCredentialsHeaderKind: u8 {
    None,
    /// Single registry sent as `X-Registry-Auth`.
    Auth,
    /// Multiple registries sent as `X-Registry-Config`.
    Config,
}

pub struct DockerCredentialsHeader {
    pub kind: DockerCredentialsHeaderKind = DockerCredentialsHeaderKind.None,
    pub auth: DockerCredentials? = null,
    pub config: []const RegistryCredentialEntry = [],

    pub static fn none(): DockerCredentialsHeader {
        return DockerCredentialsHeader {};
    }

    pub static fn fromAuth(creds: DockerCredentials?): DockerCredentialsHeader {
        return DockerCredentialsHeader {
            kind: DockerCredentialsHeaderKind.Auth,
            auth: creds,
            config: [],
        };
    }

    pub static fn fromConfig(entries: []const RegistryCredentialEntry): DockerCredentialsHeader {
        return DockerCredentialsHeader {
            kind: DockerCredentialsHeaderKind.Config,
            auth: null,
            config: entries,
        };
    }

    /// Header name (`X-Registry-Auth` or `X-Registry-Config`).
    pub fn headerName(): ([]const u8)? {
        if (_.kind == DockerCredentialsHeaderKind.Auth) return "X-Registry-Auth";
        if (_.kind == DockerCredentialsHeaderKind.Config) return "X-Registry-Config";
        return null;
    }

    /// Encode the header payload to base64-URL JSON matching Docker Engine API expectations.
    pub fn encodeValueAlloc(alloc: std.mem.Allocator): !([]u8)? {
        if (_.kind == DockerCredentialsHeaderKind.Auth) {
            if (creds := _.auth) {
                return try creds.encodeHeaderAlloc(alloc);
            }
            return null;
        }
        if (_.kind == DockerCredentialsHeaderKind.Config) {
            if (_.config.len == 0) return null;
            let buf = std.ArrayList(u8).empty;
            errdefer buf.deinit(alloc);
            try buf.append(alloc, '{');
            let i: usize = 0;
            while (i < _.config.len) {
                if (i > 0) try buf.append(alloc, ',');
                try appendJsonEscaped(alloc, &buf, _.config[i].registry);
                try buf.append(alloc, ':');
                const entry_json = try _.config[i].credentials.toJsonAlloc(alloc);
                defer { unsafe { alloc.free(entry_json); } }
                try buf.appendSlice(alloc, entry_json);
                i += 1;
            }
            try buf.append(alloc, '}');
            return try base64UrlEncodeAlloc(alloc, buf.items);
        }
        return null;
    }
}

/// Append a JSON-escaped string including surrounding quotes.
pub fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else if (ch < 0x20) {
            const hex = "0123456789abcdef";
            let esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(ch >> 4) & 0xF], hex[ch & 0xF] ];
            try out.appendSlice(alloc, esc[0..6]);
        } else {
            try out.append(alloc, ch);
        }
        i += 1;
    }
    try out.append(alloc, '"');
}

fn appendJsonField(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    key: []const u8,
    val: []const u8,
    first: *bool,
): !void {
    if (!first.*) {
        try out.append(alloc, ',');
    }
    first.* = false;
    try appendJsonEscaped(alloc, out, key);
    try out.append(alloc, ':');
    try appendJsonEscaped(alloc, out, val);
}

/// Encode payload with URL-safe base64 (with padding), matching `base64::engine::general_purpose::URL_SAFE`.
pub fn base64UrlEncodeAlloc(alloc: std.mem.Allocator, payload: []const u8): ![]u8 {
    const out_len = url_safe.Encoder.calcSize(payload.len);
    const out = try unsafe { alloc.alloc(u8, out_len) };
    const written = url_safe.Encoder.encodeWithoutSizeCheck(out, payload);
    return out[0..written];
}

/// Encode payload with standard base64 (with padding).
pub fn base64StandardEncodeAlloc(alloc: std.mem.Allocator, payload: []const u8): ![]u8 {
    const out_len = standard.Encoder.calcSize(payload.len);
    const out = try unsafe { alloc.alloc(u8, out_len) };
    const written = standard.Encoder.encodeWithoutSizeCheck(out, payload);
    return out[0..written];
}

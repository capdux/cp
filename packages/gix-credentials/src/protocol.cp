// Git credential protocol types, URL helpers, and wire line serialization/deserialization.
const std = @import("std");

pub error CredentialsError {
    InvalidFormat,
    InvalidProtocolValue,
    InvalidUtf8,
    MissingUrlOrHost,
    InvalidUrl,
    CredentialsMissing,
    Cancelled,
    HelperFailed,
    OutOfMemory,
}

pub struct UsernamePasswordCredentials {
    pub username: []u8,
    pub password: []u8,
    pub oauth_refresh_token: ([]u8)?,
}

pub struct EncodedCredentials {
    pub authtype: []u8,
    pub credential: []u8,
    pub oauth_refresh_token: ([]u8)?,
}

/// Complete credentials obtained from a credential helper or cascade.
pub union(enum) Credentials {
    username_password: UsernamePasswordCredentials,
    encoded: EncodedCredentials,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .username_password => |up| {
                unsafe { allocator.free(up.username); }
                unsafe { allocator.free(up.password); }
                if (tok := up.oauth_refresh_token) unsafe { allocator.free(tok); }
            },
            .encoded => |enc| {
                unsafe { allocator.free(enc.authtype); }
                unsafe { allocator.free(enc.credential); }
                if (tok := enc.oauth_refresh_token) unsafe { allocator.free(tok); }
            },
        }
    }

    pub fn isEncoded(): bool {
        return switch (_.*) {
            .encoded => true,
            .username_password => false,
        };
    }
}

/// A credential protocol capability announced by a caller or helper.
pub union(enum) Capability {
    authtype: void,
    unsupported: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .authtype => {},
            .unsupported => |name| unsafe { allocator.free(name) },
        }
    }

    pub fn clone(allocator: std.mem.Allocator): Capability! {
        return switch (_) {
            .authtype => Capability { .authtype = {} },
            .unsupported => |name| Capability { .unsupported = try unsafe { allocator.dupe(u8, name) } },
        };
    }

    pub fn isAuthtype(): bool {
        return switch (_) {
            .authtype => true,
            .unsupported => false,
        };
    }

    pub fn eql(other: Capability): bool {
        return switch (_) {
            .authtype => switch (other) {
                .authtype => true,
                .unsupported => false,
            },
            .unsupported => |a| switch (other) {
                .authtype => false,
                .unsupported => |b| std.mem.eql(u8, a, b),
            },
        };
    }
}

/// Options controlling how a `Context` is encoded and decoded.
pub struct ContextOptions {
    /// If true, carriage returns in values are rejected to protect credential-protocol parsing.
    /// NUL bytes and newlines are always rejected.
    pub protect_protocol: bool,

    pub static fn default(): ContextOptions {
        return ContextOptions { protect_protocol: true };
    }
}

fn freeOptSlice(allocator: std.mem.Allocator, slot: *(([]u8)?)) {
    if (s := slot.*) {
        unsafe { allocator.free(s); }
        slot.* = null;
    }
}

fn dupOptSlice(allocator: std.mem.Allocator, src: ([]const u8)?): (([]u8)?)! {
    if (s := src) {
        return try unsafe { allocator.dupe(u8, s) };
    }
    return null;
}

/// Additional context passed to and returned from git credential helpers.
pub struct Context {
    pub options: ContextOptions,
    pub capability: std.ArrayList(Capability),
    pub protocol: ([]u8)?,
    pub host: ([]u8)?,
    pub path: ([]u8)?,
    pub username: ([]u8)?,
    pub password: ([]u8)?,
    pub authtype: ([]u8)?,
    pub credential: ([]u8)?,
    pub ephemeral: bool?,
    pub oauth_refresh_token: ([]u8)?,
    pub password_expiry_utc: i64?,
    pub www_authenticate: std.ArrayList([]u8),
    pub url: ([]u8)?,
    pub quit: bool?,

    pub static fn init(options: ContextOptions): Context {
        return Context {
            options: options,
            capability: std.ArrayList(Capability).empty,
            protocol: null,
            host: null,
            path: null,
            username: null,
            password: null,
            authtype: null,
            credential: null,
            ephemeral: null,
            oauth_refresh_token: null,
            password_expiry_utc: null,
            www_authenticate: std.ArrayList([]u8).empty,
            url: null,
            quit: null,
        };
    }

    pub static fn default(): Context {
        return Context.init(ContextOptions.default());
    }

    pub static fn fromUrl(allocator: std.mem.Allocator, url_str: []const u8, options: ContextOptions): Context! {
        let ctx = Context.init(options);
        ctx.url = try unsafe { allocator.dupe(u8, url_str) };
        return ctx;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.capability.items.len) {
            _.capability.items[i].deinit(allocator);
        }
        _.capability.deinit(allocator);
        freeOptSlice(allocator, &_.protocol);
        freeOptSlice(allocator, &_.host);
        freeOptSlice(allocator, &_.path);
        freeOptSlice(allocator, &_.username);
        freeOptSlice(allocator, &_.password);
        freeOptSlice(allocator, &_.authtype);
        freeOptSlice(allocator, &_.credential);
        freeOptSlice(allocator, &_.oauth_refresh_token);
        for (i of 0.._.www_authenticate.items.len) {
            unsafe { allocator.free(_.www_authenticate.items[i]); }
        }
        _.www_authenticate.deinit(allocator);
        freeOptSlice(allocator, &_.url);
    }

    pub fn clone(allocator: std.mem.Allocator): Context! {
        let out = Context.init(_.options);
        errdefer out.deinit(allocator);
        for (i of 0.._.capability.items.len) {
            try out.capability.append(allocator, try _.capability.items[i].clone(allocator));
        }
        out.protocol = try dupOptSlice(allocator, _.protocol);
        out.host = try dupOptSlice(allocator, _.host);
        out.path = try dupOptSlice(allocator, _.path);
        out.username = try dupOptSlice(allocator, _.username);
        out.password = try dupOptSlice(allocator, _.password);
        out.authtype = try dupOptSlice(allocator, _.authtype);
        out.credential = try dupOptSlice(allocator, _.credential);
        out.ephemeral = _.ephemeral;
        out.oauth_refresh_token = try dupOptSlice(allocator, _.oauth_refresh_token);
        out.password_expiry_utc = _.password_expiry_utc;
        for (i of 0.._.www_authenticate.items.len) {
            try out.www_authenticate.append(allocator, try unsafe { allocator.dupe(u8, _.www_authenticate.items[i]) });
        }
        out.url = try dupOptSlice(allocator, _.url);
        out.quit = _.quit;
        return out;
    }

    pub fn supportsAuthtype(): bool {
        for (i of 0.._.capability.items.len) {
            if (_.capability.items[i].isAuthtype()) return true;
        }
        return false;
    }

    pub fn enableAuthtype(*_, allocator: std.mem.Allocator)! {
        if (!_.supportsAuthtype()) {
            try _.capability.append(allocator, Capability { .authtype = {} });
        }
    }

    pub fn disableAuthtype(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.capability.items.len) {
            if (_.capability.items[i].isAuthtype()) {
                _.capability.items[i].deinit(allocator);
                * = _.capability.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn hasCompleteCredentials(): bool {
        if (_.supportsAuthtype() and _.authtype != null and _.credential != null) {
            return true;
        }
        return _.username != null and _.password != null;
    }

    pub fn clearSecrets(*_, allocator: std.mem.Allocator) {
        freeOptSlice(allocator, &_.password);
        freeOptSlice(allocator, &_.credential);
        freeOptSlice(allocator, &_.oauth_refresh_token);
    }

    pub fn clearWwwAuthenticate(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.www_authenticate.items.len) {
            unsafe { allocator.free(_.www_authenticate.items[i]); }
        }
        _.www_authenticate.clearRetainingCapacity();
    }

    pub fn redacted(allocator: std.mem.Allocator): Context! {
        let out = try _.clone(allocator);
        errdefer out.deinit(allocator);
        if (out.password != null) {
            freeOptSlice(allocator, &out.password);
            out.password = try unsafe { allocator.dupe(u8, "<redacted>") };
        }
        if (out.credential != null) {
            freeOptSlice(allocator, &out.credential);
            out.credential = try unsafe { allocator.dupe(u8, "<redacted>") };
        }
        if (out.oauth_refresh_token != null) {
            freeOptSlice(allocator, &out.oauth_refresh_token);
            out.oauth_refresh_token = try unsafe { allocator.dupe(u8, "<redacted>") };
        }
        return out;
    }

    pub fn setProtocol(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.protocol);
        _.protocol = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setHost(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.host);
        _.host = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setPath(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.path);
        _.path = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setUsername(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.username);
        _.username = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setPassword(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.password);
        _.password = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setAuthtype(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.authtype);
        _.authtype = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setCredential(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.credential);
        _.credential = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setOauthRefreshToken(*_, allocator: std.mem.Allocator, val: []const u8)! {
        freeOptSlice(allocator, &_.oauth_refresh_token);
        _.oauth_refresh_token = try unsafe { allocator.dupe(u8, val) };
    }

    /// Convert all relevant fields into a URL (omitting password). Returns null if `protocol` is missing.
    pub fn toUrl(allocator: std.mem.Allocator): (([]u8)?)! {
        const proto = _.protocol orelse return null;
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);

        try appendPercentEncoded(allocator, &buf, proto, .protocol);
        try buf.appendSlice(allocator, "://");
        if (user := _.username) {
            try appendPercentEncoded(allocator, &buf, user, .component);
            try buf.append(allocator, '@');
        }
        if (h := _.host) {
            const is_http_or_file = std.mem.eql(u8, proto, "http") or std.mem.eql(u8, proto, "https") or std.mem.eql(u8, proto, "file");
            try appendPercentEncoded(allocator, &buf, h, if (is_http_or_file) .http_host else .host);
        }
        if (p := _.path) {
            if (!std.mem.startsWith(u8, p, "/")) {
                try buf.append(allocator, '/');
            }
            try appendPercentEncoded(allocator, &buf, p, .path);
        }
        return try buf.toOwnedSlice(allocator);
    }

    /// Compute an interactive prompt string for the given field (e.g. `"Username"` -> `"Username for https://example.com: "`).
    pub fn toPrompt(allocator: std.mem.Allocator, field: []const u8): ([]u8)! {
        if (u := try _.toUrl(allocator)) {
            defer { unsafe { allocator.free(u); } }
            return std.fmt.allocPrint(allocator, "{s} for {s}: ", .{ field, u });
        }
        return std.fmt.allocPrint(allocator, "{s}: ", .{ field });
    }

    /// Destructure `_.url` into `protocol`, `host`, `username`, `password`, and `path`.
    /// When `use_http_path` is false, HTTP/HTTPS paths are omitted (matching Git behavior).
    pub fn destructureUrlInPlace(*_, allocator: std.mem.Allocator, use_http_path: bool)! {
        const from_components = _.url == null;
        if (from_components) {
            const built_opt = try _.toUrl(allocator);
            const built = built_opt orelse return error.MissingUrlOrHost;
            _.url = built;
        }
        const raw_url = _.url orelse return error.MissingUrlOrHost;
        const parsed = parseGitUrl(raw_url) catch return error.InvalidUrl;

        const is_http = std.mem.eql(u8, parsed.scheme, "http") or std.mem.eql(u8, parsed.scheme, "https");
        if (!is_http or use_http_path) {
            const trimmed_path = std.mem.trim(u8, parsed.path, "/");
            freeOptSlice(allocator, &_.path);
            if (trimmed_path.len > 0) {
                _.path = try unsafe { allocator.dupe(u8, trimmed_path) };
            }
        }
        if (from_components) return;

        try _.setProtocol(allocator, parsed.scheme);
        freeOptSlice(allocator, &_.username);
        if (u := parsed.user) {
            _.username = try unsafe { allocator.dupe(u8, u) };
        }
        freeOptSlice(allocator, &_.password);
        if (pw := parsed.password) {
            _.password = try unsafe { allocator.dupe(u8, pw) };
        }
        freeOptSlice(allocator, &_.host);
        if (h := parsed.host) {
            const def_port = defaultPortForScheme(parsed.scheme);
            if (port := parsed.port) {
                if (def_port == null or def_port.? != port) {
                    _.host = try std.fmt.allocPrint(allocator, "{s}:{d}", .{ h, port });
                } else {
                    _.host = try unsafe { allocator.dupe(u8, h) };
                }
            } else {
                _.host = try unsafe { allocator.dupe(u8, h) };
            }
        }
    }

    /// Serialize the context into git credential helper wire format (`key=value\n` lines).
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8))! {
        const protect = _.options.protect_protocol;
        if (v := _.url) {
            try validateField("url", v, protect);
            try writeKeyLine(allocator, out, "url", v);
        }
        if (v := _.path) {
            try validateField("path", v, protect);
            try writeKeyLine(allocator, out, "path", v);
        }
        // Git clears capability flags when parsing a URL, so announce them afterward.
        for (i of 0.._.capability.items.len) {
            switch (_.capability.items[i]) {
                .authtype => try writeKeyLine(allocator, out, "capability[]", "authtype"),
                .unsupported => {},
            }
        }
        if (v := _.protocol) {
            try validateField("protocol", v, protect);
            try writeKeyLine(allocator, out, "protocol", v);
        }
        if (v := _.host) {
            try validateField("host", v, protect);
            try writeKeyLine(allocator, out, "host", v);
        }
        if (v := _.username) {
            try validateField("username", v, protect);
            try writeKeyLine(allocator, out, "username", v);
        }
        if (v := _.password) {
            try validateField("password", v, protect);
            try writeKeyLine(allocator, out, "password", v);
        }
        if (v := _.oauth_refresh_token) {
            try validateField("oauth_refresh_token", v, protect);
            try writeKeyLine(allocator, out, "oauth_refresh_token", v);
        }
        if (exp := _.password_expiry_utc) {
            let num_buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{ exp }) catch unreachable;
            try validateField("password_expiry_utc", s, protect);
            try writeKeyLine(allocator, out, "password_expiry_utc", s);
        }
        if (_.supportsAuthtype()) {
            if (v := _.authtype) {
                try validateField("authtype", v, protect);
                try writeKeyLine(allocator, out, "authtype", v);
            }
            if (v := _.credential) {
                try validateField("credential", v, protect);
                try writeKeyLine(allocator, out, "credential", v);
            }
            if (eph := _.ephemeral) {
                try writeKeyLine(allocator, out, "ephemeral", if (eph) "1" else "0");
            }
        }
        for (i of 0.._.www_authenticate.items.len) {
            const v = _.www_authenticate.items[i];
            try validateField("wwwauth[]", v, protect);
            try writeKeyLine(allocator, out, "wwwauth[]", v);
        }
    }

    /// Serialize the context into an owned byte slice.
    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        try _.writeTo(allocator, &buf);
        return buf.toOwnedSlice(allocator);
    }

    /// Decode a `Context` from git credential wire bytes. Stops at the first empty line.
    pub static fn fromBytes(allocator: std.mem.Allocator, input: []const u8, options: ContextOptions): Context! {
        let ctx = Context.init(options);
        errdefer ctx.deinit(allocator);

        let pos: usize = 0;
        while (pos < input.len) {
            let line_end = pos;
            while (line_end < input.len and input[line_end] != '\n') {
                line_end += 1;
            }
            let raw_line = input[pos..line_end];
            // Strip trailing \r only when protect_protocol is false; when true, \r in value fails validation.
            if (!options.protect_protocol and raw_line.len > 0 and raw_line[raw_line.len - 1] == '\r') {
                raw_line = raw_line[0..raw_line.len - 1];
            }
            pos = if (line_end < input.len) line_end + 1 else input.len;

            if (raw_line.len == 0) break;

            const eq_idx = std.mem.indexOfScalar(u8, raw_line, '=') orelse return error.InvalidFormat;
            const key = raw_line[0..eq_idx];
            const val = raw_line[eq_idx + 1..];
            if (!std.unicode.utf8ValidateSlice(key)) return error.InvalidFormat;
            try validateField(key, val, options.protect_protocol);

            if ((std.mem.eql(u8, key, "authtype") or std.mem.eql(u8, key, "credential") or std.mem.eql(u8, key, "ephemeral")) and !ctx.supportsAuthtype()) {
                continue;
            }

            if (std.mem.eql(u8, key, "capability[]")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                if (std.mem.eql(u8, val, "authtype")) {
                    try ctx.capability.append(allocator, Capability { .authtype = {} });
                } else {
                    try ctx.capability.append(allocator, Capability { .unsupported = try unsafe { allocator.dupe(u8, val) } });
                }
            } else if (std.mem.eql(u8, key, "protocol")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setProtocol(allocator, val);
            } else if (std.mem.eql(u8, key, "host")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setHost(allocator, val);
            } else if (std.mem.eql(u8, key, "username")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setUsername(allocator, val);
            } else if (std.mem.eql(u8, key, "password")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setPassword(allocator, val);
            } else if (std.mem.eql(u8, key, "authtype")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setAuthtype(allocator, val);
            } else if (std.mem.eql(u8, key, "credential")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setCredential(allocator, val);
            } else if (std.mem.eql(u8, key, "oauth_refresh_token")) {
                if (!std.unicode.utf8ValidateSlice(val)) return error.InvalidUtf8;
                try ctx.setOauthRefreshToken(allocator, val);
            } else if (std.mem.eql(u8, key, "password_expiry_utc")) {
                ctx.password_expiry_utc = std.fmt.parseInt(i64, val, 10) catch null;
            } else if (std.mem.eql(u8, key, "url")) {
                freeOptSlice(allocator, &ctx.url);
                ctx.url = try unsafe { allocator.dupe(u8, val) };
            } else if (std.mem.eql(u8, key, "path")) {
                try ctx.setPath(allocator, val);
            } else if (std.mem.eql(u8, key, "wwwauth[]")) {
                try ctx.www_authenticate.append(allocator, try unsafe { allocator.dupe(u8, val) });
            } else if (std.mem.eql(u8, key, "quit")) {
                ctx.quit = parseGitBool(val);
            } else if (std.mem.eql(u8, key, "ephemeral")) {
                ctx.ephemeral = parseGitBool(val);
            }
        }
        return ctx;
    }
}

pub fn isSecretField(key: []const u8): bool {
    return std.mem.eql(u8, key, "password") or
        std.mem.eql(u8, key, "credential") or
        std.mem.eql(u8, key, "oauth_refresh_token");
}

pub fn validateField(key: []const u8, value: []const u8, protect_protocol: bool)! {
    for (i of 0..key.len) {
        const b = key[i];
        if (b == 0 or b == '\n' or b == '\r') return error.InvalidProtocolValue;
    }
    for (i of 0..value.len) {
        const b = value[i];
        if (b == 0 or b == '\n' or (protect_protocol and b == '\r')) return error.InvalidProtocolValue;
    }
}

fn writeKeyLine(allocator: std.mem.Allocator, out: *std.ArrayList(u8), key: []const u8, value: []const u8)! {
    try out.appendSlice(allocator, key);
    try out.append(allocator, '=');
    try out.appendSlice(allocator, value);
    try out.append(allocator, '\n');
}

/// Parses Git boolean config values (`true`/`yes`/`on`/`1` vs `false`/`no`/`off`/`0`/empty).
pub fn parseGitBool(val: []const u8): bool? {
    if (val.len == 0) return false;
    if (std.ascii.eqlIgnoreCase(val, "true") or
        std.ascii.eqlIgnoreCase(val, "yes") or
        std.ascii.eqlIgnoreCase(val, "on") or
        std.mem.eql(u8, val, "1"))
    {
        return true;
    }
    if (std.ascii.eqlIgnoreCase(val, "false") or
        std.ascii.eqlIgnoreCase(val, "no") or
        std.ascii.eqlIgnoreCase(val, "off") or
        std.mem.eql(u8, val, "0"))
    {
        return false;
    }
    return null;
}

const EncodeSet = enum {
    component,
    protocol,
    host,
    http_host,
    path,
};

fn isUnencodedByte(b: u8, kind: EncodeSet): bool {
    if (std.ascii.isAlphanumeric(b) or b == '-' or b == '.' or b == '_' or b == '~') return true;
    return switch (kind) {
        .component => false,
        .protocol => b == '+',
        .host => b == ':' or b == '[' or b == ']',
        .http_host => b == ':' or b == '[' or b == ']' or b == '%',
        .path => b == '/',
    };
}

fn appendPercentEncoded(allocator: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8, kind: EncodeSet)! {
    const hex = "0123456789ABCDEF";
    for (i of 0..input.len) {
        const b = input[i];
        if (isUnencodedByte(b, kind)) {
            try out.append(allocator, b);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[@as(usize, b >> 4)]);
            try out.append(allocator, hex[@as(usize, b & 0x0F)]);
        }
    }
}

struct ParsedGitUrl {
    scheme: []const u8,
    user: ([]const u8)?,
    password: ([]const u8)?,
    host: ([]const u8)?,
    port: u16?,
    path: []const u8,
}

fn defaultPortForScheme(scheme: []const u8): u16? {
    if (std.mem.eql(u8, scheme, "http")) return 80;
    if (std.mem.eql(u8, scheme, "https")) return 443;
    if (std.mem.eql(u8, scheme, "ssh")) return 22;
    if (std.mem.eql(u8, scheme, "git")) return 9418;
    return null;
}

fn parseGitUrl(raw: []const u8): ParsedGitUrl! {
    const sep = std.mem.indexOf(u8, raw, "://") orelse return error.InvalidUrl;
    const scheme = raw[0..sep];
    if (scheme.len == 0) return error.InvalidUrl;
    const rest = raw[sep + 3..];
    const slash = std.mem.indexOfScalar(u8, rest, '/');
    const authority = if (s := slash) rest[0..s] else rest;
    const path = if (s := slash) rest[s..] else "";

    let user: ([]const u8)? = null;
    let password: ([]const u8)? = null;
    let host_port = authority;

    if (at_idx := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        const userinfo = authority[0..at_idx];
        host_port = authority[at_idx + 1..];
        if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
            user = userinfo[0..colon];
            password = userinfo[colon + 1..];
        } else {
            user = userinfo;
        }
    }

    let host: ([]const u8)? = null;
    let port: u16? = null;
    if (host_port.len > 0) {
        if (host_port[0] == '[') {
            if (close := std.mem.indexOfScalar(u8, host_port, ']')) {
                host = host_port[0..close + 1];
                if (close + 1 < host_port.len and host_port[close + 1] == ':') {
                    port = std.fmt.parseInt(u16, host_port[close + 2..], 10) catch return error.InvalidUrl;
                }
            } else {
                return error.InvalidUrl;
            }
        } else if (colon := std.mem.lastIndexOfScalar(u8, host_port, ':')) {
            host = host_port[0..colon];
            port = std.fmt.parseInt(u16, host_port[colon + 1..], 10) catch return error.InvalidUrl;
        } else {
            host = host_port;
        }
    }

    return ParsedGitUrl {
        scheme: scheme,
        user: user,
        password: password,
        host: host,
        port: port,
        path: path,
    };
}

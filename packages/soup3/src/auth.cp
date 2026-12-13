// packages/soup3/src/auth.cp — HTTP Auth (Basic, Digest, NTLM, Negotiate), AuthManager & AuthDomain

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { Uri, appendSlice } from "./uri_functions.cp";

pub enum AuthScheme: u8 {
    Basic = 0,
    Digest = 1,
    Ntlm = 2,
    Negotiate = 3,
}

pub fn authSchemeName(scheme: AuthScheme): []const u8 {
    switch (scheme) {
        AuthScheme.Basic => return "Basic",
        AuthScheme.Digest => return "Digest",
        AuthScheme.Ntlm => return "NTLM",
        AuthScheme.Negotiate => return "Negotiate",
    }
}

pub struct Auth {
    pub scheme: AuthScheme;
    pub realm: []const u8;
    pub host: []const u8;
    pub username: []const u8;
    pub password: []const u8;
    pub nonce: []const u8;
    pub opaque_val: []const u8;
    pub qop: []const u8;
    pub nonce_count: u32;
    pub is_proxy: bool;
    pub authenticated: bool;
    pub cancelled: bool;

    pub static fn init(scheme: AuthScheme, host: []const u8, realm: []const u8, is_proxy: bool): Auth {
        return Auth {
            scheme: scheme,
            realm: realm,
            host: host,
            username: "",
            password: "",
            nonce: "",
            opaque_val: "",
            qop: "",
            nonce_count: 0,
            is_proxy: is_proxy,
            authenticated: false,
            cancelled: false,
        };
    }

    pub static fn basic(host: []const u8, realm: []const u8): Auth {
        return Auth.init(AuthScheme.Basic, host, realm, false);
    }

    pub static fn digest(host: []const u8, realm: []const u8, nonce: []const u8, qop: []const u8): Auth {
        let a = Auth.init(AuthScheme.Digest, host, realm, false);
        a.nonce = nonce;
        a.qop = qop;
        return a;
    }

    pub static fn fromChallenge(host: []const u8, header: []const u8, is_proxy: bool): !Auth {
        const s = std.mem.trim(u8, header, " \t\r\n");
        if (std.ascii.startsWithIgnoreCase(s, "Basic")) {
            let a = Auth.init(AuthScheme.Basic, host, extractQuotedParam(s, "realm"), is_proxy);
            return a;
        }
        if (std.ascii.startsWithIgnoreCase(s, "Digest")) {
            let a = Auth.init(AuthScheme.Digest, host, extractQuotedParam(s, "realm"), is_proxy);
            a.nonce = extractQuotedParam(s, "nonce");
            a.opaque_val = extractQuotedParam(s, "opaque");
            a.qop = extractQuotedParam(s, "qop");
            return a;
        }
        if (std.ascii.startsWithIgnoreCase(s, "NTLM")) {
            return Auth.init(AuthScheme.Ntlm, host, "", is_proxy);
        }
        if (std.ascii.startsWithIgnoreCase(s, "Negotiate")) {
            return Auth.init(AuthScheme.Negotiate, host, "", is_proxy);
        }
        return SoupErr.InvalidAuth;
    }

    pub fn authenticate(*_, username: []const u8, password: []const u8) {
        _.username = username;
        _.password = password;
        _.authenticated = true;
        _.cancelled = false;
    }

    pub fn cancel(*_) {
        _.cancelled = true;
        _.authenticated = false;
    }

    pub fn isAuthenticated(): bool { return _.authenticated && !_.cancelled; }
    pub fn isCancelled(): bool { return _.cancelled; }
    pub fn isForProxy(): bool { return _.is_proxy; }
    pub fn getSchemeName(): []const u8 { return authSchemeName(_.scheme); }
    pub fn getRealm(): []const u8 { return _.realm; }
    pub fn getHost(): []const u8 { return _.host; }

    pub fn getAuthorization(*_, method: []const u8, path: []const u8, buf: []u8): ![]const u8 {
        if (!_.isAuthenticated()) { return SoupErr.Unauthorized; }
        switch (_.scheme) {
            AuthScheme.Basic => {
                let raw_buf: [256]u8 = std.mem.zeroes([256]u8);
                let rlen: usize = 0;
                rlen = appendSlice(raw_buf[0..], rlen, _.username);
                rlen = appendSlice(raw_buf[0..], rlen, ":");
                rlen = appendSlice(raw_buf[0..], rlen, _.password);
                let w: usize = 0;
                w = appendSlice(buf, w, "Basic ");
                const b64 = base64Encode(raw_buf[0..rlen], buf[w..]);
                return buf[0..(w + b64.len)];
            },
            AuthScheme.Digest => {
                _.nonce_count = _.nonce_count + 1;
                const ha1_hex = md5Hex3(_.username, ":", _.realm, ":", _.password);
                const ha2_hex = md5Hex2(method, ":", path);
                let nc_buf: [16]u8 = std.mem.zeroes([16]u8);
                const nc_str = std.fmt.bufPrint(nc_buf[0..], "{x:0>8}", .{_.nonce_count}) catch "00000001";
                const cnonce = "0a4f113b";
                const resp_hex = if (_.qop.len > 0)
                    md5DigestResponseQop(ha1_hex[0..], _.nonce, nc_str, cnonce, "auth", ha2_hex[0..])
                else
                    md5Hex3(ha1_hex[0..], ":", _.nonce, ":", ha2_hex[0..]);
                const written = std.fmt.bufPrint(
                    buf,
                    "Digest username=\"{s}\", realm=\"{s}\", nonce=\"{s}\", uri=\"{s}\", response=\"{s}\"",
                    .{ _.username, _.realm, _.nonce, path, resp_hex[0..] },
                ) catch return SoupErr.CapacityExceeded;
                return written;
            },
            AuthScheme.Ntlm => {
                const written = std.fmt.bufPrint(buf, "NTLM TlRMTVNTUAABAAAAB4IIogAAAAAAAAAAAAAAAAAAAAAGAbEdAAAADw==", .{}) catch return SoupErr.CapacityExceeded;
                return written;
            },
            AuthScheme.Negotiate => {
                const written = std.fmt.bufPrint(buf, "Negotiate {s}", .{_.username}) catch return SoupErr.CapacityExceeded;
                return written;
            },
        }
    }
}

pub fn extractQuotedParam(header: []const u8, key: []const u8): []const u8 {
    let pos: usize = 0;
    while (pos < header.len) {
        const idx = std.mem.indexOfPos(u8, header, pos, key) orelse return "";
        const after = idx + key.len;
        if (after < header.len && header[after] == '=') {
            const vstart = after + 1;
            if (vstart < header.len && header[vstart] == '"') {
                if (vend := std.mem.indexOfScalarPos(u8, header, vstart + 1, '"')) {
                    return header[(vstart + 1)..vend];
                }
            } else {
                const vend = std.mem.indexOfScalarPos(u8, header, vstart, ',') orelse header.len;
                return std.mem.trim(u8, header[vstart..vend], " \t");
            }
        }
        pos = after;
    }
    return "";
}

pub fn base64Encode(input: []const u8, out_buf: []u8): []const u8 {
    const enc = std.base64.standard.Encoder;
    const needed = enc.calcSize(input.len);
    if (needed > out_buf.len) { return ""; }
    return enc.encode(out_buf[0..needed], input);
}

pub fn base64Decode(input: []const u8, out_buf: []u8): ![]const u8 {
    const dec_codec = std.base64.standard.Decoder;
    const needed = dec_codec.calcSizeForSlice(input) catch return SoupErr.InvalidAuth;
    if (needed > out_buf.len) { return SoupErr.CapacityExceeded; }
    dec_codec.decode(out_buf[0..needed], input) catch return SoupErr.InvalidAuth;
    return out_buf[0..needed];
}

pub fn md5Hex2(a: []const u8, sep: []const u8, b: []const u8): [32]u8 {
    let h = std.crypto.hash.Md5.init(.{});
    h.update(a);
    h.update(sep);
    h.update(b);
    let digest: [16]u8 = std.mem.zeroes([16]u8);
    h.final(&digest);
    return std.fmt.bytesToHex(digest, .lower);
}

pub fn md5Hex3(a: []const u8, s1: []const u8, b: []const u8, s2: []const u8, c: []const u8): [32]u8 {
    let h = std.crypto.hash.Md5.init(.{});
    h.update(a);
    h.update(s1);
    h.update(b);
    h.update(s2);
    h.update(c);
    let digest: [16]u8 = std.mem.zeroes([16]u8);
    h.final(&digest);
    return std.fmt.bytesToHex(digest, .lower);
}

pub fn md5DigestResponseQop(
    ha1: []const u8,
    nonce: []const u8,
    nc: []const u8,
    cnonce: []const u8,
    qop: []const u8,
    ha2: []const u8,
): [32]u8 {
    let h = std.crypto.hash.Md5.init(.{});
    h.update(ha1);
    h.update(":");
    h.update(nonce);
    h.update(":");
    h.update(nc);
    h.update(":");
    h.update(cnonce);
    h.update(":");
    h.update(qop);
    h.update(":");
    h.update(ha2);
    let digest: [16]u8 = std.mem.zeroes([16]u8);
    h.final(&digest);
    return std.fmt.bytesToHex(digest, .lower);
}

pub const MAX_AUTH_ENTRIES: usize = 32;

pub struct AuthManagerEntry {
    pub uri_host: []const u8;
    pub path_prefix: []const u8;
    pub auth: Auth;
}

pub struct AuthManager {
    pub entries: [MAX_AUTH_ENTRIES]AuthManagerEntry;
    pub len: usize;

    pub static fn init(): AuthManager {
        let am = AuthManager { entries: undefined, len: 0 };
        let i: usize = 0;
        while (i < MAX_AUTH_ENTRIES) {
            am.entries[i] = AuthManagerEntry {
                uri_host: "",
                path_prefix: "/",
                auth: Auth.basic("", ""),
            };
            i = i + 1;
        }
        return am;
    }

    pub fn useAuth(*_, uri: Uri, auth: Auth): !void {
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].uri_host, uri.host)
                && std.mem.eql(u8, _.entries[i].path_prefix, uri.path))
            {
                _.entries[i].auth = auth;
                return;
            }
            i = i + 1;
        }
        if (_.len >= MAX_AUTH_ENTRIES) { return SoupErr.CapacityExceeded; }
        _.entries[_.len] = AuthManagerEntry {
            uri_host: uri.host,
            path_prefix: uri.path,
            auth: auth,
        };
        _.len = _.len + 1;
    }

    pub fn lookupAuth(uri: Uri): (Auth)? {
        let i: usize = 0;
        while (i < _.len) {
            if (std.ascii.eqlIgnoreCase(_.entries[i].uri_host, uri.host)
                && std.mem.startsWith(u8, uri.path, _.entries[i].path_prefix))
            {
                return _.entries[i].auth;
            }
            i = i + 1;
        }
        return null;
    }

    pub fn clearCachedCredentials(*_) {
        _.len = 0;
    }
}

pub const MAX_DOMAIN_PATHS: usize = 32;

pub struct AuthDomain {
    pub realm: []const u8;
    pub scheme: AuthScheme;
    pub paths: [MAX_DOMAIN_PATHS][]const u8;
    pub path_count: usize;
    pub expected_user: []const u8;
    pub expected_pass: []const u8;

    pub static fn basic(realm: []const u8, expected_user: []const u8, expected_pass: []const u8): AuthDomain {
        let ad = AuthDomain {
            realm: realm,
            scheme: AuthScheme.Basic,
            paths: undefined,
            path_count: 0,
            expected_user: expected_user,
            expected_pass: expected_pass,
        };
        let i: usize = 0;
        while (i < MAX_DOMAIN_PATHS) { ad.paths[i] = ""; i = i + 1; }
        return ad;
    }

    pub static fn digest(realm: []const u8, expected_user: []const u8, expected_pass: []const u8): AuthDomain {
        let ad = AuthDomain.basic(realm, expected_user, expected_pass);
        ad.scheme = AuthScheme.Digest;
        return ad;
    }

    pub fn addPath(*_, path: []const u8): !void {
        if (_.path_count >= MAX_DOMAIN_PATHS) { return SoupErr.CapacityExceeded; }
        _.paths[_.path_count] = path;
        _.path_count = _.path_count + 1;
    }

    pub fn covers(req_path: []const u8): bool {
        let i: usize = 0;
        while (i < _.path_count) {
            if (std.mem.startsWith(u8, req_path, _.paths[i])) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    pub fn checkBasicHeader(auth_header: []const u8): bool {
        if (!std.ascii.startsWithIgnoreCase(auth_header, "Basic ")) {
            return false;
        }
        let dec_buf: [256]u8 = std.mem.zeroes([256]u8);
        const decoded = base64Decode(std.mem.trim(u8, auth_header[6..], " \t"), dec_buf[0..]) catch return false;
        const colon = std.mem.indexOfScalar(u8, decoded, ':') orelse return false;
        const user = decoded[0..colon];
        const pass = decoded[(colon + 1)..];
        return std.mem.eql(u8, user, _.expected_user) && std.mem.eql(u8, pass, _.expected_pass);
    }

    pub fn challengeHeader(buf: []u8): []const u8 {
        if (_.scheme == AuthScheme.Digest) {
            return std.fmt.bufPrint(buf, "Digest realm=\"{s}\", qop=\"auth\", nonce=\"soup3nonce\"", .{_.realm}) catch "";
        }
        return std.fmt.bufPrint(buf, "Basic realm=\"{s}\"", .{_.realm}) catch "";
    }
}

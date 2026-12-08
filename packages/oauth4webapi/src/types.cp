const std = @import("std");
import { eqIgnoreCase, strEq, trim } from "cap:ascii";

pub struct MtlsEndpointAliases {
    pub token_endpoint: ([]const u8)? = null,
    pub revocation_endpoint: ([]const u8)? = null,
    pub introspection_endpoint: ([]const u8)? = null,
    pub device_authorization_endpoint: ([]const u8)? = null,
    pub pushed_authorization_request_endpoint: ([]const u8)? = null,
    pub backchannel_authentication_endpoint: ([]const u8)? = null,
    pub userinfo_endpoint: ([]const u8)? = null,
}

pub struct AuthorizationServer {
    pub issuer: []const u8,
    pub authorization_endpoint: ([]const u8)? = null,
    pub token_endpoint: ([]const u8)? = null,
    pub userinfo_endpoint: ([]const u8)? = null,
    pub jwks_uri: ([]const u8)? = null,
    pub registration_endpoint: ([]const u8)? = null,
    pub revocation_endpoint: ([]const u8)? = null,
    pub introspection_endpoint: ([]const u8)? = null,
    pub pushed_authorization_request_endpoint: ([]const u8)? = null,
    pub device_authorization_endpoint: ([]const u8)? = null,
    pub backchannel_authentication_endpoint: ([]const u8)? = null,
    pub authorization_response_iss_parameter_supported: bool = false,
    pub require_pushed_authorization_requests: bool = false,
    pub mtls_endpoint_aliases: MtlsEndpointAliases? = null,
}

pub struct ProtectedResourceMetadata {
    pub resource: []const u8,
    pub authorization_servers: []const []const u8 = &.{},
    pub jwks_uri: ([]const u8)? = null,
    pub scopes_supported: []const []const u8 = &.{},
    pub bearer_methods_supported: []const []const u8 = &.{},
}

pub struct Client {
    pub client_id: []const u8,
    pub client_secret: ([]const u8)? = null,
    pub token_endpoint_auth_method: ([]const u8)? = null,
    pub id_token_signed_response_alg: ([]const u8)? = null,
    pub userinfo_signed_response_alg: ([]const u8)? = null,
    pub authorization_signed_response_alg: ([]const u8)? = null,
    pub clock_skew: i64 = 0,
    pub clock_tolerance: i64 = 30,
    pub default_max_age: i64? = null,
    pub require_auth_time: bool = false,
}

pub struct HttpHeader {
    pub name: []u8,
    pub value: []u8,
}

pub struct HttpRequest {
    pub method: []const u8,
    pub url: []u8,
    pub headers: std.ArrayList(HttpHeader) = .empty,
    pub body: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.url);
        for (h of _.headers.items) {
            allocator.free(h.name);
            allocator.free(h.value);
        }
        _.headers.deinit(allocator);
        if (b := _.body) allocator.free(b);
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (*h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) {
                allocator.free(h.value);
                h.value = try allocator.dupe(u8, value);
                return;
            }
        }
        try _.headers.append(allocator, HttpHeader{
            name: try allocator.dupe(u8, name),
            value: try allocator.dupe(u8, value),
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }
}

pub struct HttpResponse {
    pub status: u16,
    pub content_type: []const u8 = "application/json",
    pub www_authenticate: ([]const u8)? = null,
    pub dpop_nonce: ([]const u8)? = null,
    pub body: []const u8 = "",
}

pub struct UrlParam {
    pub key: []u8,
    pub value: []u8,
}

fn isUnreservedFormChar(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c == '-' || c == '.' || c == '_' || c == '~';
}

pub fn formUrlEncode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        if (isUnreservedFormChar(c)) {
            try out.append(allocator, c);
        } else if (c == ' ') {
            try out.append(allocator, '+');
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(c >> 4) & 0x0F]);
            try out.append(allocator, hex[c & 0x0F]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn formUrlDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '+') {
            try out.append(allocator, ' ');
            i += 1;
        } else if (c == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    try out.append(allocator, (hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
            try out.append(allocator, c);
            i += 1;
        } else {
            try out.append(allocator, c);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub struct ParamList {
    pub items: std.ArrayList(UrlParam) = .empty,

    pub static fn init(): ParamList { return ParamList{}; }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.items.items) {
            allocator.free(p.key);
            allocator.free(p.value);
        }
        _.items.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (*p of _.items.items) {
            if (strEq(p.key, key)) {
                allocator.free(p.value);
                p.value = try allocator.dupe(u8, value);
                return;
            }
        }
        try _.items.append(allocator, UrlParam{
            key: try allocator.dupe(u8, key),
            value: try allocator.dupe(u8, value),
        });
    }

    pub fn append(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        try _.items.append(allocator, UrlParam{
            key: try allocator.dupe(u8, key),
            value: try allocator.dupe(u8, value),
        });
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (p of _.items.items) {
            if (strEq(p.key, key)) return p.value;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn delete(*_, allocator: std.mem.Allocator, key: []const u8) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (strEq(_.items.items[i].key, key)) {
                allocator.free(_.items.items[i].key);
                allocator.free(_.items.items[i].value);
                * = _.items.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn toQueryString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let idx: usize = 0;
        for (p of _.items.items) {
            if (idx > 0) try out.append(allocator, '&');
            idx += 1;
            const ek = try formUrlEncode(allocator, p.key);
            defer allocator.free(ek);
            const ev = try formUrlEncode(allocator, p.value);
            defer allocator.free(ev);
            try out.appendSlice(allocator, ek);
            try out.append(allocator, '=');
            try out.appendSlice(allocator, ev);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub static fn parseQueryString(allocator: std.mem.Allocator, raw: []const u8): !ParamList {
        let list = ParamList.init();
        errdefer list.deinit(allocator);
        let s = raw;
        if (s.len > 0 && (s[0] == '?' || s[0] == '#')) s = s[1..];
        let pos: usize = 0;
        while (pos < s.len) {
            let end = pos;
            while (end < s.len && s[end] != '&') end += 1;
            const seg = s[pos..end];
            if (seg.len > 0) {
                if (eq_pos := std.mem.indexOfScalar(u8, seg, '=')) {
                    const k = try formUrlDecode(allocator, seg[0..eq_pos]);
                    errdefer allocator.free(k);
                    const v = try formUrlDecode(allocator, seg[eq_pos + 1 ..]);
                    try list.items.append(allocator, UrlParam{ key: k, value: v });
                } else {
                    const k = try formUrlDecode(allocator, seg);
                    const v = try allocator.dupe(u8, "");
                    try list.items.append(allocator, UrlParam{ key: k, value: v });
                }
            }
            if (end >= s.len) break;
            pos = end + 1;
        }
        return list;
    }
}

pub struct RequestOptions {
    pub allow_insecure_requests: bool = false,
    pub use_mtls_alias: bool = false,
    pub dpop_proof: ([]const u8)? = null,
    pub now_epoch: i64 = 1700000000,
}

pub struct TokenEndpointResponse {
    pub access_token: []u8,
    pub token_type: []u8,
    pub expires_in: i64? = null,
    pub refresh_token: ([]u8)? = null,
    pub scope: ([]u8)? = null,
    pub id_token: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.access_token);
        allocator.free(_.token_type);
        if (r := _.refresh_token) allocator.free(r);
        if (s := _.scope) allocator.free(s);
        if (it := _.id_token) allocator.free(it);
    }
}

pub struct PushedAuthorizationResponse {
    pub request_uri: []u8,
    pub expires_in: i64,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.request_uri);
    }
}

pub struct DeviceAuthorizationResponse {
    pub device_code: []u8,
    pub user_code: []u8,
    pub verification_uri: []u8,
    pub verification_uri_complete: ([]u8)? = null,
    pub expires_in: i64,
    pub interval: i64? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.device_code);
        allocator.free(_.user_code);
        allocator.free(_.verification_uri);
        if (v := _.verification_uri_complete) allocator.free(v);
    }
}

pub struct BackchannelAuthenticationResponse {
    pub auth_req_id: []u8,
    pub expires_in: i64,
    pub interval: i64? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.auth_req_id);
    }
}

pub struct IntrospectionResponse {
    pub active: bool,
    pub scope: ([]u8)? = null,
    pub client_id: ([]u8)? = null,
    pub username: ([]u8)? = null,
    pub token_type: ([]u8)? = null,
    pub sub: ([]u8)? = null,
    pub aud: ([]u8)? = null,
    pub iss: ([]u8)? = null,
    pub exp: i64? = null,
    pub iat: i64? = null,
    pub nbf: i64? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.scope) allocator.free(s);
        if (c := _.client_id) allocator.free(c);
        if (u := _.username) allocator.free(u);
        if (t := _.token_type) allocator.free(t);
        if (sub := _.sub) allocator.free(sub);
        if (a := _.aud) allocator.free(a);
        if (i := _.iss) allocator.free(i);
    }
}

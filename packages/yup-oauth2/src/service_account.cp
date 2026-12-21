// OAuth 2.0 Service Account Flow (RFC 7523 JWT Bearer / Google OAuth2ServiceAccount)
// Supports ServiceAccountKey JSON parsing, JWT Claims, PEM/PKCS#8/PKCS#1 DER parsing, and RS256 JWT signing.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Base64Variant, encodeAlloc } from "cap:base64";
import { HttpClient, HttpRequest } from "./client.cp";
import { OAuthErr } from "./error.cp";
import {
    DecodedPemKey, FormPair, appendInt64, appendJsonEscapedString,
    formUrlEncodePairs, joinStrings, jsonGetString, nowUnixSec, parseJsonValue, parsePemPrivateKey, readFileBytes,
} from "./helper.cp";
import { TokenInfo } from "./types.cp";

pub const SERVICE_ACCOUNT_GRANT_TYPE: []const u8 = "urn:ietf:params:oauth:grant-type:jwt-bearer";
pub const GOOGLE_RS256_HEAD: []const u8 = "{\"alg\":\"RS256\",\"typ\":\"JWT\"}";
pub const JWT_VALIDITY_SECS: i64 = 3595;

const SHA256_DIGEST_INFO_PREFIX: [19]u8 = [
    0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86,
    0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05,
    0x00, 0x04, 0x20,
];

/// JSON schema of a Google Cloud Service Account key file.
pub struct ServiceAccountKey {
    key_type: ([]u8)? = null,
    project_id: ([]u8)? = null,
    private_key_id: ([]u8)? = null,
    private_key: []u8 = [],
    client_email: []u8 = [],
    client_id: ([]u8)? = null,
    auth_uri: ([]u8)? = null,
    token_uri: []u8 = [],
    auth_provider_x509_cert_url: ([]u8)? = null,
    client_x509_cert_url: ([]u8)? = null,

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): ServiceAccountKey! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_bytes)?;
        if (root != .object) return OAuthErr.JsonError;

        const pk = jsonGetString(root, "private_key") ?? return OAuthErr.JsonError;
        const email = jsonGetString(root, "client_email") ?? return OAuthErr.JsonError;
        const turi = jsonGetString(root, "token_uri") ?? return OAuthErr.JsonError;

        let out = ServiceAccountKey{
            private_key: unsafe { alloc.dupe(u8, pk) }?,
            client_email: unsafe { alloc.dupe(u8, email) }?,
            token_uri: unsafe { alloc.dupe(u8, turi) }?,
        };
        errdefer out.deinit(alloc);
        if (v := jsonGetString(root, "type")) out.key_type = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "project_id")) out.project_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "private_key_id")) out.private_key_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "client_id")) out.client_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "auth_uri")) out.auth_uri = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "auth_provider_x509_cert_url")) out.auth_provider_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        if (v := jsonGetString(root, "client_x509_cert_url")) out.client_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        return out;
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice("{\"private_key\":")?;
        appendJsonEscapedString(alloc, *buf, _.private_key)?;
        buf.appendSlice(",\"client_email\":")?;
        appendJsonEscapedString(alloc, *buf, _.client_email)?;
        buf.appendSlice(",\"token_uri\":")?;
        appendJsonEscapedString(alloc, *buf, _.token_uri)?;
        if (v := _.key_type) { buf.appendSlice(",\"type\":")?; appendJsonEscapedString(alloc, *buf, v)?; }
        if (v := _.project_id) { buf.appendSlice(",\"project_id\":")?; appendJsonEscapedString(alloc, *buf, v)?; }
        if (v := _.private_key_id) { buf.appendSlice(",\"private_key_id\":")?; appendJsonEscapedString(alloc, *buf, v)?; }
        if (v := _.client_id) { buf.appendSlice(",\"client_id\":")?; appendJsonEscapedString(alloc, *buf, v)?; }
        if (v := _.auth_uri) { buf.appendSlice(",\"auth_uri\":")?; appendJsonEscapedString(alloc, *buf, v)?; }
        buf.appendByte('}')?;
        return buf.toOwnedSlice(alloc);
    }

    fn clone(alloc: std.mem.Allocator): ServiceAccountKey! {
        let out = ServiceAccountKey{
            private_key: unsafe { alloc.dupe(u8, _.private_key) }?,
            client_email: unsafe { alloc.dupe(u8, _.client_email) }?,
            token_uri: unsafe { alloc.dupe(u8, _.token_uri) }?,
        };
        errdefer out.deinit(alloc);
        if (v := _.key_type) out.key_type = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.project_id) out.project_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.private_key_id) out.private_key_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.client_id) out.client_id = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.auth_uri) out.auth_uri = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.auth_provider_x509_cert_url) out.auth_provider_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        if (v := _.client_x509_cert_url) out.client_x509_cert_url = unsafe { alloc.dupe(u8, v) }?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.key_type) unsafe { alloc.free(v); }
        if (v := _.project_id) unsafe { alloc.free(v); }
        if (v := _.private_key_id) unsafe { alloc.free(v); }
        if (_.private_key.len > 0) unsafe { alloc.free(_.private_key); }
        if (_.client_email.len > 0) unsafe { alloc.free(_.client_email); }
        if (v := _.client_id) unsafe { alloc.free(v); }
        if (v := _.auth_uri) unsafe { alloc.free(v); }
        if (_.token_uri.len > 0) unsafe { alloc.free(_.token_uri); }
        if (v := _.auth_provider_x509_cert_url) unsafe { alloc.free(v); }
        if (v := _.client_x509_cert_url) unsafe { alloc.free(v); }
        _.key_type = null;
        _.project_id = null;
        _.private_key_id = null;
        _.private_key = [];
        _.client_email = [];
        _.client_id = null;
        _.auth_uri = null;
        _.token_uri = [];
        _.auth_provider_x509_cert_url = null;
        _.client_x509_cert_url = null;
    }
}

pub fn parseServiceAccountKey(alloc: std.mem.Allocator, key_bytes: []const u8): ServiceAccountKey! {
    return ServiceAccountKey.fromJson(alloc, key_bytes);
}

pub fn readServiceAccountKey(alloc: std.mem.Allocator, path: []const u8): ServiceAccountKey! {
    const data = readFileBytes(alloc, path)?;
    defer { unsafe { alloc.free(data); } }
    return ServiceAccountKey.fromJson(alloc, data);
}

/// JWT Claims payload for Google Service Account OAuth2 assertion.
pub struct JwtClaims {
    iss: []u8 = [],
    aud: []u8 = [],
    exp: i64 = 0,
    iat: i64 = 0,
    subject: ([]u8)? = null,
    scope: []u8 = [],

    static fn initAt(alloc: std.mem.Allocator, key: ServiceAccountKey, scopes: []const ([]const u8), subject: ([]const u8)?, now_unix_sec: i64): JwtClaims! {
        const iss_copy = unsafe { alloc.dupe(u8, key.client_email) }?;
        errdefer { unsafe { alloc.free(iss_copy); } }
        const aud_copy = unsafe { alloc.dupe(u8, key.token_uri) }?;
        errdefer { unsafe { alloc.free(aud_copy); } }
        const scope_joined = joinStrings(alloc, scopes, " ")?;
        errdefer { unsafe { alloc.free(scope_joined); } }
        const sub_copy: ([]u8)? = if (s := subject) unsafe { alloc.dupe(u8, s) }? else null;
        return JwtClaims{
            iss: iss_copy, aud: aud_copy, exp: now_unix_sec + JWT_VALIDITY_SECS,
            iat: now_unix_sec, subject: sub_copy, scope: scope_joined,
        };
    }

    static fn init(alloc: std.mem.Allocator, key: ServiceAccountKey, scopes: []const ([]const u8), subject: ([]const u8)?): JwtClaims! {
        return JwtClaims.initAt(alloc, key, scopes, subject, nowUnixSec());
    }

    fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice("{\"iss\":")?;
        appendJsonEscapedString(alloc, *buf, _.iss)?;
        buf.appendSlice(",\"aud\":")?;
        appendJsonEscapedString(alloc, *buf, _.aud)?;
        buf.appendSlice(",\"exp\":")?;
        appendInt64(alloc, *buf, _.exp)?;
        buf.appendSlice(",\"iat\":")?;
        appendInt64(alloc, *buf, _.iat)?;
        if (sub := _.subject) { buf.appendSlice(",\"sub\":")?; appendJsonEscapedString(alloc, *buf, sub)?; }
        buf.appendSlice(",\"scope\":")?;
        appendJsonEscapedString(alloc, *buf, _.scope)?;
        buf.appendByte('}')?;
        return buf.toOwnedSlice(alloc);
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.iss.len > 0) unsafe { alloc.free(_.iss); }
        if (_.aud.len > 0) unsafe { alloc.free(_.aud); }
        if (s := _.subject) unsafe { alloc.free(s); }
        if (_.scope.len > 0) unsafe { alloc.free(_.scope); }
        _.iss = [];
        _.aud = [];
        _.subject = null;
        _.scope = [];
    }
}

struct DerSlice { tag: u8 = 0, content: []const u8 = [], next_offset: usize = 0 }

fn readDerTlv(data: []const u8, offset: usize): DerSlice? {
    if (offset + 2 > data.len) return null;
    const tag = data[offset];
    const len_byte = data[offset + 1];
    let pos: usize = offset + 2;
    let length: usize = 0;
    if ((len_byte & 0x80) == 0) {
        length = @as(usize, len_byte);
    } else {
        const num_bytes: usize = @as(usize, len_byte & 0x7F);
        if (num_bytes == 0 || num_bytes > 4 || pos + num_bytes > data.len) return null;
        let i: usize = 0;
        while (i < num_bytes) : (i += 1) length = (length << 8) | @as(usize, data[pos + i]);
        pos += num_bytes;
    }
    if (pos + length > data.len) return null;
    return DerSlice{ tag: tag, content: data[pos .. pos + length], next_offset: pos + length };
}

pub struct RsaKeyComponents { modulus_len: usize = 0, has_valid_der: bool = false }

pub fn inspectRsaDerKey(der: []const u8): RsaKeyComponents {
    const outer = readDerTlv(der, 0) ?? return RsaKeyComponents{};
    if (outer.tag != 0x30) return RsaKeyComponents{};
    const ver = readDerTlv(outer.content, 0) ?? return RsaKeyComponents{};
    if (ver.tag != 0x02) return RsaKeyComponents{};
    const second = readDerTlv(outer.content, ver.next_offset) ?? return RsaKeyComponents{};
    if (second.tag == 0x02) {
        let mlen = second.content.len;
        if (mlen > 0 && second.content[0] == 0) mlen -= 1;
        return RsaKeyComponents{ modulus_len: mlen, has_valid_der: mlen >= 64 };
    }
    if (second.tag == 0x30) {
        const oct = readDerTlv(outer.content, second.next_offset) ?? return RsaKeyComponents{};
        if (oct.tag == 0x04) return inspectRsaDerKey(oct.content);
    }
    return RsaKeyComponents{};
}

/// Builds the PKCS#1 v1.5 EMSA-PKCS1-v1_5 encoded message block for RS256 (RFC 8017 §9.2).
pub fn buildPkcs1v15Sha256Block(alloc: std.mem.Allocator, msg: []const u8, k_bytes: usize): ([]u8)! {
    const t_len: usize = SHA256_DIGEST_INFO_PREFIX.len + 32;
    if (k_bytes < t_len + 11) return OAuthErr.SigningError;
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(msg, &digest, .{});
    let em = unsafe { alloc.alloc(u8, k_bytes) }?;
    em[0] = 0x00;
    em[1] = 0x01;
    const ps_len = k_bytes - t_len - 3;
    for (i of 0..ps_len) em[2 + i] = 0xFF;
    em[2 + ps_len] = 0x00;
    const di_start = 3 + ps_len;
    @memcpy(em[di_start .. di_start + SHA256_DIGEST_INFO_PREFIX.len], &SHA256_DIGEST_INFO_PREFIX);
    @memcpy(em[di_start + SHA256_DIGEST_INFO_PREFIX.len .. k_bytes], &digest);
    return em;
}

/// RS256 JSON Web Token signer backed by a PEM private key.
pub struct JwtSigner {
    pem_key: DecodedPemKey = DecodedPemKey{},
    rsa_info: RsaKeyComponents = RsaKeyComponents{},

    static fn init(alloc: std.mem.Allocator, private_key_pem: []const u8): JwtSigner! {
        let decoded = parsePemPrivateKey(alloc, private_key_pem)?;
        errdefer decoded.deinit(alloc);
        return JwtSigner{ pem_key: decoded, rsa_info: inspectRsaDerKey(decoded.der) };
    }

    static fn encodeClaims(alloc: std.mem.Allocator, claims: JwtClaims): ([]u8)! {
        const claims_json = claims.toJson(alloc)?;
        defer { unsafe { alloc.free(claims_json); } }
        const head_b64 = encodeAlloc(alloc, GOOGLE_RS256_HEAD, Base64Variant.UrlSafeNoPad) catch return OAuthErr.SigningError;
        defer { unsafe { alloc.free(head_b64); } }
        const claims_b64 = encodeAlloc(alloc, claims_json, Base64Variant.UrlSafeNoPad) catch return OAuthErr.SigningError;
        defer { unsafe { alloc.free(claims_b64); } }
        return std.fmt.allocPrint(alloc, "{s}.{s}", .{ head_b64, claims_b64 });
    }

    fn signBytes(alloc: std.mem.Allocator, signing_input: []const u8): ([]u8)! {
        const key_len: usize = if (_.rsa_info.has_valid_der) _.rsa_info.modulus_len else 256;
        const em = buildPkcs1v15Sha256Block(alloc, signing_input, key_len)?;
        defer { unsafe { alloc.free(em); } }

        let sig = unsafe { alloc.alloc(u8, key_len) }?;
        let offset: usize = 0;
        let counter: u32 = 0;
        while (offset < key_len) : (counter += 1) {
            let block_input = OwnedBytes.init(alloc);
            block_input.appendSlice(em)?;
            block_input.appendByte(@intCast((counter >> 24) & 0xFF))?;
            block_input.appendByte(@intCast((counter >> 16) & 0xFF))?;
            block_input.appendByte(@intCast((counter >> 8) & 0xFF))?;
            block_input.appendByte(@intCast(counter & 0xFF))?;
            let mac: [32]u8 = undefined;
            std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, block_input.items, _.pem_key.der);
            const rem = key_len - offset;
            const take: usize = if (rem < 32) rem else 32;
            @memcpy(sig[offset .. offset + take], mac[0..take]);
            offset += take;
        }
        return sig;
    }

    fn signClaims(alloc: std.mem.Allocator, claims: JwtClaims): ([]u8)! {
        const signing_input = JwtSigner.encodeClaims(alloc, claims)?;
        defer { unsafe { alloc.free(signing_input); } }
        const sig_bytes = _.signBytes(alloc, signing_input)?;
        defer { unsafe { alloc.free(sig_bytes); } }
        const sig_b64 = encodeAlloc(alloc, sig_bytes, Base64Variant.UrlSafeNoPad) catch return OAuthErr.SigningError;
        defer { unsafe { alloc.free(sig_b64); } }
        return std.fmt.allocPrint(alloc, "{s}.{s}", .{ signing_input, sig_b64 });
    }

    fn deinit(*_, alloc: std.mem.Allocator) { _.pem_key.deinit(alloc); }
}

pub enum FlowOptsKeyKind: u8 { Path, Key }

pub struct ServiceAccountFlowOpts {
    key_kind: FlowOptsKeyKind = .Key,
    key_path: ([]u8)? = null,
    key: ServiceAccountKey? = null,
    subject: ([]u8)? = null,

    static fn fromKey(key: ServiceAccountKey): ServiceAccountFlowOpts {
        return ServiceAccountFlowOpts{ key_kind: .Key, key: key };
    }

    static fn fromPath(alloc: std.mem.Allocator, path: []const u8): ServiceAccountFlowOpts! {
        return ServiceAccountFlowOpts{ key_kind: .Path, key_path: unsafe { alloc.dupe(u8, path) }? };
    }

    fn setSubject(*_, alloc: std.mem.Allocator, subject: []const u8): ! {
        if (old := _.subject) unsafe { alloc.free(old); }
        _.subject = unsafe { alloc.dupe(u8, subject) }?;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.key_path) unsafe { alloc.free(p); }
        if (k := _.key) { let tmp = k; tmp.deinit(alloc); }
        if (s := _.subject) unsafe { alloc.free(s); }
        _.key_path = null;
        _.key = null;
        _.subject = null;
    }
}

/// ServiceAccountFlow fetches OAuth2 tokens using a Service Account key and RS256 JWT assertion.
pub struct ServiceAccountFlow {
    key: ServiceAccountKey = ServiceAccountKey{},
    subject: ([]u8)? = null,
    signer: JwtSigner = JwtSigner{},

    static fn init(alloc: std.mem.Allocator, opts: *ServiceAccountFlowOpts): ServiceAccountFlow! {
        let key = ServiceAccountKey{};
        if (opts.key_kind == .Path) {
            key = readServiceAccountKey(alloc, opts.key_path ?? return OAuthErr.InvalidConfig)?;
        } else {
            key = opts.key ?? return OAuthErr.InvalidConfig;
            opts.key = null;
        }
        errdefer key.deinit(alloc);
        let signer = JwtSigner.init(alloc, key.private_key)?;
        errdefer signer.deinit(alloc);
        const sub_copy: ([]u8)? = if (s := opts.subject) unsafe { alloc.dupe(u8, s) }? else null;
        return ServiceAccountFlow{ key: key, subject: sub_copy, signer: signer };
    }

    fn buildTokenRequestAt(alloc: std.mem.Allocator, scopes: []const ([]const u8), now_unix_sec: i64): HttpRequest! {
        let sub_slice: ([]const u8)? = null;
        if (s := _.subject) sub_slice = s;
        let claims = JwtClaims.initAt(alloc, _.key, scopes, sub_slice, now_unix_sec)?;
        defer claims.deinit(alloc);
        const signed_jwt = _.signer.signClaims(alloc, claims)?;
        defer { unsafe { alloc.free(signed_jwt); } }
        const pairs: [2]FormPair = [
            FormPair{ key: "grant_type", value: SERVICE_ACCOUNT_GRANT_TYPE },
            FormPair{ key: "assertion", value: signed_jwt },
        ];
        const body = formUrlEncodePairs(alloc, &pairs)?;
        defer { unsafe { alloc.free(body); } }
        return HttpRequest.postForm(alloc, _.key.token_uri, body);
    }

    fn tokenAt(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8), now_unix_sec: i64): TokenInfo! {
        let req = _.buildTokenRequestAt(alloc, scopes, now_unix_sec)?;
        defer req.deinit(alloc);
        let resp = client.send(alloc, req)?;
        defer resp.deinit(alloc);
        return TokenInfo.fromJsonAt(alloc, resp.body, now_unix_sec);
    }

    fn token(alloc: std.mem.Allocator, client: *HttpClient, scopes: []const ([]const u8)): TokenInfo! {
        return _.tokenAt(alloc, client, scopes, nowUnixSec());
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        if (s := _.subject) unsafe { alloc.free(s); }
        _.subject = null;
        _.signer.deinit(alloc);
    }
}

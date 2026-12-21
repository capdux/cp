// ============================================================================
// packages/acme/src/challenge.cp — RFC 8555 HTTP-01 & DNS-01 Challenge Manager
// Production-grade path-traversal-safe HTTP-01 challenge responder store and
// wildcard-aware DNS-01 TXT record formatter.
// ============================================================================

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { AcmeError } from "./types.cp";

pub const HTTP01_WELL_KNOWN_PREFIX: []const u8 = "/.well-known/acme-challenge/";
pub const DNS01_RECORD_PREFIX: []const u8 = "_acme-challenge.";
pub const MAX_CHALLENGE_TOKEN_LEN: usize = 256;

/// Validates an RFC 8555 challenge token against the strict base64url allowlist
/// (`A-Z`, `a-z`, `0-9`, `-`, `_`) with length in `1..=256`.
/// Automatically rejects `..`, `/`, `\`, null bytes, whitespace, and percent-encoding.
pub fn isSafeChallengeToken(token: []const u8): bool {
    if (token.len == 0 || token.len > MAX_CHALLENGE_TOKEN_LEN) {
        return false;
    }
    for (b of token) {
        const is_upper = (b >= 'A' && b <= 'Z');
        const is_lower = (b >= 'a' && b <= 'z');
        const is_digit = (b >= '0' && b <= '9');
        const is_url_sym = (b == '-' || b == '_');
        if (!is_upper && !is_lower && !is_digit && !is_url_sym) {
            return false;
        }
    }
    return true;
}

/// Extracts and validates an HTTP-01 challenge token from an incoming HTTP request path.
/// Strips any query string (`?...`) before checking the `/.well-known/acme-challenge/` prefix.
pub fn extractHttp01TokenFromPath(request_path: []const u8): ([]const u8)? {
    const clean_path = if (q_idx := std.mem.indexOfScalar(u8, request_path, '?'))
        request_path[0..q_idx]
    else
        request_path;

    if (!std.mem.startsWith(u8, clean_path, HTTP01_WELL_KNOWN_PREFIX)) {
        return null;
    }
    const token = clean_path[HTTP01_WELL_KNOWN_PREFIX.len..];
    if (!isSafeChallengeToken(token)) {
        return null;
    }
    return token;
}

struct Http01Entry {
    token: OwnedStr;
    key_auth: OwnedStr;
    expires_at_unix: u64;
}

/// In-memory HTTP-01 challenge responder store with TTL expiration and cleanup,
/// ready for port-80 responders (`CapTun` / `CapGate` / `cap:http`).
pub struct Http01ChallengeStore {
    alloc: std.mem.Allocator;
    entries: ManagedVec<Http01Entry>;

    pub static fn init(alloc: std.mem.Allocator): Http01ChallengeStore {
        return Http01ChallengeStore{
            alloc: alloc,
            entries: ManagedVec<Http01Entry>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].token.deinit();
            _.entries.items[i].key_auth.deinit();
        }
        _.entries.deinit();
    }

    pub fn put(*_, token: []const u8, key_auth: []const u8, expires_at_unix: u64): void ! AcmeError {
        if (!isSafeChallengeToken(token)) {
            return AcmeError.InvalidToken;
        }

        // Update existing entry in-place if token already exists.
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].token.asSlice(), token)) {
                let dup_auth = OwnedStr.fromSlice(_.alloc, key_auth) catch return AcmeError.OutOfMemory;
                _.entries.items[i].key_auth.deinit();
                _.entries.items[i].key_auth = dup_auth;
                _.entries.items[i].expires_at_unix = expires_at_unix;
                return;
            }
            i += 1;
        }

        let dup_token = OwnedStr.fromSlice(_.alloc, token) catch return AcmeError.OutOfMemory;
        let dup_auth = OwnedStr.fromSlice(_.alloc, key_auth) catch return AcmeError.OutOfMemory;

        _.entries.push(Http01Entry{
            token: dup_token,
            key_auth: dup_auth,
            expires_at_unix: expires_at_unix,
        }) catch return AcmeError.OutOfMemory;
    }

    pub fn lookup(token: []const u8, now_unix: u64): ([]const u8)? {
        if (!isSafeChallengeToken(token)) {
            return null;
        }
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.token.asSlice(), token)) {
                if (entry.expires_at_unix != 0 && now_unix >= entry.expires_at_unix) {
                    return null;
                }
                return entry.key_auth.asSlice();
            }
        }
        return null;
    }

    pub fn remove(*_, token: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].token.asSlice(), token)) {
                if (removed := _.entries.swapRemove(i)) {
                    let r = removed;
                    r.token.deinit();
                    r.key_auth.deinit();
                }
                return;
            }
            i += 1;
        }
    }

    pub fn purgeExpired(*_, now_unix: u64): usize {
        let removed_count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const exp = _.entries.items[i].expires_at_unix;
            if (exp != 0 && now_unix >= exp) {
                if (removed := _.entries.swapRemove(i)) {
                    let r = removed;
                    r.token.deinit();
                    r.key_auth.deinit();
                }
                removed_count += 1;
            } else {
                i += 1;
            }
        }
        return removed_count;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn handleHttpPath(path: []const u8, now_unix: u64): ([]const u8)? {
        const token = extractHttp01TokenFromPath(path) ?? return null;
        return _.lookup(token, now_unix);
    }
}

fn isValidDnsBaseDomain(base: []const u8): bool {
    if (base.len == 0 || base.len > 253) return false;
    if (base[0] == '.' || base[base.len - 1] == '.') return false;

    let label_len: usize = 0;
    let prev_dot = false;
    let i: usize = 0;
    while (i < base.len) {
        const c = base[i];
        if (c == '.') {
            if (prev_dot || label_len == 0 || label_len > 63) return false;
            if (i > 0 && base[i - 1] == '-') return false;
            label_len = 0;
            prev_dot = true;
        } else {
            const is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
            const is_digit = (c >= '0' && c <= '9');
            const is_hyphen = (c == '-');
            if (!is_alpha && !is_digit && !is_hyphen) return false;
            if (label_len == 0 && is_hyphen) return false;
            label_len += 1;
            prev_dot = false;
        }
        i += 1;
    }
    if (label_len == 0 || label_len > 63) return false;
    if (base[base.len - 1] == '-') return false;
    return true;
}

/// Formats the DNS-01 TXT record name for a domain.
/// Wildcard domains have their leading `*.` stripped before prefixing `_acme-challenge.`
/// (e.g. `*.example.com` -> `_acme-challenge.example.com`).
pub fn formatDns01RecordName(alloc: std.mem.Allocator, domain: []const u8): []u8 ! AcmeError {
    if (domain.len == 0) return AcmeError.InvalidDomain;

    let base = domain;
    if (std.mem.startsWith(u8, base, "*.")) {
        base = base[2..];
    }
    if (!isValidDnsBaseDomain(base)) {
        return AcmeError.InvalidDomain;
    }

    let out = OwnedBytes.init(alloc);
    out.reserve(DNS01_RECORD_PREFIX.len + base.len) catch return AcmeError.OutOfMemory;
    out.appendSlice(DNS01_RECORD_PREFIX) catch return AcmeError.OutOfMemory;
    out.appendSlice(base) catch return AcmeError.OutOfMemory;
    return out.toOwnedSlice() catch return AcmeError.OutOfMemory;
}

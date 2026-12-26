// Origin: /data/dev/capcode/src/opencode/core/machineLink.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// lib/security/ticket.cp — HMAC-SHA256 One-Time Anti-Replay Access Ticket Service (`cap:security/ticket`)
// Provides domain-separated, scoped, expiring, constant-time verified one-time access tickets
// with bounded replay-nonce tracking and both immediate and graceful-overlap signing key rotation.
// Token wire format: `<kid>.<expires_ms>.<nonce_hex>.<scope>.<hmac_sha256_hex>`
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { hmacSha256Raw } from "../crypto/hmac.cp";
import { sha256Raw } from "../crypto/hash.cp";
import { fillRandom } from "../crypto/random.cp";
import { ctEqual } from "cap:bin";

pub const DEFAULT_TICKET_TTL_MS: i64 = 60 * 60 * 1000;
pub const DEFAULT_TICKET_DOMAIN: []const u8 = "cap-access-ticket-v1";

pub err TicketError {
    OutOfMemory,
    InvalidArgument,
    InvalidScope,
    TicketInvalid,
    TicketExpired,
    ScopeMismatch,
    ReplayDetected,
    KeyRevoked,
}

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn hasNulOrControl(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\r' || c == '\n') return true;
    }
    return false;
}

fn isValidScope(scope: []const u8): bool {
    if (scope.len == 0 || scope.len > 64) return false;
    let i: usize = 0;
    while (i < scope.len) : (i += 1) {
        const c = scope[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == ':' || c == '/';
        if (!ok) return false;
    }
    return true;
}

fn bytesToLowerHex(src: []const u8, dst: []u8): usize {
    const hex_chars = "0123456789abcdef";
    const pairs = if (src.len * 2 <= dst.len) src.len else dst.len / 2;
    let i: usize = 0;
    while (i < pairs) : (i += 1) {
        const b = src[i];
        dst[i * 2] = hex_chars[(b >> 4) & 0x0F];
        dst[i * 2 + 1] = hex_chars[b & 0x0F];
    }
    return pairs * 2;
}

fn parseI64Decimal(s: []const u8): i64? {
    if (s.len == 0 || s.len > 19) return null;
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        acc = std.math.mul(i64, acc, 10) catch return null;
        acc = std.math.add(i64, acc, @as(i64, c - '0')) catch return null;
    }
    return acc;
}

fn parseU32Decimal(s: []const u8): u32? {
    if (s.len == 0 || s.len > 10) return null;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        acc = std.math.mul(u32, acc, 10) catch return null;
        acc = std.math.add(u32, acc, @as(u32, c - '0')) catch return null;
    }
    return acc;
}

/// Owned ticket minted by `TicketService.issue` with automatic RAII `~init()` cleanup.
pub struct IssuedTicket {
    pub token: OwnedBytes,
    pub key_id: u32 = 1,
    pub expires_at_ms: i64 = 0,
    pub nonce_buf: [24]u8 = [0; 24],
    pub nonce_len: usize = 0,
    pub scope_buf: [64]u8 = [0; 64],
    pub scope_len: usize = 0,
    active: bool = true,

    pub fn tokenSlice(): []const u8 {
        return _.token.asSlice();
    }

    pub fn nonceSlice(): []const u8 {
        return _.nonce_buf[0.._.nonce_len];
    }

    pub fn scopeSlice(): []const u8 {
        return _.scope_buf[0.._.scope_len];
    }

    ~init() {
        if (_.active) {
            _.token.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Metadata extracted from a successfully verified ticket.
pub struct VerifiedTicket {
    pub key_id: u32 = 0,
    pub expires_at_ms: i64 = 0,
    pub nonce_buf: [24]u8 = [0; 24],
    pub nonce_len: usize = 0,
    pub scope_buf: [64]u8 = [0; 64],
    pub scope_len: usize = 0,

    pub fn nonceSlice(): []const u8 {
        return _.nonce_buf[0.._.nonce_len];
    }

    pub fn scopeSlice(): []const u8 {
        return _.scope_buf[0.._.scope_len];
    }
}

/// HMAC-SHA256 one-time access ticket minting & anti-replay verification service.
pub struct TicketService {
    alloc: std.mem.Allocator,
    domain: OwnedBytes,
    active_secret: OwnedBytes,
    active_key_id: u32 = 1,
    prev_secret: OwnedBytes,
    prev_key_id: u32 = 0,
    has_prev_key: bool = false,
    default_ttl_ms: i64 = DEFAULT_TICKET_TTL_MS,
    nonce_seq: u64 = 0,
    consumed_nonces: ManagedStringMap<i64>,
    active: bool = true,

    /// Initializes a ticket service with the default domain separation tag `"cap-access-ticket-v1"`.
    pub static fn init(
        alloc: std.mem.Allocator,
        secret: []const u8,
        default_ttl_ms: i64,
    ): TicketService ! TicketError {
        return TicketService.initWithDomain(alloc, DEFAULT_TICKET_DOMAIN, secret, default_ttl_ms);
    }

    /// Initializes a ticket service with a custom domain separation string.
    pub static fn initWithDomain(
        alloc: std.mem.Allocator,
        domain: []const u8,
        secret: []const u8,
        default_ttl_ms: i64,
    ): TicketService ! TicketError {
        if (domain.len == 0 || hasNulOrControl(domain) || secret.len == 0) {
            return TicketError.InvalidArgument;
        }
        let owned_domain = OwnedBytes.fromSlice(alloc, domain) catch return TicketError.OutOfMemory;
        let owned_secret = OwnedBytes.fromSlice(alloc, secret) catch {
            owned_domain.deinit();
            return TicketError.OutOfMemory;
        };
        return TicketService{
            alloc: alloc,
            domain: move owned_domain,
            active_secret: move owned_secret,
            active_key_id: 1,
            prev_secret: OwnedBytes.init(alloc),
            prev_key_id: 0,
            has_prev_key: false,
            default_ttl_ms: if (default_ttl_ms > 0) default_ttl_ms else DEFAULT_TICKET_TTL_MS,
            nonce_seq: 0,
            consumed_nonces: ManagedStringMap<i64>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.consumed_nonces.deinit();
            _.prev_secret.deinit();
            _.active_secret.deinit();
            _.domain.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn activeKeyId(): u32 {
        return _.active_key_id;
    }

    pub fn hasPreviousKey(): bool {
        return _.has_prev_key;
    }

    pub fn consumedCount(): usize {
        return _.consumed_nonces.count();
    }

    /// Immediately rotates the signing key and revokes all previously issued keys.
    pub fn rotateSecret(*_, new_secret: []const u8): void ! TicketError {
        if (new_secret.len == 0) return TicketError.InvalidArgument;
        _.active_secret.clearRetainingCapacity();
        _.active_secret.appendSlice(new_secret) catch return TicketError.OutOfMemory;
        _.prev_secret.clearRetainingCapacity();
        _.prev_key_id = 0;
        _.has_prev_key = false;
        _.active_key_id += 1;
    }

    /// Rotates the signing key while retaining the previous key for verifying in-flight tickets
    /// until `revokePreviousKey()` is called.
    pub fn rotateSecretWithGrace(*_, new_secret: []const u8): void ! TicketError {
        if (new_secret.len == 0) return TicketError.InvalidArgument;
        _.prev_secret.clearRetainingCapacity();
        _.prev_secret.appendSlice(_.active_secret.asSlice()) catch return TicketError.OutOfMemory;
        _.prev_key_id = _.active_key_id;
        _.has_prev_key = true;

        _.active_secret.clearRetainingCapacity();
        _.active_secret.appendSlice(new_secret) catch return TicketError.OutOfMemory;
        _.active_key_id += 1;
    }

    /// Revokes the retained grace-period previous signing key immediately.
    pub fn revokePreviousKey(*_) {
        _.prev_secret.clearRetainingCapacity();
        _.prev_key_id = 0;
        _.has_prev_key = false;
    }

    fn secretForKeyId(kid: u32): ([]const u8)? {
        if (kid == _.active_key_id) return _.active_secret.asSlice();
        if (_.has_prev_key && kid == _.prev_key_id) return _.prev_secret.asSlice();
        return null;
    }

    fn computeMac(
        secret: []const u8,
        kid: u32,
        expires_ms: i64,
        nonce: []const u8,
        scope: []const u8,
        subject: []const u8,
        resource: []const u8,
        out_hex: *[64]u8,
    ): void ! TicketError {
        let msg = OwnedBytes.init(_.alloc);
        defer msg.deinit();
        msg.appendFmt("{s}\n{d}\n{d}\n{s}\n{s}\n{s}\n{s}", .{
            _.domain.asSlice(),
            kid,
            expires_ms,
            nonce,
            scope,
            subject,
            resource,
        }) catch return TicketError.OutOfMemory;

        let raw_mac: [32]u8 = [0; 32];
        hmacSha256Raw(&raw_mac, secret, msg.asSlice());
        * = bytesToLowerHex(raw_mac[0..], out_hex[0..]);
    }

    /// Issues a domain-separated, HMAC-SHA256 signed access ticket bound to `(subject, resource, scope, expires_ms)`.
    /// If `ttl_ms <= 0`, falls back to the service's `default_ttl_ms`.
    pub fn issue(
        *_,
        subject: []const u8,
        resource: []const u8,
        scope: []const u8,
        now_ms: i64,
        ttl_ms: i64,
    ): IssuedTicket ! TicketError {
        if (subject.len == 0 || hasNulOrControl(subject)) return TicketError.InvalidArgument;
        if (resource.len == 0 || hasNulOrControl(resource)) return TicketError.InvalidArgument;
        if (!isValidScope(scope)) return TicketError.InvalidScope;

        _.nonce_seq += 1;
        const effective_ttl = if (ttl_ms > 0) ttl_ms else _.default_ttl_ms;
        const expires_ms = std.math.add(i64, now_ms, effective_ttl) catch return TicketError.InvalidArgument;

        // Combine CSPRNG entropy + monotonic sequence + timestamp + subject/resource digest.
        let rnd: [16]u8 = [0; 16];
        fillRandom(rnd[0..]);
        let rnd_hex: [32]u8 = [0; 32];
        * = bytesToLowerHex(rnd[0..], rnd_hex[0..]);

        let seed = OwnedBytes.init(_.alloc);
        defer seed.deinit();
        seed.appendFmt("{s}:{d}:{d}:{s}:{s}", .{
            rnd_hex[0..],
            _.nonce_seq,
            now_ms,
            subject,
            resource,
        }) catch return TicketError.OutOfMemory;

        let digest: [32]u8 = [0; 32];
        sha256Raw(&digest, seed.asSlice());
        let nonce_hex: [16]u8 = [0; 16];
        * = bytesToLowerHex(digest[0..8], nonce_hex[0..]);

        let mac_hex: [64]u8 = [0; 64];
        _.computeMac(
            _.active_secret.asSlice(),
            _.active_key_id,
            expires_ms,
            nonce_hex[0..],
            scope,
            subject,
            resource,
            &mac_hex,
        )?;

        let token = OwnedBytes.init(_.alloc);
        token.appendFmt("{d}.{d}.{s}.{s}.{s}", .{
            _.active_key_id,
            expires_ms,
            nonce_hex[0..],
            scope,
            mac_hex[0..],
        }) catch {
            token.deinit();
            return TicketError.OutOfMemory;
        };

        let out = IssuedTicket{
            token: move token,
            key_id: _.active_key_id,
            expires_at_ms: expires_ms,
            active: true,
        };
        out.nonce_len = copyFixed(out.nonce_buf[0..], nonce_hex[0..]);
        out.scope_len = copyFixed(out.scope_buf[0..], scope);
        return out;
    }

    fn verifyInternal(
        *_,
        token: []const u8,
        subject: []const u8,
        resource: []const u8,
        expected_scope: []const u8,
        now_ms: i64,
        consume: bool,
    ): VerifiedTicket ! TicketError {
        if (subject.len == 0 || hasNulOrControl(subject)) return TicketError.InvalidArgument;
        if (resource.len == 0 || hasNulOrControl(resource)) return TicketError.InvalidArgument;
        if (!isValidScope(expected_scope)) return TicketError.InvalidScope;
        if (token.len == 0 || hasNulOrControl(token)) return TicketError.TicketInvalid;

        // Parse `<kid>.<expires_ms>.<nonce>.<scope>.<mac_hex>`
        const d1 = std.mem.indexOfScalar(u8, token, '.') orelse return TicketError.TicketInvalid;
        const r1 = token[d1 + 1 ..];
        const d2 = std.mem.indexOfScalar(u8, r1, '.') orelse return TicketError.TicketInvalid;
        const r2 = r1[d2 + 1 ..];
        const d3 = std.mem.indexOfScalar(u8, r2, '.') orelse return TicketError.TicketInvalid;
        const r3 = r2[d3 + 1 ..];
        const d4 = std.mem.indexOfScalar(u8, r3, '.') orelse return TicketError.TicketInvalid;

        const kid_str = token[0..d1];
        const exp_str = r1[0..d2];
        const nonce_str = r2[0..d3];
        const scope_str = r3[0..d4];
        const mac_str = r3[d4 + 1 ..];

        if (nonce_str.len == 0 || nonce_str.len > 24 || mac_str.len != 64) {
            return TicketError.TicketInvalid;
        }
        if (std.mem.indexOfScalar(u8, mac_str, '.') != null) return TicketError.TicketInvalid;

        const kid = parseU32Decimal(kid_str) orelse return TicketError.TicketInvalid;
        const expires_ms = parseI64Decimal(exp_str) orelse return TicketError.TicketInvalid;
        if (!isValidScope(scope_str)) return TicketError.TicketInvalid;

        if (!std.mem.eql(u8, scope_str, expected_scope)) {
            return TicketError.ScopeMismatch;
        }

        const key_secret = _.secretForKeyId(kid) orelse return TicketError.KeyRevoked;

        // Constant-time HMAC verification BEFORE revealing expiry or replay state.
        let expected_mac: [64]u8 = [0; 64];
        _.computeMac(key_secret, kid, expires_ms, nonce_str, scope_str, subject, resource, &expected_mac)?;
        if (!ctEqual(mac_str, expected_mac[0..])) {
            return TicketError.TicketInvalid;
        }

        if (now_ms >= expires_ms) {
            return TicketError.TicketExpired;
        }

        if (consume) {
            if (_.consumed_nonces.contains(nonce_str)) {
                return TicketError.ReplayDetected;
            }
            _.consumed_nonces.put(nonce_str, expires_ms) catch return TicketError.OutOfMemory;
        }

        let out = VerifiedTicket{
            key_id: kid,
            expires_at_ms: expires_ms,
        };
        out.nonce_len = copyFixed(out.nonce_buf[0..], nonce_str);
        out.scope_len = copyFixed(out.scope_buf[0..], scope_str);
        return out;
    }

    /// Verifies and atomically consumes a one-time access ticket (subsequent replays fail with `ReplayDetected`).
    pub fn verifyAndConsume(
        *_,
        token: []const u8,
        subject: []const u8,
        resource: []const u8,
        expected_scope: []const u8,
        now_ms: i64,
    ): VerifiedTicket ! TicketError {
        return _.verifyInternal(token, subject, resource, expected_scope, now_ms, true);
    }

    /// Verifies a ticket without recording its nonce in the replay table (for reusable/stateless inspection).
    pub fn verifyReusable(
        *_,
        token: []const u8,
        subject: []const u8,
        resource: []const u8,
        expected_scope: []const u8,
        now_ms: i64,
    ): VerifiedTicket ! TicketError {
        return _.verifyInternal(token, subject, resource, expected_scope, now_ms, false);
    }

    /// Prunes expired nonces from the anti-replay table to bound memory usage.
    /// Returns the number of expired nonce records removed.
    pub fn pruneExpiredConsumed(*_, now_ms: i64): usize {
        let expired_keys = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < expired_keys.length()) : (k += 1) {
                if (p := expired_keys.atMut(k)) p.deinit();
            }
            expired_keys.deinit();
        }

        const slots = _.consumed_nonces.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.consumed_nonces.isOccupied(i)) {
                const exp_ms = _.consumed_nonces.valueAt(i);
                if (now_ms >= exp_ms) {
                    let key_copy = OwnedBytes.fromSlice(_.alloc, _.consumed_nonces.keyAt(i)) catch break;
                    expired_keys.push(move key_copy) catch break;
                }
            }
        }

        let removed: usize = 0;
        let r: usize = 0;
        while (r < expired_keys.length()) : (r += 1) {
            if (p := expired_keys.atMut(r)) {
                if (_.consumed_nonces.remove(p.asSlice())) {
                    removed += 1;
                }
            }
        }
        return removed;
    }
}

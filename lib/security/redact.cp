// Source: Absorbed from /data/dev/capcode/src/opencode/core/miscCoreServices.cp | Synced: 2026-12-26
// lib/security/redact.cp
// Streaming sliding-window secret redactor, KV leader lease store, and OIDC callback/refresh classifier.
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub err SecurityRedactError {
    OutOfMemory,
    InvalidInput,
    LeaseConflict,
    NotFound,
}

// ============================================================================
// 1. EnvSecretRedact
//    Longest-match-first + streaming chunk-boundary window redaction
// ============================================================================

pub const MIN_SECRET_LENGTH: usize = 6;

pub struct SecretEntry {
    pub name: OwnedBytes,
    pub needle: OwnedBytes,
    pub replacement: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, needle: []const u8): SecretEntry ! SecurityRedactError {
        let n = OwnedBytes.fromSlice(alloc, name) catch return SecurityRedactError.OutOfMemory;
        errdefer n.deinit();
        let nd = OwnedBytes.fromSlice(alloc, needle) catch return SecurityRedactError.OutOfMemory;
        errdefer nd.deinit();
        let rep = OwnedBytes.init(alloc);
        errdefer rep.deinit();
        rep.appendFmt("[REDACTED:{s}]", .{name}) catch return SecurityRedactError.OutOfMemory;
        return SecretEntry { name: n, needle: nd, replacement: rep, active: true };
    }

    ~init() {
        if (_.active) {
            _.name.deinit();
            _.needle.deinit();
            _.replacement.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct EnvSecretRedactor {
    alloc: std.mem.Allocator,
    entries: ManagedVec<SecretEntry>,
    pub max_needle_len: usize = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): EnvSecretRedactor {
        return EnvSecretRedactor {
            alloc: alloc,
            entries: ManagedVec<SecretEntry>.init(alloc),
            max_needle_len: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slice = _.entries.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                slice[i].deinit();
            }
            _.entries.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn isActive(): bool {
        return _.entries.len > 0;
    }

    /// Registers a secret needle (ignores needles shorter than MIN_SECRET_LENGTH).
    /// Keeps entries sorted descending by needle length so longest secrets win.
    pub fn registerSecret(*_, name: []const u8, raw_value: []const u8): void ! SecurityRedactError {
        if (raw_value.len < MIN_SECRET_LENGTH) return;
        const cur_slice = _.entries.asSlice();
        let i: usize = 0;
        while (i < cur_slice.len) : (i += 1) {
            if (std.mem.eql(u8, cur_slice[i].needle.asSlice(), raw_value)) return;
        }
        let entry = try SecretEntry.init(_.alloc, name, raw_value);
        _.entries.push(entry) catch {
            entry.deinit();
            return SecurityRedactError.OutOfMemory;
        };
        if (raw_value.len > _.max_needle_len) {
            _.max_needle_len = raw_value.len;
        }
        let mut_slice = _.entries.asMutSlice();
        let idx = mut_slice.len - 1;
        while (idx > 0) : (idx -= 1) {
            const cur_len = mut_slice[idx].needle.asSlice().len;
            const prev_len = mut_slice[idx - 1].needle.asSlice().len;
            if (cur_len > prev_len) {
                const tmp = mut_slice[idx - 1];
                mut_slice[idx - 1] = mut_slice[idx];
                mut_slice[idx] = tmp;
            } else {
                break;
            }
        }
    }

    /// Scrubs all registered secrets from `input` using longest-match-first scan.
    pub fn redactText(input: []const u8): OwnedBytes ! SecurityRedactError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        const slice = _.entries.asSlice();
        if (slice.len == 0 || input.len < MIN_SECRET_LENGTH) {
            out.appendSlice(input) catch return SecurityRedactError.OutOfMemory;
            return out;
        }

        let pos: usize = 0;
        while (pos < input.len) {
            let matched = false;
            let ei: usize = 0;
            while (ei < slice.len) : (ei += 1) {
                const nd = slice[ei].needle.asSlice();
                if (pos + nd.len <= input.len && std.mem.eql(u8, input[pos .. pos + nd.len], nd)) {
                    out.appendSlice(slice[ei].replacement.asSlice()) catch return SecurityRedactError.OutOfMemory;
                    pos += nd.len;
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                out.appendSlice(input[pos .. pos + 1]) catch return SecurityRedactError.OutOfMemory;
                pos += 1;
            }
        }
        return out;
    }

    /// Scrubs `body` using `prefix` and `suffix` context so secrets straddling chunk boundaries
    /// are still redacted cleanly.
    pub fn redactWindow(
        prefix: []const u8,
        body: []const u8,
        suffix: []const u8,
        emit_leading: bool,
    ): OwnedBytes ! SecurityRedactError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        const slice = _.entries.asSlice();
        if (body.len == 0 || slice.len == 0) {
            out.appendSlice(body) catch return SecurityRedactError.OutOfMemory;
            return out;
        }
        let full = OwnedBytes.init(_.alloc);
        defer full.deinit();
        full.appendSlice(prefix) catch return SecurityRedactError.OutOfMemory;
        full.appendSlice(body) catch return SecurityRedactError.OutOfMemory;
        full.appendSlice(suffix) catch return SecurityRedactError.OutOfMemory;

        const full_s = full.asSlice();
        const body_start = prefix.len;
        const body_end = body_start + body.len;
        if (full_s.len < MIN_SECRET_LENGTH) {
            out.appendSlice(body) catch return SecurityRedactError.OutOfMemory;
            return out;
        }

        let cursor = body_start;
        let scan: usize = 0;
        while (scan < full_s.len) {
            let match_len: usize = 0;
            let match_rep: []const u8 = "";
            let ei: usize = 0;
            while (ei < slice.len) : (ei += 1) {
                const nd = slice[ei].needle.asSlice();
                if (scan + nd.len <= full_s.len && std.mem.eql(u8, full_s[scan .. scan + nd.len], nd)) {
                    match_len = nd.len;
                    match_rep = slice[ei].replacement.asSlice();
                    break;
                }
            }
            if (match_len > 0) {
                const m_start = scan;
                const m_end = scan + match_len;
                if (m_end > body_start && m_start < body_end) {
                    const clamped_start = if (m_start > cursor) m_start else cursor;
                    const clamped_end = if (m_end < body_end) m_end else body_end;
                    if (clamped_start > cursor) {
                        out.appendSlice(full_s[cursor..clamped_start]) catch return SecurityRedactError.OutOfMemory;
                    }
                    if (m_start >= body_start || emit_leading) {
                        out.appendSlice(match_rep) catch return SecurityRedactError.OutOfMemory;
                    }
                    if (clamped_end > cursor) cursor = clamped_end;
                }
                scan = m_end;
            } else {
                scan += 1;
            }
        }
        if (cursor < body_end) {
            out.appendSlice(full_s[cursor..body_end]) catch return SecurityRedactError.OutOfMemory;
        }
        return out;
    }
}

// ============================================================================
// 2. KV Leader Lease (`LeaderLeaseStore`)
// ============================================================================

pub struct LeaseRecord {
    pub key: OwnedBytes,
    pub owner: OwnedBytes,
    pub until_ms: i64 = 0,
    pub updated_ms: i64 = 0,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, owner: []const u8, until_ms: i64, now_ms: i64): LeaseRecord ! SecurityRedactError {
        let k = OwnedBytes.fromSlice(alloc, key) catch return SecurityRedactError.OutOfMemory;
        errdefer k.deinit();
        let ow = OwnedBytes.fromSlice(alloc, owner) catch return SecurityRedactError.OutOfMemory;
        return LeaseRecord { key: k, owner: ow, until_ms: until_ms, updated_ms: now_ms, active: true };
    }

    ~init() {
        if (_.active) {
            _.key.deinit();
            _.owner.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct LeaderLeaseStore {
    alloc: std.mem.Allocator,
    leases: ManagedVec<LeaseRecord>,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LeaderLeaseStore {
        return LeaderLeaseStore {
            alloc: alloc,
            leases: ManagedVec<LeaseRecord>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let slice = _.leases.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                slice[i].deinit();
            }
            _.leases.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Takes or renews the lease when free, expired, or already owned by `owner`.
    pub fn claim(*_, key: []const u8, owner: []const u8, ttl_ms: i64, now_ms: i64): bool ! SecurityRedactError {
        let slice = _.leases.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (!std.mem.eql(u8, slice[i].key.asSlice(), key)) continue;
            const same_owner = std.mem.eql(u8, slice[i].owner.asSlice(), owner);
            const expired = slice[i].until_ms <= now_ms;
            if (!same_owner && !expired) {
                return false;
            }
            slice[i].owner.clear();
            slice[i].owner.appendSlice(owner) catch return SecurityRedactError.OutOfMemory;
            slice[i].until_ms = now_ms + ttl_ms;
            slice[i].updated_ms = now_ms;
            return true;
        }
        let rec = try LeaseRecord.init(_.alloc, key, owner, now_ms + ttl_ms, now_ms);
        _.leases.push(rec) catch {
            rec.deinit();
            return SecurityRedactError.OutOfMemory;
        };
        return true;
    }

    /// Releases the lease only if currently held by `owner`.
    pub fn release(*_, key: []const u8, owner: []const u8): bool {
        let slice = _.leases.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (!std.mem.eql(u8, slice[i].key.asSlice(), key)) continue;
            if (!std.mem.eql(u8, slice[i].owner.asSlice(), owner)) return false;
            slice[i].until_ms = 0;
            slice[i].owner.clear();
            return true;
        }
        return false;
    }
}

// ============================================================================
// 3. OIDC Callback & Refresh Classifier
// ============================================================================

pub enum OidcCallbackStatus: u8 {
    ValidCode = 0,
    MissingParams = 1,
    StateMismatch = 2,
    AccessDenied = 3,
    ProviderError = 4,
    MissingCode = 5,
}

pub fn evaluateOidcCallback(
    expected_state: []const u8,
    got_state: []const u8,
    got_code: []const u8,
    got_error: []const u8,
): OidcCallbackStatus {
    if (got_state.len == 0 && got_code.len == 0 && got_error.len == 0) {
        return OidcCallbackStatus.MissingParams;
    }
    if (!std.mem.eql(u8, expected_state, got_state)) {
        return OidcCallbackStatus.StateMismatch;
    }
    if (got_error.len > 0) {
        if (std.mem.eql(u8, got_error, "access_denied")) return OidcCallbackStatus.AccessDenied;
        return OidcCallbackStatus.ProviderError;
    }
    if (got_code.len == 0) return OidcCallbackStatus.MissingCode;
    return OidcCallbackStatus.ValidCode;
}

pub fn isOidcRefreshRejected(oauth_error_code: []const u8): bool {
    return std.mem.eql(u8, oauth_error_code, "invalid_grant") ||
        std.mem.eql(u8, oauth_error_code, "invalid_client") ||
        std.mem.eql(u8, oauth_error_code, "unauthorized_client");
}

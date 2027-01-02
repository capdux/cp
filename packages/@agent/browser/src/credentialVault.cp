// @agent/browser/credentialVault — Model-Blind Opaque-Handle Credential Vault,
// Exact-Origin Binding, RFC 6238 TOTP & Output Redaction Registry.
// Source: hermes-agent/tools/browser_vault_tool.py
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.
//
// Architecture:
//   1. Model-Blind Opaque Handles (`vault:<id>`):
//      - Models only inspect `VaultHandleMeta` (`handle`, `kind`, `label`, `origin`,
//        `identifier`, `has_totp`). Secret values and TOTP seeds never enter model views.
//   2. Exact Origin Normalization & Binding (`normalizeOrigin` / `originsMatchExact`):
//      - Canonicalizes `scheme://host[:port]` (stripping default ports 80/443, lowercasing
//        scheme & host, rejecting missing schemes, wildcards, and cross-origin/subdomain
//        bypass attempts).
//   3. RFC 6238 TOTP Generator (`generateTotp`):
//      - Pure-CP Base32 decoder + `std.crypto.auth.hmac.HmacSha1` dynamic truncation,
//        producing 6-digit (or 7/8-digit) codes with zero heap allocation.
//   4. Output Redaction Registry (`OutputRedactionRegistry`):
//      - Automatically registers stored secrets and freshly minted TOTP codes, rewriting
//        any accidental echo in logs or browser tool outputs to `[REDACTED:vault:<id>]`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const VAULT_HANDLE_PREFIX: []const u8 = "vault:";
pub const DEFAULT_TOTP_PERIOD_SEC: u64 = 30;
pub const DEFAULT_TOTP_DIGITS: u8 = 6;
pub const MIN_REDACT_SECRET_LEN: usize = 4;

pub err CredentialVaultError {
    OutOfMemory,
    InvalidHandle,
    DuplicateHandle,
    HandleNotFound,
    InvalidOrigin,
    OriginMismatch,
    InvalidSecret,
    InvalidTotpSeed,
    InvalidTotpParams,
    TotpNotConfigured,
}

// ============================================================================
// 1. Exact Origin Normalization & Validation
// ============================================================================

/// Normalizes a URL or origin string into canonical `scheme://host[:port]`.
/// - Lowercases `scheme` and `host`.
/// - Strips default ports (`80` for `http`, `443` for `https`).
/// - Rejects missing scheme, empty host, userinfo (`@`), wildcards (`*`), and invalid ports.
pub fn normalizeOrigin(alloc: std.mem.Allocator, url_or_origin: []const u8): CredentialVaultError!OwnedBytes {
    const raw = trimAscii(url_or_origin);
    if (raw.len == 0) return CredentialVaultError.InvalidOrigin;

    const scheme_sep = indexOfExact(raw, "://") orelse return CredentialVaultError.InvalidOrigin;
    if (scheme_sep == 0) return CredentialVaultError.InvalidOrigin;

    const scheme_raw = raw[0..scheme_sep];
    let si: usize = 0;
    while (si < scheme_raw.len) : (si += 1) {
        const c = scheme_raw[si];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (si > 0 && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'));
        if (!ok) return CredentialVaultError.InvalidOrigin;
    }

    const after_scheme = raw[scheme_sep + 3 ..];
    if (after_scheme.len == 0) return CredentialVaultError.InvalidOrigin;

    // Authority ends at '/', '?', or '#'
    let auth_end: usize = 0;
    while (auth_end < after_scheme.len) : (auth_end += 1) {
        const c = after_scheme[auth_end];
        if (c == '/' || c == '?' || c == '#') break;
    }
    const authority = after_scheme[0..auth_end];
    if (authority.len == 0) return CredentialVaultError.InvalidOrigin;

    // Reject userinfo (@), whitespace, or wildcard (*) in authority
    let ai: usize = 0;
    while (ai < authority.len) : (ai += 1) {
        const c = authority[ai];
        if (c == '@' || c == '*' || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            return CredentialVaultError.InvalidOrigin;
        }
    }

    let host_slice: []const u8 = authority;
    let port_slice: []const u8 = "";

    if (authority[0] == '[') {
        // IPv6 bracketed host: [::1] or [::1]:8443
        const close_bracket = findByte(authority, ']') orelse return CredentialVaultError.InvalidOrigin;
        if (close_bracket <= 1) return CredentialVaultError.InvalidOrigin;
        host_slice = authority[0 .. close_bracket + 1];
        if (close_bracket + 1 < authority.len) {
            if (authority[close_bracket + 1] != ':') return CredentialVaultError.InvalidOrigin;
            port_slice = authority[close_bracket + 2 ..];
            if (port_slice.len == 0) return CredentialVaultError.InvalidOrigin;
        }
    } else if (colon_idx := findByte(authority, ':')) {
        host_slice = authority[0..colon_idx];
        port_slice = authority[colon_idx + 1 ..];
        if (host_slice.len == 0 || port_slice.len == 0) return CredentialVaultError.InvalidOrigin;
        // Multiple colons outside IPv6 brackets are invalid
        if (findByte(port_slice, ':') != null) return CredentialVaultError.InvalidOrigin;
    }

    if (host_slice.len == 0) return CredentialVaultError.InvalidOrigin;
    // Reject leading/trailing dot on hostname to avoid ambiguous canonicalization
    if (host_slice[0] == '.' || host_slice[host_slice.len - 1] == '.') {
        return CredentialVaultError.InvalidOrigin;
    }

    let port_num: u16 = 0;
    let has_port = false;
    if (port_slice.len > 0) {
        let parsed: u32 = 0;
        let pi: usize = 0;
        while (pi < port_slice.len) : (pi += 1) {
            const d = port_slice[pi];
            if (d < '0' || d > '9') return CredentialVaultError.InvalidOrigin;
            parsed = parsed * 10 + ((d - '0') as u32);
            if (parsed > 65535) return CredentialVaultError.InvalidOrigin;
        }
        if (parsed == 0) return CredentialVaultError.InvalidOrigin;
        port_num = parsed as u16;
        has_port = true;
    }

    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < scheme_raw.len) : (i += 1) {
        out.appendByte(toLowerAscii(scheme_raw[i])) catch return CredentialVaultError.OutOfMemory;
    }
    const is_http = std.mem.eql(u8, out.asSlice(), "http");
    const is_https = std.mem.eql(u8, out.asSlice(), "https");

    out.appendSlice("://") catch return CredentialVaultError.OutOfMemory;
    i = 0;
    while (i < host_slice.len) : (i += 1) {
        out.appendByte(toLowerAscii(host_slice[i])) catch return CredentialVaultError.OutOfMemory;
    }

    const is_default_port = (is_http && port_num == 80) || (is_https && port_num == 443);
    if (has_port && !is_default_port) {
        out.appendFmt(":{d}", .{port_num}) catch return CredentialVaultError.OutOfMemory;
    }

    return out;
}

/// Strictly compares two URLs/origins for exact canonical origin equality
/// (`scheme + host + port`). Rejects cross-origin, port mismatch, and subdomain bypass.
pub fn originsMatchExact(
    alloc: std.mem.Allocator,
    bound_origin: []const u8,
    page_url: []const u8,
): bool {
    let norm_bound = normalizeOrigin(alloc, bound_origin) catch return false;
    let norm_page = normalizeOrigin(alloc, page_url) catch return false;
    return std.mem.eql(u8, norm_bound.asSlice(), norm_page.asSlice());
}

// ============================================================================
// 2. RFC 6238 TOTP (HMAC-SHA1, Base32 Seed, 6/7/8 Digits)
// ============================================================================

/// Fixed stack buffer holding a generated TOTP code with explicit zeroization.
pub struct TotpCode {
    pub buf: [8]u8 = [0; 8],
    pub len: u8 = 0,
    pub period_sec: u64 = DEFAULT_TOTP_PERIOD_SEC,
    pub valid_until_sec: u64 = 0,

    pub fn asSlice(): []const u8 {
        return _.buf[0..(_.len as usize)];
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buf.len) : (i += 1) {
            _.buf[i] = 0;
        }
        _.len = 0;
    }
}

/// Validates and decodes an RFC 4648 Base32 secret into `out_buf`.
/// Ignores ASCII whitespace, hyphens `-`, and trailing `=` padding.
pub fn decodeBase32Secret(encoded: []const u8, out_buf: []u8): CredentialVaultError!usize {
    let bit_buf: u32 = 0;
    let bit_count: u5 = 0;
    let out_len: usize = 0;
    let saw_pad = false;
    let valid_chars: usize = 0;

    let i: usize = 0;
    while (i < encoded.len) : (i += 1) {
        const c = encoded[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '-') continue;
        if (c == '=') {
            saw_pad = true;
            continue;
        }
        if (saw_pad) return CredentialVaultError.InvalidTotpSeed;

        const val: u32 = if (c >= 'A' && c <= 'Z')
            (c - 'A') as u32
        else if (c >= 'a' && c <= 'z')
            (c - 'a') as u32
        else if (c >= '2' && c <= '7')
            ((c - '2') + 26) as u32
        else
            return CredentialVaultError.InvalidTotpSeed;

        valid_chars += 1;
        bit_buf = (bit_buf << 5) | val;
        bit_count += 5;

        if (bit_count >= 8) {
            bit_count -= 8;
            if (out_len >= out_buf.len) return CredentialVaultError.InvalidTotpSeed;
            out_buf[out_len] = ((bit_buf >> bit_count) & 0xFF) as u8;
            out_len += 1;
        }
    }

    if (valid_chars == 0 || out_len == 0) return CredentialVaultError.InvalidTotpSeed;
    return out_len;
}

/// Generates an RFC 6238 TOTP code using HMAC-SHA1.
/// Standard defaults: `period_sec = 30`, `digits = 6` (supports 6, 7, or 8 digits).
pub fn generateTotp(
    base32_secret: []const u8,
    unix_timestamp_sec: u64,
    period_sec: u64,
    digits: u8,
): CredentialVaultError!TotpCode {
    if (period_sec == 0 || (digits != 6 && digits != 7 && digits != 8)) {
        return CredentialVaultError.InvalidTotpParams;
    }

    let key_buf: [128]u8 = [0; 128];
    const key_len = decodeBase32Secret(base32_secret, key_buf[0..])?;

    const counter = unix_timestamp_sec / period_sec;
    let counter_be: [8]u8 = [0; 8];
    std.mem.writeInt(u64, counter_be[0..8], counter, .big);

    let digest: [20]u8 = [0; 20];
    std.crypto.auth.hmac.HmacSha1.create(&digest, counter_be[0..], key_buf[0..key_len]);

    // Zeroize decoded key bytes on stack
    let ki: usize = 0;
    while (ki < key_len) : (ki += 1) {
        key_buf[ki] = 0;
    }

    const offset = (digest[19] & 0x0F) as usize;
    const bin_code: u32 =
        (((digest[offset] & 0x7F) as u32) << 24) |
        ((digest[offset + 1] as u32) << 16) |
        ((digest[offset + 2] as u32) << 8) |
        (digest[offset + 3] as u32);

    const modulo: u32 = switch (digits) {
        6 => 1_000_000,
        7 => 10_000_000,
        8 => 100_000_000,
        else => 1_000_000,
    };
    let code_val = bin_code % modulo;

    let result = TotpCode {
        buf: [0; 8],
        len: digits,
        period_sec: period_sec,
        valid_until_sec: (counter + 1) * period_sec,
    };
    let pos: usize = digits as usize;
    while (pos > 0) {
        pos -= 1;
        result.buf[pos] = ('0' as u8) + ((code_val % 10) as u8);
        code_val /= 10;
    }
    return result;
}

/// Convenience wrapper for standard 6-digit / 30-second RFC 6238 TOTP.
pub fn generateTotp6(base32_secret: []const u8, unix_timestamp_sec: u64): CredentialVaultError!TotpCode {
    return generateTotp(base32_secret, unix_timestamp_sec, DEFAULT_TOTP_PERIOD_SEC, DEFAULT_TOTP_DIGITS);
}

// ============================================================================
// 3. Output Redaction Registry (Strict-RAII, Longest-First Replacement)
// ============================================================================

struct RedactionEntry {
    pub handle: OwnedBytes,
    pub secret: OwnedBytes,

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        zeroizeOwned(*_.secret);
        _.secret.deinit();
        _.handle.deinit();
    }
}

/// Registry that scrubs any registered secret value or minted TOTP code from
/// browser logs / tool outputs, replacing occurrences with `[REDACTED:vault:<id>]`.
pub struct OutputRedactionRegistry {
    pub alloc: std.mem.Allocator,
    entries: ManagedVec<RedactionEntry>,

    pub static fn init(alloc: std.mem.Allocator): OutputRedactionRegistry {
        return OutputRedactionRegistry {
            alloc: alloc,
            entries: ManagedVec<RedactionEntry>.init(alloc),
        };
    }

    pub fn count(): usize {
        return _.entries.length();
    }

    /// Registers a secret plaintext associated with `handle` (e.g. `"vault:github"`).
    /// Values shorter than `MIN_REDACT_SECRET_LEN` are ignored to avoid false corruption.
    pub fn registerSecret(*_, handle: []const u8, secret: []const u8): CredentialVaultError!void {
        if (secret.len < MIN_REDACT_SECRET_LEN || handle.len == 0) return;

        // Deduplicate identical (handle, secret) pairs
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].secret.asSlice(), secret) &&
                std.mem.eql(u8, _.entries.items[i].handle.asSlice(), handle))
            {
                return;
            }
        }

        let h_owned = OwnedBytes.fromSlice(_.alloc, handle) catch return CredentialVaultError.OutOfMemory;
        let s_owned = OwnedBytes.fromSlice(_.alloc, secret) catch {
            h_owned.deinit();
            return CredentialVaultError.OutOfMemory;
        };
        const entry = RedactionEntry {
            handle: move h_owned,
            secret: move s_owned,
        };
        _.entries.push(move entry) catch return CredentialVaultError.OutOfMemory;
    }

    /// Returns `true` if `text` contains any registered secret value.
    pub fn containsSecret(text: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const sec = _.entries.items[i].secret.asSlice();
            if (sec.len >= MIN_REDACT_SECRET_LEN && indexOfExact(text, sec) != null) {
                return true;
            }
        }
        return false;
    }

    /// Produces a redacted copy of `input`, replacing every registered secret occurrence
    /// with `[REDACTED:<handle>]` using longest-match-first scanning at each position.
    pub fn redact(alloc: std.mem.Allocator, input: []const u8): CredentialVaultError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        if (input.len == 0 || _.entries.items.len == 0) {
            out.appendSlice(input) catch return CredentialVaultError.OutOfMemory;
            return out;
        }

        let pos: usize = 0;
        while (pos < input.len) {
            let best_idx: usize? = null;
            let best_len: usize = 0;

            let ei: usize = 0;
            while (ei < _.entries.items.len) : (ei += 1) {
                const sec = _.entries.items[ei].secret.asSlice();
                if (sec.len > best_len && pos + sec.len <= input.len) {
                    if (std.mem.eql(u8, input[pos .. pos + sec.len], sec)) {
                        best_idx = ei;
                        best_len = sec.len;
                    }
                }
            }

            if (matched := best_idx) {
                out.appendSlice("[REDACTED:") catch return CredentialVaultError.OutOfMemory;
                out.appendSlice(_.entries.items[matched].handle.asSlice()) catch return CredentialVaultError.OutOfMemory;
                out.appendByte(']') catch return CredentialVaultError.OutOfMemory;
                pos += best_len;
            } else {
                out.appendByte(input[pos]) catch return CredentialVaultError.OutOfMemory;
                pos += 1;
            }
        }
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit();
    }
}

// ============================================================================
// 4. Model-Blind Credential Vault (`vault:<id>`)
// ============================================================================

pub enum VaultItemKind: u8 {
    Login = 0,
    Payment = 1,
    Address = 2,
    ApiToken = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Login => "login",
            .Payment => "payment",
            .Address => "address",
            .ApiToken => "api_token",
        };
    }
}

/// Model-facing metadata view of a stored credential. Never contains secret material.
pub struct VaultHandleMeta {
    pub handle: OwnedBytes,
    pub kind: VaultItemKind = .Login,
    pub label: OwnedBytes,
    pub origin: OwnedBytes,
    pub identifier: OwnedBytes,
    pub has_totp: bool = false,

    pub fn handleSlice(): []const u8 {
        return _.handle.asSlice();
    }

    pub fn labelSlice(): []const u8 {
        return _.label.asSlice();
    }

    pub fn originSlice(): []const u8 {
        return _.origin.asSlice();
    }

    pub fn identifierSlice(): []const u8 {
        return _.identifier.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.handle.deinit();
        _.label.deinit();
        _.origin.deinit();
        _.identifier.deinit();
    }
}

/// Internal fill payload handed exclusively to the browser executor after exact-origin verification.
pub struct VaultFillPayload {
    pub handle: OwnedBytes,
    pub kind: VaultItemKind = .Login,
    pub origin: OwnedBytes,
    pub identifier: OwnedBytes,
    pub secret: OwnedBytes,

    pub fn handleSlice(): []const u8 {
        return _.handle.asSlice();
    }

    pub fn originSlice(): []const u8 {
        return _.origin.asSlice();
    }

    pub fn identifierSlice(): []const u8 {
        return _.identifier.asSlice();
    }

    pub fn secretSlice(): []const u8 {
        return _.secret.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        zeroizeOwned(*_.secret);
        _.secret.deinit();
        _.identifier.deinit();
        _.origin.deinit();
        _.handle.deinit();
    }
}

struct VaultRecord {
    pub handle: OwnedBytes,
    pub kind: VaultItemKind = .Login,
    pub label: OwnedBytes,
    pub primary_origin: OwnedBytes,
    pub extra_origins: ManagedVec<OwnedBytes>,
    pub identifier: OwnedBytes,
    pub secret: OwnedBytes,
    pub totp_seed: OwnedBytes,
    pub has_totp: bool = false,
    pub totp_period_sec: u64 = DEFAULT_TOTP_PERIOD_SEC,
    pub totp_digits: u8 = DEFAULT_TOTP_DIGITS,

    pub fn matchesOrigin(normalized_page_origin: []const u8): bool {
        if (std.mem.eql(u8, _.primary_origin.asSlice(), normalized_page_origin)) {
            return true;
        }
        let i: usize = 0;
        while (i < _.extra_origins.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.extra_origins.items[i].asSlice(), normalized_page_origin)) {
                return true;
            }
        }
        return false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        zeroizeOwned(*_.secret);
        zeroizeOwned(*_.totp_seed);
        _.secret.deinit();
        _.totp_seed.deinit();
        _.identifier.deinit();
        let i: usize = 0;
        while (i < _.extra_origins.items.len) : (i += 1) {
            _.extra_origins.items[i].deinit();
        }
        _.extra_origins.deinit();
        _.primary_origin.deinit();
        _.label.deinit();
        _.handle.deinit();
    }
}

/// Model-blind credential vault with opaque `vault:<id>` handles, exact origin binding,
/// RFC 6238 TOTP generation, and integrated output redaction.
pub struct CredentialVault {
    pub alloc: std.mem.Allocator,
    records: ManagedVec<VaultRecord>,
    pub redactor: OutputRedactionRegistry,

    pub static fn init(alloc: std.mem.Allocator): CredentialVault {
        return CredentialVault {
            alloc: alloc,
            records: ManagedVec<VaultRecord>.init(alloc),
            redactor: OutputRedactionRegistry.init(alloc),
        };
    }

    pub fn itemCount(): usize {
        return _.records.length();
    }

    /// Formats and validates an opaque handle `"vault:<id>"` from a raw id or existing handle.
    pub static fn formatHandle(alloc: std.mem.Allocator, raw_id: []const u8): CredentialVaultError!OwnedBytes {
        let id = trimAscii(raw_id);
        if (hasPrefix(id, VAULT_HANDLE_PREFIX)) {
            id = id[VAULT_HANDLE_PREFIX.len..];
        }
        if (id.len == 0 || id.len > 64) return CredentialVaultError.InvalidHandle;
        let i: usize = 0;
        while (i < id.len) : (i += 1) {
            const c = id[i];
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
            if (!ok) return CredentialVaultError.InvalidHandle;
        }
        let out = OwnedBytes.init(alloc);
        out.appendSlice(VAULT_HANDLE_PREFIX) catch return CredentialVaultError.OutOfMemory;
        out.appendSlice(id) catch return CredentialVaultError.OutOfMemory;
        return out;
    }

    /// Stores a credential bound to `origin_url`, registers its secret with the redactor,
    /// and returns the opaque `vault:<id>` handle.
    pub fn addCredential(
        *_,
        raw_id: []const u8,
        kind: VaultItemKind,
        label: []const u8,
        origin_url: []const u8,
        identifier: []const u8,
        secret: []const u8,
        totp_base32_opt: ([]const u8)?,
    ): CredentialVaultError!OwnedBytes {
        if (secret.len == 0) return CredentialVaultError.InvalidSecret;

        let handle = CredentialVault.formatHandle(_.alloc, raw_id)?;
        if (_.findIndex(handle.asSlice()) != null) {
            return CredentialVaultError.DuplicateHandle;
        }

        let norm_origin = normalizeOrigin(_.alloc, origin_url)?;

        let has_totp = false;
        let totp_owned = OwnedBytes.init(_.alloc);
        if (seed := totp_base32_opt) {
            const trimmed_seed = trimAscii(seed);
            if (trimmed_seed.len > 0) {
                let verify_buf: [128]u8 = [0; 128];
                * = decodeBase32Secret(trimmed_seed, verify_buf[0..])?;
                let vi: usize = 0;
                while (vi < verify_buf.len) : (vi += 1) {
                    verify_buf[vi] = 0;
                }
                totp_owned.appendSlice(trimmed_seed) catch return CredentialVaultError.OutOfMemory;
                has_totp = true;
            }
        }

        let label_owned = OwnedBytes.fromSlice(_.alloc, label) catch return CredentialVaultError.OutOfMemory;
        let ident_owned = OwnedBytes.fromSlice(_.alloc, identifier) catch {
            label_owned.deinit();
            return CredentialVaultError.OutOfMemory;
        };
        let secret_owned = OwnedBytes.fromSlice(_.alloc, secret) catch {
            ident_owned.deinit();
            label_owned.deinit();
            return CredentialVaultError.OutOfMemory;
        };

        let ret_handle = OwnedBytes.fromSlice(_.alloc, handle.asSlice()) catch {
            zeroizeOwned(*secret_owned);
            secret_owned.deinit();
            ident_owned.deinit();
            label_owned.deinit();
            return CredentialVaultError.OutOfMemory;
        };

        _.redactor.registerSecret(handle.asSlice(), secret)?;

        const rec = VaultRecord {
            handle: move handle,
            kind: kind,
            label: move label_owned,
            primary_origin: move norm_origin,
            extra_origins: ManagedVec<OwnedBytes>.init(_.alloc),
            identifier: move ident_owned,
            secret: move secret_owned,
            totp_seed: move totp_owned,
            has_totp: has_totp,
            totp_period_sec: DEFAULT_TOTP_PERIOD_SEC,
            totp_digits: DEFAULT_TOTP_DIGITS,
        };
        _.records.push(move rec) catch return CredentialVaultError.OutOfMemory;
        return ret_handle;
    }

    /// Convenience helper for adding a login credential.
    pub fn addLogin(
        *_,
        raw_id: []const u8,
        label: []const u8,
        origin_url: []const u8,
        identifier: []const u8,
        password: []const u8,
        totp_base32_opt: ([]const u8)?,
    ): CredentialVaultError!OwnedBytes {
        return _.addCredential(
            raw_id,
            VaultItemKind.Login,
            label,
            origin_url,
            identifier,
            password,
            totp_base32_opt,
        );
    }

    /// Binds an additional explicit exact origin to an existing handle (no wildcards/subdomains).
    pub fn addAllowedOrigin(*_, handle: []const u8, origin_url: []const u8): CredentialVaultError!void {
        const idx = _.findIndex(handle) orelse return CredentialVaultError.HandleNotFound;
        let norm = normalizeOrigin(_.alloc, origin_url)?;
        if (_.records.items[idx].matchesOrigin(norm.asSlice())) {
            return;
        }
        _.records.items[idx].extra_origins.push(move norm) catch return CredentialVaultError.OutOfMemory;
    }

    /// Returns model-safe metadata for a single handle (never includes passwords or TOTP seeds).
    pub fn getMeta(alloc: std.mem.Allocator, handle: []const u8): CredentialVaultError!VaultHandleMeta {
        const idx = _.findIndex(handle) orelse return CredentialVaultError.HandleNotFound;
        return cloneMeta(alloc, _.records.items[idx]);
    }

    /// Lists model-safe metadata for all stored items (caller owns returned `ManagedVec` and elements).
    pub fn listMeta(alloc: std.mem.Allocator): CredentialVaultError!ManagedVec<VaultHandleMeta> {
        let out = ManagedVec<VaultHandleMeta>.init(alloc);
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            let meta = cloneMeta(alloc, _.records.items[i]) catch {
                let k: usize = 0;
                while (k < out.items.len) : (k += 1) {
                    out.items[k].deinit();
                }
                out.deinit();
                return CredentialVaultError.OutOfMemory;
            };
            out.push(move meta) catch {
                let k: usize = 0;
                while (k < out.items.len) : (k += 1) {
                    out.items[k].deinit();
                }
                out.deinit();
                return CredentialVaultError.OutOfMemory;
            };
        }
        return out;
    }

    /// Checks whether `page_url` strictly matches an origin bound to `handle`.
    pub fn verifyOrigin(handle: []const u8, page_url: []const u8): CredentialVaultError!bool {
        const idx = _.findIndex(handle) orelse return CredentialVaultError.HandleNotFound;
        let norm_page = normalizeOrigin(_.alloc, page_url)?;
        return _.records.items[idx].matchesOrigin(norm_page.asSlice());
    }

    /// Resolves a credential for server-side browser autofill ONLY when `page_url`
    /// exactly matches a bound origin for `handle`.
    pub fn resolveForFill(
        *_,
        alloc: std.mem.Allocator,
        handle: []const u8,
        page_url: []const u8,
    ): CredentialVaultError!VaultFillPayload {
        const idx = _.findIndex(handle) orelse return CredentialVaultError.HandleNotFound;
        let norm_page = normalizeOrigin(_.alloc, page_url)?;
        if (!_.records.items[idx].matchesOrigin(norm_page.asSlice())) {
            return CredentialVaultError.OriginMismatch;
        }

        // Ensure secret is registered in the redactor before any browser write
        _.redactor.registerSecret(
            _.records.items[idx].handle.asSlice(),
            _.records.items[idx].secret.asSlice(),
        )?;

        let h_out = OwnedBytes.fromSlice(alloc, _.records.items[idx].handle.asSlice()) catch
            return CredentialVaultError.OutOfMemory;
        let o_out = OwnedBytes.fromSlice(alloc, norm_page.asSlice()) catch {
            h_out.deinit();
            return CredentialVaultError.OutOfMemory;
        };
        let id_out = OwnedBytes.fromSlice(alloc, _.records.items[idx].identifier.asSlice()) catch {
            o_out.deinit();
            h_out.deinit();
            return CredentialVaultError.OutOfMemory;
        };
        let sec_out = OwnedBytes.fromSlice(alloc, _.records.items[idx].secret.asSlice()) catch {
            id_out.deinit();
            o_out.deinit();
            h_out.deinit();
            return CredentialVaultError.OutOfMemory;
        };

        return VaultFillPayload {
            handle: move h_out,
            kind: _.records.items[idx].kind,
            origin: move o_out,
            identifier: move id_out,
            secret: move sec_out,
        };
    }

    /// Mints an RFC 6238 TOTP code for `handle` ONLY after verifying exact origin binding
    /// against `page_url`, and registers the generated code with the output redactor.
    pub fn mintTotpForPage(
        *_,
        handle: []const u8,
        page_url: []const u8,
        unix_timestamp_sec: u64,
    ): CredentialVaultError!TotpCode {
        const idx = _.findIndex(handle) orelse return CredentialVaultError.HandleNotFound;
        let norm_page = normalizeOrigin(_.alloc, page_url)?;
        if (!_.records.items[idx].matchesOrigin(norm_page.asSlice())) {
            return CredentialVaultError.OriginMismatch;
        }
        if (!_.records.items[idx].has_totp) {
            return CredentialVaultError.TotpNotConfigured;
        }

        const code = generateTotp(
            _.records.items[idx].totp_seed.asSlice(),
            unix_timestamp_sec,
            _.records.items[idx].totp_period_sec,
            _.records.items[idx].totp_digits,
        )?;
        _.redactor.registerSecret(_.records.items[idx].handle.asSlice(), code.asSlice())?;
        return code;
    }

    /// Scrubs all registered vault secrets and minted TOTP codes from `text`,
    /// replacing them with `[REDACTED:vault:<id>]`.
    pub fn redactOutput(alloc: std.mem.Allocator, text: []const u8): CredentialVaultError!OwnedBytes {
        return _.redactor.redact(alloc, text);
    }

    fn findIndex(handle: []const u8): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.records.items[i].handle.asSlice(), handle)) {
                return i;
            }
        }
        return null;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            _.records.items[i].deinit();
        }
        _.records.deinit();
        _.redactor.deinit();
    }
}

/// Helper to release a `ManagedVec<VaultHandleMeta>` returned by `CredentialVault.listMeta`.
pub fn freeMetaList(list: *ManagedVec<VaultHandleMeta>) {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        list.items[i].deinit();
    }
    list.deinit();
}

// ============================================================================
// 5. Internal Helpers
// ============================================================================

fn cloneMeta(alloc: std.mem.Allocator, rec: VaultRecord): CredentialVaultError!VaultHandleMeta {
    let h = OwnedBytes.fromSlice(alloc, rec.handle.asSlice()) catch return CredentialVaultError.OutOfMemory;
    let lbl = OwnedBytes.fromSlice(alloc, rec.label.asSlice()) catch {
        h.deinit();
        return CredentialVaultError.OutOfMemory;
    };
    let orig = OwnedBytes.fromSlice(alloc, rec.primary_origin.asSlice()) catch {
        lbl.deinit();
        h.deinit();
        return CredentialVaultError.OutOfMemory;
    };
    let ident = OwnedBytes.fromSlice(alloc, rec.identifier.asSlice()) catch {
        orig.deinit();
        lbl.deinit();
        h.deinit();
        return CredentialVaultError.OutOfMemory;
    };
    return VaultHandleMeta {
        handle: move h,
        kind: rec.kind,
        label: move lbl,
        origin: move orig,
        identifier: move ident,
        has_totp: rec.has_totp,
    };
}

fn zeroizeOwned(buf: *OwnedBytes) {
    let slice = buf.asMutSlice();
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        slice[i] = 0;
    }
}

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn hasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn findByte(s: []const u8, target: u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == target) return i;
    }
    return null;
}

fn indexOfExact(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

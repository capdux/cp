// gix-sec/src/identity.cp — Entity identification, Credentials, and cross-platform path ownership checks.

import { exists } from "cap:fs";

const std = @import("std");
const builtin = @import("builtin");

/// Authentication credential kind.
pub enum CredentialKind: u8 {
    UsernamePassword = 0,
    Encoded = 1,
}

/// Credentials with a complete pair of authentication fields.
/// Username/password authentication and pre-encoded credentials are mutually exclusive.
pub struct Credentials {
    kind: CredentialKind = CredentialKind.UsernamePassword,
    /// Username (for `UsernamePassword`) or HTTP authentication scheme such as `Bearer` (for `Encoded`).
    primary: []const u8 = "",
    /// Password (for `UsernamePassword`) or secret pre-encoded credential (for `Encoded`).
    secret: []const u8 = "",
    /// Optional OAuth refresh token accompanying the credential.
    oauth_refresh_token: ([]const u8)? = null,

    /// Construct username/password credentials.
    pub static fn usernamePassword(
        user_name: []const u8,
        pass_word: []const u8,
        refresh_token: ([]const u8)?,
    ): Credentials {
        return Credentials {
            kind: CredentialKind.UsernamePassword,
            primary: user_name,
            secret: pass_word,
            oauth_refresh_token: refresh_token,
        };
    }

    /// Construct pre-encoded credentials (e.g. HTTP `Bearer` token).
    pub static fn encoded(
        auth_type: []const u8,
        cred: []const u8,
        refresh_token: ([]const u8)?,
    ): Credentials {
        return Credentials {
            kind: CredentialKind.Encoded,
            primary: auth_type,
            secret: cred,
            oauth_refresh_token: refresh_token,
        };
    }

    pub fn isUsernamePassword(): bool { return _.kind == CredentialKind.UsernamePassword; }
    pub fn isEncoded(): bool { return _.kind == CredentialKind.Encoded; }

    pub fn username(): ([]const u8)? {
        return if (_.kind == CredentialKind.UsernamePassword) _.primary else null;
    }

    pub fn password(): ([]const u8)? {
        return if (_.kind == CredentialKind.UsernamePassword) _.secret else null;
    }

    pub fn authtype(): ([]const u8)? {
        return if (_.kind == CredentialKind.Encoded) _.primary else null;
    }

    pub fn credential(): ([]const u8)? {
        return if (_.kind == CredentialKind.Encoded) _.secret else null;
    }

    pub fn eql(other: Credentials): bool {
        if (_.kind != other.kind) return false;
        if (!std.mem.eql(u8, _.primary, other.primary)) return false;
        if (!std.mem.eql(u8, _.secret, other.secret)) return false;
        if (_.oauth_refresh_token == null && other.oauth_refresh_token == null) return true;
        if (_.oauth_refresh_token == null || other.oauth_refresh_token == null) return false;
        return std.mem.eql(u8, _.oauth_refresh_token.?, other.oauth_refresh_token.?);
    }
}

/// Error kinds returned when checking path ownership.
pub enum OwnershipError: u8 {
    None = 0,
    NotFound = 1,
    PermissionDenied = 2,
    PathTooLong = 3,
    SystemError = 4,
}

/// Result of `isPathOwnedByCurrentUser`.
pub struct OwnershipResult {
    ok: bool = false,
    owned: bool = false,
    err_kind: OwnershipError = OwnershipError.None,

    pub static fn success(owned: bool): OwnershipResult {
        return OwnershipResult { ok: true, owned: owned, err_kind: OwnershipError.None };
    }

    pub static fn err(kind: OwnershipError): OwnershipResult {
        return OwnershipResult { ok: false, owned: false, err_kind: kind };
    }
}

/// Parse `SUDO_UID` environment variable if present and valid `u32`.
pub fn sudoUidFromEnv(): u32? {
    if (builtin.os.tag == .windows || builtin.os.tag == .wasi) return null;
    const raw = std.c.getenv("SUDO_UID") orelse return null;
    const slice = std.mem.span(raw);
    return std.fmt.parseInt(u32, slice, 10) catch null;
}

/// Return the effective user ID of the current process on POSIX targets.
pub fn currentProcessUid(): u32 {
    if (builtin.os.tag == .windows || builtin.os.tag == .wasi) return 0;
    return std.posix.system.geteuid();
}

/// Read the owner UID of `path` using `lstat` (without following symlinks).
pub fn ownerUidFromPath(path: []const u8): OwnershipUidResult {
    if (path.len == 0 || path.len >= 4095) {
        return OwnershipUidResult { ok: false, uid: 0, err_kind: OwnershipError.PathTooLong };
    }
    let zbuf: [4096]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const zptr: [*:0]const u8 = zbuf[0..path.len :0].ptr;

    let st: std.posix.Stat = undefined;
    const rc = std.posix.system.lstat(zptr, &st);
    if (rc != 0) {
        if (!exists(path)) {
            return OwnershipUidResult { ok: false, uid: 0, err_kind: OwnershipError.NotFound };
        }
        return OwnershipUidResult { ok: false, uid: 0, err_kind: OwnershipError.SystemError };
    }
    return OwnershipUidResult { ok: true, uid: st.uid, err_kind: OwnershipError.None };
}

/// Result of querying a path's owner UID.
pub struct OwnershipUidResult {
    ok: bool = false,
    uid: u32 = 0,
    err_kind: OwnershipError = OwnershipError.None,
}

/// Returns `true` if `path` is owned by the user executing the current process.
/// On WASI, always returns `true`. On POSIX, compares `lstat(path).uid` against `geteuid()`
/// and falls back to `SUDO_UID` if set.
pub fn isPathOwnedByCurrentUser(path: []const u8): OwnershipResult {
    if (builtin.os.tag == .wasi) {
        return OwnershipResult.success(true);
    }
    if (builtin.os.tag == .windows) {
        if (!exists(path)) {
            return OwnershipResult.err(OwnershipError.NotFound);
        }
        return OwnershipResult.success(true);
    }

    const uid_res = ownerUidFromPath(path);
    if (!uid_res.ok) {
        return OwnershipResult.err(uid_res.err_kind);
    }

    const owner_of_path = uid_res.uid;
    const owner_of_process = currentProcessUid();
    if (owner_of_path == owner_of_process) {
        return OwnershipResult.success(true);
    }
    if (sudo_uid := sudoUidFromEnv()) {
        return OwnershipResult.success(owner_of_path == sudo_uid);
    }
    return OwnershipResult.success(false);
}

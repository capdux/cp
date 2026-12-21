// Error types and rich diagnostic formatting for yup-oauth2 (RFC 6749 §5.2 & RFC 8628 §3.5)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";

/// Unified CP error set for yup-oauth2 operations.
pub err OAuthErr {
    HttpError,
    HttpClientError,
    AuthError,
    JsonError,
    UserError,
    LowLevelError,
    MissingAccessToken,
    StorageError,
    CredentialSourceError,
    SigningError,
    InvalidConfig,
    OutOfMemory,
}

/// The error code returned by the authorization server (RFC 6749 §5.2, RFC 8628 §3.5).
pub enum AuthErrorCode: u8 {
    InvalidRequest,
    InvalidClient,
    InvalidGrant,
    UnauthorizedClient,
    UnsupportedGrantType,
    InvalidScope,
    AccessDenied,
    ExpiredToken,
    AuthorizationPending,
    SlowDown,
    Other,

    static fn fromString(s: []const u8): AuthErrorCode {
        if (strEq(s, "invalid_request")) return .InvalidRequest;
        if (strEq(s, "invalid_client")) return .InvalidClient;
        if (strEq(s, "invalid_grant")) return .InvalidGrant;
        if (strEq(s, "unauthorized_client")) return .UnauthorizedClient;
        if (strEq(s, "unsupported_grant_type")) return .UnsupportedGrantType;
        if (strEq(s, "invalid_scope")) return .InvalidScope;
        if (strEq(s, "access_denied")) return .AccessDenied;
        if (strEq(s, "expired_token")) return .ExpiredToken;
        if (strEq(s, "authorization_pending")) return .AuthorizationPending;
        if (strEq(s, "slow_down")) return .SlowDown;
        return .Other;
    }

    fn asStr(): []const u8 {
        return switch (_) {
            .InvalidRequest => "invalid_request",
            .InvalidClient => "invalid_client",
            .InvalidGrant => "invalid_grant",
            .UnauthorizedClient => "unauthorized_client",
            .UnsupportedGrantType => "unsupported_grant_type",
            .InvalidScope => "invalid_scope",
            .AccessDenied => "access_denied",
            .ExpiredToken => "expired_token",
            .AuthorizationPending => "authorization_pending",
            .SlowDown => "slow_down",
            .Other => "other",
        };
    }

    fn isDevicePollRetryable(): bool {
        return _ == .AuthorizationPending || _ == .SlowDown;
    }

    fn isTerminalDeviceError(): bool {
        return _ == .ExpiredToken || _ == .AccessDenied;
    }
}

/// Error returned by the authorization server (RFC 6749 §5.2 & RFC 8628 §3.5).
pub struct AuthError {
    const Self = @This();
    error_code: AuthErrorCode = .Other,
    raw_code: []u8 = [],
    error_description: ([]u8)? = null,
    error_uri: ([]u8)? = null,

    static fn init(alloc: std.mem.Allocator, code_str: []const u8, description: ([]const u8)?, uri: ([]const u8)?): Self! {
        const raw_copy = unsafe { alloc.dupe(u8, code_str) }?;
        errdefer { unsafe { alloc.free(raw_copy); } }
        let desc_copy: ([]u8)? = null;
        if (d := description) desc_copy = unsafe { alloc.dupe(u8, d) }?;
        errdefer if (d := desc_copy) unsafe { alloc.free(d); }
        let uri_copy: ([]u8)? = null;
        if (u := uri) uri_copy = unsafe { alloc.dupe(u8, u) }?;
        return AuthError{
            error_code: AuthErrorCode.fromString(code_str),
            raw_code: raw_copy,
            error_description: desc_copy,
            error_uri: uri_copy,
        };
    }

    static fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): (AuthError?)! {
        const obj = switch (val) { .object o => o, else => return null };
        const err_field = obj.get("error") ?? return null;
        const err_str = switch (err_field) { .string s => s, else => return null };
        if (err_str.len == 0) return null;
        let desc: ([]const u8)? = null;
        if (d := obj.get("error_description")) {
            desc = switch (d) { .string s => s, else => null };
        }
        let uri: ([]const u8)? = null;
        if (u := obj.get("error_uri")) {
            uri = switch (u) { .string s => s, else => null };
        }
        return AuthError.init(alloc, err_str, desc, uri)?;
    }

    static fn fromJson(alloc: std.mem.Allocator, json_bytes: []const u8): (AuthError?)! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = std.json.parseFromSliceLeaky(std.json.Value, arena.allocator(), json_bytes, .{}) catch return null;
        return AuthError.fromJsonValue(alloc, root)?;
    }

    fn codeStr(): []const u8 {
        return if (_.raw_code.len > 0) _.raw_code else _.error_code.asStr();
    }

    fn clone(alloc: std.mem.Allocator): Self! {
        let d: ([]const u8)? = null;
        if (x := _.error_description) d = x;
        let u: ([]const u8)? = null;
        if (x := _.error_uri) u = x;
        return AuthError.init(alloc, _.codeStr(), d, u);
    }

    fn eql(other: AuthError): bool {
        if (_.error_code != other.error_code || !strEq(_.codeStr(), other.codeStr())) return false;
        const d_eq = if (a := _.error_description) (if (b := other.error_description) strEq(a, b) else false) else (other.error_description == null);
        const u_eq = if (a := _.error_uri) (if (b := other.error_uri) strEq(a, b) else false) else (other.error_uri == null);
        return d_eq && u_eq;
    }

    /// Formats matching upstream Display: `<code>[: <description>][; See <uri> for more info]`.
    fn format(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        buf.appendSlice(_.codeStr())?;
        if (desc := _.error_description) {
            buf.appendSlice(": ")?;
            buf.appendSlice(desc)?;
        }
        if (uri := _.error_uri) {
            buf.appendSlice("; See ")?;
            buf.appendSlice(uri)?;
            buf.appendSlice(" for more info")?;
        }
        return buf.toOwnedSlice();
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw_code.len > 0) unsafe { alloc.free(_.raw_code); }
        if (d := _.error_description) unsafe { alloc.free(d); }
        if (u := _.error_uri) unsafe { alloc.free(u); }
        _.raw_code = [];
        _.error_description = null;
        _.error_uri = null;
    }
}

/// Errors that can happen when sending an HTTP request.
pub enum SendErrorKind: u8 { Timeout, ConnectionFailed, InvalidUri, InvalidResponse, Transport }

pub struct SendError {
    const Self = @This();
    kind: SendErrorKind = .Transport,
    detail: []u8 = [],

    static fn timeout(): SendError { return SendError{ kind: .Timeout, detail: [] }; }
    static fn init(alloc: std.mem.Allocator, kind: SendErrorKind, msg: []const u8): Self! {
        return SendError{ kind: kind, detail: unsafe { alloc.dupe(u8, msg) }? };
    }

    fn format(alloc: std.mem.Allocator): ([]u8)! {
        if (_.kind == .Timeout) return unsafe { alloc.dupe(u8, "Request timed out") };
        const prefix: []const u8 = switch (_.kind) {
            .Timeout => "Request timed out",
            .ConnectionFailed => "Connection failed: ",
            .InvalidUri => "Invalid URI: ",
            .InvalidResponse => "Invalid HTTP response: ",
            .Transport => "HTTP transport error: ",
        };
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, _.detail });
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) unsafe { alloc.free(_.detail); }
        _.detail = [];
    }
}

/// Errors that occur while caching tokens in storage.
pub enum TokenStorageErrorKind: u8 { Io, InvalidData, Serialization, Other }

pub struct TokenStorageError {
    const Self = @This();
    kind: TokenStorageErrorKind = .Other,
    message: []u8 = [],

    static fn init(alloc: std.mem.Allocator, kind: TokenStorageErrorKind, msg: []const u8): Self! {
        return TokenStorageError{ kind: kind, message: unsafe { alloc.dupe(u8, msg) }? };
    }

    fn format(alloc: std.mem.Allocator): ([]u8)! {
        const prefix: []const u8 = switch (_.kind) {
            .Io => "I/O error: ",
            .InvalidData => "Invalid token storage data: ",
            .Serialization => "Token serialization error: ",
            .Other => "",
        };
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, _.message });
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = [];
    }
}

/// Errors that can happen when parsing an external account CredentialSource.
pub enum CredentialSourceErrorKind: u8 { TextInvalid, JsonInvalid, MissingJsonField, InvalidJsonField, FileReadFailed, AwsMetadataFailed }

pub struct CredentialSourceError {
    const Self = @This();
    kind: CredentialSourceErrorKind = .TextInvalid,
    detail: []u8 = [],

    static fn init(alloc: std.mem.Allocator, kind: CredentialSourceErrorKind, detail: []const u8): Self! {
        return CredentialSourceError{ kind: kind, detail: unsafe { alloc.dupe(u8, detail) }? };
    }

    fn format(alloc: std.mem.Allocator): ([]u8)! {
        const prefix: []const u8 = switch (_.kind) {
            .TextInvalid => "Failed to parse credential text source: ",
            .JsonInvalid => "JSON credential source is invalid: ",
            .MissingJsonField => "JSON credential source is missing field ",
            .InvalidJsonField => "JSON credential source could not convert field to string: ",
            .FileReadFailed => "Failed to read credential source file: ",
            .AwsMetadataFailed => "Failed to retrieve AWS credential source: ",
        };
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, _.detail });
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) unsafe { alloc.free(_.detail); }
        _.detail = [];
    }
}

/// Top-level error category matching upstream `yup_oauth2::Error`.
pub enum ErrorKind: u8 {
    HttpError, HttpClientError, AuthError, JsonError, UserError,
    LowLevelError, MissingAccessToken, StorageError, CredentialSourceError, SigningError,
}

/// Rich diagnostic error encapsulating all possible failures of `token(...)` and flow operations.
pub struct OAuthError {
    const Self = @This();
    kind: ErrorKind = .LowLevelError,
    message: []u8 = [],
    auth_error: AuthError? = null,
    http_status: u16 = 0,

    static fn init(alloc: std.mem.Allocator, kind: ErrorKind, msg: []const u8): Self! {
        return OAuthError{ kind: kind, message: unsafe { alloc.dupe(u8, msg) }? };
    }

    static fn httpError(alloc: std.mem.Allocator, status: u16, msg: []const u8): Self! {
        return OAuthError{ kind: .HttpError, message: unsafe { alloc.dupe(u8, msg) }?, http_status: status };
    }

    static fn fromAuthError(alloc: std.mem.Allocator, auth_err: AuthError): Self! {
        const formatted = auth_err.format(alloc)?;
        errdefer { unsafe { alloc.free(formatted); } }
        return OAuthError{ kind: .AuthError, message: formatted, auth_error: auth_err.clone(alloc)? };
    }

    static fn jsonError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .JsonError, msg); }
    static fn userError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .UserError, msg); }
    static fn lowLevelError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .LowLevelError, msg); }
    static fn missingAccessToken(): OAuthError { return OAuthError{ kind: .MissingAccessToken, message: [] }; }
    static fn storageError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .StorageError, msg); }
    static fn credentialSourceError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .CredentialSourceError, msg); }
    static fn signingError(alloc: std.mem.Allocator, msg: []const u8): Self! { return OAuthError.init(alloc, .SigningError, msg); }

    fn isAuthErrorCode(code: AuthErrorCode): bool {
        if (_.kind != .AuthError) return false;
        return if (ae := _.auth_error) (ae.error_code == code) else false;
    }

    fn format(alloc: std.mem.Allocator): ([]u8)! {
        const prefix: []const u8 = switch (_.kind) {
            .HttpError, .HttpClientError => "Connection failure: ",
            .AuthError => "Server error: ",
            .JsonError => "JSON Error; this might be a bug with unexpected server responses! ",
            .UserError => "Invalid user input: ",
            .LowLevelError => "Low level error: ",
            .MissingAccessToken => "Expected an access token, but received a response without one",
            .StorageError => "Error while setting token in cache: ",
            .CredentialSourceError => "Credential source is invalid: ",
            .SigningError => "JWT signing error: ",
        };
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, _.message });
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = [];
        if (ae := _.auth_error) {
            let tmp = ae;
            tmp.deinit(alloc);
            _.auth_error = null;
        }
    }
}

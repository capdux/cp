const std = @import("std");
import { eqIgnoreCase, strEq, trim } from "cap:ascii";

pub const WWW_AUTHENTICATE_CHALLENGE: []const u8 = "OAUTH_WWW_AUTHENTICATE_CHALLENGE";
pub const RESPONSE_BODY_ERROR: []const u8 = "OAUTH_RESPONSE_BODY_ERROR";
pub const UNSUPPORTED_OPERATION: []const u8 = "OAUTH_UNSUPPORTED_OPERATION";
pub const AUTHORIZATION_RESPONSE_ERROR: []const u8 = "OAUTH_AUTHORIZATION_RESPONSE_ERROR";
pub const JWT_USERINFO_EXPECTED: []const u8 = "OAUTH_JWT_USERINFO_EXPECTED";
pub const PARSE_ERROR: []const u8 = "OAUTH_PARSE_ERROR";
pub const INVALID_RESPONSE: []const u8 = "OAUTH_INVALID_RESPONSE";
pub const INVALID_REQUEST: []const u8 = "OAUTH_INVALID_REQUEST";
pub const RESPONSE_IS_NOT_JSON: []const u8 = "OAUTH_RESPONSE_IS_NOT_JSON";
pub const RESPONSE_IS_NOT_CONFORM: []const u8 = "OAUTH_RESPONSE_IS_NOT_CONFORM";
pub const HTTP_REQUEST_FORBIDDEN: []const u8 = "OAUTH_HTTP_REQUEST_FORBIDDEN";
pub const REQUEST_PROTOCOL_FORBIDDEN: []const u8 = "OAUTH_REQUEST_PROTOCOL_FORBIDDEN";
pub const JWT_TIMESTAMP_CHECK: []const u8 = "OAUTH_JWT_TIMESTAMP_CHECK_FAILED";
pub const JWT_CLAIM_COMPARISON: []const u8 = "OAUTH_JWT_CLAIM_COMPARISON_FAILED";
pub const JSON_ATTRIBUTE_COMPARISON: []const u8 = "OAUTH_JSON_ATTRIBUTE_COMPARISON_FAILED";
pub const KEY_SELECTION: []const u8 = "OAUTH_KEY_SELECTION_FAILED";
pub const MISSING_SERVER_METADATA: []const u8 = "OAUTH_MISSING_SERVER_METADATA";
pub const INVALID_SERVER_METADATA: []const u8 = "OAUTH_INVALID_SERVER_METADATA";

pub err OAuthError {
    UnsupportedOperation,
    OperationProcessingError,
    ResponseBodyError,
    AuthorizationResponseError,
    WwwAuthenticateChallenge,
    JwtUserInfoExpected,
    ParseError,
    InvalidResponse,
    InvalidRequest,
    ResponseIsNotJson,
    ResponseIsNotConform,
    HttpRequestForbidden,
    RequestProtocolForbidden,
    JwtTimestampCheckFailed,
    JwtClaimComparisonFailed,
    JsonAttributeComparisonFailed,
    KeySelectionFailed,
    MissingServerMetadata,
    InvalidServerMetadata,
    InvalidSignature,
    InvalidState,
    InvalidNonce,
    OutOfMemory,
}

pub struct OAuthErrorDetail {
    pub code: []const u8,
    pub message: []const u8,
    pub status: u16 = 0,
    pub oauth_error: ([]const u8)? = null,
    pub error_description: ([]const u8)? = null,
    pub error_uri: ([]const u8)? = null,
}

pub struct WwwAuthenticateParam {
    pub key: []u8,
    pub value: []u8,
}

pub struct WwwAuthenticateChallenge {
    pub scheme: []u8,
    pub parameters: std.ArrayList(WwwAuthenticateParam) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.scheme); }
        for (p of _.parameters.items) {
            unsafe { allocator.free(p.key); }
            unsafe { allocator.free(p.value); }
        }
        _.parameters.deinit(allocator);
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        for (p of _.parameters.items) {
            if (eqIgnoreCase(p.key, name)) return p.value;
        }
        return null;
    }
}

fn toLowerDup(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
        i += 1;
    }
    return out;
}

fn isTokenChar(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c == '!' || c == '#' || c == '$' || c == '%' || c == '&' || c == '\'' ||
        c == '*' || c == '+' || c == '-' || c == '.' || c == '^' || c == '_' ||
        c == '`' || c == '|' || c == '~';
}

// Parse RFC 9110 WWW-Authenticate header into structured scheme + auth-param challenges.
pub fn parseWwwAuthenticateChallenges(allocator: std.mem.Allocator, header_val: []const u8): ![]WwwAuthenticateChallenge {
    let out: std.ArrayList(WwwAuthenticateChallenge) = .empty;
    errdefer {
        for (*c of out.items) c.deinit(allocator);
        out.deinit(allocator);
    }

    let pos: usize = 0;
    const n = header_val.len;
    while (pos < n) {
        while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t' || header_val[pos] == ',')) {
            pos += 1;
        }
        if (pos >= n) break;

        // Parse scheme token
        const scheme_start = pos;
        while (pos < n && isTokenChar(header_val[pos])) pos += 1;
        if (pos == scheme_start) break;
        const scheme = try toLowerDup(allocator, header_val[scheme_start..pos]);
        let challenge = WwwAuthenticateChallenge{ scheme: scheme };
        errdefer challenge.deinit(allocator);

        while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t')) pos += 1;

        // Parse key=value auth-params until next scheme or end
        while (pos < n) {
            if (header_val[pos] == ',') {
                pos += 1;
                while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t')) pos += 1;
                // Peek if next token is followed by '=' (param) or whitespace/end (new scheme)
                let peek = pos;
                while (peek < n && isTokenChar(header_val[peek])) peek += 1;
                while (peek < n && (header_val[peek] == ' ' || header_val[peek] == '\t')) peek += 1;
                if (peek >= n || header_val[peek] != '=') {
                    break;
                }
            }
            const k_start = pos;
            while (pos < n && isTokenChar(header_val[pos])) pos += 1;
            const k_end = pos;
            while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t')) pos += 1;
            if (pos >= n || header_val[pos] != '=' || k_end == k_start) {
                pos = k_start;
                break;
            }
            pos += 1; // skip '='
            while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t')) pos += 1;

            let val_buf: std.ArrayList(u8) = .empty;
            errdefer val_buf.deinit(allocator);
            if (pos < n && header_val[pos] == '"') {
                pos += 1;
                while (pos < n && header_val[pos] != '"') {
                    if (header_val[pos] == '\\' && pos + 1 < n) {
                        pos += 1;
                    }
                    try val_buf.append(allocator, header_val[pos]);
                    pos += 1;
                }
                if (pos < n && header_val[pos] == '"') pos += 1;
            } else {
                const v_start = pos;
                while (pos < n && header_val[pos] != ',' && header_val[pos] != ' ' && header_val[pos] != '\t') {
                    pos += 1;
                }
                try val_buf.appendSlice(allocator, header_val[v_start..pos]);
            }

            const key_lower = try toLowerDup(allocator, header_val[k_start..k_end]);
            const val_owned = try val_buf.toOwnedSlice(allocator);
            try challenge.parameters.append(allocator, WwwAuthenticateParam{
                key: key_lower,
                value: val_owned,
            });
            while (pos < n && (header_val[pos] == ' ' || header_val[pos] == '\t')) pos += 1;
        }

        try out.append(allocator, challenge);
    }

    return try out.toOwnedSlice(allocator);
}

pub fn isDPoPNonceError(detail: OAuthErrorDetail, challenges: []const WwwAuthenticateChallenge): bool {
    if (strEq(detail.code, RESPONSE_BODY_ERROR)) {
        if (err_str := detail.oauth_error) {
            return strEq(err_str, "use_dpop_nonce");
        }
    }
    if (strEq(detail.code, WWW_AUTHENTICATE_CHALLENGE)) {
        for (ch of challenges) {
            if (eqIgnoreCase(ch.scheme, "dpop")) {
                if (err_str := ch.getParam("error")) {
                    if (strEq(err_str, "use_dpop_nonce")) return true;
                }
            }
        }
    }
    return false;
}

pub fn isValidOAuthErrorString(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

pub fn errorCodeFor(e: OAuthError): []const u8 {
    return switch (e) {
        error.UnsupportedOperation => UNSUPPORTED_OPERATION,
        error.ResponseBodyError => RESPONSE_BODY_ERROR,
        error.AuthorizationResponseError => AUTHORIZATION_RESPONSE_ERROR,
        error.WwwAuthenticateChallenge => WWW_AUTHENTICATE_CHALLENGE,
        error.JwtUserInfoExpected => JWT_USERINFO_EXPECTED,
        error.ParseError => PARSE_ERROR,
        error.InvalidResponse => INVALID_RESPONSE,
        error.InvalidRequest => INVALID_REQUEST,
        error.ResponseIsNotJson => RESPONSE_IS_NOT_JSON,
        error.ResponseIsNotConform => RESPONSE_IS_NOT_CONFORM,
        error.HttpRequestForbidden => HTTP_REQUEST_FORBIDDEN,
        error.RequestProtocolForbidden => REQUEST_PROTOCOL_FORBIDDEN,
        error.JwtTimestampCheckFailed => JWT_TIMESTAMP_CHECK,
        error.JwtClaimComparisonFailed => JWT_CLAIM_COMPARISON,
        error.JsonAttributeComparisonFailed => JSON_ATTRIBUTE_COMPARISON,
        error.KeySelectionFailed => KEY_SELECTION,
        error.MissingServerMetadata => MISSING_SERVER_METADATA,
        error.InvalidServerMetadata => INVALID_SERVER_METADATA,
        else => INVALID_RESPONSE,
    };
}

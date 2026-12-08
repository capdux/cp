// light-my-request options validator (lib/config-validator.js 1:1 port)
const std = @import("std");

pub const VALID_HTTP_METHODS: [35][]const u8 = [
    "ACL", "BIND", "CHECKOUT", "CONNECT", "COPY", "DELETE", "GET", "HEAD",
    "LINK", "LOCK", "M-SEARCH", "MERGE", "MKACTIVITY", "MKCALENDAR", "MKCOL",
    "MOVE", "NOTIFY", "OPTIONS", "PATCH", "POST", "PROPFIND", "PROPPATCH",
    "PURGE", "PUT", "QUERY", "REBIND", "REPORT", "SEARCH", "SOURCE",
    "SUBSCRIBE", "TRACE", "UNBIND", "UNLINK", "UNLOCK", "UNSUBSCRIBE",
];

pub struct ValidationError {
    pub field: []const u8,
    pub message: []const u8,
}

pub struct ValidationResult {
    pub valid: bool,
    pub error_field: []const u8 = "",
    pub error_message: []const u8 = "",

    pub static fn ok(): ValidationResult {
        return ValidationResult { valid: true };
    }

    pub static fn fail(field: []const u8, message: []const u8): ValidationResult {
        return ValidationResult {
            valid: false,
            error_field: field,
            error_message: message,
        };
    }
}

/// Check if an HTTP method name (case-insensitive) is a valid RFC / Node HTTP method.
pub fn isValidHttpMethod(method: []const u8): bool {
    if (method.len == 0) return false;
    for (m of VALID_HTTP_METHODS) {
        if (m.len != method.len) continue;
        let eq_flag = true;
        for (i of 0..m.len) {
            let c = method[i];
            if (c >= 'a' && c <= 'z') c -= 32;
            if (c != m[i]) {
                eq_flag = false;
                break;
            }
        }
        if (eq_flag) return true;
    }
    return false;
}

/// Check if a header name contains only valid HTTP token characters (RFC 7230 §3.2.6).
pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (ch of name) {
        const ok = (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '!' || ch == '#' || ch == '$' || ch == '%' || ch == '&' ||
            ch == '\'' || ch == '*' || ch == '+' || ch == '-' || ch == '.' ||
            ch == '^' || ch == '_' || ch == '`' || ch == '|' || ch == '~';
        if (!ok) return false;
    }
    return true;
}

/// Check if a header value is free of forbidden control characters (CR/LF/NUL).
pub fn isValidHeaderValue(val: []const u8): bool {
    for (ch of val) {
        if (ch == '\r' || ch == '\n' || ch == 0) return false;
    }
    return true;
}

/// Validate raw injection configuration fields matching `lib/config-validator.js`.
pub fn validateInjectFields(
    url_opt: ([]const u8)?,
    path_opt: ([]const u8)?,
    method: []const u8,
    header_names: []const []const u8,
    header_values: []const []const u8,
    remote_address_opt: ([]const u8)?,
): ValidationResult {
    let has_url = false;
    if (u := url_opt) {
        if (u.len > 0) has_url = true;
    }
    let has_path = false;
    if (p := path_opt) {
        if (p.len > 0) has_path = true;
    }
    if (!has_url && !has_path) {
        return ValidationResult.fail("url", "must have required property 'url' or 'path'");
    }
    if (method.len > 0 && !isValidHttpMethod(method)) {
        return ValidationResult.fail("method", "must be a valid HTTP method");
    }
    const n = @min(header_names.len, header_values.len);
    for (i of 0..n) {
        if (!isValidHeaderName(header_names[i])) {
            return ValidationResult.fail("headers", "invalid HTTP header name");
        }
        if (!isValidHeaderValue(header_values[i])) {
            return ValidationResult.fail("headers", "invalid HTTP header value");
        }
    }
    if (ra := remote_address_opt) {
        if (ra.len == 0) {
            return ValidationResult.fail("remoteAddress", "remoteAddress must not be empty");
        }
    }
    return ValidationResult.ok();
}

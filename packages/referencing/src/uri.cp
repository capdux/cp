// packages/referencing/src/uri.cp
// RFC 3986 URI / URI-Reference parsing, normalization, fragment splitting,
// percent-encoding/decoding, and relative resolution for JSON Schema references.

const std = @import("std");
import { removeDotSegments, isUnreserved } from "cap:url";
import { RefError, UriError } from "./error.cp";

/// Default root URI used when resolving relative URIs without a scheme.
pub const DEFAULT_ROOT_URI: []const u8 = "json-schema:///";

/// Result of splitting a URI reference into its base URI and optional fragment.
pub struct FragmentSplit {
    uri: []const u8 = "",
    fragment: []const u8 = "",
    has_fragment: bool = false,
}

/// Split a URI reference at `#` into `(uri_part, fragment_part, has_fragment)`.
pub fn splitFragment(input: []const u8): FragmentSplit {
    if (idx := std.mem.indexOfScalar(u8, input, '#')) {
        return FragmentSplit{
            uri: input[0..idx],
            fragment: input[idx + 1..],
            has_fragment: true,
        };
    }
    return FragmentSplit{
        uri: input,
        fragment: "",
        has_fragment: false,
    };
}

/// Strip a trailing `#` (empty fragment) if present.
pub fn trimTrailingHash(input: []const u8): []const u8 {
    if (input.len > 0 && input[input.len - 1] == '#') {
        return input[0..input.len - 1];
    }
    return input;
}

/// Strip any `#...` fragment from a URI string.
pub fn stripFragmentStr(input: []const u8): []const u8 {
    if (idx := std.mem.indexOfScalar(u8, input, '#')) {
        return input[0..idx];
    }
    return input;
}

/// Check if a byte is an ASCII letter.
fn isAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/// Check if a byte is an ASCII digit.
fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

/// Check if a byte is a valid RFC 3986 scheme continuation character: ALPHA / DIGIT / "+" / "-" / ".".
fn isSchemeChar(c: u8): bool {
    return isAlpha(c) || isDigit(c) || c == '+' || c == '-' || c == '.';
}

/// Check if a byte is a valid ASCII hex digit.
fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Decode a single ASCII hex digit into 0..15.
fn hexVal(c: u8): u8 {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

/// Convert a nibble 0..15 to uppercase hex ASCII character.
fn hexCharUpper(n: u8): u8 {
    const table: []const u8 = "0123456789ABCDEF";
    return table[(n & 0x0F) as usize];
}

/// Check if a byte is a valid RFC 3986 sub-delim.
fn isSubDelim(c: u8): bool {
    return c == '!' || c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' ||
        c == '*' || c == '+' || c == ',' || c == ';' || c == '=';
}

/// Check if a byte is allowed unencoded in a URI fragment (RFC 3986 pchar / "/" / "?").
fn isFragmentChar(c: u8): bool {
    return isUnreserved(c) || isSubDelim(c) || c == ':' || c == '@' || c == '/' || c == '?';
}

/// Check if a byte is allowed unencoded in a URI path segment (RFC 3986 pchar / "/").
fn isPathChar(c: u8): bool {
    return isUnreserved(c) || isSubDelim(c) || c == ':' || c == '@' || c == '/';
}

/// Check if a byte is strictly disallowed in RFC 3986 URI references.
fn isDisallowedUriByte(c: u8): bool {
    if (c <= 0x20 || c >= 0x7F) return true;
    return c == '<' || c == '>' || c == '"' || c == '{' || c == '}' || c == '|' || c == '\\' || c == '^' || c == '`';
}

/// Validate RFC 3986 percent-encoding and disallowed characters in a URI reference.
fn validateUriChars(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (isDisallowedUriByte(c)) return false;
        if (c == '%') {
            if (i + 2 >= input.len) return false;
            if (!isHexDigit(input[i + 1]) || !isHexDigit(input[i + 2])) return false;
            i += 3;
            continue;
        }
        i += 1;
    }
    return true;
}

/// Parsed RFC 3986 URI or URI-Reference.
pub struct UriRef {
    raw: []const u8 = "",
    scheme: []const u8 = "",
    authority: []const u8 = "",
    path: []const u8 = "",
    query: []const u8 = "",
    fragment: []const u8 = "",
    has_scheme: bool = false,
    has_authority: bool = false,
    has_query: bool = false,
    has_fragment: bool = false,

    pub static fn parse(input: []const u8): UriRefResult {
        if (!validateUriChars(input)) {
            return UriRefResult.failure(
                RefError.uriReferenceParsingError(input, "invalid character or percent-encoding"),
            );
        }

        let res = UriRef{ raw: input };
        let pos: usize = 0;
        let end: usize = input.len;

        // 1. Fragment
        if (hash_idx := std.mem.indexOfScalar(u8, input, '#')) {
            res.has_fragment = true;
            res.fragment = input[hash_idx + 1..end];
            end = hash_idx;
        }

        // 2. Query
        if (q_idx := std.mem.indexOfScalar(u8, input[0..end], '?')) {
            res.has_query = true;
            res.query = input[q_idx + 1..end];
            end = q_idx;
        }

        // 3. Scheme (must start with ALPHA and contain only scheme chars before ':')
        const hier = input[0..end];
        if (colon_idx := std.mem.indexOfScalar(u8, hier, ':')) {
            if (colon_idx > 0 && isAlpha(hier[0])) {
                let valid_scheme = true;
                for (i of 1..colon_idx) {
                    if (!isSchemeChar(hier[i])) {
                        valid_scheme = false;
                        break;
                    }
                }
                // Make sure no '/' appears before ':'
                if (valid_scheme) {
                    res.has_scheme = true;
                    res.scheme = hier[0..colon_idx];
                    pos = colon_idx + 1;
                }
            }
        }

        // 4. Authority ("//" followed by chars until '/' or end)
        const rest = hier[pos..];
        if (rest.len >= 2 && rest[0] == '/' && rest[1] == '/') {
            res.has_authority = true;
            const after_slashes = rest[2..];
            if (slash_idx := std.mem.indexOfScalar(u8, after_slashes, '/')) {
                res.authority = after_slashes[0..slash_idx];
                res.path = after_slashes[slash_idx..];
            } else {
                res.authority = after_slashes;
                res.path = "";
            }
        } else {
            res.path = rest;
        }

        // Validate IPv6 brackets in authority if present
        if (res.has_authority) {
            if (lbr := std.mem.indexOfScalar(u8, res.authority, '[')) {
                const rbr = std.mem.indexOfScalarPos(u8, res.authority, lbr, ']');
                if (rbr == null) {
                    return UriRefResult.failure(
                        RefError.uriReferenceParsingError(input, "unclosed IPv6 bracket in authority"),
                    );
                }
            }
        }

        return UriRefResult.success(res);
    }

    pub fn hasScheme(): bool {
        return _.has_scheme;
    }

    pub fn isAbsolute(): bool {
        return _.has_scheme && !_.has_fragment;
    }

    pub fn hasAuthority(): bool {
        return _.has_authority;
    }

    pub fn hasQuery(): bool {
        return _.has_query;
    }

    pub fn hasFragment(): bool {
        return _.has_fragment;
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn stripFragment(): UriRef {
        if (!_.has_fragment) return _;
        return UriRef{
            raw: stripFragmentStr(_.raw),
            scheme: _.scheme,
            authority: _.authority,
            path: _.path,
            query: _.query,
            fragment: "",
            has_scheme: _.has_scheme,
            has_authority: _.has_authority,
            has_query: _.has_query,
            has_fragment: false,
        };
    }

    pub fn equals(other: UriRef): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    /// Recompose URI components into a newly allocated string.
    pub fn recompose(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        if (_.has_scheme) {
            try buf.appendSlice(allocator, _.scheme);
            try buf.append(allocator, ':');
        }
        if (_.has_authority) {
            try buf.appendSlice(allocator, "//");
            try buf.appendSlice(allocator, _.authority);
        }
        try buf.appendSlice(allocator, _.path);
        if (_.has_query) {
            try buf.append(allocator, '?');
            try buf.appendSlice(allocator, _.query);
        }
        if (_.has_fragment) {
            try buf.append(allocator, '#');
            try buf.appendSlice(allocator, _.fragment);
        }
        return buf.toOwnedSlice(allocator);
    }
}

/// Result of parsing a `UriRef`.
pub struct UriRefResult {
    ok: bool = true,
    value: UriRef = .{},
    err: RefError = .{},

    pub static fn success(v: UriRef): UriRefResult {
        return UriRefResult{ ok: true, value: v, err: RefError.none() };
    }

    pub static fn failure(e: RefError): UriRefResult {
        return UriRefResult{ ok: false, value: .{}, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Result of resolving or normalizing a URI string.
pub struct UriStringResult {
    ok: bool = true,
    value: []u8 = "",
    err: RefError = .{},

    pub static fn success(v: []u8): UriStringResult {
        return UriStringResult{ ok: true, value: v, err: RefError.none() };
    }

    pub static fn failure(e: RefError): UriStringResult {
        return UriStringResult{ ok: false, value: "", err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Parse a URI reference (may be relative).
pub fn parseUriRef(input: []const u8): UriRefResult {
    return UriRef.parse(input);
}

/// Parse an absolute URI (must have a scheme).
pub fn parseUri(input: []const u8): UriRefResult {
    const parsed = UriRef.parse(input);
    if (parsed.isErr()) {
        return UriRefResult.failure(RefError.uriParsingError(input, parsed.err.detail));
    }
    if (!parsed.value.has_scheme) {
        return UriRefResult.failure(RefError.uriParsingError(input, "URI is missing a scheme"));
    }
    return parsed;
}

/// RFC 3986 Section 5.2.3 Merge Paths.
fn mergePaths(
    allocator: std.mem.Allocator,
    base_has_authority: bool,
    base_path: []const u8,
    ref_path: []const u8,
): ([]u8)! {
    if (base_has_authority && base_path.len == 0) {
        let out = try allocator.alloc(u8, 1 + ref_path.len);
        out[0] = '/';
        std.mem.copyForwards(u8, out[1..], ref_path);
        return out;
    }
    if (last_slash := std.mem.lastIndexOfScalar(u8, base_path, '/')) {
        const prefix_len = last_slash + 1;
        let out = try allocator.alloc(u8, prefix_len + ref_path.len);
        std.mem.copyForwards(u8, out[0..prefix_len], base_path[0..prefix_len]);
        std.mem.copyForwards(u8, out[prefix_len..], ref_path);
        return out;
    }
    return allocator.dupe(u8, ref_path);
}

/// Remove dot segments from a URI path using `cap:url.removeDotSegments`.
fn removeDotSegmentsAlloc(allocator: std.mem.Allocator, path: []const u8): ([]u8)! {
    if (path.len == 0) return allocator.dupe(u8, "");
    const buf = try allocator.alloc(u8, path.len + 4);
    defer allocator.free(buf);
    if (cleaned := removeDotSegments(path, buf)) {
        return allocator.dupe(u8, cleaned);
    }
    return allocator.dupe(u8, path);
}

/// Lowercase ASCII scheme and normalize host/percent-encoding in a URI string.
pub fn normalizeUri(allocator: std.mem.Allocator, input: []const u8): UriStringResult {
    const parsed = UriRef.parse(input);
    if (parsed.isErr()) {
        return UriStringResult.failure(parsed.err);
    }
    const u = parsed.value;

    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    // Lowercase scheme
    if (u.has_scheme) {
        for (c of u.scheme) {
            const lower = if (c >= 'A' && c <= 'Z') c + 32 else c;
            buf.append(allocator, lower) catch return UriStringResult.failure(RefError.outOfMemory());
        }
        buf.append(allocator, ':') catch return UriStringResult.failure(RefError.outOfMemory());
    }

    // Authority: lowercase host portion (preserve userinfo case, lowercase host)
    if (u.has_authority) {
        buf.appendSlice(allocator, "//") catch return UriStringResult.failure(RefError.outOfMemory());
        let host_start: usize = 0;
        if (at_idx := std.mem.indexOfScalar(u8, u.authority, '@')) {
            buf.appendSlice(allocator, u.authority[0..at_idx + 1]) catch return UriStringResult.failure(RefError.outOfMemory());
            host_start = at_idx + 1;
        }
        const host_port = u.authority[host_start..];
        let i: usize = 0;
        while (i < host_port.len) {
            const c = host_port[i];
            if (c == '%' && i + 2 < host_port.len) {
                const byte_val = (hexVal(host_port[i + 1]) << 4) | hexVal(host_port[i + 2]);
                if (isUnreserved(byte_val)) {
                    const lower = if (byte_val >= 'A' && byte_val <= 'Z') byte_val + 32 else byte_val;
                    buf.append(allocator, lower) catch return UriStringResult.failure(RefError.outOfMemory());
                } else {
                    buf.append(allocator, '%') catch return UriStringResult.failure(RefError.outOfMemory());
                    buf.append(allocator, hexCharUpper(byte_val >> 4)) catch return UriStringResult.failure(RefError.outOfMemory());
                    buf.append(allocator, hexCharUpper(byte_val & 0x0F)) catch return UriStringResult.failure(RefError.outOfMemory());
                }
                i += 3;
                continue;
            }
            const lower = if (c >= 'A' && c <= 'Z') c + 32 else c;
            buf.append(allocator, lower) catch return UriStringResult.failure(RefError.outOfMemory());
            i += 1;
        }
    }

    // Path: remove dot segments if scheme is present or path contains '.'
    const cleaned_path = removeDotSegmentsAlloc(allocator, u.path) catch return UriStringResult.failure(RefError.outOfMemory());
    defer allocator.free(cleaned_path);

    // Normalize percent-encoding in path
    appendNormalizedPct(allocator, *buf, cleaned_path) catch return UriStringResult.failure(RefError.outOfMemory());

    if (u.has_query) {
        buf.append(allocator, '?') catch return UriStringResult.failure(RefError.outOfMemory());
        appendNormalizedPct(allocator, *buf, u.query) catch return UriStringResult.failure(RefError.outOfMemory());
    }

    if (u.has_fragment) {
        buf.append(allocator, '#') catch return UriStringResult.failure(RefError.outOfMemory());
        appendNormalizedPct(allocator, *buf, u.fragment) catch return UriStringResult.failure(RefError.outOfMemory());
    }

    const owned = buf.toOwnedSlice(allocator) catch return UriStringResult.failure(RefError.outOfMemory());
    return UriStringResult.success(owned);
}

/// Normalize percent-encoding: decode unreserved bytes, uppercase hex digits for remaining escapes.
fn appendNormalizedPct(
    allocator: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    input: []const u8,
): void! {
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len && isHexDigit(input[i + 1]) && isHexDigit(input[i + 2])) {
            const byte_val = (hexVal(input[i + 1]) << 4) | hexVal(input[i + 2]);
            if (isUnreserved(byte_val)) {
                try buf.append(allocator, byte_val);
            } else {
                try buf.append(allocator, '%');
                try buf.append(allocator, hexCharUpper(byte_val >> 4));
                try buf.append(allocator, hexCharUpper(byte_val & 0x0F));
            }
            i += 3;
            continue;
        }
        try buf.append(allocator, input[i]);
        i += 1;
    }
}

/// Resolve a URI reference against a base URI according to RFC 3986 Section 5.2,
/// and return the normalized absolute URI string.
pub fn resolveAgainst(
    allocator: std.mem.Allocator,
    base_str: []const u8,
    ref_str: []const u8,
): UriStringResult {
    // Fast path matching upstream: if ref starts with '#' and base already ends with it
    if (ref_str.len > 0 && ref_str[0] == '#' && std.mem.endsWith(u8, base_str, ref_str)) {
        const dup = allocator.dupe(u8, base_str) catch return UriStringResult.failure(RefError.outOfMemory());
        return UriStringResult.success(dup);
    }

    // RFC 3986 5.2.1: base URI's fragment is stripped before resolution.
    const base_no_frag = stripFragmentStr(base_str);
    const base_parsed = UriRef.parse(base_no_frag);
    if (base_parsed.isErr()) {
        return UriStringResult.failure(RefError.uriResolvingError(ref_str, base_str, "invalid base URI"));
    }
    const base = base_parsed.value;
    if (!base.has_scheme) {
        return UriStringResult.failure(RefError.uriResolvingError(ref_str, base_str, "base URI has no scheme"));
    }

    const ref_parsed = UriRef.parse(ref_str);
    if (ref_parsed.isErr()) {
        return UriStringResult.failure(ref_parsed.err);
    }
    const r = ref_parsed.value;

    let target = UriRef{};
    let owned_path: ([]u8)? = null;
    defer {
        if (p := owned_path) {
            allocator.free(p);
        }
    }

    if (r.has_scheme) {
        target.has_scheme = true;
        target.scheme = r.scheme;
        target.has_authority = r.has_authority;
        target.authority = r.authority;
        const cleaned = removeDotSegmentsAlloc(allocator, r.path) catch return UriStringResult.failure(RefError.outOfMemory());
        owned_path = cleaned;
        target.path = cleaned;
        target.has_query = r.has_query;
        target.query = r.query;
    } else {
        target.has_scheme = true;
        target.scheme = base.scheme;
        if (r.has_authority) {
            target.has_authority = true;
            target.authority = r.authority;
            const cleaned = removeDotSegmentsAlloc(allocator, r.path) catch return UriStringResult.failure(RefError.outOfMemory());
            owned_path = cleaned;
            target.path = cleaned;
            target.has_query = r.has_query;
            target.query = r.query;
        } else {
            target.has_authority = base.has_authority;
            target.authority = base.authority;
            if (r.path.len == 0) {
                target.path = base.path;
                if (r.has_query) {
                    target.has_query = true;
                    target.query = r.query;
                } else {
                    target.has_query = base.has_query;
                    target.query = base.query;
                }
            } else {
                if (r.path[0] == '/') {
                    const cleaned = removeDotSegmentsAlloc(allocator, r.path) catch return UriStringResult.failure(RefError.outOfMemory());
                    owned_path = cleaned;
                    target.path = cleaned;
                } else {
                    const merged = mergePaths(allocator, base.has_authority, base.path, r.path) catch return UriStringResult.failure(RefError.outOfMemory());
                    defer allocator.free(merged);
                    const cleaned = removeDotSegmentsAlloc(allocator, merged) catch return UriStringResult.failure(RefError.outOfMemory());
                    owned_path = cleaned;
                    target.path = cleaned;
                }
                target.has_query = r.has_query;
                target.query = r.query;
            }
        }
    }

    target.has_fragment = r.has_fragment;
    target.fragment = r.fragment;

    const recomposed = target.recompose(allocator) catch return UriStringResult.failure(RefError.outOfMemory());
    defer allocator.free(recomposed);
    return normalizeUri(allocator, recomposed);
}

/// Parses a URI reference, resolving a relative one against `json-schema:///`.
pub fn fromStr(allocator: std.mem.Allocator, input: []const u8): UriStringResult {
    const parsed = UriRef.parse(input);
    if (parsed.isErr()) {
        return UriStringResult.failure(parsed.err);
    }
    if (parsed.value.has_scheme) {
        return normalizeUri(allocator, input);
    }
    return resolveAgainst(allocator, DEFAULT_ROOT_URI, input);
}

/// Percent-decode a string and validate that the decoded bytes are valid UTF-8.
/// Returns `RefError.invalidPercentEncoding` if the decoded bytes are not valid UTF-8.
pub fn percentDecodeUtf8(
    allocator: std.mem.Allocator,
    original_pointer: []const u8,
    input: []const u8,
): UriStringResult {
    if (std.mem.indexOfScalar(u8, input, '%') == null) {
        const dup = allocator.dupe(u8, input) catch return UriStringResult.failure(RefError.outOfMemory());
        return UriStringResult.success(dup);
    }

    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len && isHexDigit(input[i + 1]) && isHexDigit(input[i + 2])) {
            const byte_val = (hexVal(input[i + 1]) << 4) | hexVal(input[i + 2]);
            buf.append(allocator, byte_val) catch return UriStringResult.failure(RefError.outOfMemory());
            i += 3;
        } else {
            buf.append(allocator, input[i]) catch return UriStringResult.failure(RefError.outOfMemory());
            i += 1;
        }
    }

    if (!std.unicode.utf8ValidateSlice(buf.items)) {
        buf.deinit(allocator);
        return UriStringResult.failure(
            RefError.invalidPercentEncoding(original_pointer, "invalid UTF-8 sequence"),
        );
    }

    const owned = buf.toOwnedSlice(allocator) catch return UriStringResult.failure(RefError.outOfMemory());
    return UriStringResult.success(owned);
}

/// Percent-encode a string for use in a URI fragment component.
pub fn percentEncodeFragment(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    for (c of input) {
        if (isFragmentChar(c)) {
            try buf.append(allocator, c);
        } else {
            try buf.append(allocator, '%');
            try buf.append(allocator, hexCharUpper(c >> 4));
            try buf.append(allocator, hexCharUpper(c & 0x0F));
        }
    }
    return buf.toOwnedSlice(allocator);
}

/// Percent-encode a string for use in a URI path component.
pub fn percentEncodePath(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    for (c of input) {
        if (isPathChar(c)) {
            try buf.append(allocator, c);
        } else {
            try buf.append(allocator, '%');
            try buf.append(allocator, hexCharUpper(c >> 4));
            try buf.append(allocator, hexCharUpper(c & 0x0F));
        }
    }
    return buf.toOwnedSlice(allocator);
}

/// Generic percent-encode (strict unreserved RFC 3986 characters only).
pub fn percentEncode(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    for (c of input) {
        if (isUnreserved(c)) {
            try buf.append(allocator, c);
        } else {
            try buf.append(allocator, '%');
            try buf.append(allocator, hexCharUpper(c >> 4));
            try buf.append(allocator, hexCharUpper(c & 0x0F));
        }
    }
    return buf.toOwnedSlice(allocator);
}

/// Simple percent-decode returning decoded bytes (for general URI decoding).
pub fn percentDecodeAlloc(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len && isHexDigit(input[i + 1]) && isHexDigit(input[i + 2])) {
            const byte_val = (hexVal(input[i + 1]) << 4) | hexVal(input[i + 2]);
            try buf.append(allocator, byte_val);
            i += 3;
        } else {
            try buf.append(allocator, input[i]);
            i += 1;
        }
    }
    return buf.toOwnedSlice(allocator);
}

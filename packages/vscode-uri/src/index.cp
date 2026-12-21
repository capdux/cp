// Source: npm/vscode-uri@3.2.0 (https://github.com/microsoft/vscode-uri, MIT) | Upstream LOC: 739 -> CP LOC: 840 (113.7%)

const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { PosixPath, joinPosix, resolvePosix } from "cap:path";

/// Platform detection flag mirroring `platform.ts` (`isWindows`).
pub const isWindows: bool = builtin.os.tag == .windows;

/// Errors thrown by URI validation (`_validateUri`) and allocation.
pub const UriError = error {
    SchemeMissing,
    SchemeIllegalCharacters,
    PathMustStartWithSlash,
    PathCannotStartWithDoubleSlash,
    OutOfMemory,
};

/// Raw URI components structure (mirrors `UriComponents` interface in `vscode-uri`).
pub struct UriComponents {
    pub scheme: []const u8 = "",
    pub authority: []const u8 = "",
    pub path: []const u8 = "",
    pub query: []const u8 = "",
    pub fragment: []const u8 = "",
}

/// Change descriptor for `URI.with(change)`.
///
/// Leaving a field `null` preserves the existing value; setting `clear* = true`
/// resets that component to `""` (mirroring JS `null` vs `undefined` in `URI#with`).
pub struct UriChange {
    pub scheme: ([]const u8)? = null,
    pub authority: ([]const u8)? = null,
    pub path: ([]const u8)? = null,
    pub query: ([]const u8)? = null,
    pub fragment: ([]const u8)? = null,
    pub clearScheme: bool = false,
    pub clearAuthority: bool = false,
    pub clearPath: bool = false,
    pub clearQuery: bool = false,
    pub clearFragment: bool = false,
}

/// Serialized JSON representation of a `URI` (mirrors `Uri#toJSON` / `URI.revive`).
pub struct UriJson {
    pub mid: i32 = 1,
    pub scheme: []const u8 = "",
    pub authority: []const u8 = "",
    pub path: []const u8 = "",
    pub query: []const u8 = "",
    pub fragment: []const u8 = "",
    pub external: ([]const u8)? = null,
    pub fsPath: ([]const u8)? = null,
    pub sep: u8? = null,
}

// --- Validation and reference resolution ---

fn isSchemeChar(c: u8) -> bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '+' || c == '-' || c == '.' || c == '_';
}

fn isSchemeStartChar(c: u8) -> bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_';
}

fn isValidScheme(scheme: []const u8) -> bool {
    if (scheme.len == 0) {
        return false;
    }
    if (!isSchemeStartChar(scheme[0])) {
        return false;
    }
    let i: usize = 1;
    while (i < scheme.len) {
        if (!isSchemeChar(scheme[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validate URI components according to RFC 3986 (mirrors `_validateUri`).
pub fn validateUriComponents(
    scheme: []const u8,
    authority: []const u8,
    path: []const u8,
    strict: bool,
) -> !void {
    if (scheme.len == 0 && strict) {
        return UriError.SchemeMissing;
    }
    if (scheme.len > 0 && !isValidScheme(scheme)) {
        return UriError.SchemeIllegalCharacters;
    }
    if (path.len > 0) {
        if (authority.len > 0) {
            if (path[0] != '/') {
                return UriError.PathMustStartWithSlash;
            }
        } else {
            if (path.len >= 2 && path[0] == '/' && path[1] == '/') {
                return UriError.PathCannotStartWithDoubleSlash;
            }
        }
    }
}

fn schemeFix(scheme: []const u8, strict: bool) -> []const u8 {
    if (scheme.len == 0 && !strict) {
        return "file";
    }
    return scheme;
}

fn referenceResolution(allocator: std.mem.Allocator, scheme: []const u8, path_in: []const u8) -> ![]u8 {
    const is_std_scheme = std.mem.eql(u8, scheme, "https") ||
        std.mem.eql(u8, scheme, "http") ||
        std.mem.eql(u8, scheme, "file");
    if (is_std_scheme) {
        if (path_in.len == 0) {
            return unsafe { allocator.dupe(u8, "/") };
        }
        if (path_in[0] != '/') {
            return std.fmt.allocPrint(allocator, "/{s}", .{path_in});
        }
    }
    return unsafe { allocator.dupe(u8, path_in) };
}

// --- Percent encoding & decoding (RFC 3986) ---

const HEX_UPPER: []const u8 = "0123456789ABCDEF";

fn encodeReservedTable(code: u8) -> ([]const u8)? {
    if (code == ':') return "%3A";
    if (code == '/') return "%2F";
    if (code == '?') return "%3F";
    if (code == '#') return "%23";
    if (code == '[') return "%5B";
    if (code == ']') return "%5D";
    if (code == '@') return "%40";
    if (code == '!') return "%21";
    if (code == '$') return "%24";
    if (code == '&') return "%26";
    if (code == '\'') return "%27";
    if (code == '(') return "%28";
    if (code == ')') return "%29";
    if (code == '*') return "%2A";
    if (code == '+') return "%2B";
    if (code == ',') return "%2C";
    if (code == ';') return "%3B";
    if (code == '=') return "%3D";
    if (code == ' ') return "%20";
    return null;
}

fn isUnreservedChar(code: u8, isPath: bool, isAuthority: bool) -> bool {
    if ((code >= 'a' && code <= 'z') ||
        (code >= 'A' && code <= 'Z') ||
        (code >= '0' && code <= '9') ||
        code == '-' || code == '.' || code == '_' || code == '~')
    {
        return true;
    }
    if (isPath && code == '/') return true;
    if (isAuthority && (code == '[' || code == ']' || code == ':')) return true;
    return false;
}

/// Percent-encode a URI component using VS Code's fast encoder (mirrors `encodeURIComponentFast`).
pub fn encodeURIComponentFast(
    allocator: std.mem.Allocator,
    uriComponent: []const u8,
    isPath: bool,
    isAuthority: bool,
) -> ![]u8 {
    let out = OwnedBytes.init(allocator);

    let pos: usize = 0;
    while (pos < uriComponent.len) {
        const code = uriComponent[pos];
        if (isUnreservedChar(code, isPath, isAuthority)) {
            try out.appendByte(code);
        } else if (escaped := encodeReservedTable(code)) {
            try out.appendSlice(escaped);
        } else {
            try out.appendByte('%');
            try out.appendByte(HEX_UPPER[@as(usize, (code >> 4) & 0x0F)]);
            try out.appendByte(HEX_UPPER[@as(usize, code & 0x0F)]);
        }
        pos += 1;
    }

    return try out.toOwnedSlice();
}

/// Minimal percent-encoder that only encodes `#` and `?` (mirrors `encodeURIComponentMinimal`).
pub fn encodeURIComponentMinimal(allocator: std.mem.Allocator, path_in: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(allocator);

    let pos: usize = 0;
    while (pos < path_in.len) {
        const code = path_in[pos];
        if (code == '#') {
            try out.appendSlice("%23");
        } else if (code == '?') {
            try out.appendSlice("%3F");
        } else {
            try out.appendByte(code);
        }
        pos += 1;
    }

    return try out.toOwnedSlice();
}

fn hexVal(c: u8) -> u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn isValidUtf8Slice(bytes: []const u8) -> bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

fn tryDecodeHexRun(allocator: std.mem.Allocator, run: []const u8) -> !([]u8)? {
    if (run.len == 0 || (run.len % 3) != 0) {
        return null;
    }
    const byte_count = run.len / 3;
    let decoded = try unsafe { allocator.alloc(u8, byte_count) };
    let i: usize = 0;
    while (i < byte_count) {
        const idx = i * 3;
        if (run[idx] != '%') {
            unsafe { allocator.free(decoded); }
            return null;
        }
        const hi_opt = hexVal(run[idx + 1]);
        if (hi_opt == null) {
            unsafe { allocator.free(decoded); }
            return null;
        }
        const lo_opt = hexVal(run[idx + 2]);
        if (lo_opt == null) {
            unsafe { allocator.free(decoded); }
            return null;
        }
        const hi = hi_opt ?? 0;
        const lo = lo_opt ?? 0;
        decoded[i] = (hi << 4) | lo;
        i += 1;
    }
    if (!isValidUtf8Slice(decoded)) {
        unsafe { allocator.free(decoded); }
        return null;
    }
    return decoded;
}

/// Gracefully decode a percent-encoded run, preserving invalid UTF-8 triplets verbatim
/// (mirrors `decodeURIComponentGraceful`).
pub fn decodeURIComponentGraceful(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    if (decoded := try tryDecodeHexRun(allocator, str)) {
        return decoded;
    }
    if (str.len > 3) {
        const rest = try decodeURIComponentGraceful(allocator, str[3..]);
        defer { unsafe { allocator.free(rest); } }
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ str[0..3], rest });
    }
    return unsafe { allocator.dupe(u8, str) };
}

/// Decode all valid `%XX` percent-encoded sequences in `str` (mirrors `percentDecode`).
pub fn percentDecode(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < str.len) {
        if (str[i] == '%' && i + 2 < str.len && hexVal(str[i + 1]) != null && hexVal(str[i + 2]) != null) {
            const run_start = i;
            while (i + 2 < str.len && str[i] == '%' && hexVal(str[i + 1]) != null && hexVal(str[i + 2]) != null) {
                i += 3;
            }
            const decoded = try decodeURIComponentGraceful(allocator, str[run_start..i]);
            defer { unsafe { allocator.free(decoded); } }
            try out.appendSlice(decoded);
        } else {
            try out.appendByte(str[i]);
            i += 1;
        }
    }

    return try out.toOwnedSlice();
}

// --- RFC 3986 URI parser ---

struct ParsedUriParts {
    scheme: []const u8 = "",
    authority: []const u8 = "",
    path: []const u8 = "",
    query: []const u8 = "",
    fragment: []const u8 = "",
}

/// Parse a URI string into raw (still percent-encoded) components matching
/// `/^(([^:/?#]+?):)?(\/\/([^/?#]*))?([^?#]*)(\?([^#]*))?(#(.*))?/`.
fn splitRfc3986(value: []const u8) -> ParsedUriParts {
    let parts = ParsedUriParts{};
    let pos: usize = 0;

    // 1. Optional scheme: ([^:/?#]+?):
    let i: usize = 0;
    while (i < value.len) {
        const c = value[i];
        if (c == ':') {
            if (i > 0) {
                parts.scheme = value[0..i];
                pos = i + 1;
            }
            break;
        }
        if (c == '/' || c == '?' || c == '#') {
            break;
        }
        i += 1;
    }

    // 2. Optional authority: //([^/?#]*)
    if (pos + 2 <= value.len && value[pos] == '/' && value[pos + 1] == '/') {
        pos += 2;
        const auth_start = pos;
        while (pos < value.len && value[pos] != '/' && value[pos] != '?' && value[pos] != '#') {
            pos += 1;
        }
        parts.authority = value[auth_start..pos];
    }

    // 3. Path: ([^?#]*)
    const path_start = pos;
    while (pos < value.len && value[pos] != '?' && value[pos] != '#') {
        pos += 1;
    }
    parts.path = value[path_start..pos];

    // 4. Optional query: \?([^#]*)
    if (pos < value.len && value[pos] == '?') {
        pos += 1;
        const query_start = pos;
        while (pos < value.len && value[pos] != '#') {
            pos += 1;
        }
        parts.query = value[query_start..pos];
    }

    // 5. Optional fragment: #(.*)
    if (pos < value.len && value[pos] == '#') {
        pos += 1;
        parts.fragment = value[pos..];
    }

    return parts;
}

// --- Formatting helpers ---

fn toLowerAsciiAlloc(allocator: std.mem.Allocator, s: []const u8) -> ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = std.ascii.toLower(s[i]);
        i += 1;
    }
    return out;
}

fn encodeWithMode(
    allocator: std.mem.Allocator,
    input: []const u8,
    isPath: bool,
    isAuthority: bool,
    skipEncoding: bool,
) -> ![]u8 {
    if (!skipEncoding) {
        return encodeURIComponentFast(allocator, input, isPath, isAuthority);
    }
    return encodeURIComponentMinimal(allocator, input);
}

/// Format a `URI` to its external string form (mirrors `_asFormatted`).
pub fn formatUri(allocator: std.mem.Allocator, uri: URI, skipEncoding: bool) -> ![]u8 {
    let res = OwnedBytes.init(allocator);

    const scheme = uri.scheme;
    let authority: []const u8 = uri.authority;
    const path_orig = uri.path;
    const query = uri.query;
    const fragment = uri.fragment;

    if (scheme.len > 0) {
        try res.appendSlice(scheme);
        try res.appendByte(':');
    }
    if (authority.len > 0 || std.mem.eql(u8, scheme, "file")) {
        try res.appendSlice("//");
    }
    if (authority.len > 0) {
        if (at_idx := std.mem.indexOfScalar(u8, authority, '@')) {
            const userinfo = authority[0..at_idx];
            authority = authority[at_idx + 1 ..];
            if (colon_idx := std.mem.lastIndexOfScalar(u8, userinfo, ':')) {
                const u_enc = try encodeWithMode(allocator, userinfo[0..colon_idx], false, false, skipEncoding);
                defer { unsafe { allocator.free(u_enc); } }
                const p_enc = try encodeWithMode(allocator, userinfo[colon_idx + 1 ..], false, true, skipEncoding);
                defer { unsafe { allocator.free(p_enc); } }
                try res.appendSlice(u_enc);
                try res.appendByte(':');
                try res.appendSlice(p_enc);
            } else {
                const u_enc = try encodeWithMode(allocator, userinfo, false, false, skipEncoding);
                defer { unsafe { allocator.free(u_enc); } }
                try res.appendSlice(u_enc);
            }
            try res.appendByte('@');
        }
        const lower_auth = try toLowerAsciiAlloc(allocator, authority);
        defer { unsafe { allocator.free(lower_auth); } }
        if (port_idx := std.mem.lastIndexOfScalar(u8, lower_auth, ':')) {
            const host_enc = try encodeWithMode(allocator, lower_auth[0..port_idx], false, true, skipEncoding);
            defer { unsafe { allocator.free(host_enc); } }
            try res.appendSlice(host_enc);
            try res.appendSlice(lower_auth[port_idx..]);
        } else {
            const host_enc = try encodeWithMode(allocator, lower_auth, false, true, skipEncoding);
            defer { unsafe { allocator.free(host_enc); } }
            try res.appendSlice(host_enc);
        }
    }
    if (path_orig.len > 0) {
        let path_owned: ([]u8)? = null;
        defer {
            if (po := path_owned) {
                unsafe { allocator.free(po); }
            }
        }
        let path_to_encode: []const u8 = path_orig;
        // Lower-case Windows drive letters in /C:/fff or C:/fff
        if (path_orig.len >= 3 && path_orig[0] == '/' && path_orig[2] == ':' && path_orig[1] >= 'A' && path_orig[1] <= 'Z') {
            const lower_drive: u8 = path_orig[1] + 32;
            const fixed = try std.fmt.allocPrint(allocator, "/{c}:{s}", .{ lower_drive, path_orig[3..] });
            path_owned = fixed;
            path_to_encode = fixed;
        } else if (path_orig.len >= 2 && path_orig[1] == ':' && path_orig[0] >= 'A' && path_orig[0] <= 'Z') {
            const lower_drive: u8 = path_orig[0] + 32;
            const fixed = try std.fmt.allocPrint(allocator, "{c}:{s}", .{ lower_drive, path_orig[2..] });
            path_owned = fixed;
            path_to_encode = fixed;
        }
        const p_enc = try encodeWithMode(allocator, path_to_encode, true, false, skipEncoding);
        defer { unsafe { allocator.free(p_enc); } }
        try res.appendSlice(p_enc);
    }
    if (query.len > 0) {
        try res.appendByte('?');
        const q_enc = try encodeWithMode(allocator, query, false, false, skipEncoding);
        defer { unsafe { allocator.free(q_enc); } }
        try res.appendSlice(q_enc);
    }
    if (fragment.len > 0) {
        try res.appendByte('#');
        if (!skipEncoding) {
            const f_enc = try encodeURIComponentFast(allocator, fragment, false, false);
            defer { unsafe { allocator.free(f_enc); } }
            try res.appendSlice(f_enc);
        } else {
            try res.appendSlice(fragment);
        }
    }

    return try res.toOwnedSlice();
}

/// Compute `fsPath` for the given URI with explicit platform flag (mirrors `uriToFsPath`).
pub fn uriToFsPathPlatform(
    allocator: std.mem.Allocator,
    uri: URI,
    keepDriveLetterCasing: bool,
    win: bool,
) -> ![]u8 {
    let raw: []u8 = undefined;
    if (uri.authority.len > 0 && uri.path.len > 1 && std.mem.eql(u8, uri.scheme, "file")) {
        // UNC path: file://shares/c$/far/boo
        raw = try std.fmt.allocPrint(allocator, "//{s}{s}", .{ uri.authority, uri.path });
    } else if (uri.path.len >= 3 &&
        uri.path[0] == '/' &&
        ((uri.path[1] >= 'A' && uri.path[1] <= 'Z') || (uri.path[1] >= 'a' && uri.path[1] <= 'z')) &&
        uri.path[2] == ':')
    {
        if (!keepDriveLetterCasing) {
            const lower_drive = std.ascii.toLower(uri.path[1]);
            raw = try std.fmt.allocPrint(allocator, "{c}{s}", .{ lower_drive, uri.path[2..] });
        } else {
            raw = try unsafe { allocator.dupe(u8, uri.path[1..]) };
        }
    } else {
        raw = try unsafe { allocator.dupe(u8, uri.path) };
    }

    if (win) {
        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '/') {
                raw[i] = '\\';
            }
            i += 1;
        }
    }
    return raw;
}

/// Compute `fsPath` for the given URI using the host platform (mirrors `uriToFsPath`).
pub fn uriToFsPath(allocator: std.mem.Allocator, uri: URI, keepDriveLetterCasing: bool) -> ![]u8 {
    return uriToFsPathPlatform(allocator, uri, keepDriveLetterCasing, isWindows);
}

/// Uniform Resource Identifier (URI) per RFC 3986 (mirrors `URI` / `Uri` in `vscode-uri@3.2.0`).
pub struct URI {
    pub allocator: std.mem.Allocator,
    pub scheme: []u8,
    pub authority: []u8,
    pub path: []u8,
    pub query: []u8,
    pub fragment: []u8,
    cached_formatted: ([]u8)? = null,
    cached_fs_path: ([]u8)? = null,

    /// Free all heap allocations owned by this `URI`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.scheme); }
        unsafe { _.allocator.free(_.authority); }
        unsafe { _.allocator.free(_.path); }
        unsafe { _.allocator.free(_.query); }
        unsafe { _.allocator.free(_.fragment); }
        if (cf := _.cached_formatted) {
            unsafe { _.allocator.free(cf); }
            _.cached_formatted = null;
        }
        if (cp := _.cached_fs_path) {
            unsafe { _.allocator.free(cp); }
            _.cached_fs_path = null;
        }
    }

    /// Construct a `URI` from explicit components with scheme fix, reference resolution, and validation.
    pub static fn init(
        alloc: std.mem.Allocator,
        scheme_in: []const u8,
        authority_in: []const u8,
        path_in: []const u8,
        query_in: []const u8,
        fragment_in: []const u8,
        strict: bool,
    ) -> !URI {
        const fixed_scheme = schemeFix(scheme_in, strict);
        const s = try unsafe { alloc.dupe(u8, fixed_scheme) };
        errdefer { unsafe { alloc.free(s); } }
        const a = try unsafe { alloc.dupe(u8, authority_in) };
        errdefer { unsafe { alloc.free(a); } }
        const p = try referenceResolution(alloc, fixed_scheme, path_in);
        errdefer { unsafe { alloc.free(p); } }
        const q = try unsafe { alloc.dupe(u8, query_in) };
        errdefer { unsafe { alloc.free(q); } }
        const f = try unsafe { alloc.dupe(u8, fragment_in) };
        errdefer { unsafe { alloc.free(f); } }

        try validateUriComponents(s, a, p, strict);
        return URI{
            .allocator = alloc,
            .scheme = s,
            .authority = a,
            .path = p,
            .query = q,
            .fragment = f,
        };
    }

    /// Parse a URI string into a `URI` (mirrors `URI.parse(value, _strict)`).
    pub static fn parse(alloc: std.mem.Allocator, value: []const u8, strict: bool) -> !URI {
        const raw = splitRfc3986(value);
        const auth = try percentDecode(alloc, raw.authority);
        defer { unsafe { alloc.free(auth); } }
        const pth = try percentDecode(alloc, raw.path);
        defer { unsafe { alloc.free(pth); } }
        const qry = try percentDecode(alloc, raw.query);
        defer { unsafe { alloc.free(qry); } }
        const frg = try percentDecode(alloc, raw.fragment);
        defer { unsafe { alloc.free(frg); } }
        return URI.init(alloc, raw.scheme, auth, pth, qry, frg, strict);
    }

    /// Create a `file:` URI from a filesystem path on an explicit platform (mirrors `URI.file`).
    pub static fn filePlatform(alloc: std.mem.Allocator, fs_path: []const u8, win: bool) -> !URI {
        let normalized_owned: ([]u8)? = null;
        defer {
            if (no := normalized_owned) {
                unsafe { alloc.free(no); }
            }
        }
        let work: []const u8 = fs_path;
        if (win) {
            let copy = try unsafe { alloc.dupe(u8, fs_path) };
            let i: usize = 0;
            while (i < copy.len) {
                if (copy[i] == '\\') {
                    copy[i] = '/';
                }
                i += 1;
            }
            normalized_owned = copy;
            work = copy;
        }

        let auth: []const u8 = "";
        let pth: []const u8 = work;
        if (work.len >= 2 && work[0] == '/' && work[1] == '/') {
            const after = work[2..];
            if (slash_idx := std.mem.indexOfScalar(u8, after, '/')) {
                auth = after[0..slash_idx];
                const rem = after[slash_idx..];
                pth = if (rem.len > 0) rem else "/";
            } else {
                auth = after;
                pth = "/";
            }
        }

        return URI.init(alloc, "file", auth, pth, "", "", false);
    }

    /// Create a `file:` URI from a filesystem path using the host platform (mirrors `URI.file`).
    pub static fn file(alloc: std.mem.Allocator, fs_path: []const u8) -> !URI {
        return URI.filePlatform(alloc, fs_path, isWindows);
    }

    /// Create a `URI` from `UriComponents` with strict validation (mirrors `URI.from`).
    pub static fn from(alloc: std.mem.Allocator, components: UriComponents) -> !URI {
        const result = try URI.init(
            alloc,
            components.scheme,
            components.authority,
            components.path,
            components.query,
            components.fragment,
            false,
        );
        errdefer {
            let mut_res = result;
            mut_res.deinit();
        }
        try validateUriComponents(result.scheme, result.authority, result.path, true);
        return result;
    }

    /// Revive a `URI` from serialized `UriJson` (mirrors `URI.revive`).
    pub static fn revive(alloc: std.mem.Allocator, data: UriJson) -> !URI {
        const s = try unsafe { alloc.dupe(u8, data.scheme) };
        errdefer { unsafe { alloc.free(s); } }
        const a = try unsafe { alloc.dupe(u8, data.authority) };
        errdefer { unsafe { alloc.free(a); } }
        const p = try unsafe { alloc.dupe(u8, data.path) };
        errdefer { unsafe { alloc.free(p); } }
        const q = try unsafe { alloc.dupe(u8, data.query) };
        errdefer { unsafe { alloc.free(q); } }
        const f = try unsafe { alloc.dupe(u8, data.fragment) };
        errdefer { unsafe { alloc.free(f); } }

        let ext_cached: ([]u8)? = null;
        if (ext := data.external) {
            ext_cached = try unsafe { alloc.dupe(u8, ext) };
        }
        errdefer {
            if (ec := ext_cached) unsafe { alloc.free(ec); }
        }

        let fs_cached: ([]u8)? = null;
        const expected_sep: u8? = if (isWindows) 1 else null;
        if (data.sep == expected_sep) {
            if (fp := data.fsPath) {
                fs_cached = try unsafe { alloc.dupe(u8, fp) };
            }
        }

        return URI{
            .allocator = alloc,
            .scheme = s,
            .authority = a,
            .path = p,
            .query = q,
            .fragment = f,
            .cached_formatted = ext_cached,
            .cached_fs_path = fs_cached,
        };
    }

    /// Type-guard check mirroring `URI.isUri`.
    pub static fn isUri(components: UriComponents) -> bool {
        return components.scheme.len > 0 || components.path.len > 0 || components.authority.len > 0;
    }

    /// Return a new `URI` with selected components replaced (mirrors `URI#with`).
    pub fn with(change: UriChange) -> !URI {
        const next_scheme = if (change.clearScheme) "" else (change.scheme ?? _.scheme);
        const next_authority = if (change.clearAuthority) "" else (change.authority ?? _.authority);
        const next_path = if (change.clearPath) "" else (change.path ?? _.path);
        const next_query = if (change.clearQuery) "" else (change.query ?? _.query);
        const next_fragment = if (change.clearFragment) "" else (change.fragment ?? _.fragment);
        return URI.init(_.allocator, next_scheme, next_authority, next_path, next_query, next_fragment, false);
    }

    /// Compute and cache the filesystem path for this URI (mirrors `URI#fsPath`).
    pub fn fsPath(*_) -> ![]const u8 {
        if (cached := _.cached_fs_path) {
            return cached;
        }
        const computed = try uriToFsPath(_.allocator, _.*, false);
        _.cached_fs_path = computed;
        return computed;
    }

    /// Return the externalized string representation of this URI (mirrors `URI#toString`).
    pub fn toString(*_, skipEncoding: bool) -> ![]const u8 {
        if (!skipEncoding) {
            if (cached := _.cached_formatted) {
                return cached;
            }
            const computed = try formatUri(_.allocator, _.*, false);
            _.cached_formatted = computed;
            return computed;
        }
        return formatUri(_.allocator, _.*, true);
    }

    /// Return a freshly allocated string representation that the caller owns.
    pub fn toStringOwned(alloc: std.mem.Allocator, skipEncoding: bool) -> ![]u8 {
        return formatUri(alloc, _.*, skipEncoding);
    }

    /// Serialize this URI into a `UriJson` object (mirrors `Uri#toJSON`).
    pub fn toJSON() -> UriJson {
        return UriJson{
            .mid = 1,
            .scheme = _.scheme,
            .authority = _.authority,
            .path = _.path,
            .query = _.query,
            .fragment = _.fragment,
            .external = _.cached_formatted,
            .fsPath = _.cached_fs_path,
            .sep = if (_.cached_fs_path != null && isWindows) 1 else null,
        };
    }

    /// Component-wise equality comparison between two URIs.
    pub fn eql(other: URI) -> bool {
        return std.mem.eql(u8, _.scheme, other.scheme) &&
            std.mem.eql(u8, _.authority, other.authority) &&
            std.mem.eql(u8, _.path, other.path) &&
            std.mem.eql(u8, _.query, other.query) &&
            std.mem.eql(u8, _.fragment, other.fragment);
    }
}

// --- URI path utility namespace (mirrors Utils in vscode-uri, backed by cap:path) ---

pub struct Utils {
    pub static fn joinPath(uri: URI, paths: []const []const u8) -> !URI {
        let segs: std.ArrayListUnmanaged([]const u8) = .empty;
        defer segs.deinit(uri.allocator);
        try segs.append(uri.allocator, uri.path);
        try segs.appendSlice(uri.allocator, paths);
        let buf: [4096]u8 = undefined;
        return uri.with(UriChange{ .path = joinPosix(segs.items, &buf) });
    }

    pub static fn resolvePath(uri: URI, paths: []const []const u8) -> !URI {
        let base_owned: ([]u8)? = null;
        defer if (bo := base_owned) unsafe { uri.allocator.free(bo); }
        let base_path: []const u8 = uri.path;
        let slash_added = false;
        if (base_path.len == 0 || base_path[0] != '/') {
            const prefixed = try std.fmt.allocPrint(uri.allocator, "/{s}", .{base_path});
            base_owned = prefixed;
            base_path = prefixed;
            slash_added = true;
        }
        let segs: std.ArrayListUnmanaged([]const u8) = .empty;
        defer segs.deinit(uri.allocator);
        try segs.append(uri.allocator, base_path);
        try segs.appendSlice(uri.allocator, paths);
        let buf: [4096]u8 = undefined;
        let resolved = resolvePosix(segs.items, &buf);
        if (slash_added && resolved.len > 0 && resolved[0] == '/' && uri.authority.len == 0) {
            resolved = resolved[1..];
        }
        return uri.with(UriChange{ .path = resolved });
    }

    pub static fn dirname(uri: URI) -> !URI {
        if (uri.path.len == 0 || std.mem.eql(u8, uri.path, "/")) return uri.with(UriChange{});
        let dir = PosixPath.dirname(uri.path);
        if (dir.len == 1 && dir[0] == '.') dir = "";
        return uri.with(UriChange{ .path = dir });
    }

    pub static fn basename(uri: URI) -> []const u8 {
        const b = PosixPath.basename(uri.path, null);
        return if (b.len == 1 && b[0] == '/') "" else b;
    }

    pub static fn extname(uri: URI) -> []const u8 {
        return PosixPath.extname(uri.path);
    }
}

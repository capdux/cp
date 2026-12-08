// RFC 3986 URI representation and helpers for LSP document URIs (`lsp-types::Uri`)

const std = @import("std");
import { JsonValue, JsonTag } from "cap:json";

pub err UriError {
    EmptyUri,
    InvalidScheme,
    InvalidPercentEncoding,
    InvalidPath,
    InvalidFileUri,
    OutOfMemory,
}

/// Newtype wrapper around an RFC 3986 URI string, mirroring `lsp_types::Uri`.
/// Supports zero-copy component inspection (`scheme`, `authority`, `path`, `query`, `fragment`),
/// lexical ordering, equality, hashing, file-path conversion, and `cap:json` serialization.
pub struct Uri {
    raw: []const u8 = "",

    pub static fn parse(s: []const u8): Uri! {
        if (s.len == 0) return error.EmptyUri;
        if (!Uri.validate(s)) return error.InvalidScheme;
        return Uri{ raw: s };
    }

    pub static fn fromStr(s: []const u8): Uri! {
        return Uri.parse(s);
    }

    /// Creates a `Uri` without validation (for trusted static literals or already-validated data).
    pub static fn fromUnchecked(s: []const u8): Uri {
        return Uri{ raw: s };
    }

    /// Validates basic RFC 3986 URI syntax: `scheme ":" hier-part [ "?" query ] [ "#" fragment ]`.
    pub static fn validate(s: []const u8): bool {
        if (s.len == 0) return false;
        // Scheme must start with ALPHA
        if (!isAsciiAlpha(s[0])) return false;
        let colon_idx: usize? = null;
        let i: usize = 1;
        while (i < s.len) {
            const c = s[i];
            if (c == ':') {
                colon_idx = i;
                break;
            }
            if (!isSchemeChar(c)) return false;
            i += 1;
        }
        const colon = colon_idx ?? return false;
        if (colon == 0) return false;

        // Validate percent-encoding sequences across the remainder
        let j = colon + 1;
        while (j < s.len) {
            if (s[j] == '%') {
                if (j + 2 >= s.len) return false;
                if (!isHexDigit(s[j + 1]) || !isHexDigit(s[j + 2])) return false;
                j += 3;
            } else if (s[j] <= 0x20 || s[j] == 0x7F) {
                return false;
            } else {
                j += 1;
            }
        }
        return true;
    }

    /// Builds a `file://` URI from an absolute POSIX path, percent-encoding reserved bytes.
    pub static fn fromFilePath(allocator: std.mem.Allocator, file_path: []const u8): Uri! {
        if (file_path.len == 0 || file_path[0] != '/') return error.InvalidPath;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, "file://");
        for (c of file_path) {
            if (isUnreservedOrSlash(c)) {
                try buf.append(allocator, c);
            } else {
                try buf.append(allocator, '%');
                try buf.append(allocator, hexUpper((c >> 4) & 0x0F));
                try buf.append(allocator, hexUpper(c & 0x0F));
            }
        }
        const owned = try buf.toOwnedSlice(allocator);
        return Uri{ raw: owned };
    }

    /// Decodes a `file://` URI back into a POSIX path. Caller owns returned slice.
    pub fn toFilePath(allocator: std.mem.Allocator): ([]u8)! {
        if (!std.mem.eql(u8, _.scheme(), "file")) return error.InvalidFileUri;
        const p = _.path();
        if (p.len == 0) return error.InvalidFileUri;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let i: usize = 0;
        while (i < p.len) {
            if (p[i] == '%') {
                if (i + 2 >= p.len) return error.InvalidPercentEncoding;
                const hi = parseHexNibble(p[i + 1]) ?? return error.InvalidPercentEncoding;
                const lo = parseHexNibble(p[i + 2]) ?? return error.InvalidPercentEncoding;
                try buf.append(allocator, (hi << 4) | lo);
                i += 3;
            } else {
                try buf.append(allocator, p[i]);
                i += 1;
            }
        }
        return buf.toOwnedSlice(allocator);
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn len(): usize {
        return _.raw.len;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    pub fn scheme(): []const u8 {
        let i: usize = 0;
        while (i < _.raw.len) {
            if (_.raw[i] == ':') return _.raw[0..i];
            i += 1;
        }
        return "";
    }

    pub fn authority(): ([]const u8)? {
        const sc = _.scheme();
        if (sc.len == 0 || sc.len + 3 > _.raw.len) return null;
        if (_.raw[sc.len + 1] != '/' || _.raw[sc.len + 2] != '/') return null;
        const start = sc.len + 3;
        let end = start;
        while (end < _.raw.len && _.raw[end] != '/' && _.raw[end] != '?' && _.raw[end] != '#') {
            end += 1;
        }
        return _.raw[start..end];
    }

    pub fn path(): []const u8 {
        const sc = _.scheme();
        if (sc.len == 0 || sc.len + 1 >= _.raw.len) return "";
        let start = sc.len + 1;
        if (start + 1 < _.raw.len && _.raw[start] == '/' && _.raw[start + 1] == '/') {
            start += 2;
            while (start < _.raw.len && _.raw[start] != '/' && _.raw[start] != '?' && _.raw[start] != '#') {
                start += 1;
            }
        }
        let end = start;
        while (end < _.raw.len && _.raw[end] != '?' && _.raw[end] != '#') {
            end += 1;
        }
        return _.raw[start..end];
    }

    pub fn query(): ([]const u8)? {
        let i: usize = 0;
        while (i < _.raw.len && _.raw[i] != '?' && _.raw[i] != '#') {
            i += 1;
        }
        if (i >= _.raw.len || _.raw[i] != '?') return null;
        const start = i + 1;
        let end = start;
        while (end < _.raw.len && _.raw[end] != '#') {
            end += 1;
        }
        return _.raw[start..end];
    }

    pub fn fragment(): ([]const u8)? {
        let i: usize = 0;
        while (i < _.raw.len && _.raw[i] != '#') {
            i += 1;
        }
        if (i >= _.raw.len) return null;
        return _.raw[i + 1.._.raw.len];
    }

    pub fn eql(other: Uri): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn cmp(other: Uri): std.math.Order {
        return std.mem.order(u8, _.raw, other.raw);
    }

    pub fn hash(): u64 {
        return std.hash.Wyhash.hash(0, _.raw);
    }

    pub fn toJson(): JsonValue {
        return JsonValue{ tag: .String, str_val: _.raw };
    }

    pub static fn fromJson(val: JsonValue): Uri! {
        const s = val.asString() ?? return error.InvalidScheme;
        return Uri.parse(s);
    }
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isSchemeChar(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '+' || c == '-' || c == '.';
}

fn isHexDigit(c: u8): bool {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn isUnreservedOrSlash(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/' || c == ':';
}

fn hexUpper(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'A' + (nibble - 10);
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

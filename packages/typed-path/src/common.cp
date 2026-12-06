// packages/typed-path/src/common.cp — Shared constants, errors, and ASCII/filename utilities
// Mirrors upstream `src/common/errors.rs`, `src/unix/constants.rs`, `src/windows/constants.rs`.

// ============================================================================
// 1. Platform Constants
// ============================================================================

/// The primary separator of path components for Unix platforms.
pub const UNIX_SEPARATOR: u8 = '/';
/// The primary separator string for Unix platforms.
pub const UNIX_SEPARATOR_STR: string = "/";

/// The primary separator of path components for Windows platforms.
pub const WINDOWS_SEPARATOR: u8 = '\\';
/// The primary separator string for Windows platforms.
pub const WINDOWS_SEPARATOR_STR: string = "\\";

/// The alternate separator of path components for Windows platforms.
pub const WINDOWS_ALT_SEPARATOR: u8 = '/';
/// The alternate separator string for Windows platforms.
pub const WINDOWS_ALT_SEPARATOR_STR: string = "/";

/// Path component value representing the parent directory (`".."`).
pub const PARENT_DIR_STR: string = "..";
/// Path component value representing the current directory (`"."`).
pub const CURRENT_DIR_STR: string = ".";

/// Maximum inline capacity for `UnixPathBuf` / `WindowsPathBuf` / `Utf8TypedPathBuf`.
pub const PATH_BUF_CAP: usize = 1024;

/// Bytes disallowed in Unix file or directory names (`'/'`, `'\0'`).
pub const UNIX_DISALLOWED_BYTES: [2]u8 = ['/', 0];

/// Bytes disallowed in Windows file or directory names.
pub const WINDOWS_DISALLOWED_BYTES: [10]u8 = ['\\', '/', ':', '?', '*', '"', '>', '<', '|', 0];

/// Encoding discriminant for `Utf8TypedPath` / `Utf8TypedPathBuf`.
pub enum PathEncoding {
    Unix,
    Windows,
}

// ============================================================================
// 2. Error Types (src/common/errors.rs)
// ============================================================================

/// Error returned when `stripPrefix` cannot match the given base prefix.
pub struct StripPrefixError {
    pub message: string = "prefix not found";
}

/// Error returned when a path operation violates checked safety criteria.
pub enum CheckedPathError {
    /// No error.
    None,
    /// A normal component contains invalid characters or reserved names for the encoding.
    InvalidFilename,
    /// A parent directory (`..`) component would escape the base path.
    PathEscape,
    /// A prefix component appeared after the start of the path.
    UnexpectedPrefix,
    /// A root directory component appeared after the start of the path.
    UnexpectedRoot,
    /// Output buffer did not have enough capacity.
    BufferTooSmall,
}

/// Human-readable message for `CheckedPathError`.
pub fn checkedPathErrorMessage(err: CheckedPathError): string {
    if (err == CheckedPathError.None) return "ok";
    if (err == CheckedPathError.InvalidFilename) return "path contains invalid filename";
    if (err == CheckedPathError.PathEscape) return "path attempts to escape original path";
    if (err == CheckedPathError.UnexpectedPrefix) return "path contains unexpected prefix";
    if (err == CheckedPathError.UnexpectedRoot) return "path contains unexpected root";
    return "output buffer too small";
}

/// Result returned by checked path operations (`joinChecked`, `pushChecked`).
pub struct CheckedPathResult {
    pub path: string = "";
    pub err: CheckedPathError = CheckedPathError.None;

    pub fn isOk(): bool {
        return _.err == CheckedPathError.None;
    }

    pub fn isErr(): bool {
        return _.err != CheckedPathError.None;
    }
}

// ============================================================================
// 3. Shared Byte / Filename Utilities
// ============================================================================

/// Exact byte-slice equality.
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// ASCII case-insensitive uppercase conversion.
pub fn toAsciiUpper(c: u8): u8 {
    if (c >= 'a' && c <= 'z') {
        return c - ('a' - 'A');
    }
    return c;
}

/// Returns `true` if `c` is an ASCII letter (`A-Z` or `a-z`).
pub fn isAsciiAlphabetic(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

/// ASCII case-insensitive byte-slice equality.
pub fn bytesEqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiUpper(a[i]) != toAsciiUpper(b[i])) return false;
        i += 1;
    }
    return true;
}

/// Returns `true` if `b` is the Unix separator `'/'`.
pub fn isUnixSep(b: u8): bool {
    return b == UNIX_SEPARATOR;
}

/// Returns `true` if `b` is a Windows separator (`'\\'` or `'/'`).
pub fn isWindowsSep(b: u8): bool {
    return b == WINDOWS_SEPARATOR || b == WINDOWS_ALT_SEPARATOR;
}

/// Returns `true` if `name` is a valid Unix filename (non-empty, no `'/'` or `'\0'`).
pub fn isValidUnixFilename(name: string): bool {
    if (name.len == 0) return false;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == '/' || c == 0) return false;
        i += 1;
    }
    return true;
}

/// Returns `true` if `name` matches a Windows reserved device name
/// (`CON`, `PRN`, `AUX`, `NUL`, `COM0`..`COM9`, `LPT0`..`LPT9`), case-insensitively.
pub fn isWindowsReservedDeviceName(name: string): bool {
    // Strip optional extension (e.g. "CON.txt" is also reserved on Windows)
    let stem = name;
    let i: usize = 0;
    while (i < name.len) {
        if (name[i] == '.') {
            stem = name[0..i];
            break;
        }
        i += 1;
    }
    if (stem.len == 3) {
        if (bytesEqIgnoreAsciiCase(stem, "CON")) return true;
        if (bytesEqIgnoreAsciiCase(stem, "PRN")) return true;
        if (bytesEqIgnoreAsciiCase(stem, "AUX")) return true;
        if (bytesEqIgnoreAsciiCase(stem, "NUL")) return true;
        return false;
    }
    if (stem.len == 4) {
        const last = stem[3];
        if (last >= '0' && last <= '9') {
            const pfx = stem[0..3];
            if (bytesEqIgnoreAsciiCase(pfx, "COM")) return true;
            if (bytesEqIgnoreAsciiCase(pfx, "LPT")) return true;
        }
    }
    return false;
}

/// Returns `true` if `name` is a valid Windows filename:
/// - non-empty
/// - no control chars `< 0x20` or disallowed characters (`\/:*?"<>|\0`)
/// - does not end with trailing space `' '` or dot `'.'`
/// - not a reserved device name (`CON`, `PRN`, `AUX`, `NUL`, `COM0-9`, `LPT0-9`).
pub fn isValidWindowsFilename(name: string): bool {
    if (name.len == 0) return false;
    const last = name[name.len - 1];
    if (last == ' ' || last == '.') return false;

    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c < 0x20) return false;
        let k: usize = 0;
        while (k < 10) {
            if (c == WINDOWS_DISALLOWED_BYTES[k]) return false;
            k += 1;
        }
        i += 1;
    }
    if (isWindowsReservedDeviceName(name)) return false;
    return true;
}

/// Result of splitting a filename into `(stem, extension)` around the last `'.'`.
pub struct StemExt {
    pub stem: string = "";
    pub ext: string? = null;
}

/// Splits a filename into stem and optional extension using Rust `std::path::Path` rules:
/// - `".bashrc"` -> stem `".bashrc"`, ext `null`
/// - `"foo.tar.gz"` -> stem `"foo.tar"`, ext `"gz"`
/// - `"foo."` -> stem `"foo"`, ext `""`
/// - `"foo"` -> stem `"foo"`, ext `null`
pub fn splitFileStemExt(file_name: string): StemExt {
    if (file_name.len == 0) {
        return StemExt { stem: "", ext: null };
    }
    let i = file_name.len;
    while (i > 0) {
        i -= 1;
        if (file_name[i] == '.') {
            if (i == 0) {
                return StemExt { stem: file_name, ext: null };
            }
            return StemExt {
                stem: file_name[0..i],
                ext: file_name[i + 1..],
            };
        }
    }
    return StemExt { stem: file_name, ext: null };
}

/// Extracts `filePrefix` (portion before the *first* non-leading `'.'`).
/// - `"foo.tar.gz"` -> `"foo"`
/// - `".foo.tar.gz"` -> `".foo"`
/// - `".bashrc"` -> `".bashrc"`
pub fn extractFilePrefix(file_name: string): string {
    if (file_name.len == 0) return "";
    let i: usize = 1;
    while (i < file_name.len) {
        if (file_name[i] == '.') {
            return file_name[0..i];
        }
        i += 1;
    }
    return file_name;
}

/// Safely appends `src` into `out[pos..]`, returning the new offset or `null` if full.
pub fn appendSlice(out: []u8, pos: usize, src: []const u8): usize? {
    if (pos + src.len > out.len) {
        return null;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[pos + i] = src[i];
        i += 1;
    }
    return pos + src.len;
}

/// Safely appends a single byte `b` into `out[pos..]`.
pub fn appendByte(out: []u8, pos: usize, b: u8): usize? {
    if (pos >= out.len) {
        return null;
    }
    out[pos] = b;
    return pos + 1;
}

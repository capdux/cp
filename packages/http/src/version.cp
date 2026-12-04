// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::version — HTTP protocol version (`Version`)
// 1:1 parity port of crates.io `http` v1.5.0 `src/version.rs`.

const FEATURE_STD: bool = true;

/// Internal representation of supported HTTP protocol versions.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum HttpVersionKind {
    /// `HTTP/0.9`
    Http09,
    /// `HTTP/1.0`
    Http10,
    /// `HTTP/1.1`
    Http11,
    /// `HTTP/2.0`
    H2,
    /// `HTTP/3.0`
    H3,
}

/// Represents a version of the HTTP spec.
///
/// The `Version` type contains constants that represent the various versions
/// of the HTTP protocol (`HTTP/0.9`, `HTTP/1.0`, `HTTP/1.1`, `HTTP/2.0`,
/// `HTTP/3.0`).
///
/// # Examples
///
/// ```
/// const http11 = Version.HTTP_11;
/// const http2 = Version.HTTP_2;
/// // http11 != http2
/// ```
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct Version {
    /// Underlying HTTP version discriminant.
    pub kind: HttpVersionKind,

    /// `HTTP/0.9`
    pub const HTTP_09: Version = Version { kind: HttpVersionKind.Http09 };

    /// `HTTP/1.0`
    pub const HTTP_10: Version = Version { kind: HttpVersionKind.Http10 };

    /// `HTTP/1.1`
    pub const HTTP_11: Version = Version { kind: HttpVersionKind.Http11 };

    /// `HTTP/2.0`
    pub const HTTP_2: Version = Version { kind: HttpVersionKind.H2 };

    /// `HTTP/3.0`
    pub const HTTP_3: Version = Version { kind: HttpVersionKind.H3 };

    /// Return the default HTTP version (`HTTP/1.1`).
    pub static fn default(): Version {
        return Version.HTTP_11;
    }

    /// Parse a version from an ASCII string (case-insensitive).
    /// Supports `HTTP/0.9`, `HTTP/1.0`, `HTTP/1.1`, `HTTP/2.0`, `HTTP/2`,
    /// `HTTP/3.0`, and `HTTP/3`.
    pub static fn fromStr(s: string): Version? {
        if (verEqAscii(s, "HTTP/0.9")) { return Version.HTTP_09; }
        if (verEqAscii(s, "HTTP/1.0")) { return Version.HTTP_10; }
        if (verEqAscii(s, "HTTP/1.1")) { return Version.HTTP_11; }
        if (verEqAscii(s, "HTTP/2.0") || verEqAscii(s, "HTTP/2")) { return Version.HTTP_2; }
        if (verEqAscii(s, "HTTP/3.0") || verEqAscii(s, "HTTP/3")) { return Version.HTTP_3; }
        return null;
    }

    /// Return the canonical string representation of this HTTP version
    /// (mirroring `fmt::Debug for Version`).
    pub fn asStr(): string {
        match (_.kind) {
            HttpVersionKind.Http09 => return "HTTP/0.9",
            HttpVersionKind.Http10 => return "HTTP/1.0",
            HttpVersionKind.Http11 => return "HTTP/1.1",
            HttpVersionKind.H2 => return "HTTP/2.0",
            HttpVersionKind.H3 => return "HTTP/3.0",
        }
    }

    /// Format this `Version` into a caller-provided buffer (mirroring `fmt::Debug`).
    /// Returns the number of bytes written.
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        const s = _.asStr();
        const n = if (s.len < out.len) s.len else out.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = s[i];
        }
        return n;
    }

    /// Return numeric rank for total ordering (`0..=4`).
    pub fn rank(): u8 {
        match (_.kind) {
            HttpVersionKind.Http09 => return 0 as u8,
            HttpVersionKind.Http10 => return 1 as u8,
            HttpVersionKind.Http11 => return 2 as u8,
            HttpVersionKind.H2 => return 3 as u8,
            HttpVersionKind.H3 => return 4 as u8,
        }
    }

    /// Compare two `Version` values (`-1` if less, `0` if equal, `1` if greater).
    pub fn cmp(other: Version): i8 {
        const a = _.rank();
        const b = other.rank();
        if (a < b) { return -1 as i8; }
        if (a > b) { return 1 as i8; }
        return 0 as i8;
    }

    /// Return `true` if two `Version` values are equal.
    pub fn eq(other: Version): bool {
        return _.rank() == other.rank();
    }

    /// Compute a 64-bit FNV-1a hash of this `Version`.
    pub fn hashValue(): u64 {
        let h: u64 = 14695981039346656037 as u64;
        h = (h ^ (_.rank() as u64)) *% (1099511628211 as u64);
        return h;
    }

    /// Return `true` if this version is `HTTP/0.9`.
    pub fn isHttp09(): bool {
        return _.rank() == (0 as u8);
    }

    /// Return `true` if this version is `HTTP/1.0`.
    pub fn isHttp10(): bool {
        return _.rank() == (1 as u8);
    }

    /// Return `true` if this version is `HTTP/1.1`.
    pub fn isHttp11(): bool {
        return _.rank() == (2 as u8);
    }

    /// Return `true` if this version is `HTTP/2.0`.
    pub fn isHttp2(): bool {
        return _.rank() == (3 as u8);
    }

    /// Return `true` if this version is `HTTP/3.0`.
    pub fn isHttp3(): bool {
        return _.rank() == (4 as u8);
    }

    /// Return the major protocol number (`0`, `1`, `2`, or `3`).
    pub fn major(): u8 {
        match (_.kind) {
            HttpVersionKind.Http09 => return 0 as u8,
            HttpVersionKind.Http10 => return 1 as u8,
            HttpVersionKind.Http11 => return 1 as u8,
            HttpVersionKind.H2 => return 2 as u8,
            HttpVersionKind.H3 => return 3 as u8,
        }
    }

    /// Return the minor protocol number (`9`, `0`, `1`, `0`, or `0`).
    pub fn minor(): u8 {
        match (_.kind) {
            HttpVersionKind.Http09 => return 9 as u8,
            HttpVersionKind.Http10 => return 0 as u8,
            HttpVersionKind.Http11 => return 1 as u8,
            HttpVersionKind.H2 => return 0 as u8,
            HttpVersionKind.H3 => return 0 as u8,
        }
    }
}

/// ASCII case-insensitive equality helper for HTTP version parsing.
fn verEqAscii(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= (0x41 as u8) && ca <= (0x5A as u8)) {
            ca = ca + (32 as u8);
        }
        if (cb >= (0x41 as u8) && cb <= (0x5A as u8)) {
            cb = cb + (32 as u8);
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

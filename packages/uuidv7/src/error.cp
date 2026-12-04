// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Error types and lightweight diagnostic parser errors for UUID operations.

const FEATURE_STD: bool = true;
const FEATURE_TEST: bool = true;

/// Discriminant tag identifying the specific [`ErrorKind`] variant.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorKindTag: u8 {
    /// Invalid character in the [`Uuid`] string.
    ParseChar = 0,
    /// A byte array didn't contain 16 bytes.
    ParseByteLength = 1,
    /// A hyphenated [`Uuid`] didn't contain 5 groups.
    ParseGroupCount = 2,
    /// A hyphenated [`Uuid`] had a group that wasn't the right length.
    ParseGroupLength = 3,
    /// The input was not a valid UTF-8 string.
    ParseInvalidUTF8 = 4,
    /// The input has an invalid length.
    ParseLength = 5,
    /// Some other parsing error occurred.
    ParseOther = 6,
    /// The UUID is nil.
    Nil = 7,
    /// A system time was invalid.
    InvalidSystemTime = 8,
}

/// Detailed error category mirroring Rust `uuid::error::ErrorKind`.
///
/// Carries the discriminant [`tag`] alongside structured diagnostic payload fields
/// for character, byte-length, group-count, group-length, and message errors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ErrorKind {
    /// Variant discriminant.
    pub tag: ErrorKindTag,
    /// Offending Unicode scalar value (for `ParseChar`).
    pub character: u32,
    /// Byte index in the input where the error was detected.
    pub index: usize,
    /// Observed length in bytes or characters (for `ParseByteLength`, `ParseLength`, `ParseGroupLength`).
    pub len: usize,
    /// Observed hyphen-separated group count (for `ParseGroupCount`).
    pub count: usize,
    /// Zero-based group index (0..5) for `ParseGroupLength`.
    pub group: usize,
    /// Static message payload for `ParseOther` and `InvalidSystemTime`.
    pub message: string,

    /// Constructs a `ParseChar` error kind.
    pub static fn parseChar(character: u32, index: usize): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseChar,
            character: character,
            index: index,
            len: 0,
            count: 0,
            group: 0,
            message: "",
        };
    }

    /// Constructs a `ParseByteLength` error kind.
    pub static fn parseByteLength(len: usize): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseByteLength,
            character: 0,
            index: 0,
            len: len,
            count: 0,
            group: 0,
            message: "",
        };
    }

    /// Constructs a `ParseGroupCount` error kind.
    pub static fn parseGroupCount(count: usize): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseGroupCount,
            character: 0,
            index: 0,
            len: 0,
            count: count,
            group: 0,
            message: "",
        };
    }

    /// Constructs a `ParseGroupLength` error kind.
    pub static fn parseGroupLength(group: usize, len: usize, index: usize): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseGroupLength,
            character: 0,
            index: index,
            len: len,
            count: 0,
            group: group,
            message: "",
        };
    }

    /// Constructs a `ParseInvalidUTF8` error kind.
    pub static fn parseInvalidUtf8(): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseInvalidUTF8,
            character: 0,
            index: 0,
            len: 0,
            count: 0,
            group: 0,
            message: "",
        };
    }

    /// Constructs a `ParseLength` error kind.
    pub static fn parseLength(len: usize): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseLength,
            character: 0,
            index: 0,
            len: len,
            count: 0,
            group: 0,
            message: "",
        };
    }

    /// Constructs a `ParseOther` error kind.
    pub static fn parseOther(msg: string): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.ParseOther,
            character: 0,
            index: 0,
            len: 0,
            count: 0,
            group: 0,
            message: msg,
        };
    }

    /// Constructs a `Nil` error kind.
    pub static fn nilErr(): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.Nil,
            character: 0,
            index: 0,
            len: 0,
            count: 0,
            group: 0,
            message: "",
        };
    }

    /// Constructs an `InvalidSystemTime` error kind.
    @cfg(FEATURE_STD)
    pub static fn invalidSystemTime(msg: string): ErrorKind {
        return ErrorKind {
            tag: ErrorKindTag.InvalidSystemTime,
            character: 0,
            index: 0,
            len: 0,
            count: 0,
            group: 0,
            message: msg,
        };
    }

    /// Returns true if two `ErrorKind` values are structurally equal.
    pub fn equals(other: ErrorKind): bool {
        if (_.tag != other.tag) {
            return false;
        }
        return switch (_.tag) {
            .ParseChar => _.character == other.character && _.index == other.index,
            .ParseByteLength => _.len == other.len,
            .ParseGroupCount => _.count == other.count,
            .ParseGroupLength => _.group == other.group && _.len == other.len && _.index == other.index,
            .ParseInvalidUTF8 => true,
            .ParseLength => _.len == other.len,
            .ParseOther => strEq(_.message, other.message),
            .Nil => true,
            .InvalidSystemTime => strEq(_.message, other.message),
        };
    }
}

/// A general error that can occur when working with UUIDs.
///
/// Mirrors Rust `uuid::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UuidError {
    /// Underlying structured error kind.
    pub kind: ErrorKind,

    /// Wraps an [`ErrorKind`] into a [`UuidError`].
    pub static fn fromKind(kind: ErrorKind): UuidError {
        return UuidError { kind: kind };
    }

    /// Creates a `ParseChar` error.
    pub static fn parseChar(character: u32, index: usize): UuidError {
        return UuidError { kind: ErrorKind.parseChar(character, index) };
    }

    /// Creates a `ParseByteLength` error.
    pub static fn parseByteLength(len: usize): UuidError {
        return UuidError { kind: ErrorKind.parseByteLength(len) };
    }

    /// Creates a `ParseGroupCount` error.
    pub static fn parseGroupCount(count: usize): UuidError {
        return UuidError { kind: ErrorKind.parseGroupCount(count) };
    }

    /// Creates a `ParseGroupLength` error.
    pub static fn parseGroupLength(group: usize, len: usize, index: usize): UuidError {
        return UuidError { kind: ErrorKind.parseGroupLength(group, len, index) };
    }

    /// Creates a `ParseInvalidUTF8` error.
    pub static fn parseInvalidUtf8(): UuidError {
        return UuidError { kind: ErrorKind.parseInvalidUtf8() };
    }

    /// Creates a `ParseLength` error.
    pub static fn parseLength(len: usize): UuidError {
        return UuidError { kind: ErrorKind.parseLength(len) };
    }

    /// Creates a `ParseOther` error.
    pub static fn parseOther(msg: string): UuidError {
        return UuidError { kind: ErrorKind.parseOther(msg) };
    }

    /// Creates a `Nil` error.
    pub static fn nilErr(): UuidError {
        return UuidError { kind: ErrorKind.nilErr() };
    }

    /// Creates an `InvalidSystemTime` error.
    @cfg(FEATURE_STD)
    pub static fn invalidSystemTime(msg: string): UuidError {
        return UuidError { kind: ErrorKind.invalidSystemTime(msg) };
    }

    /// Returns true if two `UuidError` values are equal.
    pub fn equals(other: UuidError): bool {
        return _.kind.equals(other.kind);
    }

    /// Formats the human-readable diagnostic display message into `out`,
    /// mirroring Rust's `impl fmt::Display for Error`.
    ///
    /// Returns the number of bytes written into `out`.
    pub fn formatDisplay(out: []u8): usize {
        let pos: usize = 0;
        switch (_.kind.tag) {
            .ParseChar => {
                pos = appendBytes(out, pos, "invalid character: found `");
                pos = appendUtf8Codepoint(out, pos, _.kind.character);
                pos = appendBytes(out, pos, "` at ");
                pos = appendUsize(out, pos, _.kind.index);
            },
            .ParseByteLength => {
                pos = appendBytes(out, pos, "invalid length: expected 16 bytes, found ");
                pos = appendUsize(out, pos, _.kind.len);
            },
            .ParseGroupCount => {
                pos = appendBytes(out, pos, "invalid group count: expected 5, found ");
                pos = appendUsize(out, pos, _.kind.count);
            },
            .ParseGroupLength => {
                const expected_groups: [5]usize = [8, 4, 4, 4, 12];
                const expected: usize = if (_.kind.group < 5) expected_groups[_.kind.group] else 0;
                pos = appendBytes(out, pos, "invalid group length in group ");
                pos = appendUsize(out, pos, _.kind.group);
                pos = appendBytes(out, pos, ": expected ");
                pos = appendUsize(out, pos, expected);
                pos = appendBytes(out, pos, ", found ");
                pos = appendUsize(out, pos, _.kind.len);
            },
            .ParseInvalidUTF8 => {
                pos = appendBytes(out, pos, "non-UTF8 input");
            },
            .Nil => {
                pos = appendBytes(out, pos, "the UUID is nil");
            },
            .ParseLength => {
                pos = appendBytes(out, pos, "invalid length: found ");
                pos = appendUsize(out, pos, _.kind.len);
            },
            .ParseOther => {
                pos = appendBytes(out, pos, _.kind.message);
            },
            .InvalidSystemTime => {
                pos = appendBytes(out, pos, "the system timestamp is invalid: ");
                pos = appendBytes(out, pos, _.kind.message);
            },
        }
        return pos;
    }
}

/// Official Rust `uuid::Error` type alias.
pub type Error = UuidError;

/// Requested UUID string format for diagnostic error reporting.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RequestedUuid: u8 {
    /// Any supported UUID format (simple, hyphenated, braced, or URN).
    Any = 0,
    /// 32-character simple hex format.
    Simple = 1,
    /// 36-character hyphenated format.
    Hyphenated = 2,
    /// 38-character braced `{...}` format.
    Braced = 3,
    /// 45-character `urn:uuid:...` format.
    Urn = 4,
}

/// A string that is guaranteed to fail to parse to a [`Uuid`].
///
/// This type acts as a lightweight error indicator, suggesting
/// that the string cannot be parsed but offering no error
/// details. To get details, use [`InvalidUuid.intoErr`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidUuid {
    /// Raw input byte slice that failed to parse.
    pub bytes: []const u8,
    /// The UUID format that was requested by the parser.
    pub requested: RequestedUuid,

    /// Constructs a new lightweight [`InvalidUuid`] error wrapper.
    pub static fn init(bytes: []const u8, requested: RequestedUuid): InvalidUuid {
        return InvalidUuid {
            bytes: bytes,
            requested: requested,
        };
    }

    /// Converts the lightweight error type into detailed diagnostics.
    pub fn intoErr(): UuidError {
        if (_.bytes.len == 0 || _.bytes.len > 45) {
            // Don't waste time looking at strings that may be enormous
            return UuidError.parseLength(_.bytes.len);
        }

        // Check whether or not the input was ever actually a valid UTF-8 string
        if (!isValidUtf8(_.bytes)) {
            return UuidError.parseInvalidUtf8();
        }

        let start: usize = 0;
        let end: usize = _.bytes.len;
        let format: RequestedUuid = _.requested;

        if ((_.requested == RequestedUuid.Any || _.requested == RequestedUuid.Braced)
            && _.bytes.len >= 2
            && _.bytes[0] == 123
            && _.bytes[_.bytes.len - 1] == 125)
        {
            start = 1;
            end = _.bytes.len - 1;
            format = RequestedUuid.Braced;
        } else if (_.requested == RequestedUuid.Braced) {
            if (_.bytes[0] != 123) {
                const first = decodeUtf8CharAt(_.bytes, 0);
                return UuidError.parseChar(first.cp, 0);
            } else {
                const last = decodeLastUtf8Char(_.bytes);
                return UuidError.parseChar(last.cp, last.index);
            }
        } else if ((_.requested == RequestedUuid.Any || _.requested == RequestedUuid.Urn)
            && _.bytes.len >= 9
            && eqIgnoreAsciiCase(_.bytes[0..9], "urn:uuid:"))
        {
            start = 9;
            end = _.bytes.len;
            format = RequestedUuid.Urn;
        } else if (_.requested == RequestedUuid.Urn) {
            const first = decodeUtf8CharAt(_.bytes, 0);
            return UuidError.parseChar(first.cp, 0);
        }

        let hyphen_count: usize = 0;
        let group_bounds: [4]usize = [0, 0, 0, 0];

        let rel: usize = 0;
        const span_len: usize = end - start;
        while (rel < span_len) {
            const abs_idx: usize = start + rel;
            const decoded = decodeUtf8CharAt(_.bytes, abs_idx);
            const ch: u32 = decoded.cp;

            if (isAsciiHexDigit(ch)) {
                rel += decoded.width;
                continue;
            }
            if (ch == 45) {
                if (format == RequestedUuid.Simple) {
                    return UuidError.parseChar(45, abs_idx);
                }
                if (format == RequestedUuid.Any) {
                    format = RequestedUuid.Hyphenated;
                }
                if (hyphen_count < 4) {
                    group_bounds[hyphen_count] = rel;
                }
                hyphen_count += 1;
                rel += decoded.width;
                continue;
            }
            return UuidError.parseChar(ch, abs_idx);
        }

        if (format == RequestedUuid.Any || format == RequestedUuid.Simple) {
            // Tried and failed to parse a simple UUID; all characters were valid hex,
            // so the length must be invalid.
            return UuidError.parseLength(_.bytes.len);
        } else if (hyphen_count != 4) {
            // Tried to parse a hyphenated variant, but there weren't 5 groups (4 hyphens).
            return UuidError.parseGroupCount(hyphen_count + 1);
        } else {
            // There are 5 groups; one of them has an incorrect length.
            const block_starts: [5]usize = [0, 9, 14, 19, 24];
            let i: usize = 0;
            while (i < 4) {
                if (group_bounds[i] != block_starts[i + 1] - 1) {
                    return UuidError.parseGroupLength(
                        i,
                        group_bounds[i] - block_starts[i],
                        start + block_starts[i] + 1,
                    );
                }
                i += 1;
            }

            // The last group must be too short or too long.
            return UuidError.parseGroupLength(
                4,
                span_len - block_starts[4],
                start + block_starts[4] + 1,
            );
        }
    }
}

/// Decoded UTF-8 scalar value and byte length.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct Utf8Char {
    cp: u32,
    width: usize,
    index: usize,
}

/// Returns true if `c` is an ASCII hexadecimal digit (`0-9`, `a-f`, `A-F`).
pub fn isAsciiHexDigit(c: u32): bool {
    return (c >= 48 && c <= 57) || (c >= 65 && c <= 70) || (c >= 97 && c <= 102);
}

/// Case-insensitive ASCII byte comparison of `a` and `b`.
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        let ca: u8 = a[i];
        let cb: u8 = b[i];
        if (ca >= 65 && ca <= 90) {
            ca = ca + 32;
        }
        if (cb >= 65 && cb <= 90) {
            cb = cb + 32;
        }
        if (ca != cb) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validates that `bytes` is well-formed UTF-8 per RFC 3629.
pub fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        const b0: u8 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= bytes.len) {
                return false;
            }
            const b1: u8 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) {
                return false;
            }
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= bytes.len) {
                return false;
            }
            const b1: u8 = bytes[i + 1];
            const b2: u8 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) {
                return false;
            }
            if (b0 == 0xE0 && b1 < 0xA0) {
                return false;
            }
            if (b0 == 0xED && b1 >= 0xA0) {
                return false;
            }
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= bytes.len) {
                return false;
            }
            const b1: u8 = bytes[i + 1];
            const b2: u8 = bytes[i + 2];
            const b3: u8 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
                return false;
            }
            if (b0 == 0xF0 && b1 < 0x90) {
                return false;
            }
            if (b0 == 0xF4 && b1 >= 0x90) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// Decodes a single UTF-8 scalar value starting at `offset` in a validated UTF-8 slice.
fn decodeUtf8CharAt(bytes: []const u8, offset: usize): Utf8Char {
    const b0: u8 = bytes[offset];
    if (b0 < 0x80) {
        return Utf8Char { cp: b0 as u32, width: 1, index: offset };
    }
    if (b0 < 0xE0 && offset + 1 < bytes.len) {
        const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((bytes[offset + 1] & 0x3F) as u32);
        return Utf8Char { cp: cp, width: 2, index: offset };
    }
    if (b0 < 0xF0 && offset + 2 < bytes.len) {
        const cp: u32 = (((b0 & 0x0F) as u32) << 12)
            | (((bytes[offset + 1] & 0x3F) as u32) << 6)
            | ((bytes[offset + 2] & 0x3F) as u32);
        return Utf8Char { cp: cp, width: 3, index: offset };
    }
    if (offset + 3 < bytes.len) {
        const cp: u32 = (((b0 & 0x07) as u32) << 18)
            | (((bytes[offset + 1] & 0x3F) as u32) << 12)
            | (((bytes[offset + 2] & 0x3F) as u32) << 6)
            | ((bytes[offset + 3] & 0x3F) as u32);
        return Utf8Char { cp: cp, width: 4, index: offset };
    }
    return Utf8Char { cp: b0 as u32, width: 1, index: offset };
}

/// Decodes the final UTF-8 scalar value in a non-empty validated UTF-8 slice.
fn decodeLastUtf8Char(bytes: []const u8): Utf8Char {
    let idx: usize = bytes.len - 1;
    while (idx > 0 && (bytes[idx] & 0xC0) == 0x80) {
        idx -= 1;
    }
    return decodeUtf8CharAt(bytes, idx);
}

/// Compares two byte strings for exact equality.
pub fn strEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Appends `src` into `dst` starting at `pos`, clamping at `dst.len`.
fn appendBytes(dst: []u8, pos: usize, src: []const u8): usize {
    let p: usize = pos;
    let i: usize = 0;
    while (i < src.len && p < dst.len) {
        dst[p] = src[i];
        p += 1;
        i += 1;
    }
    return p;
}

/// Encodes a Unicode scalar value `cp` as UTF-8 into `dst` at `pos`.
fn appendUtf8Codepoint(dst: []u8, pos: usize, cp: u32): usize {
    let p: usize = pos;
    if (cp < 0x80) {
        if (p < dst.len) {
            dst[p] = cp as u8;
            p += 1;
        }
    } else if (cp < 0x800) {
        if (p + 1 < dst.len) {
            dst[p] = (0xC0 | ((cp >> 6) & 0x1F)) as u8;
            dst[p + 1] = (0x80 | (cp & 0x3F)) as u8;
            p += 2;
        }
    } else if (cp < 0x10000) {
        if (p + 2 < dst.len) {
            dst[p] = (0xE0 | ((cp >> 12) & 0x0F)) as u8;
            dst[p + 1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
            dst[p + 2] = (0x80 | (cp & 0x3F)) as u8;
            p += 3;
        }
    } else {
        if (p + 3 < dst.len) {
            dst[p] = (0xF0 | ((cp >> 18) & 0x07)) as u8;
            dst[p + 1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
            dst[p + 2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
            dst[p + 3] = (0x80 | (cp & 0x3F)) as u8;
            p += 4;
        }
    }
    return p;
}

/// Appends decimal representation of `val` into `dst` at `pos`.
fn appendUsize(dst: []u8, pos: usize, val: usize): usize {
    let tmp: [24]u8 = [
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let n: usize = 0;
    let v: usize = val;
    if (v == 0) {
        tmp[0] = 48;
        n = 1;
    } else {
        while (v > 0 && n < 24) {
            tmp[n] = (48 + (v % 10)) as u8;
            v = v / 10;
            n += 1;
        }
    }
    let p: usize = pos;
    let i: usize = n;
    while (i > 0 && p < dst.len) {
        i -= 1;
        dst[p] = tmp[i];
        p += 1;
    }
    return p;
}

/// Self-test suite verifying error classification and display formatting.
@cfg(FEATURE_TEST)
pub fn runErrorSelfTests(): bool {
    let buf: [128]u8 = undefined;

    const e_len = UuidError.parseByteLength(12);
    const n_len = e_len.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_len], "invalid length: expected 16 bytes, found 12")) {
        return false;
    }

    const e_nil = UuidError.nilErr();
    const n_nil = e_nil.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_nil], "the UUID is nil")) {
        return false;
    }

    const e_utf8 = UuidError.parseInvalidUtf8();
    const n_utf8 = e_utf8.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_utf8], "non-UTF8 input")) {
        return false;
    }

    const e_grp = UuidError.parseGroupLength(3, 3, 20);
    const n_grp = e_grp.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_grp], "invalid group length in group 3: expected 4, found 3")) {
        return false;
    }

    const e_cnt = UuidError.parseGroupCount(2);
    const n_cnt = e_cnt.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_cnt], "invalid group count: expected 5, found 2")) {
        return false;
    }

    const e_ch = UuidError.parseChar(71, 20);
    const n_ch = e_ch.formatDisplay(buf[0..128]);
    if (!strEq(buf[0..n_ch], "invalid character: found `G` at 20")) {
        return false;
    }

    const inv_empty = InvalidUuid.init("", RequestedUuid.Any).intoErr();
    if (!inv_empty.equals(UuidError.parseLength(0))) {
        return false;
    }

    const inv_braced = InvalidUuid.init("{}", RequestedUuid.Any).intoErr();
    if (!inv_braced.equals(UuidError.parseGroupCount(1))) {
        return false;
    }

    const inv_bang = InvalidUuid.init("!", RequestedUuid.Any).intoErr();
    if (!inv_bang.equals(UuidError.parseChar(33, 0))) {
        return false;
    }

    const bad_utf8: [3]u8 = [0xFF, 0xFE, 0x00];
    const inv_utf8 = InvalidUuid.init(bad_utf8[0..3], RequestedUuid.Any).intoErr();
    if (!inv_utf8.equals(UuidError.parseInvalidUtf8())) {
        return false;
    }

    return true;
}

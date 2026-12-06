// UUID Error types and result wrappers.
// Ported 1:1 from `uuid-simd@0.8.0/src/error.rs`.

/// Detailed reason why UUID parsing failed.
pub enum UuidErrorKind: u8 {
    /// No error.
    None = 0,
    /// The input length does not match any supported UUID format (32, 36, 38, or 45).
    InvalidLength = 1,
    /// A required separator (`-`, `{`, `}`, or `urn:uuid:`) was missing or mismatched.
    InvalidSeparator = 2,
    /// One or more characters were not valid ASCII hexadecimal digits.
    InvalidHexChar = 3,
}

/// UUID Error (`uuid_simd::Error`).
pub struct UuidError {
    pub kind: UuidErrorKind,
    pub message: string,

    /// Creates a generic `UUIDError` matching upstream `Error::new()`.
    pub static fn new(): UuidError {
        return UuidError {
            kind: UuidErrorKind.InvalidHexChar,
            message: "UUIDError",
        };
    }

    /// Creates an error with a specific `UuidErrorKind`.
    pub static fn withKind(kind: UuidErrorKind): UuidError {
        const msg = match (kind) {
            UuidErrorKind.None => "",
            UuidErrorKind.InvalidLength => "UUIDError: invalid length",
            UuidErrorKind.InvalidSeparator => "UUIDError: invalid separator",
            UuidErrorKind.InvalidHexChar => "UUIDError: invalid hex character",
        };
        return UuidError {
            kind: kind,
            message: msg,
        };
    }

    /// Formats the error as `"UUIDError"` (mirrors `Display` / `Debug` in upstream `error.rs`).
    pub fn display(): string {
        return "UUIDError";
    }
}

/// Result of parsing a 16-byte UUID.
pub struct ParseResult {
    pub ok: bool,
    pub bytes: [16]u8,
    pub err: UuidError,

    /// Constructs a successful `ParseResult`.
    pub static fn success(bytes: [16]u8): ParseResult {
        return ParseResult {
            ok: true,
            bytes: bytes,
            err: UuidError.withKind(UuidErrorKind.None),
        };
    }

    /// Constructs a failed `ParseResult`.
    pub static fn failure(kind: UuidErrorKind): ParseResult {
        return ParseResult {
            ok: false,
            bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            err: UuidError.withKind(kind),
        };
    }

    /// Returns `true` if parsing succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if parsing failed.
    pub fn isErr(): bool {
        return !_.ok;
    }
}

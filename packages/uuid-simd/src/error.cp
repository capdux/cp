// UUID Error types and result wrappers (uuid-simd@0.8.0/src/error.rs).

pub enum UuidErrorKind: u8 {
    None = 0,
    InvalidLength = 1,
    InvalidSeparator = 2,
    InvalidHexChar = 3,
}

pub struct UuidError {
    pub kind: UuidErrorKind,
    pub message: string,

    pub static fn new(): UuidError {
        return UuidError { kind: UuidErrorKind.InvalidHexChar, message: "UUIDError" };
    }

    pub static fn withKind(kind: UuidErrorKind): UuidError {
        const msg = match (kind) {
            UuidErrorKind.None => "",
            UuidErrorKind.InvalidLength => "UUIDError: invalid length",
            UuidErrorKind.InvalidSeparator => "UUIDError: invalid separator",
            UuidErrorKind.InvalidHexChar => "UUIDError: invalid hex character",
        };
        return UuidError { kind: kind, message: msg };
    }

    pub fn display(): string { return "UUIDError"; }
}

pub struct ParseResult {
    pub ok: bool,
    pub bytes: [16]u8,
    pub err: UuidError,

    pub static fn success(bytes: [16]u8): ParseResult {
        return ParseResult { ok: true, bytes: bytes, err: UuidError.withKind(UuidErrorKind.None) };
    }

    pub static fn failure(kind: UuidErrorKind): ParseResult {
        return ParseResult {
            ok: false,
            bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            err: UuidError.withKind(kind),
        };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

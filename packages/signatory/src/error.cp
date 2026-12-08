// Error types for signatory cryptographic signing library.
// Mirrors crates.io/signatory src/error.rs.

const std = @import("std");

pub const SignatoryErr = error{
    AlgorithmInvalid,
    DuplicateKey,
    IoError,
    KeyNameInvalid,
    KeyNotFound,
    ParseError,
    PermissionsError,
    Pkcs8Error,
    SignatureError,
    InvalidKeyLength,
    OutOfMemory,
};

pub enum ErrorKind {
    None,
    AlgorithmInvalid,
    DuplicateKey,
    Io,
    KeyNameInvalid,
    KeyNotFound,
    Parse,
    Permissions,
    Pkcs8,
    Signature,
}

/// Rich signatory error carrying ErrorKind and diagnostic description.
pub struct SignatoryError {
    pub kind: ErrorKind;
    buf: [256]u8;
    len: usize;

    pub static fn ok(): SignatoryError {
        return SignatoryError{
            .kind = .None,
            .buf = undefined,
            .len = 0,
        };
    }

    pub static fn init(kind: ErrorKind, msg: string): SignatoryError {
        let e = SignatoryError{
            .kind = kind,
            .buf = undefined,
            .len = 0,
        };
        const n = @min(msg.len, e.buf.len);
        std.mem.copyForwards(u8, e.buf[0..n], msg[0..n]);
        e.len = n;
        return e;
    }

    pub static fn algorithmInvalid(name: string): SignatoryError {
        let e = SignatoryError.ok();
        e.kind = .AlgorithmInvalid;
        const s = std.fmt.bufPrint(&e.buf, "invalid algorithm: {s}", .{name}) catch "invalid algorithm";
        e.len = s.len;
        return e;
    }

    pub static fn duplicateKey(): SignatoryError {
        return SignatoryError.init(.DuplicateKey, "duplicate key in keyring");
    }

    pub static fn keyNotFound(): SignatoryError {
        return SignatoryError.init(.KeyNotFound, "key not found in keyring");
    }

    pub static fn keyNameInvalid(name: string): SignatoryError {
        let e = SignatoryError.ok();
        e.kind = .KeyNameInvalid;
        const s = std.fmt.bufPrint(&e.buf, "invalid key name: {s}", .{name}) catch "invalid key name";
        e.len = s.len;
        return e;
    }

    pub static fn pkcs8(msg: string): SignatoryError {
        return SignatoryError.init(.Pkcs8, msg);
    }

    pub static fn signature(msg: string): SignatoryError {
        return SignatoryError.init(.Signature, msg);
    }

    pub static fn io(msg: string): SignatoryError {
        return SignatoryError.init(.Io, msg);
    }

    pub fn message(): string {
        return _.buf[0.._.len];
    }

    pub fn isOk(): bool {
        return _.kind == .None;
    }

    pub fn isErr(): bool {
        return _.kind != .None;
    }

    pub fn kindName(): string {
        return switch (_.kind) {
            .None => "none",
            .AlgorithmInvalid => "algorithm invalid",
            .DuplicateKey => "duplicate key",
            .Io => "I/O error",
            .KeyNameInvalid => "key name invalid",
            .KeyNotFound => "key not found",
            .Parse => "parse error",
            .Permissions => "permissions error",
            .Pkcs8 => "PKCS#8 error",
            .Signature => "signature error",
        };
    }
}

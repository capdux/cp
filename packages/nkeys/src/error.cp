// Error types and diagnostics for nkeys (ported from crates.io/nkeys@0.6.0 src/error.rs)
const std = @import("std");

/// Error set returned by fallible nkeys operations.
pub error NKeyError {
    /// An inappropriate byte prefix was used for an encoded key string.
    InvalidPrefix,
    /// A key string was used with the wrong length.
    InvalidKeyLength,
    /// Signature verification mismatch (invalid signature or message).
    VerifyError,
    /// Underlying failure while performing signing or sealing operations.
    SignatureError,
    /// Checksum mismatch while validating a CRC16-encoded key string.
    ChecksumFailure,
    /// Miscellaneous Base32 or key codec failure.
    CodecFailure,
    /// Key type mismatch, e.g. attempting to sign with a public-only key or passing Curve to KeyPair.
    IncorrectKeyType,
    /// Encrypted payload is malformed or failed authentication during `XKey.open`.
    InvalidPayload,
    /// Signature did not match the expected 64-byte Ed25519 length.
    InvalidSignatureLength,
    /// Provided output buffer was too small.
    BufferTooSmall,
    /// Memory allocation failed.
    OutOfMemory,
}

/// Machine-readable classification of an nkeys error (mirrors Rust `nkeys::error::ErrorKind`).
pub enum ErrorKind {
    InvalidPrefix,
    InvalidKeyLength,
    VerifyError,
    SignatureError,
    ChecksumFailure,
    CodecFailure,
    IncorrectKeyType,
    InvalidPayload,
    InvalidSignatureLength,

    /// Human-readable static description matching upstream `ErrorKind::as_str`.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .InvalidPrefix => "Invalid byte prefix",
            .InvalidKeyLength => "Invalid key length",
            .InvalidSignatureLength => "Invalid signature length",
            .VerifyError => "Signature verification failure",
            .ChecksumFailure => "Checksum match failure",
            .CodecFailure => "Codec failure",
            .SignatureError => "Signature failure",
            .IncorrectKeyType => "Incorrect key type",
            .InvalidPayload => "Invalid payload",
        };
    }

    /// Map an `ErrorKind` to its corresponding `NKeyError`.
    pub fn toError(): NKeyError {
        return switch (_) {
            .InvalidPrefix => NKeyError.InvalidPrefix,
            .InvalidKeyLength => NKeyError.InvalidKeyLength,
            .VerifyError => NKeyError.VerifyError,
            .SignatureError => NKeyError.SignatureError,
            .ChecksumFailure => NKeyError.ChecksumFailure,
            .CodecFailure => NKeyError.CodecFailure,
            .IncorrectKeyType => NKeyError.IncorrectKeyType,
            .InvalidPayload => NKeyError.InvalidPayload,
            .InvalidSignatureLength => NKeyError.InvalidSignatureLength,
        };
    }

    /// Convert an `NKeyError` back to `ErrorKind` (returns `null` for `BufferTooSmall`/`OutOfMemory`).
    pub static fn fromError(err: NKeyError): ErrorKind? {
        return switch (err) {
            NKeyError.InvalidPrefix => .InvalidPrefix,
            NKeyError.InvalidKeyLength => .InvalidKeyLength,
            NKeyError.VerifyError => .VerifyError,
            NKeyError.SignatureError => .SignatureError,
            NKeyError.ChecksumFailure => .ChecksumFailure,
            NKeyError.CodecFailure => .CodecFailure,
            NKeyError.IncorrectKeyType => .IncorrectKeyType,
            NKeyError.InvalidPayload => .InvalidPayload,
            NKeyError.InvalidSignatureLength => .InvalidSignatureLength,
            else => null,
        };
    }
}

/// Structured error descriptor pairing an `ErrorKind` with an optional detail message.
pub struct ErrorInfo {
    kind: ErrorKind;
    description: ([]const u8)?;

    /// Construct a new `ErrorInfo` with an optional detail message.
    pub static fn init(kind: ErrorKind, description: ([]const u8)?): ErrorInfo {
        return ErrorInfo {
            kind: kind,
            description: description,
        };
    }

    /// Return the primary message (detail if present, otherwise `kind.asStr()`).
    pub fn message(): []const u8 {
        if (desc := _.description) {
            return desc;
        }
        return _.kind.asStr();
    }

    /// Format `"<kind>: <desc>"` or `"<kind>"` into `buf`.
    pub fn formatInto(buf: []u8): ![]const u8 {
        if (desc := _.description) {
            return std.fmt.bufPrint(buf, "{s}: {s}", .{ _.kind.asStr(), desc });
        }
        return std.fmt.bufPrint(buf, "{s}", .{ _.kind.asStr() });
    }
}

/// Return the canonical human-readable description string for an `NKeyError`.
pub fn errorDescription(err: NKeyError): []const u8 {
    if (k := ErrorKind.fromError(err)) {
        return k.asStr();
    }
    return switch (err) {
        NKeyError.BufferTooSmall => "Output buffer too small",
        NKeyError.OutOfMemory => "Out of memory",
        else => "Unknown nkeys error",
    };
}

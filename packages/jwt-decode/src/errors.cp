// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// All the errors that can be encountered while encoding/decoding JWTs.

/// Feature flag controlling PEM key parsing support (`use_pem`).
pub const FEATURE_USE_PEM: bool = true;

/// Feature flag selecting the pure-CP / RustCrypto-compatible default provider.
pub const FEATURE_RUST_CRYPTO: bool = true;

/// Feature flag selecting the aws-lc-rs compatible provider.
pub const FEATURE_AWS_LC_RS: bool = false;

/// The specific type of an error.
///
/// Mirrors `jsonwebtoken::errors::ErrorKind`.
/// This enum may grow additional variants over time.
@[Clone, Debug, PartialEq, Eq]
pub enum ErrorKind {
    /// When a token doesn't have a valid JWT shape.
    InvalidToken,
    /// When the signature doesn't match.
    InvalidSignature,
    /// When the secret given is not a valid ECDSA key.
    InvalidEcdsaKey,
    /// When the secret given is not a valid EdDSA key.
    InvalidEddsaKey,
    /// When the secret given is not a valid RSA key.
    InvalidRsaKey(string),
    /// We could not sign with the given key.
    RsaFailedSigning,
    /// Signing failed.
    Signing(string),
    /// When the algorithm from string doesn't match the one passed to `from_str`.
    InvalidAlgorithmName,
    /// When the algorithm is not supported.
    UnsupportedAlgorithm,
    /// When a key is provided with an invalid format.
    InvalidKeyFormat,

    // Validation errors
    /// When a claim required by the validation is not present.
    MissingRequiredClaim(string),
    /// When a claim has an invalid format (eg string instead of integer).
    InvalidClaimFormat(string),
    /// When a token's `exp` claim indicates that it has expired.
    ExpiredSignature,
    /// When a token's `iss` claim does not match the expected issuer.
    InvalidIssuer,
    /// When a token's `aud` claim does not match one of the expected audience values.
    InvalidAudience,
    /// When a token's `sub` claim does not match one of the expected subject values.
    InvalidSubject,
    /// When a token's `nbf` claim represents a time in the future.
    ImmatureSignature,
    /// When the algorithm in the header doesn't match the one passed to `decode` or the
    /// encoding/decoding key used doesn't match the alg requested.
    InvalidAlgorithm,
    /// When the Validation struct does not contain at least 1 algorithm.
    MissingAlgorithm,

    // 3rd party errors
    /// An error happened when decoding some base64 text.
    Base64(string),
    /// An error happened while serializing/deserializing JSON.
    Json(string),
    /// Some of the text was invalid UTF-8.
    Utf8(string),
    /// An error happened in a custom provider.
    Provider(string),

    /// Returns a static diagnostic name for this error variant.
    pub fn variant_name(): string {
        return match (_) {
            .InvalidToken => "InvalidToken",
            .InvalidSignature => "InvalidSignature",
            .InvalidEcdsaKey => "InvalidEcdsaKey",
            .InvalidEddsaKey => "InvalidEddsaKey",
            .InvalidRsaKey(_) => "InvalidRsaKey",
            .RsaFailedSigning => "RsaFailedSigning",
            .Signing(_) => "Signing",
            .InvalidAlgorithmName => "InvalidAlgorithmName",
            .UnsupportedAlgorithm => "UnsupportedAlgorithm",
            .InvalidKeyFormat => "InvalidKeyFormat",
            .MissingRequiredClaim(_) => "MissingRequiredClaim",
            .InvalidClaimFormat(_) => "InvalidClaimFormat",
            .ExpiredSignature => "ExpiredSignature",
            .InvalidIssuer => "InvalidIssuer",
            .InvalidAudience => "InvalidAudience",
            .InvalidSubject => "InvalidSubject",
            .ImmatureSignature => "ImmatureSignature",
            .InvalidAlgorithm => "InvalidAlgorithm",
            .MissingAlgorithm => "MissingAlgorithm",
            .Base64(_) => "Base64",
            .Json(_) => "Json",
            .Utf8(_) => "Utf8",
            .Provider(_) => "Provider",
        };
    }

    /// Returns the detail message payload if this variant carries one.
    pub fn detail(): string? {
        return match (_) {
            .InvalidRsaKey(msg) => msg,
            .Signing(msg) => msg,
            .MissingRequiredClaim(c) => c,
            .InvalidClaimFormat(c) => c,
            .Base64(msg) => msg,
            .Json(msg) => msg,
            .Utf8(msg) => msg,
            .Provider(msg) => msg,
            else => null,
        };
    }

    /// Returns true if this error is a JWT claims validation failure.
    pub fn is_validation_error(): bool {
        return match (_) {
            .MissingRequiredClaim(_) => true,
            .InvalidClaimFormat(_) => true,
            .ExpiredSignature => true,
            .InvalidIssuer => true,
            .InvalidAudience => true,
            .InvalidSubject => true,
            .ImmatureSignature => true,
            .InvalidAlgorithm => true,
            .MissingAlgorithm => true,
            else => false,
        };
    }

    /// Returns true if this error is a cryptographic or key-format failure.
    pub fn is_crypto_error(): bool {
        return match (_) {
            .InvalidSignature => true,
            .InvalidEcdsaKey => true,
            .InvalidEddsaKey => true,
            .InvalidRsaKey(_) => true,
            .RsaFailedSigning => true,
            .Signing(_) => true,
            .InvalidKeyFormat => true,
            .Provider(_) => true,
            else => false,
        };
    }

    /// Returns true if this error originated from a 3rd-party codec (Base64/JSON/UTF-8).
    pub fn is_codec_error(): bool {
        return match (_) {
            .Base64(_) => true,
            .Json(_) => true,
            .Utf8(_) => true,
            else => false,
        };
    }

    /// Compares two `ErrorKind` values for semantic equality.
    pub fn eql(other: ErrorKind): bool {
        const name_a = _.variant_name();
        const name_b = other.variant_name();
        if (!strEql(name_a, name_b)) {
            return false;
        }
        const det_a = _.detail();
        const det_b = other.detail();
        if (det_a == null && det_b == null) {
            return true;
        }
        if (det_a == null || det_b == null) {
            return false;
        }
        return strEql(det_a.?, det_b.?);
    }

    /// Formats a human-readable message into `out`, returning the slice written.
    pub fn format_into(out: []u8): []u8 {
        const prefix = match (_) {
            .MissingRequiredClaim(_) => "Missing required claim: ",
            .InvalidClaimFormat(_) => "Invalid format for claim: ",
            .InvalidRsaKey(_) => "RSA key invalid: ",
            .Signing(_) => "Signing failed: ",
            .Json(_) => "JSON error: ",
            .Utf8(_) => "UTF-8 error: ",
            .Base64(_) => "Base64 error: ",
            .Provider(_) => "Custom provider error: ",
            else => "",
        };
        if (prefix.len == 0) {
            const vname = _.variant_name();
            const n = if (vname.len < out.len) { vname.len } else { out.len };
            let i: usize = 0;
            while (i < n) {
                out[i] = vname[i];
                i += 1;
            }
            return out[0..n];
        }
        let w: usize = 0;
        let i: usize = 0;
        while (i < prefix.len && w < out.len) {
            out[w] = prefix[i];
            w += 1;
            i += 1;
        }
        if (det := _.detail()) {
            let j: usize = 0;
            while (j < det.len && w < out.len) {
                out[w] = det[j];
                w += 1;
                j += 1;
            }
        }
        return out[0..w];
    }
}

/// An error that can occur when encoding/decoding JWTs.
///
/// Mirrors `jsonwebtoken::errors::Error`.
@[Clone, Debug, PartialEq, Eq]
pub struct JwtError {
    /// Underlying error classification.
    pub inner: ErrorKind,

    /// Construct a new `JwtError` wrapping the given `ErrorKind`.
    pub static fn from_kind(k: ErrorKind): JwtError {
        return JwtError { inner: k };
    }

    /// Return the specific type of this error.
    pub fn kind(): ErrorKind {
        return _.inner;
    }

    /// Unwrap this error into its underlying type.
    pub fn into_kind(): ErrorKind {
        return _.inner;
    }

    /// Returns the underlying cause description if this error wraps an external codec error.
    pub fn cause(): string? {
        return match (_.inner) {
            .Base64(msg) => msg,
            .Json(msg) => msg,
            .Utf8(msg) => msg,
            else => null,
        };
    }

    /// Returns the short variant name (matching `Display` for unit variants).
    pub fn variant_name(): string {
        return _.inner.variant_name();
    }

    /// Formats the error display message into `out`.
    pub fn display_into(out: []u8): []u8 {
        return _.inner.format_into(out);
    }

    /// Compares two `JwtError` instances for equality.
    pub fn eql(other: JwtError): bool {
        return _.inner.eql(other.inner);
    }

    /// Construct an `Error` from a Base64 decoding error message.
    pub static fn from_base64(msg: string): JwtError {
        return new_error(ErrorKind.Base64(msg));
    }

    /// Construct an `Error` from a JSON serialization/deserialization error message.
    pub static fn from_json(msg: string): JwtError {
        return new_error(ErrorKind.Json(msg));
    }

    /// Construct an `Error` from a UTF-8 decoding error message.
    pub static fn from_utf8(msg: string): JwtError {
        return new_error(ErrorKind.Utf8(msg));
    }

    /// Construct an `Error` from a signature provider error message.
    pub static fn from_signature(msg: string): JwtError {
        return new_error(ErrorKind.Signing(msg));
    }

    /// Construct an `Error` from a custom provider error message.
    pub static fn from_provider(msg: string): JwtError {
        return new_error(ErrorKind.Provider(msg));
    }
}

/// Official `jsonwebtoken::errors::Error` alias.
pub type Error = JwtError;

/// A constructor for `Error`.
/// Intended for use in custom crypto providers.
pub fn new_error(k: ErrorKind): JwtError {
    return JwtError { inner: k };
}

/// A result container mirroring Rust's `jsonwebtoken::errors::Result<T>`.
@[Clone, Debug]
pub struct JwtResult<T> {
    /// Successful value when `is_ok` is true.
    pub value: T?,
    /// Error value when `is_ok` is false.
    pub err: JwtError?,
    /// Discriminant flag indicating success.
    pub is_ok_flag: bool,

    /// Construct a successful `JwtResult<T>`.
    pub static fn ok(v: T): JwtResult<T> {
        return JwtResult<T> {
            value: v,
            err: null,
            is_ok_flag: true,
        };
    }

    /// Construct a failed `JwtResult<T>` from an `Error`.
    pub static fn fail(e: JwtError): JwtResult<T> {
        return JwtResult<T> {
            value: null,
            err: e,
            is_ok_flag: false,
        };
    }

    /// Construct a failed `JwtResult<T>` directly from an `ErrorKind`.
    pub static fn fail_kind(k: ErrorKind): JwtResult<T> {
        return JwtResult<T> {
            value: null,
            err: new_error(k),
            is_ok_flag: false,
        };
    }

    /// Returns true if the result is `Ok`.
    pub fn is_ok(): bool {
        return _.is_ok_flag;
    }

    /// Returns true if the result is `Err`.
    pub fn is_err(): bool {
        return !_.is_ok_flag;
    }

    /// Unwraps the contained `Ok` value, panicking if `Err`.
    pub fn unwrap(): T {
        return _.value.?;
    }

    /// Unwraps the contained `Err` value, panicking if `Ok`.
    pub fn unwrap_err(): JwtError {
        return _.err.?;
    }

    /// Returns the contained `Ok` value or the provided `default_val`.
    pub fn unwrap_or(default_val: T): T {
        if (_.is_ok_flag) {
            return _.value.?;
        }
        return default_val;
    }
}

/// Result type for void-returning operations (mirrors `Result<()>`).
@[Clone, Debug]
pub struct JwtUnitResult {
    /// Error value when `is_ok_flag` is false.
    pub err: JwtError?,
    /// Discriminant flag indicating success.
    pub is_ok_flag: bool,

    /// Construct a successful unit result.
    pub static fn ok(): JwtUnitResult {
        return JwtUnitResult {
            err: null,
            is_ok_flag: true,
        };
    }

    /// Construct a failed unit result from an `Error`.
    pub static fn fail(e: JwtError): JwtUnitResult {
        return JwtUnitResult {
            err: e,
            is_ok_flag: false,
        };
    }

    /// Construct a failed unit result from an `ErrorKind`.
    pub static fn fail_kind(k: ErrorKind): JwtUnitResult {
        return JwtUnitResult {
            err: new_error(k),
            is_ok_flag: false,
        };
    }

    /// Returns true if the operation succeeded.
    pub fn is_ok(): bool {
        return _.is_ok_flag;
    }

    /// Returns true if the operation failed.
    pub fn is_err(): bool {
        return !_.is_ok_flag;
    }

    /// Returns the contained `Error`, panicking if `Ok`.
    pub fn unwrap_err(): JwtError {
        return _.err.?;
    }
}

/// Exact byte-slice equality helper used across all JWT modules.
pub fn strEql(a: string, b: string): bool {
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

/// Exact byte-slice equality helper for `[]const u8`.
pub fn bytesEql(a: []const u8, b: []const u8): bool {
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

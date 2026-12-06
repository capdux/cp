// packages/argon2/src/error.cp — Argon2 error types and PHC error mapping
// Ported 1:1 from RustCrypto argon2 0.6.0 `src/error.rs`

/// Base64 ("B64") encoding/decoding error kind.
pub enum B64Error {
    /// Invalid Base64 character or non-canonical trailing bits.
    InvalidEncoding,
    /// Destination buffer too small or invalid input length.
    InvalidLength,
}

/// Argon2 error type covering parameter validation, hashing, and PHC encoding/decoding.
pub enum Argon2Error {
    /// Associated data is too long.
    AdTooLong,

    /// Algorithm identifier invalid.
    AlgorithmInvalid,

    /// "B64" encoding is invalid.
    B64Encoding,

    /// Key ID is too long.
    KeyIdTooLong,

    /// Memory cost is too small.
    MemoryTooLittle,

    /// Memory cost is too large.
    MemoryTooMuch,

    /// Output is too short.
    OutputTooShort,

    /// Output is too long.
    OutputTooLong,

    /// Password is too long.
    PwdTooLong,

    /// Salt is too short.
    SaltTooShort,

    /// Salt is too long.
    SaltTooLong,

    /// Secret is too long.
    SecretTooLong,

    /// Not enough threads.
    ThreadsTooFew,

    /// Too many threads.
    ThreadsTooMany,

    /// Time cost is too small.
    TimeTooSmall,

    /// Invalid version.
    VersionInvalid,

    /// Out of memory (heap allocation failure).
    OutOfMemory,

    /// PHC string format invalid.
    PhcFormatInvalid,

    /// PHC parameter string invalid.
    ParamsInvalid,

    /// Password verification failed (digest mismatch).
    PasswordMismatch,
}

/// Alias matching upstream `argon2::Error`.
pub type Error = Argon2Error;

/// Password-hash layer error enum matching `password_hash::Error`.
pub enum PasswordHashError {
    /// Unsupported algorithm.
    Algorithm,
    /// Invalid Base64 encoding.
    B64Encoding,
    /// Cryptographic error.
    Crypto,
    /// Output size invalid.
    OutputSize,
    /// Parameter name invalid.
    ParamNameInvalid,
    /// Parameter value invalid.
    ParamValueInvalid,
    /// Duplicate parameter.
    ParamsDuplicated,
    /// Too many parameters.
    ParamsMaxExceeded,
    /// Parameters string invalid.
    ParamsInvalid,
    /// Password does not match hash.
    Password,
    /// Password invalid (e.g. too long).
    PasswordInvalid,
    /// PHC string syntax invalid.
    PhcStringField,
    /// Salt invalid (too short, too long, or invalid characters).
    SaltInvalid,
    /// Unsupported version.
    Version,
    /// Out of memory.
    OutOfMemory,
}

/// Format a human-readable description of an `Argon2Error`.
pub fn errorMessage(err: Argon2Error): string {
    if (err == Argon2Error.AdTooLong) return "associated data is too long";
    if (err == Argon2Error.AlgorithmInvalid) return "algorithm identifier invalid";
    if (err == Argon2Error.B64Encoding) return "B64 encoding invalid";
    if (err == Argon2Error.KeyIdTooLong) return "key ID is too long";
    if (err == Argon2Error.MemoryTooLittle) return "memory cost is too small";
    if (err == Argon2Error.MemoryTooMuch) return "memory cost is too large";
    if (err == Argon2Error.OutputTooShort) return "output is too short";
    if (err == Argon2Error.OutputTooLong) return "output is too long";
    if (err == Argon2Error.PwdTooLong) return "password is too long";
    if (err == Argon2Error.SaltTooShort) return "salt is too short";
    if (err == Argon2Error.SaltTooLong) return "salt is too long";
    if (err == Argon2Error.SecretTooLong) return "secret is too long";
    if (err == Argon2Error.ThreadsTooFew) return "not enough threads";
    if (err == Argon2Error.ThreadsTooMany) return "too many threads";
    if (err == Argon2Error.TimeTooSmall) return "time cost is too small";
    if (err == Argon2Error.VersionInvalid) return "invalid version";
    if (err == Argon2Error.OutOfMemory) return "out of memory";
    if (err == Argon2Error.PhcFormatInvalid) return "PHC string format invalid";
    if (err == Argon2Error.ParamsInvalid) return "parameters invalid";
    return "password verification failed";
}

/// Convert an `Argon2Error` into a `PasswordHashError` (matches upstream `From<Error> for password_hash::Error`).
pub fn toPasswordHashError(err: Argon2Error): PasswordHashError {
    if (err == Argon2Error.AdTooLong) return PasswordHashError.ParamValueInvalid;
    if (err == Argon2Error.AlgorithmInvalid) return PasswordHashError.Algorithm;
    if (err == Argon2Error.B64Encoding) return PasswordHashError.B64Encoding;
    if (err == Argon2Error.KeyIdTooLong) return PasswordHashError.ParamValueInvalid;
    if (err == Argon2Error.MemoryTooLittle || err == Argon2Error.MemoryTooMuch) {
        return PasswordHashError.ParamValueInvalid;
    }
    if (err == Argon2Error.OutOfMemory) return PasswordHashError.OutOfMemory;
    if (err == Argon2Error.OutputTooShort || err == Argon2Error.OutputTooLong) {
        return PasswordHashError.OutputSize;
    }
    if (err == Argon2Error.PwdTooLong) return PasswordHashError.PasswordInvalid;
    if (err == Argon2Error.SaltTooShort || err == Argon2Error.SaltTooLong) {
        return PasswordHashError.SaltInvalid;
    }
    if (err == Argon2Error.SecretTooLong) return PasswordHashError.ParamsInvalid;
    if (err == Argon2Error.ThreadsTooFew || err == Argon2Error.ThreadsTooMany) {
        return PasswordHashError.ParamValueInvalid;
    }
    if (err == Argon2Error.TimeTooSmall) return PasswordHashError.ParamValueInvalid;
    if (err == Argon2Error.VersionInvalid) return PasswordHashError.Version;
    if (err == Argon2Error.PhcFormatInvalid) return PasswordHashError.PhcStringField;
    if (err == Argon2Error.ParamsInvalid) return PasswordHashError.ParamsInvalid;
    return PasswordHashError.Password;
}

/// Format a human-readable description of a `PasswordHashError`.
pub fn passwordHashErrorMessage(err: PasswordHashError): string {
    if (err == PasswordHashError.Algorithm) return "unsupported algorithm";
    if (err == PasswordHashError.B64Encoding) return "invalid B64 encoding";
    if (err == PasswordHashError.Crypto) return "cryptographic error";
    if (err == PasswordHashError.OutputSize) return "invalid output size";
    if (err == PasswordHashError.ParamNameInvalid) return "invalid parameter name";
    if (err == PasswordHashError.ParamValueInvalid) return "invalid parameter value";
    if (err == PasswordHashError.ParamsDuplicated) return "duplicate parameter";
    if (err == PasswordHashError.ParamsMaxExceeded) return "maximum number of parameters exceeded";
    if (err == PasswordHashError.ParamsInvalid) return "invalid parameters";
    if (err == PasswordHashError.Password) return "invalid password";
    if (err == PasswordHashError.PasswordInvalid) return "password invalid";
    if (err == PasswordHashError.PhcStringField) return "invalid PHC string field";
    if (err == PasswordHashError.SaltInvalid) return "invalid salt";
    if (err == PasswordHashError.Version) return "unsupported version";
    return "out of memory";
}

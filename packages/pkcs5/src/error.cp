// PKCS#5 error definitions mirroring `pkcs5/src/error.rs`.

/// Result error type for PKCS#5 key derivation, encryption, decryption, and DER encoding/decoding.
pub err Pkcs5Error {
    /// Cryptographic error (e.g. authentication tag mismatch, invalid padding, wrong password).
    Cryptographic,
    /// Algorithm parameters are malformed or out of specification bounds.
    ParametersMalformed,
    /// Algorithm parameters are invalid for the requested scheme (e.g. bad IV/nonce length).
    AlgorithmParametersInvalid,
    /// Requested algorithm is recognized but not supported in this build (e.g. legacy DES/RC2/MD2).
    AlgorithmUnsupported,
    /// Encountered an unrecognized or unsupported OID in DER decoding.
    UnsupportedAlgorithmOid,
    /// ASN.1 DER encoding failed (e.g. invalid OID syntax or overflow).
    DerEncodeError,
    /// ASN.1 DER decoding failed (truncated, trailing bytes, unexpected tag, non-canonical length).
    DerDecodeError,
    /// Caller-supplied output buffer is too small for the operation.
    BufferTooSmall,
    /// Salt length exceeds `Salt.MAX_LENGTH` (64 bytes).
    SaltTooLong,
    /// Invalid scrypt cost/block/parallelization parameters.
    InvalidScryptParams,
    /// Memory allocation failed.
    OutOfMemory,
}

/// Returns a human-readable diagnostic message for a `Pkcs5Error`.
pub fn pkcs5ErrorMessage(e: Pkcs5Error): []const u8 {
    switch (e) {
        Pkcs5Error.Cryptographic => return "PKCS#5 cryptographic error",
        Pkcs5Error.ParametersMalformed => return "PKCS#5 parameters malformed",
        Pkcs5Error.AlgorithmParametersInvalid => return "PKCS#5 algorithm parameters invalid",
        Pkcs5Error.AlgorithmUnsupported => return "PKCS#5 algorithm unsupported",
        Pkcs5Error.UnsupportedAlgorithmOid => return "PKCS#5 unsupported algorithm OID",
        Pkcs5Error.DerEncodeError => return "PKCS#5 ASN.1 DER encoding error",
        Pkcs5Error.DerDecodeError => return "PKCS#5 ASN.1 DER decoding error",
        Pkcs5Error.BufferTooSmall => return "PKCS#5 output buffer too small",
        Pkcs5Error.SaltTooLong => return "PKCS#5 salt exceeds maximum length (64 bytes)",
        Pkcs5Error.InvalidScryptParams => return "PKCS#5 invalid scrypt parameters",
        Pkcs5Error.OutOfMemory => return "PKCS#5 out of memory",
    }
}

/// Validates that `got == expected`, returning `Pkcs5Error.AlgorithmParametersInvalid` otherwise.
pub fn checkLen(got: usize, expected: usize): Pkcs5Error!void {
    if (got != expected) {
        return Pkcs5Error.AlgorithmParametersInvalid;
    }
}

// Error types for rdrand (1:1 port of crates.io/rdrand src/errors.rs).

/// Error set returned by fallible RdRand / RdSeed operations.
pub error RdrandError {
    /// The hardware instruction is not supported on this CPU.
    UnsupportedInstruction,
    /// There was a hardware generator failure after exhausting retries.
    HardwareFailure,
}

/// Discriminant enum mirroring `rdrand::ErrorCode`.
pub enum ErrorCode {
    /// The hardware instruction is not supported.
    UnsupportedInstruction,
    /// There was a hardware failure.
    HardwareFailure,
}

/// Returns the human-readable upstream Display string for an `ErrorCode`.
pub fn errorCodeMessage(code: ErrorCode): []const u8 {
    return switch (code) {
        ErrorCode.UnsupportedInstruction => "the hardware instruction is not supported",
        ErrorCode.HardwareFailure => "hardware generator failure",
    };
}

/// Converts a `RdrandError` into its corresponding `ErrorCode`.
pub fn toErrorCode(err: RdrandError): ErrorCode {
    return switch (err) {
        RdrandError.UnsupportedInstruction => ErrorCode.UnsupportedInstruction,
        RdrandError.HardwareFailure => ErrorCode.HardwareFailure,
    };
}

/// Converts an `ErrorCode` into a `RdrandError`.
pub fn fromErrorCode(code: ErrorCode): RdrandError {
    return switch (code) {
        ErrorCode.UnsupportedInstruction => RdrandError.UnsupportedInstruction,
        ErrorCode.HardwareFailure => RdrandError.HardwareFailure,
    };
}

/// Entropy backend selected for an `RdRand` or `RdSeed` instance.
pub enum Backend {
    /// Native CPU instruction (x86 RDRAND/RDSEED or aarch64 RNDR/RNDRRS).
    Hardware,
    /// Portable CSPRNG fallback backed by `cap:crypto` `fillRandom`.
    CryptoFallback,
}

/// Returns a descriptive name for the active entropy `Backend`.
pub fn backendName(b: Backend): []const u8 {
    return switch (b) {
        Backend.Hardware => "hardware",
        Backend.CryptoFallback => "cap:crypto:fillRandom",
    };
}

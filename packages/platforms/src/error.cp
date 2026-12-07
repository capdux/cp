// Error type for `platforms`.

/// Error returned when parsing a platform, target attribute, tier, or requirement fails.
pub error PlatformError {
    /// Unrecognized or invalid value.
    InvalidValue,
    /// Platform requirement string was empty or matched no known Rust platform.
    InvalidPlatformReq,
    /// Allocation failure.
    OutOfMemory,
}

// Error types for terminfo (1:1 port of terminfo/src/error.rs)

/// Expansion-specific error kind.
pub enum ExpandErrorKind {
    /// The expansion string is invalid.
    Invalid,
    /// There was a type mismatch while expanding.
    TypeMismatch,
    /// The stack underflowed while expanding.
    StackUnderflow,
}

/// Unified error set for `terminfo` operations.
pub const TerminfoError = error {
    /// IO error reading a terminfo database file.
    Io,
    /// Database not found for the requested terminal name.
    NotFound,
    /// Failed to parse capability database.
    Parse,
    /// The expansion string is invalid.
    ExpandInvalid,
    /// There was a type mismatch while expanding.
    ExpandTypeMismatch,
    /// The stack underflowed while expanding.
    ExpandStackUnderflow,
    /// Builder missing required terminal name.
    MissingName,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Returns a human-readable diagnostic message for a `TerminfoError`.
pub fn errorMessage(err: TerminfoError) -> []const u8 {
    return switch (err) {
        TerminfoError.Io => "I/O error while reading capability database.",
        TerminfoError.NotFound => "Capability database not found.",
        TerminfoError.Parse => "Failed to parse capability database.",
        TerminfoError.ExpandInvalid => "The expansion string is invalid.",
        TerminfoError.ExpandTypeMismatch => "Type mismatch.",
        TerminfoError.ExpandStackUnderflow => "Not enough elements on the stack.",
        TerminfoError.MissingName => "Terminal name was not provided to Database Builder.",
        TerminfoError.OutOfMemory => "Out of memory.",
    };
}

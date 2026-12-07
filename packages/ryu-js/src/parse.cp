// Error types for Ryū decimal string-to-float parsing (`s2d` and `s2f`).
// Ported 1:1 from `ryu-js@1.0.4/src/parse.rs`.

/// Errors that can occur when parsing a decimal string with `s2d` or `s2f`.
/// Mirrors Rust `ryu_js::parse::Error`.
pub enum ParseError: u8 {
    /// Input slice was empty.
    InputTooShort = 0,
    /// Mantissa or exponent contained too many significant digits.
    InputTooLong = 1,
    /// Input contained unexpected characters or duplicate decimal points.
    MalformedInput = 2,
}

/// Return the human-readable description of a `ParseError` (mirrors `Display for Error`).
pub fn parseErrorMessage(err_code: ParseError): []const u8 {
    return switch (err_code) {
        ParseError.InputTooShort => "input too short",
        ParseError.InputTooLong => "input too long",
        ParseError.MalformedInput => "malformed input",
    };
}

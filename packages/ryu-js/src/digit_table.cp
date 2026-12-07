// Two-digit decimal lookup table for fast paired digit emission.
// Ported 1:1 from `ryu-js@1.0.4/src/digit_table.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

/// A 200-byte table of all two-digit decimal numbers `"00"`..`"99"`.
/// Used to speed up decimal digit generation by copying pairs of digits into the output buffer.
pub const DIGIT_TABLE: []const u8 =
    "0001020304050607080910111213141516171819" ++
    "2021222324252627282930313233343536373839" ++
    "4041424344454647484950515253545556575859" ++
    "6061626364656667686970717273747576777879" ++
    "8081828384858687888990919293949596979899";

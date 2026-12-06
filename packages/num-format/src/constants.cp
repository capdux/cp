// Buffer capacity and integer digit-length constants, ported 1:1 from
// `num-format/src/constants.rs` and `num-format/src/strings.rs`.

/// Maximum byte length of a decimal point string.
pub const MAX_DEC_LEN: usize = 8;
/// Maximum byte length of an infinity string.
pub const MAX_INF_LEN: usize = 128;
/// Maximum byte length of a minus sign string.
pub const MAX_MIN_LEN: usize = 8;
/// Maximum byte length of a NaN string.
pub const MAX_NAN_LEN: usize = 64;
/// Maximum byte length of a plus sign string.
pub const MAX_PLUS_LEN: usize = 8;
/// Maximum byte length of a thousands separator string.
pub const MAX_SEP_LEN: usize = 8;
/// Maximum byte length of an error detail string.
pub const MAX_ERR_LEN: usize = 128;

/// Maximum formatted length of any supported integer (`i128` with `Grouping.Indian`):
/// 39 digits + 18 separators (up to 8 bytes each) + 1 minus sign (up to 8 bytes) = 191 bytes.
pub const MAX_BUF_LEN: usize = 191;

/// Two-digit lookup table for fast decimal integer formatting (`"00".."99"`).
pub const DIGIT_TABLE: string = "00010203040506070809101112131415161718192021222324252627282930313233343536373839404142434445464748495051525354555657585960616263646566676869707172737475767778798081828384858687888990919293949596979899";

pub const U8_MAX_LEN: usize = 3;
pub const U16_MAX_LEN: usize = 5;
pub const U32_MAX_LEN: usize = 10;
pub const USIZE_MAX_LEN: usize = 20;
pub const U64_MAX_LEN: usize = 20;
pub const U128_MAX_LEN: usize = 39;

pub const I8_MAX_LEN: usize = 4;
pub const I16_MAX_LEN: usize = 6;
pub const I32_MAX_LEN: usize = 11;
pub const ISIZE_MAX_LEN: usize = 20;
pub const I64_MAX_LEN: usize = 20;
pub const I128_MAX_LEN: usize = 40;

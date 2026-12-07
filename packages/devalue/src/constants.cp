// devalue/src/constants.cp — Sentinel indices and array bounds (1:1 port of src/constants.js)

/// Sentinel index for `undefined`.
pub const UNDEFINED: i64 = -1;
/// Sentinel index for a sparse array hole.
pub const HOLE: i64 = -2;
/// Sentinel index for `NaN`.
pub const NAN: i64 = -3;
/// Sentinel index for `Infinity`.
pub const POSITIVE_INFINITY: i64 = -4;
/// Sentinel index for `-Infinity`.
pub const NEGATIVE_INFINITY: i64 = -5;
/// Sentinel index for `-0`.
pub const NEGATIVE_ZERO: i64 = -6;
/// Sentinel marker for sparse array encoding `[-7, length, idx, val, ...]`.
pub const SPARSE: i64 = -7;

/// The largest valid value for a JavaScript array's `length` property (`2^32 - 1`).
pub const MAX_ARRAY_LEN: u64 = 4294967295;
/// The largest valid JavaScript array index (`2^32 - 2`).
pub const MAX_ARRAY_INDEX: u64 = MAX_ARRAY_LEN - 1;

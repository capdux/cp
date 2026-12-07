// packages/unicode-normalization-alignments/src/tables_types.cp — Shared table types
pub const UNICODE_VERSION_MAJOR: u64 = 9;
pub const UNICODE_VERSION_MINOR: u64 = 0;
pub const UNICODE_VERSION_PATCH: u64 = 0;

/// QuickCheck tri-state result.
pub enum IsNormalized {
    /// The text is definitely normalized.
    Yes,
    /// The text is definitely not normalized.
    No,
    /// The text may be normalized and requires full verification.
    Maybe,
}

/// Key-value pair for BMP composition MPH table.
pub struct CompKv {
    pub key: u32,
    pub val: u21,
}

/// Key-value pair for canonical/compatibility decomposition MPH table (index into flat u21 pool).
pub struct DecompKv {
    pub key: u32,
    pub start: u16,
    pub len: u8,
}

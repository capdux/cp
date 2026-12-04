// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Pointer/Byte extension traits, logging macro migrations (`log!`, `debug!`, `trace!`),
// and quickcheck/naive property verification helpers (`define_memchr_quickcheck!`,
// `define_substring_forward_quickcheck!`, `define_substring_reverse_quickcheck!`).

const FEATURE_STD: bool = true;
const FEATURE_LOGGING: bool = false;

// ============================================================================
// Pointer & Byte Extension Traits (mirrored from `src/ext.rs`)
// ============================================================================

/// A trait for adding helper routines to byte pointers and slice cursors.
///
/// Mirrors Rust `memchr::ext::Pointer`.
pub trait Pointer {
    /// Returns the distance, in bytes, between this pointer/cursor and `origin`.
    fn distance(origin: Self): usize;

    /// Casts this pointer/cursor to a `usize` for offset and alignment arithmetic.
    fn as_usize(): usize;
}

/// A trait for adding helper routines to raw bytes.
///
/// Mirrors Rust `memchr::ext::Byte`.
pub trait Byte {
    /// Returns `true` if this byte is an ASCII byte (`0x00..=0x7F`).
    fn is_ascii_byte(): bool;

    /// Converts this byte to a Unicode scalar (`u32`) if it is ASCII, or returns `null`.
    fn to_char(): u32?;
}

/// Safe slice-cursor wrapper implementing `Pointer` for offset and alignment calculations.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct ByteCursor {
    /// Raw byte address or slice-relative offset.
    pub addr: usize,

    /// Creates a new `ByteCursor` at the given address/offset.
    pub static fn new(addr: usize): ByteCursor {
        return ByteCursor { addr: addr };
    }

    /// Advances the cursor forward by `n` bytes.
    pub fn add(n: usize): ByteCursor {
        return ByteCursor { addr: _.addr + n };
    }

    /// Moves the cursor backward by `n` bytes (saturating at 0).
    pub fn sub(n: usize): ByteCursor {
        if (n >= _.addr) {
            return ByteCursor { addr: 0 };
        }
        return ByteCursor { addr: _.addr - n };
    }

    /// Returns `true` if `_.addr` is aligned to `align` (must be power of two).
    pub fn is_aligned(align: usize): bool {
        if (align == 0) {
            return true;
        }
        return (_.addr & (align - 1)) == 0;
    }

    /// Returns the next aligned cursor strictly greater than `_.addr` for power-of-two `align`.
    pub fn align_up_strict(align: usize): ByteCursor {
        const mask = align - 1;
        const step = align - (_.addr & mask);
        return ByteCursor { addr: _.addr + step };
    }

    /// Returns the largest aligned cursor less than or equal to `_.addr` for power-of-two `align`.
    pub fn align_down(align: usize): ByteCursor {
        const mask = align - 1;
        return ByteCursor { addr: _.addr - (_.addr & mask) };
    }
}

impl Pointer for ByteCursor {
    fn distance(origin: ByteCursor): usize {
        if (_.addr >= origin.addr) {
            return _.addr - origin.addr;
        }
        return 0;
    }

    fn as_usize(): usize {
        return _.addr;
    }
}

/// Wrapper around a raw byte `u8` implementing the `Byte` extension trait.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct RawByte {
    /// The underlying byte value.
    pub value: u8,

    /// Constructs a new `RawByte` from a `u8`.
    pub static fn new(value: u8): RawByte {
        return RawByte { value: value };
    }
}

impl Byte for RawByte {
    fn is_ascii_byte(): bool {
        return _.value <= 0x7F;
    }

    fn to_char(): u32? {
        if (_.value <= 0x7F) {
            return _.value as u32;
        }
        return null;
    }
}

/// Returns the distance in bytes between `end_idx` and `start_idx` (`end_idx - start_idx`).
pub fn ptr_distance(end_idx: usize, start_idx: usize): usize {
    if (end_idx >= start_idx) {
        return end_idx - start_idx;
    }
    return 0;
}

/// Returns the alignment offset needed to reach the next `align`-aligned index strictly after `idx`.
pub fn align_up_offset(idx: usize, align: usize): usize {
    const mask = align - 1;
    return idx + (align - (idx & mask));
}

/// Returns the largest `align`-aligned index less than or equal to `idx`.
pub fn align_down_offset(idx: usize, align: usize): usize {
    const mask = align - 1;
    return idx - (idx & mask);
}

/// Returns the base address of a byte slice as `usize` for alignment checks.
pub fn slice_addr(slice: []const u8): usize {
    if (slice.len == 0) {
        return 0;
    }
    return unsafe { @intFromPtr(slice.ptr) };
}

/// Converts a raw byte to its ASCII scalar value if `b <= 0x7F`, otherwise `null`.
pub fn byte_to_ascii_char(b: u8): u32? {
    if (b <= 0x7F) {
        return b as u32;
    }
    return null;
}

// ============================================================================
// Migrated Rust `macro_rules!` #1, #2, #3: `log!`, `debug!`, `trace!`
// (from `src/macros.rs`)
// ============================================================================

/// Severity level for internal `memchr` algorithm selection diagnostics.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum LogLevel {
    /// Detailed trace-level message (e.g. chosen searcher/prefilter kind).
    Trace,
    /// Debug-level message (e.g. CPU SIMD backend selection).
    Debug,
}

/// A lightweight structured diagnostic record produced when `FEATURE_LOGGING` is enabled.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct LogRecord {
    /// Severity level of the diagnostic message.
    pub level: LogLevel,
    /// Target component name (e.g., `"One"`, `"Two"`, `"Three"`, `"Searcher"`).
    pub target: string,
    /// Diagnostic message text.
    pub message: string,
}

/// Ported from Rust `macro_rules! log!` (`memchr-2.8.0/src/macros.rs:5-12`).
///
/// Executes logging emission only when `FEATURE_LOGGING` is enabled; compiles to a
/// zero-cost no-op when `FEATURE_LOGGING` is `false`.
@cfg(FEATURE_LOGGING)
pub fn memchr_log(level: LogLevel, target: string, message: string): LogRecord {
    return LogRecord {
        level: level,
        target: target,
        message: message,
    };
}

/// Ported from Rust `macro_rules! log!` (`memchr-2.8.0/src/macros.rs:5-12`, disabled path).
@cfg(not(FEATURE_LOGGING))
pub fn memchr_log(_level: LogLevel, _target: string, _message: string) {}

/// Ported from Rust `macro_rules! debug!` (`memchr-2.8.0/src/macros.rs:14-16`).
///
/// Emits a debug-level diagnostic when `FEATURE_LOGGING` is enabled; no-op otherwise.
@cfg(FEATURE_LOGGING)
pub fn memchr_debug(target: string, message: string): LogRecord {
    return memchr_log(LogLevel.Debug, target, message);
}

/// Ported from Rust `macro_rules! debug!` (`memchr-2.8.0/src/macros.rs:14-16`, disabled path).
@cfg(not(FEATURE_LOGGING))
pub fn memchr_debug(_target: string, _message: string) {}

/// Ported from Rust `macro_rules! trace!` (`memchr-2.8.0/src/macros.rs:18-20`).
///
/// Emits a trace-level diagnostic when `FEATURE_LOGGING` is enabled; no-op otherwise.
@cfg(FEATURE_LOGGING)
pub fn memchr_trace(target: string, message: string): LogRecord {
    return memchr_log(LogLevel.Trace, target, message);
}

/// Ported from Rust `macro_rules! trace!` (`memchr-2.8.0/src/macros.rs:18-20`, disabled path).
@cfg(not(FEATURE_LOGGING))
pub fn memchr_trace(_target: string, _message: string) {}

// ============================================================================
// Naive Reference Oracles & Migrated Property-Check Macros #8, #9, #10
// (`define_memchr_quickcheck!`, `define_substring_forward_quickcheck!`,
//  `define_substring_reverse_quickcheck!` from `src/tests/*/naive.rs` & `prop.rs`)
// ============================================================================

/// Naive byte-by-byte forward search for 1 byte (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memchr`.
pub fn naive_memchr(n1: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == n1) {
            return i;
        }
    }
    return null;
}

/// Naive byte-by-byte reverse search for 1 byte (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memrchr`.
pub fn naive_memrchr(n1: u8, haystack: []const u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == n1) {
            return i;
        }
    }
    return null;
}

/// Naive byte-by-byte forward search for 2 bytes (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memchr2`.
pub fn naive_memchr2(n1: u8, n2: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        const b = haystack[i];
        if (b == n1 || b == n2) {
            return i;
        }
    }
    return null;
}

/// Naive byte-by-byte reverse search for 2 bytes (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memrchr2`.
pub fn naive_memrchr2(n1: u8, n2: u8, haystack: []const u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        const b = haystack[i];
        if (b == n1 || b == n2) {
            return i;
        }
    }
    return null;
}

/// Naive byte-by-byte forward search for 3 bytes (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memchr3`.
pub fn naive_memchr3(n1: u8, n2: u8, n3: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        const b = haystack[i];
        if (b == n1 || b == n2 || b == n3) {
            return i;
        }
    }
    return null;
}

/// Naive byte-by-byte reverse search for 3 bytes (reference oracle).
///
/// Mirrors `src/tests/memchr/naive.rs::memrchr3`.
pub fn naive_memrchr3(n1: u8, n2: u8, n3: u8, haystack: []const u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        const b = haystack[i];
        if (b == n1 || b == n2 || b == n3) {
            return i;
        }
    }
    return null;
}

/// Naive count of occurrences of `n1` in `haystack` (reference oracle).
pub fn naive_count(n1: u8, haystack: []const u8): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == n1) {
            c += 1;
        }
    }
    return c;
}

/// Naive forward substring search (reference oracle).
///
/// Mirrors `src/tests/substring/naive.rs::find`.
pub fn naive_memmem_find(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return 0;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    const limit = haystack.len - needle.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
        }
        if (matched) {
            return i;
        }
    }
    return null;
}

/// Naive reverse substring search (reference oracle).
///
/// Mirrors `src/tests/substring/naive.rs::rfind`.
pub fn naive_memmem_rfind(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) {
        return haystack.len;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let i: usize = haystack.len - needle.len + 1;
    while (i > 0) {
        i -= 1;
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
        }
        if (matched) {
            return i;
        }
    }
    return null;
}

/// Helper to compare two `usize?` results for equality.
pub fn opt_usize_eq(a: usize?, b: usize?): bool {
    if (av := a) {
        if (bv := b) {
            return av == bv;
        }
        return false;
    }
    if (_ := b) {
        return false;
    }
    return true;
}

/// Ported from Rust `macro_rules! define_memchr_quickcheck!` (`src/tests/memchr/prop.rs:4-323`).
///
/// Verifies that a 1-byte forward/reverse/count implementation matches the naive oracle.
pub fn verify_memchr_one(
    n1: u8,
    haystack: []const u8,
    got_fwd: usize?,
    got_rev: usize?,
    got_count: usize,
): bool {
    const exp_fwd = naive_memchr(n1, haystack);
    const exp_rev = naive_memrchr(n1, haystack);
    const exp_count = naive_count(n1, haystack);
    return opt_usize_eq(got_fwd, exp_fwd) && opt_usize_eq(got_rev, exp_rev) && got_count == exp_count;
}

/// Ported from Rust `macro_rules! define_memchr_quickcheck!` (`src/tests/memchr/prop.rs`).
///
/// Verifies that a 2-byte forward/reverse implementation matches the naive oracle.
pub fn verify_memchr_two(
    n1: u8,
    n2: u8,
    haystack: []const u8,
    got_fwd: usize?,
    got_rev: usize?,
): bool {
    const exp_fwd = naive_memchr2(n1, n2, haystack);
    const exp_rev = naive_memrchr2(n1, n2, haystack);
    return opt_usize_eq(got_fwd, exp_fwd) && opt_usize_eq(got_rev, exp_rev);
}

/// Ported from Rust `macro_rules! define_memchr_quickcheck!` (`src/tests/memchr/prop.rs`).
///
/// Verifies that a 3-byte forward/reverse implementation matches the naive oracle.
pub fn verify_memchr_three(
    n1: u8,
    n2: u8,
    n3: u8,
    haystack: []const u8,
    got_fwd: usize?,
    got_rev: usize?,
): bool {
    const exp_fwd = naive_memchr3(n1, n2, n3, haystack);
    const exp_rev = naive_memrchr3(n1, n2, n3, haystack);
    return opt_usize_eq(got_fwd, exp_fwd) && opt_usize_eq(got_rev, exp_rev);
}

/// Ported from Rust `macro_rules! define_substring_forward_quickcheck!`
/// (`src/tests/substring/prop.rs:15-44`).
///
/// Verifies that a forward substring search result matches the naive oracle.
pub fn verify_substring_forward(
    haystack: []const u8,
    needle: []const u8,
    got: usize?,
): bool {
    return opt_usize_eq(got, naive_memmem_find(haystack, needle));
}

/// Ported from Rust `macro_rules! define_substring_reverse_quickcheck!`
/// (`src/tests/substring/prop.rs:46-75`).
///
/// Verifies that a reverse substring search result matches the naive oracle.
pub fn verify_substring_reverse(
    haystack: []const u8,
    needle: []const u8,
    got: usize?,
): bool {
    return opt_usize_eq(got, naive_memmem_rfind(haystack, needle));
}

/// Checks whether standard runtime CPU feature detection is enabled.
@cfg(FEATURE_STD)
pub fn has_std_feature(): bool {
    return true;
}

/// Checks whether standard runtime CPU feature detection is disabled (`no_std`).
@cfg(not(FEATURE_STD))
pub fn has_std_feature(): bool {
    return false;
}

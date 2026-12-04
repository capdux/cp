// Source: crates.io/memchr (https://github.com/BurntSushi/memchr)
// Fast latency-optimized byte equality (`is_prefix`, `is_suffix`, `is_equal`,
// `is_equal_raw`) and Rabin-Karp forward/reverse rolling-hash substring search,
// mirrored from `src/arch/all/mod.rs` and `src/arch/all/rabinkarp.rs`.

const FEATURE_FAST_MEMCMP: bool = true;

// ============================================================================
// Latency-Optimized Equality & Prefix/Suffix Helpers (`src/arch/all/mod.rs`)
// ============================================================================

/// Reads an unaligned little-endian `u32` from `buf[offset .. offset + 4]`.
fn read_u32_unaligned(buf: []const u8, offset: usize): u32 {
    const b0 = buf[offset] as u32;
    const b1 = (buf[offset + 1] as u32) << 8;
    const b2 = (buf[offset + 2] as u32) << 16;
    const b3 = (buf[offset + 3] as u32) << 24;
    return b0 | b1 | b2 | b3;
}

/// Reads an unaligned little-endian `u16` from `buf[offset .. offset + 2]`.
fn read_u16_unaligned(buf: []const u8, offset: usize): u16 {
    const b0 = buf[offset] as u16;
    const b1 = (buf[offset + 1] as u16) << 8;
    return b0 | b1;
}

/// Compares `n` bytes starting at `x[x_off..]` and `y[y_off..]` for equality
/// using latency-optimized 4-byte / 2-byte / 1-byte unaligned loads.
///
/// Mirrors Rust `memchr::arch::all::is_equal_raw`.
@cfg(FEATURE_FAST_MEMCMP)
pub fn is_equal_raw(x: []const u8, x_off: usize, y: []const u8, y_off: usize, n: usize): bool {
    let xi = x_off;
    let yi = y_off;
    let rem = n;
    while (rem >= 4) {
        if (read_u32_unaligned(x, xi) != read_u32_unaligned(y, yi)) {
            return false;
        }
        xi += 4;
        yi += 4;
        rem -= 4;
    }
    if (rem >= 2) {
        if (read_u16_unaligned(x, xi) != read_u16_unaligned(y, yi)) {
            return false;
        }
        xi += 2;
        yi += 2;
        rem -= 2;
    }
    if (rem > 0) {
        if (x[xi] != y[yi]) {
            return false;
        }
    }
    return true;
}

/// Fallback byte-by-byte equality when `FEATURE_FAST_MEMCMP` is disabled.
@cfg(not(FEATURE_FAST_MEMCMP))
pub fn is_equal_raw(x: []const u8, x_off: usize, y: []const u8, y_off: usize, n: usize): bool {
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (x[x_off + i] != y[y_off + i]) {
            return false;
        }
    }
    return true;
}

/// Compares corresponding bytes in `x` and `y` for equality.
///
/// Mirrors Rust `memchr::arch::all::is_equal`.
pub fn is_equal(x: []const u8, y: []const u8): bool {
    if (x.len != y.len) {
        return false;
    }
    return is_equal_raw(x, 0, y, 0, x.len);
}

/// Returns `true` if and only if `needle` is a prefix of `haystack`.
///
/// Mirrors Rust `memchr::arch::all::is_prefix`.
pub fn is_prefix(haystack: []const u8, needle: []const u8): bool {
    if (needle.len > haystack.len) {
        return false;
    }
    return is_equal_raw(haystack, 0, needle, 0, needle.len);
}

/// Returns `true` if and only if `needle` is a suffix of `haystack`.
///
/// Mirrors Rust `memchr::arch::all::is_suffix`.
pub fn is_suffix(haystack: []const u8, needle: []const u8): bool {
    if (needle.len > haystack.len) {
        return false;
    }
    return is_equal_raw(haystack, haystack.len - needle.len, needle, 0, needle.len);
}

// ============================================================================
// Rabin-Karp Rolling Hash (`src/arch/all/rabinkarp.rs`)
// ============================================================================

/// A 32-bit Rabin-Karp rolling hash (ESMAJ base-2 shift-and-add hash).
///
/// Mirrors Rust `memchr::arch::all::rabinkarp::Hash`.
@[Copy, Clone, Debug, Default, PartialEq, Eq, Hash]
pub struct RabinKarpHash {
    /// Current 32-bit hash accumulator.
    pub value: u32 = 0,

    /// Creates a new hash representing the empty string (`0`).
    pub static fn new(): RabinKarpHash {
        return RabinKarpHash { value: 0 };
    }

    /// Computes the forward hash of `slice[start..end]`.
    pub static fn forward(slice: []const u8, start: usize, end: usize): RabinKarpHash {
        let h = RabinKarpHash.new();
        let cur = start;
        while (cur < end) : (cur += 1) {
            h.add(slice[cur]);
        }
        return h;
    }

    /// Computes the reverse hash of `slice[start..end]` (scanning from `end - 1` down to `start`).
    pub static fn reverse(slice: []const u8, start: usize, end: usize): RabinKarpHash {
        let h = RabinKarpHash.new();
        let cur = end;
        while (cur > start) {
            cur -= 1;
            h.add(slice[cur]);
        }
        return h;
    }

    /// Adds a single `byte` to this rolling hash (`h = (h << 1) +% byte`).
    pub fn add(*_, byte: u8) {
        _.value = (_.value << 1) +% (byte as u32);
    }

    /// Removes `byte` from the leading edge of the rolling window using `hash_2pow`.
    pub fn del(*_, hash_2pow: u32, byte: u8) {
        _.value = _.value -% ((byte as u32) *% hash_2pow);
    }

    /// Rolls the hash window by removing `old_byte` and adding `new_byte`.
    pub fn roll(*_, hash_2pow: u32, old_byte: u8, new_byte: u8) {
        _.del(hash_2pow, old_byte);
        _.add(new_byte);
    }

    /// Returns `true` if two hashes are equal.
    pub fn eq(other: RabinKarpHash): bool {
        return _.value == other.value;
    }
}

/// Forward substring searcher using the Rabin-Karp rolling-hash algorithm.
///
/// Offers minimal construction cost and `O(1)` space, making it ideal for
/// short haystacks (`len < 16` or `< 64`) where SIMD/Two-Way setup overhead
/// would dominate.
///
/// Mirrors Rust `memchr::arch::all::rabinkarp::Finder`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RabinKarpFinder {
    /// Precomputed hash of the needle.
    hash: RabinKarpHash,
    /// `2^(needle.len - 1)` mod `2^32` for removing the outgoing byte from the rolling window.
    hash_2pow: u32,

    /// Creates a new Rabin-Karp forward searcher for `needle`.
    pub static fn new(needle: []const u8): RabinKarpFinder {
        let s = RabinKarpFinder {
            hash: RabinKarpHash.new(),
            hash_2pow: 1,
        };
        if (needle.len == 0) {
            return s;
        }
        s.hash.add(needle[0]);
        let i: usize = 1;
        while (i < needle.len) : (i += 1) {
            s.hash.add(needle[i]);
            s.hash_2pow = s.hash_2pow << 1;
        }
        return s;
    }

    /// Returns the precomputed needle hash.
    pub fn needle_hash(): u32 {
        return _.hash.value;
    }

    /// Returns the rolling subtraction factor `2^(n-1)`.
    pub fn factor(): u32 {
        return _.hash_2pow;
    }

    /// Returns the first occurrence of `needle` in `haystack`, or `null`.
    ///
    /// `needle` must match the slice passed to `RabinKarpFinder.new`.
    pub fn find(haystack: []const u8, needle: []const u8): usize? {
        return _.find_range(haystack, 0, haystack.len, needle);
    }

    /// Searches `haystack[hstart..hend]` forward for `needle`.
    ///
    /// Mirrors Rust `RabinKarpFinder::find_raw`.
    pub fn find_range(haystack: []const u8, hstart: usize, hend: usize, needle: []const u8): usize? {
        const hlen = hend - hstart;
        const nlen = needle.len;
        if (nlen > hlen) {
            return null;
        }
        if (nlen == 0) {
            return hstart;
        }
        let cur = hstart;
        const last_start = hend - nlen;
        let hash = RabinKarpHash.forward(haystack, cur, cur + nlen);
        while (true) {
            if (_.hash.value == hash.value && is_equal_raw(haystack, cur, needle, 0, nlen)) {
                return cur;
            }
            if (cur >= last_start) {
                return null;
            }
            hash.roll(_.hash_2pow, haystack[cur], haystack[cur + nlen]);
            cur += 1;
        }
    }
}

/// Reverse substring searcher using the Rabin-Karp rolling-hash algorithm.
///
/// Mirrors Rust `memchr::arch::all::rabinkarp::FinderRev`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RabinKarpFinderRev {
    /// Underlying hash and factor computed over the reversed needle.
    inner: RabinKarpFinder,

    /// Creates a new Rabin-Karp reverse searcher for `needle`.
    pub static fn new(needle: []const u8): RabinKarpFinderRev {
        let s = RabinKarpFinder {
            hash: RabinKarpHash.new(),
            hash_2pow: 1,
        };
        if (needle.len == 0) {
            return RabinKarpFinderRev { inner: s };
        }
        let idx = needle.len - 1;
        s.hash.add(needle[idx]);
        while (idx > 0) {
            idx -= 1;
            s.hash.add(needle[idx]);
            s.hash_2pow = s.hash_2pow << 1;
        }
        return RabinKarpFinderRev { inner: s };
    }

    /// Returns the last occurrence of `needle` in `haystack`, or `null`.
    ///
    /// `needle` must match the slice passed to `RabinKarpFinderRev.new`.
    pub fn rfind(haystack: []const u8, needle: []const u8): usize? {
        return _.rfind_range(haystack, 0, haystack.len, needle);
    }

    /// Searches `haystack[hstart..hend]` backward for `needle`.
    ///
    /// Mirrors Rust `RabinKarpFinderRev::rfind_raw`.
    pub fn rfind_range(haystack: []const u8, hstart: usize, hend: usize, needle: []const u8): usize? {
        const hlen = hend - hstart;
        const nlen = needle.len;
        if (nlen > hlen) {
            return null;
        }
        if (nlen == 0) {
            return hend;
        }
        let cur = hend - nlen;
        let hash = RabinKarpHash.reverse(haystack, cur, cur + nlen);
        while (true) {
            if (_.inner.hash.value == hash.value && is_equal_raw(haystack, cur, needle, 0, nlen)) {
                return cur;
            }
            if (cur <= hstart) {
                return null;
            }
            cur -= 1;
            hash.roll(_.inner.hash_2pow, haystack[cur + nlen], haystack[cur]);
        }
    }
}

/// Returns `true` when Rabin-Karp is expected to be faster than heavier algorithms
/// (i.e. `haystack.len < 16`).
///
/// Mirrors Rust `memchr::arch::all::rabinkarp::is_fast`.
pub fn rabinkarp_is_fast(haystack: []const u8, _needle: []const u8): bool {
    return haystack.len < 16;
}

// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Fast single-byte and literal search routines (1:1 port of `src/find_byte.rs`).

const FEATURE_PERF_LITERAL: bool = true;

/// Searches for the given `needle` byte in `haystack`.
///
/// If the `FEATURE_PERF_LITERAL` feature is enabled, this uses an unrolled
/// word-aligned scan (equivalent to `memchr::memchr`). Otherwise, it falls back
/// to the naive byte-at-a-time implementation.
pub fn findByte(needle: u8, haystack: []const u8): usize? {
    return findByteFast(needle, haystack);
}

/// Fast word-chunked single-byte scan (`@cfg(FEATURE_PERF_LITERAL)`).
@cfg(FEATURE_PERF_LITERAL)
pub fn findByteFast(needle: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    let len: usize = haystack.len;
    while (i + 8 <= len) {
        if (haystack[i] == needle) return i;
        if (haystack[i + 1] == needle) return i + 1;
        if (haystack[i + 2] == needle) return i + 2;
        if (haystack[i + 3] == needle) return i + 3;
        if (haystack[i + 4] == needle) return i + 4;
        if (haystack[i + 5] == needle) return i + 5;
        if (haystack[i + 6] == needle) return i + 6;
        if (haystack[i + 7] == needle) return i + 7;
        i = i + 8;
    }
    while (i < len) {
        if (haystack[i] == needle) return i;
        i = i + 1;
    }
    return null;
}

/// Naive byte-at-a-time single-byte scan (fallback when `perf-literal` is disabled).
pub fn findByteNaive(needle: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) {
            return i;
        }
        i = i + 1;
    }
    return null;
}

/// Searches for the first occurrence of either `n1` or `n2` in `haystack`.
@cfg(FEATURE_PERF_LITERAL)
pub fn findByte2(n1: u8, n2: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    let len: usize = haystack.len;
    while (i < len) {
        let b: u8 = haystack[i];
        if (b == n1 || b == n2) {
            return i;
        }
        i = i + 1;
    }
    return null;
}

/// Searches for the first occurrence of `n1`, `n2`, or `n3` in `haystack`.
@cfg(FEATURE_PERF_LITERAL)
pub fn findByte3(n1: u8, n2: u8, n3: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    let len: usize = haystack.len;
    while (i < len) {
        let b: u8 = haystack[i];
        if (b == n1 || b == n2 || b == n3) {
            return i;
        }
        i = i + 1;
    }
    return null;
}

/// Searches backwards from the end of `haystack` for the last occurrence of `needle`.
pub fn rfindByte(needle: u8, haystack: []const u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i = i - 1;
        if (haystack[i] == needle) {
            return i;
        }
    }
    return null;
}

/// Searches for the first occurrence of the byte substring `needle` in `haystack`.
///
/// Uses `findByte` to accelerate locating candidate starting positions of the first byte.
pub fn findSubslice(needle: []const u8, haystack: []const u8): usize? {
    if (needle.len == 0) {
        return 0;
    }
    if (needle.len > haystack.len) {
        return null;
    }
    let first: u8 = needle[0];
    let last_idx: usize = needle.len - 1;
    let last_byte: u8 = needle[last_idx];
    let limit: usize = haystack.len - needle.len;
    let pos: usize = 0;
    while (pos <= limit) {
        let found = findByte(first, haystack[pos..limit + 1]);
        if (off := found) {
            let start: usize = pos + off;
            if (haystack[start + last_idx] == last_byte) {
                let k: usize = 1;
                let matched: bool = true;
                while (k < last_idx) {
                    if (haystack[start + k] != needle[k]) {
                        matched = false;
                        break;
                    }
                    k = k + 1;
                }
                if (matched) {
                    return start;
                }
            }
            pos = start + 1;
        } else {
            return null;
        }
    }
    return null;
}

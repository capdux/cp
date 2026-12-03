// Source: crates.io/strsim (https://github.com/rapidfuzz/strsim-rs)
/// String similarity and edit-distance metrics (1:1 port of Rust `strsim` v0.11.1).
///
/// Implements the complete suite of string and sequence similarity metrics from
/// `strsim-rs` with zero heap allocations:
///
/// - **Hamming distance**: `hamming` (SIMD-accelerated byte-level), `hammingUtf8`,
///   and `generic_hamming` / `genericHamming` returning `HammingResult` / `StrSimError`.
/// - **Levenshtein distance**: `levenshtein`, `levenshteinUtf8`, `generic_levenshtein`,
///   `normalized_levenshtein`, and `normalizedLevenshteinBps`.
/// - **Optimal String Alignment (OSA)**: `osaDistance`, `osa_distance`, `generic_osa_distance`.
/// - **True Damerau–Levenshtein**: `damerau_levenshtein`, `generic_damerau_levenshtein`,
///   and `normalized_damerau_levenshtein` using the linear-space Chunchun Zhao & Sartaj Sahni
///   algorithm backed by `HybridGrowingHashmapChar` and `GrowingHashmapChar`.
/// - **Jaro & Jaro–Winkler**: `jaro`, `generic_jaro`, `jaro_winkler`, `generic_jaro_winkler`,
///   `jaroBps`, and `jaroWinklerBps`.
/// - **Sørensen–Dice**: `sorensen_dice` (with Unicode whitespace filtering and bigram multiset
///   intersection), `bigrams` / `BigramsIter`, and `sorensenDiceBps`.
/// - **Migrated `macro_rules! assert_delta!`**: `withinDelta`, `withinDefaultDelta`,
///   `assertDelta`, and `assertDeltaDefault`.

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag enabling full UTF-8 scalar decoding for string metrics.
pub const FEATURE_UNICODE: bool = true;

/// Returns `true` when standard library support (`FEATURE_STD`) is enabled.
@cfg(FEATURE_STD)
pub fn strsimHasStd(): bool {
    return true;
}

/// Returns `false` when built in `no_std` mode (`not(FEATURE_STD)`).
@cfg(not(FEATURE_STD))
pub fn strsimHasStd(): bool {
    return false;
}

// ============================================================================
// Constants & Preserved SIMD/Zero-Heap Fast-Path API
// ============================================================================

type SsmVec16 = @Vector(16, u8);

/// Maximum sequence length supported by the zero-heap stack DP buffers.
pub const STRSIM_MAX_LEN: usize = 128;

/// Maximum number of Unicode scalar values buffered for stack-allocated UTF-8 metrics.
pub const STRSIM_MAX_CHARS: usize = 256;

/// Default floating-point tolerance (`1e-5`) used by the migrated `assert_delta!` helper.
pub const DEFAULT_ASSERT_DELTA: f64 = 0.00001;

/// Maximum open-addressing capacity of the zero-heap `GrowingHashmapChar`.
pub const GROWING_HASHMAP_MAX_CAP: usize = 256;

fn ssmMin2(a: usize, b: usize): usize {
    return if (a < b) { a } else { b };
}

fn ssmMax2(a: usize, b: usize): usize {
    return if (a > b) { a } else { b };
}

fn ssmMin3(a: usize, b: usize, c: usize): usize {
    const m = if (a < b) { a } else { b };
    return if (m < c) { m } else { c };
}

fn ssmMin4(a: usize, b: usize, c: usize, d: usize): usize {
    return ssmMin2(ssmMin2(a, b), ssmMin2(c, d));
}

fn ssmMin2Isize(a: isize, b: isize): isize {
    return if (a < b) { a } else { b };
}

fn ssmMin3Isize(a: isize, b: isize, c: isize): isize {
    return ssmMin2Isize(ssmMin2Isize(a, b), c);
}

fn ssmAbsF64(x: f64): f64 {
    return if (x < 0.0) { -x } else { x };
}

/// Hamming distance between equal-length strings; returns `null` if lengths differ.
///
/// Accelerated with 16-lane `@Vector(16, u8)` SIMD comparison.
pub fn hamming(a: string, b: string): usize? {
    if (a.len != b.len) { return null; }
    let dist: usize = 0;
    let i: usize = 0;
    const len = a.len;
    const ones: SsmVec16 = @splat(1 as u8);
    const zeros: SsmVec16 = @splat(0 as u8);
    while (i + 16 <= len) {
        let acc: SsmVec16 = zeros;
        let step: usize = 0;
        while (step < 255 && i + 16 <= len) {
            const va: SsmVec16 = a[i .. i + 16][0..16].*;
            const vb: SsmVec16 = b[i .. i + 16][0..16].*;
            const diff: SsmVec16 = @select(u8, va != vb, ones, zeros);
            acc = acc + diff;
            i += 16;
            step += 1;
        }
        const lanes: [16]u8 = acc;
        let k: usize = 0;
        while (k < 16) {
            dist += lanes[k] as usize;
            k += 1;
        }
    }
    while (i < len) {
        if (a[i] != b[i]) { dist = dist + 1; }
        i = i + 1;
    }
    return dist;
}

/// Levenshtein edit distance (O(min(n,m)) space, zero heap, supports strings up to 128 bytes).
pub fn levenshtein(a: string, b: string): usize {
    const n = if (a.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { a.len };
    const m = if (b.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { b.len };
    if (n == 0) { return m; }
    if (m == 0) { return n; }

    let prev: [129]usize = undefined;
    let curr: [129]usize = undefined;
    let j: usize = 0;
    while (j <= m) {
        prev[j] = j;
        j = j + 1;
    }

    let i: usize = 1;
    while (i <= n) {
        curr[0] = i;
        let k: usize = 1;
        while (k <= m) {
            const cost: usize = if (a[i - 1] == b[k - 1]) { 0 } else { 1 };
            curr[k] = ssmMin3(prev[k] + 1, curr[k - 1] + 1, prev[k - 1] + cost);
            k = k + 1;
        }
        @memcpy(prev[0 .. m + 1], curr[0 .. m + 1]);
        i = i + 1;
    }
    return prev[m];
}

/// Optimal String Alignment (restricted Damerau-Levenshtein) distance with adjacent transposition cost 1.
pub fn osaDistance(a: string, b: string): usize {
    const n = if (a.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { a.len };
    const m = if (b.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { b.len };
    if (n == 0) { return m; }
    if (m == 0) { return n; }

    let prev2: [129]usize = undefined;
    let prev1: [129]usize = undefined;
    let curr: [129]usize = undefined;
    let j: usize = 0;
    while (j <= m) {
        prev1[j] = j;
        prev2[j] = 0;
        j = j + 1;
    }

    let i: usize = 1;
    while (i <= n) {
        curr[0] = i;
        let k: usize = 1;
        while (k <= m) {
            const cost: usize = if (a[i - 1] == b[k - 1]) { 0 } else { 1 };
            let best = ssmMin3(prev1[k] + 1, curr[k - 1] + 1, prev1[k - 1] + cost);
            if (i > 1 && k > 1 && a[i - 1] == b[k - 2] && a[i - 2] == b[k - 1]) {
                const trans = prev2[k - 2] + 1;
                if (trans < best) { best = trans; }
            }
            curr[k] = best;
            k = k + 1;
        }
        @memcpy(prev2[0 .. m + 1], prev1[0 .. m + 1]);
        @memcpy(prev1[0 .. m + 1], curr[0 .. m + 1]);
        i = i + 1;
    }
    return prev1[m];
}

/// Normalized Levenshtein similarity in basis points `0..10000` (10000 = identical).
pub fn normalizedLevenshteinBps(a: string, b: string): u32 {
    if (a.len == 0 && b.len == 0) { return 10000; }
    const max_len: u64 = (if (a.len > b.len) { a.len } else { b.len }) as u64;
    const dist: u64 = levenshtein(a, b) as u64;
    if (dist >= max_len) { return 0; }
    return (((max_len - dist) * 10000) / max_len) as u32;
}

/// Jaro similarity in basis points `0..10000` (10000 = identical).
pub fn jaroBps(a: string, b: string): u32 {
    const n = if (a.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { a.len };
    const m = if (b.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { b.len };
    if (n == 0 && m == 0) { return 10000; }
    if (n == 0 || m == 0) { return 0; }

    const max_nm = if (n > m) { n } else { m };
    const match_dist: usize = if (max_nm >= 2) { (max_nm / 2) - 1 } else { 0 };

    let a_matched: [128]bool = undefined;
    let b_matched: [128]bool = undefined;
    let init_i: usize = 0;
    while (init_i < n) { a_matched[init_i] = false; init_i = init_i + 1; }
    let init_j: usize = 0;
    while (init_j < m) { b_matched[init_j] = false; init_j = init_j + 1; }

    let matches: u64 = 0;
    let i: usize = 0;
    while (i < n) {
        const start = if (i > match_dist) { i - match_dist } else { 0 };
        const end_excl = if (i + match_dist + 1 < m) { i + match_dist + 1 } else { m };
        let j = start;
        while (j < end_excl) {
            if (!b_matched[j] && a[i] == b[j]) {
                a_matched[i] = true;
                b_matched[j] = true;
                matches = matches + 1;
                break;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    if (matches == 0) { return 0; }

    let transpositions: u64 = 0;
    let k: usize = 0;
    let ii: usize = 0;
    while (ii < n) {
        if (a_matched[ii]) {
            while (k < m && !b_matched[k]) { k = k + 1; }
            if (k < m && a[ii] != b[k]) {
                transpositions = transpositions + 1;
            }
            k = k + 1;
        }
        ii = ii + 1;
    }

    const t = transpositions / 2;
    const term1 = (matches * 10000) / (n as u64);
    const term2 = (matches * 10000) / (m as u64);
    const term3 = ((matches - t) * 10000) / matches;
    return ((term1 + term2 + term3) / 3) as u32;
}

/// Jaro-Winkler similarity in basis points `0..10000` (prefix boost p=0.1, up to 4 chars).
pub fn jaroWinklerBps(a: string, b: string): u32 {
    const jaro_val: u64 = jaroBps(a, b) as u64;
    if (jaro_val <= 7000) { return jaro_val as u32; }
    const max_pref = if (a.len < b.len) { a.len } else { b.len };
    const limit = if (max_pref > 4) { 4 } else { max_pref };
    let pref: u64 = 0;
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) {
        pref = pref + 1;
        i = i + 1;
    }
    const boost = (pref * (10000 - jaro_val)) / 10;
    const res = jaro_val + boost;
    return if (res > 10000) { 10000 } else { res as u32 };
}

/// Sorensen-Dice bigram similarity in basis points `0..10000`.
pub fn sorensenDiceBps(a: string, b: string): u32 {
    const n = if (a.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { a.len };
    const m = if (b.len > STRSIM_MAX_LEN) { STRSIM_MAX_LEN } else { b.len };
    if (n == 0 && m == 0) { return 10000; }
    if (n < 2 || m < 2) {
        if (n == 1 && m == 1 && a[0] == b[0]) { return 10000; }
        return 0;
    }
    let used: [128]bool = undefined;
    let init_j: usize = 0;
    while (init_j < m - 1) { used[init_j] = false; init_j = init_j + 1; }

    let inter: u64 = 0;
    let i: usize = 0;
    while (i + 1 < n) {
        let j: usize = 0;
        while (j + 1 < m) {
            if (!used[j] && a[i] == b[j] && a[i + 1] == b[j + 1]) {
                used[j] = true;
                inter = inter + 1;
                break;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    const total: u64 = ((n - 1) + (m - 1)) as u64;
    return ((2 * inter * 10000) / total) as u32;
}

// ============================================================================
// Core Traits (`Default`, `Display`, `StdError`) & Error Types (`StrSimError`)
// ============================================================================

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// Human-readable formatting contract (mirrors `std::fmt::Display`).
pub trait Display {
    /// Returns the human-readable description string for this value.
    fn fmt(): string;
}

/// Standard error trait (mirrors `std::error::Error`).
pub trait StdError {
    /// Returns a short description of this error.
    fn description(): string;
}

/// Error returned by string similarity metrics that require equal-length inputs.
///
/// Mirrors Rust `strsim::StrSimError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StrSimError {
    /// Two sequences of differing lengths were provided to a metric (such as Hamming)
    /// that requires sequences of equal length.
    DifferentLengthArgs = 0,

    /// Internal helper returning the canonical error message string.
    pub fn message(): string {
        return match (_) {
            StrSimError.DifferentLengthArgs => "Differing length arguments provided",
        };
    }
}

impl Display for StrSimError {
    pub fn fmt(): string {
        return _.message();
    }
}

@cfg(FEATURE_STD)
impl StdError for StrSimError {
    pub fn description(): string {
        return _.message();
    }
}

/// Result type returned by `generic_hamming` and `hammingUtf8`.
///
/// Mirrors Rust `pub type HammingResult = Result<usize, StrSimError>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HammingResult {
    /// `true` when the computation succeeded and `value` holds the Hamming distance.
    pub is_ok: bool,
    /// The computed Hamming distance when `is_ok == true`.
    pub value: usize,
    /// The error variant when `is_ok == false`.
    pub err: StrSimError,

    /// Construct a successful `HammingResult`.
    pub static fn ok(dist: usize): HammingResult {
        return HammingResult {
            is_ok: true,
            value: dist,
            err: StrSimError.DifferentLengthArgs,
        };
    }

    /// Construct a failed `HammingResult` with the given `StrSimError`.
    pub static fn fail(e: StrSimError): HammingResult {
        return HammingResult {
            is_ok: false,
            value: 0,
            err: e,
        };
    }

    /// Return `true` if the result is `Ok`.
    pub fn isOk(): bool {
        return _.is_ok;
    }

    /// Return `true` if the result is `Err`.
    pub fn isErr(): bool {
        return !_.is_ok;
    }

    /// Return the distance if `Ok`, or `fallback` if `Err`.
    pub fn unwrapOr(fallback: usize): usize {
        if (_.is_ok) {
            return _.value;
        }
        return fallback;
    }
}

// ============================================================================
// UTF-8 Character Iterator & Bigram Iterator (`Utf8Chars`, `Bigram`, `BigramsIter`)
// ============================================================================

/// Zero-heap streaming UTF-8 scalar value iterator over a `string`.
///
/// Mirrors Rust `std::str::Chars`. Invalid UTF-8 byte sequences yield `U+FFFD`
/// and advance by 1 byte so iteration always terminates.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8Chars {
    data: string,
    pos: usize,

    /// Create a new UTF-8 character iterator at byte offset `0`.
    pub static fn init(s: string): Utf8Chars {
        return Utf8Chars {
            data: s,
            pos: 0,
        };
    }

    /// Decode and return the next Unicode scalar value (`u32`), or `null` at end of string.
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) {
            return null;
        }
        const b0: u8 = _.data[_.pos];
        if (b0 < 0x80) {
            _.pos += 1;
            return b0 as u32;
        }
        if (b0 >= 0xC2 && b0 <= 0xDF && _.pos + 1 < _.data.len) {
            const b1: u8 = _.data[_.pos + 1];
            if ((b1 & 0xC0) == 0x80) {
                _.pos += 2;
                return (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            }
        } else if (b0 >= 0xE0 && b0 <= 0xEF && _.pos + 2 < _.data.len) {
            const b1: u8 = _.data[_.pos + 1];
            const b2: u8 = _.data[_.pos + 2];
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
                const cp: u32 = (((b0 & 0x0F) as u32) << 12) |
                    (((b1 & 0x3F) as u32) << 6) |
                    ((b2 & 0x3F) as u32);
                if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                    _.pos += 3;
                    return cp;
                }
            }
        } else if (b0 >= 0xF0 && b0 <= 0xF4 && _.pos + 3 < _.data.len) {
            const b1: u8 = _.data[_.pos + 1];
            const b2: u8 = _.data[_.pos + 2];
            const b3: u8 = _.data[_.pos + 3];
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
                const cp: u32 = (((b0 & 0x07) as u32) << 18) |
                    (((b1 & 0x3F) as u32) << 12) |
                    (((b2 & 0x3F) as u32) << 6) |
                    ((b3 & 0x3F) as u32);
                if (cp >= 0x10000 && cp <= 0x10FFFF) {
                    _.pos += 4;
                    return cp;
                }
            }
        }
        _.pos += 1;
        return 0xFFFD;
    }

    /// Count the remaining Unicode scalar values without mutating `_.pos`.
    pub fn count(): usize {
        let copy = Utf8Chars {
            data: _.data,
            pos: _.pos,
        };
        let n: usize = 0;
        while (copy.next() != null) {
            n += 1;
        }
        return n;
    }

    /// Advance the iterator by up to `n` Unicode scalar values.
    pub fn skip(*_, n: usize) {
        let k: usize = 0;
        while (k < n) {
            if (_.next() == null) {
                break;
            }
            k += 1;
        }
    }
}

/// Decode up to `out.len` Unicode scalar values from UTF-8 `s` into `out`.
/// Returns the number of scalar values written.
pub fn decodeUtf8Chars(s: string, out: []u32): usize {
    let it = Utf8Chars.init(s);
    let n: usize = 0;
    while (n < out.len) {
        const ch = it.next();
        if (ch == null) {
            break;
        }
        out[n] = ch.?;
        n += 1;
    }
    return n;
}

/// Count the total number of Unicode scalar values in UTF-8 string `s`.
pub fn utf8CharCount(s: string): usize {
    let it = Utf8Chars.init(s);
    return it.count();
}

/// Return `true` if `cp` is a Unicode `White_Space` codepoint (matching Rust `char::is_whitespace`).
pub fn isUnicodeWhitespace(cp: u32): bool {
    if (cp == 0x20 || (cp >= 0x09 && cp <= 0x0D)) {
        return true;
    }
    if (cp < 0x80) {
        return false;
    }
    return cp == 0x0085 || cp == 0x00A0 || cp == 0x1680 ||
        (cp >= 0x2000 && cp <= 0x200A) ||
        cp == 0x2028 || cp == 0x2029 || cp == 0x202F ||
        cp == 0x205F || cp == 0x3000;
}

/// A pair of adjacent Unicode scalar values yielded by `BigramsIter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Bigram {
    /// First character of the bigram.
    pub first: u32,
    /// Second character of the bigram.
    pub second: u32,
}

/// Iterator yielding overlapping character bigrams from a UTF-8 string.
///
/// Mirrors Rust `bigrams(s: &str) -> impl Iterator<Item = (char, char)>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigramsIter {
    first_iter: Utf8Chars,
    second_iter: Utf8Chars,

    /// Construct a new `BigramsIter` over `s`.
    pub static fn init(s: string): BigramsIter {
        let second = Utf8Chars.init(s);
        second.skip(1);
        return BigramsIter {
            first_iter: Utf8Chars.init(s),
            second_iter: second,
        };
    }

    /// Yield the next adjacent `(first, second)` character bigram, or `null` when exhausted.
    pub fn next(*_): Bigram? {
        const a = _.first_iter.next();
        const b = _.second_iter.next();
        if (a == null || b == null) {
            return null;
        }
        return Bigram {
            first: a.?,
            second: b.?,
        };
    }
}

/// Returns a `BigramsIter` yielding overlapping character pairs from `s`.
pub fn bigrams(s: string): BigramsIter {
    return BigramsIter.init(s);
}

// ============================================================================
// Generic & UTF-8 Hamming Distance (`generic_hamming`, `hammingUtf8`)
// ============================================================================

/// Calculates the number of positions in two sequences where the elements differ.
/// Returns `HammingResult.fail(StrSimError.DifferentLengthArgs)` if lengths differ.
///
/// Mirrors Rust `strsim::generic_hamming`.
pub fn generic_hamming<T>(a: []const T, b: []const T): HammingResult {
    if (a.len != b.len) {
        return HammingResult.fail(StrSimError.DifferentLengthArgs);
    }
    let count: usize = 0;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            count += 1;
        }
        i += 1;
    }
    return HammingResult.ok(count);
}

/// CamelCase alias for `generic_hamming`.
pub fn genericHamming<T>(a: []const T, b: []const T): HammingResult {
    return generic_hamming(a, b);
}

/// Calculates the Unicode character-level Hamming distance between two UTF-8 strings.
/// Returns `HammingResult.fail(StrSimError.DifferentLengthArgs)` if character counts differ.
pub fn hammingUtf8(a: string, b: string): HammingResult {
    let ita = Utf8Chars.init(a);
    let itb = Utf8Chars.init(b);
    let count: usize = 0;
    while (true) {
        const ca = ita.next();
        const cb = itb.next();
        if (ca == null && cb == null) {
            return HammingResult.ok(count);
        }
        if (ca == null || cb == null) {
            return HammingResult.fail(StrSimError.DifferentLengthArgs);
        }
        if (ca.? != cb.?) {
            count += 1;
        }
    }
    return HammingResult.ok(count);
}

// ============================================================================
// Jaro & Jaro-Winkler Similarity (`generic_jaro`, `jaro`, `generic_jaro_winkler`, `jaro_winkler`)
// ============================================================================

/// Calculates the Jaro similarity between two sequences.
/// The returned value is between `0.0` and `1.0` (higher value means more similar).
///
/// Mirrors Rust `strsim::generic_jaro`.
pub fn generic_jaro<T>(a: []const T, b: []const T): f64 {
    const a_len: usize = if (a.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { a.len };
    const b_len: usize = if (b.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { b.len };

    if (a_len == 0 && b_len == 0) {
        return 1.0;
    } else if (a_len == 0 || b_len == 0) {
        return 0.0;
    }

    const half_max: usize = ssmMax2(a_len, b_len) / 2;
    const search_range: usize = if (half_max > 0) { half_max - 1 } else { 0 };

    let a_flags: [256]bool = [false; 256];
    let b_flags: [256]bool = [false; 256];

    let matches: usize = 0;
    let i: usize = 0;
    while (i < a_len) {
        const min_bound: usize = if (i > search_range) { i - search_range } else { 0 };
        const max_bound: usize = ssmMin2(b_len, i + search_range + 1);

        let j: usize = min_bound;
        while (j < max_bound) {
            if (!b_flags[j] && a[i] == b[j]) {
                a_flags[i] = true;
                b_flags[j] = true;
                matches += 1;
                break;
            }
            j += 1;
        }
        i += 1;
    }

    if (matches == 0) {
        return 0.0;
    }

    let transpositions: usize = 0;
    let b_idx: usize = 0;
    let a_idx: usize = 0;
    while (a_idx < a_len) {
        if (a_flags[a_idx]) {
            while (b_idx < b_len && !b_flags[b_idx]) {
                b_idx += 1;
            }
            if (b_idx < b_len && a[a_idx] != b[b_idx]) {
                transpositions += 1;
            }
            b_idx += 1;
        }
        a_idx += 1;
    }
    transpositions /= 2;

    const m_f: f64 = matches as f64;
    return ((m_f / (a_len as f64)) +
        (m_f / (b_len as f64)) +
        (((matches - transpositions) as f64) / m_f)) / 3.0;
}

/// CamelCase alias for `generic_jaro`.
pub fn genericJaro<T>(a: []const T, b: []const T): f64 {
    return generic_jaro(a, b);
}

/// Calculates the Jaro similarity between two UTF-8 strings (`0.0..=1.0`).
///
/// Mirrors Rust `strsim::jaro`.
pub fn jaro(a: string, b: string): f64 {
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    return generic_jaro(a_buf[0..a_len], b_buf[0..b_len]);
}

/// Like `generic_jaro`, but gives a boost to sequences that share a common prefix (up to 4 elements).
///
/// Mirrors Rust `strsim::generic_jaro_winkler`.
pub fn generic_jaro_winkler<T>(a: []const T, b: []const T): f64 {
    const sim: f64 = generic_jaro(a, b);
    if (sim > 0.7) {
        const limit: usize = ssmMin2(4, ssmMin2(a.len, b.len));
        let prefix_length: usize = 0;
        while (prefix_length < limit && a[prefix_length] == b[prefix_length]) {
            prefix_length += 1;
        }
        return sim + 0.1 * (prefix_length as f64) * (1.0 - sim);
    }
    return sim;
}

/// CamelCase alias for `generic_jaro_winkler`.
pub fn genericJaroWinkler<T>(a: []const T, b: []const T): f64 {
    return generic_jaro_winkler(a, b);
}

/// Like `jaro`, but gives a boost to UTF-8 strings that share a common prefix (up to 4 chars).
///
/// Mirrors Rust `strsim::jaro_winkler`.
pub fn jaro_winkler(a: string, b: string): f64 {
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    return generic_jaro_winkler(a_buf[0..a_len], b_buf[0..b_len]);
}

/// CamelCase alias for `jaro_winkler`.
pub fn jaroWinkler(a: string, b: string): f64 {
    return jaro_winkler(a, b);
}

// ============================================================================
// Generic Levenshtein, Normalized Levenshtein, and UTF-8 OSA Distance
// ============================================================================

/// Calculates the minimum number of insertions, deletions, and substitutions
/// required to change sequence `a` into sequence `b`.
///
/// Mirrors Rust `strsim::generic_levenshtein`.
pub fn generic_levenshtein<T>(a: []const T, b: []const T): usize {
    const a_len: usize = if (a.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { a.len };
    const b_len: usize = if (b.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { b.len };

    let cache: [256]usize = undefined;
    let j: usize = 0;
    while (j < b_len) {
        cache[j] = j + 1;
        j += 1;
    }

    let result: usize = b_len;
    let i: usize = 0;
    while (i < a_len) {
        result = i + 1;
        let distance_b: usize = i;

        let k: usize = 0;
        while (k < b_len) {
            const cost: usize = if (a[i] == b[k]) { 0 } else { 1 };
            const distance_a: usize = distance_b + cost;
            distance_b = cache[k];
            result = ssmMin3(result + 1, distance_a, distance_b + 1);
            cache[k] = result;
            k += 1;
        }
        i += 1;
    }
    return result;
}

/// CamelCase alias for `generic_levenshtein`.
pub fn genericLevenshtein<T>(a: []const T, b: []const T): usize {
    return generic_levenshtein(a, b);
}

/// Unicode character-level Levenshtein edit distance between two UTF-8 strings.
pub fn levenshteinUtf8(a: string, b: string): usize {
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    return generic_levenshtein(a_buf[0..a_len], b_buf[0..b_len]);
}

/// Calculates a normalized score of the Levenshtein algorithm between `0.0` and `1.0`
/// (inclusive), where `1.0` means the strings are identical.
///
/// Mirrors Rust `strsim::normalized_levenshtein`.
pub fn normalized_levenshtein(a: string, b: string): f64 {
    if (a.len == 0 && b.len == 0) {
        return 1.0;
    }
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    const max_len: usize = ssmMax2(a_len, b_len);
    if (max_len == 0) {
        return 1.0;
    }
    const dist: usize = generic_levenshtein(a_buf[0..a_len], b_buf[0..b_len]);
    return 1.0 - (dist as f64) / (max_len as f64);
}

/// CamelCase alias for `normalized_levenshtein`.
pub fn normalizedLevenshtein(a: string, b: string): f64 {
    return normalized_levenshtein(a, b);
}

/// Generic Optimal String Alignment (restricted Damerau-Levenshtein) distance
/// over arbitrary slices where each substring may be edited at most once.
pub fn generic_osa_distance<T>(a: []const T, b: []const T): usize {
    const a_len: usize = if (a.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { a.len };
    const b_len: usize = if (b.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { b.len };

    let prev_two: [257]usize = undefined;
    let prev: [257]usize = undefined;
    let curr: [257]usize = undefined;

    let j: usize = 0;
    while (j <= b_len) {
        prev_two[j] = j;
        prev[j] = j;
        curr[j] = 0;
        j += 1;
    }

    let i: usize = 0;
    while (i < a_len) {
        curr[0] = i + 1;
        let k: usize = 0;
        while (k < b_len) {
            const cost: usize = if (a[i] == b[k]) { 0 } else { 1 };
            let best: usize = ssmMin3(curr[k] + 1, prev[k + 1] + 1, prev[k] + cost);
            if (i > 0 && k > 0 && a[i] != b[k] && a[i] == b[k - 1] && b[k] == a[i - 1]) {
                best = ssmMin2(best, prev_two[k - 1] + 1);
            }
            curr[k + 1] = best;
            k += 1;
        }
        @memcpy(prev_two[0 .. b_len + 1], prev[0 .. b_len + 1]);
        @memcpy(prev[0 .. b_len + 1], curr[0 .. b_len + 1]);
        i += 1;
    }

    return prev[b_len];
}

/// Like Levenshtein, but allows adjacent transpositions where each substring can
/// only be edited once. Operates on Unicode scalar values.
///
/// Mirrors Rust `strsim::osa_distance`.
pub fn osa_distance(a: string, b: string): usize {
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    return generic_osa_distance(a_buf[0..a_len], b_buf[0..b_len]);
}

// ============================================================================
// True Damerau-Levenshtein Data Structures (`RowId`, `GrowingHashmapChar`, `HybridGrowingHashmapChar`)
// ============================================================================

/// Signed row identifier storing the last 1-based row index where a character appeared,
/// or `-1` if the character has not yet been observed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RowId {
    /// Row index (`-1` sentinel means empty / unseen).
    pub val: isize,

    /// Construct a `RowId` with the empty sentinel `-1`.
    pub static fn empty(): RowId {
        return RowId { val: -1 };
    }

    /// Return `true` if this entry represents the empty sentinel (`val == -1`).
    pub fn isEmpty(): bool {
        return _.val == -1;
    }
}

impl Default for RowId {
    pub static fn default(): RowId {
        return RowId.empty();
    }
}

/// Single key/value slot inside `GrowingHashmapChar`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GrowingHashmapMapElemChar {
    /// Unicode scalar value key.
    pub key: u32,
    /// Associated `RowId` value (`RowId.empty()` indicates an unoccupied slot).
    pub value: RowId,

    /// Construct an unoccupied slot.
    pub static fn empty(): GrowingHashmapMapElemChar {
        return GrowingHashmapMapElemChar {
            key: 0,
            value: RowId.empty(),
        };
    }
}

impl Default for GrowingHashmapMapElemChar {
    pub static fn default(): GrowingHashmapMapElemChar {
        return GrowingHashmapMapElemChar.empty();
    }
}

/// Specialized open-addressing hashmap for Unicode scalar keys (`u32`) used by
/// the linear-space Damerau–Levenshtein algorithm.
///
/// Mirrors Rust `strsim::GrowingHashmapChar<RowId>`:
/// - Uses `RowId.empty()` (`val == -1`) as the empty-slot sentinel.
/// - Uses CPython/Ruby perturbation probing (`i = (i * 5 + perturb + 1) & mask`).
/// - Lazily activates on first write and grows at 2/3 load factor within fixed zero-heap storage.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GrowingHashmapChar {
    used: i32,
    fill: i32,
    mask: i32,
    allocated: bool,
    slots: [256]GrowingHashmapMapElemChar,

    /// Construct an unallocated empty `GrowingHashmapChar`.
    pub static fn init(): GrowingHashmapChar {
        return GrowingHashmapChar {
            used: 0,
            fill: 0,
            mask: -1,
            allocated: false,
            slots: [GrowingHashmapMapElemChar.empty(); 256],
        };
    }

    /// Initialize the backing table with initial size 8 (`mask = 7`).
    fn allocate(*_) {
        _.mask = 7;
        _.allocated = true;
        let i: usize = 0;
        while (i < 8) {
            _.slots[i] = GrowingHashmapMapElemChar.empty();
            i += 1;
        }
    }

    /// Lookup `key` using CPython/Ruby perturbation collision resolution.
    pub fn lookup(key: u32): usize {
        const mask_u: usize = _.mask as usize;
        let i: usize = (key as usize) & mask_u;
        if (_.slots[i].value.isEmpty() || _.slots[i].key == key) {
            return i;
        }
        let perturb: u32 = key;
        let probes: usize = 0;
        while (probes < GROWING_HASHMAP_MAX_CAP) {
            i = (i * 5 + (perturb as usize) + 1) & mask_u;
            if (_.slots[i].value.isEmpty() || _.slots[i].key == key) {
                return i;
            }
            perturb >>= 5;
            probes += 1;
        }
        return i;
    }

    /// Retrieve the `RowId` associated with `key`, or `RowId.empty()` if absent.
    pub fn get(key: u32): RowId {
        if (!_.allocated) {
            return RowId.empty();
        }
        return _.slots[_.lookup(key)].value;
    }

    /// Grow the active table power-of-two capacity up to `GROWING_HASHMAP_MAX_CAP`
    /// and rehash all existing entries.
    fn grow(*_, min_used: i32) {
        const old_size: usize = (_.mask + 1) as usize;
        let new_size: i32 = _.mask + 1;
        while (new_size <= min_used && (new_size as usize) < GROWING_HASHMAP_MAX_CAP) {
            new_size <<= 1;
        }
        if ((new_size as usize) > GROWING_HASHMAP_MAX_CAP) {
            new_size = GROWING_HASHMAP_MAX_CAP as i32;
        }
        if ((new_size as usize) <= old_size) {
            return;
        }

        let old_slots: [256]GrowingHashmapMapElemChar = undefined;
        let k: usize = 0;
        while (k < old_size) {
            old_slots[k] = _.slots[k];
            k += 1;
        }

        _.fill = _.used;
        _.mask = new_size - 1;
        let c: usize = 0;
        while (c < (new_size as usize)) {
            _.slots[c] = GrowingHashmapMapElemChar.empty();
            c += 1;
        }

        let remaining: i32 = _.used;
        let idx: usize = 0;
        while (idx < old_size && remaining > 0) {
            const elem: GrowingHashmapMapElemChar = old_slots[idx];
            if (!elem.value.isEmpty()) {
                const j: usize = _.lookup(elem.key);
                _.slots[j].key = elem.key;
                _.slots[j].value = elem.value;
                remaining -= 1;
            }
            idx += 1;
        }
        _.used = _.fill;
    }

    /// Insert or update `key` with `val`.
    pub fn set(*_, key: u32, val: RowId) {
        if (!_.allocated) {
            _.allocate();
        }
        let i: usize = _.lookup(key);
        if (_.slots[i].value.isEmpty()) {
            _.fill += 1;
            if (_.fill * 3 >= (_.mask + 1) * 2) {
                _.grow((_.used + 1) * 2);
                i = _.lookup(key);
            }
            _.used += 1;
        }
        _.slots[i].key = key;
        _.slots[i].value = val;
    }
}

impl Default for GrowingHashmapChar {
    pub static fn default(): GrowingHashmapChar {
        return GrowingHashmapChar.init();
    }
}

/// Hybrid character-to-RowId map combining a 256-entry direct lookup array for
/// extended ASCII (`<= 255`) with a `GrowingHashmapChar` for higher Unicode scalars.
///
/// Mirrors Rust `strsim::HybridGrowingHashmapChar<RowId>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HybridGrowingHashmapChar {
    map: GrowingHashmapChar,
    extended_ascii: [256]RowId,

    /// Construct a new empty `HybridGrowingHashmapChar`.
    pub static fn init(): HybridGrowingHashmapChar {
        return HybridGrowingHashmapChar {
            map: GrowingHashmapChar.init(),
            extended_ascii: [RowId.empty(); 256],
        };
    }

    /// Lookup the last seen `RowId` for Unicode scalar `key`.
    pub fn get(key: u32): RowId {
        if (key <= 255) {
            return _.extended_ascii[key as usize];
        }
        return _.map.get(key);
    }

    /// Update the last seen `RowId` for Unicode scalar `key`.
    pub fn set(*_, key: u32, val: RowId) {
        if (key <= 255) {
            _.extended_ascii[key as usize] = val;
        } else {
            _.map.set(key, val);
        }
    }
}

impl Default for HybridGrowingHashmapChar {
    pub static fn default(): HybridGrowingHashmapChar {
        return HybridGrowingHashmapChar.init();
    }
}

// ============================================================================
// True Damerau-Levenshtein & Normalized Damerau-Levenshtein
// ============================================================================

/// Returns the linear index for coordinates `(i, j)` in a flat 2D grid of width `width`.
fn flatIndex(i: usize, j: usize, width: usize): usize {
    return j * width + i;
}

/// Linear-space true Damerau–Levenshtein distance implementation based on the paper
/// "Linear space string correction algorithm using the Damerau-Levenshtein distance"
/// by Chunchun Zhao and Sartaj Sahni (`O(N*M)` time, `O(N+M)` space).
///
/// Mirrors Rust `strsim::damerau_levenshtein_impl`.
fn damerauLevenshteinImpl(s1: []const u32, s2: []const u32): usize {
    const len1: usize = if (s1.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { s1.len };
    const len2: usize = if (s2.len > STRSIM_MAX_CHARS) { STRSIM_MAX_CHARS } else { s2.len };
    if (len1 == 0) {
        return len2;
    }
    if (len2 == 0) {
        return len1;
    }

    const max_val: isize = (ssmMax2(len1, len2) as isize) + 1;
    let last_row_id = HybridGrowingHashmapChar.init();

    const size: usize = len2 + 2;
    let fr: [258]isize = undefined;
    let r1: [258]isize = undefined;
    let r: [258]isize = undefined;

    let init_k: usize = 0;
    while (init_k < size) {
        fr[init_k] = max_val;
        r1[init_k] = max_val;
        init_k += 1;
    }
    r[0] = max_val;
    let init_r: usize = 1;
    while (init_r < size) {
        r[init_r] = (init_r - 1) as isize;
        init_r += 1;
    }

    let i_idx: usize = 0;
    while (i_idx < len1) {
        const i: usize = i_idx + 1;
        const ch1: u32 = s1[i_idx];

        // Swap r and r1
        let sw: usize = 0;
        while (sw < size) {
            const tmp: isize = r[sw];
            r[sw] = r1[sw];
            r1[sw] = tmp;
            sw += 1;
        }

        let last_col_id: isize = -1;
        let last_i2l1: isize = r[1];
        r[1] = i as isize;
        let t: isize = max_val;

        let j_idx: usize = 0;
        while (j_idx < len2) {
            const j: usize = j_idx + 1;
            const ch2: u32 = s2[j_idx];

            const sub_cost: isize = if (ch1 != ch2) { 1 } else { 0 };
            const diag: isize = r1[j] + sub_cost;
            const left: isize = r[j] + 1;
            const up: isize = r1[j + 1] + 1;
            let temp: isize = ssmMin3Isize(diag, left, up);

            if (ch1 == ch2) {
                last_col_id = j as isize; // last occurrence of s1_i
                fr[j + 1] = r1[j - 1];    // save H_{k-1, j-2}
                t = last_i2l1;            // save H_{i-2, l-1}
            } else {
                const k: isize = last_row_id.get(ch2).val;
                const l: isize = last_col_id;

                if ((j as isize) - l == 1) {
                    const transpose: isize = fr[j + 1] + ((i as isize) - k);
                    temp = ssmMin2Isize(temp, transpose);
                } else if ((i as isize) - k == 1) {
                    const transpose: isize = t + ((j as isize) - l);
                    temp = ssmMin2Isize(temp, transpose);
                }
            }

            last_i2l1 = r[j + 1];
            r[j + 1] = temp;
            j_idx += 1;
        }
        last_row_id.set(ch1, RowId { val: i as isize });
        i_idx += 1;
    }

    return r[len2 + 1] as usize;
}

/// Like optimal string alignment, but substrings can be edited an unlimited
/// number of times, and the triangle inequality holds.
///
/// Mirrors Rust `strsim::generic_damerau_levenshtein` (supports slices up to 64 elements
/// in zero-heap stack storage).
pub fn generic_damerau_levenshtein<T>(a_elems: []const T, b_elems: []const T): usize {
    const a_len: usize = if (a_elems.len > 64) { 64 } else { a_elems.len };
    const b_len: usize = if (b_elems.len > 64) { 64 } else { b_elems.len };

    if (a_len == 0) {
        return b_len;
    }
    if (b_len == 0) {
        return a_len;
    }

    const width: usize = a_len + 2;
    // (64 + 2) * (64 + 2) = 4356 entries
    let distances: [4356]usize = undefined;
    const max_distance: usize = a_len + b_len;
    distances[0] = max_distance;

    let i: usize = 0;
    while (i <= a_len) {
        distances[flatIndex(i + 1, 0, width)] = max_distance;
        distances[flatIndex(i + 1, 1, width)] = i;
        i += 1;
    }

    let j: usize = 0;
    while (j <= b_len) {
        distances[flatIndex(0, j + 1, width)] = max_distance;
        distances[flatIndex(1, j + 1, width)] = j;
        j += 1;
    }

    // Track last seen 1-based row index for each distinct element in a_elems
    let seen_keys: [64]T = undefined;
    let seen_vals: [64]usize = undefined;
    let seen_len: usize = 0;

    let row: usize = 1;
    while (row <= a_len) {
        let db: usize = 0;

        let col: usize = 1;
        while (col <= b_len) {
            let k: usize = 0;
            let s_idx: usize = 0;
            while (s_idx < seen_len) {
                if (seen_keys[s_idx] == b_elems[col - 1]) {
                    k = seen_vals[s_idx];
                    break;
                }
                s_idx += 1;
            }

            const insertion_cost: usize = distances[flatIndex(row, col + 1, width)] + 1;
            const deletion_cost: usize = distances[flatIndex(row + 1, col, width)] + 1;
            const transposition_cost: usize =
                distances[flatIndex(k, db, width)] + (row - k - 1) + 1 + (col - db - 1);

            let substitution_cost: usize = distances[flatIndex(row, col, width)] + 1;
            if (a_elems[row - 1] == b_elems[col - 1]) {
                db = col;
                substitution_cost -= 1;
            }

            distances[flatIndex(row + 1, col + 1, width)] = ssmMin4(
                substitution_cost,
                insertion_cost,
                deletion_cost,
                transposition_cost,
            );
            col += 1;
        }

        // Upsert (a_elems[row - 1], row) into seen table
        let found: bool = false;
        let u_idx: usize = 0;
        while (u_idx < seen_len) {
            if (seen_keys[u_idx] == a_elems[row - 1]) {
                seen_vals[u_idx] = row;
                found = true;
                break;
            }
            u_idx += 1;
        }
        if (!found && seen_len < 64) {
            seen_keys[seen_len] = a_elems[row - 1];
            seen_vals[seen_len] = row;
            seen_len += 1;
        }
        row += 1;
    }

    return distances[flatIndex(a_len + 1, b_len + 1, width)];
}

/// CamelCase alias for `generic_damerau_levenshtein`.
pub fn genericDamerauLevenshtein<T>(a_elems: []const T, b_elems: []const T): usize {
    return generic_damerau_levenshtein(a_elems, b_elems);
}

/// Like optimal string alignment, but substrings can be edited an unlimited
/// number of times, and the triangle inequality holds.
///
/// Mirrors Rust `strsim::damerau_levenshtein`.
pub fn damerau_levenshtein(a: string, b: string): usize {
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const a_len: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const b_len: usize = decodeUtf8Chars(b, b_buf[0..256]);
    return damerauLevenshteinImpl(a_buf[0..a_len], b_buf[0..b_len]);
}

/// CamelCase alias for `damerau_levenshtein`.
pub fn damerauLevenshtein(a: string, b: string): usize {
    return damerau_levenshtein(a, b);
}

/// Calculates a normalized score of the Damerau–Levenshtein algorithm between
/// `0.0` and `1.0` (inclusive), where `1.0` means the strings are identical.
///
/// Mirrors Rust `strsim::normalized_damerau_levenshtein`.
pub fn normalized_damerau_levenshtein(a: string, b: string): f64 {
    if (a.len == 0 && b.len == 0) {
        return 1.0;
    }
    let a_buf: [256]u32 = undefined;
    let b_buf: [256]u32 = undefined;
    const len1: usize = decodeUtf8Chars(a, a_buf[0..256]);
    const len2: usize = decodeUtf8Chars(b, b_buf[0..256]);
    const max_len: usize = ssmMax2(len1, len2);
    if (max_len == 0) {
        return 1.0;
    }
    const dist: usize = damerauLevenshteinImpl(a_buf[0..len1], b_buf[0..len2]);
    return 1.0 - (dist as f64) / (max_len as f64);
}

/// CamelCase alias for `normalized_damerau_levenshtein`.
pub fn normalizedDamerauLevenshtein(a: string, b: string): f64 {
    return normalized_damerau_levenshtein(a, b);
}

// ============================================================================
// Sørensen–Dice Bigram Similarity (`sorensen_dice`, `sorensenDice`)
// ============================================================================

/// Decode `s` into `out` while stripping all Unicode whitespace characters.
fn filterNonWhitespaceChars(s: string, out: []u32): usize {
    let it = Utf8Chars.init(s);
    let n: usize = 0;
    while (n < out.len) {
        const ch = it.next();
        if (ch == null) {
            break;
        }
        if (!isUnicodeWhitespace(ch.?)) {
            out[n] = ch.?;
            n += 1;
        }
    }
    return n;
}

/// Calculates the Sørensen–Dice similarity coefficient using character bigrams
/// after removing whitespace (`0.0..=1.0`).
///
/// Mirrors Rust `strsim::sorensen_dice`.
pub fn sorensen_dice(a: string, b: string): f64 {
    let a_chars: [256]u32 = undefined;
    let b_chars: [256]u32 = undefined;
    const a_len: usize = filterNonWhitespaceChars(a, a_chars[0..256]);
    const b_len: usize = filterNonWhitespaceChars(b, b_chars[0..256]);

    if (a_len == b_len) {
        let eq: bool = true;
        let idx: usize = 0;
        while (idx < a_len) {
            if (a_chars[idx] != b_chars[idx]) {
                eq = false;
                break;
            }
            idx += 1;
        }
        if (eq) {
            return 1.0;
        }
    }

    if (a_len < 2 || b_len < 2) {
        return 0.0;
    }

    // Build multiset of bigrams from `a_chars`
    let keys: [256]Bigram = undefined;
    let counts: [256]usize = undefined;
    let unique_count: usize = 0;

    let i: usize = 0;
    while (i + 1 < a_len) {
        const bg = Bigram { first: a_chars[i], second: a_chars[i + 1] };
        let found: bool = false;
        let k: usize = 0;
        while (k < unique_count) {
            if (keys[k].first == bg.first && keys[k].second == bg.second) {
                counts[k] += 1;
                found = true;
                break;
            }
            k += 1;
        }
        if (!found && unique_count < 256) {
            keys[unique_count] = bg;
            counts[unique_count] = 1;
            unique_count += 1;
        }
        i += 1;
    }

    let intersection_size: usize = 0;
    let j: usize = 0;
    while (j + 1 < b_len) {
        const bg = Bigram { first: b_chars[j], second: b_chars[j + 1] };
        let k: usize = 0;
        while (k < unique_count) {
            if (keys[k].first == bg.first && keys[k].second == bg.second) {
                if (counts[k] > 0) {
                    counts[k] -= 1;
                    intersection_size += 1;
                }
                break;
            }
            k += 1;
        }
        j += 1;
    }

    return ((2 * intersection_size) as f64) / ((a_len + b_len - 2) as f64);
}

/// CamelCase alias for `sorensen_dice`.
pub fn sorensenDice(a: string, b: string): f64 {
    return sorensen_dice(a, b);
}

// ============================================================================
// Migrated Rust `macro_rules! assert_delta!` (`strsim-0.11.1/src/lib.rs:760-773`)
// ============================================================================

/// Check whether `|actual - expected| <= delta`.
///
/// Non-panicking predicate backing the migrated `assert_delta!` macro.
pub fn withinDelta(actual: f64, expected: f64, delta: f64): bool {
    return ssmAbsF64(actual - expected) <= delta;
}

/// Check whether `|actual - expected| <= DEFAULT_ASSERT_DELTA` (`1e-5`).
///
/// Mirrors the 2-argument arm `assert_delta!($x, $y)` of Rust `strsim`.
pub fn withinDefaultDelta(actual: f64, expected: f64): bool {
    return withinDelta(actual, expected, DEFAULT_ASSERT_DELTA);
}

/// Assert that `|actual - expected| <= delta`, mirroring Rust `assert_delta!($x, $y, $d)`.
///
/// Returns `true` when the assertion holds, or `false` if outside tolerance.
pub fn assertDelta(actual: f64, expected: f64, delta: f64): bool {
    return withinDelta(actual, expected, delta);
}

/// Assert that `|actual - expected| <= 1e-5`, mirroring Rust `assert_delta!($x, $y)`.
pub fn assertDeltaDefault(actual: f64, expected: f64): bool {
    return withinDefaultDelta(actual, expected);
}

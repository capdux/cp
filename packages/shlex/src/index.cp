// Source: crates.io/shlex (https://github.com/comex/rust-shlex)
// @cap/shlex — Zero-allocation POSIX shell quoting & lexical splitter for CP
// 1:1 parity port of Rust `shlex` 2.0.1 (`lib.rs` + `bytes.rs`), preserving SIMD fast-paths.
// Accelerated with 16-lane @Vector(16, u8) SIMD scanning, comptime 256-entry LUT, and @memcpy.

/// Parse strings like, and escape strings for, POSIX shells.
///
/// Same idea as (but implementation not directly based on) the Python `shlex` module.
///
/// ## Warning
///
/// The `tryQuote` / `tryJoin` family of APIs does not quote control characters (because they
/// cannot be quoted portably). This is fully safe in noninteractive contexts, like shell scripts
/// and `sh -c` arguments. However, if you are quoting for human consumption or piping directly
/// to the stdin of an interactive shell, control characters can cause unexpected behavior.
///
/// ## Compatibility
///
/// This module's quoting functionality is designed to be compatible with **any POSIX-compatible
/// shell**: `bash`, `zsh`, `dash`, Busybox `ash`, and `mksh`, plus `fish` (which is not
/// POSIX-compatible, handled by avoiding backslashes inside single quotes).
/// It also aims to be compatible with Python `shlex` and C `wordexp`.

import { writeStr } from "cap:fmt";

/// Feature flag mirroring upstream `shlex` `std` Cargo feature.
const FEATURE_STD: bool = true;

/// Indicates whether `std`-compatible error formatting support is enabled.
@cfg(feature = "std")
pub const SHLEX_STD_ENABLED: bool = true;

/// 16-byte SIMD vector lane type for accelerated scanning.
type ShlexVec16 = @Vector(16, u8);
/// 16-lane SIMD boolean mask type.
type ShlexBool16 = @Vector(16, bool);

/// Maximum number of tokens stored in a zero-allocation `SplitResult`.
pub const MAX_TOKENS: usize = 64;
/// Maximum total decoded bytes stored in a zero-allocation `SplitResult`.
pub const MAX_POOL_BYTES: usize = 4096;

/// Character class flag: safe to leave unquoted in `needsQuote`.
const SHLEX_FLAG_SAFE: u8 = 1;
/// Character class flag: dangerous shell metacharacter.
const SHLEX_FLAG_META: u8 = 2;
/// Character class flag: POSIX whitespace separator.
const SHLEX_FLAG_SPACE: u8 = 4;
/// Character class flag: escapable inside double quotes (`"`, `\`, `$`, `` ` ``, `\n`).
const SHLEX_FLAG_DBL_ESC: u8 = 8;
/// Character class flag: stops an unquoted literal run.
const SHLEX_FLAG_UNQUOTED_STOP: u8 = 16;

/// Quoting strategy bitmask flag: byte may be emitted unquoted.
const QS_UNQUOTED_OK: u8 = 1;
/// Quoting strategy bitmask flag: byte may be emitted inside single quotes.
const QS_SINGLE_QUOTED_OK: u8 = 2;
/// Quoting strategy bitmask flag: byte may be emitted inside double quotes.
const QS_DOUBLE_QUOTED_OK: u8 = 4;

/// Builds the comptime 256-entry byte classification lookup table for SIMD/scalar lexical scanning.
fn shlexBuildCharLut() -> [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    let c: usize = 0;
    while (c < 256) {
        let f: u8 = 0;
        if ((c >= 48 && c <= 57) || (c >= 65 && c <= 90) || (c >= 97 && c <= 122) ||
            c == '_' || c == '@' || c == '%' || c == '+' || c == '=' ||
            c == ':' || c == ',' || c == '.' || c == '/' || c == '-') {
            f |= SHLEX_FLAG_SAFE;
        }
        if (c == ';' || c == '|' || c == '&' || c == '$' || c == '`' ||
            c == '<' || c == '>' || c == '(' || c == ')' || c == '\n' || c == '\r') {
            f |= SHLEX_FLAG_META;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) {
            f |= SHLEX_FLAG_SPACE | SHLEX_FLAG_UNQUOTED_STOP;
        }
        if (c == '"' || c == '\\' || c == '$' || c == '`' || c == '\n') {
            f |= SHLEX_FLAG_DBL_ESC;
        }
        if (c == '\'' || c == '"' || c == '\\') {
            f |= SHLEX_FLAG_UNQUOTED_STOP;
        }
        lut[c] = f;
        c += 1;
    }
    return lut;
}

/// Comptime-generated 256-byte character class lookup table.
const SHLEX_CHAR_LUT: [256]u8 = shlexBuildCharLut();

/// Returns whether an ASCII byte (0..128) is safe to emit unquoted according to POSIX,
/// Bash, Zsh, Dash, Ash, Mksh, Fish, and Python `shlex` compatibility rules.
///
/// Mirrors Rust `shlex::bytes::unquoted_ok`.
pub fn unquotedOk(c: u8) -> bool {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        return true;
    }
    if (c == '+' || c == '-' || c == '.' || c == '/' || c == ':' || c == '@' || c == ']' || c == '_') {
        return true;
    }
    return false;
}

/// Builds a 128-entry comptime lookup table for `unquotedOkFast`, mirroring Rust's
/// `UNQUOTED_OK_MASK: u128` optimization.
fn shlexBuildUnquotedLut() -> [128]u8 {
    @setEvalBranchQuota(20000);
    let lut: [128]u8 = [0; 128];
    let c: usize = 0;
    while (c < 128) {
        if (unquotedOk(c as u8)) {
            lut[c] = 1;
        }
        c += 1;
    }
    return lut;
}

/// Comptime 128-byte fast lookup table for `unquotedOkFast`.
const UNQUOTED_OK_LUT: [128]u8 = shlexBuildUnquotedLut();

/// Optimized table-driven version of `unquotedOk` for ASCII bytes (`c < 0x80`).
///
/// Mirrors Rust `shlex::bytes::unquoted_ok_fast`.
pub fn unquotedOkFast(c: u8) -> bool {
    if (c >= 0x80) {
        return false;
    }
    return UNQUOTED_OK_LUT[c as usize] != 0;
}

/// Returns whether an ASCII byte is safe to emit inside single quotes (`'...'`).
///
/// Rejects:
/// - `'` (cannot appear inside single quotes)
/// - `^` (Bash bug workaround: only allowed immediately after opening `'`)
/// - `\` (Fish shell treats backslash as escape inside single quotes)
///
/// Mirrors Rust `shlex::bytes::single_quoted_ok`.
pub fn singleQuotedOk(c: u8) -> bool {
    if (c == '\'' || c == '^' || c == '\\') {
        return false;
    }
    return true;
}

/// Returns whether an ASCII byte is safe to emit inside double quotes (`"..."`).
///
/// Rejects:
/// - `` ` `` and `$` (Python `shlex` bug where `\$` and `` \` `` do not strip backslash)
/// - `!` and `^` (interactive history expansion characters)
///
/// Mirrors Rust `shlex::bytes::double_quoted_ok`.
pub fn doubleQuotedOk(c: u8) -> bool {
    if (c == '`' || c == '$' || c == '!' || c == '^') {
        return false;
    }
    return true;
}

/// SIMD-accelerated search for a single target byte in `s[start..]`.
fn shlexFindByteSimd(s: string, target: u8, start: usize) -> usize {
    let i = start;
    const len = s.len;
    const vt: ShlexVec16 = @splat(target);
    while (i + 16 <= len) {
        const v: ShlexVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == vt)) {
            break;
        }
        i += 16;
    }
    while (i < len && s[i] != target) {
        i += 1;
    }
    return i;
}

/// SIMD-accelerated search for either of two target bytes (`a` or `b`) in `s[start..]`.
fn shlexFindTwoBytesSimd(s: string, a: u8, b: u8, start: usize) -> usize {
    let i = start;
    const len = s.len;
    const va: ShlexVec16 = @splat(a);
    const vb: ShlexVec16 = @splat(b);
    while (i + 16 <= len) {
        const v: ShlexVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == va) || @reduce(.Or, v == vb)) {
            break;
        }
        i += 16;
    }
    while (i < len && s[i] != a && s[i] != b) {
        i += 1;
    }
    return i;
}

/// SIMD-accelerated search for a NUL byte (`0x00`) in a byte slice.
fn shlexContainsNul(bytes: []const u8) -> bool {
    let i: usize = 0;
    const len = bytes.len;
    const v_zero: ShlexVec16 = @splat(0 as u8);
    while (i + 16 <= len) {
        const v: ShlexVec16 = bytes[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == v_zero)) {
            return true;
        }
        i += 16;
    }
    while (i < len) {
        if (bytes[i] == 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Lexical error codes produced by `splitShell`, `split`, and `bytesSplit`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ShlexError {
    /// No error occurred.
    None,
    /// Input terminated inside a `'...'` single-quoted string.
    UnclosedSingleQuote,
    /// Input terminated inside a `"..."` double-quoted string.
    UnclosedDoubleQuote,
    /// Input terminated immediately after an unescaped trailing backslash `\`.
    TrailingBackslash,
    /// Token count exceeded `MAX_TOKENS`.
    TooManyTokens,
    /// Decoded token byte pool exceeded `MAX_POOL_BYTES`.
    BufferOverflow,
}

/// Errors from `Quoter.quote`, `Quoter.join`, `tryQuote`, `tryJoin`, and their `bytes` counterparts.
///
/// By default, the only input error that can be returned is `QuoteError.Nul`. If you call
/// `allowNul(true)` on a `Quoter` or `BytesQuoter`, NUL bytes are allowed to pass through.
/// `QuoteError.BufferOverflow` is returned in CP's zero-allocation API if the caller-provided
/// output slice is too small.
///
/// Mirrors Rust `shlex::QuoteError`.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub enum QuoteError {
    /// No error (sentinel for value-returning `QuoteOutcome`).
    None,
    /// The input contained a NUL byte (`\0`). In most cases, shells fundamentally cannot handle
    /// strings containing NUL bytes, no matter how they are quoted.
    Nul,
    /// The caller-supplied output buffer did not have enough capacity for the quoted output.
    BufferOverflow,
}

/// Quoting strategy selected for a contiguous prefix chunk of a shell argument.
///
/// Mirrors Rust `shlex::bytes::QuotingStrategy`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum QuotingStrategy {
    /// No quotes and no backslash escapes.
    Unquoted,
    /// Single-quoted (`'...'`).
    SingleQuoted,
    /// Double-quoted (`"..."`), with backslash escapes for `"`, `\`, `$`, `` ` ``.
    DoubleQuoted,
}

/// Return value of `quotingStrategy`, pairing the prefix byte length with its chosen strategy.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct QuotingStrategyResult {
    /// Number of bytes in the prefix covered by `strategy` (always > 0 for non-empty input).
    pub len: usize,
    /// Best quoting strategy applicable to the prefix.
    pub strategy: QuotingStrategy,
}

/// Result of a fallible quoting or joining operation (`Quoter.quote`, `tryQuote`, `tryJoin`, etc.).
///
/// Mirrors Rust `Result<Cow<'a, str>, QuoteError>` / `Result<Vec<u8>, QuoteError>` without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct QuoteOutcome {
    /// Number of bytes written to the output buffer when `ok == true`.
    pub len: usize,
    /// True if quoting succeeded, false if `err` is set.
    pub ok: bool,
    /// Error code when `ok == false` (`QuoteError.None` on success).
    pub err: QuoteError,
    /// True if the input required no quoting (mirrors `Cow::Borrowed` vs `Cow::Owned`).
    pub borrowed: bool,

    /// Constructs a successful outcome where the input required no quoting (`Cow::Borrowed`).
    pub static fn okBorrowed(n: usize) -> QuoteOutcome {
        return QuoteOutcome{
            len: n,
            ok: true,
            err: QuoteError.None,
            borrowed: true,
        };
    }

    /// Constructs a successful outcome where quoting modified the input (`Cow::Owned`).
    pub static fn okOwned(n: usize) -> QuoteOutcome {
        return QuoteOutcome{
            len: n,
            ok: true,
            err: QuoteError.None,
            borrowed: false,
        };
    }

    /// Constructs a `QuoteError.Nul` failure outcome.
    pub static fn errNul() -> QuoteOutcome {
        return QuoteOutcome{
            len: 0,
            ok: false,
            err: QuoteError.Nul,
            borrowed: false,
        };
    }

    /// Constructs a `QuoteError.BufferOverflow` failure outcome.
    pub static fn errOverflow() -> QuoteOutcome {
        return QuoteOutcome{
            len: 0,
            ok: false,
            err: QuoteError.BufferOverflow,
            borrowed: false,
        };
    }

    /// Returns true if the quoting operation succeeded.
    pub fn isOk() -> bool {
        return _.ok;
    }

    /// Returns true if the quoting operation failed.
    pub fn isErr() -> bool {
        return !_.ok;
    }
}

/// Human-readable formatting trait mirroring Rust `core::fmt::Display`.
pub trait Display {
    /// Formats `self` into `out` and returns the written string slice.
    pub fn fmt(out: []u8) -> string;
}

impl Display for QuoteError {
    pub fn fmt(out: []u8) -> string {
        if (_ == QuoteError.Nul) {
            const n = writeStr("cannot shell-quote string containing nul byte", out, 0 as usize);
            return out[0..n];
        }
        if (_ == QuoteError.BufferOverflow) {
            const n = writeStr("output buffer too small for shell-quoted string", out, 0 as usize);
            return out[0..n];
        }
        return out[0..0];
    }
}

impl Display for ShlexError {
    pub fn fmt(out: []u8) -> string {
        if (_ == ShlexError.UnclosedSingleQuote) {
            const n = writeStr("unclosed single quote", out, 0 as usize);
            return out[0..n];
        }
        if (_ == ShlexError.UnclosedDoubleQuote) {
            const n = writeStr("unclosed double quote", out, 0 as usize);
            return out[0..n];
        }
        if (_ == ShlexError.TrailingBackslash) {
            const n = writeStr("trailing backslash at end of input", out, 0 as usize);
            return out[0..n];
        }
        if (_ == ShlexError.TooManyTokens) {
            const n = writeStr("too many shell tokens", out, 0 as usize);
            return out[0..n];
        }
        if (_ == ShlexError.BufferOverflow) {
            const n = writeStr("shell token buffer overflow", out, 0 as usize);
            return out[0..n];
        }
        return out[0..0];
    }
}

/// Generic infallible value conversion trait mirroring Rust `core::convert::From<T>`.
pub trait From<T> {
    /// Converts a value of type `T` into `Self`.
    pub static fn from(val: T) -> Self;
}

/// Iterator inspection trait for stateful POSIX lexical splitters (`BytesShlex` and `Shlex`).
pub trait WordIterator {
    /// Returns the number of unread bytes remaining in the input buffer.
    pub fn remainingBytes() -> usize;
    /// Returns true if the iterator has consumed all input bytes.
    pub fn isExhausted() -> bool;
}

/// Zero-allocation container holding up to `MAX_TOKENS` decoded shell words and error status.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitResult {
    /// Flat byte pool holding all decoded token bytes contiguously.
    pub pool: [MAX_POOL_BYTES]u8,
    /// Starting byte offset in `pool` for each token.
    pub starts: [MAX_TOKENS]usize,
    /// Byte length in `pool` for each token.
    pub lens: [MAX_TOKENS]usize,
    /// Total number of tokens parsed.
    pub count: usize,
    /// True if parsing completed without lexical errors.
    pub ok: bool,
    /// Error code if `ok == false`.
    pub err: ShlexError,

    /// Creates an empty, successful `SplitResult`.
    pub static fn empty() -> SplitResult {
        let p: [MAX_POOL_BYTES]u8 = undefined;
        let s: [MAX_TOKENS]usize = undefined;
        let l: [MAX_TOKENS]usize = undefined;
        return SplitResult{
            pool: p,
            starts: s,
            lens: l,
            count: 0,
            ok: true,
            err: ShlexError.None,
        };
    }

    /// Returns the decoded token at `idx`, or `""` if `idx >= count`.
    pub fn tokenAt(idx: usize) -> string {
        if (idx >= _.count) {
            return "";
        }
        const st = _.starts[idx];
        const ln = _.lens[idx];
        return _.pool[st..st + ln];
    }
}

/// Returns true if `arg` contains any byte outside the safe unquoted character set (or is empty).
///
/// Uses a 16-lane SIMD fast-path before falling back to the 256-entry comptime LUT.
pub fn needsQuote(arg: string) -> bool {
    if (arg.len == 0) {
        return true;
    }
    let i: usize = 0;
    const len = arg.len;
    const v_a: ShlexVec16 = @splat('a' as u8);
    const v_z: ShlexVec16 = @splat('z' as u8);
    const v_A: ShlexVec16 = @splat('A' as u8);
    const v_Z: ShlexVec16 = @splat('Z' as u8);
    const v_0: ShlexVec16 = @splat('0' as u8);
    const v_9: ShlexVec16 = @splat('9' as u8);
    const v_dash: ShlexVec16 = @splat('-' as u8);
    const v_dot: ShlexVec16 = @splat('.' as u8);
    const v_slash: ShlexVec16 = @splat('/' as u8);
    const v_under: ShlexVec16 = @splat('_' as u8);
    const v_false: ShlexBool16 = @splat(false);
    const v_true: ShlexBool16 = @splat(true);
    while (i + 16 <= len) {
        const v: ShlexVec16 = arg[i .. i + 16][0..16].*;
        const is_lo = @select(bool, v >= v_a, v <= v_z, v_false);
        const is_hi = @select(bool, v >= v_A, v <= v_Z, v_false);
        const is_dg = @select(bool, v >= v_0, v <= v_9, v_false);
        const is_sym1 = @select(bool, v == v_dash, v_true, v == v_dot);
        const is_sym2 = @select(bool, v == v_slash, v_true, v == v_under);
        const ok1 = @select(bool, is_lo, v_true, is_hi);
        const ok2 = @select(bool, is_dg, v_true, is_sym1);
        const ok3 = @select(bool, ok1, v_true, ok2);
        const ok_all = @select(bool, ok3, v_true, is_sym2);
        if (!@reduce(.And, ok_all)) {
            break;
        }
        i += 16;
    }
    while (i < len) {
        if ((SHLEX_CHAR_LUT[arg[i] as usize] & SHLEX_FLAG_SAFE) == 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Returns true if `s` contains any POSIX shell metacharacter (`;`, `|`, `&`, `$`, `` ` ``,
/// `<`, `>`, `(`, `)`, `\n`, `\r`), accelerated with 16-lane SIMD scanning.
pub fn hasShellMetachars(s: string) -> bool {
    let i: usize = 0;
    const len = s.len;
    const v_semi: ShlexVec16 = @splat(';' as u8);
    const v_pipe: ShlexVec16 = @splat('|' as u8);
    const v_amp: ShlexVec16 = @splat('&' as u8);
    const v_dol: ShlexVec16 = @splat('$' as u8);
    const v_bt: ShlexVec16 = @splat('`' as u8);
    const v_lt: ShlexVec16 = @splat('<' as u8);
    const v_gt: ShlexVec16 = @splat('>' as u8);
    const v_lp: ShlexVec16 = @splat('(' as u8);
    const v_rp: ShlexVec16 = @splat(')' as u8);
    const v_nl: ShlexVec16 = @splat('\n' as u8);
    const v_cr: ShlexVec16 = @splat('\r' as u8);
    while (i + 16 <= len) {
        const v: ShlexVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == v_semi) || @reduce(.Or, v == v_pipe) ||
            @reduce(.Or, v == v_amp) || @reduce(.Or, v == v_dol) ||
            @reduce(.Or, v == v_bt) || @reduce(.Or, v == v_lt) ||
            @reduce(.Or, v == v_gt) || @reduce(.Or, v == v_lp) ||
            @reduce(.Or, v == v_rp) || @reduce(.Or, v == v_nl) ||
            @reduce(.Or, v == v_cr)) {
            return true;
        }
        i += 16;
    }
    while (i < len) {
        if ((SHLEX_CHAR_LUT[s[i] as usize] & SHLEX_FLAG_META) != 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Appends a single byte `c` to `out[pos]`, returning the updated position.
fn appendByte(out: []u8, pos: usize, c: u8) -> usize {
    if (pos < out.len) {
        out[pos] = c;
        return pos + 1;
    }
    return pos;
}

/// Appends `src` into `out[pos..]`, truncating if `out` is full.
fn appendSlice(out: []u8, pos: usize, src: string) -> usize {
    if (pos >= out.len || src.len == 0) {
        return pos;
    }
    const avail = out.len - pos;
    const n = if (src.len < avail) { src.len } else { avail };
    @memcpy(out[pos .. pos + n], src[0..n]);
    return pos + n;
}

/// Appends a byte slice `src` into `out[pos..]`, returning `null` on buffer overflow.
fn appendBytesChecked(out: []u8, pos: usize, src: []const u8) -> usize? {
    if (pos + src.len > out.len) {
        return null;
    }
    if (src.len > 0) {
        @memcpy(out[pos .. pos + src.len], src[0..src.len]);
    }
    return pos + src.len;
}

/// Given a non-empty input byte slice, selects a quoting strategy covering the longest valid
/// prefix of `in_bytes`, along with the length of that prefix.
///
/// Precondition: `in_bytes.len > 0` (empty strings are handled by the caller).
/// Postcondition: returned `len > 0`.
///
/// Mirrors Rust `shlex::bytes::quoting_strategy`, including the Bash `^` workaround and
/// conservative quoting of non-ASCII (`>= 0x80`) bytes.
pub fn quotingStrategy(in_bytes: []const u8) -> QuotingStrategyResult {
    let prev_ok: u8 = QS_SINGLE_QUOTED_OK | QS_DOUBLE_QUOTED_OK | QS_UNQUOTED_OK;
    let i: usize = 0;

    if (in_bytes.len > 0 && in_bytes[0] == '^') {
        // Work around Bash bug: '^' is only safe right after an opening single quote.
        prev_ok = QS_SINGLE_QUOTED_OK;
        i = 1;
    }

    while (i < in_bytes.len) {
        const c = in_bytes[i];
        let cur_ok = prev_ok;

        if (c >= 0x80) {
            cur_ok &= (~QS_UNQUOTED_OK);
        } else {
            if (!unquotedOkFast(c)) {
                cur_ok &= (~QS_UNQUOTED_OK);
            }
            if (!singleQuotedOk(c)) {
                cur_ok &= (~QS_SINGLE_QUOTED_OK);
            }
            if (!doubleQuotedOk(c)) {
                cur_ok &= (~QS_DOUBLE_QUOTED_OK);
            }
        }

        if (cur_ok == 0) {
            break;
        }

        prev_ok = cur_ok;
        i += 1;
    }

    let strategy = QuotingStrategy.DoubleQuoted;
    if ((prev_ok & QS_UNQUOTED_OK) != 0) {
        strategy = QuotingStrategy.Unquoted;
    } else if ((prev_ok & QS_SINGLE_QUOTED_OK) != 0) {
        strategy = QuotingStrategy.SingleQuoted;
    }

    return QuotingStrategyResult{
        len: i,
        strategy: strategy,
    };
}

/// Appends a single chunk formatted under `strategy` into `out[pos..]`.
/// Returns the new write offset, or `null` if `out` has insufficient capacity.
///
/// Mirrors Rust `shlex::bytes::append_quoted_chunk`.
pub fn appendQuotedChunk(out: []u8, pos: usize, cur_chunk: []const u8, strategy: QuotingStrategy) -> usize? {
    let p = pos;
    if (strategy == QuotingStrategy.Unquoted) {
        return appendBytesChecked(out, p, cur_chunk);
    }
    if (strategy == QuotingStrategy.SingleQuoted) {
        if (p + cur_chunk.len + 2 > out.len) {
            return null;
        }
        out[p] = '\'';
        p += 1;
        if (cur_chunk.len > 0) {
            @memcpy(out[p .. p + cur_chunk.len], cur_chunk[0..cur_chunk.len]);
            p += cur_chunk.len;
        }
        out[p] = '\'';
        return p + 1;
    }
    // DoubleQuoted
    if (p >= out.len) {
        return null;
    }
    out[p] = '"';
    p += 1;
    let j: usize = 0;
    while (j < cur_chunk.len) {
        const c = cur_chunk[j];
        if (c == '$' || c == '`' || c == '"' || c == '\\') {
            if (p + 2 > out.len) {
                return null;
            }
            out[p] = '\\';
            out[p + 1] = c;
            p += 2;
        } else {
            if (p + 1 > out.len) {
                return null;
            }
            out[p] = c;
            p += 1;
        }
        j += 1;
    }
    if (p >= out.len) {
        return null;
    }
    out[p] = '"';
    return p + 1;
}

/// A configurable POSIX shell quoter operating on arbitrary byte slices.
///
/// If you only need default settings, use `bytesTryQuote` and `bytesTryJoin`.
/// The UTF-8 string equivalent is `Quoter`.
///
/// Mirrors Rust `shlex::bytes::Quoter`.
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct BytesQuoter {
    /// Whether NUL bytes (`\0`) are permitted in quoted output. Defaults to `false`.
    pub allow_nul: bool,

    /// Creates a new `BytesQuoter` with default settings (`allow_nul = false`).
    pub static fn init() -> BytesQuoter {
        return BytesQuoter{ allow_nul: false };
    }

    /// Returns a copy of this `BytesQuoter` with `allow_nul` configured.
    ///
    /// By default, NUL bytes are rejected with `QuoteError.Nul`.
    pub fn allowNul(allow: bool) -> BytesQuoter {
        return BytesQuoter{ allow_nul: allow };
    }

    /// Encodes a single byte slice `in_bytes` as a POSIX shell argument into `out`.
    ///
    /// If given valid UTF-8, this never produces invalid UTF-8 because it only inserts
    /// ASCII quote/backslash characters at ASCII boundaries.
    pub fn quoteBytes(in_bytes: []const u8, out: []u8) -> QuoteOutcome {
        if (in_bytes.len == 0) {
            if (out.len < 2) {
                return QuoteOutcome.errOverflow();
            }
            out[0] = '\'';
            out[1] = '\'';
            return QuoteOutcome.okOwned(2);
        }
        if (!_.allow_nul && shlexContainsNul(in_bytes)) {
            return QuoteOutcome.errNul();
        }
        let pos: usize = 0;
        let offset: usize = 0;
        while (offset < in_bytes.len) {
            const rem = in_bytes[offset..in_bytes.len];
            const qs = quotingStrategy(rem);
            if (qs.len == rem.len && qs.strategy == QuotingStrategy.Unquoted && pos == 0) {
                const end_pos = appendBytesChecked(out, 0, rem) orelse {
                    return QuoteOutcome.errOverflow();
                };
                return QuoteOutcome.okBorrowed(end_pos);
            }
            const chunk = rem[0..qs.len];
            const next_pos = appendQuotedChunk(out, pos, chunk, qs.strategy) orelse {
                return QuoteOutcome.errOverflow();
            };
            pos = next_pos;
            offset += qs.len;
        }
        return QuoteOutcome.okOwned(pos);
    }

    /// Joins a slice of byte words into a single space-separated shell command line in `out`,
    /// quoting each word as necessary.
    pub fn joinBytes(words: [][]const u8, out: []u8) -> QuoteOutcome {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < words.len) {
            if (i > 0) {
                if (pos >= out.len) {
                    return QuoteOutcome.errOverflow();
                }
                out[pos] = ' ';
                pos += 1;
            }
            const res = _.quoteBytes(words[i], out[pos..out.len]);
            if (!res.ok) {
                return res;
            }
            pos += res.len;
            i += 1;
        }
        return QuoteOutcome.okOwned(pos);
    }
}

/// A configurable POSIX shell quoter operating on UTF-8 strings.
///
/// If you only need default settings, use `tryQuote` and `tryJoin`.
/// The byte-slice equivalent is `BytesQuoter`.
///
/// Mirrors Rust `shlex::Quoter`.
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct Quoter {
    /// Underlying byte-level quoter state.
    pub inner: BytesQuoter,

    /// Creates a new `Quoter` with default settings (`allow_nul = false`).
    pub static fn init() -> Quoter {
        return Quoter{ inner: BytesQuoter.init() };
    }

    /// Sets whether to allow NUL bytes (`\0`). By default they are disallowed and produce
    /// `QuoteError.Nul`.
    pub fn allowNul(allow: bool) -> Quoter {
        return Quoter{ inner: _.inner.allowNul(allow) };
    }

    /// Quotes a single UTF-8 word into `out`.
    pub fn quote(in_str: string, out: []u8) -> QuoteOutcome {
        return _.inner.quoteBytes(in_str, out);
    }

    /// Joins a slice of UTF-8 words into a single space-separated shell command line in `out`.
    pub fn join(words: []string, out: []u8) -> QuoteOutcome {
        let pos: usize = 0;
        let i: usize = 0;
        while (i < words.len) {
            if (i > 0) {
                if (pos >= out.len) {
                    return QuoteOutcome.errOverflow();
                }
                out[pos] = ' ';
                pos += 1;
            }
            const res = _.inner.quoteBytes(words[i], out[pos..out.len]);
            if (!res.ok) {
                return res;
            }
            pos += res.len;
            i += 1;
        }
        return QuoteOutcome.okOwned(pos);
    }
}

impl From<BytesQuoter> for Quoter {
    pub static fn from(inner: BytesQuoter) -> Quoter {
        return Quoter{ inner: inner };
    }
}

impl From<Quoter> for BytesQuoter {
    pub static fn from(quoter: Quoter) -> BytesQuoter {
        return quoter.inner;
    }
}

/// Convenience function that quotes a single UTF-8 word using default `Quoter` settings.
///
/// Mirrors Rust `shlex::try_quote`.
pub fn tryQuote(in_str: string, out: []u8) -> QuoteOutcome {
    const q = Quoter.init();
    return q.quote(in_str, out);
}

/// Convenience function that joins UTF-8 words into a single shell command line using default
/// `Quoter` settings.
///
/// Mirrors Rust `shlex::try_join`.
pub fn tryJoin(words: []string, out: []u8) -> QuoteOutcome {
    const q = Quoter.init();
    return q.join(words, out);
}

/// Convenience function that quotes a single byte word using default `BytesQuoter` settings.
///
/// Mirrors Rust `shlex::bytes::try_quote`.
pub fn bytesTryQuote(in_bytes: []const u8, out: []u8) -> QuoteOutcome {
    const q = BytesQuoter.init();
    return q.quoteBytes(in_bytes, out);
}

/// Convenience function that joins byte words into a single shell command line using default
/// `BytesQuoter` settings.
///
/// Mirrors Rust `shlex::bytes::try_join`.
pub fn bytesTryJoin(words: [][]const u8, out: []u8) -> QuoteOutcome {
    const q = BytesQuoter.init();
    return q.joinBytes(words, out);
}

/// An iterator that takes an input byte slice and splits it into words using POSIX shell syntax.
///
/// Tracks `line_no` (1-based count of newlines read so far) and `had_error` (set to `true` if
/// input ends inside a quotation or immediately after an unescaped backslash).
///
/// Mirrors Rust `shlex::bytes::Shlex`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BytesShlex {
    /// Source byte slice being lexed.
    pub input: []const u8,
    /// Current cursor byte offset into `input`.
    pub pos: usize,
    /// The number of newlines read so far, plus one.
    pub line_no: usize,
    /// Set to `true` if the input ended inside a quote or after an unescaped backslash.
    pub had_error: bool,
    /// Specific lexical error kind recorded when `had_error` becomes `true`.
    pub last_err: ShlexError,

    /// Creates a new `BytesShlex` iterator positioned at the beginning of `in_bytes`.
    pub static fn init(in_bytes: []const u8) -> BytesShlex {
        return BytesShlex{
            input: in_bytes,
            pos: 0,
            line_no: 1,
            had_error: false,
            last_err: ShlexError.None,
        };
    }

    /// Reads and returns the next byte from `input`, incrementing `line_no` on `\n`.
    pub fn nextChar(*_) -> u8? {
        if (_.pos >= _.input.len) {
            return null;
        }
        const b = _.input[_.pos];
        _.pos += 1;
        if (b == '\n') {
            _.line_no += 1;
        }
        return b;
    }

    /// Parses the interior of a single-quoted string (`'...'`) into `out[w..]`.
    fn parseSingle(*_, out: []u8, w_start: usize) -> usize? {
        let w = w_start;
        while (true) {
            const ch2_opt = _.nextChar();
            if (ch2_opt == null) {
                _.last_err = ShlexError.UnclosedSingleQuote;
                return null;
            }
            const ch2: u8 = ch2_opt orelse return null;
            if (ch2 == '\'') {
                return w;
            }
            if (w >= out.len) {
                _.last_err = ShlexError.BufferOverflow;
                return null;
            }
            out[w] = ch2;
            w += 1;
        }
        return w;
    }

    /// Parses the interior of a double-quoted string (`"..."`) into `out[w..]`, handling
    /// POSIX escapes `\$`, `` \` ``, `\"`, `\\`, and `\<newline>` line continuation.
    fn parseDouble(*_, out: []u8, w_start: usize) -> usize? {
        let w = w_start;
        while (true) {
            const ch2_opt = _.nextChar();
            if (ch2_opt == null) {
                _.last_err = ShlexError.UnclosedDoubleQuote;
                return null;
            }
            const ch2: u8 = ch2_opt orelse return null;
            if (ch2 == '\\') {
                const ch3_opt = _.nextChar();
                if (ch3_opt == null) {
                    _.last_err = ShlexError.UnclosedDoubleQuote;
                    return null;
                }
                const ch3: u8 = ch3_opt orelse return null;
                if (ch3 == '$' || ch3 == '`' || ch3 == '"' || ch3 == '\\') {
                    if (w >= out.len) {
                        _.last_err = ShlexError.BufferOverflow;
                        return null;
                    }
                    out[w] = ch3;
                    w += 1;
                } else if (ch3 == '\n') {
                    // \<newline> => line continuation (nothing emitted)
                } else {
                    if (w + 2 > out.len) {
                        _.last_err = ShlexError.BufferOverflow;
                        return null;
                    }
                    out[w] = '\\';
                    out[w + 1] = ch3;
                    w += 2;
                }
            } else if (ch2 == '"') {
                return w;
            } else {
                if (w >= out.len) {
                    _.last_err = ShlexError.BufferOverflow;
                    return null;
                }
                out[w] = ch2;
                w += 1;
            }
        }
        return w;
    }

    /// Parses a complete POSIX shell word starting with `first_ch` into `out`.
    fn parseWord(*_, first_ch: u8, out: []u8) -> usize? {
        let ch: u8 = first_ch;
        let w: usize = 0;
        while (true) {
            if (ch == '"') {
                const nw_opt = _.parseDouble(out, w);
                if (nw_opt == null) {
                    _.had_error = true;
                    return null;
                }
                w = nw_opt orelse return null;
            } else if (ch == '\'') {
                const nw_opt = _.parseSingle(out, w);
                if (nw_opt == null) {
                    _.had_error = true;
                    return null;
                }
                w = nw_opt orelse return null;
            } else if (ch == '\\') {
                const ch2_opt = _.nextChar();
                if (ch2_opt == null) {
                    _.had_error = true;
                    _.last_err = ShlexError.TrailingBackslash;
                    return null;
                }
                const ch2: u8 = ch2_opt orelse return null;
                if (ch2 != '\n') {
                    if (w >= out.len) {
                        _.had_error = true;
                        _.last_err = ShlexError.BufferOverflow;
                        return null;
                    }
                    out[w] = ch2;
                    w += 1;
                }
            } else if (ch == ' ' || ch == '\t' || ch == '\n') {
                break;
            } else {
                if (w >= out.len) {
                    _.had_error = true;
                    _.last_err = ShlexError.BufferOverflow;
                    return null;
                }
                out[w] = ch;
                w += 1;
            }
            const next_opt = _.nextChar();
            if (next_opt == null) {
                break;
            }
            ch = next_opt orelse break;
        }
        return w;
    }

    /// Advances the iterator and writes the next decoded shell word into `out`.
    /// Returns the number of bytes written, or `null` on EOF or lexical error (check `had_error`).
    ///
    /// Mirrors Rust `Iterator::next for bytes::Shlex`.
    pub fn nextWord(*_, out: []u8) -> usize? {
        let ch: u8 = _.nextChar() orelse return null;
        while (true) {
            if (ch == ' ' || ch == '\t' || ch == '\n') {
                // skip whitespace
            } else if (ch == '#') {
                // POSIX comment: skip until newline or EOF
                while (true) {
                    const ch2: u8 = _.nextChar() orelse return null;
                    if (ch2 == '\n') {
                        break;
                    }
                }
            } else {
                break;
            }
            ch = _.nextChar() orelse return null;
        }
        return _.parseWord(ch, out);
    }

    /// Returns the 1-based current line number.
    pub fn lineNo() -> usize {
        return _.line_no;
    }

    /// Returns true if a lexical error was encountered during iteration.
    pub fn hasError() -> bool {
        return _.had_error;
    }
}

impl WordIterator for BytesShlex {
    pub fn remainingBytes() -> usize {
        if (_.pos >= _.input.len) {
            return 0;
        }
        return _.input.len - _.pos;
    }

    pub fn isExhausted() -> bool {
        return _.pos >= _.input.len;
    }
}

/// An iterator that takes a UTF-8 input string and splits it into words using POSIX shell syntax.
///
/// Wraps `BytesShlex` and guarantees valid UTF-8 output for valid UTF-8 input.
///
/// Mirrors Rust `shlex::Shlex`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Shlex {
    /// Underlying byte-level POSIX shell lexer.
    pub inner: BytesShlex,

    /// Creates a new `Shlex` iterator from a UTF-8 string slice.
    pub static fn init(in_str: string) -> Shlex {
        return Shlex{ inner: BytesShlex.init(in_str) };
    }

    /// Constructs a `Shlex` from a `BytesShlex` whose input is known to be valid UTF-8.
    pub static fn fromBytes(bytes: BytesShlex) -> Shlex {
        return Shlex{ inner: bytes };
    }

    /// Returns a copy of the underlying `BytesShlex`.
    pub fn asBytes() -> BytesShlex {
        return _.inner;
    }

    /// Advances the iterator and returns the next decoded word slice backed by `out`,
    /// or `null` on EOF / lexical error (check `hadError()`).
    pub fn nextWord(*_, out: []u8) -> string? {
        const n = _.inner.nextWord(out) orelse return null;
        return out[0..n];
    }

    /// Returns the 1-based current line number tracked by the lexer.
    pub fn lineNo() -> usize {
        return _.inner.line_no;
    }

    /// Returns true if a lexical error occurred during iteration.
    pub fn hadError() -> bool {
        return _.inner.had_error;
    }
}

impl WordIterator for Shlex {
    pub fn remainingBytes() -> usize {
        if (_.inner.pos >= _.inner.input.len) {
            return 0;
        }
        return _.inner.input.len - _.inner.pos;
    }

    pub fn isExhausted() -> bool {
        return _.inner.pos >= _.inner.input.len;
    }
}

/// Consumes the entire byte slice using `BytesShlex` and returns all parsed words in a
/// zero-allocation `SplitResult`. Sets `ok = false` if the input was erroneous.
///
/// Mirrors Rust `shlex::bytes::split`.
pub fn bytesSplit(in_bytes: []const u8) -> SplitResult {
    let res = SplitResult.empty();
    let shl = BytesShlex.init(in_bytes);
    let pool_pos: usize = 0;

    while (true) {
        const avail = MAX_POOL_BYTES - pool_pos;
        const n = shl.nextWord(res.pool[pool_pos .. pool_pos + avail]) orelse break;
        if (res.count >= MAX_TOKENS) {
            res.ok = false;
            res.err = ShlexError.TooManyTokens;
            return res;
        }
        res.starts[res.count] = pool_pos;
        res.lens[res.count] = n;
        res.count += 1;
        pool_pos += n;
    }

    if (shl.had_error) {
        res.ok = false;
        res.err = shl.last_err;
    }
    return res;
}

/// Convenience function that consumes the entire UTF-8 string using `Shlex` and returns all
/// parsed words in a zero-allocation `SplitResult`.
///
/// Mirrors Rust `shlex::split` (supports `\\\n` line continuation and multiline `#...\n` comments).
pub fn split(in_str: string) -> SplitResult {
    return bytesSplit(in_str);
}

/// Quotes a single shell argument into `out` using classic POSIX single-quote escaping (`'\''`).
///
/// Returns the written slice inside `out`. Unquoted safe strings are copied verbatim.
pub fn quoteArg(arg: string, out: []u8) -> string {
    if (!needsQuote(arg)) {
        const n = appendSlice(out, 0, arg);
        return out[0..n];
    }
    if (arg.len == 0) {
        const n = writeStr("''", out, 0 as usize);
        return out[0..n];
    }
    let pos: usize = 0;
    pos = appendByte(out, pos, '\'');
    let i: usize = 0;
    while (i < arg.len) {
        const next_q = shlexFindByteSimd(arg, '\'', i);
        if (next_q > i) {
            pos = appendSlice(out, pos, arg[i..next_q]);
        }
        if (next_q < arg.len) {
            pos = writeStr("'\\''", out, pos);
            i = next_q + 1;
        } else {
            break;
        }
    }
    pos = appendByte(out, pos, '\'');
    return out[0..pos];
}

/// Joins an array of shell arguments into a single space-separated command string in `out`,
/// quoting each argument with `quoteArg`.
pub fn joinArgs(args: []const string, out: []u8) -> string {
    let pos: usize = 0;
    let tmp: [512]u8 = undefined;
    let i: usize = 0;
    while (i < args.len) {
        if (i > 0) {
            pos = appendByte(out, pos, ' ');
        }
        const q = quoteArg(args[i], tmp[0..512]);
        pos = appendSlice(out, pos, q);
        i += 1;
    }
    return out[0..pos];
}

/// SIMD-accelerated single-pass POSIX shell splitter into a zero-allocation `SplitResult`.
///
/// Handles single quotes, double quotes with POSIX backslash escapes, unquoted backslash
/// escapes, and `#` comments at word start.
pub fn splitShell(cmd: string) -> SplitResult {
    let res = SplitResult.empty();
    let pool_pos: usize = 0;
    let i: usize = 0;

    while (i < cmd.len) {
        while (i < cmd.len && (SHLEX_CHAR_LUT[cmd[i] as usize] & SHLEX_FLAG_SPACE) != 0) {
            i += 1;
        }
        if (i >= cmd.len) {
            break;
        }
        // POSIX comment at start of word
        if (cmd[i] == '#') {
            break;
        }
        if (res.count >= MAX_TOKENS) {
            res.ok = false;
            res.err = ShlexError.TooManyTokens;
            return res;
        }

        const tok_start = pool_pos;
        while (i < cmd.len && (SHLEX_CHAR_LUT[cmd[i] as usize] & SHLEX_FLAG_SPACE) == 0) {
            const c = cmd[i];
            if (c == '\'') {
                i += 1;
                const close_idx = shlexFindByteSimd(cmd, '\'', i);
                const run_len = close_idx - i;
                if (pool_pos + run_len > MAX_POOL_BYTES) {
                    res.ok = false;
                    res.err = ShlexError.BufferOverflow;
                    return res;
                }
                if (run_len > 0) {
                    @memcpy(res.pool[pool_pos .. pool_pos + run_len], cmd[i..close_idx]);
                    pool_pos += run_len;
                }
                if (close_idx >= cmd.len) {
                    res.ok = false;
                    res.err = ShlexError.UnclosedSingleQuote;
                    return res;
                }
                i = close_idx + 1;
            } else if (c == '"') {
                i += 1;
                let closed = false;
                while (i < cmd.len) {
                    const next_spec = shlexFindTwoBytesSimd(cmd, '"', '\\', i);
                    const run_len = next_spec - i;
                    if (run_len > 0) {
                        if (pool_pos + run_len > MAX_POOL_BYTES) {
                            res.ok = false;
                            res.err = ShlexError.BufferOverflow;
                            return res;
                        }
                        @memcpy(res.pool[pool_pos .. pool_pos + run_len], cmd[i..next_spec]);
                        pool_pos += run_len;
                        i = next_spec;
                    }
                    if (i >= cmd.len) {
                        break;
                    }
                    const dc = cmd[i];
                    if (dc == '"') {
                        closed = true;
                        i += 1;
                        break;
                    }
                    if (dc == '\\' && i + 1 < cmd.len) {
                        const nxt = cmd[i + 1];
                        if ((SHLEX_CHAR_LUT[nxt as usize] & SHLEX_FLAG_DBL_ESC) != 0) {
                            if (pool_pos >= MAX_POOL_BYTES) {
                                res.ok = false;
                                res.err = ShlexError.BufferOverflow;
                                return res;
                            }
                            res.pool[pool_pos] = nxt;
                            pool_pos += 1;
                            i += 2;
                            continue;
                        }
                    }
                    if (pool_pos >= MAX_POOL_BYTES) {
                        res.ok = false;
                        res.err = ShlexError.BufferOverflow;
                        return res;
                    }
                    res.pool[pool_pos] = dc;
                    pool_pos += 1;
                    i += 1;
                }
                if (!closed) {
                    res.ok = false;
                    res.err = ShlexError.UnclosedDoubleQuote;
                    return res;
                }
            } else if (c == '\\') {
                if (i + 1 >= cmd.len) {
                    res.ok = false;
                    res.err = ShlexError.TrailingBackslash;
                    return res;
                }
                if (pool_pos >= MAX_POOL_BYTES) {
                    res.ok = false;
                    res.err = ShlexError.BufferOverflow;
                    return res;
                }
                res.pool[pool_pos] = cmd[i + 1];
                pool_pos += 1;
                i += 2;
            } else {
                const run_start = i;
                i += 1;
                while (i < cmd.len && (SHLEX_CHAR_LUT[cmd[i] as usize] & SHLEX_FLAG_UNQUOTED_STOP) == 0) {
                    i += 1;
                }
                const run_len = i - run_start;
                if (pool_pos + run_len > MAX_POOL_BYTES) {
                    res.ok = false;
                    res.err = ShlexError.BufferOverflow;
                    return res;
                }
                @memcpy(res.pool[pool_pos .. pool_pos + run_len], cmd[run_start..i]);
                pool_pos += run_len;
            }
        }

        res.starts[res.count] = tok_start;
        res.lens[res.count] = pool_pos - tok_start;
        res.count += 1;
    }

    return res;
}

export {
    SHLEX_STD_ENABLED,
    MAX_TOKENS,
    MAX_POOL_BYTES,
    ShlexError,
    QuoteError,
    QuotingStrategy,
    QuotingStrategyResult,
    QuoteOutcome,
    Display,
    From,
    WordIterator,
    SplitResult,
    BytesQuoter,
    Quoter,
    BytesShlex,
    Shlex,
    unquotedOk,
    unquotedOkFast,
    singleQuotedOk,
    doubleQuotedOk,
    quotingStrategy,
    appendQuotedChunk,
    needsQuote,
    hasShellMetachars,
    quoteArg,
    joinArgs,
    splitShell,
    split,
    bytesSplit,
    tryQuote,
    tryJoin,
    bytesTryQuote,
    bytesTryJoin,
};

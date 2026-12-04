// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Replacement traits (`Replacer`, `ReplacerRef`, `NoExpand`) and `$` capture
// expansion for both `&str` and `&[u8]` haystacks (1:1 port of `Replacer` sections
// in `src/regex/string.rs` and `src/regex/bytes.rs`).

import { writeByteToBuf, writeBytesToBuf, strEquals } from "./error.cp";
import { findByte } from "./find_byte.cp";
import { CompiledProgram, SlotTable, Span, isWordByte } from "./engine.cp";

const FEATURE_PERF_LITERAL: bool = true;

/// Lightweight borrowed capture context passed to [`Replacer`] and [`BytesReplacer`]
/// implementations during replacement expansion.
@[Clone, Debug]
pub struct CaptureContext {
    /// The full haystack slice being searched.
    pub haystack: []const u8,
    /// The matched capture slot offsets.
    pub slots: SlotTable,
    /// Pointer to the compiled program (for named capture group lookup).
    pub prog: *const CompiledProgram,

    /// Returns the `[start, end)` span of capture group `i`, or `null` if unmatched.
    pub fn getSpan(i: usize): Span? {
        return _.slots.getSpan(i);
    }

    /// Returns the matched byte slice of capture group `i`, or `null` if unmatched.
    pub fn getSlice(i: usize): ([]const u8)? {
        if (sp := _.slots.getSpan(i)) {
            return _.haystack[sp.start..sp.end];
        }
        return null;
    }

    /// Returns the matched byte slice of named capture group `name`, or `null` if unmatched.
    pub fn getNamedSlice(name: string): ([]const u8)? {
        if (idx := _.prog.findGroupByName(name)) {
            return _.getSlice(idx);
        }
        return null;
    }

    /// Returns the total number of capture groups (including group 0).
    pub fn len(): usize {
        return _.slots.group_len;
    }
}

/// Checks whether a replacement template contains any `$` expansion directives.
///
/// Mirrors `no_expansion` in Rust `regex/src/regex/string.rs` and `bytes.rs`:
/// if `$` does not appear anywhere in `replacement`, returns `replacement`
/// directly to enable the fast literal copy path; otherwise returns `null`.
@cfg(FEATURE_PERF_LITERAL)
pub fn noExpansionBytes(replacement: []const u8): ([]const u8)? {
    if (findByte('$', replacement) != null) {
        return null;
    }
    return replacement;
}

/// String specialization of [`noExpansionBytes`].
pub fn noExpansionStr(replacement: string): string? {
    if (findByte('$', replacement) != null) {
        return null;
    }
    return replacement;
}

/// Returns `true` if `b` is valid inside an unbraced capture name (`$name`).
fn isValidCapNameByte(b: u8): bool {
    return isWordByte(b);
}

/// Parses a decimal unsigned integer from `s`, returning `null` if non-numeric or empty.
fn parsePureDecimal(s: []const u8): usize? {
    if (s.len == 0) {
        return null;
    }
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        let b: u8 = s[i];
        if (b < '0' || b > '9') {
            return null;
        }
        val = val * 10 + ((b - '0') as usize);
        i = i + 1;
    }
    return val;
}

/// Expands all `$name`, `${name}`, `$0`, `$1`, and `$$` references in `replacement`
/// using the captures in `ctx`, writing the result into `dst[dst_pos..]`.
///
/// Returns the updated write cursor position in `dst`.
///
/// Mirrors `regex_automata::util::interpolate::bytes` / `Captures::expand`.
pub fn expandCaptureTemplate(
    ctx: *const CaptureContext,
    replacement: []const u8,
    dst: []u8,
    dst_pos: usize,
): usize {
    let out: usize = dst_pos;
    let i: usize = 0;
    let len: usize = replacement.len;

    while (i < len) {
        let rem = replacement[i..len];
        let dollar = findByte('$', rem);
        if (off := dollar) {
            if (off > 0) {
                out = writeBytesToBuf(dst, out, replacement[i..i + off]);
            }
            i = i + off + 1; // advance past '$'
            if (i >= len) {
                // Trailing bare '$' is emitted literally
                out = writeByteToBuf(dst, out, '$');
                break;
            }
            let next: u8 = replacement[i];
            if (next == '$') {
                // Escaped '$$' -> literal '$'
                out = writeByteToBuf(dst, out, '$');
                i = i + 1;
            } else if (next == '{') {
                // Braced reference: ${name} or ${0}
                let close = findByte('}', replacement[i + 1..len]);
                if (coff := close) {
                    let ref_name = replacement[i + 1..i + 1 + coff];
                    i = i + 1 + coff + 1;
                    if (num := parsePureDecimal(ref_name)) {
                        if (sl := ctx.getSlice(num)) {
                            out = writeBytesToBuf(dst, out, sl);
                        }
                    } else if (ref_name.len > 0) {
                        if (sl := ctx.getNamedSlice(ref_name)) {
                            out = writeBytesToBuf(dst, out, sl);
                        }
                    }
                } else {
                    // Unclosed '${' is emitted literally
                    out = writeByteToBuf(dst, out, '$');
                }
            } else if (isValidCapNameByte(next)) {
                // Unbraced reference: $0, $1, $foo
                let start_name: usize = i;
                while (i < len && isValidCapNameByte(replacement[i])) {
                    i = i + 1;
                }
                let ref_name = replacement[start_name..i];
                if (num := parsePureDecimal(ref_name)) {
                    if (sl := ctx.getSlice(num)) {
                        out = writeBytesToBuf(dst, out, sl);
                    }
                } else {
                    if (sl := ctx.getNamedSlice(ref_name)) {
                        out = writeBytesToBuf(dst, out, sl);
                    }
                }
            } else {
                // '$' followed by non-identifier byte is emitted literally
                out = writeByteToBuf(dst, out, '$');
            }
        } else {
            out = writeBytesToBuf(dst, out, rem);
            break;
        }
    }

    return out;
}

// ============================================================================
// String Replacer Trait & Implementations (`regex::Replacer`)
// ============================================================================

/// A trait for types that can be used to replace matches in a `&str` haystack.
///
/// In general, users of this crate shouldn't need to implement this trait,
/// since implementations are already provided for [`StrReplacer`], [`NoExpand`],
/// [`FnReplacer`], and [`ReplacerRef`].
///
/// Mirrors Rust `regex::Replacer`.
pub trait Replacer {
    /// Appends text to `dst[dst_pos..]` to replace the current match in `caps`.
    ///
    /// Returns the new write cursor position in `dst`.
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize;

    /// Returns a fixed replacement string if no capture expansion is needed.
    ///
    /// If this returns a non-null string, the caller can skip capture extraction
    /// and substitute the returned literal directly.
    fn noExpansion(*_): string? {
        return null;
    }
}

/// A by-reference adaptor for a [`Replacer`].
///
/// This allows using a `Replacer` value across multiple calls to
/// `Regex.replace`, `Regex.replaceAll`, or `Regex.replacen` without moving
/// ownership.
///
/// Mirrors Rust `regex::ReplacerRef<'a, R>`.
@[Debug]
pub struct ReplacerRef<R> {
    /// Mutable pointer to the underlying replacer.
    pub inner: *R,

    /// Wraps a mutable pointer to `inner` in a `ReplacerRef`.
    pub static fn new(inner: *R): ReplacerRef<R> {
        return ReplacerRef<R> { inner: inner };
    }

    /// Delegates `replaceAppend` to the referenced replacer.
    pub fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return _.inner.replaceAppend(caps, dst, dst_pos);
    }

    /// Delegates `noExpansion` to the referenced replacer.
    pub fn noExpansion(*_): string? {
        return _.inner.noExpansion();
    }
}

/// A helper type for forcing literal string replacement without `$` expansion.
///
/// It can be used with `Regex.replace`, `Regex.replaceAll`, and `Regex.replacen`
/// to prevent `$name` or `$1` from being interpreted as capture references.
///
/// Mirrors Rust `regex::NoExpand<'s>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct NoExpand {
    /// The literal replacement text.
    pub text: string,

    /// Wraps `text` in a [`NoExpand`] literal replacer.
    pub static fn new(text: string): NoExpand {
        return NoExpand { text: text };
    }

    /// Returns a [`ReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): ReplacerRef<NoExpand> {
        return ReplacerRef<NoExpand>.new(_);
    }
}

impl Replacer for NoExpand {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        * = caps;
        return writeBytesToBuf(dst, dst_pos, _.text);
    }

    fn noExpansion(*_): string? {
        return _.text;
    }
}

/// Standard string-template replacer implementing [`Replacer`] with `$` capture expansion.
///
/// Mirrors `impl Replacer for &str` / `impl Replacer for String` in Rust `regex`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StrReplacer {
    /// The replacement template string (may contain `$0`, `$1`, `$name`, `${name}`, `$$`).
    pub template: string,

    /// Constructs a [`StrReplacer`] from `template`.
    pub static fn new(template: string): StrReplacer {
        return StrReplacer { template: template };
    }

    /// Returns a [`ReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): ReplacerRef<StrReplacer> {
        return ReplacerRef<StrReplacer>.new(_);
    }
}

impl Replacer for StrReplacer {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return expandCaptureTemplate(caps, _.template, dst, dst_pos);
    }

    fn noExpansion(*_): string? {
        return noExpansionStr(_.template);
    }
}

/// Callback-based string replacer mirroring `impl<F: FnMut(&Captures) -> T> Replacer for F`.
@[Debug]
pub struct FnReplacer {
    /// Replacement callback invoked for each match.
    pub func: fn(*const CaptureContext, []u8, usize): usize,

    /// Constructs a [`FnReplacer`] from a callback function.
    pub static fn new(func: fn(*const CaptureContext, []u8, usize): usize): FnReplacer {
        return FnReplacer { func: func };
    }

    /// Returns a [`ReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): ReplacerRef<FnReplacer> {
        return ReplacerRef<FnReplacer>.new(_);
    }
}

impl Replacer for FnReplacer {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return _.func(caps, dst, dst_pos);
    }

    fn noExpansion(*_): string? {
        return null;
    }
}

// ============================================================================
// Bytes Replacer Trait & Implementations (`regex::bytes::Replacer`)
// ============================================================================

/// A trait for types that can be used to replace matches in a `&[u8]` haystack.
///
/// Mirrors Rust `regex::bytes::Replacer`.
pub trait BytesReplacer {
    /// Appends bytes to `dst[dst_pos..]` to replace the current match in `caps`.
    ///
    /// Returns the new write cursor position in `dst`.
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize;

    /// Returns a fixed replacement byte slice if no capture expansion is needed.
    fn noExpansion(*_): ([]const u8)? {
        return null;
    }
}

/// A by-reference adaptor for a [`BytesReplacer`].
///
/// Mirrors Rust `regex::bytes::ReplacerRef<'a, R>`.
@[Debug]
pub struct BytesReplacerRef<R> {
    /// Mutable pointer to the underlying bytes replacer.
    pub inner: *R,

    /// Wraps a mutable pointer to `inner` in a `BytesReplacerRef`.
    pub static fn new(inner: *R): BytesReplacerRef<R> {
        return BytesReplacerRef<R> { inner: inner };
    }

    /// Delegates `replaceAppend` to the referenced replacer.
    pub fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return _.inner.replaceAppend(caps, dst, dst_pos);
    }

    /// Delegates `noExpansion` to the referenced replacer.
    pub fn noExpansion(*_): ([]const u8)? {
        return _.inner.noExpansion();
    }
}

/// A helper type for forcing literal byte-slice replacement without `$` expansion.
///
/// Mirrors Rust `regex::bytes::NoExpand<'s>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BytesNoExpand {
    /// The literal replacement bytes.
    pub bytes: []const u8,

    /// Wraps `bytes` in a [`BytesNoExpand`] literal replacer.
    pub static fn new(bytes: []const u8): BytesNoExpand {
        return BytesNoExpand { bytes: bytes };
    }

    /// Returns a [`BytesReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): BytesReplacerRef<BytesNoExpand> {
        return BytesReplacerRef<BytesNoExpand>.new(_);
    }
}

impl BytesReplacer for BytesNoExpand {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        * = caps;
        return writeBytesToBuf(dst, dst_pos, _.bytes);
    }

    fn noExpansion(*_): ([]const u8)? {
        return _.bytes;
    }
}

/// Standard byte-slice template replacer implementing [`BytesReplacer`] with `$` expansion.
///
/// Mirrors `impl Replacer for &[u8]` / `impl Replacer for Vec<u8>` in Rust `regex::bytes`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BytesSliceReplacer {
    /// The replacement byte template (may contain `$0`, `$1`, `$name`, `${name}`, `$$`).
    pub template: []const u8,

    /// Constructs a [`BytesSliceReplacer`] from `template`.
    pub static fn new(template: []const u8): BytesSliceReplacer {
        return BytesSliceReplacer { template: template };
    }

    /// Returns a [`BytesReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): BytesReplacerRef<BytesSliceReplacer> {
        return BytesReplacerRef<BytesSliceReplacer>.new(_);
    }
}

impl BytesReplacer for BytesSliceReplacer {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return expandCaptureTemplate(caps, _.template, dst, dst_pos);
    }

    fn noExpansion(*_): ([]const u8)? {
        return noExpansionBytes(_.template);
    }
}

/// Callback-based bytes replacer mirroring `impl<F: FnMut(&Captures) -> T> Replacer for F`.
@[Debug]
pub struct BytesFnReplacer {
    /// Replacement callback invoked for each match.
    pub func: fn(*const CaptureContext, []u8, usize): usize,

    /// Constructs a [`BytesFnReplacer`] from a callback function.
    pub static fn new(func: fn(*const CaptureContext, []u8, usize): usize): BytesFnReplacer {
        return BytesFnReplacer { func: func };
    }

    /// Returns a [`BytesReplacerRef`] borrowing this replacer.
    pub fn byRef(*_): BytesReplacerRef<BytesFnReplacer> {
        return BytesReplacerRef<BytesFnReplacer>.new(_);
    }
}

impl BytesReplacer for BytesFnReplacer {
    fn replaceAppend(*_, caps: *const CaptureContext, dst: []u8, dst_pos: usize): usize {
        return _.func(caps, dst, dst_pos);
    }

    fn noExpansion(*_): ([]const u8)? {
        return null;
    }
}

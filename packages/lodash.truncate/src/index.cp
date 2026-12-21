// Source: npm/lodash.truncate@4.4.2 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 632 -> CP LOC: 602 (95.3%)
const std = @import("std");
import { isSpace, isAlnum, isDigit, isHexDigit, trim, strEq } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

/// Used as default options for `truncate`.
pub const DEFAULT_TRUNC_LENGTH: i64 = 30;
pub const DEFAULT_TRUNC_OMISSION: []const u8 = "...";

/// Used as references for various `Number` constants.
pub const INFINITY: f64 = std.math.inf(f64);
pub const MAX_INTEGER: f64 = 1.7976931348623157e+308;
pub const NAN: f64 = std.math.nan(f64);

/// `Object#toString` result references.
pub const REGEXP_TAG: []const u8 = "[object RegExp]";
pub const SYMBOL_TAG: []const u8 = "[object Symbol]";

/// Separator kind for `truncate`.
pub enum SeparatorKind {
    none,
    literal,
    regex,
}

/// Separator configuration for `truncate` (none, literal string, or regex pattern).
pub struct Separator {
    pub kind: SeparatorKind = SeparatorKind.none,
    pub value: []const u8 = "",

    pub static fn none(): Separator {
        return Separator { kind: SeparatorKind.none, value: "" };
    }

    pub static fn fromString(s: []const u8): Separator {
        return Separator { kind: SeparatorKind.literal, value: s };
    }

    pub static fn fromRegex(pattern: []const u8): Separator {
        return Separator { kind: SeparatorKind.regex, value: pattern };
    }
}

/// Options struct matching `lodash.truncate@4.4.2`.
pub struct TruncateOptions {
    pub length: i64 = DEFAULT_TRUNC_LENGTH,
    pub omission: []const u8 = DEFAULT_TRUNC_OMISSION,
    pub separator: Separator = Separator {},

    pub static fn defaults(): TruncateOptions {
        return TruncateOptions {};
    }
}

/// Returns true if `cp` is a combining diacritical mark or combining symbol mark.
pub fn isComboMark(cp: u32): bool {
    return (cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0xFE20 && cp <= 0xFE23) ||
        (cp >= 0x20D0 && cp <= 0x20F0);
}

/// Returns true if `cp` is a variation selector (`\ufe0e` or `\ufe0f`).
pub fn isVariationSelector(cp: u32): bool {
    return cp == 0xFE0E || cp == 0xFE0F;
}

/// Returns true if `cp` is an emoji Fitzpatrick skin-tone modifier (`U+1F3FB..U+1F3FF`).
pub fn isFitzpatrick(cp: u32): bool {
    return cp >= 0x1F3FB && cp <= 0x1F3FF;
}

/// Returns true if `cp` is a regional indicator symbol (`U+1F1E6..U+1F1FF`).
pub fn isRegionalIndicator(cp: u32): bool {
    return cp >= 0x1F1E6 && cp <= 0x1F1FF;
}

/// Checks if `input` contains Unicode symbols (ZWJ, astral planes, combining marks, variation selectors)
/// matching lodash's `reHasUnicode`.
pub fn hasUnicode(input: []const u8): bool {
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x80) {
            i += 1;
            continue;
        }
        const decoded = decodeCodepoint(input, i);
        const step: usize = if (decoded.len > 0) decoded.len else 1;
        if (decoded.valid) {
            const cp = decoded.codepoint;
            if (cp == 0x200D || cp >= 0x10000 || isComboMark(cp) || isVariationSelector(cp)) {
                return true;
            }
        }
        i += step;
    }
    return false;
}

/// Consumes one Unicode symbol / grapheme cluster starting at `offset` in `input`,
/// returning the end byte index (matching lodash's `reUnicode`).
fn nextUnicodeSymbolEnd(input: []const u8, offset: usize): usize {
    const first = decodeCodepoint(input, offset);
    let pos: usize = offset + (if (first.len > 0) first.len else 1);

    // Regional indicator pair (e.g. flags)
    if (first.valid && isRegionalIndicator(first.codepoint) && pos < input.len) {
        const second = decodeCodepoint(input, pos);
        if (second.valid && isRegionalIndicator(second.codepoint)) {
            pos += second.len;
        }
    }

    // Optional variation selector, combining marks, Fitzpatrick modifiers, and ZWJ chains
    while (pos < input.len) {
        const next = decodeCodepoint(input, pos);
        if (!next.valid || next.len == 0) break;
        const cp = next.codepoint;
        if (isVariationSelector(cp) || isComboMark(cp) || isFitzpatrick(cp)) {
            pos += next.len;
            continue;
        }
        if (cp == 0x200D) {
            // Zero-width joiner followed by another symbol
            const after_zwj = pos + next.len;
            if (after_zwj >= input.len) break;
            const joined = decodeCodepoint(input, after_zwj);
            if (!joined.valid || joined.len == 0) break;
            pos = after_zwj + joined.len;
            if (isRegionalIndicator(joined.codepoint) && pos < input.len) {
                const pair = decodeCodepoint(input, pos);
                if (pair.valid && isRegionalIndicator(pair.codepoint)) {
                    pos += pair.len;
                }
            }
            continue;
        }
        break;
    }
    return pos;
}

/// Gets the size of an ASCII string (`asciiSize`).
pub fn asciiSize(input: []const u8): usize {
    return input.len;
}

/// Gets the number of Unicode symbols in `input` (`unicodeSize`).
pub fn unicodeSize(input: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        i = nextUnicodeSymbolEnd(input, i);
        count += 1;
    }
    return count;
}

/// Gets the number of symbols in `input` (`stringSize`).
pub fn stringSize(input: []const u8): usize {
    return if (hasUnicode(input)) unicodeSize(input) else asciiSize(input);
}

/// Converts an ASCII `input` string into an array of 1-byte slices (`asciiToArray`).
pub fn asciiToArray(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    let out = try unsafe { allocator.alloc([]const u8, input.len) };
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        out[i] = input[i .. i + 1];
    }
    return out;
}

/// Converts a Unicode `input` string into an array of symbol slices (`unicodeToArray`).
pub fn unicodeToArray(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer list.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const end = nextUnicodeSymbolEnd(input, i);
        try list.append(allocator, input[i..end]);
        i = end;
    }
    return try list.toOwnedSlice(allocator);
}

/// Converts `input` into an array of its symbols (`stringToArray`).
pub fn stringToArray(allocator: std.mem.Allocator, input: []const u8): ![][]const u8 {
    return if (hasUnicode(input)) unicodeToArray(allocator, input) else asciiToArray(allocator, input);
}

/// The base implementation of `_.slice` for string slices (`baseSlice`).
pub fn baseSlice(
    allocator: std.mem.Allocator,
    items: []const []const u8,
    start_in: i64,
    end_in: i64,
): ![][]const u8 {
    const len_i64: i64 = @intCast(items.len);
    let start: i64 = start_in;
    let end: i64 = end_in;

    if (start < 0) {
        start = if (-start > len_i64) 0 else (len_i64 + start);
    }
    if (end > len_i64) {
        end = len_i64;
    }
    if (end < 0) {
        end += len_i64;
    }
    const out_len: usize = if (start > end) 0 else @intCast(end - start);
    const start_u: usize = if (start < 0) 0 else @intCast(start);

    let result = try unsafe { allocator.alloc([]const u8, out_len) };
    let idx: usize = 0;
    while (idx < out_len) : (idx += 1) {
        result[idx] = items[idx + start_u];
    }
    return result;
}

/// Casts `items` to a slice if needed (`castSlice`).
pub fn castSlice(
    allocator: std.mem.Allocator,
    items: []const []const u8,
    start: i64,
    end_opt: i64?,
): ![][]const u8 {
    const len_i64: i64 = @intCast(items.len);
    const end = end_opt orelse len_i64;
    if (start == 0 && end >= len_i64) {
        return try unsafe { allocator.dupe([]const u8, items) };
    }
    return try baseSlice(allocator, items, start, end);
}

/// Checks if `s` is a bad signed hexadecimal string (`/^[-+]0x[0-9a-f]+$/i`).
fn isBadHex(s: []const u8): bool {
    if (s.len < 4) return false;
    if (s[0] != '+' && s[0] != '-') return false;
    if (s[1] != '0' || (s[2] != 'x' && s[2] != 'X')) return false;
    for (i of 3..s.len) {
        if (!isHexDigit(s[i])) return false;
    }
    return true;
}

/// Checks if `s` is a binary string (`/^0b[01]+$/i`).
fn isBinaryStr(s: []const u8): bool {
    if (s.len < 3) return false;
    if (s[0] != '0' || (s[1] != 'b' && s[1] != 'B')) return false;
    for (i of 2..s.len) {
        if (s[i] != '0' && s[i] != '1') return false;
    }
    return true;
}

/// Checks if `s` is an octal string (`/^0o[0-7]+$/i`).
fn isOctalStr(s: []const u8): bool {
    if (s.len < 3) return false;
    if (s[0] != '0' || (s[1] != 'o' && s[1] != 'O')) return false;
    for (i of 2..s.len) {
        if (s[i] < '0' || s[i] > '7') return false;
    }
    return true;
}

/// Converts a string to a number matching lodash's `toNumber` (handles trim, 0b, 0o, bad hex).
pub fn toNumberFromString(input: []const u8): f64 {
    const s = trim(input);
    if (s.len == 0) return 0.0;
    if (isBinaryStr(s)) {
        const v = std.fmt.parseInt(u64, s[2..], 2) catch return NAN;
        return @floatFromInt(v);
    }
    if (isOctalStr(s)) {
        const v = std.fmt.parseInt(u64, s[2..], 8) catch return NAN;
        return @floatFromInt(v);
    }
    if (isBadHex(s)) return NAN;
    if (strEq(s, "Infinity") || strEq(s, "+Infinity")) return INFINITY;
    if (strEq(s, "-Infinity")) return -INFINITY;
    return std.fmt.parseFloat(f64, s) catch NAN;
}

/// Converts `value` to a finite number (`toFinite`).
pub fn toFinite(value: f64): f64 {
    if (std.math.isNan(value) || value == 0.0) return 0.0;
    if (std.math.isInf(value)) {
        return if (value < 0.0) -MAX_INTEGER else MAX_INTEGER;
    }
    return value;
}

/// Converts `value` to an integer (`toInteger`).
pub fn toInteger(value: f64): i64 {
    const f = toFinite(value);
    if (f >= @as(f64, @floatFromInt(std.math.maxInt(i64)))) return std.math.maxInt(i64);
    if (f <= @as(f64, @floatFromInt(std.math.minInt(i64)))) return std.math.minInt(i64);
    const truncated = @trunc(f);
    return @intFromFloat(truncated);
}

// ============================================================================
// Lightweight RegExp separator engine for `truncate` (supports literals, `.`,
// `\s`, `\S`, `\w`, `\W`, `\d`, `\D`, `[...]`, `?`, `*`, `+`, `|`, `^`, `$`)
// ============================================================================

struct Atom {
    kind: AtomKind,
    ch: u8 = 0,
    class_start: usize = 0,
    class_end: usize = 0,
    negated: bool = false,
}

enum AtomKind {
    literal,
    any_char,
    space,
    not_space,
    word,
    not_word,
    digit,
    not_digit,
    char_class,
}

struct ParsedAtom {
    atom: Atom,
    next_idx: usize,
    quantifier: u8,
}

fn parseAtom(pat: []const u8, idx: usize): ParsedAtom {
    let pos = idx;
    let atom = Atom { kind: AtomKind.literal, ch: pat[pos] };
    if (pat[pos] == '\\' && pos + 1 < pat.len) {
        const esc = pat[pos + 1];
        pos += 2;
        atom = switch (esc) {
            's' => Atom { kind: AtomKind.space },
            'S' => Atom { kind: AtomKind.not_space },
            'w' => Atom { kind: AtomKind.word },
            'W' => Atom { kind: AtomKind.not_word },
            'd' => Atom { kind: AtomKind.digit },
            'D' => Atom { kind: AtomKind.not_digit },
            else => Atom { kind: AtomKind.literal, ch: esc },
        };
    } else if (pat[pos] == '.') {
        atom = Atom { kind: AtomKind.any_char };
        pos += 1;
    } else if (pat[pos] == '[') {
        pos += 1;
        let neg = false;
        if (pos < pat.len && pat[pos] == '^') {
            neg = true;
            pos += 1;
        }
        const cs = pos;
        while (pos < pat.len && pat[pos] != ']') : (pos += 1) {}
        const ce = pos;
        if (pos < pat.len && pat[pos] == ']') pos += 1;
        atom = Atom { kind: AtomKind.char_class, class_start: cs, class_end: ce, negated: neg };
    } else {
        pos += 1;
    }

    let quant: u8 = 0;
    if (pos < pat.len && (pat[pos] == '?' || pat[pos] == '*' || pat[pos] == '+')) {
        quant = pat[pos];
        pos += 1;
    }
    return ParsedAtom { atom: atom, next_idx: pos, quantifier: quant };
}

fn matchAtom(pat: []const u8, atom: Atom, c: u8): bool {
    return switch (atom.kind) {
        .literal => c == atom.ch,
        .any_char => c != '\n' && c != '\r',
        .space => isSpace(c),
        .not_space => !isSpace(c),
        .word => isAlnum(c) || c == '_',
        .not_word => !(isAlnum(c) || c == '_'),
        .digit => isDigit(c),
        .not_digit => !isDigit(c),
        .char_class => {
            let matched = false;
            let k = atom.class_start;
            while (k < atom.class_end) {
                if (k + 2 < atom.class_end && pat[k + 1] == '-') {
                    if (c >= pat[k] && c <= pat[k + 2]) matched = true;
                    k += 3;
                } else {
                    if (c == pat[k]) matched = true;
                    k += 1;
                }
            }
            return if (atom.negated) !matched else matched;
        },
    };
}

fn matchBranchHere(pat: []const u8, p_idx: usize, p_end: usize, text: []const u8, t_idx: usize): usize? {
    if (p_idx >= p_end) return t_idx;
    if (pat[p_idx] == '$' && p_idx + 1 == p_end) {
        return if (t_idx == text.len) t_idx else null;
    }
    const pa = parseAtom(pat, p_idx);
    if (pa.quantifier == 0) {
        if (t_idx < text.len && matchAtom(pat, pa.atom, text[t_idx])) {
            return matchBranchHere(pat, pa.next_idx, p_end, text, t_idx + 1);
        }
        return null;
    }
    if (pa.quantifier == '?') {
        if (t_idx < text.len && matchAtom(pat, pa.atom, text[t_idx])) {
            if (end_pos := matchBranchHere(pat, pa.next_idx, p_end, text, t_idx + 1)) {
                return end_pos;
            }
        }
        return matchBranchHere(pat, pa.next_idx, p_end, text, t_idx);
    }
    // Greedy '*' or '+'
    const min_rep: usize = if (pa.quantifier == '+') 1 else 0;
    let max_t = t_idx;
    while (max_t < text.len && matchAtom(pat, pa.atom, text[max_t])) : (max_t += 1) {}
    if (max_t - t_idx < min_rep) return null;
    let cur = max_t;
    while (true) {
        if (end_pos := matchBranchHere(pat, pa.next_idx, p_end, text, cur)) {
            return end_pos;
        }
        if (cur == t_idx + min_rep) break;
        cur -= 1;
    }
    return null;
}

struct RegexMatch {
    start: usize,
    end: usize,
}

fn regexExecFrom(pattern: []const u8, text: []const u8, start_at: usize): RegexMatch? {
    // Split alternation branches on top-level '|'
    let pos = start_at;
    while (pos <= text.len) : (pos += 1) {
        let b_start: usize = 0;
        let i: usize = 0;
        let in_class = false;
        while (i <= pattern.len) : (i += 1) {
            if (i < pattern.len) {
                if (pattern[i] == '\\' && i + 1 < pattern.len) {
                    i += 1;
                    continue;
                }
                if (pattern[i] == '[') in_class = true;
                if (pattern[i] == ']') in_class = false;
            }
            if (i == pattern.len || (!in_class && pattern[i] == '|')) {
                let ps = b_start;
                let anchored_start = false;
                if (ps < i && pattern[ps] == '^') {
                    anchored_start = true;
                    ps += 1;
                }
                if (!anchored_start || pos == 0) {
                    if (end_pos := matchBranchHere(pattern, ps, i, text, pos)) {
                        return RegexMatch { start: pos, end: end_pos };
                    }
                }
                b_start = i + 1;
            }
        }
    }
    return null;
}

/// Searches for the first index of `pattern` in `text`, returning `null` if not found.
pub fn regexSearch(pattern: []const u8, text: []const u8): usize? {
    if (m := regexExecFrom(pattern, text, 0)) {
        return m.start;
    }
    return null;
}

/// Finds the start index of the last match of `pattern` in `text`.
pub fn regexLastMatchIndex(pattern: []const u8, text: []const u8): usize? {
    let last: usize? = null;
    let pos: usize = 0;
    while (pos <= text.len) {
        const m = regexExecFrom(pattern, text, pos) orelse break;
        last = m.start;
        pos = if (m.end > m.start) m.end else (m.start + 1);
    }
    return last;
}

fn joinSlices(allocator: std.mem.Allocator, slices: []const []const u8): ![]u8 {
    let total: usize = 0;
    for (i of 0..slices.len) {
        total += slices[i].len;
    }
    let out = try unsafe { allocator.alloc(u8, total) };
    let offset: usize = 0;
    for (i of 0..slices.len) {
        const s = slices[i];
        @memcpy(out[offset .. offset + s.len], s);
        offset += s.len;
    }
    return out;
}

/// Truncates `input` if it's longer than the given maximum string length.
/// The last characters of the truncated string are replaced with the omission
/// string which defaults to `"..."`.
///
/// Faithfully matches `lodash.truncate@4.4.2` including Unicode grapheme symbols,
/// custom `length`, custom `omission`, literal string `separator`, and RegExp `separator`.
pub fn truncate(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: TruncateOptions,
): ![]u8 {
    const length: i64 = options.length;
    const omission: []const u8 = options.omission;

    let str_length: usize = input.len;
    let str_symbols: ([][]const u8)? = null;
    defer if (syms := str_symbols) { unsafe { allocator.free(syms); } }

    if (hasUnicode(input)) {
        const syms = try stringToArray(allocator, input);
        str_symbols = syms;
        str_length = syms.len;
    }

    if (length >= @as(i64, @intCast(str_length))) {
        return try unsafe { allocator.dupe(u8, input) };
    }

    const omission_size: i64 = @intCast(stringSize(omission));
    const end_i64: i64 = length - omission_size;
    if (end_i64 < 1) {
        return try unsafe { allocator.dupe(u8, omission) };
    }
    let end: usize = @intCast(end_i64);

    let result_buf: []u8 = undefined;
    if (syms := str_symbols) {
        const sliced = try castSlice(allocator, syms, 0, end_i64);
        defer { unsafe { allocator.free(sliced); } }
        result_buf = try joinSlices(allocator, sliced);
        end += (result_buf.len - end);
    } else {
        result_buf = try unsafe { allocator.dupe(u8, input[0..end]) };
    }
    defer { unsafe { allocator.free(result_buf); } }

    let result_slice: []const u8 = result_buf;

    switch (options.separator.kind) {
        .none => {},
        .literal => {
            const sep = options.separator.value;
            // `string.indexOf(sep, end) != end`
            const at_boundary = (sep.len == 0) ||
                (end + sep.len <= input.len && std.mem.eql(u8, input[end .. end + sep.len], sep));
            if (!at_boundary) {
                if (sep.len > 0) {
                    if (idx := std.mem.lastIndexOf(u8, result_slice, sep)) {
                        result_slice = result_slice[0..idx];
                    }
                }
            }
        },
        .regex => {
            const pat = options.separator.value;
            // `if (string.slice(end).search(separator))` -> truthy when search != 0 (either not found or match > 0)
            const tail = if (end <= input.len) input[end..] else "";
            const tail_match = regexSearch(pat, tail);
            const should_trim = (tail_match == null) || (tail_match.? != 0);
            if (should_trim) {
                if (new_end := regexLastMatchIndex(pat, result_slice)) {
                    result_slice = result_slice[0..new_end];
                }
            }
        },
    }

    let out = try unsafe { allocator.alloc(u8, result_slice.len + omission.len) };
    @memcpy(out[0..result_slice.len], result_slice);
    @memcpy(out[result_slice.len..], omission);
    return out;
}

/// Convenience wrapper with default options (`length: 30, omission: "..."`).
pub fn truncateDefault(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return try truncate(allocator, input, TruncateOptions.defaults());
}

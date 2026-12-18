// Format string parser for Rust std::fmt syntax + interpolator :i iter syntax.
const std = @import("std");
import { ErrorDetail, InterpolatorError, ParseError, recordDetail } from "./error.cp";

/// Horizontal alignment specifier (`<`, `^`, `>`).
pub enum Alignment {
    left,
    center,
    right,
    none,

    pub static fn fromByte(b: u8): Alignment? {
        if (b == '<') return .left;
        if (b == '^') return .center;
        if (b == '>') return .right;
        return null;
    }
}

/// Sign specifier (`+`, `-`).
pub enum Sign {
    plus,
    minus,
    none,
}

/// Optional width or precision value: literal integer, dynamic context parameter (`name$`), or omitted.
pub union(enum) Count {
    none: void,
    literal: usize,
    param: []const u8,
    /// Dynamic precision `*` (takes the next positional argument).
    star: void,

    pub fn isSet(): bool {
        return switch (_) {
            .none => false,
            else => true,
        };
    }
}

/// Sub-slice range for the `:i` iter formatter (e.g. `1..4`, `..-1`, `1..=3`, or single index `-1`).
pub struct IterRange {
    pub start: isize?,
    pub inclusive: bool,
    pub end: isize?,

    pub static fn single(idx: isize): IterRange {
        return IterRange {
            start: idx,
            inclusive: true,
            end: idx,
        };
    }

    pub static fn full(): IterRange {
        return IterRange {
            start: null,
            inclusive: false,
            end: null,
        };
    }

    /// Resolves possibly-negative bounds against a slice of length `len` into `[lo, hi)`.
    pub fn resolveBounds(len: usize): struct { lo: usize, hi: usize } {
        const len_i: isize = @intCast(len);
        let lo_i: isize = 0;
        if (s := _.start) {
            lo_i = if (s < 0) len_i + s else s;
        }
        let hi_i: isize = len_i;
        if (e := _.end) {
            hi_i = if (e < 0) len_i + e else e;
        }
        if (_.end != null and _.inclusive) {
            hi_i += 1;
        }
        if (lo_i < 0) lo_i = 0;
        if (lo_i > len_i) lo_i = len_i;
        if (hi_i < lo_i) hi_i = lo_i;
        if (hi_i > len_i) hi_i = len_i;
        return .{
            .lo = @as(usize, @intCast(lo_i)),
            .hi = @as(usize, @intCast(hi_i)),
        };
    }
}

/// Configuration for the `:i` iter format specifier.
pub struct IterSpec {
    pub range: IterRange?,
    pub fmt_str: ([]const u8)?,
    pub fmt_offset: usize,
    pub join_str: ([]const u8)?,
}

/// Requested formatting trait specifier inside `{...:...}`.
pub union(enum) TraitSpec {
    display: void,
    question: void,
    lower_hex_question: void,
    upper_hex_question: void,
    lower_hex: void,
    upper_hex: void,
    binary: void,
    octal: void,
    lower_exp: void,
    upper_exp: void,
    pointer: void,
    iter: IterSpec,

    pub fn isIter(): bool {
        return switch (_) {
            .iter => true,
            else => false,
        };
    }
}

/// Parsed format specification after the `:` in `{ident:spec}`.
pub struct FormatSpec {
    pub fill: u21?,
    pub alignment: Alignment,
    pub sign: Sign,
    pub alternate: bool,
    pub zero_pad: bool,
    pub width: Count,
    pub precision: Count,
    pub trait_spec: TraitSpec,
    pub start_idx: usize,

    pub static fn default(start_idx: usize): FormatSpec {
        return FormatSpec {
            fill: null,
            alignment: .none,
            sign: .none,
            alternate: false,
            zero_pad: false,
            width: Count { .none = {} },
            precision: Count { .none = {} },
            trait_spec: TraitSpec { .display = {} },
            start_idx: start_idx,
        };
    }
}

/// A parsed segment of a format string: either literal text or a `{...}` placeholder.
pub union(enum) FormatSegment {
    literal: []const u8,
    placeholder: Placeholder,
}

/// A parsed `{ident[:spec]}` placeholder with byte offsets.
pub struct Placeholder {
    pub ident: []const u8,
    pub spec: FormatSpec,
    pub start_idx: usize,
    pub end_idx: usize,
}

/// Parser cursor over a format string.
pub struct FormatParser {
    pub src: []const u8,
    pub pos: usize,
    pub allow_fill: bool,

    pub static fn init(src: []const u8): FormatParser {
        return FormatParser {
            src: src,
            pos: 0,
            allow_fill: true,
        };
    }

    pub fn remaining(): []const u8 {
        return _.src[_.pos..];
    }

    pub fn isEof(): bool {
        return _.pos >= _.src.len;
    }

    pub fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    pub fn peekAt(offset: usize): u8? {
        if (_.pos + offset >= _.src.len) return null;
        return _.src[_.pos + offset];
    }

    pub fn hasPrefix(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.remaining(), prefix);
    }

    pub fn step(*_, n: usize) {
        _.pos = @min(_.pos + n, _.src.len);
    }

    /// Parses a `{...}` placeholder starting immediately AFTER the opening `{` at `brace_start`.
    pub fn parsePlaceholder(*_, brace_start: usize, detail_out: (*ErrorDetail)?): Placeholder! {
        const ident_start = _.pos;
        while (!_.isEof()) {
            const b = _.src[_.pos];
            if (b == ':' or b == '}') break;
            if (b == '{') {
                const pe = ParseError.expectedToken("}", _.pos);
                recordDetail(detail_out, ErrorDetail { .parse = pe });
                return pe.toError();
            }
            _.pos += 1;
        }
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        const ident = _.src[ident_start.._.pos];
        let spec = FormatSpec.default(brace_start);

        if (_.src[_.pos] == ':') {
            _.pos += 1;
            spec = try _.parseFormatSpec(brace_start, detail_out);
        }

        if (_.isEof() or _.src[_.pos] != '}') {
            const pe = if (_.isEof())
                ParseError.formatSpecUnclosed(brace_start)
            else
                ParseError.expectedToken("}", _.pos);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        _.pos += 1; // consume '}'

        return Placeholder {
            ident: ident,
            spec: spec,
            start_idx: brace_start,
            end_idx: _.pos,
        };
    }

    fn parseFormatSpec(*_, brace_start: usize, detail_out: (*ErrorDetail)?): FormatSpec! {
        let spec = FormatSpec.default(brace_start);
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }

        // 1. Optional [[fill]align]
        const rem = _.remaining();
        if (rem.len >= 1) {
            const cp_len = std.unicode.utf8ByteSequenceLength(rem[0]) catch 1;
            if (rem.len > cp_len) {
                if (al := Alignment.fromByte(rem[cp_len])) {
                    const fill_cp = std.unicode.utf8Decode(rem[0..cp_len]) catch @as(u21, rem[0]);
                    if (!_.allow_fill) {
                        const pe = ParseError.unsupportedFill(_.pos);
                        recordDetail(detail_out, ErrorDetail { .parse = pe });
                        return pe.toError();
                    }
                    spec.fill = fill_cp;
                    spec.alignment = al;
                    _.step(cp_len + 1);
                } else if (al0 := Alignment.fromByte(rem[0])) {
                    spec.alignment = al0;
                    _.step(1);
                }
            } else if (al0 := Alignment.fromByte(rem[0])) {
                spec.alignment = al0;
                _.step(1);
            }
        }

        // 2. Optional sign ('+' | '-')
        if (b := _.peek()) {
            if (b == '+') {
                spec.sign = .plus;
                _.step(1);
            } else if (b == '-') {
                spec.sign = .minus;
                _.step(1);
            }
        }

        // 3. Optional alternate '#'
        if (b := _.peek()) {
            if (b == '#') {
                spec.alternate = true;
                _.step(1);
            }
        }

        // 4. Optional zero-pad '0' (not followed by '$')
        if (b := _.peek()) {
            if (b == '0' and (_.peekAt(1) == null or _.peekAt(1).? != '$')) {
                spec.zero_pad = true;
                _.step(1);
            }
        }

        // 5. Optional width: integer or param$
        if (!_.isEof()) {
            const wb = _.src[_.pos];
            if (std.ascii.isDigit(wb)) {
                spec.width = try _.parseCount(brace_start, true, detail_out);
            } else if (isIdentStart(wb) and _.hasParamDollarAhead()) {
                spec.width = try _.parseParamCount(brace_start, detail_out);
            }
        }

        // 6. Optional precision: '.' ( '*' | integer | param$ )
        if (b := _.peek()) {
            if (b == '.') {
                _.step(1);
                if (_.isEof()) {
                    const pe = ParseError.formatSpecUnclosed(brace_start);
                    recordDetail(detail_out, ErrorDetail { .parse = pe });
                    return pe.toError();
                }
                if (_.src[_.pos] == '*') {
                    spec.precision = Count { .star = {} };
                    _.step(1);
                } else if (std.ascii.isDigit(_.src[_.pos])) {
                    spec.precision = try _.parseCount(brace_start, false, detail_out);
                } else if (isIdentStart(_.src[_.pos]) and _.hasParamDollarAhead()) {
                    spec.precision = try _.parseParamCount(brace_start, detail_out);
                } else {
                    const pe = ParseError.invalidPrecision(_.pos);
                    recordDetail(detail_out, ErrorDetail { .parse = pe });
                    return pe.toError();
                }
            }
        }

        // 7. Trait specifier
        spec.trait_spec = try _.parseTraitSpec(brace_start, detail_out);

        // Validate iter restrictions (matching upstream interpolator)
        if (spec.trait_spec.isIter()) {
            if (spec.width.isSet() or spec.precision.isSet() or spec.sign != .none or spec.alternate or spec.zero_pad or spec.alignment != .none) {
                const pe = ParseError.invalidIter(brace_start);
                recordDetail(detail_out, ErrorDetail { .parse = pe });
                return pe.toError();
            }
        }

        return spec;
    }

    fn hasParamDollarAhead(): bool {
        let p = _.pos;
        while (p < _.src.len) {
            const b = _.src[p];
            if (b == '$') return p > _.pos;
            if (!isIdentCont(b)) return false;
            p += 1;
        }
        return false;
    }

    fn parseParamCount(*_, brace_start: usize, detail_out: (*ErrorDetail)?): Count! {
        const start = _.pos;
        while (!_.isEof() and _.src[_.pos] != '$') {
            _.pos += 1;
        }
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        const name = _.src[start.._.pos];
        _.pos += 1; // consume '$'
        return Count { .param = name };
    }

    fn parseCount(*_, brace_start: usize, is_width: bool, detail_out: (*ErrorDetail)?): Count! {
        const start = _.pos;
        while (!_.isEof() and std.ascii.isDigit(_.src[_.pos])) {
            _.pos += 1;
        }
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        const digits = _.src[start.._.pos];
        if (_.src[_.pos] == '$') {
            _.pos += 1;
            return Count { .param = digits };
        }
        const val = std.fmt.parseInt(usize, digits, 10) catch {
            const pe = if (is_width) ParseError.invalidWidth(start) else ParseError.invalidPrecision(start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        };
        return Count { .literal = val };
    }

    fn parseTraitSpec(*_, brace_start: usize, detail_out: (*ErrorDetail)?): TraitSpec! {
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        const b = _.src[_.pos];
        if (b == '}') return TraitSpec { .display = {} };

        if (b == '?') {
            _.step(1);
            return TraitSpec { .question = {} };
        }
        if (b == 'x' and _.peekAt(1) != null and _.peekAt(1).? == '?') {
            _.step(2);
            return TraitSpec { .lower_hex_question = {} };
        }
        if (b == 'X' and _.peekAt(1) != null and _.peekAt(1).? == '?') {
            _.step(2);
            return TraitSpec { .upper_hex_question = {} };
        }
        if (b == 'o') {
            _.step(1);
            return TraitSpec { .octal = {} };
        }
        if (b == 'x') {
            _.step(1);
            return TraitSpec { .lower_hex = {} };
        }
        if (b == 'X') {
            _.step(1);
            return TraitSpec { .upper_hex = {} };
        }
        if (b == 'b') {
            _.step(1);
            return TraitSpec { .binary = {} };
        }
        if (b == 'e') {
            _.step(1);
            return TraitSpec { .lower_exp = {} };
        }
        if (b == 'E') {
            _.step(1);
            return TraitSpec { .upper_exp = {} };
        }
        if (b == 'p') {
            _.step(1);
            return TraitSpec { .pointer = {} };
        }
        if (b == 'i') {
            _.step(1);
            const iter_spec = try _.parseIterSpec(brace_start, detail_out);
            return TraitSpec { .iter = iter_spec };
        }

        const pe = ParseError.expectedToken("}", _.pos);
        recordDetail(detail_out, ErrorDetail { .parse = pe });
        return pe.toError();
    }

    fn parseIterSpec(*_, brace_start: usize, detail_out: (*ErrorDetail)?): IterSpec! {
        let range: IterRange? = null;
        if (!_.isEof()) {
            const c = _.src[_.pos];
            if (c == '-' or std.ascii.isDigit(c) or _.hasPrefix("..")) {
                let lhs: isize? = null;
                if (!_.hasPrefix("..")) {
                    lhs = try _.parseSignedInt(brace_start, detail_out);
                }
                if (_.hasPrefix("..")) {
                    _.step(2);
                    let inclusive = false;
                    if (_.peek() != null and _.peek().? == '=') {
                        inclusive = true;
                        _.step(1);
                    }
                    let rhs: isize? = null;
                    if (!_.isEof() and (_.src[_.pos] == '-' or std.ascii.isDigit(_.src[_.pos]))) {
                        rhs = try _.parseSignedInt(brace_start, detail_out);
                    }
                    range = IterRange {
                        start: lhs,
                        inclusive: inclusive,
                        end: rhs,
                    };
                } else {
                    range = IterRange {
                        start: lhs,
                        inclusive: true,
                        end: lhs,
                    };
                }
            }
        }

        let fmt_str: ([]const u8)? = null;
        let fmt_offset: usize = _.pos;
        if (!_.isEof() and (_.src[_.pos] == '(' or _.src[_.pos] == '#')) {
            const paren = try _.collectParenthesized(brace_start, detail_out);
            fmt_str = paren.inner;
            fmt_offset = paren.inner_offset;
        }

        let join_str: ([]const u8)? = null;
        if (!_.isEof() and (_.src[_.pos] == '(' or _.src[_.pos] == '#')) {
            const paren = try _.collectParenthesized(brace_start, detail_out);
            join_str = paren.inner;
        }

        return IterSpec {
            range: range,
            fmt_str: fmt_str,
            fmt_offset: fmt_offset,
            join_str: join_str,
        };
    }

    fn parseSignedInt(*_, brace_start: usize, detail_out: (*ErrorDetail)?): isize! {
        const start = _.pos;
        if (!_.isEof() and _.src[_.pos] == '-') {
            _.pos += 1;
        }
        while (!_.isEof() and std.ascii.isDigit(_.src[_.pos])) {
            _.pos += 1;
        }
        if (_.isEof()) {
            const pe = ParseError.formatSpecUnclosed(brace_start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        const slice = _.src[start.._.pos];
        const val = std.fmt.parseInt(isize, slice, 10) catch {
            const pe = ParseError.invalidRangeBound(start);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        };
        return val;
    }

    /// Collects `(...)` or `#(...)#` / `##(...)##` raw parenthesized string.
    fn collectParenthesized(*_, brace_start: usize, detail_out: (*ErrorDetail)?): (struct { inner: []const u8, inner_offset: usize })! {
        let hashes: usize = 0;
        while (!_.isEof() and _.src[_.pos] == '#') {
            hashes += 1;
            _.pos += 1;
        }
        if (_.isEof() or _.src[_.pos] != '(') {
            const pe = ParseError.expectedToken("(", _.pos);
            recordDetail(detail_out, ErrorDetail { .parse = pe });
            return pe.toError();
        }
        _.pos += 1; // consume '('
        const inner_start = _.pos;

        while (!_.isEof()) {
            if (_.src[_.pos] == ')') {
                // Check for `hashes` trailing '#'
                let matched = true;
                if (_.pos + 1 + hashes > _.src.len) {
                    matched = false;
                } else {
                    for (h of 0..hashes) {
                        if (_.src[_.pos + 1 + h] != '#') {
                            matched = false;
                            break;
                        }
                    }
                }
                if (matched) {
                    const inner = _.src[inner_start.._.pos];
                    _.pos += 1 + hashes;
                    return .{ .inner = inner, .inner_offset = inner_start };
                }
            }
            _.pos += 1;
        }

        const pe = ParseError.formatSpecUnclosed(brace_start);
        recordDetail(detail_out, ErrorDetail { .parse = pe });
        return pe.toError();
    }
}

fn isIdentStart(b: u8): bool {
    return std.ascii.isAlphabetic(b) or b == '_';
}

fn isIdentCont(b: u8): bool {
    return std.ascii.isAlphanumeric(b) or b == '_';
}

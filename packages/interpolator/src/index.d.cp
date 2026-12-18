// Type definitions for CP

export error InterpolatorError { MissingTraitImpl, FmtError, FormatSpecUnclosed, ExpectedToken, InvalidWidth, InvalidPrecision, UnsupportedFill, InvalidIterSpec, InvalidRangeBound, MissingValue, UnsupportedOption, UnmatchedClosingBrace, InvalidParamType, OutOfMemory }

export enum Trait {
    binary,
    debug,
    display,
    lower_exp,
    lower_hex,
    octal,
    pointer,
    upper_exp,
    upper_hex,
    iter
}

export enum ParseErrorKind {
    format_spec_unclosed,
    expected,
    invalid_width,
    invalid_precision,
    fill,
    iter,
    range_bound,
    unmatched_closing_brace
}

export class ParseError {
    kind: ParseErrorKind,
    index: usize,
    expected: &[]u8,
    fn formatSpecUnclosed(idx: usize): ParseError;
    fn expectedToken(tok: &[]u8, idx: usize): ParseError;
    fn invalidWidth(idx: usize): ParseError;
    fn invalidPrecision(idx: usize): ParseError;
    fn unsupportedFill(idx: usize): ParseError;
    fn invalidIter(idx: usize): ParseError;
    fn invalidRangeBound(idx: usize): ParseError;
    fn unmatchedClosingBrace(idx: usize): ParseError;
    fn addIdx(offset: usize): ParseError;
    fn toError(): InterpolatorError;
    fn formatMessage(allocator: std.mem.Allocator): ![]u8;
}

export union(enum) ErrorDetail {
    missing_trait_impl: struct {
        trait: Trait,
        index: usize,
    },
    fmt_error: struct {
        index: usize,
    },
    parse: ParseError,
    missing_value: struct {
        ident: []const u8,
        index: usize,
    },
    unsupported_option: struct {
        option: []const u8,
        feature: []const u8,
        index: usize,
    },
    fn addIdx(offset: usize): ErrorDetail;
    fn toError(): InterpolatorError;
    fn formatMessage(allocator: std.mem.Allocator): ![]u8;
}

export fn recordDetail(slot: (&mut ErrorDetail)?, detail: ErrorDetail);
export union(enum) Formattable {
    str: &[]u8,
    display_only: &[]u8,
    debug_only: &[]u8,
    int: i128,
    uint: u128,
    float: f64,
    boolean: bool,
    char_val: u21,
    pointer: usize,
    list: &[]Formattable,
    fn fromStr(s: &[]u8): Formattable;
    fn display(s: &[]u8): Formattable;
    fn debug(s: &[]u8): Formattable;
    fn debugDisplay(s: &[]u8): Formattable;
    fn integer(v: i128): Formattable;
    fn fromI64(v: i64): Formattable;
    fn fromI32(v: i32): Formattable;
    fn unsignedInt(v: u128): Formattable;
    fn fromU64(v: u64): Formattable;
    fn fromUsize(v: usize): Formattable;
    fn fromFloat(v: f64): Formattable;
    fn fromBool(v: bool): Formattable;
    fn fromChar(c: u21): Formattable;
    fn fromPointer(addr: usize): Formattable;
    fn iter(items: &[]Formattable): Formattable;
    fn supportsTrait(t: Trait): bool;
    fn asUsize(): usize?;
    fn asList(): (&[]Formattable)?;
    fn kindName(): &[]u8;
}

export class Entry {
    key: &[]u8,
    value: Formattable,
    fn new(key: &[]u8, value: Formattable): Entry;
}

export class Context {
    map: std.StringHashMap(Formattable),
    positional: std.ArrayList(Formattable),
    iter_current: Formattable?,
    fn init(allocator: std.mem.Allocator): Context;
    fn fromEntries(allocator: std.mem.Allocator, entries: &[]Entry): !Context;
    fn fromPositional(allocator: std.mem.Allocator, items: &[]Formattable): !Context;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn put(_: auto, key: &[]u8, value: Formattable): !void;
    fn push(_: auto, allocator: std.mem.Allocator, value: Formattable): !void;
    fn remove(_: auto, key: &[]u8): bool;
    fn contains(key: &[]u8): bool;
    fn namedCount(): usize;
    fn positionalCount(): usize;
    fn get(key: &[]u8): Formattable?;
    fn getPositional(index: usize): Formattable?;
}

export enum Alignment {
    left,
    center,
    right,
    none
}

export enum Sign {
    plus,
    minus,
    none
}

export union(enum) Count {
    none: void,
    literal: usize,
    param: &[]u8,
    star: void,
    fn isSet(): bool;
}

export class IterRange {
    start: isize?,
    inclusive: bool,
    end: isize?,
    fn single(idx: isize): IterRange;
    fn full(): IterRange;
    fn resolveBounds(len: usize): struct { lo: usize, hi: usize };
}

export class IterSpec {
    range: IterRange?,
    fmt_str: (&[]u8)?,
    fmt_offset: usize,
    join_str: (&[]u8)?,
}

export union(enum) TraitSpec {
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
    fn isIter(): bool;
}

export class FormatSpec {
    fill: u21?,
    alignment: Alignment,
    sign: Sign,
    alternate: bool,
    zero_pad: bool,
    width: Count,
    precision: Count,
    trait_spec: TraitSpec,
    start_idx: usize,
    fn default(start_idx: usize): FormatSpec;
}

export union(enum) FormatSegment {
    literal: &[]u8,
    placeholder: Placeholder,
}

export class Placeholder {
    ident: &[]u8,
    spec: FormatSpec,
    start_idx: usize,
    end_idx: usize,
}

export class FormatParser {
    src: &[]u8,
    pos: usize,
    allow_fill: bool,
    fn init(src: &[]u8): FormatParser;
    fn remaining(): &[]u8;
    fn isEof(): bool;
    fn peek(): u8?;
    fn peekAt(offset: usize): u8?;
    fn startsWith(prefix: &[]u8): bool;
    fn step(_: auto, n: usize);
    fn parsePlaceholder(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !Placeholder;
    fn parseFormatSpec(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !FormatSpec;
    fn hasParamDollarAhead(): bool;
    fn parseParamCount(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !Count;
    fn parseCount(_: auto, brace_start: usize, is_width: bool, detail_out: (&mut ErrorDetail)?): !Count;
    fn parseTraitSpec(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !TraitSpec;
    fn parseIterSpec(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !IterSpec;
    fn parseSignedInt(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !isize;
    fn collectParenthesized(_: auto, brace_start: usize, detail_out: (&mut ErrorDetail)?): !struct { inner: []const u8, inner_offset: usize };
}

export class ResolvedSpec {
    fill: u21,
    alignment: Alignment,
    sign: Sign,
    alternate: bool,
    zero_pad: bool,
    width: usize?,
    precision: usize?,
    start_idx: usize,
}

export fn utf8CharCount(s: &[]u8): usize;
export fn truncateUtf8Chars(s: &[]u8, max_chars: usize): &[]u8;
export fn appendCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), cp: u21): !void;
export fn appendFill(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), cp: u21, count: usize): !void;
export fn writeAligned(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), content: &[]u8, spec: ResolvedSpec, default_align: Alignment): !void;
export fn writeNumericAligned(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), prefix: &[]u8, digits: &[]u8, spec: ResolvedSpec): !void;
export fn formatDisplay(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatSignedDecimal(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), v: i128, spec: ResolvedSpec): !void;
export fn formatUnsignedDecimal(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), v: u128, spec: ResolvedSpec): !void;
export fn formatFloatDecimal(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), v: f64, spec: ResolvedSpec): !void;
export fn formatFixedFloat(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), abs_v: f64, prec: usize): !void;
export fn formatU128Radix(buf: &mut [132]u8, value: u128, radix: u128, upper: bool): &[]u8;
export fn formatDebug(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, hex_mode: enum { none, lower, upper }, detail_out: (&mut ErrorDetail)?): !void;
export fn formatBinary(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatOctal(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatLowerHex(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatUpperHex(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatPointer(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatLowerExp(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn formatUpperExp(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), value: Formattable, spec: ResolvedSpec, detail_out: (&mut ErrorDetail)?): !void;
export fn format(allocator: std.mem.Allocator, fmt_str: &[]u8, context: &mut Context): ![]u8;
export fn formatWithDetails(allocator: std.mem.Allocator, fmt_str: &[]u8, context: &mut Context, detail_out: (&mut ErrorDetail)?): ![]u8;
export fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), fmt_str: &[]u8, context: &mut Context): !void;
export fn formatEntries(allocator: std.mem.Allocator, fmt_str: &[]u8, entries: &[]Entry): ![]u8;
export fn formatPositional(allocator: std.mem.Allocator, fmt_str: &[]u8, items: &[]Formattable): ![]u8;
export fn writeToWithDetails(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), fmt_str: &[]u8, context: &mut Context, detail_out: (&mut ErrorDetail)?): !void;
export class Template {
    segments: std.ArrayList(FormatSegment),
    source: &[]u8,
    fn compile(allocator: std.mem.Allocator, fmt_str: &[]u8, detail_out: (&mut ErrorDetail)?): !Template;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn placeholderCount(): usize;
    fn referencedKeys(allocator: std.mem.Allocator): ![]&[]u8;
    fn render(allocator: std.mem.Allocator, context: &mut Context, detail_out: (&mut ErrorDetail)?): ![]u8;
}

export class FormatOptions {
    allow_fill: bool,
    allow_debug: bool,
    allow_number: bool,
    allow_pointer: bool,
    allow_iter: bool,
    max_output_bytes: usize?,
    max_iter_depth: usize,
    fn allFeatures(): FormatOptions;
    fn displayOnly(): FormatOptions;
    fn strictStdFmt(): FormatOptions;
    fn checkPlaceholder(ph: Placeholder, detail_out: (&mut ErrorDetail)?): void ! InterpolatorError;
}

export fn validateFormatString(fmt_str: &[]u8, options: FormatOptions, detail_out: (&mut ErrorDetail)?): void ! InterpolatorError;
export fn formatWithOptions(allocator: std.mem.Allocator, fmt_str: &[]u8, context: &mut Context, options: FormatOptions, detail_out: (&mut ErrorDetail)?): ![]u8;
export fn writeLineTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), fmt_str: &[]u8, context: &mut Context): !void;
export fn formatToBuf(allocator: std.mem.Allocator, buf: []u8, fmt_str: &[]u8, context: &mut Context): ![]u8;
export class ContextBuilder {
    ctx: Context,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ContextBuilder;
    fn deinit(_: auto);
    fn putStr(_: auto, key: &[]u8, val: &[]u8): !void;
    fn putDisplay(_: auto, key: &[]u8, val: &[]u8): !void;
    fn putDebug(_: auto, key: &[]u8, val: &[]u8): !void;
    fn putInt(_: auto, key: &[]u8, val: i128): !void;
    fn putUint(_: auto, key: &[]u8, val: u128): !void;
    fn putFloat(_: auto, key: &[]u8, val: f64): !void;
    fn putBool(_: auto, key: &[]u8, val: bool): !void;
    fn putChar(_: auto, key: &[]u8, cp: u21): !void;
    fn putPointer(_: auto, key: &[]u8, addr: usize): !void;
    fn putList(_: auto, key: &[]u8, items: &[]Formattable): !void;
    fn pushStr(_: auto, val: &[]u8): !void;
    fn pushInt(_: auto, val: i128): !void;
    fn pushUint(_: auto, val: u128): !void;
    fn pushFloat(_: auto, val: f64): !void;
    fn pushBool(_: auto, val: bool): !void;
    fn pushValue(_: auto, val: Formattable): !void;
    fn format(_: auto, fmt_str: &[]u8): ![]u8;
}

export class ListBuilder {
    items: std.ArrayList(Formattable),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ListBuilder;
    fn deinit(_: auto);
    fn pushStr(_: auto, s: &[]u8): !void;
    fn pushInt(_: auto, v: i128): !void;
    fn pushUint(_: auto, v: u128): !void;
    fn pushFloat(_: auto, v: f64): !void;
    fn pushBool(_: auto, v: bool): !void;
    fn push(_: auto, v: Formattable): !void;
    fn asFormattable(): Formattable;
    fn len(): usize;
}

export fn escapeBraces(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn unescapeBraces(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn extractIdentifiers(allocator: std.mem.Allocator, fmt_str: &[]u8): ![]&[]u8;
export fn formatStringPairs(allocator: std.mem.Allocator, fmt_str: &[]u8, keys: &[]&[]u8, values: &[]&[]u8): ![]u8;
export class FormatFlags {
    alternate: bool,
    zero_pad: bool,
    sign_plus: bool,
    sign_minus: bool,
    align_left: bool,
    align_center: bool,
    align_right: bool,
    has_width: bool,
    has_precision: bool,
    fn fromSpec(spec: FormatSpec): FormatFlags;
    fn isDefault(): bool;
    fn toBitmask(): u16;
}

export fn traitForSpec(ts: TraitSpec): Trait;
export fn describePlaceholder(allocator: std.mem.Allocator, ph: Placeholder): ![]u8;
export class PlaceholderRequirement {
    ident: &[]u8,
    positional_index: usize?,
    required_trait: Trait,
    start_idx: usize,
}

export fn inspectTemplate(allocator: std.mem.Allocator, tmpl: Template): ![]PlaceholderRequirement;
export fn checkContextForTemplate(allocator: std.mem.Allocator, tmpl: Template, context: &mut Context, detail_out: (&mut ErrorDetail)?): !void;
export fn formatValueDisplay(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueLowerHexDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueUpperHexDebug(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueBinary(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueOctal(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueLowerHex(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueUpperHex(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueLowerExp(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValueUpperExp(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;
export fn formatValuePointer(allocator: std.mem.Allocator, value: Formattable, spec: ResolvedSpec): ![]u8;

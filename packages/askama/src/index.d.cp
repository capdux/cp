// Type definitions for CP

export enum AskamaErrorKind {
    Fmt,
    Custom,
    KeyMissing,
    ValueTypeMismatch,
    ParseError,
    UnknownFilter,
    InvalidFilterArgs,
    DivisionByZero,
    IndexOutOfBounds,
    UnclosedTag,
    UnexpectedTag
}

export class AskamaError {
    kind: AskamaErrorKind,
    message: &[]u8,
    key: &[]u8,
    position: usize,
    fn fmt(): AskamaError;
    fn custom(msg: &[]u8): AskamaError;
    fn keyMissing(key: &[]u8): AskamaError;
    fn valueTypeMismatch(key: &[]u8): AskamaError;
    fn parseError(msg: &[]u8, pos: usize): AskamaError;
    fn unknownFilter(name: &[]u8): AskamaError;
    fn invalidFilterArgs(name: &[]u8): AskamaError;
    fn unclosedTag(pos: usize): AskamaError;
    fn unexpectedTag(tag: &[]u8, pos: usize): AskamaError;
    fn isFmt(): bool;
    fn isKeyMissing(): bool;
    fn isParseError(): bool;
    fn formatInto(out: &mut []u8);
}

export class AskamaResult {
    ok: bool,
    value: T,
    err: AskamaError,
    fn success(v: T): AskamaResult<T>;
    fn fail(e: AskamaError): AskamaResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn strStartsWith(s: &[]u8, prefix: &[]u8): bool;
export fn strEndsWith(s: &[]u8, suffix: &[]u8): bool;
export fn appendStr(out: &mut []u8, s: &[]u8);
export fn appendU64(out: &mut []u8, val: u64);
export fn appendI64(out: &mut []u8, val: i64);
export fn appendF64(out: &mut []u8, val: f64);
export fn appendPositiveF64(out: &mut []u8, val: f64, max_frac: usize);
export fn isAsciiWhitespace(c: u8): bool;
export fn trimAsciiSlice(s: &[]u8): &[]u8;
export fn parseI64Slice(s: &[]u8): i64?;
export class AsciiChar {
    byte: u8,
    fn fromByte(b: u8): AsciiChar?;
    fn fromByteUnchecked(b: u8): AsciiChar;
    fn asByte(): u8;
    fn isEmpty(): bool;
    fn isAsciiAlpha(): bool;
    fn isAsciiDigit(): bool;
    fn isAsciiHexDigit(): bool;
    fn isAsciiAlphanumeric(): bool;
    fn isAsciiWhitespace(): bool;
    fn toLower(): AsciiChar;
    fn toUpper(): AsciiChar;
}

export class AsciiStr {
    data: &[]u8,
    fn new(s: &[]u8): AsciiStr?;
    fn newSized(s: &[]u8, max_len: usize): AsciiStr?;
    fn empty(): AsciiStr;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): AsciiChar?;
    fn eqStr(other: &[]u8): bool;
    fn writeTo(out: &mut []u8);
}

export class ShortAscii {
    buf: [8]u8,
    len: usize,
    fn empty(): ShortAscii;
    fn fromStr(s: &[]u8): ShortAscii;
    fn isEmpty(): bool;
    fn writeTo(out: &mut []u8);
}

export fn getHtmlEscaped(byte: u8): ShortAscii?;
export fn getHtmlNamedEscaped(byte: u8): (&[]u8)?;
export fn writeEscapedHtmlStr(out: &mut []u8, input: &[]u8);
export fn writeEscapedHtmlNamedStr(out: &mut []u8, input: &[]u8);
export fn writeEscapedHtmlChar(out: &mut []u8, cp: u32);
export fn escapeHtml(input: &[]u8): []u8;
export fn escapeHtmlNamed(input: &[]u8): []u8;
export fn needsHtmlEscaping(input: &[]u8): bool;
export enum ValueKind {
    Null,
    Bool,
    Int,
    Uint,
    Float,
    Str,
    SafeStr,
    List,
    Map
}

export class ValueNode {
    kind: ValueKind,
    bool_val: bool,
    int_val: i64,
    uint_val: u64,
    float_val: f64,
    str_start: usize,
    str_len: usize,
    start: usize,
    len: usize,
    fn isNull(): bool;
    fn isBool(): bool;
    fn isInt(): bool;
    fn isUint(): bool;
    fn isFloat(): bool;
    fn isStr(): bool;
    fn isSafeStr(): bool;
    fn isList(): bool;
    fn isMap(): bool;
    fn isTruthy(): bool;
}

export class MapEntry {
    key_start: usize,
    key_len: usize,
    val_id: usize,
}

export class ValuesStore {
    nodes: []ValueNode,
    strings: []u8,
    list_items: []usize,
    map_entries: []MapEntry,
    root_entries: []MapEntry,
    fn new(): ValuesStore;
    fn allocStr(_: auto, s: &[]u8): [usize, usize];
    fn sliceStr(start: usize, len: usize): &[]u8;
    fn get(id: usize): ValueNode;
    fn getStr(id: usize): &[]u8;
    fn addNull(_: auto): usize;
    fn addBool(_: auto, v: bool): usize;
    fn addInt(_: auto, v: i64): usize;
    fn addUint(_: auto, v: u64): usize;
    fn addFloat(_: auto, v: f64): usize;
    fn addStr(_: auto, s: &[]u8): usize;
    fn addSafeStr(_: auto, s: &[]u8): usize;
    fn addList(_: auto, items: &[]usize): usize;
    fn addMap(_: auto, keys: &[]&[]u8, vals: &[]usize): usize;
    fn setRoot(_: auto, key: &[]u8, val_id: usize);
    fn setStr(_: auto, key: &[]u8, val: &[]u8);
    fn setSafeStr(_: auto, key: &[]u8, val: &[]u8);
    fn setInt(_: auto, key: &[]u8, val: i64);
    fn setUint(_: auto, key: &[]u8, val: u64);
    fn setBool(_: auto, key: &[]u8, val: bool);
    fn setFloat(_: auto, key: &[]u8, val: f64);
    fn getRoot(key: &[]u8): usize?;
    fn getValue(key: &[]u8): AskamaResult<usize>;
    fn mapGet(map_id: usize, key: &[]u8): usize?;
    fn mapEntryKey(map_id: usize, idx: usize): &[]u8;
    fn mapEntryVal(map_id: usize, idx: usize): usize?;
    fn listLen(list_id: usize): usize;
    fn listGet(list_id: usize, idx: usize): usize?;
    fn resolvePath(path: &[]u8): usize?;
    fn displayInto(id: usize, out: &mut []u8);
    fn displayToString(id: usize): []u8;
    fn asI64(id: usize): i64?;
    fn asU64(id: usize): u64?;
    fn equalValues(a_id: usize, b_id: usize): bool;
}

export class LoopItem {
    index: usize,
    index0: usize,
    first: bool,
    last: bool,
    revindex: usize,
    revindex0: usize,
    length: usize,
    fn at(idx0: usize, total: usize): LoopItem;
    fn isFirst(): bool;
    fn isLast(): bool;
    fn isEven(): bool;
    fn isOdd(): bool;
}

export class TemplateLoop {
    total: usize,
    cursor: usize,
    fn new(total: usize): TemplateLoop;
    fn hasNext(): bool;
    fn next(_: auto): LoopItem?;
    fn remaining(): usize;
}

export class Empty {
    fn new(): Empty;
    fn writeTo(out: &mut []u8);
}

export class Concat {
    left: &[]u8,
    right: &[]u8,
    fn new(left: &[]u8, right: &[]u8): Concat;
    fn writeTo(out: &mut []u8);
    fn toString(): []u8;
    fn totalLen(): usize;
}

export fn asBoolI64(v: i64): bool;
export fn asBoolStr(s: &[]u8): bool;
export fn asBoolBool(b: bool): bool;
export enum EscaperKind {
    Html,
    HtmlNamed,
    Text
}

export enum SafetyKind {
    Safe,
    NeedsEscaping
}

export class MaybeSafe {
    kind: SafetyKind,
    text: &[]u8,
    fn safe(s: &[]u8): MaybeSafe;
    fn needsEscaping(s: &[]u8): MaybeSafe;
    fn isSafe(): bool;
    fn asStr(): &[]u8;
    fn writeEscaped(out: &mut []u8, escaper: EscaperKind);
}

export class Safe {
    text: &[]u8,
    fn new(s: &[]u8): Safe;
    fn asStr(): &[]u8;
    fn writeTo(out: &mut []u8);
    fn intoMaybeSafe(): MaybeSafe;
}

export class Unsafe {
    text: &[]u8,
    fn new(s: &[]u8): Unsafe;
    fn asStr(): &[]u8;
    fn intoMaybeSafe(): MaybeSafe;
}

export class HtmlSafeOutput {
    text: &[]u8,
    fn new(s: &[]u8): HtmlSafeOutput;
    fn asStr(): &[]u8;
    fn writeTo(out: &mut []u8);
}

export fn escapeInto(out: &mut []u8, text: &[]u8, escaper: EscaperKind);
export fn escape(text: &[]u8, escaper: EscaperKind): []u8;
export fn escapeShort(text: &[]u8, escaper: EscaperKind): []u8;
export fn safe(text: &[]u8): Safe;
export fn autoEscapeInto(out: &mut []u8, value: MaybeSafe, escaper: EscaperKind);
export fn truncateInto(out: &mut []u8, s: &[]u8, max_chars: usize, ellipsis: &[]u8);
export fn truncate(s: &[]u8, max_chars: usize): []u8;
export fn truncateWith(s: &[]u8, max_chars: usize, ellipsis: &[]u8): []u8;
export fn joinInto(out: &mut []u8, items: &[]&[]u8, sep: &[]u8);
export fn join(items: &[]&[]u8, sep: &[]u8): []u8;
export fn utf8CharCount(s: &[]u8): usize;
export fn centerInto(out: &mut []u8, s: &[]u8, width: usize);
export fn center(s: &[]u8, width: usize): []u8;
export fn pluralize(count: i64, singular: &[]u8, plural: &[]u8): &[]u8;
export fn pluralizeDefault(count: i64): &[]u8;
export fn wordcount(s: &[]u8): usize;
export fn linebreaksbrInto(out: &mut []u8, s: &[]u8);
export fn linebreaksbr(s: &[]u8): []u8;
export fn linebreaksInto(out: &mut []u8, s: &[]u8);
export fn linebreaks(s: &[]u8): []u8;
export fn paragraphbreaksInto(out: &mut []u8, s: &[]u8);
export fn paragraphbreaks(s: &[]u8): []u8;
export fn assignedOrStr(val: &[]u8, fallback: &[]u8): &[]u8;
export fn assignedOrOptStr(val: (&[]u8)?, fallback: &[]u8): &[]u8;
export fn assignedOrI64(val: i64, fallback: i64): i64;
export fn uniqueStrs(items: &[]&[]u8): []&[]u8;
export fn rejectStrs(items: &[]&[]u8, exclude: &[]u8): []&[]u8;
export fn lowerInto(out: &mut []u8, s: &[]u8);
export fn lower(s: &[]u8): []u8;
export fn upperInto(out: &mut []u8, s: &[]u8);
export fn upper(s: &[]u8): []u8;
export fn capitalizeInto(out: &mut []u8, s: &[]u8);
export fn capitalize(s: &[]u8): []u8;
export fn titleInto(out: &mut []u8, s: &[]u8);
export fn title(s: &[]u8): []u8;
export fn trim(s: &[]u8): &[]u8;
export fn trimStart(s: &[]u8): &[]u8;
export fn trimEnd(s: &[]u8): &[]u8;
export fn replaceInto(out: &mut []u8, s: &[]u8, needle: &[]u8, replacement: &[]u8);
export fn replace(s: &[]u8, needle: &[]u8, replacement: &[]u8): []u8;
export fn reverseStrInto(out: &mut []u8, s: &[]u8);
export fn reverseStr(s: &[]u8): []u8;
export fn absI64(v: i64): i64;
export fn absF64(v: f64): f64;
export fn repeatStr(s: &[]u8, count: usize): []u8;
export fn stripTags(s: &[]u8): []u8;
export fn indentInto(out: &mut []u8, s: &[]u8, prefix: &[]u8, first: bool, blank: bool);
export fn indentSpacesInto(out: &mut []u8, s: &[]u8, width: usize, first: bool, blank: bool);
export fn indent(s: &[]u8, width: usize, first: bool, blank: bool): []u8;
export fn indentWithPrefix(s: &[]u8, prefix: &[]u8, first: bool, blank: bool): []u8;
export fn filesizeformatInto(out: &mut []u8, bytes: u64, precision: u8);
export fn filesizeformat(bytes: u64, precision: u8): []u8;
export fn urlencodeInto(out: &mut []u8, s: &[]u8, strict: bool);
export fn urlencode(s: &[]u8): []u8;
export fn urlencodeStrict(s: &[]u8): []u8;
export fn writeJsonEscapedStr(out: &mut []u8, s: &[]u8, html_safe: bool);
export fn writeValueJsonInto(store: ValuesStore, id: usize, out: &mut []u8, pretty: bool, indent_str: &[]u8, depth: usize);
export fn jsonFilter(store: ValuesStore, id: usize): []u8;
export fn jsonPrettyFilter(store: ValuesStore, id: usize, indent_str: &[]u8): []u8;
export enum TplTokenKind {
    Text,
    VarTag,
    BlockTag,
    Comment
}

export class TplToken {
    kind: TplTokenKind,
    content: &[]u8,
    trim_left: bool,
    trim_right: bool,
    pos: usize,
}

export fn tokenizeTemplate(src: &[]u8): AskamaResult<TplTokenList>;
export enum NodeKind {
    Text,
    Var,
    If,
    For,
    Let,
    Include
}

export class FilterArg {
    is_str: bool,
    is_int: bool,
    is_bool: bool,
    str_val: &[]u8,
    int_val: i64,
    bool_val: bool,
}

export class FilterCall {
    name: &[]u8,
    args_start: usize,
    args_len: usize,
}

export class CondBranch {
    cond_expr: &[]u8,
    body_start: usize,
    body_len: usize,
    is_else: bool,
}

export class AstNode {
    kind: NodeKind,
    text: &[]u8,
    expr: &[]u8,
    filters_start: usize,
    filters_len: usize,
    var_name: &[]u8,
    body_start: usize,
    body_len: usize,
    branches_start: usize,
    branches_len: usize,
}

export class TemplateAst {
    nodes: []AstNode,
    children: []usize,
    branches: []CondBranch,
    filters: []FilterCall,
    filter_args: []FilterArg,
    root_start: usize,
    root_len: usize,
    fn new(): TemplateAst;
    fn addNode(_: auto, n: AstNode): usize;
    fn addChildren(_: auto, ids: &[]usize): [usize, usize];
    fn addBranches(_: auto, bs: &[]CondBranch): [usize, usize];
    fn parseFilterPipeline(_: auto, raw_expr: &[]u8): [&[]u8, usize, usize];
    fn parseSingleFilter(_: auto, seg: &[]u8): FilterCall;
}

export fn parseTemplate(src: &[]u8): AskamaResult<TemplateAst>;
export class TemplateConfig {
    escaper: EscaperKind,
    strict_keys: bool,
    fn html(): TemplateConfig;
    fn text(): TemplateConfig;
    fn withStrictKeys(strict: bool): TemplateConfig;
}

export class PartialEntry {
    name: &[]u8,
    source: &[]u8,
}

export class TemplateRegistry {
    partials: []PartialEntry,
    config: TemplateConfig,
    fn new(): TemplateRegistry;
    fn withConfig(_: auto, cfg: TemplateConfig);
    fn register(_: auto, name: &[]u8, source: &[]u8);
    fn getPartial(name: &[]u8): (&[]u8)?;
    fn render(name: &[]u8, values: &mut ValuesStore): AskamaResult<ByteBuf>;
}

export class Template {
    source: &[]u8,
    ast: TemplateAst,
    config: TemplateConfig,
    fn compile(src: &[]u8): AskamaResult<Template>;
    fn compileWithConfig(src: &[]u8, cfg: TemplateConfig): AskamaResult<Template>;
    fn render(values: &mut ValuesStore): AskamaResult<ByteBuf>;
    fn renderWithRegistry(values: &mut ValuesStore, reg: TemplateRegistry): AskamaResult<ByteBuf>;
}

export fn renderTemplate(src: &[]u8, values: &mut ValuesStore): AskamaResult<ByteBuf>;
export fn renderTemplateWithConfig(src: &[]u8, values: &mut ValuesStore, cfg: TemplateConfig): AskamaResult<ByteBuf>;
export fn escapeXmlInto(out: &mut []u8, s: &[]u8);
export fn escapeXml(s: &[]u8): []u8;
export fn escapeCsvInto(out: &mut []u8, s: &[]u8);
export fn escapeCsv(s: &[]u8): []u8;
export fn escapeJsInto(out: &mut []u8, s: &[]u8);
export fn escapeJs(s: &[]u8): []u8;
export fn formatHex(val: u64, uppercase: bool, prefix: bool): []u8;
export fn formatBin(val: u64, prefix: bool): []u8;
export fn formatOct(val: u64, prefix: bool): []u8;
export fn formatWithCommas(val: i64, sep: u8): []u8;
export fn slugify(s: &[]u8): []u8;
export fn wordwrap(s: &[]u8, width: usize): []u8;
export fn padLeft(s: &[]u8, width: usize, pad_char: u8): []u8;
export fn padRight(s: &[]u8, width: usize, pad_char: u8): []u8;
export fn sortStrs(items: &[]&[]u8): []&[]u8;
export class CachedTemplateEntry {
    name: &[]u8,
    tpl: Template,
}

export class TemplateCache {
    entries: []CachedTemplateEntry,
    fn new(): TemplateCache;
    fn compileAndInsert(_: auto, name: &[]u8, src: &[]u8, cfg: TemplateConfig): AskamaResult<bool>;
    fn len(): usize;
    fn contains(name: &[]u8): bool;
    fn render(name: &[]u8, values: &mut ValuesStore): AskamaResult<ByteBuf>;
}

export class HtmlBuilder {
    buf: []u8,
    fn new(): HtmlBuilder;
    fn pushRaw(_: auto, raw: &[]u8);
    fn pushText(_: auto, text: &[]u8);
    fn openTag(_: auto, tag: &[]u8);
    fn openTagWithAttr(_: auto, tag: &[]u8, attr: &[]u8, val: &[]u8);
    fn closeTag(_: auto, tag: &[]u8);
    fn element(_: auto, tag: &[]u8, text: &[]u8);
    fn asSlice(): &[]u8;
    fn len(): usize;
}

export class NamedBlock {
    name: &[]u8,
    content: &[]u8,
}

export class ParsedExtends {
    has_extends: bool,
    parent_name: &[]u8,
    blocks: []NamedBlock,
    fn empty(): ParsedExtends;
    fn findBlock(name: &[]u8): (&[]u8)?;
    fn blockCount(): usize;
}

export fn extractExtendsAndBlocks(src: &[]u8): ParsedExtends;
export fn mergeTemplateWithParent(parent_src: &[]u8, child_parsed: ParsedExtends): []u8;
export fn stripStandaloneBlocks(src: &[]u8): []u8;
export class InheritanceEngine {
    registry: TemplateRegistry,
    max_depth: usize,
    fn new(): InheritanceEngine;
    fn withConfig(_: auto, cfg: TemplateConfig);
    fn register(_: auto, name: &[]u8, source: &[]u8);
    fn resolveSource(name: &[]u8): AskamaResult<ByteBuf>;
    fn resolveRecursive(src: &[]u8, depth: usize): AskamaResult<ByteBuf>;
    fn render(name: &[]u8, values: &mut ValuesStore): AskamaResult<ByteBuf>;
}

export class TemplateMacro {
    name: &[]u8,
    param_names: []&[]u8,
    body: &[]u8,
    fn new(name: &[]u8, body: &[]u8): TemplateMacro;
    fn addParam(_: auto, pname: &[]u8);
    fn invoke(args: &[]&[]u8, cfg: TemplateConfig): AskamaResult<ByteBuf>;
}

export class TemplateMacroRegistry {
    macros: []TemplateMacro,
    config: TemplateConfig,
    fn new(): TemplateMacroRegistry;
    fn withConfig(_: auto, cfg: TemplateConfig);
    fn register(_: auto, mac: TemplateMacro);
    fn contains(name: &[]u8): bool;
    fn len(): usize;
    fn call(name: &[]u8, args: &[]&[]u8): AskamaResult<ByteBuf>;
}


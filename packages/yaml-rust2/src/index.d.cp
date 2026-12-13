// Type definitions for CP

export fn isZ(c: u32): bool;
export fn isBreak(c: u32): bool;
export fn isBreakz(c: u32): bool;
export fn isBlank(c: u32): bool;
export fn isBlankOrBreakz(c: u32): bool;
export fn isDigit(c: u32): bool;
export fn isAsciiLetter(c: u32): bool;
export fn isAlpha(c: u32): bool;
export fn isHex(c: u32): bool;
export fn asHex(c: u32): u32;
export fn isFlow(c: u32): bool;
export fn isBom(c: u32): bool;
export fn isYamlNonBreak(c: u32): bool;
export fn isYamlNonSpace(c: u32): bool;
export fn isAnchorChar(c: u32): bool;
export fn isWordChar(c: u32): bool;
export fn isUriChar(c: u32): bool;
export fn isTagChar(c: u32): bool;
export fn isLiteralBlockScalarChar(c: u32): bool;
export fn isValidLiteralBlockScalar(src: &[]u8): bool;
export class DecodedChar {
    codepoint: u32,
    width: usize,
    valid: bool,
}

export fn decodeUtf8At(src: &[]u8, pos: usize): DecodedChar;
export class EncodedUtf8 {
    bytes: [4]u8,
    len: usize,
}

export fn encodeUtf8(cp: u32): EncodedUtf8;
export fn bytesEq(a: &[]u8, b: &[]u8): bool;
export fn bytesStartsWith(haystack: &[]u8, prefix: &[]u8): bool;
export enum TEncoding {
    Utf8 = 0
}

export enum TScalarStyle {
    Plain = 0,
    SingleQuoted = 1,
    DoubleQuoted = 2,
    Literal = 3,
    Folded = 4
}

export enum Chomping {
    Strip = 0,
    Clip = 1,
    Keep = 2
}

export enum SkipTabs {
    No = 0,
    Yes = 1,
    Result = 2
}

export class Marker {
    index: usize,
    line: usize,
    col: usize,
    fn new(index: usize, line: usize, col: usize): Marker;
    fn start(): Marker;
    fn getIndex(): usize;
    fn getLine(): usize;
    fn getCol(): usize;
}

export class ScanError {
    active: bool,
    mark: Marker,
    info: string,
    fn none(): ScanError;
    fn new(loc: Marker, info: string): ScanError;
    fn marker(): Marker;
    fn getInfo(): string;
    fn isActive(): bool;
}

export enum TokenTypeKind {
    None = 0,
    StreamStart = 1,
    StreamEnd = 2,
    VersionDirective = 3,
    TagDirective = 4,
    DocumentStart = 5,
    DocumentEnd = 6,
    BlockSequenceStart = 7,
    BlockMappingStart = 8,
    BlockEnd = 9,
    FlowSequenceStart = 10,
    FlowSequenceEnd = 11,
    FlowMappingStart = 12,
    FlowMappingEnd = 13,
    BlockEntry = 14,
    FlowEntry = 15,
    Key = 16,
    Value = 17,
    Alias = 18,
    Anchor = 19,
    Tag = 20,
    Scalar = 21
}

export class StringSpan {
    start: usize,
    len: usize,
    fn empty(): StringSpan;
    fn isEmpty(): bool;
}

export class Token {
    mark: Marker,
    kind: TokenTypeKind,
    encoding: TEncoding,
    style: TScalarStyle,
    text: StringSpan,
    text2: StringSpan,
    major: u32,
    minor: u32,
    fn simple(mark: Marker, kind: TokenTypeKind): Token;
    fn streamStart(mark: Marker, enc: TEncoding): Token;
    fn versionDirective(mark: Marker, major: u32, minor: u32): Token;
    fn tagDirective(mark: Marker, handle: StringSpan, prefix: StringSpan): Token;
    fn withText(mark: Marker, kind: TokenTypeKind, text: StringSpan): Token;
    fn tagToken(mark: Marker, handle: StringSpan, suffix: StringSpan): Token;
    fn scalar(mark: Marker, style: TScalarStyle, text: StringSpan): Token;
}

export class SimpleKey {
    possible: bool,
    required: bool,
    token_number: usize,
    mark: Marker,
    fn new(mark: Marker): SimpleKey;
}

export class Indent {
    indent: i64,
    needs_block_end: bool,
    fn new(indent: i64, needs_block_end: bool): Indent;
}

export class StringArena {
    buf: [MAX_STRING_POOL]u8,
    len: usize,
    overflow: bool,
    fn new(): StringArena;
    fn beginSpan(): usize;
    fn endSpan(start: usize): StringSpan;
    fn pushByte(_: auto, b: u8);
    fn pushChar(_: auto, cp: u32);
    fn pushSlice(_: auto, s: &[]u8): StringSpan;
    fn appendSlice(_: auto, s: &[]u8);
    fn getSpan(span: StringSpan): &[]u8;
    fn truncate(_: auto, new_len: usize);
}

export class ScanTokenResult {
    ok: bool,
    token: Token,
    err: ScanError,
    fn success(tok: Token): ScanTokenResult;
    fn failure(e: ScanError): ScanTokenResult;
}

export class ScanNumberResult {
    ok: bool,
    value: u32,
    err: ScanError,
}

export class ScanSpanResult {
    ok: bool,
    span: StringSpan,
    err: ScanError,
}

export class BlockBreaksResult {
    ok: bool,
    indent: i64,
    trailing_breaks_start: usize,
    trailing_breaks_len: usize,
    err: ScanError,
}

export class ScannerCore {
    src: &[]u8,
    pos: usize,
    mark: Marker,
    arena: StringArena,
    leading_whitespace: bool,
    fn new(src: &[]u8): ScannerCore;
    fn getText(span: StringSpan): &[]u8;
    fn isEof(): bool;
    fn peek0(): u32;
    fn peekAt(n: usize): u32;
    fn startsWithAscii(lit: string): bool;
    fn skipChar(_: auto);
    fn skipN(_: auto, count: usize);
    fn skipLine(_: auto): bool;
    fn readLineToArena(_: auto): bool;
    fn skipSpaces(_: auto);
    fn skipBlanks(_: auto);
    fn skipComment(_: auto);
    fn isDocumentStartIndicator(): bool;
    fn isDocumentEndIndicator(): bool;
    fn scanDirective(_: auto): ScanTokenResult;
    fn scanDirectiveName(_: auto, start_mark: Marker): ScanSpanResult;
    fn scanVersionDirectiveValue(_: auto, start_mark: Marker): ScanTokenResult;
    fn scanVersionDirectiveNumber(_: auto, start_mark: Marker): ScanNumberResult;
    fn scanTagDirectiveValue(_: auto, start_mark: Marker): ScanTokenResult;
    fn scanTagHandle(_: auto, directive: bool, start_mark: Marker): ScanSpanResult;
    fn scanTagUri(_: auto, directive: bool, start_mark: Marker): ScanSpanResult;
    fn scanUriEscape(_: auto, start_mark: Marker): ScanSpanResult;
    fn scanAnchor(_: auto, is_anchor: bool): ScanTokenResult;
    fn scanTag(_: auto): ScanTokenResult;
    fn scanBlockScalar(_: auto, literal: bool, parent_indent: i64): ScanTokenResult;
    fn scanFlowScalar(_: auto, single: bool): ScanTokenResult;
    fn scanPlainScalar(_: auto, flow_level: usize, indent: i64): ScanTokenResult;
}

export class Scanner {
    core: ScannerCore,
    done: bool,
    flow_level: usize,
    tokens: [MAX_TOKEN_QUEUE]Token,
    tokens_head: usize,
    tokens_len: usize,
    tokens_parsed: usize,
    token_available: bool,
    indents: [MAX_INDENT_DEPTH]Indent,
    indents_len: usize,
    indent: i64,
    simple_key_allowed: bool,
    simple_keys: [MAX_INDENT_DEPTH]SimpleKey,
    simple_keys_len: usize,
    adjacent_value_allowed_at: usize,
    scan_err: ScanError,
    fn newFromStr(src: string): Scanner;
    fn newFromSlice(src: &[]u8): Scanner;
    fn getText(span: StringSpan): &[]u8;
    fn hasError(): bool;
    fn getError(): ScanError;
    fn mark(): Marker;
    fn setError(_: auto, loc: Marker, info: string): bool;
    fn setScanError(_: auto, err: ScanError): bool;
    fn compactTokens(_: auto);
    fn pushToken(_: auto, tok: Token): bool;
    fn insertToken(_: auto, idx: usize, tok: Token): bool;
    fn popToken(_: auto): Token;
    fn needMoreTokens(): bool;
    fn peekToken(_: auto): Token;
    fn nextToken(_: auto): Token;
    fn fetchMoreTokens(_: auto): bool;
    fn staleSimpleKeys(_: auto): bool;
    fn saveSimpleKey(_: auto): bool;
    fn removeSimpleKey(_: auto): bool;
    fn increaseFlowLevel(_: auto): bool;
    fn decreaseFlowLevel(_: auto);
    fn rollIndent(_: auto, col: i64, number: i64, kind: TokenTypeKind, m: Marker): bool;
    fn unwindIndent(_: auto, col: i64): bool;
    fn scanToNextToken(_: auto): bool;
    fn fetchNextToken(_: auto): bool;
    fn fetchStreamStart(_: auto): bool;
    fn fetchStreamEnd(_: auto): bool;
    fn fetchDirective(_: auto): bool;
    fn fetchDocumentIndicator(_: auto, kind: TokenTypeKind): bool;
    fn fetchFlowCollectionStart(_: auto, kind: TokenTypeKind): bool;
    fn fetchFlowCollectionEnd(_: auto, kind: TokenTypeKind): bool;
    fn fetchFlowEntry(_: auto): bool;
    fn fetchBlockEntry(_: auto): bool;
    fn fetchKey(_: auto): bool;
    fn fetchValue(_: auto): bool;
    fn fetchAnchor(_: auto, is_anchor: bool): bool;
    fn fetchTag(_: auto): bool;
    fn fetchBlockScalar(_: auto, literal: bool): bool;
    fn fetchFlowScalar(_: auto, single: bool): bool;
    fn fetchPlainScalar(_: auto): bool;
}

export enum ParserState {
    StreamStart = 0,
    ImplicitDocumentStart = 1,
    DocumentStart = 2,
    DocumentContent = 3,
    DocumentEnd = 4,
    BlockNode = 5,
    BlockSequenceFirstEntry = 6,
    BlockSequenceEntry = 7,
    IndentlessSequenceEntry = 8,
    BlockMappingFirstKey = 9,
    BlockMappingKey = 10,
    BlockMappingValue = 11,
    FlowSequenceFirstEntry = 12,
    FlowSequenceEntry = 13,
    FlowSequenceEntryMappingKey = 14,
    FlowSequenceEntryMappingValue = 15,
    FlowSequenceEntryMappingEnd = 16,
    FlowMappingFirstKey = 17,
    FlowMappingKey = 18,
    FlowMappingValue = 19,
    FlowMappingEmptyValue = 20,
    End = 21
}

export enum EventKind {
    Nothing = 0,
    StreamStart = 1,
    StreamEnd = 2,
    DocumentStart = 3,
    DocumentEnd = 4,
    Alias = 5,
    Scalar = 6,
    SequenceStart = 7,
    SequenceEnd = 8,
    MappingStart = 9,
    MappingEnd = 10
}

export class Tag {
    present: bool,
    handle: StringSpan,
    suffix: StringSpan,
    fn none(): Tag;
    fn new(handle: StringSpan, suffix: StringSpan): Tag;
}

export class Event {
    kind: EventKind,
    text: StringSpan,
    style: TScalarStyle,
    anchor_id: usize,
    tag: Tag,
    fn simple(kind: EventKind): Event;
    fn alias(anchor_id: usize): Event;
    fn scalar(text: StringSpan, style: TScalarStyle, anchor_id: usize, tag: Tag): Event;
    fn emptyScalar(): Event;
    fn emptyScalarWithAnchor(anchor_id: usize, tag: Tag): Event;
    fn sequenceStart(anchor_id: usize, tag: Tag): Event;
    fn mappingStart(anchor_id: usize, tag: Tag): Event;
}

export class MarkedEvent {
    event: Event,
    mark: Marker,
    fn new(ev: Event, mark: Marker): MarkedEvent;
}

export class ParseEventResult {
    ok: bool,
    done: bool,
    marked: MarkedEvent,
    err: ScanError,
    fn event(ev: Event, mark: Marker): ParseEventResult;
    fn eof(): ParseEventResult;
    fn failure(err: ScanError): ParseEventResult;
}

export class AnchorEntry {
    name: StringSpan,
    id: usize,
    fn empty(): AnchorEntry;
}

export class TagDirectiveEntry {
    handle: StringSpan,
    prefix: StringSpan,
    fn empty(): TagDirectiveEntry;
}

export class Parser {
    scanner: Scanner,
    states: [MAX_PARSER_STATES]ParserState,
    states_len: usize,
    state: ParserState,
    has_token: bool,
    token: Token,
    has_current: bool,
    current: MarkedEvent,
    anchors: [MAX_ANCHORS]AnchorEntry,
    anchors_len: usize,
    anchor_id: usize,
    tags: [MAX_TAG_DIRECTIVES]TagDirectiveEntry,
    tags_len: usize,
    keep_tags: bool,
    fn newFromStr(value: string): Parser;
    fn newFromSlice(value: &[]u8): Parser;
    fn setKeepTags(_: auto, value: bool);
    fn getText(span: StringSpan): &[]u8;
    fn pushState(_: auto, st: ParserState): bool;
    fn popState(_: auto): ParserState;
    fn peekToken(_: auto): bool;
    fn skipToken(_: auto);
    fn registerAnchor(_: auto, name: StringSpan): usize;
    fn lookupAnchor(name: StringSpan): usize;
    fn registerTagDirective(_: auto, handle: StringSpan, prefix: StringSpan): bool;
    fn resolveTagHandle(handle: StringSpan): StringSpan;
    fn peekEvent(_: auto): ParseEventResult;
    fn nextEvent(_: auto): ParseEventResult;
    fn parseNext(_: auto): ParseEventResult;
    fn parseStreamStart(_: auto): ParseEventResult;
    fn processDirectives(_: auto): ScanError;
    fn parseDocumentStart(_: auto, implicit: bool): ParseEventResult;
    fn parseDocumentContent(_: auto): ParseEventResult;
    fn parseDocumentEnd(_: auto): ParseEventResult;
    fn parseNode(_: auto, block: bool, indentless_sequence: bool): ParseEventResult;
    fn parseBlockSequenceEntry(_: auto, first: bool): ParseEventResult;
    fn parseIndentlessSequenceEntry(_: auto): ParseEventResult;
    fn parseBlockMappingKey(_: auto, first: bool): ParseEventResult;
    fn parseBlockMappingValue(_: auto): ParseEventResult;
    fn parseFlowSequenceEntry(_: auto, first: bool): ParseEventResult;
    fn parseFlowSequenceEntryMappingKey(_: auto): ParseEventResult;
    fn parseFlowSequenceEntryMappingValue(_: auto): ParseEventResult;
    fn parseFlowSequenceEntryMappingEnd(_: auto): ParseEventResult;
    fn parseFlowMappingKey(_: auto, first: bool): ParseEventResult;
    fn parseFlowMappingValue(_: auto, empty: bool): ParseEventResult;
}

export enum YamlKind {
    BadValue = 0,
    Null = 1,
    Boolean = 2,
    Integer = 3,
    Real = 4,
    String = 5,
    Array = 6,
    Hash = 7,
    Alias = 8
}

export class HashEntry {
    key_id: usize,
    val_id: usize,
    next_entry: usize,
    fn empty(): HashEntry;
}

export class ArrayItem {
    node_id: usize,
    next_item: usize,
    fn empty(): ArrayItem;
}

export class YamlNode {
    kind: YamlKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_span: StringSpan,
    alias_id: usize,
    first_child: usize,
    last_child: usize,
    child_count: usize,
    fn badValue(): YamlNode;
    fn nullNode(): YamlNode;
    fn boolNode(v: bool): YamlNode;
    fn intNode(v: i64): YamlNode;
    fn realNode(span: StringSpan, v: f64): YamlNode;
    fn stringNode(span: StringSpan): YamlNode;
    fn arrayNode(): YamlNode;
    fn hashNode(): YamlNode;
    fn aliasNode(aid: usize): YamlNode;
}

export enum LoadErrorKind {
    None = 0,
    Scan = 1,
    Decode = 2,
    Overflow = 3
}

export class LoadError {
    kind: LoadErrorKind,
    scan_err: ScanError,
    message: string,
    fn none(): LoadError;
    fn fromScan(e: ScanError): LoadError;
    fn decode(msg: string): LoadError;
    fn overflow(msg: string): LoadError;
    fn isActive(): bool;
}

export class ParseIntResult {
    ok: bool,
    value: i64,
}

export class ParseFloatResult {
    ok: bool,
    value: f64,
}

export fn isNullScalar(v: &[]u8): bool;
export fn parseBoolScalar(v: &[]u8): bool?;
export fn parseIntScalar(v: &[]u8): ParseIntResult;
export fn parseFloatScalar(v: &[]u8): ParseFloatResult;
export class YamlDoc {
    nodes: [MAX_YAML_NODES]YamlNode,
    nodes_len: usize,
    docs: [MAX_YAML_DOCS]usize,
    docs_len: usize,
    array_items: [MAX_ARRAY_ITEMS]ArrayItem,
    array_items_len: usize,
    hash_entries: [MAX_HASH_ENTRIES]HashEntry,
    hash_entries_len: usize,
    arena: StringArena,
    fn new(): YamlDoc;
    fn allocNode(_: auto, node: YamlNode): usize;
    fn internStr(_: auto, s: &[]u8): StringSpan;
    fn arrayPush(_: auto, arr_id: usize, elem_id: usize): bool;
    fn hashInsert(_: auto, hash_id: usize, key_id: usize, val_id: usize): bool;
    fn cloneNode(_: auto, src_id: usize): usize;
    fn docCount(): usize;
    fn docRoot(idx: usize): usize;
    fn nodeKind(id: usize): YamlKind;
    fn isNull(id: usize): bool;
    fn isBadValue(id: usize): bool;
    fn isArray(id: usize): bool;
    fn isHash(id: usize): bool;
    fn asBool(id: usize): bool?;
    fn asI64(id: usize): i64?;
    fn asF64(id: usize): f64?;
    fn asStr(id: usize): (&[]u8)?;
    fn strBytes(id: usize): &[]u8;
    fn arrayLen(id: usize): usize;
    fn arrayGet(id: usize, idx: usize): usize;
    fn hashLen(id: usize): usize;
    fn hashGet(id: usize, key: string): usize;
    fn hashKeyAt(id: usize, idx: usize): usize;
    fn hashValAt(id: usize, idx: usize): usize;
    fn nodesEqual(a: usize, b: usize): bool;
    fn getPath(path: string): usize;
    fn getPathFrom(root_id: usize, path: string): usize;
    fn makeScalarNode(_: auto, text: &[]u8, style: TScalarStyle, tag_present: bool, tag_suffix: &[]u8): usize;
}

export class YamlLoadResult {
    ok: bool,
    doc: YamlDoc,
    err: LoadError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class YamlLoader {
    doc: YamlDoc,
    stack: [MAX_LOADER_DEPTH]LoaderFrame,
    stack_len: usize,
    anchors: [MAX_LOADER_ANCHORS]LoaderAnchor,
    anchors_len: usize,
    load_err: LoadError,
    fn new(): YamlLoader;
    fn loadFromStr(source: string): YamlLoadResult;
    fn loadFromSlice(source: &[]u8): YamlLoadResult;
    fn recordAnchor(_: auto, aid: usize, node_id: usize);
    fn findAnchor(aid: usize): usize;
    fn insertNewNode(_: auto, node_id: usize, aid: usize);
    fn onEvent(_: auto, ev: YamlEvent, text_slice: &[]u8, tag_suffix: &[]u8);
    fn docsCapacityOk(): bool;
}

export class YamlIter {
    cur_item: usize,
    fn fromArray(doc: YamlDoc, arr_id: usize): YamlIter;
    fn hasNext(): bool;
    fn nextNodeId(_: auto, doc: YamlDoc): usize;
}

export enum EmitErrorKind {
    None = 0,
    FmtError = 1,
    BufferOverflow = 2
}

export class EmitError {
    kind: EmitErrorKind,
    message: string,
    fn none(): EmitError;
    fn fmtError(msg: string): EmitError;
    fn isActive(): bool;
}

export fn needQuotes(s: &[]u8): bool;
export class YamlEmitter {
    out: StringArena,
    best_indent: usize,
    compact_mode: bool,
    level: i64,
    multiline_strings: bool,
    emit_err: EmitError,
    fn new(): YamlEmitter;
    fn compact(_: auto, enable: bool);
    fn multilineStrings(_: auto, enable: bool);
    fn setBestIndent(_: auto, spaces: usize);
    fn asStr(): &[]u8;
    fn hasError(): bool;
    fn dump(_: auto, doc: YamlDoc, root_id: usize): bool;
    fn dumpDoc(_: auto, doc: YamlDoc, doc_idx: usize): bool;
    fn writeIndent(_: auto, lvl: i64);
    fn writeI64(_: auto, v: i64);
    fn writeEscapedStr(_: auto, v: &[]u8);
    fn emitString(_: auto, v: &[]u8);
    fn emitNode(_: auto, doc: YamlDoc, node_id: usize);
    fn emitArray(_: auto, doc: YamlDoc, arr_id: usize);
    fn emitHash(_: auto, doc: YamlDoc, hash_id: usize);
    fn emitVal(_: auto, doc: YamlDoc, common: bool, val_id: usize);
}


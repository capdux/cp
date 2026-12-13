// Type definitions for CP

export enum EncodingRules {
    BER,
    DER
}

export enum BlockKind {
    BaseBlock,
    Primitive,
    Constructed,
    EndOfContent,
    Null,
    Boolean,
    Integer,
    Enumerated,
    BitString,
    OctetString,
    ObjectIdentifier,
    RelativeObjectIdentifier,
    Sequence,
    Set,
    Utf8String,
    BmpString,
    UniversalString,
    NumericString,
    PrintableString,
    TeletexString,
    VideotexString,
    IA5String,
    GraphicString,
    VisibleString,
    GeneralString,
    CharacterString,
    UTCTime,
    GeneralizedTime,
    DATE,
    TimeOfDay,
    DateTime,
    Duration,
    TIME
}

export fn blockKindName(kind: BlockKind): string;
export class ViewWriter {
    buf: U8List,
    fn init(): ViewWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn write(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn writeByte(_: auto, alloc: std.mem.Allocator, b: u8): !void;
    fn writeZeros(_: auto, alloc: std.mem.Allocator, count: usize): !void;
    fn len(): usize;
    fn final(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn slice(): &[]u8;
}

export fn concatBuffers(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;
export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export fn bytesToHex(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn bytesToHexUpper(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn hexToBytes(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn checkBufferParams(err_out: &mut &[]u8, input_buffer: &[]u8, input_offset: isize, input_length: isize): bool;
export fn decodeBase128(digits: &[]u8): u128?;
export fn encodeBase128(alloc: std.mem.Allocator, value: u128): ![]u8;
export fn decodeUintBE(view: &[]u8): u64?;
export fn encodeUintBE(alloc: std.mem.Allocator, value: u64): ![]u8;
export fn isMinimalSignedInt(view: &[]u8): bool;
export fn bytesToSignedI64(view: &[]u8): i64?;
export fn signedI64ToBytes(alloc: std.mem.Allocator, value: i64): ![]u8;
export fn bytesToBigIntDecimal(alloc: std.mem.Allocator, view: &[]u8): ![]u8;
export fn bigIntDecimalToBytes(alloc: std.mem.Allocator, dec_str: &[]u8): ![]u8;
export fn isLeapYear(year: i32): bool;
export fn daysInMonth(year: i32, month: u8): u8;
export fn checkCalendarTime(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8, allow_leap_second: bool): string?;
export fn indentLines(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn writeZeroPadded(buf: []u8, val: u64, width: usize);
export enum DerForm {
    Primitive,
    Constructed,
    Unsupported
}

export enum DerIssueCode {
    UNSUPPORTED_DER_TYPE,
    NON_MINIMAL_TAG,
    INDEFINITE_LENGTH,
    NON_MINIMAL_LENGTH,
    UNEXPECTED_EOC,
    INVALID_FORM,
    EMPTY_VALUE,
    NON_MINIMAL_INTEGER,
    BIT_STRING_UNUSED_BITS,
    BIT_STRING_PADDING,
    INVALID_OID,
    INVALID_STRING,
    INVALID_TIME,
    INVALID_BOOLEAN,
    INVALID_NULL,
    SET_OF_ORDER,
    SET_ORDER,
    TRAILING_DATA
}

export fn derIssueCodeName(code: DerIssueCode): string;
export class DerIssue {
    code: DerIssueCode,
    message: string,
    content_offset: usize?,
    element_index: usize?,
}

export class DerDiagnostic {
    code: DerIssueCode,
    message: string,
    offset: usize,
    depth: usize,
    byte_offset: usize?,
}

export fn universalDerForm(universal_tag: i64): DerForm;
export fn checkDerHeader(identifier: &[]u8, length: &[]u8): DerIssue?;
export fn checkDerForm(universal_tag: i64, is_constructed: bool): DerIssue?;
export fn checkInteger(content: &[]u8): DerIssue?;
export fn checkBitString(content: &[]u8): DerIssue?;
export fn checkOid(content: &[]u8): DerIssue?;
export fn checkUtf8(content: &[]u8): DerIssue?;
export fn checkAlphabet(universal_tag: i64, content: &[]u8): DerIssue?;
export fn checkWideString(content: &[]u8, width: usize): DerIssue?;
export fn checkTime(content: &[]u8, generalized: bool): DerIssue?;
export fn checkPrimitiveEncoding(universal_tag: i64, is_constructed: bool, content: &[]u8): DerIssue?;
export fn compareSetOfElements(a: &[]u8, b: &[]u8): i32;
export fn checkSetOfOrder(encodings: &[]&[]u8): DerIssue?;
export fn compareIdentifiers(a: &[]u8, b: &[]u8): i32;
export fn checkSetOrder(identifiers: &[]&[]u8): DerIssue?;
export class ParseOptions {
    max_depth: usize,
    max_nodes: usize,
    max_content_length: usize,
    encoding_rules: EncodingRules,
    require_full_input: bool,
    parse_embedded: bool?,
    copy_input: bool,
    has_explicit_limits: bool,
}

export class NodePosition {
    tlv_offset: usize,
    content_offset: usize,
    depth: usize,
}

export class HeuristicState {
    nodes_spent: usize,
    max_nodes: usize,
    active: bool,
}

export class ParseContext {
    depth: usize,
    max_depth: usize,
    nodes_count: usize,
    max_nodes: usize,
    max_content_length: usize,
    encoding_rules: EncodingRules,
    parse_embedded: bool,
    base_offset: usize,
    node: NodePosition?,
    diagnostic: DerDiagnostic?,
    heuristic: HeuristicState,
    resource_limit_exceeded: bool,
    fn fromOptions(options: ParseOptions): ParseContext;
    fn isDer(): bool;
    fn reportIssue(_: auto, issue: DerIssue): string;
    fn checkNodesLimit(_: auto): string?;
    fn checkContentLengthLimit(_: auto, input_length: usize): string?;
}

export class LocalBaseBlock {
    block_length: usize,
    error_msg: string,
    warnings: StrList,
    value_before_decode: []u8,
    owns_before_decode: bool,
    fn init(): LocalBaseBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addWarning(_: auto, alloc: std.mem.Allocator, msg: string): !void;
    fn setValueBeforeDecode(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
}

export class HexBlock {
    base: LocalBaseBlock,
    is_hex_only: bool,
    value_hex_view: []u8,
    owns_value_hex: bool,
    fn init(): HexBlock;
    fn blockName(): string;
    fn initWithBytes(alloc: std.mem.Allocator, data: &[]u8, is_hex_only: bool): !HexBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setValueHex(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toHex(alloc: std.mem.Allocator): ![]u8;
}

export class LocalIdentificationBlock {
    hex: HexBlock,
    tag_class: i32,
    tag_number: i64,
    is_constructed: bool,
    fn init(): LocalIdentificationBlock;
    fn blockName(): string;
    fn initWithTag(tag_class: i32, tag_number: i64, is_constructed: bool): LocalIdentificationBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn blockLength(): usize;
    fn errorMsg(): string;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
}

export class LocalLengthBlock {
    base: LocalBaseBlock,
    is_indefinite_form: bool,
    long_form_used: bool,
    length: usize,
    fn init(): LocalLengthBlock;
    fn blockName(): string;
    fn initDefinite(length: usize): LocalLengthBlock;
    fn initIndefinite(): LocalLengthBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
}

export class LocalValueBlock {
    base: LocalBaseBlock,
    fn init(): LocalValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BaseBlock {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_hex: HexBlock,
    name: string,
    optional: bool,
    kind: BlockKind,
    fn init(): BaseBlock;
    fn initTagged(tag_class: i32, tag_number: i64, is_constructed: bool, kind: BlockKind): BaseBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn blockName(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
    fn isEqual(_: auto, other: &mut BaseBlock, alloc: std.mem.Allocator): !bool;
}

export class BaseStringBlock {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_hex: HexBlock,
    value: []u8,
    owns_value: bool,
    name: string,
    optional: bool,
    kind: BlockKind,
    fn init(tag_number: i64, kind: BlockKind): BaseStringBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn setValue(_: auto, alloc: std.mem.Allocator, val: string): !void;
    fn checkValue(view: &[]u8, context: (&mut ParseContext)?): string;
    fn accumulateLengths(_: auto);
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class RawData {
    data_view: []u8,
    owns_data: bool,
    fn init(): RawData;
    fn initWithData(alloc: std.mem.Allocator, data: &[]u8): !RawData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setData(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: usize, input_length: usize): !usize;
    fn toBER(alloc: std.mem.Allocator, size_only: bool): ![]u8;
}

export class LocalPrimitiveValueBlock {
    hex: HexBlock,
    fn init(): LocalPrimitiveValueBlock;
    fn blockName(): string;
    fn initWithBytes(alloc: std.mem.Allocator, data: &[]u8): !LocalPrimitiveValueBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Primitive {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalPrimitiveValueBlock,
    name: string,
    optional: bool,
    fn init(): Primitive;
    fn blockName(): string;
    fn initTagged(alloc: std.mem.Allocator, tag_class: i32, tag_number: i64, value_hex: &[]u8): !Primitive;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalEndOfContentValueBlock {
    base: LocalBaseBlock,
    fn init(): LocalEndOfContentValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(input_offset: isize): isize;
    fn toBER(alloc: std.mem.Allocator): ![]u8;
}

export class EndOfContent {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalEndOfContentValueBlock,
    name: string,
    optional: bool,
    fn init(): EndOfContent;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(_: auto, input_offset: isize): isize;
    fn toBER(alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Null {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    name: string,
    optional: bool,
    fn init(): Null;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalBooleanValueBlock {
    hex: HexBlock,
    fn initEmpty(): LocalBooleanValueBlock;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, val: bool): !LocalBooleanValueBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): bool;
    fn setValue(_: auto, alloc: std.mem.Allocator, val: bool): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(alloc: std.mem.Allocator, size_only: bool): ![]u8;
}

export class Boolean {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalBooleanValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): Boolean;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, val: bool): !Boolean;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): bool;
    fn setValue(_: auto, alloc: std.mem.Allocator, val: bool): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalIntegerValueBlock {
    hex: HexBlock,
    value_dec: i64,
    fn initEmpty(): LocalIntegerValueBlock;
    fn blockName(): string;
    fn initDec(alloc: std.mem.Allocator, value: i64): !LocalIntegerValueBlock;
    fn initHex(alloc: std.mem.Allocator, value_hex: &[]u8): !LocalIntegerValueBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn syncFromHex(_: auto, alloc: std.mem.Allocator): !void;
    fn setValueDec(_: auto, alloc: std.mem.Allocator, v: i64): !void;
    fn fromDER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, expected_length: usize): !isize;
    fn toDER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class Integer {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalIntegerValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): Integer;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, value: i64): !Integer;
    fn initHex(alloc: std.mem.Allocator, value_hex: &[]u8): !Integer;
    fn fromBigIntDecimal(alloc: std.mem.Allocator, dec_str: string): !Integer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBigIntDecimal(alloc: std.mem.Allocator): ![]u8;
    fn convertToDER(alloc: std.mem.Allocator): !Integer;
    fn convertFromDER(alloc: std.mem.Allocator): !Integer;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Enumerated {
    inner: Integer,
    fn initEmpty(): Enumerated;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, value: i64): !Enumerated;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalSidValueBlock {
    hex: HexBlock,
    value_dec: i64,
    value_u128: u128,
    is_first_sid: bool,
    fn init(is_first_sid: bool): LocalSidValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setValueU128(_: auto, alloc: std.mem.Allocator, value: u128): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class LocalObjectIdentifierValueBlock {
    base: LocalBaseBlock,
    value: SidList,
    strict: bool,
    fn init(): LocalObjectIdentifierValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reset(_: auto, alloc: std.mem.Allocator);
    fn fromString(_: auto, alloc: std.mem.Allocator, oid_str: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectIdentifier {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalObjectIdentifierValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): ObjectIdentifier;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, oid_str: string): !ObjectIdentifier;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn syncError(_: auto);
    fn getValue(alloc: std.mem.Allocator): ![]u8;
    fn setValue(_: auto, alloc: std.mem.Allocator, oid_str: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalRelativeObjectIdentifierValueBlock {
    base: LocalBaseBlock,
    value: SidList,
    strict: bool,
    fn init(): LocalRelativeObjectIdentifierValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reset(_: auto, alloc: std.mem.Allocator);
    fn fromString(_: auto, alloc: std.mem.Allocator, oid_str: string): !bool;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class RelativeObjectIdentifier {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalRelativeObjectIdentifierValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): RelativeObjectIdentifier;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, oid_str: string): !RelativeObjectIdentifier;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn syncError(_: auto);
    fn getValue(alloc: std.mem.Allocator): ![]u8;
    fn setValue(_: auto, alloc: std.mem.Allocator, oid_str: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalStringValueBlock {
    hex: HexBlock,
    value: []u8,
    owns_value: bool,
    fn init(): LocalStringValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LocalSimpleStringBlock {
    inner: BaseStringBlock,
    fn init(tag_number: i64, kind: BlockKind): LocalSimpleStringBlock;
    fn initWithValue(alloc: std.mem.Allocator, tag_number: i64, kind: BlockKind, value: string): !LocalSimpleStringBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn setValue(_: auto, alloc: std.mem.Allocator, val: string): !void;
    fn fromBuffer(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8): !void;
    fn fromString(_: auto, alloc: std.mem.Allocator, input_string: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Utf8String {
    inner: BaseStringBlock,
    fn initEmpty(): Utf8String;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, value: string): !Utf8String;
    fn initTagged(alloc: std.mem.Allocator, tag_number: i64, kind: BlockKind, value: string): !Utf8String;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn setValue(_: auto, alloc: std.mem.Allocator, val: string): !void;
    fn fromBuffer(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8): !void;
    fn fromString(_: auto, alloc: std.mem.Allocator, input_string: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class BmpString {
    inner: BaseStringBlock,
    fn initEmpty(): BmpString;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, value: string): !BmpString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn checkValue(view: &[]u8, context: (&mut ParseContext)?): string;
    fn fromBuffer(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8): !void;
    fn fromString(_: auto, alloc: std.mem.Allocator, input_string: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class UniversalString {
    inner: BaseStringBlock,
    fn initEmpty(): UniversalString;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, value: string): !UniversalString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn checkValue(view: &[]u8, context: (&mut ParseContext)?): string;
    fn fromBuffer(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8): !void;
    fn fromString(_: auto, alloc: std.mem.Allocator, input_string: string): !void;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class NumericString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): NumericString;
    fn init(alloc: std.mem.Allocator, value: string): !NumericString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class PrintableString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): PrintableString;
    fn init(alloc: std.mem.Allocator, value: string): !PrintableString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class TeletexString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): TeletexString;
    fn init(alloc: std.mem.Allocator, value: string): !TeletexString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class VideotexString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): VideotexString;
    fn init(alloc: std.mem.Allocator, value: string): !VideotexString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class IA5String {
    block: LocalSimpleStringBlock,
    fn initEmpty(): IA5String;
    fn init(alloc: std.mem.Allocator, value: string): !IA5String;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class GraphicString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): GraphicString;
    fn init(alloc: std.mem.Allocator, value: string): !GraphicString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class VisibleString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): VisibleString;
    fn init(alloc: std.mem.Allocator, value: string): !VisibleString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class GeneralString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): GeneralString;
    fn init(alloc: std.mem.Allocator, value: string): !GeneralString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class CharacterString {
    block: LocalSimpleStringBlock,
    fn initEmpty(): CharacterString;
    fn init(alloc: std.mem.Allocator, value: string): !CharacterString;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class UtcDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    fn daysFromCivil(y_in: i32, m_in: u8, d_in: u8): i64;
    fn fromEpochMillis(epoch_ms: i64): UtcDateTime;
    fn toEpochMillis(): i64;
    fn addMinutes(delta_minutes: i64): UtcDateTime;
    fn toIsoString(alloc: std.mem.Allocator): ![]u8;
}

export class UTCTime {
    inner: BaseStringBlock,
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn initEmpty(): UTCTime;
    fn blockName(): string;
    fn initFromString(alloc: std.mem.Allocator, value: string): !UTCTime;
    fn initFromDate(alloc: std.mem.Allocator, dt: UtcDateTime): !UTCTime;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn checkYear(): !void;
    fn fromDate(_: auto, dt: UtcDateTime);
    fn toDate(): UtcDateTime;
    fn fromString(_: auto, input_string: string);
    fn fromBuffer(_: auto, input_buffer: &[]u8);
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toBuffer(alloc: std.mem.Allocator): ![]u8;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class GeneralizedTime {
    inner: BaseStringBlock,
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    fn initEmpty(): GeneralizedTime;
    fn blockName(): string;
    fn initFromString(alloc: std.mem.Allocator, value: string): !GeneralizedTime;
    fn initFromDate(alloc: std.mem.Allocator, dt: UtcDateTime): !GeneralizedTime;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromDate(_: auto, dt: UtcDateTime);
    fn toDate(): UtcDateTime;
    fn fromString(_: auto, input_string: string): !void;
    fn fromBuffer(_: auto, input_buffer: &[]u8): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toBuffer(alloc: std.mem.Allocator): ![]u8;
    fn fromBER(_: auto, alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class DATE {
    utf8: Utf8String,
    fn initEmpty(): DATE;
    fn init(alloc: std.mem.Allocator, value: string): !DATE;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class TimeOfDay {
    utf8: Utf8String,
    fn initEmpty(): TimeOfDay;
    fn init(alloc: std.mem.Allocator, value: string): !TimeOfDay;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class DateTime {
    utf8: Utf8String,
    fn initEmpty(): DateTime;
    fn init(alloc: std.mem.Allocator, value: string): !DateTime;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Duration {
    utf8: Utf8String,
    fn initEmpty(): Duration;
    fn init(alloc: std.mem.Allocator, value: string): !Duration;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class TIME {
    utf8: Utf8String,
    fn initEmpty(): TIME;
    fn init(alloc: std.mem.Allocator, value: string): !TIME;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(): string;
    fn fromBER(_: auto, alloc: std.mem.Allocator, buf: &[]u8, off: isize, len: isize, ctx: (&mut ParseContext)?): !isize;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalConstructedValueBlock {
    base: LocalBaseBlock,
    value: NodePtrList,
    is_indefinite_form: bool,
    fn init(): LocalConstructedValueBlock;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, node: Asn1Node): !void;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
}

export class Constructed {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalConstructedValueBlock,
    name: string,
    optional: bool,
    fn init(): Constructed;
    fn blockName(): string;
    fn initTagged(tag_class: i32, tag_number: i64): Constructed;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, node: Asn1Node): !void;
    fn prepareIndefiniteForm(_: auto): bool;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncodingWithName(alloc: std.mem.Allocator, display_name: string): ![]u8;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Sequence {
    inner: Constructed,
    fn init(): Sequence;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, node: Asn1Node): !void;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class Asn1Set {
    inner: Constructed,
    fn init(): Asn1Set;
    fn blockName(): string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, node: Asn1Node): !void;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalOctetStringValueBlock {
    hex: HexBlock,
    constructed: LocalConstructedValueBlock,
    is_constructed: bool,
    fn init(): LocalOctetStringValueBlock;
    fn blockName(): string;
    fn initBytes(alloc: std.mem.Allocator, data: &[]u8): !LocalOctetStringValueBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
}

export class OctetString {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalOctetStringValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): OctetString;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, data: &[]u8): !OctetString;
    fn initConstructed(): OctetString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getValue(alloc: std.mem.Allocator): ![]u8;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export class LocalBitStringValueBlock {
    hex: HexBlock,
    constructed: LocalConstructedValueBlock,
    unused_bits: u8,
    is_constructed: bool,
    fn init(): LocalBitStringValueBlock;
    fn blockName(): string;
    fn initBytes(alloc: std.mem.Allocator, data: &[]u8, unused_bits: u8): !LocalBitStringValueBlock;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
}

export class BitString {
    base: LocalBaseBlock,
    id_block: LocalIdentificationBlock,
    len_block: LocalLengthBlock,
    value_block: LocalBitStringValueBlock,
    name: string,
    optional: bool,
    fn initEmpty(): BitString;
    fn blockName(): string;
    fn init(alloc: std.mem.Allocator, data: &[]u8, unused_bits: u8): !BitString;
    fn initConstructed(): BitString;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
}

export union Asn1Node {
    BaseBlock: BaseBlock,
    Primitive: Primitive,
    Constructed: Constructed,
    EndOfContent: EndOfContent,
    Null: Null,
    Boolean: Boolean,
    Integer: Integer,
    Enumerated: Enumerated,
    BitString: BitString,
    OctetString: OctetString,
    ObjectIdentifier: ObjectIdentifier,
    RelativeObjectIdentifier: RelativeObjectIdentifier,
    Sequence: Sequence,
    Set: Asn1Set,
    Utf8String: Utf8String,
    BmpString: BmpString,
    UniversalString: UniversalString,
    NumericString: NumericString,
    PrintableString: PrintableString,
    TeletexString: TeletexString,
    VideotexString: VideotexString,
    IA5String: IA5String,
    GraphicString: GraphicString,
    VisibleString: VisibleString,
    GeneralString: GeneralString,
    CharacterString: CharacterString,
    UTCTime: UTCTime,
    GeneralizedTime: GeneralizedTime,
    DATE: DATE,
    TimeOfDay: TimeOfDay,
    DateTime: DateTime,
    Duration: Duration,
    TIME: TIME,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn blockKind(): BlockKind;
    fn blockName(): string;
    fn baseMut(_: auto): &mut LocalBaseBlock;
    fn idBlockMut(_: auto): &mut LocalIdentificationBlock;
    fn lenBlockMut(_: auto): &mut LocalLengthBlock;
    fn errorMsg(_: auto): string;
    fn blockLength(_: auto): usize;
    fn valueHexView(): (&[]u8)?;
    fn children(): (&[]&mut Asn1Node)?;
    fn prepareIndefiniteForm(_: auto): bool;
    fn toBER(_: auto, alloc: std.mem.Allocator, size_only: bool): ![]u8;
    fn toBERWithWriter(_: auto, alloc: std.mem.Allocator, size_only: bool, writer: &mut ViewWriter): !void;
    fn onAsciiEncoding(alloc: std.mem.Allocator): ![]u8;
    fn isEqual(_: auto, other: &mut Asn1Node, alloc: std.mem.Allocator): !bool;
}

export class FromBerResult {
    offset: isize,
    result: Asn1Node,
    diagnostic: DerDiagnostic?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn localFromBERWithChildContext(alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: &mut ParseContext): !FromBerResult;
export fn localFromBER(alloc: std.mem.Allocator, input_buffer: &[]u8, input_offset: isize, input_length: isize, context: &mut ParseContext): !FromBerResult;
export fn fromBER(alloc: std.mem.Allocator, input_buffer: &[]u8): !FromBerResult;
export fn fromBERWithOptions(alloc: std.mem.Allocator, input_buffer: &[]u8, options: ParseOptions): !FromBerResult;
export fn fromBERWithContext(alloc: std.mem.Allocator, input_buffer: &[]u8, options: ParseOptions, context: &mut ParseContext, child: bool): !FromBerResult;
export fn fromDER(alloc: std.mem.Allocator, input_buffer: &[]u8): !FromBerResult;
export fn fromDERWithOptions(alloc: std.mem.Allocator, input_buffer: &[]u8, options_in: ParseOptions): !FromBerResult;
export fn toBER(alloc: std.mem.Allocator, node: &mut Asn1Node): ![]u8;
export class Any {
    name: string,
    optional: bool,
    fn init(name: string, optional: bool): Any;
}

export class Choice {
    name: string,
    optional: bool,
    value: &[]SchemaNode,
    fn init(name: string, optional: bool, value: &[]SchemaNode): Choice;
}

export class Repeated {
    name: string,
    optional: bool,
    local: bool,
    value: &SchemaNode,
    fn init(name: string, optional: bool, local: bool, value: &SchemaNode): Repeated;
}

export class SchemaBlock {
    name: string,
    optional: bool,
    tag_class: i32,
    tag_number: i64,
    is_constructed: bool,
    is_hex_only: bool,
    value_hex_view: &[]u8,
    children: &[]SchemaNode,
    primitive_schema: (&SchemaNode)?,
    fn sequence(name: string, optional: bool, children: &[]SchemaNode): SchemaBlock;
    fn set(name: string, optional: bool, children: &[]SchemaNode): SchemaBlock;
    fn constructed(name: string, optional: bool, tag_class: i32, tag_number: i64, children: &[]SchemaNode): SchemaBlock;
    fn primitive(name: string, optional: bool, tag_class: i32, tag_number: i64): SchemaBlock;
    fn integer(name: string, optional: bool): SchemaBlock;
    fn boolean(name: string, optional: bool): SchemaBlock;
    fn nullBlock(name: string, optional: bool): SchemaBlock;
    fn oid(name: string, optional: bool): SchemaBlock;
    fn relativeOid(name: string, optional: bool): SchemaBlock;
    fn enumerated(name: string, optional: bool): SchemaBlock;
    fn octetString(name: string, optional: bool): SchemaBlock;
    fn bitString(name: string, optional: bool): SchemaBlock;
    fn utf8String(name: string, optional: bool): SchemaBlock;
    fn printableString(name: string, optional: bool): SchemaBlock;
    fn ia5String(name: string, optional: bool): SchemaBlock;
    fn numericString(name: string, optional: bool): SchemaBlock;
    fn visibleString(name: string, optional: bool): SchemaBlock;
    fn bmpString(name: string, optional: bool): SchemaBlock;
    fn universalString(name: string, optional: bool): SchemaBlock;
    fn utcTime(name: string, optional: bool): SchemaBlock;
    fn generalizedTime(name: string, optional: bool): SchemaBlock;
}

export enum SchemaNodeKind {
    Any,
    Choice,
    Repeated,
    Block
}

export union SchemaNode {
    Any: Any,
    Choice: Choice,
    Repeated: Repeated,
    Block: SchemaBlock,
    fn isOptional(): bool;
    fn getName(): string;
}

export class NamedCapture {
    name: string,
    node: &mut Asn1Node,
}

export class RepeatedCapture {
    name: string,
    nodes: NodePtrList,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SchemaMatchMap {
    singles: NamedCaptureList,
    repeated: RepeatedCaptureList,
    owned_embedded: NodePtrList,
    error_msg: string,
    fn init(): SchemaMatchMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, name: string, node: &mut Asn1Node): !void;
    fn remove(_: auto, name: string);
    fn get(name: string): (&mut Asn1Node)?;
    fn pushRepeated(_: auto, alloc: std.mem.Allocator, name: string, node: &mut Asn1Node): !void;
    fn getRepeated(name: string): (&[]&mut Asn1Node)?;
    fn adoptEmbedded(_: auto, alloc: std.mem.Allocator, node: Asn1Node): !&mut Asn1Node;
}

export class CompareSchemaResult {
    verified: bool,
    name: string,
    error_msg: string,
    diagnostic: DerDiagnostic?,
}

export class VerifySchemaResult {
    verified: bool,
    name: string,
    error_msg: string,
    diagnostic: DerDiagnostic?,
    parsed: FromBerResult?,
    matches: SchemaMatchMap,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn compareSchemaWithContext(alloc: std.mem.Allocator, matches: &mut SchemaMatchMap, input_data: &mut Asn1Node, input_schema: SchemaNode, parse_ctx: &mut ParseContext, options: ParseOptions): !CompareSchemaResult;
export fn compareSchema(alloc: std.mem.Allocator, matches: &mut SchemaMatchMap, input_data: &mut Asn1Node, input_schema: SchemaNode): !CompareSchemaResult;
export fn verifySchema(alloc: std.mem.Allocator, input_buffer: &[]u8, input_schema: SchemaNode): !VerifySchemaResult;
export fn verifySchemaWithOptions(alloc: std.mem.Allocator, input_buffer: &[]u8, input_schema: SchemaNode, options: ParseOptions): !VerifySchemaResult;

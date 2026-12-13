// Type definitions for CP

export enum BufferErrorKind {
    Unsupported,
    InvalidValue,
    OutsideContainer,
    NoAlloc,
    OutOfMemory
}

export class BufferError {
    kind: BufferErrorKind,
    actual: &[]u8,
    expected: &[]u8,
    detail: &[]u8,
    fn unsupported(expected: &[]u8, actual: &[]u8): BufferError;
    fn invalidValue(reason: &[]u8): BufferError;
    fn outsideContainer(method: &[]u8): BufferError;
    fn noAlloc(method: &[]u8): BufferError;
    fn outOfMemory(): BufferError;
    fn formatMessage(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn eql(other: BufferError): bool;
}

export enum FragmentStorageMode {
    Empty,
    Borrowed,
    Owned
}

export class TextBuf {
    mode: FragmentStorageMode,
    borrowed: &[]u8,
    owned: std.ArrayList(u8),
    allow_alloc: bool,
    fn init(): TextBuf;
    fn initNoAlloc(): TextBuf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn len(): usize;
    fn isOwned(): bool;
    fn asBorrowedStr(): (&[]u8)?;
    fn asStr(): &[]u8;
    fn promoteToOwned(_: auto, alloc: std.mem.Allocator, method: &[]u8): BufferError?;
    fn pushFragment(_: auto, alloc: std.mem.Allocator, fragment: &[]u8): BufferError?;
    fn pushFragmentComputed(_: auto, alloc: std.mem.Allocator, fragment: &[]u8): BufferError?;
    fn pushI128(_: auto, alloc: std.mem.Allocator, v: i128): BufferError?;
    fn pushU128(_: auto, alloc: std.mem.Allocator, v: u128): BufferError?;
    fn pushF64(_: auto, alloc: std.mem.Allocator, v: f64): BufferError?;
    fn makeOwned(_: auto, alloc: std.mem.Allocator): BufferError?;
    fn clone(alloc: std.mem.Allocator): !TextBuf;
    fn eql(other: &TextBuf): bool;
}

export class BinaryBuf {
    mode: FragmentStorageMode,
    borrowed: &[]u8,
    owned: std.ArrayList(u8),
    allow_alloc: bool,
    fn init(): BinaryBuf;
    fn initNoAlloc(): BinaryBuf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn len(): usize;
    fn isOwned(): bool;
    fn asBorrowedSlice(): (&[]u8)?;
    fn asSlice(): &[]u8;
    fn promoteToOwned(_: auto, alloc: std.mem.Allocator, method: &[]u8): BufferError?;
    fn pushFragment(_: auto, alloc: std.mem.Allocator, fragment: &[]u8): BufferError?;
    fn pushFragmentComputed(_: auto, alloc: std.mem.Allocator, fragment: &[]u8): BufferError?;
    fn pushByte(_: auto, alloc: std.mem.Allocator, b: u8): BufferError?;
    fn makeOwned(_: auto, alloc: std.mem.Allocator): BufferError?;
    fn clone(alloc: std.mem.Allocator): !BinaryBuf;
    fn eql(other: &BinaryBuf): bool;
}

export class TextCollector {
    alloc: std.mem.Allocator,
    buf: TextBuf,
    in_text: bool,
    last_err: BufferError?,
    fn init(alloc: std.mem.Allocator): TextCollector;
    fn deinit(_: auto);
    fn fail(_: auto, e: BufferError): SvalResult;
    fn emit(_: auto, tok: Token): SvalResult;
    fn asDynStream(_: auto): DynStream;
}

export class BinaryCollector {
    alloc: std.mem.Allocator,
    buf: BinaryBuf,
    in_binary: bool,
    in_seq: bool,
    last_err: BufferError?,
    fn init(alloc: std.mem.Allocator): BinaryCollector;
    fn deinit(_: auto);
    fn fail(_: auto, e: BufferError): SvalResult;
    fn emit(_: auto, tok: Token): SvalResult;
    fn asDynStream(_: auto): DynStream;
}

export enum PartKind {
    Null,
    Bool,
    U8,
    U16,
    U32,
    U64,
    U128,
    I8,
    I16,
    I32,
    I64,
    I128,
    F32,
    F64,
    Text,
    Binary,
    Map,
    Seq,
    MapKey,
    MapValue,
    SeqValue,
    TagPart,
    TagHint,
    Enum,
    Tagged,
    Record,
    Tuple,
    RecordTuple,
    RecordValue,
    TupleValue,
    RecordTupleValue
}

export class TagByte {
    raw: u8,
    fn init(k: PartKind, owned: bool, borrowed: bool): TagByte;
    fn fromRaw(b: u8): TagByte;
    fn isOwned(): bool;
    fn isBorrowed(): bool;
    fn kind(): PartKind?;
}

export class MetaEntry {
    tag: Tag?,
    label: Label?,
    index: Index?,
    owned_label_bytes: ([]u8)?,
    fn init(tag: Tag?, label: Label?, index: Index?): MetaEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MetaEntry;
}

export class RawParts {
    bytes: std.ArrayList(u8),
    metas: std.ArrayList(MetaEntry),
    borrowed_slices: std.ArrayList([]const u8),
    fn init(): RawParts;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clone(alloc: std.mem.Allocator): !RawParts;
    fn addMeta(_: auto, alloc: std.mem.Allocator, tag: Tag?, label: Label?, index: Index?): !u32;
    fn addBorrowed(_: auto, alloc: std.mem.Allocator, slice: &[]u8): !u32;
    fn pushU8(_: auto, alloc: std.mem.Allocator, v: u8): !void;
    fn pushU16(_: auto, alloc: std.mem.Allocator, v: u16): !void;
    fn pushU32(_: auto, alloc: std.mem.Allocator, v: u32): !void;
    fn pushU64(_: auto, alloc: std.mem.Allocator, v: u64): !void;
    fn pushU128(_: auto, alloc: std.mem.Allocator, v: u128): !void;
    fn patchU32(_: auto, offset: usize, v: u32);
    fn writeNull(_: auto, alloc: std.mem.Allocator): !void;
    fn writeBool(_: auto, alloc: std.mem.Allocator, v: bool): !void;
    fn writeU8Part(_: auto, alloc: std.mem.Allocator, v: u8): !void;
    fn writeU16Part(_: auto, alloc: std.mem.Allocator, v: u16): !void;
    fn writeU32Part(_: auto, alloc: std.mem.Allocator, v: u32): !void;
    fn writeU64Part(_: auto, alloc: std.mem.Allocator, v: u64): !void;
    fn writeU128Part(_: auto, alloc: std.mem.Allocator, v: u128): !void;
    fn writeI8Part(_: auto, alloc: std.mem.Allocator, v: i8): !void;
    fn writeI16Part(_: auto, alloc: std.mem.Allocator, v: i16): !void;
    fn writeI32Part(_: auto, alloc: std.mem.Allocator, v: i32): !void;
    fn writeI64Part(_: auto, alloc: std.mem.Allocator, v: i64): !void;
    fn writeI128Part(_: auto, alloc: std.mem.Allocator, v: i128): !void;
    fn writeF32Part(_: auto, alloc: std.mem.Allocator, v: f32): !void;
    fn writeF64Part(_: auto, alloc: std.mem.Allocator, v: f64): !void;
    fn writeBorrowedText(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeInlineText(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeBorrowedBinary(_: auto, alloc: std.mem.Allocator, b: &[]u8): !void;
    fn writeInlineBinary(_: auto, alloc: std.mem.Allocator, b: &[]u8): !void;
    fn writeTagPart(_: auto, alloc: std.mem.Allocator, tag: Tag?, label: Label?, index: Index?): !void;
    fn writeTagHintPart(_: auto, alloc: std.mem.Allocator, tag: Tag): !void;
    fn beginContainer(_: auto, alloc: std.mem.Allocator, k: PartKind, has_num_entries: bool, num_entries_hint: usize?, has_meta: bool, tag: Tag?, label: Label?, index: Index?): !usize;
}

export fn makeRawPartsOwned(alloc: std.mem.Allocator, src: &RawParts): !RawParts;
export fn streamRawParts(parts: &RawParts, slice: &[]u8, dst: &mut DynStream): SvalResult;
export class OpenFrame {
    kind: PartKind,
    len_offset: usize,
    body_start: usize,
    has_num_entries: bool,
    num_entries_offset: usize,
    observed_entries: u32,
}

export enum BufferingState {
    Value,
    Text,
    Binary
}

export class ValueBuf {
    alloc: std.mem.Allocator,
    parts: RawParts,
    stack: std.ArrayList(OpenFrame),
    buffering: BufferingState,
    active_text: TextBuf,
    active_binary: BinaryBuf,
    last_err: BufferError?,
    fn init(alloc: std.mem.Allocator): ValueBuf;
    fn deinit(_: auto);
    fn isComplete(): bool;
    fn clear(_: auto);
    fn lastError(): BufferError?;
    fn toValue(): !BufferedValue;
    fn toOwnedValue(): !BufferedValue;
    fn streamTo(_: auto, dst: &mut DynStream): SvalResult;
    fn fail(_: auto, e: BufferError): SvalResult;
    fn pushFrame(_: auto, k: PartKind, has_num_entries: bool, num_entries_hint: usize?, has_meta: bool, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn popFrame(_: auto, expected: PartKind): SvalResult;
    fn bumpParentEntryCount(_: auto);
    fn emitToken(_: auto, tok: Token): SvalResult;
    fn asDynStream(_: auto): DynStream;
}

export class BufferedValue {
    parts: RawParts,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn byteLen(): usize;
    fn isEmpty(): bool;
    fn clone(alloc: std.mem.Allocator): !BufferedValue;
    fn intoOwned(alloc: std.mem.Allocator): !BufferedValue;
    fn streamTo(_: auto, dst: &mut DynStream): SvalResult;
}

export fn collectValue(alloc: std.mem.Allocator, val: SvalValue): !ValueBuf;
export fn collectTokenBuf(alloc: std.mem.Allocator, src: &TokenBuf): !ValueBuf;
export fn replayToTokenBuf(alloc: std.mem.Allocator, val: &mut BufferedValue): !TokenBuf;
export fn collectText(alloc: std.mem.Allocator, val: SvalValue): !TextBuf;
export fn collectBinary(alloc: std.mem.Allocator, val: SvalValue): !BinaryBuf;
export class PartSpan {
    kind: PartKind,
    is_owned: bool,
    is_borrowed: bool,
    start_offset: usize,
    end_offset: usize,
    body_start: usize,
    body_end: usize,
    num_entries: usize?,
}

export class PartsCursor {
    parts: &RawParts,
    slice: &[]u8,
    pos: usize,
    fn init(parts: &RawParts): PartsCursor;
    fn initSlice(parts: &RawParts, slice: &[]u8): PartsCursor;
    fn hasNext(): bool;
    fn nextSpan(_: auto): PartSpan?;
    fn countTopLevel(_: auto): usize;
}

export fn inspectIsNull(val: &BufferedValue): bool;
export fn inspectAsBool(val: &BufferedValue): bool?;
export fn inspectAsI64(val: &BufferedValue): i64?;
export fn inspectAsF64(val: &BufferedValue): f64?;
export fn inspectAsStr(val: &BufferedValue): (&[]u8)?;
export fn inspectAsBinary(val: &BufferedValue): (&[]u8)?;
export class FixedByteBuf {
    data: [256]u8,
    len: usize,
    fn init(): FixedByteBuf;
    fn capacity(): usize;
    fn remaining(): usize;
    fn clear(_: auto);
    fn asSlice(): &[]u8;
    fn push(_: auto, b: u8): bool;
    fn extendFromSlice(_: auto, src: &[]u8): bool;
    fn pop(_: auto): u8?;
}

export class ValueBufWriter {
    buf: &mut ValueBuf,
    fn init(buf: &mut ValueBuf): ValueBufWriter;
    fn writeNull(_: auto): SvalResult;
    fn writeBool(_: auto, v: bool): SvalResult;
    fn writeU8(_: auto, v: u8): SvalResult;
    fn writeU16(_: auto, v: u16): SvalResult;
    fn writeU32(_: auto, v: u32): SvalResult;
    fn writeU64(_: auto, v: u64): SvalResult;
    fn writeU128(_: auto, v: u128): SvalResult;
    fn writeI8(_: auto, v: i8): SvalResult;
    fn writeI16(_: auto, v: i16): SvalResult;
    fn writeI32(_: auto, v: i32): SvalResult;
    fn writeI64(_: auto, v: i64): SvalResult;
    fn writeI128(_: auto, v: i128): SvalResult;
    fn writeF32(_: auto, v: f32): SvalResult;
    fn writeF64(_: auto, v: f64): SvalResult;
    fn textBegin(_: auto, num_bytes: usize?): SvalResult;
    fn textFragment(_: auto, s: &[]u8): SvalResult;
    fn textFragmentComputed(_: auto, s: &[]u8): SvalResult;
    fn textEnd(_: auto): SvalResult;
    fn writeText(_: auto, s: &[]u8): SvalResult;
    fn writeTextComputed(_: auto, s: &[]u8): SvalResult;
    fn binaryBegin(_: auto, num_bytes: usize?): SvalResult;
    fn binaryFragment(_: auto, b: &[]u8): SvalResult;
    fn binaryFragmentComputed(_: auto, b: &[]u8): SvalResult;
    fn binaryEnd(_: auto): SvalResult;
    fn writeBinary(_: auto, b: &[]u8): SvalResult;
    fn writeTag(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn writeTagHint(_: auto, tag: Tag): SvalResult;
    fn mapBegin(_: auto, num_entries: usize?): SvalResult;
    fn mapKeyBegin(_: auto): SvalResult;
    fn mapKeyEnd(_: auto): SvalResult;
    fn mapValueBegin(_: auto): SvalResult;
    fn mapValueEnd(_: auto): SvalResult;
    fn mapEnd(_: auto): SvalResult;
    fn seqBegin(_: auto, num_entries: usize?): SvalResult;
    fn seqValueBegin(_: auto): SvalResult;
    fn seqValueEnd(_: auto): SvalResult;
    fn seqEnd(_: auto): SvalResult;
    fn enumBegin(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn enumEnd(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn taggedBegin(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn taggedEnd(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn recordBegin(_: auto, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult;
    fn recordValueBegin(_: auto, tag: Tag?, label: Label): SvalResult;
    fn recordValueEnd(_: auto, tag: Tag?, label: Label): SvalResult;
    fn recordEnd(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn tupleBegin(_: auto, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult;
    fn tupleValueBegin(_: auto, tag: Tag?, index: Index): SvalResult;
    fn tupleValueEnd(_: auto, tag: Tag?, index: Index): SvalResult;
    fn tupleEnd(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn recordTupleBegin(_: auto, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult;
    fn recordTupleValueBegin(_: auto, tag: Tag?, label: Label, index: Index): SvalResult;
    fn recordTupleValueEnd(_: auto, tag: Tag?, label: Label, index: Index): SvalResult;
    fn recordTupleEnd(_: auto, tag: Tag?, label: Label?, index: Index?): SvalResult;
    fn writeRecordFieldText(_: auto, field_name: &[]u8, val: &[]u8): SvalResult;
    fn writeRecordFieldI64(_: auto, field_name: &[]u8, val: i64): SvalResult;
    fn writeRecordFieldBool(_: auto, field_name: &[]u8, val: bool): SvalResult;
    fn writeSeqItemI64(_: auto, val: i64): SvalResult;
    fn writeSeqItemText(_: auto, val: &[]u8): SvalResult;
    fn writeMapEntryText(_: auto, k: &[]u8, v: &[]u8): SvalResult;
    fn finish(_: auto): !BufferedValue;
    fn finishOwned(_: auto): !BufferedValue;
}

export class RawStats {
    total_parts: usize,
    primitive_parts: usize,
    container_parts: usize,
    borrowed_parts: usize,
    owned_parts: usize,
    max_depth: usize,
    byte_len: usize,
    fn zero(): RawStats;
}

export fn validateRawParts(parts: &RawParts): !RawStats;
export fn bufferedValueEql(a: &BufferedValue, b: &BufferedValue): bool;
export fn formatBufferedValue(alloc: std.mem.Allocator, val: &BufferedValue): ![]u8;

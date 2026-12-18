// Type definitions for CP

export error PacketLineError { InvalidHexPrefix, InvalidLengthThree, InvalidEmptyLine, DataLengthLimitExceeded, NotEnoughData, NotADataLine, InvalidSidebandChannel, EmptyPacketLine, ErrLineEncountered, InterruptedByUser, UnexpectedEof, InvalidUtf8, BufferTooSmall, OutOfMemory, IoError }

export enum Channel {
    Data,
    Progress,
    Error
}

export class ErrorRef {
    data: &[]u8,
    fn init(slice: &[]u8): ErrorRef;
    fn asSlice(): &[]u8;
    fn trimmed(): &[]u8;
    fn eql(other: ErrorRef): bool;
    fn isEmpty(): bool;
}

export class TextRef {
    data: &[]u8,
    fn fromSlice(raw: &[]u8): TextRef;
    fn asSlice(): &[]u8;
    fn trimmed(): &[]u8;
    fn eql(other: TextRef): bool;
    fn isEmpty(): bool;
}

export union(enum) BandRef {
    Data: &[]u8,
    Progress: &[]u8,
    Error: &[]u8,
    fn channel(): Channel;
    fn asSlice(): &[]u8;
    fn asText(): TextRef;
    fn eql(other: BandRef): bool;
}

export union(enum) PacketLineRef {
    Data: &[]u8,
    Flush: void,
    Delimiter: void,
    ResponseEnd: void,
    fn asSlice(): (&[]u8)?;
    fn asError(): ErrorRef?;
    fn checkError(): ErrorRef?;
    fn asText(): TextRef?;
    fn asBand(kind: Channel): BandRef?;
    fn decodeBand(): BandRef ! PacketLineError;
    fn isSpecial(): bool;
    fn isFlush(): bool;
    fn isDelimiter(): bool;
    fn isResponseEnd(): bool;
    fn isData(): bool;
    fn encodedLen(): usize;
    fn eql(other: PacketLineRef): bool;
    fn tagName(): &[]u8;
}

export union(enum) PacketLineOwned {
    Data: []u8,
    Flush: void,
    Delimiter: void,
    ResponseEnd: void,
    fn fromRef(alloc: std.mem.Allocator, line: PacketLineRef): PacketLineOwned ! PacketLineError;
    fn asRef(): PacketLineRef;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export union(enum) Stream {
    Complete: struct {
        line: PacketLineRef,
        bytes_consumed: usize,
    },
    Incomplete: struct {
        bytes_needed: usize,
    },
    fn isComplete(): bool;
    fn isIncomplete(): bool;
}

export union(enum) PacketLineOrWantedSize {
    Line: PacketLineRef,
    Wanted: u16,
}

export fn hexPrefix(four_bytes: &[]u8): PacketLineOrWantedSize ! PacketLineError;
export fn toDataLine(data: &[]u8): PacketLineRef ! PacketLineError;
export fn streaming(data: &[]u8): Stream ! PacketLineError;
export fn allAtOnce(data: &[]u8): PacketLineRef ! PacketLineError;
export fn countLines(data: &[]u8): usize ! PacketLineError;
export fn decodeAll(alloc: std.mem.Allocator, data: &[]u8): []PacketLineRef ! PacketLineError;
export class SliceDecoder {
    input: &[]u8,
    pos: usize,
    fn init(data: &[]u8): SliceDecoder;
    fn remaining(): &[]u8;
    fn consumed(): usize;
    fn isEmpty(): bool;
    fn reset(_: auto);
    fn peek(): PacketLineRef? ! PacketLineError;
    fn next(_: auto): PacketLineRef? ! PacketLineError;
}

export fn u16ToHex(val: u16): [U16_HEX_BYTES]u8;
export class ByteBufferWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): ByteBufferWriter;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): ByteBufferWriter ! PacketLineError;
    fn deinit(_: auto);
    fn writeAll(_: auto, bytes: &[]u8): void ! PacketLineError;
    fn flush(_: auto): void ! PacketLineError;
    fn items(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn toOwnedSlice(_: auto): []u8 ! PacketLineError;
}

export class FixedBufferWriter {
    storage: []u8,
    pos: usize,
    fn init(buf: []u8): FixedBufferWriter;
    fn writeAll(_: auto, bytes: &[]u8): void ! PacketLineError;
    fn flush(_: auto): void ! PacketLineError;
    fn written(): &[]u8;
    fn remaining(): usize;
    fn reset(_: auto);
}

export fn responseEndToWrite(out: auto): usize ! PacketLineError;
export fn delimToWrite(out: auto): usize ! PacketLineError;
export fn flushToWrite(out: auto): usize ! PacketLineError;
export fn errorToWrite(msg: &[]u8, out: auto): usize ! PacketLineError;
export fn writeError(err_ref: ErrorRef, out: auto): usize ! PacketLineError;
export fn bandToWrite(kind: Channel, data: &[]u8, out: auto): usize ! PacketLineError;
export fn writeBand(band: BandRef, out: auto): usize ! PacketLineError;
export fn dataToWrite(data: &[]u8, out: auto): usize ! PacketLineError;
export fn writePacketLine(line: PacketLineRef, out: auto): usize ! PacketLineError;
export fn textToWrite(text: &[]u8, out: auto): usize ! PacketLineError;
export fn writeText(text: TextRef, out: auto): usize ! PacketLineError;
export fn flushToBuf(buf: []u8): &[]u8 ! PacketLineError;
export fn delimToBuf(buf: []u8): &[]u8 ! PacketLineError;
export fn responseEndToBuf(buf: []u8): &[]u8 ! PacketLineError;
export fn dataToBuf(data: &[]u8, buf: []u8): &[]u8 ! PacketLineError;
export fn textToBuf(text: &[]u8, buf: []u8): &[]u8 ! PacketLineError;
export fn errorToBuf(msg: &[]u8, buf: []u8): &[]u8 ! PacketLineError;
export fn bandToBuf(kind: Channel, data: &[]u8, buf: []u8): &[]u8 ! PacketLineError;
export fn packetLineToBuf(line: PacketLineRef, buf: []u8): &[]u8 ! PacketLineError;
export fn Writer(comptime Inner: type): type;
export class ByteWriter {
    inner: Writer(ByteBufferWriter),
    fn init(alloc: std.mem.Allocator): ByteWriter;
    fn deinit(_: auto);
    fn enableBinaryMode(_: auto);
    fn enableTextMode(_: auto);
    fn write(_: auto, buf: &[]u8): usize ! PacketLineError;
    fn writeAll(_: auto, buf: &[]u8): void ! PacketLineError;
    fn writeFlush(_: auto): usize ! PacketLineError;
    fn writeDelim(_: auto): usize ! PacketLineError;
    fn writeResponseEnd(_: auto): usize ! PacketLineError;
    fn writeErrorLine(_: auto, msg: &[]u8): usize ! PacketLineError;
    fn writeBandData(_: auto, kind: Channel, data: &[]u8): usize ! PacketLineError;
    fn bytes(): &[]u8;
    fn toOwnedSlice(_: auto): []u8 ! PacketLineError;
}

export enum ProgressAction {
    Continue,
    Break
}

export class ErrLineMessage {
    alloc: std.mem.Allocator,
    data: []u8,
    fn init(alloc: std.mem.Allocator, msg: &[]u8): ErrLineMessage ! PacketLineError;
    fn asSlice(): &[]u8;
    fn deinit(_: auto);
}

export class SliceReader {
    data: &[]u8,
    pos: usize,
    fn init(input: &[]u8): SliceReader;
    fn read(_: auto, dest: []u8): usize ! PacketLineError;
    fn readExact(_: auto, dest: []u8): void ! PacketLineError;
    fn remaining(): &[]u8;
    fn position(): usize;
    fn isEof(): bool;
    fn rewind(_: auto);
}

export fn StreamingPeekableIter(comptime R: type): type;
export fn WithSidebands(comptime R: type): type;
export class SidebandCollector {
    alloc: std.mem.Allocator,
    progress_lines: std.ArrayListUnmanaged([]u8),
    error_lines: std.ArrayListUnmanaged([]u8),
    abort_on_error: bool,
    fn init(alloc: std.mem.Allocator, abort_on_err: bool): SidebandCollector;
    fn deinit(_: auto);
    fn progressMessages(): &[][]u8;
    fn errorMessages(): &[][]u8;
    fn onProgress(ctx: (&mut anyopaque)?, is_error: bool, text: &[]u8): ProgressAction;
}


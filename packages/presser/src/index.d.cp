// Type definitions for CP

export enum LayoutError {
    InvalidAlignment,
    SizeOverflow
}

export class Layout {
    size: usize,
    alignment: usize,
    fn fromSizeAlign(size: usize, alignment: usize): Layout?;
    fn ofType(comptime T: type): Layout;
    fn forSlice(comptime T: type, count: usize): Layout?;
    fn forBytes(len: usize): Layout?;
    fn alignTo(newAlign: usize): Layout?;
    fn paddingNeededFor(alignment: usize): usize;
    fn padToAlign(): Layout;
    fn repeat(n: usize): LayoutRepeatResult?;
    fn extend(next: Layout): LayoutExtendResult?;
    fn equals(other: Layout): bool;
}

export class LayoutRepeatResult {
    layout: Layout,
    stride: usize,
}

export class LayoutExtendResult {
    layout: Layout,
    offset: usize,
}

export enum CopyError {
    OutOfMemory,
    OffsetOutOfBounds,
    InvalidLayout
}

export class CopyRecord {
    copyStartOffset: usize,
    copyEndOffset: usize,
    copyEndOffsetPadded: usize,
    fn init(start: usize, end: usize, endPadded: usize): CopyRecord;
    fn copiedBytes(): usize;
    fn paddedBytes(): usize;
    fn trailingPadding(): usize;
    fn equals(other: CopyRecord): bool;
}

export class CopyOutcome {
    record: CopyRecord,
    err: CopyError?,
    fn ok(record: CopyRecord): CopyOutcome;
    fn fail(e: CopyError): CopyOutcome;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): CopyRecord;
}

export class PackedCopyOutcome {
    record: CopyRecord?,
    err: CopyError?,
    fn ok(record: CopyRecord?): PackedCopyOutcome;
    fn fail(e: CopyError): PackedCopyOutcome;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class IterCopyOutcome {
    records: &[]CopyRecord,
    err: CopyError?,
    allocator: std.mem.Allocator?,
    fn ok(records: &[]CopyRecord, allocator: std.mem.Allocator): IterCopyOutcome;
    fn fail(e: CopyError): IterCopyOutcome;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export fn isPowerOfTwo(n: usize): bool;
export fn checkedNextPowerOfTwo(n: usize): usize?;
export fn checkedAdd(a: usize, b: usize): usize?;
export fn checkedMul(a: usize, b: usize): usize?;
export fn alignOffsetUpTo(ptr: usize, offset: usize, alignment: usize): usize?;
export class Slab {
    ptr: [*]u8!,
    len: usize,
    fn fromRawParts(ptr: [*]u8!, byteSize: usize): Slab;
    fn fromSlice(buf: []u8): Slab;
    fn fromBorrowed(borrowed: BorrowedRawAllocation): Slab;
    fn basePtr(): [*]&u8!;
    fn basePtrMut(_: auto): [*]u8!;
    fn baseAddr(): usize;
    fn size(): usize;
    fn isEmpty(): bool;
    fn asMaybeUninitBytes(): &[]u8;
    fn asMaybeUninitBytesMut(_: auto): []u8;
    fn assumeInitializedAsBytes(): &[]u8;
    fn assumeInitializedAsBytesMut(_: auto): []u8;
    fn assumeRangeInitializedAsBytes(start: usize, end: usize): (&[]u8)?;
    fn assumeRangeInitializedAsBytesMut(_: auto, start: usize, end: usize): ([]u8)?;
    fn assumeRecordInitializedAsBytes(record: CopyRecord): (&[]u8)?;
    fn subslab(start: usize, end: usize): Slab?;
    fn fillByte(_: auto, value: u8);
    fn zeroFill(_: auto);
}

export class RawAllocation {
    basePtr: [*]u8!,
    size: usize,
    fn fromRawParts(basePtr: [*]u8!, size: usize): RawAllocation;
    fn fromSlice(buf: []u8): RawAllocation;
    fn borrowAsSlab(_: auto): BorrowedRawAllocation;
    fn baseAddr(): usize;
    fn endAddr(): usize;
    fn isEmpty(): bool;
}

export class BorrowedRawAllocation {
    basePtr: [*]u8!,
    size: usize,
    fn asSlab(): Slab;
    fn basePtrConst(): [*]&u8!;
    fn basePtrMut(_: auto): [*]u8!;
    fn getSize(): usize;
    fn assumeInitializedAsBytes(): &[]u8;
    fn assumeInitializedAsBytesMut(_: auto): []u8;
    fn assumeRangeInitializedAsBytes(start: usize, end: usize): (&[]u8)?;
    fn assumeRangeInitializedAsBytesMut(_: auto, start: usize, end: usize): ([]u8)?;
}

export fn computeOffsets(dst: Slab, startOffset: usize, tLayout: Layout, minAlignment: usize): CopyOutcome;
export fn copyToOffset(comptime T: type, src: &T, dst: &mut Slab, startOffset: usize): CopyOutcome;
export fn copyToOffsetWithAlign(comptime T: type, src: &T, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;
export fn copyFromSliceToOffset(comptime T: type, src: &[]T, dst: &mut Slab, startOffset: usize): CopyOutcome;
export fn copyFromSliceToOffsetWithAlign(comptime T: type, src: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;
export fn copyBytesToOffset(src: &[]u8, dst: &mut Slab, startOffset: usize): CopyOutcome;
export fn copyBytesToOffsetWithAlign(src: &[]u8, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;
export fn copyFromIterToOffsetWithAlign(comptime T: type, items: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize, allocator: std.mem.Allocator): IterCopyOutcome;
export fn copyFromIterToOffsetWithAlignPacked(comptime T: type, items: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize): PackedCopyOutcome;
export fn copyIntoMaybeUninitSlice(comptime T: type, src: &[]T, dst: []T): ([]T)?;
export fn cloneIntoMaybeUninitSlice(comptime T: type, src: &[]T, dst: []T, cloneFn: &(T) => T): ([]T)?;
export fn maybeUninitSliceFromVec(comptime T: type, vec: &mut std.ArrayListUnmanaged(T), length: usize): ([]T)?;
export fn readBackValue(comptime T: type, slab: Slab, offset: usize): T?;
export fn readBackSlice(comptime T: type, slab: Slab, offset: usize, dst: []T): bool;
export class SlabCursor {
    slab: Slab,
    cursor: usize,
    fn init(slab: Slab): SlabCursor;
    fn initAt(slab: Slab, initialOffset: usize): SlabCursor;
    fn offset(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
    fn alignTo(_: auto, alignment: usize): bool;
    fn pushValue(_: auto, comptime T: type, src: &T): CopyOutcome;
    fn pushValueWithAlign(_: auto, comptime T: type, src: &T, minAlignment: usize): CopyOutcome;
    fn pushSlice(_: auto, comptime T: type, src: &[]T): CopyOutcome;
    fn pushSliceWithAlign(_: auto, comptime T: type, src: &[]T, minAlignment: usize): CopyOutcome;
    fn pushBytes(_: auto, src: &[]u8): CopyOutcome;
    fn writtenBytes(): &[]u8;
}


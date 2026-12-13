// Type definitions for CP

export enum Dtype {
    BOOL,
    F4,
    F6_E2M3,
    F6_E3M2,
    U8,
    I8,
    F8_E5M2,
    F8_E4M3,
    F8_E8M0,
    F8_E4M3FNUZ,
    F8_E5M2FNUZ,
    I16,
    U16,
    F16,
    BF16,
    I32,
    U32,
    F32,
    C64,
    F64,
    I64,
    U64
}

export fn dtypeBitsize(dtype: Dtype): usize;
export fn dtypeSize(dtype: Dtype): usize;
export fn dtypeName(dtype: Dtype): &[]u8;
export fn parseDtype(s: &[]u8): Dtype?;
export fn dtypeAlignmentRank(dtype: Dtype): u8;
export enum SliceBoundKind {
    Unbounded,
    Included,
    Excluded
}

export class SliceBound {
    kind: SliceBoundKind,
    value: usize,
    fn unbounded(): SliceBound;
    fn included(v: usize): SliceBound;
    fn excluded(v: usize): SliceBound;
}

export enum TensorIndexerKind {
    Select,
    Narrow
}

export class TensorIndexer {
    kind: TensorIndexerKind,
    select_index: usize,
    left: SliceBound,
    right: SliceBound,
    step: usize,
    fn select(index: usize): TensorIndexer;
    fn range(start: usize, stop: usize): TensorIndexer;
    fn rangeInclusive(start: usize, stop: usize): TensorIndexer;
    fn rangeFrom(start: usize): TensorIndexer;
    fn rangeTo(stop: usize): TensorIndexer;
    fn rangeFull(): TensorIndexer;
    fn narrow(left: SliceBound, right: SliceBound, step: usize): TensorIndexer;
}

export class ByteRange {
    start: usize,
    stop: usize,
}

export class SliceResult {
    allocator: std.mem.Allocator,
    ranges: []ByteRange,
    newshape: []usize,
    fn deinit(_: auto);
}

export fn sliceByteRanges(allocator: std.mem.Allocator, dtype: Dtype, shape: &[]usize, slices: &[]TensorIndexer): InvalidSlice ! SliceResult;
export class SliceIterator {
    allocator: std.mem.Allocator,
    data: &[]u8,
    ranges: []ByteRange,
    cursor: usize,
    shape: []usize,
    fn new(allocator: std.mem.Allocator, dtype: Dtype, shape: &[]usize, data: &[]u8, slices: &[]TensorIndexer): InvalidSlice ! SliceIterator;
    fn deinit(_: auto);
    fn next(_: auto): (&[]u8)?;
    fn remainingByteLen(): usize;
    fn newshape(): &[]usize;
    fn collectBytes(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export { MetadataEntry } from "./header.cp";
export class TensorInfo {
    name: []u8,
    dtype: Dtype,
    shape: []usize,
    offset_start: usize,
    offset_end: usize,
}

export class NamedTensor {
    name: &[]u8,
    view: TensorView,
}

export class TensorView {
    dtype: Dtype,
    shape: &[]usize,
    data: &[]u8,
    fn new(dtype: Dtype, shape: &[]usize, data: &[]u8): TensorView ! SafeTensorError;
    fn dataLen(): usize;
    fn slicedData(allocator: std.mem.Allocator, slices: &[]TensorIndexer): InvalidSlice ! SliceIterator;
}

export class Metadata {
    allocator: std.mem.Allocator,
    entries: []MetadataEntry,
    tensors: []TensorInfo,
    fn deinit(_: auto);
    fn validate(): usize ! SafeTensorError;
    fn info(name: &[]u8): TensorInfo?;
    fn dataLen(): usize;
    fn metadataEntries(): &[]MetadataEntry;
    fn metadataGet(key: &[]u8): (&[]u8)?;
    fn offsetKeys(allocator: std.mem.Allocator): ![]&[]u8;
}

export class MetadataReadResult {
    header_len: usize,
    metadata: Metadata,
}

export class SafeTensors {
    metadata: Metadata,
    data: &[]u8,
    fn readMetadata(allocator: std.mem.Allocator, buffer: &[]u8): MetadataReadResult ! SafeTensorError;
    fn deserialize(allocator: std.mem.Allocator, buffer: &[]u8): SafeTensors ! SafeTensorError;
    fn deinit(_: auto);
    fn tensor(tensor_name: &[]u8): TensorView ! SafeTensorError;
    fn len(): usize;
    fn isEmpty(): bool;
    fn names(allocator: std.mem.Allocator): ![]&[]u8;
    fn tensors(allocator: std.mem.Allocator): ![]NamedTensor;
}

export fn serialize(allocator: std.mem.Allocator, input_tensors: &[]NamedTensor, meta_entries: &[]MetadataEntry): []u8 ! SafeTensorError;
export fn serializeToFile(allocator: std.mem.Allocator, input_tensors: &[]NamedTensor, meta_entries: &[]MetadataEntry, path: &[]u8): void ! SafeTensorError;

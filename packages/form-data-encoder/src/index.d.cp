// Type definitions for CP

export error FormDataEncoderError { InvalidBoundary, OutOfMemory }

export fn createBoundary(seed: u64): [16]u8;
export fn createDefaultBoundary(allocator: std.mem.Allocator, seed: u64): ![]u8;
export fn escapeName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn normalizeValue(allocator: std.mem.Allocator, value: &[]u8): ![]u8;
export class ChunkIterator {
    data: &[]u8,
    offset: usize,
    max_chunk_size: usize,
    fn next(_: auto): (&[]u8)?;
}

export fn chunk(value: &[]u8): ChunkIterator;
export class FileLike {
    name: &[]u8,
    content_type: &[]u8,
    data: &[]u8,
    known_size: bool,
    explicit_size: usize?,
    fn byteSize(): usize?;
    fn effectiveType(): &[]u8;
}

export enum FormValueKind {
    Text,
    File
}

export class FormValue {
    kind: FormValueKind,
    text: &[]u8,
    file: FileLike,
    fn fromText(s: &[]u8): FormValue;
    fn fromFile(f: FileLike): FormValue;
}

export fn isFile(value: FormValue): bool;
export class FormEntry {
    name: &[]u8,
    value: FormValue,
}

export class FormData {
    items: std.ArrayListUnmanaged(FormEntry),
    fn init(): FormData;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn appendFile(_: auto, allocator: std.mem.Allocator, name: &[]u8, file: FileLike): !void;
    fn set(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn setFile(_: auto, allocator: std.mem.Allocator, name: &[]u8, file: FileLike): !void;
    fn deleteAll(_: auto, name: &[]u8);
    fn entries(): &[]FormEntry;
    fn getAll(allocator: std.mem.Allocator, name: &[]u8): ![]FormValue;
}

export fn isFormData(form: FormData?): bool;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export class EncoderHeaders {
    content_type: &[]u8,
    content_length: (&[]u8)?,
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
}

export class EncoderOptions {
    boundary: (&[]u8)?,
    enableAdditionalHeaders: bool,
    seed: u64,
}

export class FormDataEncoder {
    boundary: []u8,
    contentType: []u8,
    contentLength: ([]u8)?,
    headers: EncoderHeaders,
    footer: []u8,
    options: EncoderOptions,
    form_entries: []FormEntry,
    fn init(allocator: std.mem.Allocator, form: FormData, options: EncoderOptions): !FormDataEncoder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getFieldHeader(allocator: std.mem.Allocator, name: &[]u8, value: FormValue, normalized_text_len: usize): ![]u8;
    fn computeContentLength(allocator: std.mem.Allocator): !usize?;
    fn encodeAll(allocator: std.mem.Allocator): ![]u8;
    fn values(allocator: std.mem.Allocator): ![][]u8;
    fn encode(allocator: std.mem.Allocator): ![][]u8;
}

export fn freeChunks(allocator: std.mem.Allocator, chunks: [][]u8);

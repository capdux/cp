// Type definitions for CP

export error SourceMapError { InvalidMapping, InvalidVlq, NoFileStarted, NonMonotonicMapping, EmptyComposeInput, UnimplementedLookupBias, InvalidJson, OutOfMemory }

export enum LookupBias {
    GreatestLowerBound = 1,
    LeastUpperBound = 2
}

export fn lookupBiasToString(bias: LookupBias): &[]u8;
export class GeneratedPosition {
    line: i32?,
    column: i32?,
    bias: LookupBias?,
}

export class OriginalPosition {
    source: (&[]u8)?,
    name: (&[]u8)?,
    line: i32?,
    column: i32?,
    fn isEmpty(): bool;
}

export class GeneratedOffset {
    lines: i32,
    columns: i32,
}

export class Mapping {
    generated_line: i32,
    generated_column: i32,
    source: (&[]u8)?,
    name: (&[]u8)?,
    original_line: i32?,
    original_column: i32?,
}

export class FunctionMap {
    names: &[]&[]u8,
    mappings: &[]u8,
}

export class GeneratorFlags {
    add_to_ignore_list: bool,
}

export class ToMapOptions {
    exclude_source: bool,
}

export class BasicSourceMap {
    version: u8,
    file: (&[]u8)?,
    source_root: (&[]u8)?,
    sources: &[]&[]u8,
    sources_content: (&[](&[]u8)?)?,
    names: &[]&[]u8,
    mappings: &[]u8,
    x_facebook_sources: (&[]FunctionMap?)?,
    x_google_ignore_list: (&[]usize)?,
}

export class IndexMapSection {
    offset: GeneratedOffset,
    map: BasicSourceMap,
}

export class IndexSourceMap {
    version: u8,
    file: (&[]u8)?,
    sections: &[]IndexMapSection,
}

export enum SourceMapKind {
    Basic,
    Indexed
}

export class MixedSourceMap {
    kind: SourceMapKind,
    basic: BasicSourceMap?,
    indexed: IndexSourceMap?,
    fn fromBasic(map: BasicSourceMap): MixedSourceMap;
    fn fromIndexed(map: IndexSourceMap): MixedSourceMap;
}

export class RawMappingTuple {
    generated_line: i32,
    generated_column: i32,
    source_line: i32?,
    source_column: i32?,
    name: (&[]u8)?,
    fn simple(gen_line: i32, gen_col: i32): RawMappingTuple;
    fn source(gen_line: i32, gen_col: i32, src_line: i32, src_col: i32): RawMappingTuple;
    fn named(gen_line: i32, gen_col: i32, src_line: i32, src_col: i32, name: &[]u8): RawMappingTuple;
}

export class ModuleSourceInput {
    path: &[]u8,
    code: &[]u8,
    map: &[]RawMappingTuple,
    function_map: FunctionMap?,
    is_ignored: bool,
}

export fn subtractOffsetFromPosition(pos: GeneratedPosition, offset: GeneratedOffset): GeneratedPosition;
export fn addOffsetToPosition(pos: GeneratedPosition, offset: GeneratedOffset): GeneratedPosition;
export fn normalizeSourcePath(allocator: std.mem.Allocator, source_input: &[]u8, source_root: (&[]u8)?): ![]u8;
export fn compareNullableStrings(a: (&[]u8)?, b: (&[]u8)?): i32;
export fn greatestLowerBoundSection(offsets: &[]GeneratedOffset, line0: i32, col0: i32): usize?;
export fn encodeVlqInto(value: i32, out: []u8, start_pos: usize): usize;
export class VlqDecodeResult {
    value: i32,
    next_index: usize,
}

export fn decodeVlqAt(mappings: &[]u8, index: usize): !VlqDecodeResult;
export class B64Builder {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    has_segment: bool,
    fn init(allocator: std.mem.Allocator): B64Builder;
    fn deinit(_: auto);
    fn markLines(_: auto, n: usize): !void;
    fn startSegment(_: auto, column: i32): !void;
    fn append(_: auto, value: i32): !void;
    fn asSlice(): &[]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn len(): usize;
    fn reset(_: auto);
}

export class IndexedSet {
    allocator: std.mem.Allocator,
    map: std.StringHashMap(usize),
    list: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator): IndexedSet;
    fn deinit(_: auto);
    fn indexFor(_: auto, item: &[]u8): !usize;
    fn items(): &[]&[]u8;
    fn count(): usize;
}

export class Generator {
    allocator: std.mem.Allocator,
    builder: B64Builder,
    last: GeneratorLast,
    names: IndexedSet,
    source: i32,
    sources: std.ArrayList([]const u8),
    sources_content: std.ArrayList(([]const u8)?),
    x_facebook_sources: std.ArrayList(FunctionMap?),
    x_google_ignore_list: std.ArrayList(usize),
    fn init(allocator: std.mem.Allocator): Generator;
    fn deinit(_: auto);
    fn startFile(_: auto, file: &[]u8, code: (&[]u8)?, function_map: FunctionMap?, flags: GeneratorFlags): !void;
    fn endFile(_: auto);
    fn addSimpleMapping(_: auto, generated_line: i32, generated_column: i32): !void;
    fn addSourceMapping(_: auto, generated_line: i32, generated_column: i32, source_line: i32, source_column: i32): !void;
    fn addNamedSourceMapping(_: auto, generated_line: i32, generated_column: i32, source_line: i32, source_column: i32, name: &[]u8): !void;
    fn hasSourcesMetadata(): bool;
    fn toMap(allocator: std.mem.Allocator, file: (&[]u8)?, options: ToMapOptions): !BasicSourceMap;
    fn toString(allocator: std.mem.Allocator, file: (&[]u8)?, options: ToMapOptions): ![]u8;
}

export fn appendJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class StringMeasure {
    line_breaks: i32,
    last_line_columns: i32,
}

export fn measureString(str: &[]u8): StringMeasure;
export fn createIndexMap(file: (&[]u8)?, sections: &[]IndexMapSection): IndexSourceMap;
export class BundleBuilder {
    allocator: std.mem.Allocator,
    file: (&[]u8)?,
    sections: std.ArrayList(IndexMapSection),
    line: i32,
    column: i32,
    code: std.ArrayList(u8),
    after_mapped_content: bool,
    fn init(allocator: std.mem.Allocator, file: (&[]u8)?): BundleBuilder;
    fn deinit(_: auto);
    fn pushMapSection(_: auto, map: BasicSourceMap): !void;
    fn endMappedContent(_: auto): !void;
    fn append(_: auto, code: &[]u8, map: BasicSourceMap?): !void;
    fn getMap(_: auto, allocator: std.mem.Allocator): !IndexSourceMap;
    fn getCode(): &[]u8;
}

export class LineIndexedPosition {
    line1_based: i32,
    column0_based: i32,
}

export class LineIndexedMappings {
    allocator: std.mem.Allocator,
    mappings: &[]u8,
    line_byte_offset: []usize,
    src_line_at_start: []i32,
    src_col_at_start: []i32,
    line_count: usize,
    fn init(allocator: std.mem.Allocator, mappings: &[]u8): !LineIndexedMappings;
    fn deinit(_: auto);
    fn originalPositionFor(generated_line1: i32, generated_col0: i32): !LineIndexedPosition?;
}

export class MappingsConsumer {
    allocator: std.mem.Allocator,
    source_map: BasicSourceMap,
    decoded_mappings: std.ArrayList(Mapping),
    line_starts: std.ArrayList(usize),
    normalized_sources: std.ArrayList([]u8),
    is_decoded: bool,
    is_normalized: bool,
    fn init(allocator: std.mem.Allocator, source_map: BasicSourceMap): MappingsConsumer;
    fn deinit(_: auto);
    fn normalizeAndCacheSources(_: auto): !&[][]u8;
    fn decodeAndCacheMappings(_: auto): !&[]Mapping;
    fn originalPositionFor(_: auto, pos: GeneratedPosition): !OriginalPosition;
    fn generatedMappings(_: auto): !&[]Mapping;
    fn sourceContentFor(_: auto, source: &[]u8): !(&[]u8)?;
}

export class SectionsConsumer {
    allocator: std.mem.Allocator,
    source_map: IndexSourceMap,
    offsets: std.ArrayList(GeneratedOffset),
    consumers: std.ArrayList(MappingsConsumer),
    flattened: std.ArrayList(Mapping),
    is_flattened: bool,
    fn init(allocator: std.mem.Allocator, source_map: IndexSourceMap): !SectionsConsumer;
    fn deinit(_: auto);
    fn originalPositionFor(_: auto, pos: GeneratedPosition): !OriginalPosition;
    fn generatedMappings(_: auto): !&[]Mapping;
    fn sourceContentFor(_: auto, source: &[]u8): !(&[]u8)?;
}

export class Consumer {
    kind: SourceMapKind,
    mappings_consumer: MappingsConsumer?,
    sections_consumer: SectionsConsumer?,
    file: (&[]u8)?,
    fn init(allocator: std.mem.Allocator, map: MixedSourceMap): !Consumer;
    fn deinit(_: auto);
    fn originalPositionFor(_: auto, pos: GeneratedPosition): !OriginalPosition;
    fn generatedMappings(_: auto): !&[]Mapping;
    fn sourceContentFor(_: auto, source: &[]u8): !(&[]u8)?;
}

export fn createConsumer(allocator: std.mem.Allocator, map: MixedSourceMap): !Consumer;
export fn composeSourceMaps(allocator: std.mem.Allocator, maps: &[]MixedSourceMap): !BasicSourceMap;
export fn countLines(code: &[]u8): i32;
export fn addMappingsForFile(generator: &mut Generator, mappings: &[]RawMappingTuple, module: ModuleSourceInput, carry_over: i32): !void;
export fn fromRawMappings(allocator: std.mem.Allocator, modules: &[]ModuleSourceInput, offset_lines: i32): !Generator;
export fn fromRawMappingsIndexed(allocator: std.mem.Allocator, modules: &[]ModuleSourceInput, offset_lines: i32, file: (&[]u8)?, options: ToMapOptions): !IndexSourceMap;
export fn vlqMapFromTuples(allocator: std.mem.Allocator, tuples: &[]RawMappingTuple, file_path: &[]u8, code: (&[]u8)?): !BasicSourceMap;
export fn decodeVlqMap(allocator: std.mem.Allocator, map: BasicSourceMap): ![]RawMappingTuple;
export fn generateFunctionMap(allocator: std.mem.Allocator, code: &[]u8): !FunctionMap;
export fn serializeBasicSourceMapJson(allocator: std.mem.Allocator, map: BasicSourceMap): ![]u8;
export fn parseBasicSourceMapJson(allocator: std.mem.Allocator, json_text: &[]u8): !BasicSourceMap;

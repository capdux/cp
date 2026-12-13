// Type definitions for CP

export class GoogleIgnoreListConsumer {
    allocator: std.mem.Allocator,
    source_map: MixedSourceMap,
    ignored_set: std.StringHashMap(bool),
    owned_keys: std.ArrayList([]u8),
    built: bool,
    fn init(allocator: std.mem.Allocator, source_map: MixedSourceMap): GoogleIgnoreListConsumer;
    fn deinit(_: auto);
    fn ingestBasicMap(_: auto, map: BasicSourceMap): !void;
    fn ensureBuilt(_: auto): !void;
    fn isIgnored(_: auto, source: (&[]u8)?): !bool;
    fn toArray(_: auto, allocator: std.mem.Allocator, sources: &[]&[]u8): ![]usize;
    fn ignoredCount(_: auto): !usize;
}

export class FunctionMappingEntry {
    line: i32,
    column: i32,
    name: &[]u8,
}

export fn compareFunctionPositions(a_line: i32, a_col: i32, b_line: i32, b_col: i32): i32;
export fn findEnclosingMapping(mappings: &[]FunctionMappingEntry, target_line: i32, target_col: i32): FunctionMappingEntry?;
export fn decodeFunctionMap(allocator: std.mem.Allocator, function_map: FunctionMap): ![]FunctionMappingEntry;
export class SourceMetadataMapConsumer {
    allocator: std.mem.Allocator,
    source_map: MixedSourceMap,
    metadata_by_source: std.StringHashMap(FunctionMap),
    decoded_cache: std.StringHashMap([]FunctionMappingEntry),
    owned_keys: std.ArrayList([]u8),
    owned_slices: std.ArrayList([]FunctionMappingEntry),
    built: bool,
    fn init(allocator: std.mem.Allocator, source_map: MixedSourceMap): SourceMetadataMapConsumer;
    fn deinit(_: auto);
    fn ingestBasicMap(_: auto, map: BasicSourceMap): !void;
    fn ensureBuilt(_: auto): !void;
    fn getFunctionMappings(_: auto, source: &[]u8): !(&[]FunctionMappingEntry)?;
    fn functionNameFor(_: auto, source: (&[]u8)?, line: i32?, column: i32?): !(&[]u8)?;
    fn toArray(_: auto, allocator: std.mem.Allocator, sources: &[]&[]u8): ![]FunctionMap?;
}

export error HeapSnapshotError { InvalidRecordOffset, InvalidBufferSize, FieldNotFound, IndexOutOfRange, TypeMismatch, OutOfMemory }

export class ChromeHeapSnapshotStringTable {
    allocator: std.mem.Allocator,
    strings: std.ArrayList([]const u8),
    index_cache: std.StringHashMap(usize),
    fn init(allocator: std.mem.Allocator, initial: &[]&[]u8): !ChromeHeapSnapshotStringTable;
    fn deinit(_: auto);
    fn add(_: auto, value: &[]u8): !usize;
    fn get(index: usize): !&[]u8;
    fn len(): usize;
    fn items(): &[]&[]u8;
}

export enum HeapFieldKind {
    Number,
    StringRef,
    EnumValue
}

export class HeapFieldSpec {
    name: &[]u8,
    kind: HeapFieldKind,
    enum_values: &[]&[]u8,
}

export class ChromeHeapSnapshotRecordAccessor {
    buffer: []i64,
    fields: &[]HeapFieldSpec,
    string_table: &mut ChromeHeapSnapshotStringTable,
    position: usize,
    fn init(buffer: []i64, fields: &[]HeapFieldSpec, string_table: &mut ChromeHeapSnapshotStringTable, position: usize): !ChromeHeapSnapshotRecordAccessor;
    fn findField(field_name: &[]u8): !usize;
    fn getNumber(field_name: &[]u8): !i64;
    fn setNumber(_: auto, field_name: &[]u8, value: i64): !void;
    fn getString(field_name: &[]u8): !&[]u8;
    fn setString(_: auto, field_name: &[]u8, value: &[]u8): !void;
}

export class ChromeHeapSnapshotRecordIterator {
    buffer: []i64,
    fields: &[]HeapFieldSpec,
    string_table: &mut ChromeHeapSnapshotStringTable,
    position: usize,
    fn init(buffer: []i64, fields: &[]HeapFieldSpec, string_table: &mut ChromeHeapSnapshotStringTable): !ChromeHeapSnapshotRecordIterator;
    fn next(_: auto): !ChromeHeapSnapshotRecordAccessor?;
    fn count(): usize;
    fn reset(_: auto);
}

export class ChromeHeapSnapshotProcessor {
    string_table: ChromeHeapSnapshotStringTable,
    trace_function_infos_buf: []i64,
    locations_buf: []i64,
    nodes_buf: []i64,
    edges_buf: []i64,
    fn init(allocator: std.mem.Allocator, strings: &[]&[]u8, trace_function_infos_buf: []i64, locations_buf: []i64, nodes_buf: []i64, edges_buf: []i64): !ChromeHeapSnapshotProcessor;
    fn deinit(_: auto);
    fn traceFunctionInfos(_: auto): !ChromeHeapSnapshotRecordIterator;
    fn locations(_: auto): !ChromeHeapSnapshotRecordIterator;
    fn nodes(_: auto): !ChromeHeapSnapshotRecordIterator;
    fn edges(_: auto): !ChromeHeapSnapshotRecordIterator;
}

export error SymbolicationError { InvalidTraceFormat, FileNotFound, InvalidArguments, OutOfMemory }

export enum NameSource {
    FunctionNames,
    IdentifierNames
}

export class SymbolicationOptions {
    input_line_start: i32,
    input_column_start: i32,
    output_line_start: i32,
    output_column_start: i32,
    name_source: NameSource,
}

export class ModuleIds {
    segment_id: u32,
    local_id: u32?,
}

export class OriginalPositionDetails {
    source: (&[]u8)?,
    line: i32?,
    column: i32?,
    name: (&[]u8)?,
    function_name: (&[]u8)?,
    is_ignored: bool,
}

export class AttributionLocation {
    filename: (&[]u8)?,
    line: i32?,
    column: i32?,
    virtual_offset: i32?,
    bytecode_size: i32?,
}

export class ResolvedAttribution {
    file: (&[]u8)?,
    line: i32?,
    column: i32?,
}

export fn parseSingleMapFileName(file_name: &[]u8): ModuleIds;
export class SymbolicationContext {
    allocator: std.mem.Allocator,
    options: SymbolicationOptions,
    consumer: Consumer,
    metadata_consumer: SourceMetadataMapConsumer,
    ignore_list_consumer: GoogleIgnoreListConsumer,
    fn init(allocator: std.mem.Allocator, source_map: MixedSourceMap, options: SymbolicationOptions): !SymbolicationContext;
    fn deinit(_: auto);
    fn getOriginalPositionDetailsFor(_: auto, line_number: i32?, column_number: i32?, _module_ids: ModuleIds?): !OriginalPositionDetails;
    fn getOriginalPositionFor(_: auto, line_number: i32?, column_number: i32?, module_ids: ModuleIds?): !OriginalPositionDetails;
    fn symbolicateLine(_: auto, allocator: std.mem.Allocator, line_text: &[]u8): ![]u8;
    fn symbolicate(_: auto, allocator: std.mem.Allocator, stack_trace: &[]u8): ![]u8;
    fn symbolicateProfilerMapContent(_: auto, allocator: std.mem.Allocator, content: &[]u8): ![]u8;
    fn symbolicateProfilerMap(_: auto, allocator: std.mem.Allocator, map_file: &[]u8): ![]u8;
    fn symbolicateAttribution(_: auto, loc: AttributionLocation): !ResolvedAttribution;
    fn symbolicateHeapSnapshot(_: auto, processor: &mut ChromeHeapSnapshotProcessor): !usize;
    fn symbolicateChromeTraceJson(_: auto, allocator: std.mem.Allocator, trace_json: &[]u8): ![]u8;
    fn symbolicateChromeTrace(_: auto, allocator: std.mem.Allocator, trace_file: &[]u8): !void;
}

export fn createContext(allocator: std.mem.Allocator, source_map: MixedSourceMap, options: SymbolicationOptions): !SymbolicationContext;
export class DirectorySymbolicationContext {
    allocator: std.mem.Allocator,
    root_dir: &[]u8,
    options: SymbolicationOptions,
    contexts: std.StringHashMap(SymbolicationContext),
    owned_keys: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, root_dir: &[]u8, options: SymbolicationOptions): DirectorySymbolicationContext;
    fn deinit(_: auto);
    fn registerMap(_: auto, bundle_name: &[]u8, source_map: MixedSourceMap): !void;
    fn getOriginalPositionFor(_: auto, bundle_name: &[]u8, line_number: i32?, column_number: i32?): !OriginalPositionDetails;
    fn count(): usize;
}

export fn createDirectoryContext(allocator: std.mem.Allocator, root_dir: &[]u8, options: SymbolicationOptions): DirectorySymbolicationContext;
export enum SymbolicateMode {
    StackTrace,
    SinglePosition,
    Attribution,
    ProfilerMap,
    ChromeTrace,
    HeapSnapshot
}

export class SymbolicateCliArgs {
    map_path: (&[]u8)?,
    mode: SymbolicateMode,
    options: SymbolicationOptions,
    target_file: (&[]u8)?,
    line: i32?,
    column: i32?,
    module_filename: (&[]u8)?,
    hermes_crash: bool,
}

export fn parseCliArgs(argv: &[]&[]u8): !SymbolicateCliArgs;

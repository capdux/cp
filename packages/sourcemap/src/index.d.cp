// Type definitions for CP

export error SourceMapError { Utf8Error, BadJson, VlqLeftover, VlqNoValues, VlqOverflow, BadSegmentSize, BadSourceReference, BadNameReference, IncompatibleSourceMap, InvalidDataUrl, CannotFlatten, InvalidRamBundleMagic, InvalidRamBundleIndex, InvalidRamBundleEntry, NotARamBundle, InvalidRangeMappingIndex, InvalidBase64, OutOfMemory }

export fn errorMessage(err_val: SourceMapError): &[]u8;
export class DebugId {
    raw: [36]u8,
    fn parse(s: &[]u8): DebugId?;
    fn slice(): &[]u8;
    fn eql(other: DebugId): bool;
}

export fn decodeBase64Digit(b: u8): !u8;
export fn encodeVlq(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), num: i64): !void;
export fn encodeVlqSegment(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), values: &[]i64): !void;
export fn parseVlqSegmentInto(allocator: std.mem.Allocator, segment: &[]u8, dst: &mut std.ArrayList(i64)): !usize;
export fn parseVlqSegment(allocator: std.mem.Allocator, segment: &[]u8): ![]i64;
export fn parseUnsignedVlqList(allocator: std.mem.Allocator, input: &[]u8): ![]u32;
export fn encodeUnsignedVlqList(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), values: &[]u32): !void;
export fn stripJunkHeader(slice: &[]u8): &[]u8;
export fn isAbsPath(path: &[]u8): bool;
export fn findCommonPrefix(paths: &[]&[]u8): &[]u8;
export fn stripMatchingPrefix(source: &[]u8, prefixes: &[]&[]u8): &[]u8;
export fn joinSourceRoot(allocator: std.mem.Allocator, source_root: &[]u8, source: &[]u8): ![]u8;
export fn isJsIdentifierStart(b: u8): bool;
export fn isJsIdentifierContinue(b: u8): bool;
export fn extractJsIdentifier(line: &[]u8, col: usize): (&[]u8)?;
export fn compareLineCol(a_line: u32, a_col: u32, b_line: u32, b_col: u32): std.math.Order;
export fn resolveRelativeUrl(allocator: std.mem.Allocator, base_url: &[]u8, ref_url: &[]u8): !([]u8)?;
export class SourceView {
    source: []u8,
    line_starts: std.ArrayList(usize),
    fn init(allocator: std.mem.Allocator, src: &[]u8): !SourceView;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !SourceView;
    fn getSource(): &[]u8;
    fn lineCount(): usize;
    fn getLine(idx: u32): (&[]u8)?;
    fn getLineSlice(line: u32, col: u32): (&[]u8)?;
    fn getIdentifierAt(line: u32, col: u32): (&[]u8)?;
    fn getOriginalFunctionName(line: u32, col: u32): (&[]u8)?;
    fn getContextLines(allocator: std.mem.Allocator, line: u32, radius: u32): ![]&[]u8;
}

export class RawToken {
    dst_line: u32,
    dst_col: u32,
    src_line: u32,
    src_col: u32,
    src_id: u32,
    name_id: u32,
    is_range: bool,
    fn new(dst_line: u32, dst_col: u32, src_line: u32, src_col: u32, src_id: u32, name_id: u32, is_range: bool): RawToken;
    fn hasSource(): bool;
    fn hasName(): bool;
    fn eql(other: RawToken): bool;
}

export class Token {
    raw: RawToken,
    sm: &SourceMap,
    idx: usize,
    fn getDstLine(): u32;
    fn getDstCol(): u32;
    fn getSrcLine(): u32;
    fn getSrcCol(): u32;
    fn getSrcId(): u32;
    fn getNameId(): u32;
    fn isRange(): bool;
    fn hasName(): bool;
    fn getSource(): (&[]u8)?;
    fn getName(): (&[]u8)?;
    fn getSourceView(): (&SourceView)?;
    fn getOriginalFunctionName(): (&[]u8)?;
}

export class RewriteOptions {
    with_names: bool,
    with_source_contents: bool,
    strip_prefixes: &[]&[]u8,
    strip_common_prefix: bool,
    fn default(): RewriteOptions;
}

export class SourceMap {
    file: ([]u8)?,
    source_root: ([]u8)?,
    debug_id: DebugId?,
    tokens: std.ArrayList(RawToken),
    index: std.ArrayList(usize),
    names: std.ArrayList([]u8),
    sources: std.ArrayList([]u8),
    source_contents: std.ArrayList(([]u8)?),
    source_views: std.ArrayList(SourceView?),
    ignore_list: std.ArrayList(u32),
    fn init(): SourceMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getFile(): (&[]u8)?;
    fn setFile(_: auto, allocator: std.mem.Allocator, value: (&[]u8)?): !void;
    fn getSourceRoot(): (&[]u8)?;
    fn setSourceRoot(_: auto, allocator: std.mem.Allocator, value: (&[]u8)?): !void;
    fn getDebugId(): DebugId?;
    fn setDebugId(_: auto, id: DebugId?);
    fn getTokenCount(): usize;
    fn getSourceCount(): usize;
    fn getNameCount(): usize;
    fn getSource(idx: u32): (&[]u8)?;
    fn getName(idx: u32): (&[]u8)?;
    fn getSourceContents(idx: u32): (&[]u8)?;
    fn getSourceView(idx: u32): (&SourceView)?;
    fn setSourceContents(_: auto, allocator: std.mem.Allocator, idx: u32, content: (&[]u8)?): !void;
    fn isIgnoredSource(src_id: u32): bool;
    fn addToIgnoreList(_: auto, allocator: std.mem.Allocator, src_id: u32): !void;
    fn rebuildIndex(_: auto, allocator: std.mem.Allocator): !void;
    fn getToken(i: usize): Token?;
    fn lookupToken(line: u32, col: u32): Token?;
    fn adjustMappings(_: auto, allocator: std.mem.Allocator, adjustment: &SourceMap): !bool;
    fn rewrite(allocator: std.mem.Allocator, options: RewriteOptions): !SourceMap;
}

export class SourceMapSection {
    offset_line: u32,
    offset_col: u32,
    url: ([]u8)?,
    map: SourceMap?,
    fn new(offset_line: u32, offset_col: u32, url: ([]u8)?, map: SourceMap?): SourceMapSection;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getOffsetLine(): u32;
    fn getOffsetCol(): u32;
    fn getUrl(): (&[]u8)?;
    fn getSourceMap(): (&SourceMap)?;
}

export class SourceMapIndex {
    file: ([]u8)?,
    debug_id: DebugId?,
    sections: std.ArrayList(SourceMapSection),
    x_facebook_offsets: std.ArrayList(u32?),
    fn init(): SourceMapIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getFile(): (&[]u8)?;
    fn getSectionCount(): usize;
    fn getSection(idx: usize): (&SourceMapSection)?;
    fn isForRamBundle(): bool;
    fn lookupToken(line: u32, col: u32): Token?;
    fn flatten(allocator: std.mem.Allocator): !SourceMap;
}

export class HermesScopeOffset {
    line: u32,
    column: u32,
    name_index: u32,
}

export class HermesFunctionMap {
    names: std.ArrayList([]u8),
    mappings: std.ArrayList(HermesScopeOffset),
    fn init(): HermesFunctionMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lookupScope(src_line_zero_based: u32, src_col: u32): (&[]u8)?;
}

export class SourceMapHermes {
    sm: SourceMap,
    function_maps: std.ArrayList(HermesFunctionMap?),
    fn init(sm: SourceMap): SourceMapHermes;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lookupToken(line: u32, col: u32): Token?;
    fn getScopeForToken(tok: Token): (&[]u8)?;
    fn getOriginalFunctionName(bytecode_offset: u32): (&[]u8)?;
}

export union DecodedMap {
    regular: SourceMap,
    index: SourceMapIndex,
    hermes: SourceMapHermes,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lookupToken(line: u32, col: u32): Token?;
    fn getDebugId(): DebugId?;
}

export class SourceMapBuilder {
    file: ([]u8)?,
    source_root: ([]u8)?,
    debug_id: DebugId?,
    name_map: std.StringHashMap(u32),
    names: std.ArrayList([]u8),
    source_map: std.StringHashMap(u32),
    sources: std.ArrayList([]u8),
    source_contents: std.ArrayList(([]u8)?),
    ignore_list: std.ArrayList(u32),
    tokens: std.ArrayList(RawToken),
    fn init(allocator: std.mem.Allocator, file: (&[]u8)?): !SourceMapBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setDebugId(_: auto, debug_id: DebugId?);
    fn setFile(_: auto, allocator: std.mem.Allocator, value: (&[]u8)?): !void;
    fn getFile(): (&[]u8)?;
    fn setSourceRoot(_: auto, allocator: std.mem.Allocator, value: (&[]u8)?): !void;
    fn getSourceRoot(): (&[]u8)?;
    fn addSource(_: auto, allocator: std.mem.Allocator, src: &[]u8): !u32;
    fn getSource(src_id: u32): (&[]u8)?;
    fn setSourceContents(_: auto, allocator: std.mem.Allocator, src_id: u32, contents: (&[]u8)?): !void;
    fn addToIgnoreList(_: auto, allocator: std.mem.Allocator, src_id: u32): !void;
    fn addName(_: auto, allocator: std.mem.Allocator, name: &[]u8): !u32;
    fn getName(name_id: u32): (&[]u8)?;
    fn add(_: auto, allocator: std.mem.Allocator, dst_line: u32, dst_col: u32, src_line: u32, src_col: u32, source: (&[]u8)?, name: (&[]u8)?): !RawToken;
    fn addWithRange(_: auto, allocator: std.mem.Allocator, dst_line: u32, dst_col: u32, src_line: u32, src_col: u32, source: (&[]u8)?, name: (&[]u8)?, is_range: bool): !RawToken;
    fn addRaw(_: auto, allocator: std.mem.Allocator, dst_line: u32, dst_col: u32, src_line: u32, src_col: u32, src_id: u32, name_id: u32, is_range: bool): !RawToken;
    fn intoSourceMap(allocator: std.mem.Allocator): !SourceMap;
}

export fn decodeSlice(allocator: std.mem.Allocator, raw_slice: &[]u8): !DecodedMap;
export fn decodeRegularSlice(allocator: std.mem.Allocator, raw_slice: &[]u8): !SourceMap;
export fn decodeIndexSlice(allocator: std.mem.Allocator, raw_slice: &[]u8): !SourceMapIndex;
export fn decodeDataUrl(allocator: std.mem.Allocator, url: &[]u8): !DecodedMap;
export fn encodeSourceMap(allocator: std.mem.Allocator, sm: &SourceMap): ![]u8;
export fn encodeDataUrl(allocator: std.mem.Allocator, sm: &SourceMap): ![]u8;
export fn encodeSourceMapIndex(allocator: std.mem.Allocator, idx: &SourceMapIndex): ![]u8;
export fn serializeMappings(allocator: std.mem.Allocator, tokens: &[]RawToken): ![]u8;
export union SourceMapRef {
    regular: []u8,
    legacy: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getUrl(): &[]u8;
    fn isLegacy(): bool;
    fn resolve(allocator: std.mem.Allocator, minified_url: &[]u8): !([]u8)?;
    fn getEmbeddedSourceMap(allocator: std.mem.Allocator): !DecodedMap?;
}

export fn locateSourceMapReferenceSlice(allocator: std.mem.Allocator, slice: &[]u8): !SourceMapRef?;
export fn isSourceMapSlice(allocator: std.mem.Allocator, slice: &[]u8): bool;
export enum RamBundleType {
    indexed,
    file
}

export class RamBundleTocEntry {
    offset: u32,
    length: u32,
}

export class RamBundleModule {
    id: usize,
    data: &[]u8,
}

export fn isRamBundleSlice(slice: &[]u8): bool;
export class RamBundle {
    bundle_type: RamBundleType,
    data: &[]u8,
    module_count: usize,
    startup_code_size: usize,
    base_offset: usize,
    fn parseIndexed(slice: &[]u8): !RamBundle;
    fn getBundleType(): RamBundleType;
    fn getModuleCount(): usize;
    fn getStartupCode(): &[]u8;
    fn getTocEntry(id: usize): !RamBundleTocEntry;
    fn getModule(id: usize): !(&[]u8)?;
    fn listModules(allocator: std.mem.Allocator): ![]RamBundleModule;
    fn getModuleLine(id: usize, line_idx: u32): !(&[]u8)?;
}

export fn buildIndexedRamBundle(allocator: std.mem.Allocator, startup_code: &[]u8, modules: &[](&[]u8)?): ![]u8;
export class TokenIter {
    sm: &SourceMap,
    pos: usize,
    fn init(sm: &SourceMap): TokenIter;
    fn next(_: auto): Token?;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class LineTokenIter {
    sm: &SourceMap,
    target_line: u32,
    pos: usize,
    fn init(sm: &SourceMap, target_line: u32): LineTokenIter;
    fn next(_: auto): Token?;
}

export class SourceIter {
    sm: &SourceMap,
    pos: usize,
    fn init(sm: &SourceMap): SourceIter;
    fn next(_: auto): (&[]u8)?;
    fn len(): usize;
}

export class NameIter {
    sm: &SourceMap,
    pos: usize,
    fn init(sm: &SourceMap): NameIter;
    fn next(_: auto): (&[]u8)?;
    fn len(): usize;
}

export class SourceContentsIter {
    sm: &SourceMap,
    pos: usize,
    fn init(sm: &SourceMap): SourceContentsIter;
    fn next(_: auto): (&[]u8)??;
}

export class SectionIter {
    index_map: &SourceMapIndex,
    pos: usize,
    fn init(index_map: &SourceMapIndex): SectionIter;
    fn next(_: auto): (&SourceMapSection)?;
}

export class ReverseLookupIndex {
    sm: &SourceMap,
    sorted_indices: std.ArrayList(usize),
    fn build(allocator: std.mem.Allocator, sm: &SourceMap): !ReverseLookupIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lookupOriginal(src_id: u32, src_line: u32, src_col: u32): Token?;
    fn lookupBySourceName(source_name: &[]u8, src_line: u32, src_col: u32): Token?;
    fn allGeneratedForLine(allocator: std.mem.Allocator, src_id: u32, src_line: u32): ![]Token;
}

export class RawSectionOffset {
    line: u32,
    column: u32,
}

export enum SourceMapKind {
    regular,
    indexed,
    hermes,
    unknown
}

export class SourceMapSummary {
    kind: SourceMapKind,
    version: u32?,
    file: ([]u8)?,
    source_root: ([]u8)?,
    debug_id: DebugId?,
    source_count: usize,
    name_count: usize,
    section_count: usize,
    mappings_len: usize,
    has_sources_content: bool,
    has_ignore_list: bool,
    has_range_mappings: bool,
    has_facebook_offsets: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isValidV3(): bool;
}

export class ValidationReport {
    is_valid: bool,
    version_ok: bool,
    has_mappings_or_sections: bool,
    sources_content_length_matches: bool,
    ignore_list_in_bounds: bool,
    section_offsets_ordered: bool,
    fn valid(): ValidationReport;
}

export fn inspectSourceMapJson(allocator: std.mem.Allocator, raw_slice: &[]u8): !SourceMapSummary;
export fn validateSourceMapJson(allocator: std.mem.Allocator, raw_slice: &[]u8): ValidationReport;
export class StackFrame {
    line: u32,
    col: u32,
    minified_function: (&[]u8)?,
    fn new(line: u32, col: u32, minified_function: (&[]u8)?): StackFrame;
}

export class ResolvedFrame {
    source: ([]u8)?,
    src_line: u32,
    src_col: u32,
    function_name: ([]u8)?,
    is_ignored: bool,
    context_line: ([]u8)?,
    pre_context: std.ArrayList([]u8),
    post_context: std.ArrayList([]u8),
    debug_id: DebugId?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn symbolicateFrame(allocator: std.mem.Allocator, decoded: &DecodedMap, frame: StackFrame, context_radius: u32): !ResolvedFrame?;
export fn symbolicateTrace(allocator: std.mem.Allocator, decoded: &DecodedMap, frames: &[]StackFrame, context_radius: u32): ![]ResolvedFrame?;
export class BundleChunk {
    offset_line: u32,
    offset_col: u32,
    map: &SourceMap,
}

export fn mergeSourceMaps(allocator: std.mem.Allocator, output_file: (&[]u8)?, chunks: &[]BundleChunk): !SourceMap;
export fn stripSourceMapComments(allocator: std.mem.Allocator, js_source: &[]u8): ![]u8;
export fn appendInlineSourceMapComment(allocator: std.mem.Allocator, js_source: &[]u8, sm: &SourceMap): ![]u8;
export class SourceMapStats {
    token_count: usize,
    mapped_token_count: usize,
    named_token_count: usize,
    range_token_count: usize,
    source_count: usize,
    sources_with_content: usize,
    ignored_source_count: usize,
    name_count: usize,
    max_dst_line: u32,
    max_src_line: u32,
    fn compute(sm: &SourceMap): SourceMapStats;
    fn mappedRatio(): f64;
    fn contentCoverageRatio(): f64;
    fn isCompleteSourcesContent(): bool;
}

export class SourceMapDiff {
    sources_added: usize,
    sources_removed: usize,
    names_added: usize,
    names_removed: usize,
    token_count_delta: isize,
    identical_tokens: bool,
    fn compare(allocator: std.mem.Allocator, before: &SourceMap, after: &SourceMap): !SourceMapDiff;
    fn isIdentical(): bool;
}

export class RamBundleResolver {
    index_map: &SourceMapIndex,
    bundle: (&RamBundle)?,
    fn init(index_map: &SourceMapIndex, bundle: (&RamBundle)?): RamBundleResolver;
    fn moduleLineOffset(module_id: usize): u32?;
    fn lookupModuleToken(module_id: usize, line: u32, col: u32): Token?;
    fn getBundleLine(module_id: usize, line: u32): !(&[]u8)?;
    fn mappedModuleCount(): usize;
}

export fn filterIgnoredTokens(allocator: std.mem.Allocator, sm: &SourceMap): ![]RawToken;
export class LineSpan {
    min_line: u32,
    max_line: u32,
    token_count: usize,
}

export fn generatedSpanForSource(sm: &SourceMap, src_id: u32): LineSpan?;

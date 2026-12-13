// Type definitions for CP

export error CollapseError { InvalidData, InvalidUtf8, IoError, OutOfMemory, UnsupportedFormat }

export class CowStr {
    slice: &[]u8,
    owned: bool,
    fn borrowed(s: &[]u8): CowStr;
    fn fromOwned(s: []u8): CowStr;
    fn deinit(alloc: std.mem.Allocator);
}

export class LineReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): LineReader;
    fn readLineWithNewline(_: auto): (&[]u8)?;
    fn readLine(_: auto): (&[]u8)?;
    fn peekLine(): (&[]u8)?;
    fn remaining(): &[]u8;
    fn isEof(): bool;
    fn reset(_: auto);
}

export class OccurrenceEntry {
    key: &[]u8,
    count: u64,
}

export class Occurrences {
    alloc: std.mem.Allocator,
    map: std.StringHashMapUnmanaged(u64),
    nthreads: usize,
    fn init(alloc: std.mem.Allocator, nthreads: usize): Occurrences;
    fn deinit(_: auto);
    fn insert(_: auto, key: &[]u8, count: u64): !u64?;
    fn insertOrAdd(_: auto, key: &[]u8, count: u64): !void;
    fn get(key: &[]u8): u64?;
    fn len(): usize;
    fn isConcurrent(): bool;
    fn writeAndClear(_: auto, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn stripLineEnding(line: &[]u8): &[]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export fn trimAsciiStart(s: &[]u8): &[]u8;
export fn trimAsciiEnd(s: &[]u8): &[]u8;
export fn isBlank(s: &[]u8): bool;
export fn stripPrefix(s: &[]u8, prefix: &[]u8): (&[]u8)?;
export fn stripSuffix(s: &[]u8, suffix: &[]u8): (&[]u8)?;
export class SplitPair {
    left: &[]u8,
    right: &[]u8,
}

export fn splitOnce(s: &[]u8, sep: &[]u8): SplitPair?;
export fn rsplitOnce(s: &[]u8, sep: &[]u8): SplitPair?;
export fn splitOnceByte(s: &[]u8, ch: u8): SplitPair?;
export fn rsplitOnceByte(s: &[]u8, ch: u8): SplitPair?;
export fn parseU64(s: &[]u8): u64?;
export fn parseI64(s: &[]u8): i64?;
export fn parseUsize(s: &[]u8): usize?;
export fn parseF64(s: &[]u8): f64?;
export fn isRustHash(s: &[]u8): bool;
export fn isAsciiAlphanumeric(b: u8): bool;
export fn fixPartiallyDemangledRustSymbol(alloc: std.mem.Allocator, symbol: &[]u8): !CowStr;
export fn appendReplaced(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), input: &[]u8, needle: &[]u8, replacement: &[]u8): !void;
export fn replaceAllOwned(alloc: std.mem.Allocator, input: &[]u8, needle: &[]u8, replacement: &[]u8): ![]u8;
export fn readFileBytes(alloc: std.mem.Allocator, path: &[]u8, max_bytes: usize): ![]u8;
export fn writeFileBytes(path: &[]u8, data: &[]u8): !void;
export fn formatWithCommas(buf: []u8, value: u64): &[]u8;
export fn isVmlinux(s: &[]u8): bool;
export fn isKernel(s: &[]u8): bool;
export class DtraceOptions {
    includeoffset: bool,
    nthreads: usize,
    fn defaultOptions(): DtraceOptions;
}

export class DtraceFolder {
    alloc: std.mem.Allocator,
    cache_inlines: std.ArrayListUnmanaged([]u8),
    nstacks_per_job: usize,
    stack: std.ArrayListUnmanaged([]u8),
    stack_str_size: usize,
    opt: DtraceOptions,
    fn init(alloc: std.mem.Allocator): DtraceFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt_in: DtraceOptions): DtraceFolder;
    fn deinit(_: auto);
    fn uncpp(probe: &[]u8): &[]u8;
    fn removeOffset(line: &[]u8): RemoveOffsetResult;
    fn fixRustSymbol(frame: &[]u8): !CowStr;
    fn wouldEndStack(line: &[]u8): bool;
    fn isApplicable(input: &[]u8): bool?;
    fn onStackLine(_: auto, line: &[]u8): !void;
    fn onStackEnd(_: auto, count: u64, occurrences: &mut Occurrences): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class PerfOptions {
    annotate_jit: bool,
    annotate_kernel: bool,
    event_filter: (&[]u8)?,
    include_addrs: bool,
    include_pid: bool,
    include_tid: bool,
    nthreads: usize,
    skip_after: &[]&[]u8,
    fn defaultOptions(): PerfOptions;
}

export class EventLineParts {
    comm: &[]u8,
    pid: &[]u8,
    tid: &[]u8,
    end_idx: usize,
}

export class StackLineParts {
    pc: &[]u8,
    rawfunc: &[]u8,
    module: &[]u8,
}

export fn withModuleFallback(alloc: std.mem.Allocator, module: &[]u8, func: &[]u8, pc: &[]u8, include_addrs: bool): ![]u8;
export fn tidyGeneric(alloc: std.mem.Allocator, func_in: &[]u8): ![]u8;
export fn tidyJava(alloc: std.mem.Allocator, func_in: &[]u8): ![]u8;
export class PerfFolder {
    alloc: std.mem.Allocator,
    cache_line: std.ArrayListUnmanaged([]u8),
    event_filter_owned: ([]u8)?,
    in_event: bool,
    nstacks_per_job: usize,
    pname: std.ArrayListUnmanaged(u8),
    stack_filter: StackFilter,
    stack: std.ArrayListUnmanaged([]u8),
    period: u64?,
    opt: PerfOptions,
    fn init(alloc: std.mem.Allocator): PerfFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt_in: PerfOptions): PerfFolder;
    fn deinit(_: auto);
    fn clearStack(_: auto);
    fn eventLineParts(line: &[]u8): EventLineParts?;
    fn stackLineParts(line: &[]u8): StackLineParts?;
    fn wouldEndStack(line: &[]u8): bool;
    fn isApplicable(input: &[]u8): bool?;
    fn currentEventFilter(): (&[]u8)?;
    fn onEventLine(_: auto, line: &[]u8): !void;
    fn onStackLine(_: auto, line: &[]u8): !void;
    fn afterEvent(_: auto, occurrences: &mut Occurrences): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum GhcSource {
    PercentTime,
    Ticks,
    Bytes
}

export class GhcprofOptions {
    source: GhcSource,
    fn defaultOptions(): GhcprofOptions;
}

export class GhcprofFolder {
    alloc: std.mem.Allocator,
    current_cost: u64,
    stack: std.ArrayListUnmanaged([]u8),
    opt: GhcprofOptions,
    fn init(alloc: std.mem.Allocator): GhcprofFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt: GhcprofOptions): GhcprofFolder;
    fn deinit(_: auto);
    fn clearStack(_: auto);
    fn isApplicable(input: &[]u8): bool?;
    fn onLine(_: auto, line: &[]u8, occurrences: &mut Occurrences, cols: GhcCols): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class SampleOptions {
    no_modules: bool,
    fn defaultOptions(): SampleOptions;
}

export class SampleFolder {
    alloc: std.mem.Allocator,
    current_samples: u64,
    stack: std.ArrayListUnmanaged([]u8),
    opt: SampleOptions,
    fn init(alloc: std.mem.Allocator): SampleFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt: SampleOptions): SampleFolder;
    fn deinit(_: auto);
    fn clearStack(_: auto);
    fn isIndentChar(c: u8): bool;
    fn lineParts(line: &[]u8): SampleLineParts?;
    fn isApplicable(input: &[]u8): bool?;
    fn writeStack(occurrences: &mut Occurrences): !void;
    fn onLine(_: auto, line: &[]u8, occurrences: &mut Occurrences): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class VsprofStackEntry {
    func: []u8,
    calls: u64,
}

export class ParsedNumber {
    value: u64,
    remainder: &[]u8,
}

export fn lineMatchesStartLine(line: &[]u8): bool;
export fn getNextNumber(line_in: &[]u8): !ParsedNumber;
export class VsprofFolder {
    alloc: std.mem.Allocator,
    stack: std.ArrayListUnmanaged(VsprofStackEntry),
    fn init(alloc: std.mem.Allocator): VsprofFolder;
    fn deinit(_: auto);
    fn clearStack(_: auto);
    fn isApplicable(input: &[]u8): bool?;
    fn writeStack(occurrences: &mut Occurrences): !void;
    fn onLine(_: auto, line: &[]u8, occurrences: &mut Occurrences): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class VtuneOptions {
    no_modules: bool,
    fn defaultOptions(): VtuneOptions;
}

export class VtuneFolder {
    alloc: std.mem.Allocator,
    stack: std.ArrayListUnmanaged([]u8),
    opt: VtuneOptions,
    fn init(alloc: std.mem.Allocator): VtuneFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt: VtuneOptions): VtuneFolder;
    fn deinit(_: auto);
    fn clearStack(_: auto);
    fn isApplicable(input: &[]u8): bool?;
    fn lineParts(line: &[]u8): VtuneLineParts?;
    fn writeStack(occurrences: &mut Occurrences, time_ms: u64): !void;
    fn onLine(_: auto, line: &[]u8, occurrences: &mut Occurrences): !void;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class XctraceFolder {
    alloc: std.mem.Allocator,
    backtraces: std.AutoHashMapUnmanaged(u64, XctBacktrace),
    frames: std.AutoHashMapUnmanaged(u64, XctFrame),
    fn init(alloc: std.mem.Allocator): XctraceFolder;
    fn deinit(_: auto);
    fn clearCaches(_: auto);
    fn isApplicable(input: &[]u8): bool?;
    fn resolveBacktrace(bt_id: u64): ![]u8;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class RecursiveOptions {
    nthreads: usize,
    fn defaultOptions(): RecursiveOptions;
}

export class RecursiveLineParts {
    stack: &[]u8,
    count: u64,
}

export class RecursiveFolder {
    alloc: std.mem.Allocator,
    nstacks_per_job: usize,
    opt: RecursiveOptions,
    fn init(alloc: std.mem.Allocator): RecursiveFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt_in: RecursiveOptions): RecursiveFolder;
    fn lineParts(line: &[]u8): RecursiveLineParts?;
    fn isRecursive(stack: &[]u8): bool;
    fn collapseStack(alloc: std.mem.Allocator, stack: &[]u8): !CowStr;
    fn wouldEndStack(_line: &[]u8): bool;
    fn isApplicable(_input: &[]u8): bool?;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum DetectedFormat {
    Perf,
    Dtrace,
    Sample,
    Vtune,
    Vsprof,
    Ghcprof,
    Xctrace,
    Unknown
}

export class GuessOptions {
    nthreads: usize,
    fn defaultOptions(): GuessOptions;
}

export class GuessFolder {
    alloc: std.mem.Allocator,
    opt: GuessOptions,
    fn init(alloc: std.mem.Allocator): GuessFolder;
    fn fromOptions(alloc: std.mem.Allocator, opt: GuessOptions): GuessFolder;
    fn detectFormat(input: &[]u8): DetectedFormat;
    fn collapse(_: auto, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn collapseFileAuto(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export class DiffCounts {
    first: usize,
    second: usize,
}

export class DifferentialOptions {
    normalize: bool,
    strip_hex: bool,
    fn defaultOptions(): DifferentialOptions;
}

export fn stripHexAddress(alloc: std.mem.Allocator, stack_in: &[]u8): ![]u8;
export fn diffFromSlices(alloc: std.mem.Allocator, opt: DifferentialOptions, before: &[]u8, after: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn diffFromFiles(alloc: std.mem.Allocator, opt: DifferentialOptions, file_before: &[]u8, file_after: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export enum Direction {
    Straight,
    Inverted
}

export enum TextTruncateDirection {
    Left,
    Right
}

export class Dimension {
    kind: DimensionKind,
    px: usize,
    pct: f64,
    fn pixels(x: usize): Dimension;
    fn percent(x: f64): Dimension;
}

export class SvgAttr {
    key: &[]u8,
    value: &[]u8,
}

export class StyleOptions {
    imageheight: usize,
    bgcolor1: &[]u8,
    bgcolor2: &[]u8,
    uicolor: &[]u8,
    strokecolor: (&[]u8)?,
}

export class SvgRenderConfig {
    image_width: usize?,
    notes: &[]u8,
    font_type: &[]u8,
    font_size: usize,
    font_width: f64,
    name_type: &[]u8,
    direction: Direction,
    search_color_rgb: &[]u8,
    text_truncate_direction: TextTruncateDirection,
    no_javascript: bool,
    title: &[]u8,
    subtitle: (&[]u8)?,
    ypad1: usize,
    ypad2: usize,
}

export fn enquote(alloc: std.mem.Allocator, quote: u8, s: &[]u8): ![]u8;
export class SvgWriter {
    alloc: std.mem.Allocator,
    out: &mut std.ArrayListUnmanaged(u8),
    pretty: bool,
    depth: usize,
    fn init(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pretty: bool): SvgWriter;
    fn writeIndent(_: auto): !void;
    fn writeDecl(_: auto): !void;
    fn writeDocType(_: auto, doctype: &[]u8): !void;
    fn writeComment(_: auto, text: &[]u8): !void;
    fn writeStartTag(_: auto, tag: &[]u8, attrs: &[]SvgAttr): !void;
    fn writeEmptyTag(_: auto, tag: &[]u8, attrs: &[]SvgAttr): !void;
    fn writeEndTag(_: auto, tag: &[]u8): !void;
    fn writeText(_: auto, text: &[]u8): !void;
    fn writeRaw(_: auto, raw: &[]u8): !void;
    fn writeCData(_: auto, data: &[]u8): !void;
}

export class XorShift64 {
    a: u64,
    fn init(seed: u64): XorShift64;
    fn next(_: auto): u64;
    fn nextF64(_: auto): f64;
    fn nextF32(_: auto): f32;
}

export fn sampleUniform(value: u64): f64;
export class AttrPair {
    name: []u8,
    value: []u8,
}

export class FrameAttrs {
    alloc: std.mem.Allocator,
    title: ([]u8)?,
    attrs: std.ArrayListUnmanaged(AttrPair),
    fn init(alloc: std.mem.Allocator): FrameAttrs;
    fn deinit(_: auto);
    fn getAttr(name: &[]u8): (&[]u8)?;
    fn containsAttr(name: &[]u8): bool;
    fn setTitle(_: auto, val: &[]u8): !void;
    fn addAttr(_: auto, name: &[]u8, value: &[]u8): !void;
    fn parseExtraAttrs(_: auto, s_in: &[]u8): !void;
}

export class FuncFrameAttrsMap {
    alloc: std.mem.Allocator,
    map: std.StringHashMapUnmanaged(FrameAttrs),
    fn init(alloc: std.mem.Allocator): FuncFrameAttrsMap;
    fn deinit(_: auto);
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): !FuncFrameAttrsMap;
    fn fromFile(alloc: std.mem.Allocator, path: &[]u8): !FuncFrameAttrsMap;
    fn frameattrsForFunc(func: &[]u8): (&FrameAttrs)?;
}

export class Frame {
    function: &[]u8,
    depth: usize,
}

export class TimedFrame {
    location: Frame,
    start_time: u64,
    end_time: u64,
    delta: isize?,
}

export class FrameTime {
    start_time: u64,
    delta: isize?,
}

export class MergeResult {
    frames: std.ArrayListUnmanaged(TimedFrame),
    time: u64,
    ignored: usize,
    delta_max: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RfindSamplesResult {
    samples_idx: usize,
    dot_idx: usize,
}

export fn rfindSamples(line: &[]u8): RfindSamplesResult?;
export fn mergeFrames(alloc: std.mem.Allocator, lines: &[]&[]u8, suppress_sort_check: bool): !MergeResult;
export class Color {
    r: u8,
    g: u8,
    b: u8,
    fn rgb(r: u8, g: u8, b: u8): Color;
    fn eql(other: Color): bool;
    fn formatRgb(buf: []u8): &[]u8;
    fn formatHex(buf: []u8): &[]u8;
}

export enum BasicPalette {
    Hot,
    Mem,
    Io,
    Red,
    Green,
    Blue,
    Aqua,
    Yellow,
    Purple,
    Orange
}

export enum MultiPalette {
    Java,
    Js,
    Perl,
    Python,
    Rust,
    Wakeup
}

export enum PaletteKind {
    Basic,
    Multi
}

export class Palette {
    kind: PaletteKind,
    basic: BasicPalette,
    multi: MultiPalette,
    fn defaultPalette(): Palette;
    fn fromBasic(b: BasicPalette): Palette;
    fn fromMulti(m: MultiPalette): Palette;
    fn eql(other: Palette): bool;
    fn fromStr(s: &[]u8): Palette?;
}

export enum BackgroundColorKind {
    Yellow,
    Blue,
    Green,
    Grey,
    Flat
}

export class BackgroundColor {
    kind: BackgroundColorKind,
    flat: Color,
    fn yellow(): BackgroundColor;
    fn blue(): BackgroundColor;
    fn green(): BackgroundColor;
    fn grey(): BackgroundColor;
    fn flatColor(c: Color): BackgroundColor;
    fn fromStr(s: &[]u8): BackgroundColor?;
}

export class SearchColor {
    color: Color,
    fn defaultColor(): SearchColor;
    fn fromStr(s: &[]u8): SearchColor?;
    fn formatRgb(buf: []u8): &[]u8;
}

export class StrokeColor {
    has_color: bool,
    color: Color,
    fn none(): StrokeColor;
    fn fromColor(c: Color): StrokeColor;
    fn fromStr(s: &[]u8): StrokeColor?;
}

export fn parseHexColor(s: &[]u8): Color?;
export fn resolveJava(name: &[]u8): BasicPalette;
export fn resolvePerl(name: &[]u8): BasicPalette;
export fn resolvePython(name: &[]u8): BasicPalette;
export fn resolveJs(name: &[]u8): BasicPalette;
export fn resolveWakeup(_name: &[]u8): BasicPalette;
export fn resolveRust(name_in: &[]u8): BasicPalette;
export fn resolvePalette(palette: Palette, name: &[]u8): BasicPalette;
export class PaletteLine {
    name: &[]u8,
    color: Color,
}

export fn parseRgbString(s_in: &[]u8): Color?;
export fn parsePaletteLine(line: &[]u8): !PaletteLine;
export class PaletteMap {
    alloc: std.mem.Allocator,
    map: std.StringHashMapUnmanaged(Color),
    fn init(alloc: std.mem.Allocator): PaletteMap;
    fn deinit(_: auto);
    fn get(func: &[]u8): Color?;
    fn insert(_: auto, func: &[]u8, color: Color): !Color?;
    fn len(): usize;
    fn fromSlice(alloc: std.mem.Allocator, data: &[]u8): !PaletteMap;
    fn toWriter(out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn loadFromFileOrEmpty(alloc: std.mem.Allocator, path: &[]u8): !PaletteMap;
    fn saveToFile(path: &[]u8): !void;
}

export fn namehash(name: &[]u8, reverse: bool): f32;
export fn rgbComponentsForPalette(palette: Palette, name: &[]u8, v1: f32, v2: f32, v3: f32): Color;
export fn colorForFrame(palette: Palette, hash: bool, deterministic: bool, name: &[]u8, rng: &mut XorShift64): Color;
export fn colorScale(value: isize, max: usize): Color;
export fn defaultBgColorFor(palette: Palette): BackgroundColor;
export class BgGradient {
    color1: []u8,
    color2: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn bgcolorFor(alloc: std.mem.Allocator, bgcolor_opt: BackgroundColor?, palette: Palette): !BgGradient;
export class FlamegraphOptions {
    colors: Palette,
    bgcolors: BackgroundColor?,
    uicolor: Color,
    hash: bool,
    deterministic: bool,
    palette_map: (&mut PaletteMap)?,
    func_frameattrs: (&FuncFrameAttrsMap)?,
    direction: Direction,
    search_color: SearchColor,
    stroke_color: StrokeColor,
    title: &[]u8,
    subtitle: (&[]u8)?,
    image_width: usize?,
    frame_height: usize,
    min_width: f64,
    font_type: &[]u8,
    font_size: usize,
    font_width: f64,
    text_truncate_direction: TextTruncateDirection,
    count_name: &[]u8,
    name_type: &[]u8,
    notes: &[]u8,
    negate_differentials: bool,
    factor: f64,
    pretty_xml: bool,
    no_sort: bool,
    reverse_stack_order: bool,
    no_javascript: bool,
    color_diffusion: bool,
    flame_chart: bool,
    base: &[]&[]u8,
    fn defaultOptions(): FlamegraphOptions;
    fn ypad1(): usize;
    fn ypad2(): usize;
    fn toSvgConfig(): SvgRenderConfig;
}

export fn deannotate(f: &[]u8): &[]u8;
export fn fromLines(alloc: std.mem.Allocator, opt: &mut FlamegraphOptions, raw_lines: &[]&[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn fromSlice(alloc: std.mem.Allocator, opt: &mut FlamegraphOptions, input: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn fromFiles(alloc: std.mem.Allocator, opt: &mut FlamegraphOptions, files: &[]&[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export error CliError { MissingValue, InvalidArgument, ConflictingFlags, UnknownFlag }

export class FlamegraphCliConfig {
    alloc: std.mem.Allocator,
    consistent_palette: bool,
    quiet: bool,
    verbose: u8,
    nameattr_path: (&[]u8)?,
    infiles: std.ArrayListUnmanaged([]const u8),
    base_owned: std.ArrayListUnmanaged([]const u8),
    options: FlamegraphOptions,
    fn init(alloc: std.mem.Allocator): FlamegraphCliConfig;
    fn deinit(_: auto);
}

export fn parseFlamegraphArgs(alloc: std.mem.Allocator, args: &[]&[]u8): !FlamegraphCliConfig;
export class DiffFoldedCliConfig {
    path1: (&[]u8)?,
    path2: (&[]u8)?,
    quiet: bool,
    verbose: u8,
    options: DifferentialOptions,
}

export fn parseDiffFoldedArgs(args: &[]&[]u8): !DiffFoldedCliConfig;
export class CollapsePerfCliConfig {
    alloc: std.mem.Allocator,
    infile: (&[]u8)?,
    quiet: bool,
    verbose: u8,
    skip_after_owned: std.ArrayListUnmanaged([]const u8),
    options: PerfOptions,
    fn init(alloc: std.mem.Allocator): CollapsePerfCliConfig;
    fn deinit(_: auto);
}

export fn parseCollapsePerfArgs(alloc: std.mem.Allocator, args: &[]&[]u8): !CollapsePerfCliConfig;
export class CollapseDtraceCliConfig {
    infile: (&[]u8)?,
    quiet: bool,
    verbose: u8,
    options: DtraceOptions,
}

export fn parseCollapseDtraceArgs(args: &[]&[]u8): !CollapseDtraceCliConfig;
export class CollapseGhcprofCliConfig {
    infile: (&[]u8)?,
    quiet: bool,
    verbose: u8,
    options: GhcprofOptions,
}

export fn parseCollapseGhcprofArgs(args: &[]&[]u8): !CollapseGhcprofCliConfig;
export class CollapseNoModulesCliConfig {
    infile: (&[]u8)?,
    no_modules: bool,
    quiet: bool,
    verbose: u8,
}

export fn parseCollapseNoModulesArgs(args: &[]&[]u8): !CollapseNoModulesCliConfig;
export enum InfernoCommand {
    Flamegraph,
    DiffFolded,
    CollapsePerf,
    CollapseDtrace,
    CollapseSample,
    CollapseVtune,
    CollapseVsprof,
    CollapseGhcprof,
    CollapseXctrace,
    CollapseRecursive,
    CollapseGuess
}

export fn runInfernoCommand(alloc: std.mem.Allocator, cmd: InfernoCommand, args: &[]&[]u8, input: &[]u8, input2: (&[]u8)?, out: &mut std.ArrayListUnmanaged(u8)): !void;

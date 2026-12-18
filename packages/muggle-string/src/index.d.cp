// Type definitions for CP

export error MuggleError { OutOfRange, InvalidVlq, EmptySegment, InvalidSegmentFieldCount, FieldOutOfRange, InvalidRank, EmptyCut, CrossingCut, CyclicCutPlacement, AlreadyRendering, SourceContentChanged }

export class Source {
    name: &[]u8,
    content: &[]u8,
}

export class RangePiece {
    source: &Source,
    start: usize,
    end: usize,
    text: (&[]u8)?,
    name: (&[]u8)?,
    data: usize,
}

export union(enum) Piece {
    text: &[]u8,
    range: RangePiece,
}

export class PieceSink {
    ctx: &mut anyopaque,
    emitFn: &(&mut anyopaque, Piece) => void ! AnyErr,
    fn emit(piece: Piece): !void;
}

export class PieceProducer {
    ctx: &mut anyopaque,
    renderFn: &(&mut anyopaque, PieceSink) => void ! AnyErr,
    fn render(sink: PieceSink): !void;
}

export fn isRange(start: usize, end: usize, length: usize): bool;
export fn isSignedRange(start: i64, end: i64, length: usize): bool;
export fn rewritePieceText(piece: Piece): !&[]u8;
export class DecodedSegment {
    len: u8,
    fields: [5]u32,
    fn unmapped(col: u32): DecodedSegment;
    fn mapped(col: u32, src: u32, line: u32, src_col: u32): DecodedSegment;
    fn mappedNamed(col: u32, src: u32, line: u32, src_col: u32, name: u32): DecodedSegment;
    fn slice(): &[]u32;
}

export class DecodedLine {
    segments: []DecodedSegment,
}

export class DecodedSourceMap {
    version: u8,
    sources: []&[]u8,
    sourcesContent: []&[]u8,
    names: []&[]u8,
    mappings: []DecodedLine,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EncodedSourceMap {
    version: u8,
    sources: []&[]u8,
    sourcesContent: []&[]u8,
    names: []&[]u8,
    mappings: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RenderMapResult {
    text: []u8,
    map: EncodedSourceMap,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RenderDecodedMapResult {
    text: []u8,
    map: DecodedSourceMap,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn encodeMappings(alloc: std.mem.Allocator, mappings: &[]DecodedLine): ![]u8;
export fn decodeMappings(alloc: std.mem.Allocator, mappings: &[]u8): ![]DecodedLine;
export fn renderWithSourceMap(alloc: std.mem.Allocator, producer: PieceProducer, source_name_fn: SourceNameFn?): !RenderMapResult;
export fn renderWithDecodedSourceMap(alloc: std.mem.Allocator, producer: PieceProducer, source_name_fn: SourceNameFn?): !RenderDecodedMapResult;
export union(enum) Code {
    text: &[]u8,
    range: RangePiece,
    slice: &mut Cut,
    list: &[]Code,
}

export class CutOptions {
    placeholder: Code?,
    data: usize,
}

export class Cut {
    rewrite: &mut SourceRewrite,
    parent: (&mut Cut)?,
    children: std.ArrayList(*Cut),
    start: usize,
    end: usize,
    data: usize,
    placeholder: StoredCode,
    rendered: bool,
    first_edit: usize,
    first_removal: usize,
    end_edit: usize,
    end_removal: usize,
    renderers: std.ArrayList(RendererRef),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn render(_: auto, sink: PieceSink): !void;
    fn producer(_: auto): PieceProducer;
    fn renderThunk(ctx: &mut anyopaque, sink: PieceSink): !void;
}

export class Writer {
    rewrite: &mut SourceRewrite,
    rank: i32,
    fn insertBefore(offset: usize, code: Code): !void;
    fn insertAfter(offset: usize, code: Code): !void;
    fn replace(start: usize, end: usize, code: Code): !void;
}

export class SourceRewrite {
    alloc: std.mem.Allocator,
    source: &Source,
    content_ptr: [*]&u8!,
    content_len: usize,
    edits_by_rank: std.AutoHashMapUnmanaged(i32, *Edits),
    removals: std.ArrayList(i32),
    removals_sorted: bool,
    cuts: std.ArrayList(*Cut),
    roots: std.ArrayList(*Cut),
    frozen: bool,
    rendering: usize,
    merged_keys: std.ArrayList(i32),
    merged_code: std.ArrayList(StoredCode),
    fn init(alloc: std.mem.Allocator, source: &Source): !&mut SourceRewrite;
    fn deinit(_: auto);
    fn getOrCreateEdits(_: auto, rank: i32): !&mut Edits;
    fn writer(_: auto, rank: i32): !Writer;
    fn insertBefore(_: auto, offset: usize, code: Code): !void;
    fn insertAfter(_: auto, offset: usize, code: Code): !void;
    fn replace(_: auto, start: usize, end: usize, code: Code): !void;
    fn insertBeforeRanked(_: auto, rank: i32, offset: usize, code: Code): !void;
    fn insertAfterRanked(_: auto, rank: i32, offset: usize, code: Code): !void;
    fn replaceRanked(_: auto, rank: i32, start: usize, end: usize, code: Code): !void;
    fn check(_: auto, start: usize, end: usize): !void;
    fn writeCode(_: auto, code: Code, at: i64): !StoredCode;
    fn ownerAt(at: usize): (&mut Cut)?;
    fn cut(_: auto, start: usize, end: usize, options: CutOptions?): !&mut Cut;
    fn render(_: auto, start: usize, end: usize, sink: PieceSink, data: usize): !void;
    fn fullProducer(_: auto): PieceProducer;
    fn fullRenderThunk(ctx: &mut anyopaque, sink: PieceSink): !void;
    fn unrendered(alloc: std.mem.Allocator): ![]&mut Cut;
    fn renderSpan(_: auto, start_pos: usize, end: usize, start_edit: usize, start_removal: usize, children: &[]&mut Cut, start_index: usize, data: usize, sink: PieceSink, tail: bool): !void;
    fn addRemoval(_: auto, start: i32, end: i32): !void;
    fn thaw(_: auto): !void;
    fn freeze(_: auto): !void;
    fn compile(_: auto, writers: &[]&mut Edits): !void;
    fn mergeRemovals(_: auto): !void;
}

export fn createSourceRewrite(alloc: std.mem.Allocator, source: &Source): !&mut SourceRewrite;

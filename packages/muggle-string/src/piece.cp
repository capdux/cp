// Source piece & range primitives for muggle-string (npm/muggle-string@1.0.6)

pub error MuggleError {
    OutOfRange,
    InvalidVlq,
    EmptySegment,
    InvalidSegmentFieldCount,
    FieldOutOfRange,
    InvalidRank,
    EmptyCut,
    CrossingCut,
    CyclicCutPlacement,
    AlreadyRendering,
    SourceContentChanged,
}

/// A source text identified by pointer identity; a range without `text` copies its `content`.
pub struct Source {
    name: []const u8 = "",
    content: []const u8,
}

/// A mapped range `start..end` of a `Source`.
/// When `text` is null, it represents a kept copy of `source.content[start..end]`.
/// When `text` is non-null, it represents generated replacement text mapped to `start`.
pub struct RangePiece {
    source: *const Source,
    start: usize,
    end: usize,
    text: ([]const u8)? = null,
    name: ([]const u8)? = null,
    data: usize = 0,
}

/// Generated text: either unmapped new text or a mapped `RangePiece`.
pub union(enum) Piece {
    text: []const u8,
    range: RangePiece,
}

/// Sink interface receiving rendered `Piece` values.
pub struct PieceSink {
    ctx: *anyopaque,
    emitFn: *const fn (*anyopaque, Piece) anyerror!void,

    pub fn emit(piece: Piece): !void {
        try _.emitFn(_.ctx, piece);
    }
}

/// Producer callback interface that renders pieces into a `PieceSink`.
pub struct PieceProducer {
    ctx: *anyopaque,
    renderFn: *const fn (*anyopaque, PieceSink) anyerror!void,

    pub fn render(sink: PieceSink): !void {
        try _.renderFn(_.ctx, sink);
    }
}

/// Shared range check used by text rendering, source map rendering, and rewrite edits.
pub fn isRange(start: usize, end: usize, length: usize): bool {
    return start <= end and end <= length;
}

/// Signed range check supporting negative inputs from external callers.
pub fn isSignedRange(start: i64, end: i64, length: usize): bool {
    if (start < 0 or end < start) {
        return false;
    }
    const u_end: usize = @intCast(end);
    return u_end <= length;
}

/// Returns the generated text of a `Piece` (validating range bounds).
pub fn rewritePieceText(piece: Piece): ![]const u8 {
    switch (piece) {
        .text => |t| return t,
        .range => |r| {
            const content = r.source.content;
            if (!isRange(r.start, r.end, content.len)) {
                return MuggleError.OutOfRange;
            }
            if (t := r.text) {
                return t;
            }
            return content[r.start..r.end];
        },
    }
}

// Type definitions for CP

export enum BidiClass {
    ArabicLetter,
    ArabicNumber,
    BoundaryNeutral,
    CommonSeparator,
    EuropeanNumber,
    EuropeanSeparator,
    EuropeanTerminator,
    FirstStrongIsolate,
    LeftToRight,
    LeftToRightEmbedding,
    LeftToRightIsolate,
    LeftToRightOverride,
    NonspacingMark,
    OtherNeutral,
    ParagraphSeparator,
    PopDirectionalFormat,
    PopDirectionalIsolate,
    RightToLeft,
    RightToLeftEmbedding,
    RightToLeftIsolate,
    RightToLeftOverride,
    SegmentSeparator,
    WhiteSpace
}

export class BidiClassRange {
    start: u32,
    end: u32,
    class: BidiClass,
}

export fn bidiClassForChar(cp: u32): BidiClass;
export enum BracketType {
    Open,
    Close
}

export class BracketEntry {
    codepoint: u32,
    paired: u32,
    kind: BracketType,
}

export fn lookupBracket(cp: u32): BracketEntry?;
export enum Direction {
    LeftToRight,
    RightToLeft
}

export class Level {
    val: i8,
    fn init(v: i8): Level;
    fn defaultLevel(): Level;
    fn noLevel(): Level;
    fn direction(): Direction;
    fn asBidiClass(): BidiClass;
    fn isRtl(): bool;
    fn isLtr(): bool;
    fn removedByX9(): bool;
    fn max(other: Level): Level;
    fn eql(other: Level): bool;
    fn leastGreaterEven(): Level?;
    fn leastGreaterOdd(): Level?;
}

export enum Override {
    Neutral,
    LTR,
    RTL
}

export class LevelStack {
    embedding_level: [128]Level,
    override_status: [128]Override,
    isolate_status: [128]bool,
    depth_val: usize,
    fn init(): LevelStack;
    fn depth(): usize;
    fn clear(_: auto);
    fn push(_: auto, level: Level, override_st: Override, isolate_st: bool);
    fn pop(_: auto);
    fn embeddingLevel(): Level;
    fn overrideStatus(): Override;
    fn isolateStatus(): bool;
    fn applyOverride(cls: BidiClass): BidiClass;
}

export enum ParagraphDirectionHint {
    AutoLeftToRight,
    AutoRightToLeft,
    LeftToRight,
    RightToLeft
}

export class BidiRun {
    start: usize,
    end: usize,
    direction: Direction,
    level: Level,
    fn len(): usize;
    fn isEmpty(): bool;
}

export class ReorderedRun {
    start: usize,
    end: usize,
    direction: Direction,
    level: Level,
    fn len(): usize;
    fn isRtl(): bool;
}

export class BracketPair {
    open_pos: usize,
    close_pos: usize,
}

export class BracketStack {
    open_pos: [63]usize,
    expected_close: [63]u32,
    len_val: usize,
    fn init(): BracketStack;
    fn clear(_: auto);
    fn push(_: auto, pos: usize, closing_cp: u32): bool;
    fn findAndPop(_: auto, cp: u32): usize?;
}

export fn findBracketPairs(alloc: std.mem.Allocator, codepoints: &[]u32, types: &[]BidiClass, seq_indices: &[]usize): !std.ArrayListUnmanaged(BracketPair);
export fn paragraphLevel(types: &[]BidiClass, respect_pdi: bool, fallback: Direction): Level;
export fn spanLen(start: usize, levels: &[]Level): usize;
export class BidiContext {
    alloc: std.mem.Allocator,
    codepoints: std.ArrayListUnmanaged(u32),
    orig_types: std.ArrayListUnmanaged(BidiClass),
    types: std.ArrayListUnmanaged(BidiClass),
    levels: std.ArrayListUnmanaged(Level),
    para_level: Level,
    stack: LevelStack,
    fn init(alloc: std.mem.Allocator): BidiContext;
    fn deinit(_: auto);
    fn paragraphDirection(): Direction;
    fn paragraphLevelVal(): Level;
    fn resolvedLevels(): &[]Level;
    fn resolvedTypes(): &[]BidiClass;
    fn len(): usize;
    fn resolveParagraphStr(_: auto, text: &[]u8, hint: ParagraphDirectionHint): !void;
    fn resolveParagraph(_: auto, cps: &[]u32, hint: ParagraphDirectionHint): !void;
    fn resolveInternal(_: auto, hint: ParagraphDirectionHint): !void;
    fn resolveExplicit(_: auto);
    fn buildIsolatingRunSequences(_: auto): !std.ArrayListUnmanaged(IsolatingRunSeq);
    fn resolveWeakTypes(_: auto, seq: &IsolatingRunSeq);
    fn resolveNeutralTypes(_: auto, seq: &IsolatingRunSeq): !void;
    fn resolveImplicitLevels(_: auto, seq: &IsolatingRunSeq);
    fn computeLineLevels(_: auto, alloc: std.mem.Allocator, line_start: usize, line_end: usize): ![]Level;
    fn reorderedRuns(_: auto, alloc: std.mem.Allocator, line_start: usize, line_end: usize): !std.ArrayListUnmanaged(ReorderedRun);
    fn reorderToVisualString(_: auto, alloc: std.mem.Allocator): ![]u8;
}


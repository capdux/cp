// Source: crates.io/papergrid@0.18.0 (https://github.com/zhiburt/tabled, MIT) | Upstream LOC: 11560 -> CP LOC: 9687 (83.8%)
//
// Papergrid is a library for generating text-based tables with full support for
// borders, border colors, column/row spans, horizontal/vertical alignments,
// padding, margins, margin offsets, text trimming, justification, ANSI colors,
// and four specialized grid renderers (`CompactGrid`, `PeekableGrid`, `IterGrid`,
// and `WritableGrid`).

// ANSI color primitives & helpers
export {
    ANSI_RESET,
    ANSIStr,
    ANSIBuf,
    ActiveColor,
    scanAnsiSequence,
    parseAnsiColorSlices,
    hasAnsi,
    stripAnsi,
    containsAnsi,
    stripAnsiAlloc,
    prepareAnsiColoring,
    finishAnsiColoring,
} from "./ansi.cp";

// String, Unicode width, ANSI-aware width, line splitting, and tab utilities
export {
    TextDimension,
    getCharWidth,
    getStringWidth,
    getLineWidth,
    getTextWidth,
    getTextDimension,
    countLines,
    countTabs,
    LinesIter,
    StdLinesIter,
    getLines,
    getLineAt,
    replaceTab,
    trimText,
    isBlankLine,
    isWhitespaceByte,
    writeChar,
    repeatChar,
    EmptyLinesCount,
    countEmptyLines,
    textWidthWithTrim,
} from "./util.cp";

// Color maps and polymorphic color views
export {
    NoColor,
    NoColors,
    ColorMap,
    StaticColorMap,
    EntityColorMap,
    ColorsViewTag,
    ColorsView,
} from "./colors.cp";

// Core configuration types
export {
    AlignmentHorizontal,
    AlignmentVertical,
    Position,
    EntityTag,
    Entity,
    EntityIterator,
    Indent,
    OffsetTag,
    Offset,
    Formatting,
    Sides,
    SidesIndent,
    SidesOffset,
    SidesAnsiStr,
    SidesOptAnsiBuf,
    Border,
    BorderChar,
    BorderAnsiBuf,
    BorderAnsiStr,
    Borders,
    BordersChar,
    BordersAnsiStr,
    BordersAnsiBuf,
    asciiBorders,
    modernBorders,
    HorizontalLine,
    HorizontalLineChar,
    HorizontalLineAnsiStr,
    HorizontalLineAnsiBuf,
    VerticalLine,
    VerticalLineChar,
    VerticalLineAnsiStr,
    VerticalLineAnsiBuf,
    bordersAnsiStrToBufView,
    sidesAnsiStrToOptBufView,
} from "./config_types.cp";

// Compact grid configuration
export {
    CompactConfig,
} from "./config_compact.cp";

// Spanned grid configuration & layered border maps
export {
    EntityMap,
    GridShape,
    BordersLayout,
    BordersMap,
    BordersConfig,
    PosOffsetKey,
    MarginIndent,
    MarginSides,
    SpannedConfig,
} from "./config_spanned.cp";

// Records data structures
export {
    StrWithWidth,
    Text,
    VecRecords,
    IterRecords,
} from "./records.cp";

// Dimension estimation
export {
    DimensionView,
    StaticDimension,
    DimensionPair,
    CompactGridDimension,
    IterGridDimension,
    PeekableGridDimension,
} from "./dimension.cp";

// Grid renderers
export {
    CompactGrid,
} from "./grid_compact.cp";

export {
    PeekableGrid,
} from "./grid_peekable.cp";

export {
    IterGrid,
} from "./grid_iterable.cp";

export {
    TypewriterVTable,
    Typewriter,
    StringTypewriter,
    RecordingTypewriter,
    WritableGrid,
} from "./grid_writable.cp";

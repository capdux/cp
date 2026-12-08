// Source: crates.io/tabled@0.22.0 (https://github.com/zhiburt/tabled, MIT) | Upstream LOC: 25677 -> CP LOC: 20680 (80.5%)
//
// Tabled is an easy-to-use library for pretty-printing tables of structs, slices, and builders
// with full support for styles, alignments, padding, margins, ANSI colors, width/height wrapping
// & truncation, spans, merges, rotations, reversals, panels, shadows, highlights, themes, and
// five specialized table renderers (`Table`, `CompactTable`, `IterTable`, `ExtendedTable`, `PoolTable`).

// Re-export core papergrid primitives commonly used alongside tabled
export {
    ANSI_RESET,
    ANSIStr,
    ANSIBuf,
    AlignmentHorizontal,
    AlignmentVertical,
    Position,
    Entity,
    Indent,
    Offset,
    Formatting,
    SidesIndent,
    SidesOffset,
    SidesAnsiStr,
    SidesOptAnsiBuf,
    BorderChar,
    BorderAnsiBuf,
    BordersChar,
    BordersAnsiBuf,
    HorizontalLineChar,
    VerticalLineChar,
    GridShape,
    SpannedConfig,
    CompactConfig,
    Text,
    VecRecords,
    IterRecords,
    getLineWidth,
    getTextWidth,
    getTextDimension,
    countLines,
    stripAnsiAlloc,
} from "../../papergrid/src/index.cp";

// Utilities
export {
    EitherStringTag,
    EitherString,
    UTF8Writer,
    SplitWidthResult,
    DecodedChar,
    decodeUtf8At,
    countChars,
    splitAtWidth,
    cutStr,
    truncateLine,
    truncateMultiline,
    wrapLineHard,
    wrapLineKeepWords,
    wrapText,
    escapeDebug,
    cleanCharset,
    limitLines,
    increaseLines,
    toUpperAscii,
    toLowerAscii,
    padRightWidth,
    padLeftWidth,
    padCenterWidth,
    formatUsize,
    formatI64,
    formatF64,
    LayoutIterator,
    ColumnMajorIterator,
    sumUsize,
    maxUsize,
    minUsize,
} from "./util.cp";

// Grid records
export {
    EmptyRecords,
    BufRecords,
    LimitRowRecords,
    LimitColumnRecords,
    SkipRowRecords,
    TruncateRecords,
    ResizableRecords,
} from "./grid_records.cp";

// Grid configs & dimensions
export {
    ColoredConfig,
    CompactMultilineConfig,
    CompleteDimension,
    ConstDimension,
    DimensionValueTag,
    DimensionValue,
    TableStaticDimension,
    ZeroDimension,
    DimensionPriority,
    PoolTableDimension,
} from "./grid_config.cp";

// Object selectors & locators
export {
    IndexRange,
    RowsTag,
    Rows,
    ColumnsTag,
    Columns,
    Cell,
    Segment,
    FirstRow,
    LastRow,
    FirstColumn,
    LastColumn,
    Frame,
    ByColumnName,
    CellPredicate,
    ByCondition,
    ContentMatchKind,
    ByContent,
    ByValue,
    Locator,
    ObjectTag,
    ObjectPair,
    Object,
} from "./object.cp";

// Styles & border builders
export {
    MAX_STYLE_LINES,
    IndexedHorizontalLine,
    IndexedVerticalLine,
    HorizontalLine,
    VerticalLine,
    Style,
    RawStyle,
    TableBorder,
    LineOrientation,
    LineChar,
    LineText,
    BorderSpanCorrection,
} from "./style.cp";

export {
    StylePreset,
    ColoredHorizontalLine,
    ColoredVerticalLine,
    StyleModifier,
    BorderLabel,
    BoxFamily,
    bordersEqual,
} from "./style_extended.cp";

// Alignment, padding, margin
export {
    AlignmentTag,
    Alignment,
    Padding,
    PaddingColor,
    PaddingExpand,
    Margin,
    MarginColor,
} from "./alignment.cp";

// Colors & colorization
export {
    Color,
    BorderColor,
    ColorizationKind,
    Colorization,
} from "./color.cp";

export {
    Rgb,
    namedRgb,
    AnsiStyleBuilder,
    ColorPalette,
    GradientAxis,
    GradientColorization,
} from "./color_ansi_extended.cp";

// Themes
export {
    BorderCorrection,
    Theme,
    ColumnNames,
    RowNames,
    Layout,
} from "./themes.cp";

export {
    ThemePresets,
    SpanBorderSolver,
} from "./themes_extended.cp";

// Formatting & Format
export {
    TrimStrategy,
    AlignmentStrategy,
    TabSize,
    CharsetKind,
    Charset,
    normalizeUtf8,
    UTF8,
    Justification,
    ContentFormatterFn,
    PositionedFormatterFn,
    FormatTag,
    PrefixSuffixPair,
    ReplacePair,
    Format,
} from "./formatting.cp";

// Measurement & Peaker
export {
    MeasurementTag,
    Measurement,
    PeakerKind,
    Peaker,
    Priority,
} from "./peaker.cp";

// Width & advanced wrap engine
export {
    Truncate,
    Wrap,
    MinWidth,
    Justify,
    WidthList,
    WidthTag,
    Width,
} from "./width.cp";

export {
    AnsiWrapState,
    WrapOptions,
    isCjkBreakable,
    wrapTextAdvanced,
    truncateTryColor,
    TableWidthBudget,
    scaleWidthsProportionally,
} from "./width_wrap_engine.cp";

// Height
export {
    CellHeightIncrease,
    CellHeightLimit,
    TableHeightIncrease,
    TableHeightLimit,
    HeightList,
    HeightTag,
    Height,
} from "./height.cp";

// Core & extended layout ops
export {
    SpanTag,
    Span,
    CellOptionTag,
    CellOption,
    Modify,
    MergeDirection,
    Merge,
    Rotate,
    ReverseAxis,
    Reverse,
    RemoveAxis,
    Remove,
    Disable,
    Extract,
} from "./layout_ops.cp";

export {
    ConcatDirection,
    Concat,
    Dup,
    SplitBehavior,
    SplitAxis,
    Split,
    Highlight,
    ShadowSide,
    Shadow,
    PanelKind,
    Panel,
} from "./layout_ext.cp";

// PoolTable & StyledPoolTable
export {
    PoolRow,
    PoolTableConfig,
    PoolTable,
    TablePool,
} from "./pool_table.cp";

export {
    PoolCellStyle,
    StyledPoolCell,
    StyledPoolRow,
    PoolLayoutMetrics,
    StyledPoolTable,
} from "./pool_table_engine.cp";

// Primary Tables
export {
    TableOptionTag,
    TableOption,
    Table,
    CompactTable,
    IterTable,
    RecordTemplateFn,
    ExtendedTable,
} from "./tables.cp";

// Builders & Fluent Builders
export {
    Builder,
    IndexBuilder,
} from "./builder.cp";

export {
    ColumnSpec,
    ColumnBuilder,
    FluentTableBuilder,
    RecordsView,
} from "./table_builder_ext.cp";

// Settings pipeline & extended selectors
export {
    Settings,
    SettingsList,
    Selectors,
    CellQueryKind,
    CellQuery,
    parseLooseFloat,
    containsAsciiIgnoreCase,
    globMatch,
} from "./settings_pipeline.cp";

// Derive helpers, combinators & assertions
export {
    TabledSchema,
    TabledRow,
    displayOption,
    displayOptionEmpty,
    displayBool,
    displayInt,
    displayUint,
    displayFloat,
    displaySlice,
    MapEntry,
    displayMap,
    Row,
    Col,
    assertTableWidth,
    assertTableHeight,
    assertTableUniformWidth,
    assertTableEq,
} from "./derive_helpers.cp";

export {
    displayBytes,
    displayDurationMs,
    displayPercent,
    displayCurrency,
    displayHex,
    displayBinary,
    displayBullets,
    displayTruncated,
    displayWrapped,
    displayQuoted,
    TableAssert,
    GridComposer,
} from "./derive_assert_extended.cp";

// Algorithms, Markup, Trees, Pivots, Data-Viz, Streaming, Views, Parsers, Validators, Reports
export {
    SortOrder,
    SortMode,
    TableSort,
    TableFilter,
    AggregateOp,
    ColumnStats,
    SummaryRow,
    TableExport,
    CellDiff,
    TableDiff,
} from "./table_algorithms.cp";

export {
    MarkdownTable,
    LatexTabular,
    MarkupExporters,
} from "./markdown_render.cp";

export {
    TreeRowNode,
    TreeGlyphs,
    TreeTable,
    PivotAgg,
    PivotTable,
    GroupByTable,
} from "./tree_and_pivot.cp";

export {
    BLOCK_EIGHTHS,
    SPARK_LEVELS,
    BarChartCell,
    SparklineCell,
    ProgressBarStyle,
    ProgressBarCell,
    BadgeKind,
    HeatmapColorizer,
} from "./sparkline_bars.cp";

export {
    PagedTable,
    StreamingTableWriter,
    FixedWidthTable,
    TableSnapshot,
} from "./streaming_table.cp";

export {
    KvEntryKind,
    KvEntry,
    KeyValueTable,
    MatrixBracket,
    MatrixTable,
    CalendarTable,
} from "./grid_render_alt.cp";

export {
    JoinKind,
    TableJoin,
    TableDeduplicate,
    TableNormalize,
    TableWindow,
} from "./table_transform_ext.cp";

export {
    DetectedTableFormat,
    TableParser,
    AnsiInspection,
    InferredColumnType,
    ColumnSchemaInference,
} from "./ansi_table_parser.cp";

export {
    StyleMetadata,
    StyleCatalog,
    TableMetrics,
    TableProfile,
} from "./config_serialization.cp";

export {
    CalloutKind,
    CalloutBox,
    SplitPaneView,
    DashboardLayout,
} from "./table_layout_grid.cp";

export {
    ComputedColumn,
    NumericFormatter,
} from "./table_formulas.cp";

export {
    CanvasCell,
    BorderCanvas,
    glyphConnectivityMask,
    mergeBoxGlyph,
} from "./border_canvas.cp";

export {
    BenchmarkEntry,
    BenchmarkReport,
    TestSuiteResult,
    TestSummaryReport,
    HistogramTable,
} from "./table_reports.cp";

export {
    TableViewport,
    SearchMode,
    TableSearch,
} from "./table_interactive.cp";

export {
    ValidationRuleKind,
    ValidationRule,
    ValidationViolation,
    TableValidator,
    CellSanitizer,
} from "./table_validators.cp";

export {
    CellPatch,
    TablePatch,
    ConflictStrategy,
    Merge3Result,
    TableMerge3,
} from "./table_diff_merge.cp";

export {
    FixedWidthParser,
    SqlExporter,
    StructuredExporters,
} from "./table_encoding.cp";

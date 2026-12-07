// Source: crates.io/terminfo@0.9.0 (https://github.com/meh/rust-terminfo, WTFPL) | Upstream LOC: 2725 -> CP LOC: 3634 (133.4%)

//! Terminal information database, compiled/source parsers, and capability string expansion.
//!
//! 1:1 pure CP port of `crates.io/terminfo@0.9.0`.

export {
    TerminfoError,
    ExpandErrorKind,
    errorMessage,
} from "./error.cp";

export {
    Parameter,
    Context,
    expandInto,
    expandToOwned,
} from "./expand.cp";

export {
    Value,
    Expansion,
    BoolCapability,
    NumberCapability,
    StringCapability,
    AutoLeftMargin,
    AutoRightMargin,
    BackColorErase,
    CanChange,
    EatNewlineGlitch,
    HasMetaKey,
    HasStatusLine,
    Columns,
    Lines,
    MaxColors,
    MaxPairs,
    InitTabs,
    Bell,
    CarriageReturn,
    ClearScreen,
    ClrEol,
    ClrEos,
    CursorAddress,
    CursorDown,
    CursorHome,
    CursorInvisible,
    CursorLeft,
    CursorNormal,
    CursorRight,
    CursorUp,
    CursorVisible,
    EnterAltCharsetMode,
    EnterBlinkMode,
    EnterBoldMode,
    EnterCaMode,
    EnterDimMode,
    EnterItalicsMode,
    EnterReverseMode,
    EnterStandoutMode,
    EnterUnderlineMode,
    ExitAltCharsetMode,
    ExitAttributeMode,
    ExitCaMode,
    ExitItalicsMode,
    ExitStandoutMode,
    ExitUnderlineMode,
    SetAForeground,
    SetABackground,
    SetForeground,
    SetBackground,
    SaveCursor,
    RestoreCursor,
    ChangeScrollRegion,
} from "./capability.cp";

export {
    Database,
    Builder,
} from "./database.cp";

export {
    NamePair,
    BOOLEAN,
    NUMBER,
    STRING,
    TERMINFO,
    TERMCAP,
    booleanName,
    booleanIndex,
    numberName,
    numberIndex,
    stringName,
    stringIndex,
    terminfoShort,
    termcapShort,
    resolveAlias,
} from "./names.cp";

export {
    isWs,
    isEol,
    isPrintableNoPipe,
    isPrintableNoComma,
    isPrintableNoControl,
    parseNumber,
    unescape,
} from "./parser_util.cp";

export {
    Constant,
    Variable,
    Operation,
    Unary,
    Binary,
    Conditional,
    Format,
    Flags,
    Print,
    ExpansionItem,
    ExpansionParseResult,
    parseExpansion,
} from "./parser_expansion.cp";

export {
    SourceDefinition,
    SourceStringEntry,
    SourceNumberEntry,
    SourceItem,
    SourceParseResult,
    parseSource,
} from "./parser_source.cp";

export {
    CompiledStandard,
    CompiledExtended,
    CompiledDatabase,
    parseCompiled,
} from "./parser_compiled.cp";

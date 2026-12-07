// Source: crates.io/annotate-snippets@0.12.18 (https://github.com/rust-lang/annotate-snippets-rs, MIT OR Apache-2.0) | Upstream LOC: 6018 -> CP LOC: 6610 (109.8%)

const std = @import("std");
import { normalizeWhitespace } from "./graphics_types.cp";

/// Normalize an untrusted string to replace control characters, tabs, ZWJ,
/// and Unicode bidirectional override characters with safe visible sequences.
pub fn normalizeUntrustedStr(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return normalizeWhitespace(alloc, s);
}

pub import {
    Stylesheet,
    ANSI_COLOR_BLACK,
    ANSI_COLOR_RED,
    ANSI_COLOR_GREEN,
    ANSI_COLOR_YELLOW,
    ANSI_COLOR_BLUE,
    ANSI_COLOR_MAGENTA,
    ANSI_COLOR_CYAN,
    ANSI_COLOR_WHITE,
    ANSI_COLOR_BRIGHT_BLACK,
    ANSI_COLOR_BRIGHT_RED,
    ANSI_COLOR_BRIGHT_GREEN,
    ANSI_COLOR_BRIGHT_YELLOW,
    ANSI_COLOR_BRIGHT_BLUE,
    ANSI_COLOR_BRIGHT_MAGENTA,
    ANSI_COLOR_BRIGHT_CYAN,
    ANSI_COLOR_BRIGHT_WHITE,
    DEFAULT_ERROR_STYLE,
    DEFAULT_WARNING_STYLE,
    DEFAULT_INFO_STYLE,
    DEFAULT_NOTE_STYLE,
    DEFAULT_HELP_STYLE,
    DEFAULT_LINE_NUM_STYLE,
    DEFAULT_EMPHASIS_STYLE,
    DEFAULT_NONE_STYLE,
    DEFAULT_CONTEXT_STYLE,
    DEFAULT_ADDITION_STYLE,
    DEFAULT_REMOVAL_STYLE,
    makeBoldFgStyle,
    makeFgStyle,
    makeBoldStyle,
    stylesEqual,
} from "./stylesheet.cp";

pub import {
    ERROR_TXT,
    HELP_TXT,
    INFO_TXT,
    NOTE_TXT,
    WARNING_TXT,
    Level,
    LevelInner,
    LevelNameMode,
    ERROR,
    WARNING,
    INFO,
    NOTE,
    HELP,
    Id,
    Title,
    DiagnosticMessage,
    HeaderView,
} from "./level.cp";

pub import {
    Span,
    AnnotationKind,
    Annotation,
    Patch,
    Origin,
    Padding,
    Snippet,
    Element,
    Group,
    Report,
} from "./snippet.cp";

pub import {
    Margin,
    ELLIPSIS_PASSING,
    LONG_WHITESPACE,
    LONG_WHITESPACE_PADDING,
} from "./margin.cp";

pub import {
    ANONYMIZED_LINE_NUM,
    DecorStyle,
    ElementStyle,
    UnderlineParts,
    TitleStyle,
    Loc,
    LineAnnotationType,
    LineAnnotation,
    OutputReplacement,
    OUTPUT_REPLACEMENTS,
    normalizeWhitespace,
    charWidth,
    strWidth,
    numOverlap,
    overlaps,
    numDecimalDigits,
    extraWidthFromTabs,
    Hyperlink,
} from "./graphics_types.cp";

pub import {
    StyledChar,
    StyledBuffer,
} from "./styled_buffer.cp";

pub import {
    EndLine,
    LineInfo,
    AnnotatedLineInfo,
    LocPair,
    AnnotatedLinesResult,
    MultilineAnnotation,
    SubstitutionHighlight,
    PatchKind,
    AsSubstrResult,
    asSubstr,
    TrimmedPatch,
    SplicedLines,
    SourceMap,
} from "./source_map.cp";

pub import {
    countLines,
    newlineCount,
    DisplaySuggestion,
    PreprocessedCause,
    PreprocessedSuggestion,
    PreprocessedElement,
    PreprocessedGroup,
    Preprocessed,
    preprocess,
} from "./preprocess.cp";

pub import {
    renderNoGraphics,
    renderTitleNoGraphics,
    renderPath,
} from "./no_graphics.cp";

pub import {
    RenderConfig,
} from "./graphics_draw.cp";

pub import {
    Renderer,
    DEFAULT_TERM_WIDTH,
} from "./renderer.cp";

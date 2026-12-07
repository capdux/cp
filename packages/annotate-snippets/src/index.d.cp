// Type definitions for CP

import { normalizeWhitespace } from "./graphics_types.cp";
export fn normalizeUntrustedStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
import { Stylesheet, ANSI_COLOR_BLACK, ANSI_COLOR_RED, ANSI_COLOR_GREEN, ANSI_COLOR_YELLOW, ANSI_COLOR_BLUE, ANSI_COLOR_MAGENTA, ANSI_COLOR_CYAN, ANSI_COLOR_WHITE, ANSI_COLOR_BRIGHT_BLACK, ANSI_COLOR_BRIGHT_RED, ANSI_COLOR_BRIGHT_GREEN, ANSI_COLOR_BRIGHT_YELLOW, ANSI_COLOR_BRIGHT_BLUE, ANSI_COLOR_BRIGHT_MAGENTA, ANSI_COLOR_BRIGHT_CYAN, ANSI_COLOR_BRIGHT_WHITE, DEFAULT_ERROR_STYLE, DEFAULT_WARNING_STYLE, DEFAULT_INFO_STYLE, DEFAULT_NOTE_STYLE, DEFAULT_HELP_STYLE, DEFAULT_LINE_NUM_STYLE, DEFAULT_EMPHASIS_STYLE, DEFAULT_NONE_STYLE, DEFAULT_CONTEXT_STYLE, DEFAULT_ADDITION_STYLE, DEFAULT_REMOVAL_STYLE, makeBoldFgStyle, makeFgStyle, makeBoldStyle, stylesEqual } from "./stylesheet.cp";
import { ERROR_TXT, HELP_TXT, INFO_TXT, NOTE_TXT, WARNING_TXT, Level, LevelInner, LevelNameMode, ERROR, WARNING, INFO, NOTE, HELP, Id, Title, DiagnosticMessage, HeaderView } from "./level.cp";
import { Span, AnnotationKind, Annotation, Patch, Origin, Padding, Snippet, Element, Group, Report } from "./snippet.cp";
import { Margin, ELLIPSIS_PASSING, LONG_WHITESPACE, LONG_WHITESPACE_PADDING } from "./margin.cp";
import { ANONYMIZED_LINE_NUM, DecorStyle, ElementStyle, UnderlineParts, TitleStyle, Loc, LineAnnotationType, LineAnnotation, OutputReplacement, OUTPUT_REPLACEMENTS, normalizeWhitespace, charWidth, strWidth, numOverlap, overlaps, numDecimalDigits, extraWidthFromTabs, Hyperlink } from "./graphics_types.cp";
import { StyledChar, StyledBuffer } from "./styled_buffer.cp";
import { EndLine, LineInfo, AnnotatedLineInfo, LocPair, AnnotatedLinesResult, MultilineAnnotation, SubstitutionHighlight, PatchKind, AsSubstrResult, asSubstr, TrimmedPatch, SplicedLines, SourceMap } from "./source_map.cp";
import { countLines, newlineCount, DisplaySuggestion, PreprocessedCause, PreprocessedSuggestion, PreprocessedElement, PreprocessedGroup, Preprocessed, preprocess } from "./preprocess.cp";
import { renderNoGraphics, renderTitleNoGraphics, renderPath } from "./no_graphics.cp";
import { RenderConfig } from "./graphics_draw.cp";
import { Renderer, DEFAULT_TERM_WIDTH } from "./renderer.cp";

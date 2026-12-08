// Text, Span, and TextFile inputs for rich source-location error reporting.
// Mirrors crates.io/pear src/input/text.rs and src/input/text_file.rs.

const std = @import("std");
import { SpanContext, ParserInfo } from "./error.cp";
import { StrCursor, LineCol, Extent } from "./cursor.cp";

/// A rich source span tracking byte range, line/column, and snippet text.
pub struct Span {
    pub source: string;
    pub start: usize;
    pub end: usize;
    pub line: usize;
    pub col: usize;

    pub static fn init(source: string, start: usize, end: usize): Span {
        const s = @min(start, source.len);
        const e = @min(end, source.len);
        const lc = LineCol.compute(source, s);
        return Span{
            .source = source,
            .start = s,
            .end = if (e < s) s else e,
            .line = lc.line,
            .col = lc.col,
        };
    }

    pub fn text(): string {
        return _.source[_.start.._.end];
    }

    pub fn byteLen(): usize {
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn extent(): Extent {
        return Extent.init(_.start, _.end);
    }

    /// Returns the full source line containing the start of this span.
    pub fn sourceLine(): string {
        let lineStart = _.start;
        while (lineStart > 0 and _.source[lineStart - 1] != '\n') {
            lineStart -= 1;
        }
        let lineEnd = _.start;
        while (lineEnd < _.source.len and _.source[lineEnd] != '\n') {
            lineEnd += 1;
        }
        return _.source[lineStart..lineEnd];
    }

    pub fn format(buf: []u8): string {
        return std.fmt.bufPrint(buf, "{d}:{d} \"{s}\"", .{ _.line, _.col, _.text() }) catch "span";
    }
}

/// High-level Text input wrapping StrCursor with Span and line/column context tracking.
pub struct Text {
    pub cursor: StrCursor;
    pub contextLen: usize;

    pub static fn init(source: string): Text {
        return Text{
            .cursor = StrCursor.init(source),
            .contextLen = 24,
        };
    }

    pub static fn initWithContextLen(source: string, contextLen: usize): Text {
        return Text{
            .cursor = StrCursor.init(source),
            .contextLen = contextLen,
        };
    }

    pub fn remaining(): string {
        return _.cursor.remaining();
    }

    pub fn isEmpty(): bool {
        return _.cursor.isEmpty();
    }

    pub fn offset(): usize {
        return _.cursor.offset();
    }

    pub fn mark(info: ParserInfo): usize {
        return _.cursor.mark(info);
    }

    pub fn rewindTo(*_, marker: usize) {
        _.cursor.rewindTo(marker);
    }

    pub fn spanFrom(marker: usize): Span {
        return Span.init(_.cursor.source, marker, _.cursor.pos);
    }

    pub fn currentLineCol(): LineCol {
        return LineCol.compute(_.cursor.source, _.cursor.pos);
    }

    pub fn context(marker: usize): SpanContext {
        const lc = LineCol.compute(_.cursor.source, marker);
        const s = @min(marker, _.cursor.end);
        const e = @min(s + _.contextLen, _.cursor.end);
        return SpanContext.at(marker, lc.line, lc.col, _.cursor.source[s..e]);
    }
}

/// Named text file input attaching a file path to all produced SpanContexts.
pub struct TextFile {
    pub path: string;
    pub text: Text;

    pub static fn init(path: string, content: string): TextFile {
        return TextFile{
            .path = path,
            .text = Text.init(content),
        };
    }

    pub fn remaining(): string {
        return _.text.remaining();
    }

    pub fn isEmpty(): bool {
        return _.text.isEmpty();
    }

    pub fn offset(): usize {
        return _.text.offset();
    }

    pub fn mark(info: ParserInfo): usize {
        return _.text.mark(info);
    }

    pub fn rewindTo(*_, marker: usize) {
        _.text.rewindTo(marker);
    }

    pub fn spanFrom(marker: usize): Span {
        return _.text.spanFrom(marker);
    }

    pub fn context(marker: usize): SpanContext {
        const lc = LineCol.compute(_.text.cursor.source, marker);
        const s = @min(marker, _.text.cursor.end);
        const e = @min(s + _.text.contextLen, _.text.cursor.end);
        return SpanContext.atFile(_.path, marker, lc.line, lc.col, _.text.cursor.source[s..e]);
    }

    pub fn formatLocation(marker: usize, buf: []u8): string {
        const lc = LineCol.compute(_.text.cursor.source, marker);
        return std.fmt.bufPrint(buf, "{s}:{d}:{d}", .{ _.path, lc.line, lc.col }) catch "?:?:?";
    }
}

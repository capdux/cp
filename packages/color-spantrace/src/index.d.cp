// Type definitions for CP

import { ThemeColor, stripAnsiCodes } from "../../color-eyre/src/index.cp";
import { exists, readFileSync } from "cap:fs";
export fn installThemeErrorMessage(): &[]u8;
export fn fgCodeOf(color: ThemeColor): u8;
export class Style {
    fg: ThemeColor?,
    is_bold: bool,
    is_dimmed: bool,
    is_italic: bool,
    is_underline: bool,
    fn new(): Style;
    fn purple(): Style;
    fn white(): Style;
    fn red(): Style;
    fn blue(): Style;
    fn brightRed(): Style;
    fn brightCyan(): Style;
    fn fgColor(color: ThemeColor): Style;
    fn bold(): Style;
    fn dimmed(): Style;
    fn italic(): Style;
    fn underline(): Style;
    fn isPlain(): bool;
    fn writeStyled(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), text: &[]u8): !void;
}

export fn style(): Style;
export class Theme {
    file: Style,
    line_number: Style,
    target: Style,
    fields: Style,
    active_line: Style,
    fn new(): Theme;
    fn dark(): Theme;
    fn light(): Theme;
    fn withFile(s: Style): Theme;
    fn withLineNumber(s: Style): Theme;
    fn withTarget(s: Style): Theme;
    fn withFields(s: Style): Theme;
    fn withActiveLine(s: Style): Theme;
}

export fn setTheme(theme: Theme): void ! InstallThemeError;
export fn getOrInitTheme(): Theme;
export fn isThemeSet(): bool;
export fn resetTheme();
export class SpanMetadata {
    target: &[]u8,
    name: &[]u8,
    file: (&[]u8)?,
    line: u32?,
}

export class SpanEntry {
    metadata: SpanMetadata,
    fields: &[]u8,
}

export class SpanTrace {
    spans: &[]SpanEntry,
    fn empty(): SpanTrace;
    fn fromEntries(entries: &[]SpanEntry): SpanTrace;
    fn len(): usize;
    fn isEmpty(): bool;
}

export enum Verbosity {
    Minimal,
    Medium,
    Full
}

export class Frame {
    metadata: SpanMetadata,
    fields: &[]u8,
    theme: Theme,
    fn print(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), i: u32): !void;
    fn printHeader(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), i: u32): !void;
    fn printFields(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn printSourceLocation(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn printSourceIfAvail(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class ColorSpanTrace {
    span_trace: SpanTrace,
    theme: Theme,
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn formatWithVerbosity(alloc: std.mem.Allocator, verbosity: Verbosity): ![]u8;
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), verbosity: Verbosity): !void;
}

export fn colorize(span_trace: SpanTrace): ColorSpanTrace;
export fn colorizeWithTheme(span_trace: SpanTrace, theme: Theme): ColorSpanTrace;
export fn stripColor(alloc: std.mem.Allocator, text: &[]u8): ![]u8;

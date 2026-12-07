// Type definitions for CP

import { isSpace, eqIgnoreCase } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
export enum Style {
    js,
    html
}

export class Options {
    style: Style,
    preserveLineEndings: bool,
    trim: bool,
    fn fromStyle(style_name: string): Options;
}

export fn isJsUnicodeSpace(cp: u32): bool;
export fn matchWhitespaceAt(value: string, pos: usize, style: Style): usize;
export fn replaceLineEnding(run: string): string;
export fn replaceRun(run: string, start: usize, end: usize, total_len: usize, options: Options): string;
export fn collapseWhiteSpace(allocator: std.mem.Allocator, value: string, options: Options): ![]u8;

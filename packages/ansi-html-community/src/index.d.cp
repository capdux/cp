// Type definitions for CP

import { hasAnsi } from "cap:ansi";
import { isDigit, strEq } from "cap:ascii";
export class Colors {
    reset_fg: string,
    reset_bg: string,
    black: string,
    red: string,
    green: string,
    yellow: string,
    blue: string,
    magenta: string,
    cyan: string,
    lightgrey: string,
    darkgrey: string,
}

export class ColorOverrides {
    reset_fg: string?,
    reset_bg: string?,
    black: string?,
    red: string?,
    green: string?,
    yellow: string?,
    blue: string?,
    magenta: string?,
    cyan: string?,
    lightgrey: string?,
    darkgrey: string?,
}

export class AnsiHtml {
    colors: Colors,
    fn init(): AnsiHtml;
    fn setColors(_: auto, overrides: ColorOverrides);
    fn reset(_: auto);
    fn styleColor(code: u32): string?;
    fn writeOpenTag(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), seq: string): !bool;
    fn closeTag(seq: string): string?;
    fn convert(alloc: std.mem.Allocator, text: string): ![]u8;
}

export fn containsSeq(items: &[]string, seq: string): bool;
export fn isOpenSeq(seq: string): bool;
export fn ansiHtml(alloc: std.mem.Allocator, text: string): ![]u8;

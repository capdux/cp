// Type definitions for CP

import { VinylFile, TaskPlugin } from "cap:task";
export class PurgeOptions {
    safelist: &[]&[]u8,
    preserve_keyframes: bool,
    preserve_font_face: bool,
}

export fn isIdentChar(c: u8): bool;
export fn isCssIdentChar(c: u8): bool;
export fn collectContentTokens(alloc: std.mem.Allocator, contents: &[]&[]u8, safelist: &[]&[]u8): !std.StringHashMap(void);
export fn isSingleSelectorUsed(sel: &[]u8, tokens: &std.StringHashMap(void)): bool;
export fn filterSelectorList(alloc: std.mem.Allocator, selector_list: &[]u8, tokens: &std.StringHashMap(void)): ![]u8;
export fn findMatchingBrace(css: &[]u8, open_idx: usize): usize?;
export fn purgeBlock(alloc: std.mem.Allocator, css: &[]u8, tokens: &std.StringHashMap(void), opts: PurgeOptions, out: &mut std.ArrayList(u8)): !void;
export fn purge(alloc: std.mem.Allocator, css: &[]u8, contents: &[]&[]u8, opts: PurgeOptions): ![]u8;
export fn purgeBundleHook(alloc: std.mem.Allocator, files: &mut std.ArrayList(VinylFile)): void ! AnyErr;
export fn purgeCssPlugin(): TaskPlugin;

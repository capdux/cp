// Type definitions for CP

import { HtmlToTextError, SelectorFormat, BaseOrderBy, LongWordSplitOptions, LimitsOptions, BaseElementsOptions, EncodeRule, FormatOptions, SelectorDef, Options, composeSelectors } from "./options.cp";
import { parseHtml, findBaseElements } from "./dom.cp";
import { BlockTextBuilder } from "./block_builder.cp";
import { WalkContext, walkChildren } from "./formatters.cp";
import { applyEncodeRules } from "./helpers.cp";
export class CompiledConverter {
    alloc: std.mem.Allocator,
    options: Options,
    selectors: []SelectorDef,
    fn deinit(_: auto);
    fn convert(alloc: std.mem.Allocator, html: &[]u8): []u8 ! HtmlToTextError;
}

export fn compile(alloc: std.mem.Allocator, options: Options): CompiledConverter ! HtmlToTextError;
export fn convert(alloc: std.mem.Allocator, html: &[]u8, options: Options): []u8 ! HtmlToTextError;
export fn htmlToText(alloc: std.mem.Allocator, html: &[]u8, options: Options): []u8 ! HtmlToTextError;

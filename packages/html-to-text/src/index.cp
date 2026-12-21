// Source: npm/html-to-text@10.0.1 (https://github.com/html-to-text/node-html-to-text, MIT) | Upstream LOC: 2172 -> CP LOC: 2301 (105.9%)
const std = @import("std");
import {
    HtmlToTextError,
    SelectorFormat,
    BaseOrderBy,
    LongWordSplitOptions,
    LimitsOptions,
    BaseElementsOptions,
    EncodeRule,
    FormatOptions,
    SelectorDef,
    Options,
    composeSelectors,
} from "./options.cp";
import { parseHtml, findBaseElements } from "./dom.cp";
import { BlockTextBuilder } from "./block_builder.cp";
import { WalkContext, walkChildren } from "./formatters.cp";
import { applyEncodeRules } from "./helpers.cp";

export {
    HtmlToTextError,
    SelectorFormat,
    BaseOrderBy,
    LongWordSplitOptions,
    LimitsOptions,
    BaseElementsOptions,
    EncodeRule,
    FormatOptions,
    SelectorDef,
    Options,
};

pub struct CompiledConverter {
    alloc: std.mem.Allocator,
    options: Options,
    selectors: []SelectorDef,

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.selectors); }
    }

    /// Convert an HTML document string into plain text using the pre-compiled options and selectors.
    pub fn convert(alloc: std.mem.Allocator, html: []const u8): ([]u8) ! HtmlToTextError {
        if (html.len == 0) return unsafe { alloc.dupe(u8, "") };
        let input = html;
        let truncated = false;
        if (_.options.limits.max_input_length > 0 && input.len > _.options.limits.max_input_length) {
            input = input[0.._.options.limits.max_input_length];
            truncated = true;
        }

        const doc = try parseHtml(alloc, input, _.options.decode_entities);
        defer {
            doc.deinit(alloc);
            unsafe { alloc.destroy(doc); }
        }

        let bases = try findBaseElements(alloc, doc, _.options.base_elements, _.options.limits.max_base_elements);
        defer bases.deinit(alloc);

        let builder = try BlockTextBuilder.init(alloc, &_.options);
        defer builder.deinit();

        let ctx = WalkContext {
            alloc: alloc,
            options: &_.options,
            selectors: _.selectors,
        };
        try walkChildren(&ctx, bases.items, &builder);

        let raw_out = try builder.buildString();
        if (truncated && _.options.limits.ellipsis.len > 0) {
            const with_ellipsis = try std.fmt.allocPrint(alloc, "{s}{s}", .{ raw_out, _.options.limits.ellipsis });
            unsafe { alloc.free(raw_out); }
            raw_out = with_ellipsis;
        }
        if (_.options.encode_characters.len > 0) {
            const encoded = try applyEncodeRules(alloc, raw_out, _.options.encode_characters);
            unsafe { alloc.free(raw_out); }
            return encoded;
        }
        return raw_out;
    }
}

/// Pre-compile options and selector rules into a reusable `CompiledConverter`.
pub fn compile(alloc: std.mem.Allocator, options: Options): CompiledConverter ! HtmlToTextError {
    const selectors = try composeSelectors(alloc, options.selectors);
    return CompiledConverter {
        alloc: alloc,
        options: options,
        selectors: selectors,
    };
}

/// Convert HTML string to plain text with the given options.
pub fn convert(alloc: std.mem.Allocator, html: []const u8, options: Options): ([]u8) ! HtmlToTextError {
    let converter = try compile(alloc, options);
    defer converter.deinit();
    return converter.convert(alloc, html);
}

/// Alias for `convert` (matches upstream `export { convert as htmlToText }`).
pub fn htmlToText(alloc: std.mem.Allocator, html: []const u8, options: Options): ([]u8) ! HtmlToTextError {
    return convert(alloc, html, options);
}

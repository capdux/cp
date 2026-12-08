// Type definitions for CP

import { MAX_IFRAME_FALLBACK_DEPTH, SanitizeError, DisallowedTagsMode, HtmlAttr, TagTransform, FrameInfo, MEDIA_TAGS, SVG_ANIMATION_TAGS, SanitizeOptions, listContains, listContainsIgnoreCase } from "./defaults.cp";
import { isAsciiSpace, trimAscii, toLowerAlloc, isValidHtmlAttributeName, matchGlob, escapeHtmlAlloc, unescapeHtmlAlloc, isAlwaysUrlAttribute, isNaughtyHref, isAllowedIframeUrl, sanitizeSrcset, filterClasses, filterStyleAttribute, replaceCdataOutsideXml } from "./helpers.cp";
export class Frame {
    tag: []u8,
    tag_position: usize,
    opening_tag_length: usize,
    attrib_count: usize,
    text: std.ArrayList(u8),
    media_children_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedTag {
    name: []u8,
    is_closing: bool,
    self_closing: bool,
    attrs: std.ArrayList(HtmlAttr),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isTagAllowed(name: &[]u8, options: SanitizeOptions): bool;
export fn findTransform(name: &[]u8, options: SanitizeOptions): TagTransform?;
export fn isAttrAllowedForTag(tag_name: &[]u8, attr_name: &[]u8, attr_val: &[]u8, options: SanitizeOptions): bool;
export fn isUrlAttribute(attr_name: &[]u8, options: SanitizeOptions): bool;
export class ParseTagResult {
    found: bool,
    tag: ParsedTag,
    next_pos: usize,
}

export fn parseTagAt(alloc: std.mem.Allocator, input: &[]u8, start: usize, options: SanitizeOptions): ParseTagResult ! SanitizeError;
export fn findClosingTag(input: &[]u8, start_pos: usize, tag_name: &[]u8): usize?;
export fn sanitizeHtml(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions): []u8 ! SanitizeError;
export fn sanitizeHtmlInternal(alloc: std.mem.Allocator, dirty: &[]u8, options: SanitizeOptions, base_depth: usize, iframe_fallback_depth: usize): []u8 ! SanitizeError;

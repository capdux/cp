// Type definitions for CP

import { VoidTag, isClosedByOpening, isClosedByClosing, isClosedByClosingExceptP } from "./void_tag.cp";
import { Node, NodeType, Range, Attribute, DOMTokenList, decodeEntitiesAlloc, encodeEntitiesAlloc, trimText, isWhitespaceText } from "./dom.cp";
import { matches, closest, querySelector as selectorQueryOne, querySelectorAll as selectorQueryAll } from "./selector.cp";
export class BlockTextElements {
    script: bool,
    noscript: bool,
    style: bool,
    pre: bool,
    fn isBlockText(tag: &[]u8): bool;
    fn shouldKeepContent(tag: &[]u8): bool;
}

export class ParseOptions {
    lower_case_tag_name: bool,
    comment: bool,
    fix_nested_a_tags: bool,
    parse_none_closed_tags: bool,
    preserve_tag_nesting: bool,
    close_all_by_closing: bool,
    void_tag_closing_slash: bool,
    custom_void_tags: (&[]&[]u8)?,
    block_text_elements: BlockTextElements,
    fn default(): ParseOptions;
}

export class ParsedDocument {
    root: &mut Node,
    arena: std.heap.ArenaAllocator,
    fn deinit(_: auto);
    fn allocator(_: auto): std.mem.Allocator;
    fn querySelector(alloc: std.mem.Allocator, selector: &[]u8): !(&mut Node)?;
    fn querySelectorAll(alloc: std.mem.Allocator, selector: &[]u8): ![]&mut Node;
    fn getElementById(id: &[]u8): (&mut Node)?;
    fn getElementsByTagName(alloc: std.mem.Allocator, tag: &[]u8): ![]&mut Node;
    fn text(alloc: std.mem.Allocator): ![]u8;
    fn structuredText(alloc: std.mem.Allocator): ![]u8;
    fn innerHTML(alloc: std.mem.Allocator): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn findTagEnd(data: &[]u8, start: usize): usize?;
export fn findClosingTag(data: &[]u8, tag: &[]u8, start_pos: usize): usize?;
export fn reparentChildren(arena: std.mem.Allocator, source: &mut Node, parent: &mut Node): !void;
export fn baseParse(arena: std.mem.Allocator, data: &[]u8, options: ParseOptions, out_stack: &mut std.ArrayListUnmanaged(*Node)): !&mut Node;
export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParsedDocument;
export fn valid(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !bool;

// Type definitions for CP

import { BlockMarkers, DEFAULT_MARKERS, Spacing, Tokens, Line, Spec, Block, ParseOptions, isSpaceStr, splitSpace, splitCR, trimEnd, seedTokens, seedSpec, seedBlock, countSubstring, hasTagPrefix, freeBlocks } from "./primitives.cp";
import { tokenizeTag, tokenizeType, tokenizeName, tokenizeDescription, joinDescriptions } from "./tokenizers.cp";
export fn isEmptyComment(rest: &[]u8, markers: BlockMarkers): bool;
export fn extractRawBlocks(allocator: std.mem.Allocator, source: &[]u8, opts: ParseOptions): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line));
export fn splitBlockSections(allocator: std.mem.Allocator, lines: &[]Line, fence: &[]u8): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line));
export fn parse(allocator: std.mem.Allocator, source: &[]u8, opts: ParseOptions): ![]Block;
export fn joinTokens(allocator: std.mem.Allocator, t: Tokens): ![]u8;
export fn stringify(allocator: std.mem.Allocator, block: Block): ![]u8;
export fn tokenFieldValue(t: Tokens, col: usize): &[]u8;
export fn formatRepr(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn appendPadded(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), s: &[]u8, width: usize): !void;
export fn inspect(allocator: std.mem.Allocator, block: Block): ![]u8;
export fn makeSpacesOwned(allocator: std.mem.Allocator, block: &mut Block, count: usize): !&[]u8;
export fn transformIndent(allocator: std.mem.Allocator, block: &mut Block, pos: usize): !void;
export fn transformCrlf(block: &mut Block, use_crlf: bool);
export fn transformAlign(allocator: std.mem.Allocator, block: &mut Block, markers: BlockMarkers): !void;

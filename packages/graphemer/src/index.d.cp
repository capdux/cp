// Type definitions for CP

import { grapheme_category, GraphemeCat, decode_utf8_at } from "unicode-segmentation";
import { ClusterBreak, BreakType, EXTENDED_PICTOGRAPHIC } from "./boundaries.cp";
import { GraphemerHelper } from "./helper.cp";
import { GraphemerIterator } from "./iterator.cp";
export class Graphemer {
    fn init(): Graphemer;
    fn getGraphemeBreakProperty(code: u32): ClusterBreak;
    fn getEmojiProperty(code: u32): u8;
    fn nextBreak(str: &[]u8, index: usize): usize;
    fn splitGraphemes(alloc: std.mem.Allocator, str: &[]u8): ![]&[]u8;
    fn iterateGraphemes(str: &[]u8): GraphemerIterator;
    fn countGraphemes(str: &[]u8): usize;
}


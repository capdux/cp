// Type definitions for CP

import { decodeCodepoint } from "cap:utf8";
import { UNICODE_VERSION, BK, CR, LF, NL, SG, WJ, SP, ZW, ZWJ, HY, NS, AI, AL, CJ, HL, RI, SA, OP, QU, GL, CL, CP, EX, IS, SY, CM, AK, AP, AS, VF, VI, XX, NU, CB, B2, HH, CLASS_MASK, INITIAL_PUNCTUATION, FINAL_PUNCTUATION, EAST_ASIAN, UNASSIGNED_EXTENDED_PICTOGRAPHIC, isAlphabetic } from "./classes.cp";
import { BREAK, QUOTE_CONTEXT, HYPHEN_CONTEXT, NUMERIC_CONTEXT, AKSARA_CONTEXT, BRACKET_CONTEXT, RI_CONTEXT, EMOJI_CONTEXT, lookupPairDecision } from "./pair_table.cp";
import { classifyCodePoint } from "./classifier.cp";
export fn isQuoteStart(c: u8): bool;
export fn isQuoteEnd(c: u8): bool;
export fn isCombiningException(c: u8): bool;
export fn isHyphenStart(c: u8): bool;
export fn isClosingClass(c: u8): bool;
export class CharContext {
    kind: u8,
    code_point: u32,
    east_asian: bool,
    initial_punctuation: bool,
    final_quote: bool,
    unassigned_ext_picto: bool,
    numeric: bool,
    numeric_close: bool,
    regional_indicators: u32,
    initial_quote: bool,
}

export fn isAksaraCtx(ctx: CharContext?): bool;
export fn mapClass(c: u8): u8;
export fn mapFirst(c: u8): u8;
export class Break {
    position: usize,
    required: bool,
}

export class BreakSlice {
    position: usize,
    required: bool,
    substring: string,
}

export class LineBreaker {
    text: string,
    pos: usize,
    last_pos: usize,
    slice_start: usize,
    cur_class: u8?,
    next_class: u8,
    lb8a: bool,
    ctx_idx: usize?,
    prev_ctx_idx: usize?,
    left_ctx_idx: usize?,
    before_left_ctx_idx: usize?,
    contexts: [3]CharContext,
    fn init(text: string): LineBreaker;
    fn nextCodePoint(_: auto): u32;
    fn nextCharClass(_: auto): u8;
    fn followingValue(offset_in: usize): i32;
    fn followingEastAsian(): bool;
    fn followingClass(offset_in: usize): i32;
    fn getContextualBreak(decision: u8): bool;
    fn getRuleBreak(last_class: u8): bool;
    fn getSimpleBreak(_: auto): bool?;
    fn nextBreak(_: auto): Break?;
    fn nextSlice(_: auto): BreakSlice?;
}


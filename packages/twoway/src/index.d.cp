// Type definitions for CP

import { TwoWaySearcher, MatchSpan, SearchStep } from "./two_way.cp";
import { simdFindByte, simdRfindByte, findInnerSimd, simdSliceEql } from "./simd.cp";
export fn find_bytes(text: &[]u8, pattern: &[]u8): usize?;
export fn find_str(text: &[]u8, pattern: &[]u8): usize?;
export fn rfind_bytes(text: &[]u8, pattern: &[]u8): usize?;
export fn rfind_str(text: &[]u8, pattern: &[]u8): usize?;
export fn findBytes(text: &[]u8, pattern: &[]u8): usize?;
export fn rfindBytes(text: &[]u8, pattern: &[]u8): usize?;
export fn findStr(text: &[]u8, pattern: &[]u8): usize?;
export fn rfindStr(text: &[]u8, pattern: &[]u8): usize?;
export fn containsBytes(text: &[]u8, pattern: &[]u8): bool;
export fn containsStr(text: &[]u8, pattern: &[]u8): bool;
export fn isPrefixOf(pattern: &[]u8, text: &[]u8): bool;
export fn isSuffixOf(pattern: &[]u8, text: &[]u8): bool;
export fn countMatches(text: &[]u8, pattern: &[]u8): usize;
export class StrSearcher {
    haystack: &[]u8,
    needle: &[]u8,
    is_empty_needle: bool,
    empty_pos: usize,
    empty_end: usize,
    empty_match_fw: bool,
    empty_match_bw: bool,
    two_way: TwoWaySearcher,
    fn new(haystack: &[]u8, needle: &[]u8): StrSearcher;
    fn next(_: auto): SearchStep;
    fn nextBack(_: auto): SearchStep;
    fn nextMatch(_: auto): MatchSpan?;
    fn nextMatchBack(_: auto): MatchSpan?;
}

export class MatchIter {
    haystack: &[]u8,
    needle: &[]u8,
    searcher: TwoWaySearcher,
    is_long: bool,
    done: bool,
    fn init(haystack: &[]u8, needle: &[]u8): MatchIter;
    fn next(_: auto): usize?;
}

export class RevMatchIter {
    haystack: &[]u8,
    needle: &[]u8,
    searcher: TwoWaySearcher,
    is_long: bool,
    done: bool,
    fn init(haystack: &[]u8, needle: &[]u8): RevMatchIter;
    fn next(_: auto): usize?;
}

export class OverlappingMatchIter {
    haystack: &[]u8,
    needle: &[]u8,
    searcher: TwoWaySearcher,
    is_long: bool,
    done: bool,
    fn init(haystack: &[]u8, needle: &[]u8): OverlappingMatchIter;
    fn next(_: auto): usize?;
}

export fn findBytesPureTwoWay(text: &[]u8, pattern: &[]u8): usize?;

// Type definitions for CP

export fn isGapChar(c: u8): bool;
export fn isSpaceChar(c: u8): bool;
export fn countGaps(slice: &[]u8): usize;
export fn countSpaces(slice: &[]u8): usize;
export fn formatInputAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn indexOfCharFrom(haystack: &[]u8, needle: u8, start: usize): usize?;
export fn powPenalty(base: f64, exp: usize): f64;
export fn commandScoreInner(text: &[]u8, abbreviation: &[]u8, lowerText: &[]u8, lowerAbbreviation: &[]u8, stringIndex: usize, abbreviationIndex: usize, memo: &mut MemoTable): f64;
export fn commandScore(alloc: std.mem.Allocator, text: &[]u8, abbreviation: &[]u8, aliases: &[]&[]u8): !f64;
export fn defaultFilter(alloc: std.mem.Allocator, value: &[]u8, search: &[]u8, keywords: &[]&[]u8): f64;
export fn normalizeValueAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn normalizeValueInto(raw: &[]u8, buf: []u8): &[]u8;
import { StoreListenerFn } from "./types";
import { defaultFilter } from "./command_score";
import { CommandFilterFn, OnValueChangeFn, OnSelectFn, KeyEvent, CommandOptions, ItemOptions, GroupOptions, LoadingProps, InputSnapshot, ListSnapshot, DialogState, normalizeValueAlloc } from "./types";
import { CommandStore } from "./store";

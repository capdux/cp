// Type definitions for CP

import { Pattern, Case, WildmatchMode, Mapping, SearchList, stripBaseHandleRecomputeBasenamePos, rfindByte } from "gix-glob";
export enum Kind {
    Expendable,
    Precious
}

export class ParsedLine {
    pattern: Pattern,
    line_no: usize,
    kind: Kind,
}

export fn bomLen(buf: &[]u8): usize;
export fn truncateNonEscapedTrailingSpaces(buf: &[]u8): &[]u8;
export class Lines {
    remaining: &[]u8,
    line_no: usize,
    support_precious: bool,
    fn new(buf: &[]u8, support_precious: bool): Lines;
    fn nextRawLine(_: auto): (&[]u8)?;
    fn next(_: auto): ParsedLine?;
}

export fn parse(bytes: &[]u8, support_precious: bool): Lines;
export class Match {
    pattern: &Pattern,
    source: (&[]u8)?,
    kind: Kind,
    sequence_number: usize,
}

export class Ignore {
    support_precious: bool,
    fn default(): Ignore;
    fn new(support_precious: bool): Ignore;
    fn bytesToPatterns(alloc: std.mem.Allocator, bytes: &[]u8, source: &[]u8): !std.ArrayListUnmanaged(Mapping<Kind>);
}

export fn patternMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;
export fn matchListRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;
export fn patternIdxMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): usize?;
export class Search {
    patterns: std.ArrayListUnmanaged(SearchList<Kind>),
    alloc: std.mem.Allocator,
    fn default(alloc: std.mem.Allocator): Search;
    fn deinit(_: auto);
    fn fromOverrides(alloc: std.mem.Allocator, override_patterns: &[]&[]u8, ignore_cfg: Ignore): !Search;
    fn addPatternsBuffer(_: auto, bytes: &[]u8, source: &[]u8, root: (&[]u8)?, ignore_cfg: Ignore): !void;
    fn patternMatchingRelativePath(relative_path: &[]u8, is_dir: bool?, case: Case): Match?;
}


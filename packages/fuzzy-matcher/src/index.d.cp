// Type definitions for CP

export enum CaseMatching {
    Respect,
    Ignore,
    Smart
}

export class MatchResult {
    allocator: std.mem.Allocator,
    score: ScoreType,
    indices: []IndexType,
    fn deinit(_: auto);
}

export fn decodeUtf8Chars(allocator: std.mem.Allocator, s: &[]u8): ![]u21;
export fn charEqual(a: u21, b: u21, case_sensitive: bool): bool;
export fn cheapMatches(allocator: std.mem.Allocator, choice: &[]u21, pattern: &[]u21, case_sensitive: bool): !([]usize)?;
export enum CharType {
    NonWord,
    Lower,
    Upper,
    Number
}

export fn charTypeOf(ch: u21): CharType;
export enum CharRole {
    Tail,
    Head
}

export fn charRole(prev: u21, cur: u21): CharRole;
export fn wrapMatches(allocator: std.mem.Allocator, line: &[]u8, indices: &[]IndexType): ![]u8;
export class ClangdMatcher {
    case_mode: CaseMatching,
    use_cache: bool,
    fn default(): ClangdMatcher;
    fn ignoreCase(): ClangdMatcher;
    fn smartCase(): ClangdMatcher;
    fn respectCase(): ClangdMatcher;
    fn setUseCache(enable: bool): ClangdMatcher;
    fn isCaseSensitive(pattern: &[]u8): bool;
    fn fuzzyIndices(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !MatchResult?;
    fn fuzzyMatch(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !ScoreType?;
}

export fn clangdFuzzyIndices(allocator: std.mem.Allocator, line: &[]u8, pattern: &[]u8): !MatchResult?;
export fn clangdFuzzyMatch(allocator: std.mem.Allocator, line: &[]u8, pattern: &[]u8): !ScoreType?;
export fn skimV1FuzzyMatch(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !ScoreType?;
export fn skimV1FuzzyIndices(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !MatchResult?;
export class SkimMatcher {
    fn default(): SkimMatcher;
    fn fuzzyIndices(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !MatchResult?;
    fn fuzzyMatch(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !ScoreType?;
}

export class SkimScoreConfig {
    score_match: i32,
    gap_start: i32,
    gap_extension: i32,
    bonus_first_char_multiplier: i32,
    bonus_head: i32,
    bonus_break: i32,
    bonus_camel: i32,
    bonus_consecutive: i32,
    penalty_case_mismatch: i32,
    fn default(): SkimScoreConfig;
}

export class SkimMatcherV2 {
    debug_mode: bool,
    config: SkimScoreConfig,
    elem_limit: usize,
    case_mode: CaseMatching,
    cache_enabled: bool,
    fn default(): SkimMatcherV2;
    fn scoreConfig(cfg: SkimScoreConfig): SkimMatcherV2;
    fn elementLimit(elements: usize): SkimMatcherV2;
    fn ignoreCase(): SkimMatcherV2;
    fn smartCase(): SkimMatcherV2;
    fn respectCase(): SkimMatcherV2;
    fn useCache(enable: bool): SkimMatcherV2;
    fn debug(enable: bool): SkimMatcherV2;
    fn inPlaceBonus(prev_char_type: SkimCharType, char_type: SkimCharType): i32;
    fn buildInPlaceBonus(choice: &[]u21, b: []i32);
    fn adjustRowIdx(row_idx: usize, compressed: bool): usize;
    fn calculateMatchScore(c: u21, p: u21, case_sensitive: bool): u16?;
    fn buildScoreMatrix(allocator: std.mem.Allocator, m: &mut ScoreMatrix, choice: &[]u21, pattern: &[]u21, first_match_indices: &[]usize, compressed: bool, case_sensitive: bool): !void;
    fn calculateScoreWithPos(allocator: std.mem.Allocator, choice: &[]u21, pattern: &[]u21, start_idx: usize, end_idx: usize, case_sensitive: bool, with_pos: bool): !MatchResult;
    fn simpleMatch(allocator: std.mem.Allocator, choice: &[]u21, pattern: &[]u21, first_match_indices: &[]usize, case_sensitive: bool, with_pos: bool): !MatchResult?;
    fn fuzzy(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8, with_pos: bool): !MatchResult?;
    fn fuzzyIndices(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !MatchResult?;
    fn fuzzyMatch(allocator: std.mem.Allocator, choice: &[]u8, pattern: &[]u8): !ScoreType?;
}


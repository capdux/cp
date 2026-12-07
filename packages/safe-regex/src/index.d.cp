// Type definitions for CP

export class AnalyzerOptions {
    heuristic_replimit: usize,
    fn init(heuristic_replimit: usize): AnalyzerOptions;
}

export class SafeRegexOptions {
    limit: usize?,
}

export class RegexMetrics {
    star_height: usize,
    repetitions: usize,
    valid: bool,
}

export error RegexParseError { UnexpectedEnd, UnmatchedParen, UnclosedCharClass, NothingToRepeat, InvalidQuantifierRange, TrailingBackslash, InvalidGroupPrefix }

export class RegexParser {
    src: &[]u8,
    pos: usize,
    total_reps: usize,
    fn peek(_: auto): u8?;
    fn advance(_: auto): u8?;
    fn parseDisjunction(_: auto): usize ! RegexParseError;
    fn parseAlternative(_: auto): usize ! RegexParseError;
    fn parseTerm(_: auto): usize ! RegexParseError;
    fn parseCharClass(_: auto): void ! RegexParseError;
    fn parseEscape(_: auto): void ! RegexParseError;
    fn tryParseQuantifier(_: auto): bool ! RegexParseError;
    fn tryParseBraceQuantifier(_: auto): bool ! RegexParseError;
}

export fn isHexDigit(c: u8): bool;
export fn analyzeRegex(pattern: string): RegexMetrics;
export class HeuristicAnalyzer {
    options: AnalyzerOptions,
    fn init(options: AnalyzerOptions): HeuristicAnalyzer;
    fn isVulnerable(_: auto, pattern: string): bool;
    fn measureStarHeight(_: auto, pattern: string): usize?;
    fn measureRepetitions(_: auto, pattern: string): usize?;
}

export fn safeRegex(pattern: string): bool;
export fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool;

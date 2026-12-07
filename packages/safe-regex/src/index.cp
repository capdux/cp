// Source: npm/safe-regex@2.1.1 (https://github.com/davisjam/safe-regex, MIT) | Upstream LOC: 232 -> CP LOC: 442 (191%)
const std = @import("std");

/// Default maximum allowed repetition count before flagging a pattern.
pub const DEFAULT_SAFE_REP_LIMIT: usize = 25;

/// Return constant indicating the regular expression passed all safety heuristics.
pub const RET_IS_SAFE: bool = true;

/// Return constant indicating the regular expression failed a safety heuristic or failed to parse.
pub const RET_IS_VULNERABLE: bool = false;

/// Generic options passed to analyzers (ported from `lib/analyzer.js`).
pub struct AnalyzerOptions {
    /// Maximum repetition count allowed by `HeuristicAnalyzer`.
    pub heuristic_replimit: usize = DEFAULT_SAFE_REP_LIMIT,

    pub static fn init(heuristic_replimit: usize): AnalyzerOptions {
        return AnalyzerOptions {
            heuristic_replimit: heuristic_replimit,
        };
    }
}

/// Top-level options accepted by `safeRegexWithOptions`.
pub struct SafeRegexOptions {
    /// Maximum allowed repetition nodes (defaults to `DEFAULT_SAFE_REP_LIMIT` = 25).
    pub limit: usize? = null,
}

/// Structural metrics extracted from parsing a regular expression.
pub struct RegexMetrics {
    /// Maximum observed nesting depth of repetition quantifiers (star height).
    pub star_height: usize,
    /// Total number of repetition quantifier nodes in the pattern.
    pub repetitions: usize,
    /// `true` if the pattern parsed cleanly as a valid JavaScript RegExp.
    pub valid: bool,
}

/// Errors raised internally by the regex parser on malformed syntax.
pub error RegexParseError {
    UnexpectedEnd,
    UnmatchedParen,
    UnclosedCharClass,
    NothingToRepeat,
    InvalidQuantifierRange,
    TrailingBackslash,
    InvalidGroupPrefix,
}

/// Internal recursive-descent JavaScript RegExp parser that computes
/// star height and total repetition count in a single pass.
struct RegexParser {
    src: []const u8,
    pos: usize,
    total_reps: usize,

    fn peek(*_): u8? {
        if (_.pos >= _.src.len) {
            return null;
        }
        return _.src[_.pos];
    }

    fn advance(*_): u8? {
        if (_.pos >= _.src.len) {
            return null;
        }
        const c = _.src[_.pos];
        _.pos += 1;
        return c;
    }

    /// Parses a full alternation (`branch | branch | ...`) and returns its max star height.
    fn parseDisjunction(*_): RegexParseError!usize {
        let max_h = try _.parseAlternative();
        while (c := _.peek()) {
            if (c != '|') {
                break;
            }
            _.pos += 1;
            const h = try _.parseAlternative();
            if (h > max_h) {
                max_h = h;
            }
        }
        return max_h;
    }

    /// Parses a sequence of terms until `|` or `)` or EOF. Returns max star height.
    fn parseAlternative(*_): RegexParseError!usize {
        let max_h: usize = 0;
        while (c := _.peek()) {
            if (c == '|' || c == ')') {
                break;
            }
            const h = try _.parseTerm();
            if (h > max_h) {
                max_h = h;
            }
        }
        return max_h;
    }

    /// Parses a single atom (or assertion) followed by an optional quantifier.
    fn parseTerm(*_): RegexParseError!usize {
        const c = _.peek() orelse return 0;

        // Bare quantifier with no preceding atom is a syntax error
        if (c == '*' || c == '+' || c == '?') {
            return RegexParseError.NothingToRepeat;
        }

        // Anchors `^` and `$`
        if (c == '^' || c == '$') {
            _.pos += 1;
            if (try _.tryParseQuantifier()) {
                return RegexParseError.NothingToRepeat;
            }
            return 0;
        }

        let atom_h: usize = 0;
        let is_assertion = false;

        if (c == '(') {
            _.pos += 1;
            if (next := _.peek()) {
                if (next == '?') {
                    _.pos += 1;
                    const kind = _.advance() orelse return RegexParseError.InvalidGroupPrefix;
                    if (kind == ':' || kind == '=' || kind == '!') {
                        if (kind == '=' || kind == '!') {
                            is_assertion = true;
                        }
                    } else if (kind == '<') {
                        const after = _.peek() orelse return RegexParseError.InvalidGroupPrefix;
                        if (after == '=' || after == '!') {
                            _.pos += 1;
                            is_assertion = true;
                        } else {
                            // Named capture group `(?<name>...)`
                            let name_len: usize = 0;
                            while (nc := _.peek()) {
                                _.pos += 1;
                                if (nc == '>') {
                                    break;
                                }
                                name_len += 1;
                            }
                            if (name_len == 0) {
                                return RegexParseError.InvalidGroupPrefix;
                            }
                        }
                    } else {
                        return RegexParseError.InvalidGroupPrefix;
                    }
                }
            }
            atom_h = try _.parseDisjunction();
            const close = _.advance() orelse return RegexParseError.UnmatchedParen;
            if (close != ')') {
                return RegexParseError.UnmatchedParen;
            }
        } else if (c == '[') {
            try _.parseCharClass();
            atom_h = 0;
        } else if (c == '\\') {
            try _.parseEscape();
            atom_h = 0;
        } else if (c == '{') {
            // Check if `{n,m}` appears with nothing to repeat
            if (try _.tryParseBraceQuantifier()) {
                return RegexParseError.NothingToRepeat;
            }
            _.pos += 1;
            atom_h = 0;
        } else {
            _.pos += 1;
            atom_h = 0;
        }

        // Optional quantifier following atom
        if (try _.tryParseQuantifier()) {
            if (is_assertion) {
                // Lookaround assertions can still carry repetitions in some JS engines;
                // count the repetition consistently with regexp-tree.
                _.total_reps += 1;
                return atom_h + 1;
            }
            // Reject stacked quantifiers like `a**` or `a++`
            if (after_q := _.peek()) {
                if (after_q == '*' || after_q == '+' || after_q == '?') {
                    return RegexParseError.NothingToRepeat;
                }
            }
            _.total_reps += 1;
            return atom_h + 1;
        }

        return atom_h;
    }

    /// Parses a character class `[...]` including escapes and nested brackets.
    fn parseCharClass(*_): RegexParseError!void {
        // Consume '['
        _.pos += 1;
        if (first := _.peek()) {
            if (first == '^') {
                _.pos += 1;
            }
        }
        // In JS regex, `[]` is a valid empty char class; `[^]` too.
        while (c := _.peek()) {
            _.pos += 1;
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return RegexParseError.TrailingBackslash;
                }
                _.pos += 1;
            } else if (c == ']') {
                return;
            }
        }
        return RegexParseError.UnclosedCharClass;
    }

    /// Parses a backslash escape sequence.
    fn parseEscape(*_): RegexParseError!void {
        // Consume '\'
        _.pos += 1;
        const esc = _.advance() orelse return RegexParseError.TrailingBackslash;
        if (esc == 'x') {
            // Optional 2 hex digits
            if (_.pos + 2 <= _.src.len && isHexDigit(_.src[_.pos]) && isHexDigit(_.src[_.pos + 1])) {
                _.pos += 2;
            }
        } else if (esc == 'u') {
            if (nc := _.peek()) {
                if (nc == '{') {
                    _.pos += 1;
                    while (hc := _.peek()) {
                        _.pos += 1;
                        if (hc == '}') {
                            break;
                        }
                    }
                } else if (_.pos + 4 <= _.src.len) {
                    _.pos += 4;
                }
            }
        }
    }

    /// Attempts to consume a quantifier (`*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}`) plus optional lazy `?`.
    fn tryParseQuantifier(*_): RegexParseError!bool {
        const c = _.peek() orelse return false;
        if (c == '*' || c == '+' || c == '?') {
            _.pos += 1;
            if (lazy := _.peek()) {
                if (lazy == '?') {
                    _.pos += 1;
                }
            }
            return true;
        }
        if (c == '{') {
            if (try _.tryParseBraceQuantifier()) {
                if (lazy := _.peek()) {
                    if (lazy == '?') {
                        _.pos += 1;
                    }
                }
                return true;
            }
        }
        return false;
    }

    /// Parses `{n}`, `{n,}`, or `{n,m}`. Returns `false` (and restores `pos`) if not a valid brace quantifier.
    fn tryParseBraceQuantifier(*_): RegexParseError!bool {
        const saved = _.pos;
        if (_.peek() != '{') {
            return false;
        }
        _.pos += 1;

        const min_start = _.pos;
        let min_val: u64 = 0;
        while (d := _.peek()) {
            if (d < '0' || d > '9') {
                break;
            }
            min_val = min_val *| 10 +| @as(u64, @intCast(d - '0'));
            _.pos += 1;
        }
        if (_.pos == min_start) {
            _.pos = saved;
            return false;
        }

        const sep = _.peek() orelse {
            _.pos = saved;
            return false;
        };
        if (sep == '}') {
            _.pos += 1;
            return true;
        }
        if (sep != ',') {
            _.pos = saved;
            return false;
        }
        _.pos += 1;

        const max_start = _.pos;
        let max_val: u64 = 0;
        while (d := _.peek()) {
            if (d < '0' || d > '9') {
                break;
            }
            max_val = max_val *| 10 +| @as(u64, @intCast(d - '0'));
            _.pos += 1;
        }
        const close = _.peek() orelse {
            _.pos = saved;
            return false;
        };
        if (close != '}') {
            _.pos = saved;
            return false;
        }
        _.pos += 1;

        if (_.pos - 1 > max_start && max_val < min_val) {
            return RegexParseError.InvalidQuantifierRange;
        }
        return true;
    }
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Parses `pattern` and returns its star height, total repetition count, and syntax validity.
pub fn analyzeRegex(pattern: string): RegexMetrics {
    let parser = RegexParser {
        src: pattern,
        pos: 0,
        total_reps: 0,
    };
    const star_h = parser.parseDisjunction() catch {
        return RegexMetrics {
            star_height: 0,
            repetitions: 0,
            valid: false,
        };
    };
    // Unmatched closing parenthesis remaining in input
    if (parser.pos != parser.src.len) {
        return RegexMetrics {
            star_height: 0,
            repetitions: 0,
            valid: false,
        };
    }
    return RegexMetrics {
        star_height: star_h,
        repetitions: parser.total_reps,
        valid: true,
    };
}

/// Heuristic regular expression analyzer (ported 1:1 from `lib/heuristic-analyzer.js`).
/// Flags patterns with star height > 1 or repetition count > `options.heuristic_replimit`.
pub struct HeuristicAnalyzer {
    pub options: AnalyzerOptions,

    pub static fn init(options: AnalyzerOptions): HeuristicAnalyzer {
        return HeuristicAnalyzer {
            options: options,
        };
    }

    /// Returns `true` if `pattern` triggers either exponential-backtracking heuristic
    /// (star height > 1 or repetition count > `heuristic_replimit`) or fails to parse.
    pub fn isVulnerable(*_, pattern: string): bool {
        const metrics = analyzeRegex(pattern);
        if (!metrics.valid) {
            return true;
        }
        // Heuristic #1: Star height > 1
        if (metrics.star_height > 1) {
            return true;
        }
        // Heuristic #2: # repetitions > limit
        if (metrics.repetitions > _.options.heuristic_replimit) {
            return true;
        }
        return false;
    }

    /// Measures the maximum nesting depth of repetition quantifiers (star height).
    pub fn measureStarHeight(*_, pattern: string): usize? {
        const metrics = analyzeRegex(pattern);
        if (!metrics.valid) {
            return null;
        }
        return metrics.star_height;
    }

    /// Counts the total number of repetition quantifiers in `pattern`.
    pub fn measureRepetitions(*_, pattern: string): usize? {
        const metrics = analyzeRegex(pattern);
        if (!metrics.valid) {
            return null;
        }
        return metrics.repetitions;
    }
}

/// Returns `true` if `pattern` is considered safe under the default repetition limit (25),
/// or `false` if it is potentially catastrophic or syntactically invalid.
/// Mirrors `safeRegex(re)` from `safe-regex@2.1.1`.
pub fn safeRegex(pattern: string): bool {
    return safeRegexWithOptions(pattern, null);
}

/// Returns `true` if `pattern` is considered safe under `opts` (configurable `limit`),
/// or `false` if it is potentially catastrophic or syntactically invalid.
/// Mirrors `safeRegex(re, opts)` from `safe-regex@2.1.1`.
pub fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool {
    const limit = if (o := opts) (o.limit orelse DEFAULT_SAFE_REP_LIMIT) else DEFAULT_SAFE_REP_LIMIT;
    const analyzer_opts = AnalyzerOptions.init(limit);
    let analyzer = HeuristicAnalyzer.init(analyzer_opts);
    if (analyzer.isVulnerable(pattern)) {
        return RET_IS_VULNERABLE;
    }
    return RET_IS_SAFE;
}

// Source: npm/safe-regex@2.1.1 (https://github.com/davisjam/safe-regex, MIT) | Upstream LOC: 232 -> CP LOC: 235 (101.3%)
const std = @import("std");

pub const DEFAULT_SAFE_REP_LIMIT: usize = 25;
pub const RET_IS_SAFE: bool = true;
pub const RET_IS_VULNERABLE: bool = false;

pub struct AnalyzerOptions {
    pub heuristic_replimit: usize = DEFAULT_SAFE_REP_LIMIT,
    pub static fn init(heuristic_replimit: usize): AnalyzerOptions { return AnalyzerOptions { heuristic_replimit: heuristic_replimit }; }
}

pub struct SafeRegexOptions { pub limit: usize? = null }
pub struct RegexMetrics { pub star_height: usize, pub repetitions: usize, pub valid: bool }

pub error RegexParseError {
    UnexpectedEnd, UnmatchedParen, UnclosedCharClass, NothingToRepeat,
    InvalidQuantifierRange, TrailingBackslash, InvalidGroupPrefix,
}

struct RegexParser {
    src: []const u8,
    pos: usize,
    total_reps: usize,

    fn peek(*_): u8? { return if (_.pos >= _.src.len) null else _.src[_.pos]; }
    fn advance(*_): u8? {
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        _.pos += 1;
        return c;
    }

    fn parseDisjunction(*_): RegexParseError!usize {
        let max_h = try _.parseAlternative();
        while (c := _.peek()) {
            if (c != '|') break;
            _.pos += 1;
            const h = try _.parseAlternative();
            if (h > max_h) max_h = h;
        }
        return max_h;
    }

    fn parseAlternative(*_): RegexParseError!usize {
        let max_h: usize = 0;
        while (c := _.peek()) {
            if (c == '|' || c == ')') break;
            const h = try _.parseTerm();
            if (h > max_h) max_h = h;
        }
        return max_h;
    }

    fn parseTerm(*_): RegexParseError!usize {
        const c = _.peek() orelse return 0;
        if (c == '*' || c == '+' || c == '?') return RegexParseError.NothingToRepeat;
        if (c == '^' || c == '$') {
            _.pos += 1;
            if (try _.tryParseQuantifier()) return RegexParseError.NothingToRepeat;
            return 0;
        }

        let atom_h: usize = 0;
        let is_assertion = false;

        if (c == '(') {
            _.pos += 1;
            if (_.peek() == '?') {
                _.pos += 1;
                const kind = _.advance() orelse return RegexParseError.InvalidGroupPrefix;
                if (kind == ':' || kind == '=' || kind == '!') {
                    if (kind == '=' || kind == '!') is_assertion = true;
                } else if (kind == '<') {
                    const after = _.peek() orelse return RegexParseError.InvalidGroupPrefix;
                    if (after == '=' || after == '!') {
                        _.pos += 1;
                        is_assertion = true;
                    } else {
                        let name_len: usize = 0;
                        while (nc := _.peek()) {
                            _.pos += 1;
                            if (nc == '>') break;
                            name_len += 1;
                        }
                        if (name_len == 0) return RegexParseError.InvalidGroupPrefix;
                    }
                } else {
                    return RegexParseError.InvalidGroupPrefix;
                }
            }
            atom_h = try _.parseDisjunction();
            const close = _.advance() orelse return RegexParseError.UnmatchedParen;
            if (close != ')') return RegexParseError.UnmatchedParen;
        } else if (c == '[') {
            try _.parseCharClass();
        } else if (c == '\\') {
            try _.parseEscape();
        } else if (c == '{') {
            if (try _.tryParseBraceQuantifier()) return RegexParseError.NothingToRepeat;
            _.pos += 1;
        } else {
            _.pos += 1;
        }

        if (try _.tryParseQuantifier()) {
            if (is_assertion) {
                _.total_reps += 1;
                return atom_h + 1;
            }
            if (after_q := _.peek()) {
                if (after_q == '*' || after_q == '+' || after_q == '?') return RegexParseError.NothingToRepeat;
            }
            _.total_reps += 1;
            return atom_h + 1;
        }
        return atom_h;
    }

    fn parseCharClass(*_): RegexParseError!void {
        _.pos += 1;
        if (_.peek() == '^') _.pos += 1;
        while (c := _.peek()) {
            _.pos += 1;
            if (c == '\\') {
                if (_.pos >= _.src.len) return RegexParseError.TrailingBackslash;
                _.pos += 1;
            } else if (c == ']') {
                return;
            }
        }
        return RegexParseError.UnclosedCharClass;
    }

    fn parseEscape(*_): RegexParseError!void {
        _.pos += 1;
        const esc = _.advance() orelse return RegexParseError.TrailingBackslash;
        if (esc == 'x') {
            if (_.pos + 2 <= _.src.len && std.ascii.isHex(_.src[_.pos]) && std.ascii.isHex(_.src[_.pos + 1])) _.pos += 2;
        } else if (esc == 'u') {
            if (_.peek() == '{') {
                _.pos += 1;
                while (hc := _.peek()) {
                    _.pos += 1;
                    if (hc == '}') break;
                }
            } else if (_.pos + 4 <= _.src.len) {
                _.pos += 4;
            }
        }
    }

    fn tryParseQuantifier(*_): RegexParseError!bool {
        const c = _.peek() orelse return false;
        if (c == '*' || c == '+' || c == '?') {
            _.pos += 1;
            if (_.peek() == '?') _.pos += 1;
            return true;
        }
        if (c == '{' && try _.tryParseBraceQuantifier()) {
            if (_.peek() == '?') _.pos += 1;
            return true;
        }
        return false;
    }

    fn tryParseBraceQuantifier(*_): RegexParseError!bool {
        const saved = _.pos;
        if (_.peek() != '{') return false;
        _.pos += 1;

        const min_start = _.pos;
        let min_val: u64 = 0;
        while (d := _.peek()) {
            if (d < '0' || d > '9') break;
            min_val = min_val *| 10 +| @as(u64, @intCast(d - '0'));
            _.pos += 1;
        }
        if (_.pos == min_start) { _.pos = saved; return false; }

        const sep = _.peek() orelse { _.pos = saved; return false; };
        if (sep == '}') { _.pos += 1; return true; }
        if (sep != ',') { _.pos = saved; return false; }
        _.pos += 1;

        const max_start = _.pos;
        let max_val: u64 = 0;
        while (d := _.peek()) {
            if (d < '0' || d > '9') break;
            max_val = max_val *| 10 +| @as(u64, @intCast(d - '0'));
            _.pos += 1;
        }
        const close = _.peek() orelse { _.pos = saved; return false; };
        if (close != '}') { _.pos = saved; return false; }
        _.pos += 1;

        if (_.pos - 1 > max_start && max_val < min_val) return RegexParseError.InvalidQuantifierRange;
        return true;
    }
}

pub fn analyzeRegex(pattern: string): RegexMetrics {
    let parser = RegexParser { src: pattern, pos: 0, total_reps: 0 };
    const star_h = parser.parseDisjunction() catch return RegexMetrics { star_height: 0, repetitions: 0, valid: false };
    if (parser.pos != parser.src.len) return RegexMetrics { star_height: 0, repetitions: 0, valid: false };
    return RegexMetrics { star_height: star_h, repetitions: parser.total_reps, valid: true };
}

pub struct HeuristicAnalyzer {
    pub options: AnalyzerOptions,
    pub static fn init(options: AnalyzerOptions): HeuristicAnalyzer { return HeuristicAnalyzer { options: options }; }

    pub fn isVulnerable(*_, pattern: string): bool {
        const m = analyzeRegex(pattern);
        return !m.valid || m.star_height > 1 || m.repetitions > _.options.heuristic_replimit;
    }

    pub fn measureStarHeight(*_, pattern: string): usize? {
        const m = analyzeRegex(pattern);
        return if (m.valid) m.star_height else null;
    }

    pub fn measureRepetitions(*_, pattern: string): usize? {
        const m = analyzeRegex(pattern);
        return if (m.valid) m.repetitions else null;
    }
}

pub fn safeRegex(pattern: string): bool { return safeRegexWithOptions(pattern, null); }

pub fn safeRegexWithOptions(pattern: string, opts: SafeRegexOptions?): bool {
    const limit = if (o := opts) (o.limit orelse DEFAULT_SAFE_REP_LIMIT) else DEFAULT_SAFE_REP_LIMIT;
    let analyzer = HeuristicAnalyzer.init(AnalyzerOptions.init(limit));
    return if (analyzer.isVulnerable(pattern)) RET_IS_VULNERABLE else RET_IS_SAFE;
}

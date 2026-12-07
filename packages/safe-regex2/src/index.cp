// Source: npm/safe-regex2@5.1.2 (https://github.com/fastify/safe-regex2, MIT) | Upstream LOC: 76 -> CP LOC: 82 (107.9%)
const std = @import("std");
import {
    DEFAULT_SAFE_REP_LIMIT,
    RegexMetrics,
    analyzeRegex,
} from "../../safe-regex/src/index.cp";

/// Default maximum number of repetition operators allowed before flagging unsafe.
pub const DEFAULT_LIMIT: usize = DEFAULT_SAFE_REP_LIMIT;

/// Options accepted by `safeRegexWithOptions` (mirrors `{ limit?: number }`).
pub struct SafeRegexOptions {
    pub limit: usize? = null,

    pub static fn withLimit(limit: usize): SafeRegexOptions {
        return SafeRegexOptions { limit: limit };
    }
}

/// Representation of a JS `RegExp` object with `.source` and `.flags`.
pub struct RegExpLike {
    pub source: string,
    pub flags: string = "",

    pub static fn init(source: string, flags: string): RegExpLike {
        return RegExpLike { source: source, flags: flags };
    }
}

/// Internal walk state tracking repetition count against configured limit.
pub struct WalkState {
    pub reps: usize,
    pub limit: usize,
}

/// Checks whether a string is formatted like a JS regex literal `/pattern/flags`.
pub fn isRegExpLiteral(input: string): bool {
    if (input.len < 2 || input[0] != '/') return false;
    let i = input.len;
    while (i > 1) {
        i -= 1;
        if (input[i] == '/') return true;
        const c = input[i];
        const is_flag = c == 'g' || c == 'i' || c == 'm' || c == 's' || c == 'u' || c == 'v' || c == 'y' || c == 'd';
        if (!is_flag) return false;
    }
    return false;
}

/// Extracts the inner pattern source from a `/pattern/flags` literal, or returns `input` unchanged.
pub fn extractRegExpSource(input: string): string {
    if (!isRegExpLiteral(input)) return input;
    let i = input.len;
    while (i > 1) {
        i -= 1;
        if (input[i] == '/') return input[1..i];
    }
    return input;
}

/// Inspects a regex pattern and returns its star-height, repetition count, and validity metrics.
pub fn inspectRegex(pattern: string): RegexMetrics {
    return analyzeRegex(pattern);
}

/// Returns `true` if `pattern` is safe (valid, star-height <= 1, repetitions <= 25), `false` otherwise.
pub fn safeRegex(pattern: string): bool {
    return safeRegexWithOptions(pattern, null);
}

/// Returns `true` if `pattern` is safe under the provided `options.limit` (default 25).
pub fn safeRegexWithOptions(pattern: string, options: SafeRegexOptions?): bool {
    const limit = if (o := options) (o.limit orelse DEFAULT_LIMIT) else DEFAULT_LIMIT;
    const metrics = analyzeRegex(pattern);
    return metrics.valid && metrics.star_height <= 1 && metrics.repetitions <= limit;
}

/// Checks a `RegExpLike` object (`re.source`) with optional `SafeRegexOptions`.
pub fn safeRegexFromRegExp(re: RegExpLike, options: SafeRegexOptions?): bool {
    return safeRegexWithOptions(re.source, options);
}

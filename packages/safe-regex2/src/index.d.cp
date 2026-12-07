// Type definitions for CP

import { DEFAULT_SAFE_REP_LIMIT, RegexMetrics, analyzeRegex } from "../../safe-regex/src/index.cp";
export class SafeRegexOptions {
    limit: usize?,
    fn withLimit(limit: usize): SafeRegexOptions;
}

export class RegExpLike {
    source: string,
    flags: string,
    fn init(source: string, flags: string): RegExpLike;
}

export class WalkState {
    reps: usize,
    limit: usize,
}

export fn isRegExpLiteral(input: string): bool;
export fn extractRegExpSource(input: string): string;
export fn inspectRegex(pattern: string): RegexMetrics;
export fn safeRegex(pattern: string): bool;
export fn safeRegexWithOptions(pattern: string, options: SafeRegexOptions?): bool;
export fn safeRegexFromRegExp(re: RegExpLike, options: SafeRegexOptions?): bool;

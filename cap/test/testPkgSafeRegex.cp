// Tests for safe-regex (npm/safe-regex@2.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_SAFE_REP_LIMIT,
    RET_IS_SAFE,
    RET_IS_VULNERABLE,
    AnalyzerOptions,
    SafeRegexOptions,
    HeuristicAnalyzer,
    analyzeRegex,
    safeRegex,
    safeRegexWithOptions,
} from "safe-regex";

test("safe-regex: linear-time and polynomial-time patterns are safe", () => {
    expect(DEFAULT_SAFE_REP_LIMIT == 25).toBe(true);
    expect(RET_IS_SAFE).toBe(true);
    expect(!RET_IS_VULNERABLE).toBe(true);

    expect(safeRegex("a")).toBe(true);
    expect(safeRegex("a*")).toBe(true);
    expect(safeRegex("a+")).toBe(true);
    expect(safeRegex("a?")).toBe(true);
    expect(safeRegex("a{3,5}")).toBe(true);
    expect(safeRegex("a|b")).toBe(true);
    expect(safeRegex("(ab)")).toBe(true);
    expect(safeRegex("(a+)|(b+)")).toBe(true);
    expect(safeRegex("^foo/bar")).toBe(true);
    expect(safeRegex("^\\S+@\\S+\\.\\S+$")).toBe(true);
    expect(safeRegex("^a+a+$")).toBe(true);
    expect(safeRegex("^a+(cde)*a+$")).toBe(true);
});

test("safe-regex: star height > 1 exponential patterns are flagged unsafe", () => {
    expect(safeRegex("(a*)*$")).toBe(false);
    expect(safeRegex("(a?)*$")).toBe(false);
    expect(safeRegex("(a*)?$")).toBe(false);
    expect(safeRegex("(a*)+$")).toBe(false);
    expect(safeRegex("(a+)*$")).toBe(false);
    expect(safeRegex("(\\wa+)*$")).toBe(false);
    expect(safeRegex("(a*|b)+$")).toBe(false);
    expect(safeRegex("(a|b*)+$")).toBe(false);
    expect(safeRegex("((a+)+)")).toBe(false);
});

test("safe-regex: configurable repetition limit and invalid syntax handling", () => {
    // 4 repetitions vs limit 3 -> unsafe; vs limit 4 -> safe
    const pat = "a?a?a?a?";
    expect(safeRegexWithOptions(pat, SafeRegexOptions { limit: 3 })).toBe(false);
    expect(safeRegexWithOptions(pat, SafeRegexOptions { limit: 4 })).toBe(true);

    // Invalid regex syntax returns false
    expect(safeRegex("(unclosed")).toBe(false);
    expect(safeRegex("[unclosed")).toBe(false);
    expect(safeRegex("*leading")).toBe(false);
    expect(safeRegex("a{5,2}")).toBe(false);

    // Direct HeuristicAnalyzer & analyzeRegex metrics
    const metrics = analyzeRegex("(a+)*");
    expect(metrics.valid).toBe(true);
    expect(metrics.star_height == 2).toBe(true);
    expect(metrics.repetitions == 2).toBe(true);

    let analyzer = HeuristicAnalyzer.init(AnalyzerOptions.init(2));
    expect(analyzer.isVulnerable("a+b+c+")).toBe(true);
    expect(analyzer.isVulnerable("a+b+")).toBe(false);
});

// packages/httpmock/src/server_matchers_generic.cp
// Generic single-value, multi-value key/value, count-based KV, bytes, JSON,
// regex, and function predicate matcher engines with distance scoring and
// rich Mismatch/DiffResult generation.
// Mirrors crates.io/httpmock@0.9.0 src/server/matchers/generic.rs.
const std = @import("std");
import {
    HttpMockBytes,
    HttpMockRegex,
    HttpMockRequest,
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
    RequestPredicateFn,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import {
    Mismatch,
    SingleValueComparison,
    KeyValueComparison,
    KeyValueComparisonAttribute,
    KeyValueComparisonKeyValuePair,
    FunctionComparison,
    MatchingStrategy,
    Tokenizer,
    DiffResult,
} from "./common_model.cp";
import {
    diffStr,
    stringEquals,
    stringIncludes,
    stringHasPrefix,
    stringHasSuffix,
    hostnameEquals,
    stringDistance,
    distanceForSubstring,
    distanceForPrefix,
    distanceForSuffix,
    u16Equals,
    u16Distance,
    bytesEquals,
    bytesIncludes,
    bytesHasPrefix,
    bytesHasSuffix,
    bytesDistance,
    bytesAffixDistance,
    stringMatchesRegex,
    regexStringDistance,
} from "./server_comparison.cp";
import {
    JsonEqualsComparator,
    JsonIncludesComparator,
    FunctionMatchesRequestComparator,
} from "./server_comparators.cp";
import { formatU16, formatOptStr, formatBytesForMismatch } from "./server_readers.cp";

pub enum StringOp: u8 {
    Equals,
    NotEquals,
    HostEquals,
    HostNotEquals,
    Includes,
    Excludes,
    Prefix,
    PrefixNot,
    Suffix,
    SuffixNot,

    pub fn label(): []const u8 {
        return switch (_) {
            StringOp.Equals, StringOp.HostEquals => "equals",
            StringOp.NotEquals, StringOp.HostNotEquals => "not equals",
            StringOp.Includes => "includes",
            StringOp.Excludes => "excludes",
            StringOp.Prefix => "starts with",
            StringOp.PrefixNot => "does not start with",
            StringOp.Suffix => "ends with",
            StringOp.SuffixNot => "does not end with",
        };
    }

    pub fn isNegated(): bool {
        return switch (_) {
            StringOp.NotEquals, StringOp.HostNotEquals, StringOp.Excludes, StringOp.PrefixNot, StringOp.SuffixNot => true,
            else => false,
        };
    }
}

pub enum BytesOp: u8 {
    Equals,
    NotEquals,
    Includes,
    Excludes,
    Prefix,
    PrefixNot,
    Suffix,
    SuffixNot,

    pub fn label(): []const u8 {
        return switch (_) {
            BytesOp.Equals => "equals",
            BytesOp.NotEquals => "not equals",
            BytesOp.Includes => "includes",
            BytesOp.Excludes => "excludes",
            BytesOp.Prefix => "starts with",
            BytesOp.PrefixNot => "does not start with",
            BytesOp.Suffix => "ends with",
            BytesOp.SuffixNot => "does not end with",
        };
    }
}

/// Evaluate a single string operation against `(expected, actual)`.
pub fn evalStringOp(
    op: StringOp,
    case_sensitive: bool,
    expected: []const u8,
    actual: ([]const u8)?,
): bool {
    return switch (op) {
        StringOp.Equals => stringEquals(case_sensitive, false, expected, actual),
        StringOp.NotEquals => stringEquals(case_sensitive, true, expected, actual),
        StringOp.HostEquals => hostnameEquals(false, expected, actual),
        StringOp.HostNotEquals => hostnameEquals(true, expected, actual),
        StringOp.Includes => stringIncludes(case_sensitive, false, expected, actual),
        StringOp.Excludes => stringIncludes(case_sensitive, true, expected, actual),
        StringOp.Prefix => stringHasPrefix(case_sensitive, false, expected, actual),
        StringOp.PrefixNot => stringHasPrefix(case_sensitive, true, expected, actual),
        StringOp.Suffix => stringHasSuffix(case_sensitive, false, expected, actual),
        StringOp.SuffixNot => stringHasSuffix(case_sensitive, true, expected, actual),
    };
}

/// Distance for a single string operation.
pub fn distStringOp(
    alloc: std.mem.Allocator,
    op: StringOp,
    case_sensitive: bool,
    expected: []const u8,
    actual: ([]const u8)?,
): usize! {
    if (evalStringOp(op, case_sensitive, expected, actual)) return 0;
    return switch (op) {
        StringOp.Equals => try stringDistance(alloc, case_sensitive, expected, actual),
        StringOp.HostEquals => try stringDistance(alloc, false, expected, actual),
        StringOp.NotEquals, StringOp.HostNotEquals => 1,
        StringOp.Includes => distanceForSubstring(case_sensitive, false, expected, actual),
        StringOp.Excludes => distanceForSubstring(case_sensitive, true, expected, actual),
        StringOp.Prefix => try distanceForPrefix(alloc, case_sensitive, false, expected, actual),
        StringOp.PrefixNot => try distanceForPrefix(alloc, case_sensitive, true, expected, actual),
        StringOp.Suffix => try distanceForSuffix(alloc, case_sensitive, false, expected, actual),
        StringOp.SuffixNot => try distanceForSuffix(alloc, case_sensitive, true, expected, actual),
    };
}

/// Match a single optional string expectation and optionally emit a `Mismatch`.
pub fn matchSingleString(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    op: StringOp,
    case_sensitive: bool,
    expected_opt: ([]const u8)?,
    actual: ([]const u8)?,
    with_diff: bool,
    tokenizer: Tokenizer,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    const expected = expected_opt ?? return true;
    if (evalStringOp(op, case_sensitive, expected, actual)) return true;

    if (out := mismatches) {
        let mm = try Mismatch.init(alloc, entity, matcher_method);
        errdefer mm.deinit(alloc);
        const act_str = try formatOptStr(alloc, actual);
        defer { unsafe { alloc.free(act_str); } }
        mm.comparison = try SingleValueComparison.init(alloc, op.label(), expected, act_str);
        if (with_diff && !op.isNegated()) {
            mm.diff = try diffStr(alloc, expected, act_str, tokenizer);
        }
        try out.append(alloc, mm);
    }
    return false;
}

/// Match a list of string expectations (all must pass) against a single actual value.
pub fn matchStringList(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    op: StringOp,
    case_sensitive: bool,
    expectations: []const []u8,
    actual: ([]const u8)?,
    with_diff: bool,
    tokenizer: Tokenizer,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    for (exp of expectations) {
        const ok = try matchSingleString(
            alloc,
            entity,
            matcher_method,
            op,
            case_sensitive,
            exp,
            actual,
            with_diff,
            tokenizer,
            mismatches,
        );
        if (!ok) all_ok = false;
    }
    return all_ok;
}

/// Compute total distance for a list of string expectations.
pub fn distStringList(
    alloc: std.mem.Allocator,
    op: StringOp,
    case_sensitive: bool,
    expectations: []const []u8,
    actual: ([]const u8)?,
): usize! {
    let total: usize = 0;
    for (exp of expectations) {
        total += try distStringOp(alloc, op, case_sensitive, exp, actual);
    }
    return total;
}

/// Match a list of regex expectations against a single string value.
pub fn matchRegexList(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    expectations: []const HttpMockRegex,
    actual: ([]const u8)?,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    for (re of expectations) {
        if (!stringMatchesRegex(false, &re, actual)) {
            all_ok = false;
            if (out := mismatches) {
                let mm = try Mismatch.init(alloc, entity, matcher_method);
                errdefer mm.deinit(alloc);
                const act_str = try formatOptStr(alloc, actual);
                defer { unsafe { alloc.free(act_str); } }
                mm.comparison = try SingleValueComparison.init(alloc, "matches regex", re.asStr(), act_str);
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

pub fn distRegexList(expectations: []const HttpMockRegex, actual: ([]const u8)?): usize {
    let total: usize = 0;
    for (re of expectations) {
        total += regexStringDistance(&re, actual);
    }
    return total;
}

/// Match a single optional `u16` expectation (e.g., port).
pub fn matchSingleU16(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    negated: bool,
    expected_opt: u16?,
    actual: u16?,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    const expected = expected_opt ?? return true;
    if (u16Equals(negated, expected, actual)) return true;
    if (out := mismatches) {
        let mm = try Mismatch.init(alloc, entity, matcher_method);
        errdefer mm.deinit(alloc);
        const exp_s = try formatU16(alloc, expected);
        defer { unsafe { alloc.free(exp_s); } }
        const act_s = try formatU16(alloc, actual);
        defer { unsafe { alloc.free(act_s); } }
        mm.comparison = try SingleValueComparison.init(
            alloc,
            if (negated) "not equals" else "equals",
            exp_s,
            act_s,
        );
        try out.append(alloc, mm);
    }
    return false;
}

/// Match a bytes operation against `(expected, actual)`.
pub fn evalBytesOp(op: BytesOp, expected: *const HttpMockBytes, actual: *const HttpMockBytes): bool {
    return switch (op) {
        BytesOp.Equals => bytesEquals(false, expected, actual),
        BytesOp.NotEquals => bytesEquals(true, expected, actual),
        BytesOp.Includes => bytesIncludes(false, expected, actual),
        BytesOp.Excludes => bytesIncludes(true, expected, actual),
        BytesOp.Prefix => bytesHasPrefix(false, expected, actual),
        BytesOp.PrefixNot => bytesHasPrefix(true, expected, actual),
        BytesOp.Suffix => bytesHasSuffix(false, expected, actual),
        BytesOp.SuffixNot => bytesHasSuffix(true, expected, actual),
    };
}

pub fn distBytesOp(
    alloc: std.mem.Allocator,
    op: BytesOp,
    expected: *const HttpMockBytes,
    actual: *const HttpMockBytes,
): usize! {
    if (evalBytesOp(op, expected, actual)) return 0;
    return switch (op) {
        BytesOp.Equals => try bytesDistance(alloc, expected.asSlice(), actual.asSlice()),
        BytesOp.NotEquals => 1,
        BytesOp.Includes => distanceForSubstring(true, false, expected.asSlice(), actual.asSlice()),
        BytesOp.Excludes => distanceForSubstring(true, true, expected.asSlice(), actual.asSlice()),
        BytesOp.Prefix => try bytesAffixDistance(alloc, true, false, expected.asSlice(), actual.asSlice()),
        BytesOp.PrefixNot => try bytesAffixDistance(alloc, true, true, expected.asSlice(), actual.asSlice()),
        BytesOp.Suffix => try bytesAffixDistance(alloc, false, false, expected.asSlice(), actual.asSlice()),
        BytesOp.SuffixNot => try bytesAffixDistance(alloc, false, true, expected.asSlice(), actual.asSlice()),
    };
}

pub fn matchBytesExpectation(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    op: BytesOp,
    expected: *const HttpMockBytes,
    actual: *const HttpMockBytes,
    with_diff: bool,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    if (evalBytesOp(op, expected, actual)) return true;
    if (out := mismatches) {
        let mm = try Mismatch.init(alloc, entity, matcher_method);
        errdefer mm.deinit(alloc);
        const exp_s = try formatBytesForMismatch(alloc, expected);
        defer { unsafe { alloc.free(exp_s); } }
        const act_s = try formatBytesForMismatch(alloc, actual);
        defer { unsafe { alloc.free(act_s); } }
        mm.comparison = try SingleValueComparison.init(alloc, op.label(), exp_s, act_s);
        if (with_diff && expected.isUtf8() && actual.isUtf8()) {
            mm.diff = try diffStr(alloc, exp_s, act_s, Tokenizer.Line);
        }
        try out.append(alloc, mm);
    }
    return false;
}

// ============================================================================
// Multi-Value Key/Value Matchers (Headers, Query Params, Cookies, Form Tuples)
// ============================================================================

/// Match key-value pairs where at least one request pair must satisfy `(key_op, val_op)` (Required)
/// or NO request pair may satisfy `(key_op, val_op)` (Forbidden).
pub fn matchKvPairs(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    key_case_sensitive: bool,
    val_op: StringOp,
    val_case_sensitive: bool,
    strategy: MatchingStrategy,
    expectations: []const KeyValuePair,
    actual_pairs: []const KeyValuePair,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    for (exp of expectations) {
        let matched_any = false;
        for (act of actual_pairs) {
            const k_ok = stringEquals(key_case_sensitive, false, exp.key, act.key);
            if (!k_ok) continue;
            const v_ok = evalStringOp(val_op, val_case_sensitive, exp.value, act.value);
            if (v_ok) {
                matched_any = true;
                break;
            }
        }

        const passed = switch (strategy) {
            MatchingStrategy.Required => matched_any,
            MatchingStrategy.Forbidden => !matched_any,
            MatchingStrategy.ExactCount => matched_any,
        };
        if (!passed) {
            all_ok = false;
            if (out := mismatches) {
                const mm = try buildKvMismatch(
                    alloc,
                    entity,
                    matcher_method,
                    key_case_sensitive,
                    "equals",
                    exp.key,
                    val_op.label(),
                    exp.value,
                    strategy,
                    null,
                    null,
                    actual_pairs,
                );
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

pub fn distKvPairs(
    alloc: std.mem.Allocator,
    key_case_sensitive: bool,
    val_op: StringOp,
    val_case_sensitive: bool,
    strategy: MatchingStrategy,
    expectations: []const KeyValuePair,
    actual_pairs: []const KeyValuePair,
): usize! {
    let total: usize = 0;
    for (exp of expectations) {
        let best_dist: usize = std.math.maxInt(usize);
        let matched_any = false;
        for (act of actual_pairs) {
            const kd = try stringDistance(alloc, key_case_sensitive, exp.key, act.key);
            const vd = try distStringOp(alloc, val_op, val_case_sensitive, exp.value, act.value);
            const d = kd + vd;
            if (d == 0) {
                matched_any = true;
                best_dist = 0;
                break;
            }
            if (d < best_dist) best_dist = d;
        }
        switch (strategy) {
            MatchingStrategy.Required, MatchingStrategy.ExactCount => {
                if (!matched_any) {
                    total += if (actual_pairs.len == 0) (exp.key.len + exp.value.len) else best_dist;
                }
            },
            MatchingStrategy.Forbidden => {
                if (matched_any) total += 1;
            },
        }
    }
    return total;
}

/// Match key-existence or key-missing expectations (`header_exists`, `header_missing`, etc.).
pub fn matchKvKeyPresence(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    key_case_sensitive: bool,
    must_exist: bool,
    expected_keys: []const []u8,
    actual_pairs: []const KeyValuePair,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    const strategy = if (must_exist) MatchingStrategy.Required else MatchingStrategy.Forbidden;
    for (ek of expected_keys) {
        let found = false;
        for (act of actual_pairs) {
            if (stringEquals(key_case_sensitive, false, ek, act.key)) {
                found = true;
                break;
            }
        }
        const passed = if (must_exist) found else !found;
        if (!passed) {
            all_ok = false;
            if (out := mismatches) {
                const mm = try buildKvMismatch(
                    alloc,
                    entity,
                    matcher_method,
                    key_case_sensitive,
                    "equals",
                    ek,
                    null,
                    null,
                    strategy,
                    null,
                    null,
                    actual_pairs,
                );
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

pub fn distKvKeyPresence(
    alloc: std.mem.Allocator,
    key_case_sensitive: bool,
    must_exist: bool,
    expected_keys: []const []u8,
    actual_pairs: []const KeyValuePair,
): usize! {
    let total: usize = 0;
    for (ek of expected_keys) {
        let found = false;
        let best: usize = std.math.maxInt(usize);
        for (act of actual_pairs) {
            const d = try stringDistance(alloc, key_case_sensitive, ek, act.key);
            if (d == 0) {
                found = true;
                best = 0;
                break;
            }
            if (d < best) best = d;
        }
        if (must_exist) {
            if (!found) total += if (actual_pairs.len == 0) ek.len else best;
        } else {
            if (found) total += 1;
        }
    }
    return total;
}

/// Match regex `(key_pattern, value_pattern)` pairs against actual KV pairs.
pub fn matchKvPatternPairs(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    expectations: []const KeyValuePatternPair,
    actual_pairs: []const KeyValuePair,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    for (exp of expectations) {
        let found = false;
        for (act of actual_pairs) {
            if (exp.key.isMatch(act.key) && exp.value.isMatch(act.value)) {
                found = true;
                break;
            }
        }
        if (!found) {
            all_ok = false;
            if (out := mismatches) {
                const mm = try buildKvMismatch(
                    alloc,
                    entity,
                    matcher_method,
                    true,
                    "matches regex",
                    exp.key.asStr(),
                    "matches regex",
                    exp.value.asStr(),
                    MatchingStrategy.Required,
                    null,
                    null,
                    actual_pairs,
                );
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

pub fn distKvPatternPairs(
    expectations: []const KeyValuePatternPair,
    actual_pairs: []const KeyValuePair,
): usize {
    let total: usize = 0;
    for (exp of expectations) {
        let best: usize = std.math.maxInt(usize);
        for (act of actual_pairs) {
            const d = regexStringDistance(&exp.key, act.key) + regexStringDistance(&exp.value, act.value);
            if (d < best) best = d;
            if (d == 0) break;
        }
        total += if (actual_pairs.len == 0) 2 else best;
    }
    return total;
}

/// Match count-based `(key_pattern, value_pattern, expected_count)` triples.
pub fn matchKvPatternCounts(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    expectations: []const KeyValuePatternCountTriple,
    actual_pairs: []const KeyValuePair,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    for (exp of expectations) {
        let actual_count: usize = 0;
        for (act of actual_pairs) {
            if (exp.key.isMatch(act.key) && exp.value.isMatch(act.value)) {
                actual_count += 1;
            }
        }
        if (actual_count != exp.count) {
            all_ok = false;
            if (out := mismatches) {
                const mm = try buildKvMismatch(
                    alloc,
                    entity,
                    matcher_method,
                    true,
                    "matches regex",
                    exp.key.asStr(),
                    "matches regex",
                    exp.value.asStr(),
                    MatchingStrategy.ExactCount,
                    exp.count,
                    actual_count,
                    actual_pairs,
                );
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

pub fn distKvPatternCounts(
    expectations: []const KeyValuePatternCountTriple,
    actual_pairs: []const KeyValuePair,
): usize {
    let total: usize = 0;
    for (exp of expectations) {
        let count: usize = 0;
        for (act of actual_pairs) {
            if (exp.key.isMatch(act.key) && exp.value.isMatch(act.value)) count += 1;
        }
        total += if (count >= exp.count) count - exp.count else exp.count - count;
    }
    return total;
}

/// Match JSON exact / not / includes / excludes expectations.
pub fn matchJsonExpectation(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    partial: bool,
    negated: bool,
    expected: *const JsonValue,
    actual: (*const JsonValue)?,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    const matched = if (partial)
        JsonIncludesComparator.init(negated).matches(expected, actual)
    else
        JsonEqualsComparator.init(negated).matches(expected, actual);

    if (matched) return true;

    if (out := mismatches) {
        let mm = try Mismatch.init(alloc, entity, matcher_method);
        errdefer mm.deinit(alloc);
        const exp_s = try expected.stringifyPretty(alloc);
        defer { unsafe { alloc.free(exp_s); } }
        const act_s = if (a := actual)
            try a.stringifyPretty(alloc)
        else
            try unsafe { alloc.dupe(u8, "<invalid or empty JSON>") };
        defer { unsafe { alloc.free(act_s); } }
        const op_lbl = if (partial)
            (if (negated) "excludes JSON" else "includes JSON")
        else
            (if (negated) "not equals JSON" else "equals JSON");
        mm.comparison = try SingleValueComparison.init(alloc, op_lbl, exp_s, act_s);
        if (!negated) {
            mm.diff = try diffStr(alloc, exp_s, act_s, Tokenizer.Line);
        }
        try out.append(alloc, mm);
    }
    return false;
}

/// Match custom request predicate list (`is_true` or `is_false`).
pub fn matchPredicates(
    alloc: std.mem.Allocator,
    matcher_method: []const u8,
    negated: bool,
    predicates: []const RequestPredicateFn,
    req: *const HttpMockRequest,
    mismatches: (*std.ArrayListUnmanaged(Mismatch))?,
): bool! {
    let all_ok = true;
    const cmp = FunctionMatchesRequestComparator.init(negated);
    for (idx of 0..predicates.len) {
        if (!cmp.matches(predicates[idx], req)) {
            all_ok = false;
            if (out := mismatches) {
                let mm = try Mismatch.init(alloc, "custom matcher", matcher_method);
                errdefer mm.deinit(alloc);
                mm.function_comparison = FunctionComparison { index: @as(usize, @intCast(idx)) };
                try out.append(alloc, mm);
            }
        }
    }
    return all_ok;
}

// ============================================================================
// Private KV Mismatch Builder
// ============================================================================

fn buildKvMismatch(
    alloc: std.mem.Allocator,
    entity: []const u8,
    matcher_method: []const u8,
    key_case_sensitive: bool,
    key_op: []const u8,
    expected_key: []const u8,
    val_op: ([]const u8)?,
    expected_val: ([]const u8)?,
    strategy: MatchingStrategy,
    expected_count: usize?,
    actual_count: usize?,
    actual_pairs: []const KeyValuePair,
): Mismatch! {
    let mm = try Mismatch.init(alloc, entity, matcher_method);
    errdefer mm.deinit(alloc);
    mm.matching_strategy = strategy;

    // Pick closest actual pair by key distance
    let best_idx: usize? = null;
    let best_d: usize = std.math.maxInt(usize);
    for (i of 0..actual_pairs.len) {
        const d = try stringDistance(alloc, key_case_sensitive, expected_key, actual_pairs[i].key);
        if (d < best_d) {
            best_d = d;
            best_idx = @as(usize, @intCast(i));
        }
    }

    let kvc = KeyValueComparison {
        key: null,
        value: null,
        expected_count: expected_count,
        actual_count: actual_count,
        all: .empty,
    };
    errdefer kvc.deinit(alloc);

    const best_key: ([]const u8)? = if (bi := best_idx) actual_pairs[bi].key else null;
    const best_val: ([]const u8)? = if (bi := best_idx) actual_pairs[bi].value else null;

    kvc.key = try KeyValueComparisonAttribute.init(alloc, key_op, expected_key, best_key);
    if (vop := val_op) {
        if (ev := expected_val) {
            kvc.value = try KeyValueComparisonAttribute.init(alloc, vop, ev, best_val);
        }
    }
    for (p of actual_pairs) {
        try kvc.all.append(alloc, try KeyValueComparisonKeyValuePair.init(alloc, p.key, p.value));
    }

    mm.best_match = best_idx != null;
    mm.key_value_comparison = kvc;
    return mm;
}

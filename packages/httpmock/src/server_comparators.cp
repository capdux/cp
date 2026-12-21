// packages/httpmock/src/server_comparators.cp
// Value comparator implementations for strings, hostnames, u16 ports, raw bytes,
// regex patterns, JSON exact/partial inclusion, wildcard any, and custom predicates.
// Mirrors crates.io/httpmock@0.9.0 src/server/matchers/comparators.rs.
const std = @import("std");
import { HttpMockBytes, HttpMockRegex, HttpMockRequest, RequestPredicateFn, evalRequestPredicate } from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import {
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

/// Comparator operator metadata for mismatch diagnostics.
pub struct ComparatorMeta {
    name: []const u8,
    case_sensitive: bool = true,
    negated: bool = false,
}

// ============================================================================
// String Comparators
// ============================================================================

pub struct StringEqualsComparator {
    case_sensitive: bool = true,
    negated: bool = false,

    pub static fn init(case_sensitive: bool, negated: bool): StringEqualsComparator {
        return StringEqualsComparator { case_sensitive: case_sensitive, negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "not equals" else "equals";
    }

    pub fn matches(expected: ([]const u8)?, actual: ([]const u8)?): bool {
        return stringEquals(_.case_sensitive, _.negated, expected, actual);
    }

    pub fn distance(alloc: std.mem.Allocator, expected: ([]const u8)?, actual: ([]const u8)?): usize! {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        return try stringDistance(alloc, _.case_sensitive, expected, actual);
    }
}

pub struct StringIncludesComparator {
    case_sensitive: bool = true,
    negated: bool = false,

    pub static fn init(case_sensitive: bool, negated: bool): StringIncludesComparator {
        return StringIncludesComparator { case_sensitive: case_sensitive, negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "excludes" else "includes";
    }

    pub fn matches(expected: ([]const u8)?, actual: ([]const u8)?): bool {
        return stringIncludes(_.case_sensitive, _.negated, expected, actual);
    }

    pub fn distance(expected: ([]const u8)?, actual: ([]const u8)?): usize {
        return distanceForSubstring(_.case_sensitive, _.negated, expected, actual);
    }
}

pub struct StringPrefixComparator {
    case_sensitive: bool = true,
    negated: bool = false,

    pub static fn init(case_sensitive: bool, negated: bool): StringPrefixComparator {
        return StringPrefixComparator { case_sensitive: case_sensitive, negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not start with" else "starts with";
    }

    pub fn matches(expected: ([]const u8)?, actual: ([]const u8)?): bool {
        return stringHasPrefix(_.case_sensitive, _.negated, expected, actual);
    }

    pub fn distance(alloc: std.mem.Allocator, expected: ([]const u8)?, actual: ([]const u8)?): usize! {
        return try distanceForPrefix(alloc, _.case_sensitive, _.negated, expected, actual);
    }
}

pub struct StringSuffixComparator {
    case_sensitive: bool = true,
    negated: bool = false,

    pub static fn init(case_sensitive: bool, negated: bool): StringSuffixComparator {
        return StringSuffixComparator { case_sensitive: case_sensitive, negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not end with" else "ends with";
    }

    pub fn matches(expected: ([]const u8)?, actual: ([]const u8)?): bool {
        return stringHasSuffix(_.case_sensitive, _.negated, expected, actual);
    }

    pub fn distance(alloc: std.mem.Allocator, expected: ([]const u8)?, actual: ([]const u8)?): usize! {
        return try distanceForSuffix(alloc, _.case_sensitive, _.negated, expected, actual);
    }
}

pub struct HostEqualsComparator {
    negated: bool = false,

    pub static fn init(negated: bool): HostEqualsComparator {
        return HostEqualsComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "not equals" else "equals";
    }

    pub fn matches(expected: ([]const u8)?, actual: ([]const u8)?): bool {
        return hostnameEquals(_.negated, expected, actual);
    }

    pub fn distance(alloc: std.mem.Allocator, expected: ([]const u8)?, actual: ([]const u8)?): usize! {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        return try stringDistance(alloc, false, expected, actual);
    }
}

pub struct StringMatchesComparator {
    negated: bool = false,

    pub static fn init(negated: bool): StringMatchesComparator {
        return StringMatchesComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not match regex" else "matches regex";
    }

    pub fn matches(expected: (*const HttpMockRegex)?, actual: ([]const u8)?): bool {
        return stringMatchesRegex(_.negated, expected, actual);
    }

    pub fn distance(expected: (*const HttpMockRegex)?, actual: ([]const u8)?): usize {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        return regexStringDistance(expected, actual);
    }
}

// ============================================================================
// Integer & Byte Comparators
// ============================================================================

pub struct U16EqualsComparator {
    negated: bool = false,

    pub static fn init(negated: bool): U16EqualsComparator {
        return U16EqualsComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "not equals" else "equals";
    }

    pub fn matches(expected: u16?, actual: u16?): bool {
        return u16Equals(_.negated, expected, actual);
    }

    pub fn distance(expected: u16?, actual: u16?): usize {
        if (_.matches(expected, actual)) return 0;
        return u16Distance(expected, actual);
    }
}

pub struct BytesEqualsComparator {
    negated: bool = false,

    pub static fn init(negated: bool): BytesEqualsComparator {
        return BytesEqualsComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "not equals" else "equals";
    }

    pub fn matches(expected: (*const HttpMockBytes)?, actual: (*const HttpMockBytes)?): bool {
        return bytesEquals(_.negated, expected, actual);
    }

    pub fn distance(
        alloc: std.mem.Allocator,
        expected: (*const HttpMockBytes)?,
        actual: (*const HttpMockBytes)?,
    ): usize! {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        const exp_s = if (e := expected) e.asSlice() else "";
        const act_s = if (a := actual) a.asSlice() else "";
        return try bytesDistance(alloc, exp_s, act_s);
    }
}

pub struct BytesIncludesComparator {
    negated: bool = false,

    pub static fn init(negated: bool): BytesIncludesComparator {
        return BytesIncludesComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "excludes" else "includes";
    }

    pub fn matches(expected: (*const HttpMockBytes)?, actual: (*const HttpMockBytes)?): bool {
        return bytesIncludes(_.negated, expected, actual);
    }

    pub fn distance(expected: (*const HttpMockBytes)?, actual: (*const HttpMockBytes)?): usize {
        if (_.matches(expected, actual)) return 0;
        const exp_s = if (e := expected) e.asSlice() else "";
        const act_s = if (a := actual) a.asSlice() else "";
        return distanceForSubstring(true, _.negated, exp_s, act_s);
    }
}

pub struct BytesPrefixComparator {
    negated: bool = false,

    pub static fn init(negated: bool): BytesPrefixComparator {
        return BytesPrefixComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not start with" else "starts with";
    }

    pub fn matches(expected: (*const HttpMockBytes)?, actual: (*const HttpMockBytes)?): bool {
        return bytesHasPrefix(_.negated, expected, actual);
    }

    pub fn distance(
        alloc: std.mem.Allocator,
        expected: (*const HttpMockBytes)?,
        actual: (*const HttpMockBytes)?,
    ): usize! {
        const exp_s = if (e := expected) e.asSlice() else "";
        const act_s = if (a := actual) a.asSlice() else "";
        return try bytesAffixDistance(alloc, true, _.negated, exp_s, act_s);
    }
}

pub struct BytesSuffixComparator {
    negated: bool = false,

    pub static fn init(negated: bool): BytesSuffixComparator {
        return BytesSuffixComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not end with" else "ends with";
    }

    pub fn matches(expected: (*const HttpMockBytes)?, actual: (*const HttpMockBytes)?): bool {
        return bytesHasSuffix(_.negated, expected, actual);
    }

    pub fn distance(
        alloc: std.mem.Allocator,
        expected: (*const HttpMockBytes)?,
        actual: (*const HttpMockBytes)?,
    ): usize! {
        const exp_s = if (e := expected) e.asSlice() else "";
        const act_s = if (a := actual) a.asSlice() else "";
        return try bytesAffixDistance(alloc, false, _.negated, exp_s, act_s);
    }
}

pub struct BytesMatchesComparator {
    negated: bool = false,

    pub static fn init(negated: bool): BytesMatchesComparator {
        return BytesMatchesComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "does not match regex" else "matches regex";
    }

    pub fn matches(expected: (*const HttpMockRegex)?, actual: (*const HttpMockBytes)?): bool {
        const act_s: ([]const u8)? = if (a := actual) a.asSlice() else null;
        return stringMatchesRegex(_.negated, expected, act_s);
    }

    pub fn distance(expected: (*const HttpMockRegex)?, actual: (*const HttpMockBytes)?): usize {
        if (_.matches(expected, actual)) return 0;
        const act_s: ([]const u8)? = if (a := actual) a.asSlice() else null;
        return regexStringDistance(expected, act_s);
    }
}

// ============================================================================
// JSON Comparators (Exact & Partial Inclusion)
// ============================================================================

pub struct JsonEqualsComparator {
    negated: bool = false,

    pub static fn init(negated: bool): JsonEqualsComparator {
        return JsonEqualsComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "not equals JSON" else "equals JSON";
    }

    pub fn matches(expected: (*const JsonValue)?, actual: (*const JsonValue)?): bool {
        const exp = expected ?? return true;
        const act = actual ?? return _.negated;
        const eq = exp.equals(act);
        return if (_.negated) !eq else eq;
    }

    pub fn distance(
        alloc: std.mem.Allocator,
        expected: (*const JsonValue)?,
        actual: (*const JsonValue)?,
    ): usize! {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        const exp = expected ?? return 0;
        const exp_s = try exp.stringifyPretty(alloc);
        defer { unsafe { alloc.free(exp_s); } }
        if (act := actual) {
            const act_s = try act.stringifyPretty(alloc);
            defer { unsafe { alloc.free(act_s); } }
            return try stringDistance(alloc, true, exp_s, act_s);
        }
        return exp_s.len;
    }
}

pub struct JsonIncludesComparator {
    negated: bool = false,

    pub static fn init(negated: bool): JsonIncludesComparator {
        return JsonIncludesComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "excludes JSON" else "includes JSON";
    }

    pub fn matches(expected: (*const JsonValue)?, actual: (*const JsonValue)?): bool {
        const exp = expected ?? return true;
        const act = actual ?? return _.negated;
        const inc = exp.isIncludedIn(act);
        return if (_.negated) !inc else inc;
    }

    pub fn distance(
        alloc: std.mem.Allocator,
        expected: (*const JsonValue)?,
        actual: (*const JsonValue)?,
    ): usize! {
        if (_.matches(expected, actual)) return 0;
        if (_.negated) return 1;
        const exp = expected ?? return 0;
        const exp_s = try exp.stringifyPretty(alloc);
        defer { unsafe { alloc.free(exp_s); } }
        if (act := actual) {
            const act_s = try act.stringifyPretty(alloc);
            defer { unsafe { alloc.free(act_s); } }
            return distanceForSubstring(true, false, exp_s, act_s);
        }
        return exp_s.len;
    }
}

// ============================================================================
// Any & Function Predicate Comparators
// ============================================================================

pub struct AnyValueComparator {
    pub fn name(): []const u8 {
        return "any";
    }

    pub fn matches(): bool {
        return true;
    }

    pub fn distance(): usize {
        return 0;
    }
}

pub struct FunctionMatchesRequestComparator {
    negated: bool = false,

    pub static fn init(negated: bool): FunctionMatchesRequestComparator {
        return FunctionMatchesRequestComparator { negated: negated };
    }

    pub fn name(): []const u8 {
        return if (_.negated) "returns false" else "returns true";
    }

    pub fn matches(pred: RequestPredicateFn, req: *const HttpMockRequest): bool {
        const res = evalRequestPredicate(pred, req);
        return if (_.negated) !res else res;
    }

    pub fn distance(pred: RequestPredicateFn, req: *const HttpMockRequest): usize {
        return if (_.matches(pred, req)) 0 else 1;
    }
}

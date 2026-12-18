// Compiled URLPattern Component (protocol, username, password, hostname, port, pathname, search, hash).
// Mirrors crates.io/urlpattern@0.6.0 src/component.rs.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";
import {
    Part,
    PartType,
    PartModifier,
    PatternOptions,
    EncodeFn,
    parsePatternString,
    freeParts,
    generatePatternString,
    generateRegexAndNameList,
} from "./parser.cp";
import { RegexMatchResult } from "./regexp.cp";
import { Matcher } from "./matcher.cp";

const SPECIAL_SCHEMES: [6][]const u8 = [
    "http",
    "https",
    "ws",
    "wss",
    "ftp",
    "file",
];

/// Represents one compiled component of a `URLPattern`.
pub struct Component {
    pattern_string: []u8;
    regex_string: []u8;
    group_names: [][]u8;
    matcher: Matcher;
    has_regexp_groups: bool;

    /// Compiles a component input pattern string using `options` and `encode_fn`.
    pub static fn compile(
        allocator: std.mem.Allocator,
        input_opt: ([]const u8)?,
        options: PatternOptions,
        encode_fn: EncodeFn,
    ): Component! {
        const input = input_opt orelse "*";
        const parts = try parsePatternString(allocator, input, options, encode_fn);
        defer freeParts(allocator, parts);

        const pat_str = try generatePatternString(allocator, parts, options);
        errdefer allocator.free(pat_str);

        let re_spec = try generateRegexAndNameList(allocator, parts, options);
        errdefer re_spec.deinit(allocator);

        const matcher = try buildOptimizedMatcher(allocator, parts, options, re_spec.regex);

        return Component {
            .pattern_string = pat_str,
            .regex_string = re_spec.regex,
            .group_names = re_spec.group_names,
            .matcher = matcher,
            .has_regexp_groups = re_spec.has_regexp_groups,
        };
    }

    /// Returns true if this protocol component matches any WHATWG special scheme.
    pub fn protocolMatchesSpecialScheme(allocator: std.mem.Allocator): bool! {
        for (scheme of SPECIAL_SCHEMES) {
            if (res := try _.matcher.matches(allocator, scheme)) {
                let mut_res = res;
                mut_res.deinit(allocator);
                return true;
            }
        }
        return false;
    }

    /// Executes this component's matcher against `input`.
    pub fn matches(allocator: std.mem.Allocator, input: []const u8): (RegexMatchResult?)! {
        return _.matcher.matches(allocator, input);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.pattern_string);
        allocator.free(_.regex_string);
        for (n of _.group_names) {
            allocator.free(n);
        }
        allocator.free(_.group_names);
        _.matcher.deinit(allocator);
    }
}

/// Selects the fastest `Matcher` strategy (`Literal`, `SingleCapture`, or `RegExp`) for `parts`.
fn buildOptimizedMatcher(
    allocator: std.mem.Allocator,
    parts: []const Part,
    options: PatternOptions,
    regex_str: []const u8,
): Matcher! {
    // Empty pattern matches only empty string
    if (parts.len == 0) {
        return Matcher.initLiteral(allocator, "", options.ignore_case);
    }

    // Single FixedText with no modifier -> Literal fast path
    if (parts.len == 1 and parts[0].kind == PartType.FixedText and parts[0].modifier == PartModifier.None) {
        return Matcher.initLiteral(allocator, parts[0].value, options.ignore_case);
    }

    // Check if there is at most one non-FixedText part with modifier == None and kind != Regexp
    let capture_idx: usize? = null;
    let can_single_capture = true;
    for (i of 0..parts.len) {
        const p = parts[i];
        if (p.kind == PartType.FixedText) {
            if (p.modifier != PartModifier.None) {
                can_single_capture = false;
                break;
            }
        } else {
            if (capture_idx != null or p.modifier != PartModifier.None or p.kind == PartType.Regexp) {
                can_single_capture = false;
                break;
            }
            capture_idx = i;
        }
    }

    if (can_single_capture and capture_idx != null) {
        const ci = capture_idx.?;
        let prefix_buf: std.ArrayList(u8) = .empty;
        defer prefix_buf.deinit(allocator);
        for (i of 0..ci) {
            try prefix_buf.appendSlice(allocator, parts[i].value);
        }
        try prefix_buf.appendSlice(allocator, parts[ci].prefix);

        let suffix_buf: std.ArrayList(u8) = .empty;
        defer suffix_buf.deinit(allocator);
        try suffix_buf.appendSlice(allocator, parts[ci].suffix);
        for (i of (ci + 1)..parts.len) {
            try suffix_buf.appendSlice(allocator, parts[i].value);
        }

        const is_full = (parts[ci].kind == PartType.FullWildcard);
        const filter_byte: u8? = if (!is_full and options.hasDelimiter()) options.delimiter else null;
        return Matcher.initSingleCapture(
            allocator,
            prefix_buf.items,
            suffix_buf.items,
            filter_byte,
            is_full,
            options.ignore_case,
        );
    }

    // Fallback to full compiled RegExp matcher
    return Matcher.initRegExp(allocator, "", "", regex_str, options.ignore_case);
}

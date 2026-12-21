// Fast-path Matcher (Literal, SingleCapture, and RegExp fallback).
// Mirrors crates.io/urlpattern@0.6.0 src/matcher.rs.

const std = @import("std");
import { asciiLowerByte, asciiEqlIgnoreCase } from "./quirks.cp";
import { SimpleRegex, RegexMatchResult } from "./regexp.cp";

pub enum MatcherKind: u8 {
    Literal = 0,
    SingleCapture = 1,
    RegExp = 2,
}

/// Fast-path matcher for a compiled URLPattern component.
pub struct Matcher {
    prefix: []u8;
    suffix: []u8;
    kind: MatcherKind;
    literal: []u8 = &.{};
    filter_byte: u8? = null;
    allow_empty: bool = false;
    regex: SimpleRegex? = null;
    ignore_case: bool = false;

    pub static fn initLiteral(
        allocator: std.mem.Allocator,
        literal: []const u8,
        ignore_case: bool,
    ): Matcher! {
        return Matcher {
            .prefix = try unsafe { allocator.alloc(u8, 0) },
            .suffix = try unsafe { allocator.alloc(u8, 0) },
            .kind = MatcherKind.Literal,
            .literal = try unsafe { allocator.dupe(u8, literal) },
            .ignore_case = ignore_case,
        };
    }

    pub static fn initSingleCapture(
        allocator: std.mem.Allocator,
        prefix: []const u8,
        suffix: []const u8,
        filter_byte: u8?,
        allow_empty: bool,
        ignore_case: bool,
    ): Matcher! {
        const p = try unsafe { allocator.dupe(u8, prefix) };
        errdefer { unsafe { allocator.free(p); } }
        const s = try unsafe { allocator.dupe(u8, suffix) };
        return Matcher {
            .prefix = p,
            .suffix = s,
            .kind = MatcherKind.SingleCapture,
            .literal = try unsafe { allocator.alloc(u8, 0) },
            .filter_byte = filter_byte,
            .allow_empty = allow_empty,
            .ignore_case = ignore_case,
        };
    }

    pub static fn initRegExp(
        allocator: std.mem.Allocator,
        prefix: []const u8,
        suffix: []const u8,
        regex_str: []const u8,
        ignore_case: bool,
    ): Matcher! {
        const p = try unsafe { allocator.dupe(u8, prefix) };
        errdefer { unsafe { allocator.free(p); } }
        const s = try unsafe { allocator.dupe(u8, suffix) };
        errdefer { unsafe { allocator.free(s); } }
        const re = try SimpleRegex.compile(allocator, regex_str, ignore_case);
        return Matcher {
            .prefix = p,
            .suffix = s,
            .kind = MatcherKind.RegExp,
            .literal = try unsafe { allocator.alloc(u8, 0) },
            .regex = re,
            .ignore_case = ignore_case,
        };
    }

    fn startsWith(haystack: []const u8, needle: []const u8): bool {
        if (needle.len > haystack.len) return false;
        if (_.ignore_case) return asciiEqlIgnoreCase(haystack[0..needle.len], needle);
        return std.mem.eql(u8, haystack[0..needle.len], needle);
    }

    fn endsWith(haystack: []const u8, needle: []const u8): bool {
        if (needle.len > haystack.len) return false;
        const start = haystack.len - needle.len;
        if (_.ignore_case) return asciiEqlIgnoreCase(haystack[start..], needle);
        return std.mem.eql(u8, haystack[start..], needle);
    }

    /// Matches `input_raw` against this matcher, returning captured group slices or `null`.
    pub fn matches(allocator: std.mem.Allocator, input_raw: []const u8): (RegexMatchResult?)! {
        let input = input_raw;
        const plen = _.prefix.len;
        const slen = _.suffix.len;
        if (plen + slen > 0) {
            if (input.len < plen + slen) return null;
            if (!_.startsWith(input, _.prefix)) return null;
            if (!_.endsWith(input, _.suffix)) return null;
            input = input[plen..(input.len - slen)];
        }

        switch (_.kind) {
            MatcherKind.Literal => {
                const ok = if (_.ignore_case)
                    asciiEqlIgnoreCase(input, _.literal)
                else
                    std.mem.eql(u8, input, _.literal);
                if (!ok) return null;
                const empty = try unsafe { allocator.alloc(([]const u8)?, 0) };
                return RegexMatchResult { .groups = empty };
            },
            MatcherKind.SingleCapture => {
                if (input.len == 0 and !_.allow_empty) return null;
                if (fb := _.filter_byte) {
                    for (b of input) {
                        const hit = if (_.ignore_case) asciiLowerByte(b) == asciiLowerByte(fb) else b == fb;
                        if (hit) return null;
                    }
                }
                let groups = try unsafe { allocator.alloc(([]const u8)?, 1) };
                groups[0] = input;
                return RegexMatchResult { .groups = groups };
            },
            MatcherKind.RegExp => {
                if (re := _.regex) {
                    return re.exec(allocator, input);
                }
                return null;
            },
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.prefix); }
        unsafe { allocator.free(_.suffix); }
        unsafe { allocator.free(_.literal); }
        if (_.regex != null) {
            _.regex.?.deinit(allocator);
            _.regex = null;
        }
    }
}

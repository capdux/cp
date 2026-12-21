// packages/gix-glob/src/pattern.cp
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PatternMode, parsePattern, containsByte } from "./parse.cp";
import { WildmatchMode, wildmatch } from "./wildmatch.cp";

pub enum Case { Sensitive, Fold }

pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    return std.ascii.eqlIgnoreCase(a, b);
}

pub fn bytesEq(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }
pub fn startsWith(haystack: []const u8, prefix: []const u8): bool { return std.mem.startsWith(u8, haystack, prefix); }
pub fn endsWith(haystack: []const u8, suffix: []const u8): bool { return std.mem.endsWith(u8, haystack, suffix); }
pub fn rfindByte(haystack: []const u8, needle: u8): usize? { return std.mem.lastIndexOfScalar(u8, haystack, needle); }

pub struct Pattern {
    pub text: []const u8,
    pub mode: PatternMode,
    pub first_wildcard_pos: usize?,
    owned_alloc: std.mem.Allocator?,

    pub static fn fromBytes(raw_text: []const u8): Pattern? {
        const parsed = parsePattern(raw_text, true) ?? return null;
        return Pattern { text: parsed.text, mode: parsed.mode, first_wildcard_pos: parsed.first_wildcard_pos, owned_alloc: null };
    }

    pub static fn fromBytesOwned(alloc: std.mem.Allocator, raw_text: []const u8): !Pattern? {
        const parsed = parsePattern(raw_text, true) ?? return null;
        return Pattern { text: try unsafe { alloc.dupe(u8, parsed.text) }, mode: parsed.mode, first_wildcard_pos: parsed.first_wildcard_pos, owned_alloc: alloc };
    }

    pub static fn fromBytesWithoutNegation(raw_text: []const u8): Pattern? {
        const parsed = parsePattern(raw_text, false) ?? return null;
        return Pattern { text: parsed.text, mode: parsed.mode, first_wildcard_pos: parsed.first_wildcard_pos, owned_alloc: null };
    }

    pub static fn fromBytesWithoutNegationOwned(alloc: std.mem.Allocator, raw_text: []const u8): !Pattern? {
        const parsed = parsePattern(raw_text, false) ?? return null;
        return Pattern { text: try unsafe { alloc.dupe(u8, parsed.text) }, mode: parsed.mode, first_wildcard_pos: parsed.first_wildcard_pos, owned_alloc: alloc };
    }

    pub fn deinit(*_) {
        if (alloc := _.owned_alloc) { unsafe { alloc.free(_.text); } _.owned_alloc = null; }
    }

    pub fn clone(alloc: std.mem.Allocator): !Pattern {
        return Pattern { text: try unsafe { alloc.dupe(u8, _.text) }, mode: _.mode, first_wildcard_pos: _.first_wildcard_pos, owned_alloc: alloc };
    }

    pub fn isNegative(): bool { return _.mode.contains(PatternMode.NEGATIVE); }

    pub fn hasWildcard(): bool {
        for (b of _.text) if (b == '*' || b == '?' || b == '[') return true;
        return false;
    }

    pub fn matchesRepoRelativePath(path: []const u8, basename_start_pos: usize?, is_dir: bool?, case: Case, mode: WildmatchMode): bool {
        if (!(is_dir ?? false) && _.mode.contains(PatternMode.MUST_BE_DIR)) return false;
        const flags = mode.bitOr(if (case == Case.Fold) WildmatchMode.ignoreCase() else WildmatchMode.empty());
        if (_.mode.contains(PatternMode.NO_SUB_DIR) && !_.mode.contains(PatternMode.ABSOLUTE)) {
            const base_start = basename_start_pos ?? 0;
            const basename = if (base_start <= path.len) path[base_start..] else path[path.len..];
            return _.matches(basename, flags);
        }
        return _.matches(path, flags);
    }

    pub fn matches(value: []const u8, mode: WildmatchMode): bool {
        if (pos := _.first_wildcard_pos) {
            if (_.mode.contains(PatternMode.ENDS_WITH) && (!mode.contains(WildmatchMode.NO_MATCH_SLASH_LITERAL) || !containsByte(value, '/'))) {
                const suffix = _.text[pos + 1..];
                if (mode.contains(WildmatchMode.IGNORE_CASE)) {
                    if (value.len < suffix.len) return false;
                    return eqIgnoreAsciiCase(suffix, value[value.len - suffix.len..]);
                }
                return endsWith(value, suffix);
            }
            if (mode.contains(WildmatchMode.IGNORE_CASE)) {
                if (value.len < pos || !eqIgnoreAsciiCase(value[0..pos], _.text[0..pos])) return false;
            } else if (!startsWith(value, _.text[0..pos])) {
                return false;
            }
            return wildmatch(_.text, value, mode);
        }
        return if (mode.contains(WildmatchMode.IGNORE_CASE)) eqIgnoreAsciiCase(_.text, value) else bytesEq(_.text, value);
    }

    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        if (_.mode.contains(PatternMode.NEGATIVE)) try buf.appendByte('!');
        if (_.mode.contains(PatternMode.ABSOLUTE)) try buf.appendByte('/');
        try buf.appendSlice(_.text);
        if (_.mode.contains(PatternMode.MUST_BE_DIR)) try buf.appendByte('/');
        return buf.toOwnedSlice();
    }

    pub fn eq(other: Pattern): bool {
        if (!_.mode.eq(other.mode) || !bytesEq(_.text, other.text)) return false;
        if (a := _.first_wildcard_pos) {
            if (b := other.first_wildcard_pos) return a == b;
            return false;
        }
        return other.first_wildcard_pos == null;
    }
}

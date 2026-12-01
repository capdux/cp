// Source: Absorbed from _ref/playwright/packages/playwright-core/src/utils/isomorphic/urlMatch.ts | Synced: 2026-12-01
// ============================================================================
// lib/http/match.cp — 16-lane SIMD Glob URL Matcher (cap:http/match)
// Supports `*`, `**`, `**/*`, `?` wildcards and zero-backtrack literal fast-path.
// ============================================================================

const std = @import("std");

type UrlVec16 = @Vector(16, u8);

pub struct UrlMatcher {
    /// 16-lane SIMD scan to check if a glob pattern contains `*` or `?` wildcards.
    pub static fn hasWildcardsSimd(pattern: []const u8): bool {
        let i: usize = 0;
        const v_star: UrlVec16 = @splat('*');
        const v_qmark: UrlVec16 = @splat('?');
        while (i + 16 <= pattern.len) : (i += 16) {
            const chunk: UrlVec16 = pattern[i..][0..16].*;
            const mask = (chunk == v_star) | (chunk == v_qmark);
            if (@reduce(.Or, mask)) return true;
        }
        while (i < pattern.len) : (i += 1) {
            if (pattern[i] == '*' || pattern[i] == '?') return true;
        }
        return false;
    }

    /// Glob matcher supporting `*`, `**`, `**/*` and `?` wildcards against URLs
    /// (with 16-lane SIMD literal fast-path when no wildcards are present).
    pub static fn matches(pattern: []const u8, url: []const u8): bool {
        if (pattern.len == 0 || std.mem.eql(u8, pattern, "*") || std.mem.eql(u8, pattern, "**") || std.mem.eql(u8, pattern, "**/*")) {
            return true;
        }
        if (!UrlMatcher.hasWildcardsSimd(pattern)) {
            return std.mem.eql(u8, pattern, url);
        }
        return UrlMatcher.globMatch(pattern, url);
    }

    /// Iterative backtracking glob matcher supporting `*` (multi-char) and `?` (single-char).
    pub static fn globMatch(pat: []const u8, text: []const u8): bool {
        let pi: usize = 0;
        let ti: usize = 0;
        let star_p: usize = 0;
        let has_star = false;
        let star_t: usize = 0;

        while (ti < text.len) {
            if (pi < pat.len && (pat[pi] == text[ti] || pat[pi] == '?')) {
                pi += 1;
                ti += 1;
            } else if (pi < pat.len && pat[pi] == '*') {
                while (pi < pat.len && pat[pi] == '*') {
                    pi += 1;
                }
                if (pi == pat.len) return true;
                has_star = true;
                star_p = pi;
                star_t = ti;
            } else if (has_star) {
                star_t += 1;
                ti = star_t;
                pi = star_p;
            } else {
                return false;
            }
        }

        while (pi < pat.len && pat[pi] == '*') {
            pi += 1;
        }
        return pi == pat.len;
    }
}

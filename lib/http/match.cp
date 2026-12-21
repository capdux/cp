// Source: Absorbed from _ref/playwright/packages/playwright-core/src/utils/isomorphic/urlMatch.ts | Synced: 2026-12-01
// ============================================================================
// lib/http/match.cp — 16-lane SIMD Glob URL Matcher (cap:http/match)
// Supports `*`, `**`, `**/*`, `?` wildcards and zero-backtrack literal fast-path.
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";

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

    static fn hasSpecialCharsSimd(pattern: []const u8): bool {
        let i: usize = 0;
        const v_star: UrlVec16 = @splat('*');
        const v_qmark: UrlVec16 = @splat('?');
        const v_lbrace: UrlVec16 = @splat('{');
        const v_rbrace: UrlVec16 = @splat('}');
        const v_bslash: UrlVec16 = @splat('\\');
        while (i + 16 <= pattern.len) : (i += 16) {
            const chunk: UrlVec16 = pattern[i..][0..16].*;
            const mask = (chunk == v_star) | (chunk == v_qmark) | (chunk == v_lbrace) | (chunk == v_rbrace) | (chunk == v_bslash);
            if (@reduce(.Or, mask)) return true;
        }
        while (i < pattern.len) : (i += 1) {
            const c = pattern[i];
            if (c == '*' || c == '?' || c == '{' || c == '}' || c == '\\') return true;
        }
        return false;
    }

    /// Validate that glob pattern has balanced `{` / `}` braces (respecting `\` escapes).
    pub static fn validatePattern(pattern: []const u8): bool {
        let depth: usize = 0;
        let i: usize = 0;
        while (i < pattern.len) : (i += 1) {
            const c = pattern[i];
            if (c == '\\') {
                if (i + 1 < pattern.len) i += 1;
                continue;
            }
            if (c == '{') {
                depth += 1;
            } else if (c == '}') {
                if (depth == 0) return false;
                depth -= 1;
            }
        }
        return depth == 0;
    }

    /// Glob matcher supporting `*`, `**`, `**/*`, `?`, `{a,b,c}` brace expansion,
    /// and `\?` / `\*` / `\\` / `\{` / `\}` escapes against URLs
    /// (with 16-lane SIMD literal fast-path when no special chars are present).
    pub static fn matches(pattern: []const u8, url: []const u8): bool {
        if (pattern.len == 0 || std.mem.eql(u8, pattern, "*") || std.mem.eql(u8, pattern, "**") || std.mem.eql(u8, pattern, "**/*")) {
            return true;
        }
        if (!UrlMatcher.hasSpecialCharsSimd(pattern)) {
            return std.mem.eql(u8, pattern, url);
        }
        if (!UrlMatcher.validatePattern(pattern)) {
            return false;
        }
        return UrlMatcher.matchesWithBraces(pattern, url, 0);
    }

    static fn matchesWithBraces(pat: []const u8, text: []const u8, depth: usize): bool {
        if (depth > 16) return UrlMatcher.globMatch(pat, text);

        // Locate the first unescaped `{` and its matching `}`.
        let open_idx: usize? = null;
        let close_idx: usize? = null;
        let brace_depth: usize = 0;
        let i: usize = 0;
        while (i < pat.len) : (i += 1) {
            const c = pat[i];
            if (c == '\\') {
                if (i + 1 < pat.len) i += 1;
                continue;
            }
            if (c == '{') {
                if (brace_depth == 0) open_idx = i;
                brace_depth += 1;
            } else if (c == '}') {
                if (brace_depth == 0) return false;
                brace_depth -= 1;
                if (brace_depth == 0) {
                    close_idx = i;
                    break;
                }
            }
        }

        if (open_idx == null || close_idx == null) {
            return UrlMatcher.globMatch(pat, text);
        }

        const oi = open_idx orelse 0;
        const ci = close_idx orelse 0;
        const prefix = pat[0..oi];
        const inner = pat[oi + 1 .. ci];
        const suffix = pat[ci + 1 ..];

        // Split `inner` on top-level unescaped `,` and test each alternative.
        let seg_start: usize = 0;
        let nested: usize = 0;
        let j: usize = 0;
        while (j <= inner.len) : (j += 1) {
            const at_end = j == inner.len;
            let is_sep = at_end;
            if (!at_end) {
                const ch = inner[j];
                if (ch == '\\') {
                    if (j + 1 < inner.len) j += 1;
                    continue;
                } else if (ch == '{') {
                    nested += 1;
                } else if (ch == '}') {
                    if (nested > 0) nested -= 1;
                } else if (ch == ',' && nested == 0) {
                    is_sep = true;
                }
            }
            if (is_sep) {
                const alt = inner[seg_start..j];
                const total_len = prefix.len + alt.len + suffix.len;
                let stack_buf: [2048]u8 = undefined;
                if (total_len <= stack_buf.len) {
                    @memcpy(stack_buf[0..prefix.len], prefix);
                    @memcpy(stack_buf[prefix.len .. prefix.len + alt.len], alt);
                    @memcpy(stack_buf[prefix.len + alt.len .. total_len], suffix);
                    if (UrlMatcher.matchesWithBraces(stack_buf[0..total_len], text, depth + 1)) {
                        return true;
                    }
                } else {
                    let heap_buf = OwnedBytes.init(std.heap.page_allocator);
                    defer heap_buf.deinit();
                    let ok = true;
                    heap_buf.appendSlice(prefix) catch {
                        ok = false;
                    };
                    if (ok) {
                        heap_buf.appendSlice(alt) catch {
                            ok = false;
                        };
                    }
                    if (ok) {
                        heap_buf.appendSlice(suffix) catch {
                            ok = false;
                        };
                    }
                    if (ok && UrlMatcher.matchesWithBraces(heap_buf.asSlice(), text, depth + 1)) {
                        return true;
                    }
                }
                seg_start = j + 1;
            }
        }
        return false;
    }

    static fn hasUrlScheme(s: []const u8): bool {
        if (std.mem.indexOf(u8, s, "://") != null) return true;
        if (std.mem.startsWith(u8, s, "about:") || std.mem.startsWith(u8, s, "data:") || std.mem.startsWith(u8, s, "blob:") || std.mem.startsWith(u8, s, "file:")) {
            return true;
        }
        return false;
    }

    static fn resolveAgainstBase(base_url: []const u8, rel: []const u8, out_buf: []u8): []const u8 {
        if (base_url.len == 0 || rel.len == 0 || UrlMatcher.hasUrlScheme(rel)) {
            return rel;
        }
        let prefix = base_url;
        if (rel[0] == '/') {
            // Root-relative: resolve against origin of base_url (scheme://host[:port]).
            if (scheme_pos := std.mem.indexOf(u8, base_url, "://")) {
                const after_scheme = scheme_pos + 3;
                if (slash_rel := std.mem.indexOfScalar(u8, base_url[after_scheme..], '/')) {
                    prefix = base_url[0 .. after_scheme + slash_rel];
                }
            }
            if (prefix.len > 0 && prefix[prefix.len - 1] == '/') {
                prefix = prefix[0 .. prefix.len - 1];
            }
            if (prefix.len + rel.len <= out_buf.len) {
                @memcpy(out_buf[0..prefix.len], prefix);
                @memcpy(out_buf[prefix.len .. prefix.len + rel.len], rel);
                return out_buf[0 .. prefix.len + rel.len];
            }
            return rel;
        }
        // Path-relative: resolve against directory of base_url.
        let need_slash = true;
        if (prefix.len > 0 && prefix[prefix.len - 1] == '/') {
            need_slash = false;
        } else if (rel[0] == '?' || rel[0] == '#') {
            need_slash = false;
        } else if (scheme_pos := std.mem.indexOf(u8, base_url, "://")) {
            const after_scheme = scheme_pos + 3;
            if (last_slash := std.mem.lastIndexOfScalar(u8, base_url[after_scheme..], '/')) {
                prefix = base_url[0 .. after_scheme + last_slash + 1];
                need_slash = false;
            }
        }
        const extra: usize = if (need_slash) 1 else 0;
        if (prefix.len + extra + rel.len <= out_buf.len) {
            @memcpy(out_buf[0..prefix.len], prefix);
            if (need_slash) out_buf[prefix.len] = '/';
            @memcpy(out_buf[prefix.len + extra .. prefix.len + extra + rel.len], rel);
            return out_buf[0 .. prefix.len + extra + rel.len];
        }
        return rel;
    }

    /// Match a URL (possibly relative to `base_url`) against a glob `pattern` (also resolved against `base_url` when relative).
    pub static fn urlMatches(base_url: []const u8, url: []const u8, pattern: []const u8): bool {
        if (pattern.len == 0) return true;
        if (!UrlMatcher.validatePattern(pattern)) return false;
        if (UrlMatcher.matches(pattern, url)) return true;
        if (base_url.len == 0) return false;

        let url_buf: [2048]u8 = undefined;
        let pat_buf: [2048]u8 = undefined;
        const resolved_url = UrlMatcher.resolveAgainstBase(base_url, url, &url_buf);
        const resolved_pat: []const u8 = if (pattern[0] != '*' && !UrlMatcher.hasUrlScheme(pattern))
            UrlMatcher.resolveAgainstBase(base_url, pattern, &pat_buf)
        else
            pattern;
        return UrlMatcher.matches(resolved_pat, resolved_url);
    }

    /// Convert a Playwright URL glob pattern into an anchored regular expression string (`^...$`).
    pub static fn globToRegexPattern(alloc: std.mem.Allocator, glob: []const u8): ([]u8)!std.mem.Allocator.Error {
        let out = OwnedBytes.init(alloc);
        defer out.deinit();
        out.appendByte('^') catch return error.OutOfMemory;

        let in_group: usize = 0;
        let i: usize = 0;
        while (i < glob.len) : (i += 1) {
            const c = glob[i];
            if (c == '\\') {
                if (i + 1 < glob.len) {
                    i += 1;
                    const nc = glob[i];
                    if (nc == '.' || nc == '+' || nc == '^' || nc == '$' || nc == '(' || nc == ')' || nc == '[' || nc == ']' || nc == '{' || nc == '}' || nc == '|' || nc == '\\' || nc == '*' || nc == '?' || nc == '/') {
                        out.appendByte('\\') catch return error.OutOfMemory;
                    }
                    out.appendByte(nc) catch return error.OutOfMemory;
                } else {
                    out.appendSlice("\\\\") catch return error.OutOfMemory;
                }
            } else if (c == '*') {
                let star_count: usize = 1;
                while (i + 1 < glob.len && glob[i + 1] == '*') {
                    i += 1;
                    star_count += 1;
                }
                if (star_count >= 2) {
                    if (i + 1 < glob.len && glob[i + 1] == '/') {
                        i += 1;
                        out.appendSlice("(?:.*/)?") catch return error.OutOfMemory;
                    } else {
                        out.appendSlice(".*") catch return error.OutOfMemory;
                    }
                } else {
                    out.appendSlice("[^/]*") catch return error.OutOfMemory;
                }
            } else if (c == '?') {
                out.appendByte('.') catch return error.OutOfMemory;
            } else if (c == '{') {
                in_group += 1;
                out.appendSlice("(?:") catch return error.OutOfMemory;
            } else if (c == '}') {
                if (in_group > 0) {
                    in_group -= 1;
                    out.appendByte(')') catch return error.OutOfMemory;
                } else {
                    out.appendSlice("\\}") catch return error.OutOfMemory;
                }
            } else if (c == ',') {
                if (in_group > 0) {
                    out.appendByte('|') catch return error.OutOfMemory;
                } else {
                    out.appendByte(',') catch return error.OutOfMemory;
                }
            } else if (c == '.' || c == '+' || c == '^' || c == '$' || c == '(' || c == ')' || c == '[' || c == ']' || c == '|' || c == '/') {
                out.appendByte('\\') catch return error.OutOfMemory;
                out.appendByte(c) catch return error.OutOfMemory;
            } else {
                out.appendByte(c) catch return error.OutOfMemory;
            }
        }

        out.appendByte('$') catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    /// Iterative backtracking glob matcher supporting `*` (multi-char), `?` (single-char),
    /// and `\` escapes (`\*`, `\?`, `\\`, `\{`, `\}`).
    pub static fn globMatch(pat: []const u8, text: []const u8): bool {
        let pi: usize = 0;
        let ti: usize = 0;
        let star_p: usize = 0;
        let has_star = false;
        let star_t: usize = 0;

        while (ti < text.len) {
            if (pi + 1 < pat.len && pat[pi] == '\\') {
                if (pat[pi + 1] == text[ti]) {
                    pi += 2;
                    ti += 1;
                } else if (has_star) {
                    star_t += 1;
                    ti = star_t;
                    pi = star_p;
                } else {
                    return false;
                }
            } else if (pi < pat.len && (pat[pi] == text[ti] || pat[pi] == '?')) {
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

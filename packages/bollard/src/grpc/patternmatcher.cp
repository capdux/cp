// BuildKit `.dockerignore` / fsutil pattern matcher.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/patternmatcher.rs`.
//
// Supports ordered `!` exclusion patterns, `**` / `**/` recursive wildcards,
// `*`, `?`, `[abc]` / `[!abc]` / `[a-z]` character classes, `\` escapes,
// path cleaning (`.` / `..` normalization), and ancestor directory matching.

const std = @import("std");
const builtin = @import("builtin");

/// A single compiled `.dockerignore` rule.
pub struct CompiledPattern {
    pub exclusion: bool,
    pub raw: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw.len > 0) {
            alloc.free(_.raw);
            _.raw = [];
        }
    }
}

/// Result of constructing a `PatternMatcher`.
pub struct PatternMatcherResult {
    pub ok: bool,
    pub has_matcher: bool,
    pub matcher: PatternMatcher,
    pub error_msg: []const u8,
}

/// Ordered `.dockerignore` pattern matcher with exclusion and ancestor support.
pub struct PatternMatcher {
    pub patterns: std.ArrayList(CompiledPattern),

    pub static fn empty(): PatternMatcher {
        return PatternMatcher {
            patterns: std.ArrayList(CompiledPattern).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            _.patterns.items[i].deinit(alloc);
            i += 1;
        }
        _.patterns.deinit(alloc);
    }

    /// Compile a slice of raw pattern lines into a `PatternMatcher`.
    /// Returns `has_matcher = false` if all lines were blank or comments.
    pub static fn init(alloc: std.mem.Allocator, raw_patterns: []const []const u8): !PatternMatcherResult {
        let compiled = std.ArrayList(CompiledPattern).empty;
        errdefer {
            let k: usize = 0;
            while (k < compiled.items.len) {
                compiled.items[k].deinit(alloc);
                k += 1;
            }
            compiled.deinit(alloc);
        }

        let i: usize = 0;
        while (i < raw_patterns.len) {
            let line = std.mem.trim(u8, raw_patterns[i], " \t\r\n");
            i += 1;
            if (line.len == 0) continue;

            let exclusion = false;
            if (line[0] == '!') {
                exclusion = true;
                line = line[1..];
                if (line.len == 0) {
                    freeCompiledList(alloc, &compiled);
                    return PatternMatcherResult {
                        ok: false,
                        has_matcher: false,
                        matcher: PatternMatcher.empty(),
                        error_msg: "illegal exclusion pattern: \"!\"",
                    };
                }
            }

            const cleaned = try cleanPatternAlloc(alloc, line);
            if (cleaned.len == 0) {
                alloc.free(cleaned);
                freeCompiledList(alloc, &compiled);
                return PatternMatcherResult {
                    ok: false,
                    has_matcher: false,
                    matcher: PatternMatcher.empty(),
                    error_msg: "empty pattern after exclusion marker",
                };
            }

            if (!validatePatternSyntax(cleaned)) {
                alloc.free(cleaned);
                freeCompiledList(alloc, &compiled);
                return PatternMatcherResult {
                    ok: false,
                    has_matcher: false,
                    matcher: PatternMatcher.empty(),
                    error_msg: "invalid pattern syntax",
                };
            }

            try compiled.append(alloc, CompiledPattern {
                exclusion: exclusion,
                raw: cleaned,
            });
        }

        if (compiled.items.len == 0) {
            compiled.deinit(alloc);
            return PatternMatcherResult {
                ok: true,
                has_matcher: false,
                matcher: PatternMatcher.empty(),
                error_msg: "",
            };
        }

        return PatternMatcherResult {
            ok: true,
            has_matcher: true,
            matcher: PatternMatcher { patterns: compiled },
            error_msg: "",
        };
    }

    /// Parse raw `.dockerignore` file text (ignoring `#` comment lines and blank lines).
    pub static fn fromDockerignoreText(alloc: std.mem.Allocator, content: []const u8): !PatternMatcherResult {
        let lines = std.ArrayList([]const u8).empty;
        defer lines.deinit(alloc);

        let iter = std.mem.splitScalar(u8, content, '\n');
        while (raw_line := iter.next()) {
            const trimmed = std.mem.trim(u8, raw_line, " \t\r");
            if (trimmed.len == 0 || trimmed[0] == '#') continue;
            try lines.append(alloc, trimmed);
        }
        return PatternMatcher.init(alloc, lines.items);
    }

    /// Return true if `path` or any of its ancestor directory prefixes is matched (taking ordered `!` exceptions into account).
    pub fn matchesOrParent(path: []const u8): bool {
        let matched = false;
        let idx: usize = 0;
        while (idx < _.patterns.items.len) {
            const pat = _.patterns.items[idx];
            idx += 1;
            if (pat.exclusion != matched) {
                continue;
            }
            let current = path;
            let match_found = false;
            while (true) {
                if (matchPathPattern(pat.raw, current)) {
                    match_found = true;
                    break;
                }
                if (current.len == 0) {
                    break;
                }
                if (slash := std.mem.lastIndexOfScalar(u8, current, '/')) {
                    current = current[0..slash];
                } else {
                    current = "";
                }
            }
            if (match_found) {
                matched = !pat.exclusion;
            }
        }
        return matched;
    }

    pub fn patternCount(): usize {
        return _.patterns.items.len;
    }

    /// Return true if any exclusion (`!`) pattern is present in this matcher.
    pub fn hasExclusions(): bool {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            if (_.patterns.items[i].exclusion) return true;
            i += 1;
        }
        return false;
    }
}

/// Match a single path component against a glob pattern (`*`, `?`, `[...]`, `\x`).
pub fn matchComponent(pattern: []const u8, value: []const u8): bool {
    if (!validatePatternSyntax(pattern)) return false;
    return matchPathPattern(pattern, value);
}

/// Clean a pattern path by normalizing `.` and `..` segments and collapsing repeated `/`.
pub fn cleanPatternAlloc(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let parts = std.ArrayList([]const u8).empty;
    defer parts.deinit(alloc);

    let norm_buf: ([]u8)? = null;
    defer if (nb := norm_buf) alloc.free(nb);
    let source = value;
    if (builtin.os.tag == .windows) {
        let dup = try alloc.dupe(u8, value);
        let k: usize = 0;
        while (k < dup.len) {
            if (dup[k] == '\\') dup[k] = '/';
            k += 1;
        }
        norm_buf = dup;
        source = dup;
    }

    let iter = std.mem.splitScalar(u8, source, '/');
    while (comp := iter.next()) {
        if (comp.len == 0 || std.mem.eql(u8, comp, ".")) {
            continue;
        }
        if (std.mem.eql(u8, comp, "..")) {
            if (parts.items.len > 0) {
                * = parts.pop();
            }
        } else {
            try parts.append(alloc, comp);
        }
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < parts.items.len) {
        if (i > 0) try out.append(alloc, '/');
        try out.appendSlice(alloc, parts.items[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Validate bracket character classes in `pattern` (reject unclosed `[` or `/` inside `[...]`).
pub fn validatePatternSyntax(pattern: []const u8): bool {
    let i: usize = 0;
    while (i < pattern.len) {
        if (pattern[i] == '\\' && i + 1 < pattern.len) {
            i += 2;
            continue;
        }
        if (pattern[i] == '[') {
            i += 1;
            if (i < pattern.len && (pattern[i] == '!' || pattern[i] == '^')) i += 1;
            if (i < pattern.len && pattern[i] == ']') i += 1;
            let closed = false;
            while (i < pattern.len) {
                if (pattern[i] == '/') return false;
                if (pattern[i] == ']') {
                    closed = true;
                    i += 1;
                    break;
                }
                i += 1;
            }
            if (!closed) return false;
            continue;
        }
        i += 1;
    }
    return true;
}

/// Full glob pattern matcher supporting `**/`, `**`, `*` (non-`/`), `?` (non-`/`),
/// `[abc]` / `[!abc]` / `[a-z]`, and `\` escapes.
pub fn matchPathPattern(pattern: []const u8, text: []const u8): bool {
    return matchRec(pattern, 0, text, 0);
}

fn matchRec(pat: []const u8, pi_start: usize, txt: []const u8, ti_start: usize): bool {
    let pi = pi_start;
    let ti = ti_start;

    while (pi < pat.len) {
        // Double-star `**`
        if (pat[pi] == '*' && pi + 1 < pat.len && pat[pi + 1] == '*') {
            pi += 2;
            if (pi < pat.len && pat[pi] == '/') {
                // `**/` matches zero or more path prefixes ending in `/`
                pi += 1;
                if (matchRec(pat, pi, txt, ti)) return true;
                let k = ti;
                while (k < txt.len) {
                    if (txt[k] == '/') {
                        if (matchRec(pat, pi, txt, k + 1)) return true;
                    }
                    k += 1;
                }
                return false;
            } else {
                // Trailing or inline `**` matches any characters including `/`
                if (pi == pat.len) return true;
                let k = ti;
                while (k <= txt.len) {
                    if (matchRec(pat, pi, txt, k)) return true;
                    k += 1;
                }
                return false;
            }
        }

        // Single `*` matches zero or more non-`/` characters
        if (pat[pi] == '*') {
            pi += 1;
            let k = ti;
            while (true) {
                if (matchRec(pat, pi, txt, k)) return true;
                if (k >= txt.len || txt[k] == '/') break;
                k += 1;
            }
            return false;
        }

        // Single `?` matches one non-`/` character
        if (pat[pi] == '?') {
            if (ti >= txt.len || txt[ti] == '/') return false;
            pi += 1;
            ti += 1;
            continue;
        }

        // Character class `[...]`
        if (pat[pi] == '[') {
            if (ti >= txt.len || txt[ti] == '/') return false;
            const res = matchCharClass(pat, pi, txt[ti]);
            if (!res.matched) return false;
            pi = res.next_pi;
            ti += 1;
            continue;
        }

        // Backslash escape `\x`
        if (pat[pi] == '\\' && pi + 1 < pat.len) {
            pi += 1;
            if (ti >= txt.len || txt[ti] != pat[pi]) return false;
            pi += 1;
            ti += 1;
            continue;
        }

        // Literal character
        if (ti >= txt.len || txt[ti] != pat[pi]) return false;
        pi += 1;
        ti += 1;
    }

    return ti == txt.len;
}

struct CharClassResult {
    matched: bool,
    next_pi: usize,
}

fn matchCharClass(pat: []const u8, start_pi: usize, ch: u8): CharClassResult {
    let i = start_pi + 1;
    let negated = false;
    if (i < pat.len && (pat[i] == '!' || pat[i] == '^')) {
        negated = true;
        i += 1;
    }
    let found = false;
    let first = true;
    while (i < pat.len) {
        if (pat[i] == ']' && !first) {
            return CharClassResult {
                matched: if (negated) !found else found,
                next_pi: i + 1,
            };
        }
        first = false;
        const lo = pat[i];
        if (i + 2 < pat.len && pat[i + 1] == '-' && pat[i + 2] != ']') {
            const hi = pat[i + 2];
            if (ch >= lo && ch <= hi) found = true;
            i += 3;
        } else {
            if (ch == lo) found = true;
            i += 1;
        }
    }
    return CharClassResult { matched: false, next_pi: pat.len };
}

fn freeCompiledList(alloc: std.mem.Allocator, list: *std.ArrayList(CompiledPattern)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit(alloc);
}

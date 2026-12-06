// packages/gix-glob/src/wildmatch.cp
// 1:1 port of gix-glob 0.30.0 `src/wildmatch.rs`

import { isGlobChar, containsByte } from "./parse.cp";

/// The match mode employed in `Pattern.matches()` and `wildmatch()`.
pub struct WildmatchMode {
    pub bits: u8,

    /// Let globs like `*` and `?` not match the slash `/` literal, which is useful when matching paths.
    pub const NO_MATCH_SLASH_LITERAL: u8 = 1 << 0;
    /// Match case insensitively for ASCII characters only.
    pub const IGNORE_CASE: u8 = 1 << 1;

    pub static fn empty(): WildmatchMode {
        return WildmatchMode { bits: 0 };
    }

    pub static fn defaultMode(): WildmatchMode {
        return WildmatchMode { bits: 0 };
    }

    pub static fn fromBits(bits: u8): WildmatchMode {
        return WildmatchMode { bits: bits & 0x03 };
    }

    pub static fn noMatchSlashLiteral(): WildmatchMode {
        return WildmatchMode { bits: NO_MATCH_SLASH_LITERAL };
    }

    pub static fn ignoreCase(): WildmatchMode {
        return WildmatchMode { bits: IGNORE_CASE };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(flag: u8): bool {
        return (_.bits & flag) == flag;
    }

    pub fn containsMode(other: WildmatchMode): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn bitOr(other: WildmatchMode): WildmatchMode {
        return WildmatchMode { bits: _.bits | other.bits };
    }

    pub fn bitOrFlag(flag: u8): WildmatchMode {
        return WildmatchMode { bits: _.bits | flag };
    }

    pub fn bitAnd(other: WildmatchMode): WildmatchMode {
        return WildmatchMode { bits: _.bits & other.bits };
    }

    pub fn eq(other: WildmatchMode): bool {
        return _.bits == other.bits;
    }
}

/// Internal control-flow result for recursive wildmatch evaluation.
pub enum WildmatchResult {
    /// The pattern matches the text.
    Match,
    /// Only the current pattern/text alignment failed.
    ///
    /// An enclosing `*` may still advance the text and try again.
    NoMatch,
    /// The current recursive attempt cannot match.
    ///
    /// This mirrors Git's `WM_ABORT_ALL`: advancing an enclosing wildcard cannot make this suffix match, so callers
    /// should stop retrying it.
    AbortAll,
    /// A path-component-local `*` failed because it cannot cross `/`.
    ///
    /// This mirrors Git's `WM_ABORT_TO_STARSTAR`: an enclosing `**` may keep searching across components, but
    /// ordinary `*` frames should stop retrying this component. Keeping this distinct from `NoMatch` avoids
    /// exponential retries for suffixes that have already been proven impossible.
    AbortToStarStar,
    /// The recursion guard was hit before a definitive answer was found.
    RecursionLimitReached,
}

const STAR: u8 = '*';
const BACKSLASH: u8 = '\\';
const SLASH: u8 = '/';
const BRACKET_OPEN: u8 = '[';
const BRACKET_CLOSE: u8 = ']';
const COLON: u8 = ':';
const NEGATE_CLASS: u8 = '!';

/// Setting this limit to something reasonable means less compute time spent on unnecessarily complex patterns.
pub const RECURSION_LIMIT: usize = 64;

/// Returns `c` lowercased if `ignore_case` is true and `c` is ASCII uppercase.
fn possiblyLowercase(c: u8, ignore_case: bool): u8 {
    if (ignore_case && c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

/// Returns ASCII uppercase of `c`.
fn toAsciiUppercase(c: u8): u8 {
    if (c >= 'a' && c <= 'z') {
        return c - 32;
    }
    return c;
}

/// Returns true if `c` is an ASCII lowercase letter.
fn isAsciiLowercase(c: u8): bool {
    return c >= 'a' && c <= 'z';
}

/// Returns true if `c` is an ASCII uppercase letter.
fn isAsciiUppercase(c: u8): bool {
    return c >= 'A' && c <= 'Z';
}

/// Returns true if `c` is an ASCII alphabetic letter.
fn isAsciiAlphabetic(c: u8): bool {
    return isAsciiLowercase(c) || isAsciiUppercase(c);
}

/// Returns true if `c` is an ASCII decimal digit.
fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

/// Returns true if `c` is ASCII alphanumeric.
fn isAsciiAlphanumeric(c: u8): bool {
    return isAsciiAlphabetic(c) || isAsciiDigit(c);
}

/// Returns true if `c` is an ASCII control character.
fn isAsciiControl(c: u8): bool {
    return c <= 0x1F || c == 0x7F;
}

/// Returns true if `c` is an ASCII graphic character (0x21..=0x7E).
fn isAsciiGraphic(c: u8): bool {
    return c >= 0x21 && c <= 0x7E;
}

/// Returns true if `c` is an ASCII punctuation character.
fn isAsciiPunctuation(c: u8): bool {
    return (c >= 0x21 && c <= 0x2F) ||
        (c >= 0x3A && c <= 0x40) ||
        (c >= 0x5B && c <= 0x60) ||
        (c >= 0x7B && c <= 0x7E);
}

/// Returns true if `c` is an ASCII hexadecimal digit.
fn isAsciiHexdigit(c: u8): bool {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Matches Git's `isspace()` definition: `' '`, `\t`, `\n`, `\r`, `\x0b` (VT), `\x0c` (FF).
pub fn gitIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

/// Returns the first index of `needle` in `slice`, or `null`.
fn findByte(slice: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Returns true if two byte slices are equal.
fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Recursive Git wildmatch evaluation.
pub fn matchRecursive(pattern: []const u8, text: []const u8, mode: WildmatchMode, depth: usize): WildmatchResult {
    if (depth == RECURSION_LIMIT) {
        return WildmatchResult.RecursionLimitReached;
    }

    const ignore_case = mode.contains(WildmatchMode.IGNORE_CASE);
    const no_match_slash = mode.contains(WildmatchMode.NO_MATCH_SLASH_LITERAL);

    let p_pos: usize = 0;
    let t_pos: usize = 0;

    while (p_pos < pattern.len) {
        let p_idx: usize = p_pos;
        let p_ch: u8 = possiblyLowercase(pattern[p_pos], ignore_case);
        p_pos += 1;

        let t_idx: usize = 0;
        let t_ch: u8 = 0;
        if (t_pos < text.len) {
            t_idx = t_pos;
            t_ch = possiblyLowercase(text[t_pos], ignore_case);
            t_pos += 1;
        } else if (p_ch != STAR) {
            return WildmatchResult.AbortAll;
        } else {
            t_idx = text.len;
            t_ch = 0;
        }

        if (p_ch == BACKSLASH) {
            if (p_pos < pattern.len) {
                const escaped = possiblyLowercase(pattern[p_pos], ignore_case);
                p_pos += 1;
                if (escaped != t_ch) {
                    return WildmatchResult.NoMatch;
                } else {
                    continue;
                }
            } else {
                return WildmatchResult.NoMatch;
            }
        }

        if (p_ch == '?') {
            if (no_match_slash && t_ch == SLASH) {
                return WildmatchResult.NoMatch;
            } else {
                continue;
            }
        } else if (p_ch == STAR) {
            let match_slash = !no_match_slash;
            if (p_pos < pattern.len) {
                let next_p_idx = p_pos;
                let next_p_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                p_pos += 1;

                let has_next = false;
                if (next_p_ch == STAR) {
                    const has_leading = p_idx > 0;
                    const leading_is_slash = !has_leading || pattern[p_idx - 1] == SLASH;

                    while (p_pos < pattern.len && possiblyLowercase(pattern[p_pos], ignore_case) == STAR) {
                        p_pos += 1;
                    }
                    if (p_pos < pattern.len) {
                        next_p_idx = p_pos;
                        next_p_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                        p_pos += 1;
                        has_next = true;
                    } else {
                        has_next = false;
                    }

                    if (!no_match_slash) {
                        match_slash = true;
                    } else {
                        let next_ok = false;
                        if (!has_next) {
                            next_ok = true;
                        } else if (next_p_ch == SLASH) {
                            next_ok = true;
                        } else if (next_p_ch == BACKSLASH && p_pos < pattern.len && possiblyLowercase(pattern[p_pos], ignore_case) == SLASH) {
                            next_ok = true;
                        }

                        if (leading_is_slash && next_ok) {
                            if (has_next) {
                                const sub = matchRecursive(pattern[next_p_idx + 1..], text[t_idx..], mode, depth + 1);
                                if (sub == WildmatchResult.Match) {
                                    return WildmatchResult.Match;
                                }
                            }
                            match_slash = true;
                        } else {
                            match_slash = false;
                        }
                    }
                } else {
                    has_next = true;
                }

                if (!has_next) {
                    if (!match_slash && containsByte(text[t_idx..], SLASH)) {
                        // A trailing single `*` cannot cross `/` in path mode.
                        return WildmatchResult.AbortToStarStar;
                    } else {
                        return WildmatchResult.Match;
                    }
                } else {
                    p_idx = next_p_idx;
                    p_ch = next_p_ch;
                    if (!match_slash && p_ch == SLASH) {
                        if (distance_to_slash := findByte(text[t_idx..], SLASH)) {
                            // Advance t_pos by distance_to_slash
                            let k: usize = 0;
                            while (k < distance_to_slash && t_pos < text.len) {
                                t_pos += 1;
                                k += 1;
                            }
                            continue;
                        } else {
                            // A non-slash-matching `*/` needs a slash to finish the directory component.
                            return WildmatchResult.AbortAll;
                        }
                    }
                }
            } else {
                if (!match_slash && containsByte(text[t_idx..], SLASH)) {
                    return WildmatchResult.AbortToStarStar;
                } else {
                    return WildmatchResult.Match;
                }
            }

            while (true) {
                if (!isGlobChar(p_ch)) {
                    while (true) {
                        if ((!match_slash && t_ch == SLASH) || t_ch == p_ch) {
                            break;
                        }
                        if (t_pos < text.len) {
                            t_idx = t_pos;
                            t_ch = possiblyLowercase(text[t_pos], ignore_case);
                            t_pos += 1;
                        } else {
                            break;
                        }
                    }
                    if (t_ch != p_ch) {
                        return if (match_slash) WildmatchResult.AbortAll else WildmatchResult.AbortToStarStar;
                    }
                }
                const res = matchRecursive(pattern[p_idx..], text[t_idx..], mode, depth + 1);
                if (res != WildmatchResult.NoMatch) {
                    if (!match_slash || res != WildmatchResult.AbortToStarStar) {
                        return res;
                    }
                } else if (!match_slash && t_ch == SLASH) {
                    return WildmatchResult.AbortToStarStar;
                }
                if (t_pos < text.len) {
                    t_idx = t_pos;
                    t_ch = possiblyLowercase(text[t_pos], ignore_case);
                    t_pos += 1;
                } else {
                    return WildmatchResult.AbortAll;
                }
            }
        } else if (p_ch == BRACKET_OPEN) {
            if (p_pos >= pattern.len) {
                return WildmatchResult.AbortAll;
            }
            p_idx = p_pos;
            p_ch = possiblyLowercase(pattern[p_pos], ignore_case);
            p_pos += 1;

            if (p_ch == '^') {
                p_ch = NEGATE_CLASS;
            }
            const negated = p_ch == NEGATE_CLASS;

            let has_cur = false;
            let cur_idx: usize = p_idx;
            let cur_ch: u8 = p_ch;
            if (negated) {
                if (p_pos < pattern.len) {
                    cur_idx = p_pos;
                    cur_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                    p_pos += 1;
                    has_cur = true;
                } else {
                    has_cur = false;
                }
            } else {
                has_cur = true;
            }

            let prev_p_ch: u8 = 0;
            let matched = false;

            while (true) {
                if (!has_cur) {
                    return WildmatchResult.AbortAll;
                }
                if (cur_ch == BACKSLASH) {
                    if (p_pos >= pattern.len) {
                        return WildmatchResult.AbortAll;
                    }
                    const esc = possiblyLowercase(pattern[p_pos], ignore_case);
                    p_pos += 1;
                    if (esc == t_ch) {
                        matched = true;
                    } else {
                        prev_p_ch = esc;
                    }
                } else if (cur_ch == '-' && prev_p_ch != 0 && p_pos < pattern.len && possiblyLowercase(pattern[p_pos], ignore_case) != BRACKET_CLOSE) {
                    let end_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                    p_pos += 1;
                    if (end_ch == BACKSLASH) {
                        if (p_pos >= pattern.len) {
                            return WildmatchResult.AbortAll;
                        }
                        end_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                        p_pos += 1;
                    }
                    if (t_ch <= end_ch && t_ch >= prev_p_ch) {
                        matched = true;
                    } else if (ignore_case && isAsciiLowercase(t_ch)) {
                        const t_ch_upper = toAsciiUppercase(t_ch);
                        const end_upper = toAsciiUppercase(end_ch);
                        const prev_upper = toAsciiUppercase(prev_p_ch);
                        if ((t_ch_upper <= end_upper && t_ch_upper >= prev_upper) ||
                            (t_ch_upper <= prev_upper && t_ch_upper >= end_upper)) {
                            matched = true;
                        }
                    }
                    prev_p_ch = 0;
                } else if (cur_ch == BRACKET_OPEN && p_pos < pattern.len && possiblyLowercase(pattern[p_pos], ignore_case) == COLON) {
                    p_pos += 1;
                    while (p_pos < pattern.len && possiblyLowercase(pattern[p_pos], ignore_case) != BRACKET_CLOSE) {
                        p_pos += 1;
                    }
                    if (p_pos >= pattern.len) {
                        return WildmatchResult.AbortAll;
                    }
                    const closing_bracket_idx = p_pos;
                    p_pos += 1;
                    const BRACKET_COLON_BRACKET: usize = 3;
                    const diff = if (closing_bracket_idx >= cur_idx) closing_bracket_idx - cur_idx else 0;
                    if (diff < BRACKET_COLON_BRACKET || pattern[closing_bracket_idx - 1] != COLON) {
                        if (t_ch == BRACKET_OPEN) {
                            matched = true;
                        }
                        if (cur_idx > pattern.len) {
                            return WildmatchResult.AbortAll;
                        }
                        // Rewind p_pos back to cur_idx (the `[` position) just like Rust resets iterator to `pattern[p_idx..]`
                        p_pos = cur_idx + 1;
                    } else {
                        const cls = pattern[cur_idx + 2..closing_bracket_idx - 1];
                        if (sliceEq(cls, "alnum")) {
                            if (isAsciiAlphanumeric(t_ch)) matched = true;
                        } else if (sliceEq(cls, "alpha")) {
                            if (isAsciiAlphabetic(t_ch)) matched = true;
                        } else if (sliceEq(cls, "blank")) {
                            if (t_ch == ' ' || t_ch == '\t') matched = true;
                        } else if (sliceEq(cls, "cntrl")) {
                            if (isAsciiControl(t_ch)) matched = true;
                        } else if (sliceEq(cls, "digit")) {
                            if (isAsciiDigit(t_ch)) matched = true;
                        } else if (sliceEq(cls, "graph")) {
                            if (isAsciiGraphic(t_ch)) matched = true;
                        } else if (sliceEq(cls, "lower")) {
                            if (isAsciiLowercase(t_ch)) matched = true;
                        } else if (sliceEq(cls, "print")) {
                            if (t_ch >= 0x20 && t_ch <= 0x7E) matched = true;
                        } else if (sliceEq(cls, "punct")) {
                            if (isAsciiPunctuation(t_ch)) matched = true;
                        } else if (sliceEq(cls, "space")) {
                            if (gitIsSpace(t_ch)) matched = true;
                        } else if (sliceEq(cls, "upper")) {
                            if (isAsciiUppercase(t_ch) || (ignore_case && isAsciiLowercase(t_ch))) matched = true;
                        } else if (sliceEq(cls, "xdigit")) {
                            if (isAsciiHexdigit(t_ch)) matched = true;
                        } else {
                            return WildmatchResult.AbortAll;
                        }
                        prev_p_ch = 0;
                    }
                } else {
                    prev_p_ch = cur_ch;
                    if (cur_ch == t_ch) {
                        matched = true;
                    }
                }

                if (p_pos < pattern.len) {
                    cur_idx = p_pos;
                    cur_ch = possiblyLowercase(pattern[p_pos], ignore_case);
                    p_pos += 1;
                    has_cur = true;
                    if (cur_ch == BRACKET_CLOSE) {
                        break;
                    }
                } else {
                    has_cur = false;
                }
            }

            if (matched == negated || (no_match_slash && t_ch == SLASH)) {
                return WildmatchResult.NoMatch;
            }
            continue;
        } else {
            if (p_ch != t_ch) {
                return WildmatchResult.NoMatch;
            } else {
                continue;
            }
        }
    }

    if (t_pos >= text.len) {
        return WildmatchResult.Match;
    } else {
        return WildmatchResult.NoMatch;
    }
}

/// Employ pattern matching to see if `value` matches `pattern`.
///
/// `mode` can be used to adjust the way the matching is performed.
pub fn wildmatch(pattern: []const u8, value: []const u8, mode: WildmatchMode): bool {
    const res = matchRecursive(pattern, value, mode, 0);
    return res == WildmatchResult.Match;
}

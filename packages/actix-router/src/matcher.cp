// packages/actix-router/src/matcher.cp — Pure-CP regex matcher for `{name:regex}` route segments
// Supports: literals, `.`, `\d\D\w\W\s\S`, escaped chars, `[a-z0-9]`, `[^/]`,
// quantifiers `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}`, grouping `(...)`, and alternation `|`.

/// Maximum number of candidate end positions collected per regex segment match.
pub const MAX_CANDIDATES: usize = 64;

/// Check whether ASCII byte `c` is a digit (`0-9`).
fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

/// Check whether ASCII byte `c` is a word character (`[a-zA-Z0-9_]`).
fn isWord(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/// Check whether ASCII byte `c` is whitespace (` `, `\t`, `\n`, `\r`, `\x0B`, `\x0C`).
fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C;
}

/// Match an escaped character class or literal (`\d`, `\w`, `\s`, `\.`, etc.) against byte `c`.
fn matchEscape(esc: u8, c: u8): bool {
    if (esc == 'd') return isDigit(c);
    if (esc == 'D') return !isDigit(c);
    if (esc == 'w') return isWord(c);
    if (esc == 'W') return !isWord(c);
    if (esc == 's') return isSpace(c);
    if (esc == 'S') return !isSpace(c);
    if (esc == 't') return c == '\t';
    if (esc == 'n') return c == '\n';
    if (esc == 'r') return c == '\r';
    return c == esc;
}

/// Find the matching closing `]` for a character class starting at `pat[start] == '['`.
fn findClassEnd(pat: []const u8, start: usize): usize? {
    let i = start + 1;
    if (i < pat.len && pat[i] == '^') i += 1;
    if (i < pat.len && pat[i] == ']') i += 1;
    while (i < pat.len) {
        if (pat[i] == '\\' && i + 1 < pat.len) {
            i += 2;
            continue;
        }
        if (pat[i] == ']') return i;
        i += 1;
    }
    return null;
}

/// Match a character class `pat[start..=end]` (where `pat[start] == '['`, `pat[end] == ']'`) against `c`.
fn matchCharClass(pat: []const u8, start: usize, end: usize, c: u8): bool {
    let i = start + 1;
    let negated = false;
    if (i < end && pat[i] == '^') {
        negated = true;
        i += 1;
    }

    let matched = false;
    while (i < end) {
        if (pat[i] == '\\' && i + 1 < end) {
            if (matchEscape(pat[i + 1], c)) matched = true;
            i += 2;
            continue;
        }
        if (i + 2 < end && pat[i + 1] == '-') {
            const lo = pat[i];
            const hi = pat[i + 2];
            if (c >= lo && c <= hi) matched = true;
            i += 3;
            continue;
        }
        if (pat[i] == c) matched = true;
        i += 1;
    }

    if (negated) return !matched;
    return matched;
}

/// Find the matching closing `)` for a group starting at `pat[start] == '('`.
fn findGroupEnd(pat: []const u8, start: usize): usize? {
    let depth: usize = 0;
    let i = start;
    while (i < pat.len) {
        if (pat[i] == '\\' && i + 1 < pat.len) {
            i += 2;
            continue;
        }
        if (pat[i] == '[') {
            const cend = findClassEnd(pat, i) orelse return null;
            i = cend + 1;
            continue;
        }
        if (pat[i] == '(') {
            depth += 1;
        } else if (pat[i] == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

/// Parsed quantifier bounds `{min_rep, max_rep}` and next pattern offset.
struct Quantifier {
    min_rep: usize,
    max_rep: usize,
    next_pat: usize,
}

/// Parse an optional quantifier (`*`, `+`, `?`, `{m}`, `{m,}`, `{m,n}`) at `pat[pos]`.
fn parseQuantifier(pat: []const u8, pos: usize): Quantifier {
    const INF: usize = 1000000;
    if (pos >= pat.len) {
        return Quantifier { min_rep: 1, max_rep: 1, next_pat: pos };
    }
    const ch = pat[pos];
    if (ch == '*') {
        let np = pos + 1;
        if (np < pat.len && pat[np] == '?') np += 1;
        return Quantifier { min_rep: 0, max_rep: INF, next_pat: np };
    }
    if (ch == '+') {
        let np = pos + 1;
        if (np < pat.len && pat[np] == '?') np += 1;
        return Quantifier { min_rep: 1, max_rep: INF, next_pat: np };
    }
    if (ch == '?') {
        let np = pos + 1;
        if (np < pat.len && pat[np] == '?') np += 1;
        return Quantifier { min_rep: 0, max_rep: 1, next_pat: np };
    }
    if (ch == '{') {
        let i = pos + 1;
        let min_v: usize = 0;
        let saw_min = false;
        while (i < pat.len && isDigit(pat[i])) {
            saw_min = true;
            min_v = min_v * 10 + usize(pat[i] - '0');
            i += 1;
        }
        if (saw_min && i < pat.len) {
            if (pat[i] == '}') {
                return Quantifier { min_rep: min_v, max_rep: min_v, next_pat: i + 1 };
            }
            if (pat[i] == ',') {
                i += 1;
                if (i < pat.len && pat[i] == '}') {
                    return Quantifier { min_rep: min_v, max_rep: INF, next_pat: i + 1 };
                }
                let max_v: usize = 0;
                let saw_max = false;
                while (i < pat.len && isDigit(pat[i])) {
                    saw_max = true;
                    max_v = max_v * 10 + usize(pat[i] - '0');
                    i += 1;
                }
                if (saw_max && i < pat.len && pat[i] == '}') {
                    return Quantifier { min_rep: min_v, max_rep: max_v, next_pat: i + 1 };
                }
            }
        }
    }
    return Quantifier { min_rep: 1, max_rep: 1, next_pat: pos };
}

/// Check if a single-byte atom at `pat[atom_start..atom_end]` matches byte `c`.
fn matchSingleByteAtom(pat: []const u8, atom_start: usize, atom_end: usize, c: u8): bool {
    const first = pat[atom_start];
    if (first == '.') return true;
    if (first == '\\' && atom_start + 1 < atom_end) {
        return matchEscape(pat[atom_start + 1], c);
    }
    if (first == '[' && atom_end > atom_start + 1) {
        return matchCharClass(pat, atom_start, atom_end - 1, c);
    }
    return c == first;
}

/// Find the first top-level `|` alternation operator in `pat[p_start..p_end]`.
fn findTopLevelPipe(pat: []const u8, p_start: usize, p_end: usize): usize? {
    let depth: usize = 0;
    let i = p_start;
    while (i < p_end) {
        if (pat[i] == '\\' && i + 1 < p_end) {
            i += 2;
            continue;
        }
        if (pat[i] == '[') {
            const cend = findClassEnd(pat, i) orelse return null;
            i = cend + 1;
            continue;
        }
        if (pat[i] == '(') {
            depth += 1;
        } else if (pat[i] == ')') {
            if (depth > 0) depth -= 1;
        } else if (pat[i] == '|' && depth == 0) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Check whether `pat[p_start..p_end]` matches `text[t_start..t_end]` completely (anchored).
fn matchExactSlice(
    pat: []const u8,
    p_start: usize,
    p_end: usize,
    text: []const u8,
    t_start: usize,
    t_end: usize,
    depth: usize,
): bool {
    if (depth > 64) return false;

    // Handle top-level alternation `lhs|rhs`
    if (pipe := findTopLevelPipe(pat, p_start, p_end)) {
        if (matchExactSlice(pat, p_start, pipe, text, t_start, t_end, depth + 1)) {
            return true;
        }
        return matchExactSlice(pat, pipe + 1, p_end, text, t_start, t_end, depth + 1);
    }

    // Empty pattern matches empty slice
    if (p_start >= p_end) {
        return t_start == t_end;
    }

    // Parse next atom
    const atom_start = p_start;
    let atom_end = p_start + 1;
    let is_group = false;

    if (pat[p_start] == '\\' && p_start + 1 < p_end) {
        atom_end = p_start + 2;
    } else if (pat[p_start] == '[') {
        const cend = findClassEnd(pat, p_start) orelse return false;
        if (cend >= p_end) return false;
        atom_end = cend + 1;
    } else if (pat[p_start] == '(') {
        const gend = findGroupEnd(pat, p_start) orelse return false;
        if (gend >= p_end) return false;
        atom_end = gend + 1;
        is_group = true;
    } else if (pat[p_start] == '^') {
        if (t_start != 0) return false;
        return matchExactSlice(pat, p_start + 1, p_end, text, t_start, t_end, depth + 1);
    } else if (pat[p_start] == '$') {
        if (t_start != t_end) return false;
        return matchExactSlice(pat, p_start + 1, p_end, text, t_start, t_end, depth + 1);
    }

    const q = parseQuantifier(pat, atom_end);
    const next_p = if (q.next_pat <= p_end) q.next_pat else p_end;

    if (!is_group) {
        // Fast path for single-byte atoms: compute maximum consecutive matches
        let max_count: usize = 0;
        while (max_count < q.max_rep && t_start + max_count < t_end) {
            if (!matchSingleByteAtom(pat, atom_start, atom_end, text[t_start + max_count])) {
                break;
            }
            max_count += 1;
        }
        if (max_count < q.min_rep) return false;

        // Greedy backtracking from max_count down to min_rep
        let count = max_count;
        while (true) {
            if (matchExactSlice(pat, next_p, p_end, text, t_start + count, t_end, depth + 1)) {
                return true;
            }
            if (count == q.min_rep) break;
            count -= 1;
        }
        return false;
    }

    // Group atom `(...)`: skip optional non-capturing `(?:...)` prefix
    let inner_start = atom_start + 1;
    const inner_end = atom_end - 1;
    if (inner_start + 1 < inner_end && pat[inner_start] == '?' && pat[inner_start + 1] == ':') {
        inner_start += 2;
    }

    return matchGroupRep(
        pat,
        inner_start,
        inner_end,
        next_p,
        p_end,
        q.min_rep,
        q.max_rep,
        0,
        text,
        t_start,
        t_end,
        depth + 1,
    );
}

/// Match repeated occurrences of group `pat[g_start..g_end]` followed by `pat[next_p..p_end]`.
fn matchGroupRep(
    pat: []const u8,
    g_start: usize,
    g_end: usize,
    next_p: usize,
    p_end: usize,
    min_rep: usize,
    max_rep: usize,
    done: usize,
    text: []const u8,
    t_start: usize,
    t_end: usize,
    depth: usize,
): bool {
    if (depth > 64) return false;

    // Try taking another repetition greedily if allowed
    if (done < max_rep) {
        let split = t_end;
        while (split > t_start) {
            if (matchExactSlice(pat, g_start, g_end, text, t_start, split, depth + 1)) {
                if (matchGroupRep(
                    pat,
                    g_start,
                    g_end,
                    next_p,
                    p_end,
                    min_rep,
                    max_rep,
                    done + 1,
                    text,
                    split,
                    t_end,
                    depth + 1,
                )) {
                    return true;
                }
            }
            split -= 1;
        }
    }

    // If minimum repetitions satisfied, try matching remainder
    if (done >= min_rep) {
        return matchExactSlice(pat, next_p, p_end, text, t_start, t_end, depth + 1);
    }
    return false;
}

/// Returns `true` if the entire slice `text` matches regex `pattern`.
pub fn regexIsFullMatch(pattern: []const u8, text: []const u8): bool {
    return matchExactSlice(pattern, 0, pattern.len, text, 0, text.len, 0);
}

/// Collect candidate end offsets (longest first) where `pattern` matches `text[start..end]`.
///
/// Writes end offsets into `out_ends` and returns the number of candidates found.
pub fn regexFindCandidates(
    pattern: []const u8,
    text: []const u8,
    start: usize,
    out_ends: []usize,
): usize {
    let count: usize = 0;
    if (start > text.len) return 0;

    // Fast path for default segment pattern `[^/]+`
    if (pattern.len == 5 && pattern[0] == '[' && pattern[1] == '^' && pattern[2] == '/' && pattern[3] == ']' && pattern[4] == '+') {
        let limit = start;
        while (limit < text.len && text[limit] != '/') {
            limit += 1;
        }
        let end_pos = limit;
        while (end_pos > start && count < out_ends.len) {
            out_ends[count] = end_pos;
            count += 1;
            end_pos -= 1;
        }
        return count;
    }

    // Fast path for tail wildcard `.*`
    if (pattern.len == 2 && pattern[0] == '.' && pattern[1] == '*') {
        let end_pos = text.len;
        while (count < out_ends.len) {
            out_ends[count] = end_pos;
            count += 1;
            if (end_pos == start) break;
            end_pos -= 1;
        }
        return count;
    }

    // General regex: scan from longest end down to `start`
    let end_pos = text.len;
    while (count < out_ends.len) {
        if (matchExactSlice(pattern, 0, pattern.len, text, start, end_pos, 0)) {
            out_ends[count] = end_pos;
            count += 1;
        }
        if (end_pos == start) break;
        end_pos -= 1;
    }
    return count;
}

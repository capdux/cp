const std = @import("std");
import {
    BlockMarkers,
    Spacing,
    ProblemCode,
    Problem,
    Tokens,
    Line,
    Spec,
    isSpaceChar,
    splitSpace,
    trimStart,
    trimEnd,
    trimBoth,
} from "./primitives.cp";

/// Tokenize `@tag` prefix from `spec.source[0].tokens.description`.
pub fn tokenizeTag(allocator: std.mem.Allocator, spec: *Spec): !void {
    if (spec.source.items.len == 0) return;
    let tok = &spec.source.items[0].tokens;
    const sp = splitSpace(tok.description);
    const rest = sp.right;

    if (rest.len < 2 or rest[0] != '@') {
        try spec.problems.append(allocator, Problem {
            code: ProblemCode.spec_tag_prefix,
            msg: "tag should start with \"@\" symbol",
            line: spec.source.items[0].number,
            critical: true,
        });
        return;
    }

    let tag_end: usize = 1;
    while (tag_end < rest.len and !isSpaceChar(rest[tag_end])) {
        if (rest[tag_end] == '/') return;
        tag_end += 1;
    }

    const full_tag = rest[0..tag_end];
    const after = splitSpace(rest[tag_end..]);

    tok.tag = full_tag;
    tok.post_tag = after.left;
    tok.description = after.right;
    spec.tag = full_tag[1..];
}

struct TypeLineRef {
    line_idx: usize,
    raw_type: []const u8,
}

/// Tokenize `{type}` across single or multiple lines with balanced curly braces.
pub fn tokenizeType(allocator: std.mem.Allocator, spec: *Spec, spacing: Spacing): !void {
    if (spec.source.items.len == 0) return;

    let curlies: i32 = 0;
    let refs: std.ArrayListUnmanaged(TypeLineRef) = .empty;
    defer refs.deinit(allocator);

    let desc_begun = false;
    let first_iter = true;

    for (li of 0..spec.source.items.len) {
        const desc = spec.source.items[li].tokens.description;
        if (!desc_begun) {
            if (trimBoth(desc).len > 0) {
                desc_begun = true;
            } else {
                continue;
            }
        }
        if (first_iter and (desc.len == 0 or desc[0] != '{')) return;
        first_iter = false;

        let take_len: usize = 0;
        for (i of 0..desc.len) {
            const ch = desc[i];
            if (ch == '{') curlies += 1;
            if (ch == '}') curlies -= 1;
            take_len = i + 1;
            if (curlies == 0) break;
        }
        try refs.append(allocator, TypeLineRef { line_idx: li, raw_type: desc[0..take_len] });
        if (curlies == 0) break;
    }

    if (!desc_begun) return;

    if (curlies != 0) {
        try spec.problems.append(allocator, Problem {
            code: ProblemCode.spec_type_unpaired_curlies,
            msg: "unpaired curlies",
            line: spec.source.items[0].number,
            critical: true,
        });
        return;
    }

    const first_offset = spec.source.items[refs.items[0].line_idx].tokens.post_delimiter.len;
    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    defer parts.deinit(allocator);

    for (ri of 0..refs.items.len) {
        const r = refs.items[ri];
        let tok = &spec.source.items[r.line_idx].tokens;
        let tok_type = r.raw_type;
        if (ri > 0 and tok.post_delimiter.len > first_offset) {
            const extra_ws = tok.post_delimiter[first_offset..];
            const combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ extra_ws, r.raw_type });
            tok_type = try spec.trackOwned(allocator, combined);
            tok.post_delimiter = tok.post_delimiter[0..first_offset];
        }
        tok.type_tok = tok_type;
        const after = splitSpace(tok.description[r.raw_type.len..]);
        tok.post_type = after.left;
        tok.description = after.right;
        try parts.append(allocator, tok_type);
    }

    // Strip outer '{' from first part and '}' from last part
    if (parts.items.len > 0) {
        if (parts.items[0].len > 0 and parts.items[0][0] == '{') {
            parts.items[0] = parts.items[0][1..];
        }
        const last = parts.items.len - 1;
        if (parts.items[last].len > 0 and parts.items[last][parts.items[last].len - 1] == '}') {
            parts.items[last] = parts.items[last][0 .. parts.items[last].len - 1];
        }
    }

    let joined: std.ArrayListUnmanaged(u8) = .empty;
    errdefer joined.deinit(allocator);
    for (pi of 0..parts.items.len) {
        if (spacing == Spacing.compact) {
            try joined.appendSlice(allocator, trimBoth(parts.items[pi]));
        } else {
            if (pi > 0) try joined.append(allocator, '\n');
            try joined.appendSlice(allocator, parts.items[pi]);
        }
    }
    const owned = try joined.toOwnedSlice(allocator);
    spec.type_str = try spec.trackOwned(allocator, owned);
}

fn isQuoteChar(c: u8): bool {
    return c == '"' or c == '\'' or c == '`';
}

/// Detect bare '=' outside quotes that is not '==', '!=', '<=', '>=', or '=>'.
fn hasBareEqual(s: []const u8): bool {
    let in_quote: u8 = 0;
    for (i of 0..s.len) {
        const ch = s[i];
        if (in_quote != 0) {
            if (ch == in_quote) in_quote = 0;
            continue;
        }
        if (isQuoteChar(ch)) {
            in_quote = ch;
            continue;
        }
        if (ch == '=') {
            const prev: u8 = if (i > 0) s[i - 1] else 0;
            const next: u8 = if (i + 1 < s.len) s[i + 1] else 0;
            const prev_ok = prev != '=' and prev != '!' and prev != '<' and prev != '>';
            const next_ok = next != '=' and next != '>';
            if (prev_ok and next_ok) return true;
        }
    }
    return false;
}

struct NameScan {
    name: []const u8,
    brackets: i32,
    unclosed_quote: bool,
}

fn scanName(source: []const u8, skip_quotes: bool): NameScan {
    let brackets: i32 = 0;
    let in_quote: u8 = 0;
    let end_idx: usize = 0;

    for (i of 0..source.len) {
        const ch = source[i];
        if (brackets == 0 and isSpaceChar(ch)) break;
        if (in_quote != 0) {
            if (ch == in_quote) in_quote = 0;
        } else if (skip_quotes and brackets > 0 and isQuoteChar(ch)) {
            in_quote = ch;
        } else if (ch == '[') {
            brackets += 1;
        } else if (ch == ']') {
            brackets -= 1;
        }
        end_idx = i + 1;
    }
    return NameScan {
        name: source[0..end_idx],
        brackets: brackets,
        unclosed_quote: in_quote != 0,
    };
}

fn isJsIdentStart(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '$' or c == '_' or c == '.';
}

fn isJsIdentContinue(c: u8): bool {
    return isJsIdentStart(c) or (c >= '0' and c <= '9');
}

/// Tokenize `[name=default]`, `"quoted"`, or `name=default` into `spec.name`, `spec.optional`, `spec.default_val`.
pub fn tokenizeName(allocator: std.mem.Allocator, spec: *Spec): !void {
    if (spec.source.items.len == 0) return;

    let final_type_line: usize = 0;
    for (i of 0..spec.source.items.len) {
        if (spec.source.items[i].tokens.type_tok.len > 0) final_type_line = i;
    }

    if (spec.type_str.len > 0) {
        while (final_type_line < spec.source.items.len) {
            if (trimBoth(spec.source.items[final_type_line].tokens.description).len > 0) break;
            if (final_type_line + 1 >= spec.source.items.len) break;
            final_type_line += 1;
        }
    }

    let tok = &spec.source.items[final_type_line].tokens;
    const source = trimStart(tok.description);
    if (source.len == 0) return;

    // Quoted literal name: "foo bar"
    if (source[0] == '"') {
        if (close_rel := std.mem.indexOfScalar(u8, source[1..], '"')) {
            const inner = source[1 .. 1 + close_rel];
            const full_tok = source[0 .. 2 + close_rel];
            spec.name = inner;
            tok.name = full_tok;
            const after = splitSpace(source[full_tok.len..]);
            tok.post_name = after.left;
            tok.description = after.right;
            return;
        }
    }

    const quoted_scan = scanName(source, true);
    const scanned = if (!quoted_scan.unclosed_quote and quoted_scan.brackets == 0)
        quoted_scan
    else
        scanName(source, false);

    if (scanned.brackets != 0) {
        try spec.problems.append(allocator, Problem {
            code: ProblemCode.spec_name_unpaired_brackets,
            msg: "unpaired brackets",
            line: spec.source.items[0].number,
            critical: true,
        });
        return;
    }

    const name_token = scanned.name;
    let name = name_token;
    let optional = false;
    let default_val: ([]const u8)? = null;

    if (name_token.len >= 2 and name_token[0] == '[' and name_token[name_token.len - 1] == ']') {
        optional = true;
        if (eq_idx := std.mem.indexOfScalar(u8, name_token[1 .. name_token.len - 1], '=')) {
            name = trimBoth(name_token[1 .. 1 + eq_idx]);
            default_val = trimBoth(name_token[2 + eq_idx .. name_token.len - 1]);
        } else {
            name = trimBoth(name_token[1 .. name_token.len - 1]);
        }

        if (name.len == 0) {
            try spec.problems.append(allocator, Problem {
                code: ProblemCode.spec_name_empty_name,
                msg: "empty name",
                line: spec.source.items[0].number,
                critical: true,
            });
            return;
        }
        if (dv := default_val) {
            if (dv.len == 0) {
                try spec.problems.append(allocator, Problem {
                    code: ProblemCode.spec_name_empty_default,
                    msg: "empty default value",
                    line: spec.source.items[0].number,
                    critical: true,
                });
                return;
            }
            if (hasBareEqual(dv)) {
                try spec.problems.append(allocator, Problem {
                    code: ProblemCode.spec_name_invalid_default,
                    msg: "invalid default value syntax",
                    line: spec.source.items[0].number,
                    critical: true,
                });
                return;
            }
        }
    } else if (!optional) {
        // Check for unbracketed `ident=default` (excluding `=>`)
        let eq_pos: usize? = null;
        for (i of 0..name.len) {
            if (name[i] == '=' and (i + 1 >= name.len or name[i + 1] != '>')) {
                eq_pos = i;
                break;
            }
        }
        if (ep := eq_pos) {
            const pre = trimBoth(name_token[0..ep]);
            const post = trimBoth(name_token[ep + 1 ..]);
            if (pre.len == 0) {
                try spec.problems.append(allocator, Problem {
                    code: ProblemCode.spec_name_empty_name,
                    msg: "empty name",
                    line: spec.source.items[0].number,
                    critical: true,
                });
                return;
            }
            if (post.len == 0) {
                try spec.problems.append(allocator, Problem {
                    code: ProblemCode.spec_name_empty_default,
                    msg: "empty default value",
                    line: spec.source.items[0].number,
                    critical: true,
                });
                return;
            }
            let valid_ident = isJsIdentStart(pre[0]);
            for (k of 1..pre.len) {
                if (!isJsIdentContinue(pre[k])) {
                    valid_ident = false;
                    break;
                }
            }
            if (valid_ident) {
                if (hasBareEqual(post)) {
                    try spec.problems.append(allocator, Problem {
                        code: ProblemCode.spec_name_invalid_default,
                        msg: "invalid default value syntax",
                        line: spec.source.items[0].number,
                        critical: true,
                    });
                    return;
                }
                name = pre;
                default_val = post;
            }
        }
    }

    spec.optional = optional;
    spec.name = name;
    spec.default_val = default_val;
    tok.name = name_token;
    const after = splitSpace(source[name_token.len..]);
    tok.post_name = after.left;
    tok.description = after.right;
}

/// Join description lines using `compact` or `preserve` spacing.
pub fn joinDescriptions(
    allocator: std.mem.Allocator,
    lines: []const Line,
    spacing: Spacing,
    markers: BlockMarkers,
): ![]u8 {
    if (lines.len == 0) return unsafe { allocator.dupe(u8, "") };

    if (spacing == Spacing.compact) {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        for (ln of lines) {
            const trimmed = trimBoth(ln.tokens.description);
            if (trimmed.len == 0) continue;
            if (out.items.len > 0) try out.append(allocator, ' ');
            try out.appendSlice(allocator, trimmed);
        }
        return out.toOwnedSlice(allocator);
    }

    // Preserve spacing mode
    let start_idx: usize = 0;
    let end_idx: usize = lines.len;

    if (lines[0].tokens.description.len == 0 and std.mem.eql(u8, lines[0].tokens.delimiter, markers.start)) {
        start_idx = 1;
    }
    if (end_idx > start_idx) {
        const last_ln = lines[end_idx - 1];
        if (last_ln.tokens.description.len == 0 and std.mem.endsWith(u8, last_ln.tokens.end, markers.end)) {
            end_idx -= 1;
        }
    }
    let slice_start = start_idx;
    for (i of start_idx..end_idx) {
        if (lines[i].tokens.type_tok.len > 0) slice_start = i;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (i of slice_start..end_idx) {
        if (i > slice_start) try out.append(allocator, '\n');
        const t = lines[i].tokens;
        if (t.delimiter.len == 0) {
            try out.appendSlice(allocator, t.start);
        } else if (t.post_delimiter.len > 1) {
            try out.appendSlice(allocator, t.post_delimiter[1..]);
        }
        try out.appendSlice(allocator, t.description);
    }
    return out.toOwnedSlice(allocator);
}

pub fn tokenizeDescription(
    allocator: std.mem.Allocator,
    spec: *Spec,
    spacing: Spacing,
    markers: BlockMarkers,
): !void {
    const joined = try joinDescriptions(allocator, spec.source.items, spacing, markers);
    spec.description = try spec.trackOwned(allocator, joined);
}

// cpc_cp/src/formatter.cp
// 1:1 lossless port of cpc/src/formatter.rs (`cpc fmt`):
// 4-space indentation, preserved comments/strings/raw blocks, collapsed blank lines,
// normalized control-flow spacing (`if (`, `while (`, `for (`, `else {`), idempotent output.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";

const INDENT_STR: []const u8 = "    ";

pub fn shouldSkipDir(name: []const u8): bool {
    return std.mem.eql(u8, name, ".cap")
        || std.mem.eql(u8, name, "cap_modules")
        || std.mem.eql(u8, name, "vendor")
        || std.mem.eql(u8, name, "bin")
        || std.mem.eql(u8, name, "temp")
        || std.mem.eql(u8, name, ".git")
        || std.mem.eql(u8, name, "target")
        || std.mem.eql(u8, name, "zig-cache")
        || std.mem.eql(u8, name, ".zig-cache")
        || std.mem.eql(u8, name, "zig-out")
        || std.mem.eql(u8, name, "node_modules");
}

fn isAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isIdentChar(b: u8): bool {
    return isAlpha(b) || (b >= '0' && b <= '9') || b == '_';
}

fn isAsciiWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn trimBoth(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiWs(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isAsciiWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn trimStartSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t')) : (start += 1) {}
    return s[start..];
}

fn trimEndSpaces(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[0..end];
}

fn pushIndent(out: *OwnedBytes, level: usize): RaiiColError!void {
    let i: usize = 0;
    while (i < level) : (i += 1) {
        out.appendSlice(INDENT_STR)?;
    }
}

/// Count consecutive leading closing delimiters (`}`, `)`, `]`) at the start of a trimmed line,
/// allowing spaces/tabs between them (e.g. `});`, `])`, `} else {`).
fn countLeadingClosers(trimmed: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const b = trimmed[i];
        if (b == '}' || b == ')' || b == ']') {
            count += 1;
        } else if (b == ' ' || b == '\t') {
            continue;
        } else {
            break;
        }
    }
    return count;
}

/// Scan a Zig raw block line updating `brace_depth`, respecting `//`, `"..."`, `'...'`, and `\\...`.
fn scanZigLine(line: []const u8, brace_depth: *usize) {
    const trimmed_start = trimStartSpaces(line);
    if (std.mem.startsWith(u8, trimmed_start, "\\\\")) {
        return;
    }
    const len = line.len;
    let i: usize = 0;
    while (i < len) {
        const b = line[i];
        if (b == '/' && i + 1 < len && line[i + 1] == '/') {
            break;
        }
        if (b == '"') {
            i += 1;
            while (i < len) {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (line[i] == '"') {
                    i += 1;
                    break;
                }
                i += 1;
            }
            continue;
        }
        if (b == '\'') {
            i += 1;
            while (i < len) {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (line[i] == '\'') {
                    i += 1;
                    break;
                }
                i += 1;
            }
            continue;
        }
        if (b == '{') {
            brace_depth.* += 1;
        } else if (b == '}') {
            if (brace_depth.* > 0) brace_depth.* -= 1;
            if (brace_depth.* == 0) return;
        }
        i += 1;
    }
}

struct FmtState {
    indent: usize = 0,
    in_block_comment: bool = false,
    in_template_str: bool = false,
    in_zig_block: bool = false,
    zig_brace_depth: usize = 0,
    zig_base_indent: usize = 0,
}

fn processNormalCode(
    line: []const u8,
    st: *FmtState,
    line_indent: usize,
    out: *OwnedBytes,
): RaiiColError!void {
    out.clear();
    const len = line.len;
    let i: usize = 0;
    let prev_non_ws: u8 = 0;

    while (i < len) {
        const b = line[i];

        // Single-line comment `// ...` -> verbatim
        if (b == '/' && i + 1 < len && line[i + 1] == '/') {
            out.appendSlice(line[i..])?;
            break;
        }

        // Block comment `/* ... */`
        if (b == '/' && i + 1 < len && line[i + 1] == '*') {
            if (rel_end := std.mem.indexOf(u8, line[i + 2 ..], "*/")) {
                const end = i + 2 + rel_end + 2;
                out.appendSlice(line[i..end])?;
                i = end;
                continue;
            } else {
                out.appendSlice(line[i..])?;
                st.in_block_comment = true;
                break;
            }
        }

        // Double-quoted string `"..."`
        if (b == '"') {
            const start = i;
            i += 1;
            while (i < len) {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (line[i] == '"') {
                    i += 1;
                    break;
                }
                i += 1;
            }
            out.appendSlice(line[start..i])?;
            prev_non_ws = '"';
            continue;
        }

        // Single-quoted char literal `'...'`
        if (b == '\'') {
            const start = i;
            i += 1;
            while (i < len) {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (line[i] == '\'') {
                    i += 1;
                    break;
                }
                i += 1;
            }
            out.appendSlice(line[start..i])?;
            prev_non_ws = '\'';
            continue;
        }

        // Backtick template string
        if (b == '`') {
            const start = i;
            i += 1;
            let closed = false;
            while (i < len) {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (line[i] == '`') {
                    i += 1;
                    closed = true;
                    break;
                }
                i += 1;
            }
            out.appendSlice(line[start..i])?;
            if (!closed) {
                st.in_template_str = true;
                break;
            }
            prev_non_ws = '`';
            continue;
        }

        // Identifiers / keywords
        if (isAlpha(b) || b == '_') {
            const start = i;
            while (i < len && isIdentChar(line[i])) : (i += 1) {}
            const word = line[start..i];
            const preceded_by_dot = prev_non_ws == '.';

            // Detect raw Zig escape block
            if (std.mem.eql(u8, word, "zig") && !preceded_by_dot) {
                let j = i;
                while (j < len && (line[j] == ' ' || line[j] == '\t')) : (j += 1) {}
                if (j < len && line[j] == '{') {
                    out.appendSlice("zig {")?;
                    i = j + 1;
                    let depth: usize = 1;
                    const raw_start = i;
                    while (i < len && depth > 0) {
                        const cb = line[i];
                        if (cb == '/' && i + 1 < len && line[i + 1] == '/') {
                            i = len;
                            break;
                        }
                        if (cb == '"') {
                            i += 1;
                            while (i < len) {
                                if (line[i] == '\\' && i + 1 < len) {
                                    i += 2;
                                    continue;
                                }
                                if (line[i] == '"') {
                                    i += 1;
                                    break;
                                }
                                i += 1;
                            }
                            continue;
                        }
                        if (cb == '\'') {
                            i += 1;
                            while (i < len) {
                                if (line[i] == '\\' && i + 1 < len) {
                                    i += 2;
                                    continue;
                                }
                                if (line[i] == '\'') {
                                    i += 1;
                                    break;
                                }
                                i += 1;
                            }
                            continue;
                        }
                        if (cb == '{') {
                            depth += 1;
                        } else if (cb == '}') {
                            depth -= 1;
                        }
                        i += 1;
                    }
                    out.appendSlice(line[raw_start..i])?;
                    if (depth > 0) {
                        st.in_zig_block = true;
                        st.zig_brace_depth = depth;
                        st.zig_base_indent = line_indent;
                        break;
                    }
                    prev_non_ws = '}';
                    continue;
                }
            }

            // Normalize control-flow keyword spacing: `if (`, `while (`, `for (`, `else {`
            if (!preceded_by_dot
                && (std.mem.eql(u8, word, "if") || std.mem.eql(u8, word, "while") || std.mem.eql(u8, word, "for")))
            {
                let j = i;
                while (j < len && (line[j] == ' ' || line[j] == '\t')) : (j += 1) {}
                if (j < len && line[j] == '(') {
                    out.appendSlice(word)?;
                    out.appendSlice(" (")?;
                    st.indent += 1;
                    i = j + 1;
                    prev_non_ws = '(';
                    continue;
                }
            } else if (!preceded_by_dot && std.mem.eql(u8, word, "else")) {
                let j = i;
                while (j < len && (line[j] == ' ' || line[j] == '\t')) : (j += 1) {}
                if (j < len && line[j] == '{') {
                    out.appendSlice("else {")?;
                    st.indent += 1;
                    i = j + 1;
                    prev_non_ws = '{';
                    continue;
                }
            }

            out.appendSlice(word)?;
            prev_non_ws = line[i - 1];
            continue;
        }

        // Delimiters that affect indentation
        if (b == '{' || b == '(' || b == '[') {
            st.indent += 1;
            out.appendByte(b)?;
            prev_non_ws = b;
            i += 1;
        } else if (b == '}' || b == ')' || b == ']') {
            if (st.indent > 0) st.indent -= 1;
            out.appendByte(b)?;
            prev_non_ws = b;
            i += 1;
        } else {
            const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 1;
            const end = if (i + seq_len <= len) (i + seq_len) else (i + 1);
            out.appendSlice(line[i..end])?;
            if (!isAsciiWs(b)) {
                prev_non_ws = b;
            }
            i = end;
        }
    }
}

/// Format a CP source string with 4-space indentation, preserved comments/strings/raw blocks,
/// collapsed blank lines (at most 1), normalized control-flow spacing, trimmed trailing whitespace,
/// and a single trailing newline. Strictly idempotent.
pub fn formatSource(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
    // Normalize CRLF / CR -> LF
    let normalized = OwnedBytes.init(alloc);
    normalized.reserve(src.len)?;
    let ni: usize = 0;
    while (ni < src.len) : (ni += 1) {
        if (src[ni] == '\r') {
            normalized.appendByte('\n')?;
            if (ni + 1 < src.len && src[ni + 1] == '\n') {
                ni += 1;
            }
        } else {
            normalized.appendByte(src[ni])?;
        }
    }

    const norm_slice = normalized.asSlice();
    let out = OwnedBytes.init(alloc);
    out.reserve(norm_slice.len + 64)?;
    let line_buf = OwnedBytes.init(alloc);

    let st = FmtState{};
    let pending_blank = false;
    let has_emitted_any = false;

    let pos: usize = 0;
    let finished = false;
    while (!finished) {
        let line_end = pos;
        while (line_end < norm_slice.len && norm_slice[line_end] != '\n') : (line_end += 1) {}
        const raw_line = norm_slice[pos..line_end];
        if (line_end < norm_slice.len) {
            pos = line_end + 1;
        } else {
            finished = true;
        }

        // 1. Inside a multi-line raw Zig block: preserve content verbatim
        if (st.in_zig_block) {
            if (pending_blank && has_emitted_any) {
                out.appendByte('\n')?;
                pending_blank = false;
            }
            const trimmed = trimBoth(raw_line);
            let depth_after = st.zig_brace_depth;
            scanZigLine(raw_line, &depth_after);
            if (depth_after == 0) {
                st.in_zig_block = false;
                st.zig_brace_depth = 0;
                if (trimmed.len > 0 && trimmed[0] == '}') {
                    pushIndent(&out, st.zig_base_indent)?;
                    out.appendSlice(trimmed)?;
                    out.appendByte('\n')?;
                } else {
                    out.appendSlice(trimEndSpaces(raw_line))?;
                    out.appendByte('\n')?;
                }
                st.indent = st.zig_base_indent;
                has_emitted_any = true;
            } else {
                st.zig_brace_depth = depth_after;
                out.appendSlice(trimEndSpaces(raw_line))?;
                out.appendByte('\n')?;
                has_emitted_any = true;
            }
            continue;
        }

        // 2. Inside a multi-line template string: preserve verbatim
        if (st.in_template_str) {
            if (pending_blank && has_emitted_any) {
                out.appendByte('\n')?;
                pending_blank = false;
            }
            out.appendSlice(raw_line)?;
            out.appendByte('\n')?;
            has_emitted_any = true;

            let ti: usize = 0;
            while (ti < raw_line.len) {
                if (raw_line[ti] == '\\' && ti + 1 < raw_line.len) {
                    ti += 2;
                    continue;
                }
                if (raw_line[ti] == '`') {
                    st.in_template_str = false;
                    const rest = raw_line[ti + 1 ..];
                    const cur_indent = st.indent;
                    processNormalCode(rest, &st, cur_indent, &line_buf)?;
                    break;
                }
                ti += 1;
            }
            continue;
        }

        // 3. Inside a multi-line `/* ... */` block comment
        if (st.in_block_comment) {
            if (pending_blank && has_emitted_any) {
                out.appendByte('\n')?;
                pending_blank = false;
            }
            const trimmed = trimBoth(raw_line);
            if (trimmed.len == 0) {
                out.appendByte('\n')?;
            } else if (trimmed[0] == '*') {
                pushIndent(&out, st.indent)?;
                out.appendByte(' ')?;
                out.appendSlice(trimmed)?;
                out.appendByte('\n')?;
            } else {
                out.appendSlice(trimEndSpaces(raw_line))?;
                out.appendByte('\n')?;
            }
            has_emitted_any = true;

            if (end_idx := std.mem.indexOf(u8, raw_line, "*/")) {
                st.in_block_comment = false;
                const rest = raw_line[end_idx + 2 ..];
                if (trimBoth(rest).len > 0) {
                    const cur_indent = st.indent;
                    processNormalCode(rest, &st, cur_indent, &line_buf)?;
                }
            }
            continue;
        }

        // 4. Normal CP line
        const trimmed = trimBoth(raw_line);
        if (trimmed.len == 0) {
            if (has_emitted_any) {
                pending_blank = true;
            }
            continue;
        }

        if (pending_blank && has_emitted_any) {
            out.appendByte('\n')?;
            pending_blank = false;
        }

        // Zig multiline string literal line `\\...`: align leading indent only, preserve body
        if (std.mem.startsWith(u8, trimmed, "\\\\")) {
            pushIndent(&out, st.indent)?;
            out.appendSlice(trimStartSpaces(raw_line))?;
            out.appendByte('\n')?;
            has_emitted_any = true;
            continue;
        }

        const leading_closers = countLeadingClosers(trimmed);
        const line_indent = if (st.indent >= leading_closers) (st.indent - leading_closers) else 0;

        processNormalCode(trimmed, &st, line_indent, &line_buf)?;

        pushIndent(&out, line_indent)?;
        out.appendSlice(trimEndSpaces(line_buf.asSlice()))?;
        out.appendByte('\n')?;
        has_emitted_any = true;
    }

    return out;
}

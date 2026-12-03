// Source: crates.io/textwrap (https://github.com/mgeisler/textwrap)
// @cap/textwrap — Zero-allocation ANSI-aware text wrapping, width, indent/dedent & truncation
// Clean-room MIT implementation inspired by npm `wrap-ansi`, `word-wrap`, `strip-indent`,
// and Rust `textwrap`.
// Accelerated with 16-lane @Vector(16, u8) SIMD scanning, comptime 256-entry LUT, and @memcpy.

import { charWidth } from "../../unicode-width/src/index.cp";
import { isSpace, strEq } from "cap:ascii";
import { writeStr } from "cap:fmt";

type TwVec16 = @Vector(16, u8);
type TwBool16 = @Vector(16, bool);

fn twFindByteSimd(s: string, target: u8, start: usize) -> usize {
    let i = start;
    const len = s.len;
    const vt: TwVec16 = @splat(target);
    while (i + 16 <= len) {
        const v: TwVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == vt)) {
            break;
        }
        i += 16;
    }
    while (i < len && s[i] != target) {
        i += 1;
    }
    return i;
}

fn twFindTwoBytesSimd(s: string, a: u8, b: u8, start: usize) -> usize {
    let i = start;
    const len = s.len;
    const va: TwVec16 = @splat(a);
    const vb: TwVec16 = @splat(b);
    while (i + 16 <= len) {
        const v: TwVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == va) || @reduce(.Or, v == vb)) {
            break;
        }
        i += 16;
    }
    while (i < len && s[i] != a && s[i] != b) {
        i += 1;
    }
    return i;
}

fn twCopySlice(out: []u8, pos: usize, src: string) -> usize {
    if (pos >= out.len || src.len == 0) {
        return pos;
    }
    const avail = out.len - pos;
    const n = if (src.len < avail) src.len else avail;
    @memcpy(out[pos .. pos + n], src[0..n]);
    return pos + n;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WrapOptions {
    pub width: usize,
    pub break_words: bool,
    pub preserve_newlines: bool,

    pub static fn defaults() -> WrapOptions {
        return WrapOptions{
            width: 80,
            break_words: true,
            preserve_newlines: true,
        };
    }

    pub static fn withWidth(width: usize) -> WrapOptions {
        return WrapOptions{
            width: width,
            break_words: true,
            preserve_newlines: true,
        };
    }
}

struct DecodedChar {
    cp: u32,
    len: usize,
}

struct WrapCursor {
    pos: usize,
    col: usize,
}

fn appendByte(out: []u8, pos: usize, c: u8) -> usize {
    if (pos < out.len) {
        out[pos] = c;
        return pos + 1;
    }
    return pos;
}

fn decodeUtf8(s: string, pos: usize) -> DecodedChar {
    const b0 = s[pos];
    if (b0 < 0x80) {
        return DecodedChar{ cp: b0 as u32, len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len) {
        const b1 = s[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            return DecodedChar{ cp: cp, len: 2 };
        }
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x0F) as u32) << 12)
                | (((b1 & 0x3F) as u32) << 6)
                | ((b2 & 0x3F) as u32);
            return DecodedChar{ cp: cp, len: 3 };
        }
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const b3 = s[pos + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x07) as u32) << 18)
                | (((b1 & 0x3F) as u32) << 12)
                | (((b2 & 0x3F) as u32) << 6)
                | ((b3 & 0x3F) as u32);
            return DecodedChar{ cp: cp, len: 4 };
        }
    }
    return DecodedChar{ cp: b0 as u32, len: 1 };
}

/// If `s[pos]` begins an ANSI escape sequence (CSI `\x1b[...`, OSC `\x1b]...`, or 2-byte Fe/Fp),
/// returns its byte length; otherwise returns 0.
fn ansiSeqLen(s: string, pos: usize) -> usize {
    if (pos >= s.len || s[pos] != 0x1B) {
        return 0;
    }
    if (pos + 1 >= s.len) {
        return 1;
    }
    const next = s[pos + 1];
    // CSI: ESC [ <params 0x30..0x3F>* <intermediates 0x20..0x2F>* <final 0x40..0x7E>
    if (next == '[') {
        let i = pos + 2;
        while (i < s.len && s[i] >= 0x30 && s[i] <= 0x3F) {
            i += 1;
        }
        while (i < s.len && s[i] >= 0x20 && s[i] <= 0x2F) {
            i += 1;
        }
        if (i < s.len && s[i] >= 0x40 && s[i] <= 0x7E) {
            i += 1;
        }
        return i - pos;
    }
    // OSC: ESC ] ... (BEL | ESC \)
    if (next == ']') {
        let i = pos + 2;
        while (i < s.len) {
            i = twFindTwoBytesSimd(s, 0x07 as u8, 0x1B as u8, i);
            if (i >= s.len) {
                break;
            }
            if (s[i] == 0x07) {
                return (i + 1) - pos;
            }
            if (s[i] == 0x1B && i + 1 < s.len && s[i + 1] == '\\') {
                return (i + 2) - pos;
            }
            i += 1;
        }
        return s.len - pos;
    }
    return 2;
}

fn isAnsiReset(s: string, pos: usize, seq_len: usize) -> bool {
    // Matches `\x1b[0m` or `\x1b[m`
    const slice = s[pos..pos + seq_len];
    return strEq(slice, "\x1b[0m") || strEq(slice, "\x1b[m");
}

/// Returns terminal display column width (0, 1, or 2) for a Unicode codepoint.
fn codepointWidth(cp: u32) -> usize {
    return charWidth(cp);
}

fn isSpaceByte(c: u8) -> bool {
    return c == ' ' || c == '\t';
}

// ---------------------------------------------------------------------------
// Public API: Display Width & ANSI Stripping
// ---------------------------------------------------------------------------

/// Computes the visual terminal column width of `s`.
/// Skips ANSI CSI/OSC escape sequences and counts CJK / fullwidth characters as 2 columns.
pub fn displayWidth(s: string) -> usize {
    let width: usize = 0;
    let i: usize = 0;
    const len = s.len;
    const v_lo: TwVec16 = @splat(0x20 as u8);
    const v_hi: TwVec16 = @splat(0x7E as u8);
    const v_false: TwBool16 = @splat(false);
    while (i < len) {
        if (i + 16 <= len) {
            const v: TwVec16 = s[i .. i + 16][0..16].*;
            const is_printable = @select(bool, v >= v_lo, v <= v_hi, v_false);
            if (@reduce(.And, is_printable)) {
                width += 16;
                i += 16;
                continue;
            }
        }
        const seq = ansiSeqLen(s, i);
        if (seq > 0) {
            i += seq;
            continue;
        }
        const ch = decodeUtf8(s, i);
        width += codepointWidth(ch.cp);
        i += ch.len;
    }
    return width;
}

/// Removes all ANSI escape sequences from `s`, writing plain text into `out`.
pub fn stripAnsi(s: string, out: []u8) -> string {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const next_esc = twFindByteSimd(s, 0x1B as u8, i);
        if (next_esc > i) {
            pos = twCopySlice(out, pos, s[i..next_esc]);
            i = next_esc;
        }
        if (i >= s.len) {
            break;
        }
        const seq = ansiSeqLen(s, i);
        if (seq > 0) {
            i += seq;
            continue;
        }
        pos = appendByte(out, pos, s[i]);
        i += 1;
    }
    return out[0..pos];
}

// ---------------------------------------------------------------------------
// Internal Wrapping Helpers
// ---------------------------------------------------------------------------

fn writeHardBrokenToken(
    text: string,
    tok_start: usize,
    tok_end: usize,
    width: usize,
    out: []u8,
    start_pos: usize,
    start_col: usize,
) -> WrapCursor {
    let pos = start_pos;
    let col = start_col;
    let i = tok_start;
    while (i < tok_end) {
        const seq = ansiSeqLen(text, i);
        if (seq > 0) {
            let seq_end = i + seq;
            if (seq_end > tok_end) {
                seq_end = tok_end;
            }
            pos = writeStr(text[i..seq_end], out, pos);
            i = seq_end;
            continue;
        }
        const ch = decodeUtf8(text, i);
        const cw = codepointWidth(ch.cp);
        if (col > 0 && col + cw > width) {
            pos = appendByte(out, pos, '\n');
            col = 0;
        }
        let ch_end = i + ch.len;
        if (ch_end > tok_end) {
            ch_end = tok_end;
        }
        pos = writeStr(text[i..ch_end], out, pos);
        col += cw;
        i = ch_end;
    }
    return WrapCursor{ pos: pos, col: col };
}

fn wrapSegment(
    text: string,
    seg_start: usize,
    seg_end: usize,
    opts: WrapOptions,
    out: []u8,
    start_pos: usize,
) -> usize {
    let pos = start_pos;
    let col: usize = 0;
    let wrapped_line = false;
    let has_pending_ws = false;
    let ws_start: usize = 0;
    let ws_end: usize = 0;
    let ws_width: usize = 0;

    let i = seg_start;
    while (i < seg_end) {
        const b = text[i];
        const is_ws = if (opts.preserve_newlines) isSpaceByte(b) else isSpace(b);
        if (is_ws) {
            const run_start = i;
            let run_w: usize = 0;
            while (i < seg_end) {
                const c = text[i];
                const c_ws = if (opts.preserve_newlines) isSpaceByte(c) else isSpace(c);
                if (!c_ws) {
                    break;
                }
                if (c == '\t') {
                    run_w += 1;
                } else if (c == ' ') {
                    run_w += 1;
                }
                i += 1;
            }
            if (col > 0) {
                if (!has_pending_ws) {
                    has_pending_ws = true;
                    ws_start = run_start;
                    ws_end = i;
                    ws_width = if (opts.preserve_newlines) run_w else (1 as usize);
                } else if (opts.preserve_newlines) {
                    ws_end = i;
                    ws_width += run_w;
                }
            } else if (!wrapped_line && opts.preserve_newlines) {
                // Preserve leading indentation on the original first line of a paragraph
                if (run_w <= opts.width) {
                    pos = writeStr(text[run_start..i], out, pos);
                    col += run_w;
                }
            }
            continue;
        }

        // Scan next non-whitespace token (leading ANSI + either one wide CJK char or a word)
        const tok_start = i;
        while (i < seg_end) {
            const seq = ansiSeqLen(text, i);
            if (seq > 0) {
                let next_i = i + seq;
                if (next_i > seg_end) {
                    next_i = seg_end;
                }
                i = next_i;
            } else {
                break;
            }
        }

        // Trailing ANSI sequence(s) at end of segment: emit directly without breaking
        if (i >= seg_end) {
            pos = writeStr(text[tok_start..seg_end], out, pos);
            break;
        }

        // If ANSI was immediately followed by whitespace, emit the ANSI directly
        const b_after_ansi = text[i];
        const after_is_ws = if (opts.preserve_newlines) isSpaceByte(b_after_ansi) else isSpace(b_after_ansi);
        if (after_is_ws) {
            pos = writeStr(text[tok_start..i], out, pos);
            continue;
        }

        let tok_w: usize = 0;
        const first_ch = decodeUtf8(text, i);
        const first_w = codepointWidth(first_ch.cp);
        if (first_w == 2) {
            // CJK / fullwidth character: breakable at any character boundary
            tok_w = 2;
            i += first_ch.len;
            if (i > seg_end) {
                i = seg_end;
            }
            // Attach any immediately following zero-width combining marks
            while (i < seg_end) {
                if (ansiSeqLen(text, i) > 0) {
                    break;
                }
                const comb = decodeUtf8(text, i);
                if (codepointWidth(comb.cp) == 0 && comb.cp >= 0x0300) {
                    i += comb.len;
                    if (i > seg_end) {
                        i = seg_end;
                    }
                } else {
                    break;
                }
            }
        } else {
            // Regular word: consume until whitespace or wide CJK character
            while (i < seg_end) {
                const seq = ansiSeqLen(text, i);
                if (seq > 0) {
                    let next_i = i + seq;
                    if (next_i > seg_end) {
                        next_i = seg_end;
                    }
                    i = next_i;
                    continue;
                }
                const cur_b = text[i];
                const cur_ws = if (opts.preserve_newlines) isSpaceByte(cur_b) else isSpace(cur_b);
                if (cur_ws) {
                    break;
                }
                const ch = decodeUtf8(text, i);
                const cw = codepointWidth(ch.cp);
                if (cw == 2) {
                    break;
                }
                tok_w += cw;
                i += ch.len;
                if (i > seg_end) {
                    i = seg_end;
                }
            }
        }

        const tok_end = i;
        const space_w: usize = if (has_pending_ws) ws_width else (0 as usize);

        if (col > 0) {
            if (col + space_w + tok_w <= opts.width) {
                if (has_pending_ws) {
                    if (opts.preserve_newlines) {
                        pos = writeStr(text[ws_start..ws_end], out, pos);
                    } else {
                        pos = appendByte(out, pos, ' ');
                    }
                    col += space_w;
                    has_pending_ws = false;
                }
                pos = writeStr(text[tok_start..tok_end], out, pos);
                col += tok_w;
            } else {
                // Wrap to next line, discarding pending trailing whitespace
                has_pending_ws = false;
                pos = appendByte(out, pos, '\n');
                col = 0;
                wrapped_line = true;
                if (tok_w <= opts.width || !opts.break_words) {
                    pos = writeStr(text[tok_start..tok_end], out, pos);
                    col = tok_w;
                } else {
                    const cur = writeHardBrokenToken(text, tok_start, tok_end, opts.width, out, pos, col);
                    pos = cur.pos;
                    col = cur.col;
                }
            }
        } else {
            has_pending_ws = false;
            if (tok_w <= opts.width || !opts.break_words) {
                pos = writeStr(text[tok_start..tok_end], out, pos);
                col = tok_w;
            } else {
                const cur = writeHardBrokenToken(text, tok_start, tok_end, opts.width, out, pos, col);
                pos = cur.pos;
                col = cur.col;
            }
        }
    }

    return pos;
}

// ---------------------------------------------------------------------------
// Public API: Text Wrapping
// ---------------------------------------------------------------------------

/// Wraps `text` to `opts.width` display columns according to `opts`, writing into `out`.
pub fn wrapTextWith(text: string, opts: WrapOptions, out: []u8) -> string {
    if (text.len == 0) {
        return out[0..0];
    }
    if (opts.width == 0) {
        const n = writeStr(text, out, 0 as usize);
        return out[0..n];
    }
    if (!opts.preserve_newlines) {
        const n = wrapSegment(text, 0 as usize, text.len, opts, out, 0 as usize);
        return out[0..n];
    }

    let pos: usize = 0;
    let line_start: usize = 0;
    while (true) {
        const i = twFindByteSimd(text, '\n' as u8, line_start);
        let line_end = i;
        if (line_end > line_start && text[line_end - 1] == '\r') {
            line_end -= 1;
        }
        pos = wrapSegment(text, line_start, line_end, opts, out, pos);
        if (i < text.len) {
            pos = appendByte(out, pos, '\n');
            line_start = i + 1;
        } else {
            break;
        }
    }
    return out[0..pos];
}

/// Wraps `text` to `width` display columns with default options (`break_words = true`, `preserve_newlines = true`).
pub fn wrapText(text: string, width: usize, out: []u8) -> string {
    return wrapTextWith(text, WrapOptions.withWidth(width), out);
}

// ---------------------------------------------------------------------------
// Public API: Indent & Dedent
// ---------------------------------------------------------------------------

fn lineHasContent(text: string, start: usize, end: usize) -> bool {
    let i = start;
    const v_sp: TwVec16 = @splat(' ' as u8);
    const v_tb: TwVec16 = @splat('\t' as u8);
    const v_cr: TwVec16 = @splat('\r' as u8);
    const v_true: TwBool16 = @splat(true);
    while (i + 16 <= end) {
        const v: TwVec16 = text[i .. i + 16][0..16].*;
        const is_s1 = @select(bool, v == v_sp, v_true, v == v_tb);
        const is_ws = @select(bool, is_s1, v_true, v == v_cr);
        if (!@reduce(.And, is_ws)) {
            return true;
        }
        i += 16;
    }
    while (i < end) {
        const c = text[i];
        if (c != ' ' && c != '\t' && c != '\r') {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Prepends `prefix` to every non-blank line in `text`, writing into `out`.
pub fn indent(text: string, prefix: string, out: []u8) -> string {
    if (text.len == 0) {
        return out[0..0];
    }
    let pos: usize = 0;
    let line_start: usize = 0;
    while (true) {
        const i = twFindByteSimd(text, '\n' as u8, line_start);
        if (lineHasContent(text, line_start, i)) {
            pos = twCopySlice(out, pos, prefix);
        }
        pos = twCopySlice(out, pos, text[line_start..i]);
        if (i < text.len) {
            pos = appendByte(out, pos, '\n');
            line_start = i + 1;
        } else {
            break;
        }
    }
    return out[0..pos];
}

/// Removes any common leading whitespace (spaces/tabs) from all non-blank lines in `text`.
/// Mirrors Python `textwrap.dedent` and npm `strip-indent`.
pub fn dedent(text: string, out: []u8) -> string {
    if (text.len == 0) {
        return out[0..0];
    }

    // Pass 1: compute minimum leading whitespace across all non-blank lines
    let has_content_line = false;
    let min_indent: usize = 0;
    let line_start: usize = 0;
    while (true) {
        const i = twFindByteSimd(text, '\n' as u8, line_start);
        if (lineHasContent(text, line_start, i)) {
            let ws: usize = 0;
            while (line_start + ws < i && (text[line_start + ws] == ' ' || text[line_start + ws] == '\t')) {
                ws += 1;
            }
            if (!has_content_line || ws < min_indent) {
                min_indent = ws;
                has_content_line = true;
            }
        }
        if (i < text.len) {
            line_start = i + 1;
        } else {
            break;
        }
    }

    // Pass 2: strip `min_indent` leading whitespace bytes from non-blank lines
    let pos: usize = 0;
    let line_start2: usize = 0;
    while (true) {
        const j = twFindByteSimd(text, '\n' as u8, line_start2);
        if (lineHasContent(text, line_start2, j)) {
            let skip: usize = min_indent;
            const line_len: usize = j - line_start2;
            if (skip > line_len) {
                skip = line_len;
            }
            pos = twCopySlice(out, pos, text[line_start2 + skip..j]);
        }
        if (j < text.len) {
            pos = appendByte(out, pos, '\n');
            line_start2 = j + 1;
        } else {
            break;
        }
    }
    return out[0..pos];
}

// ---------------------------------------------------------------------------
// Public API: Display-Width Truncation
// ---------------------------------------------------------------------------

/// Truncates `text` to fit within `max_width` visual columns, appending `ellipsis` if truncated.
/// Preserves ANSI escape sequences and safely resets active ANSI styling before appending `ellipsis`.
pub fn truncate(text: string, max_width: usize, ellipsis: string, out: []u8) -> string {
    if (displayWidth(text) <= max_width) {
        const n = writeStr(text, out, 0 as usize);
        return out[0..n];
    }
    if (max_width == 0) {
        return out[0..0];
    }

    const ellipsis_w = displayWidth(ellipsis);
    let pos: usize = 0;
    if (ellipsis_w >= max_width) {
        // Fit as much of `ellipsis` itself as possible within `max_width`
        let col: usize = 0;
        let i: usize = 0;
        while (i < ellipsis.len) {
            const seq = ansiSeqLen(ellipsis, i);
            if (seq > 0) {
                pos = writeStr(ellipsis[i..i + seq], out, pos);
                i += seq;
                continue;
            }
            const ch = decodeUtf8(ellipsis, i);
            const cw = codepointWidth(ch.cp);
            if (col + cw > max_width) {
                break;
            }
            pos = writeStr(ellipsis[i..i + ch.len], out, pos);
            col += cw;
            i += ch.len;
        }
        return out[0..pos];
    }

    const budget = max_width - ellipsis_w;
    let col: usize = 0;
    let active_ansi = false;
    let i: usize = 0;
    while (i < text.len) {
        const seq = ansiSeqLen(text, i);
        if (seq > 0) {
            pos = writeStr(text[i..i + seq], out, pos);
            active_ansi = !isAnsiReset(text, i, seq);
            i += seq;
            continue;
        }
        const ch = decodeUtf8(text, i);
        const cw = codepointWidth(ch.cp);
        if (col + cw > budget) {
            break;
        }
        pos = writeStr(text[i..i + ch.len], out, pos);
        col += cw;
        i += ch.len;
    }

    if (active_ansi) {
        pos = writeStr("\x1b[0m", out, pos);
    }
    pos = writeStr(ellipsis, out, pos);
    return out[0..pos];
}

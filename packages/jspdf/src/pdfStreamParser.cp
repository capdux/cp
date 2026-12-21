// Pure CP PDF Content Stream Tokenizer, Xref Table Parser, Object Extractor, and Text Extractor.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JsPdfError } from "./types.cp";
import { pdfUnescape } from "./utils.cp";

/// Token kind produced by the PDF content stream lexer.
pub enum PdfTokenKind {
    Number,
    Name,
    String,
    HexString,
    ArrayStart,
    ArrayEnd,
    DictStart,
    DictEnd,
    Operator,
}

/// Single token from a PDF content stream.
pub struct PdfToken {
    kind: PdfTokenKind,
    lexeme: []const u8,
}

/// Single entry parsed from a PDF `xref` table.
pub struct XrefEntry {
    object_number: u32,
    offset: usize,
    generation: u16,
    in_use: bool,
}

/// Tokenize a PDF content stream (e.g., `BT /F1 16 Tf 28.35 813.54 Td (Hello) Tj ET`) into `PdfToken`s.
pub fn tokenizePdfContentStream(alloc: std.mem.Allocator, stream: []const u8): ![]PdfToken {
    let tokens = std.ArrayListUnmanaged(PdfToken).empty;
    errdefer tokens.deinit(alloc);

    let i: usize = 0;
    while (i < stream.len) {
        const c = stream[i];
        // Skip whitespace
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == 0x0C or c == 0x00) {
            i += 1;
            continue;
        }
        // Skip comments
        if (c == '%') {
            while (i < stream.len and stream[i] != '\n' and stream[i] != '\r') i += 1;
            continue;
        }
        // Literal string (...)
        if (c == '(') {
            const start = i + 1;
            let depth: usize = 1;
            i += 1;
            while (i < stream.len and depth > 0) {
                if (stream[i] == '\\' and i + 1 < stream.len) {
                    i += 2;
                    continue;
                }
                if (stream[i] == '(') depth += 1;
                if (stream[i] == ')') depth -= 1;
                i += 1;
            }
            const end = if (depth == 0 and i > start) i - 1 else i;
            try tokens.append(alloc, .{ .kind = .String, .lexeme = stream[start..end] });
            continue;
        }
        // Dict << or HexString <...>
        if (c == '<') {
            if (i + 1 < stream.len and stream[i + 1] == '<') {
                try tokens.append(alloc, .{ .kind = .DictStart, .lexeme = stream[i .. i + 2] });
                i += 2;
                continue;
            }
            const start = i + 1;
            i += 1;
            while (i < stream.len and stream[i] != '>') i += 1;
            try tokens.append(alloc, .{ .kind = .HexString, .lexeme = stream[start..i] });
            if (i < stream.len) i += 1;
            continue;
        }
        if (c == '>' and i + 1 < stream.len and stream[i + 1] == '>') {
            try tokens.append(alloc, .{ .kind = .DictEnd, .lexeme = stream[i .. i + 2] });
            i += 2;
            continue;
        }
        if (c == '[') {
            try tokens.append(alloc, .{ .kind = .ArrayStart, .lexeme = stream[i .. i + 1] });
            i += 1;
            continue;
        }
        if (c == ']') {
            try tokens.append(alloc, .{ .kind = .ArrayEnd, .lexeme = stream[i .. i + 1] });
            i += 1;
            continue;
        }
        // PDF Name /Foo
        if (c == '/') {
            const start = i + 1;
            i += 1;
            while (i < stream.len and !isPdfDelimOrWs(stream[i])) i += 1;
            try tokens.append(alloc, .{ .kind = .Name, .lexeme = stream[start..i] });
            continue;
        }
        // Number or Operator
        const start = i;
        while (i < stream.len and !isPdfDelimOrWs(stream[i])) i += 1;
        const lex = stream[start..i];
        if (isPdfNumberLexeme(lex)) {
            try tokens.append(alloc, .{ .kind = .Number, .lexeme = lex });
        } else {
            try tokens.append(alloc, .{ .kind = .Operator, .lexeme = lex });
        }
    }
    return tokens.toOwnedSlice(alloc);
}

fn isPdfDelimOrWs(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == 0x0C or c == 0x00 or
        c == '(' or c == ')' or c == '<' or c == '>' or c == '[' or c == ']' or
        c == '{' or c == '}' or c == '/' or c == '%';
}

fn isPdfNumberLexeme(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[0] == '+' or s[0] == '-') i = 1;
    if (i >= s.len) return false;
    let has_digit = false;
    let has_dot = false;
    while (i < s.len) {
        const c = s[i];
        if (c >= '0' and c <= '9') {
            has_digit = true;
        } else if (c == '.' and !has_dot) {
            has_dot = true;
        } else {
            return false;
        }
        i += 1;
    }
    return has_digit;
}

/// Extract all plain text strings rendered via `Tj` / `TJ` operators in an uncompressed PDF content stream.
pub fn extractTextFromContentStream(alloc: std.mem.Allocator, stream: []const u8): ![]u8 {
    const tokens = try tokenizePdfContentStream(alloc, stream);
    defer { unsafe { alloc.free(tokens); } }

    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (tok.kind == .Operator and std.mem.eql(u8, tok.lexeme, "Tj")) {
            if (i > 0 and tokens[i - 1].kind == .String) {
                const unesc = try pdfUnescape(alloc, tokens[i - 1].lexeme);
                defer { unsafe { alloc.free(unesc); } }
                if (out.items.len > 0) try out.appendByte('\n');
                try out.appendSlice(unesc);
            }
        } else if (tok.kind == .Operator and std.mem.eql(u8, tok.lexeme, "TJ")) {
            // Walk back to matching ArrayStart
            let j = i;
            while (j > 0 and tokens[j - 1].kind != .ArrayStart) {
                j -= 1;
            }
            if (out.items.len > 0) try out.appendByte('\n');
            let k = j;
            while (k < i) {
                if (tokens[k].kind == .String) {
                    const unesc = try pdfUnescape(alloc, tokens[k].lexeme);
                    defer { unsafe { alloc.free(unesc); } }
                    try out.appendSlice(unesc);
                }
                k += 1;
            }
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Parse the `xref` table from a generated PDF binary buffer.
pub fn parseXrefTable(alloc: std.mem.Allocator, pdf_bytes: []const u8): ![]XrefEntry {
    const sx = std.mem.lastIndexOf(u8, pdf_bytes, "startxref") orelse return JsPdfError.InvalidFormat;
    const after = std.mem.trim(u8, pdf_bytes[sx + 9 ..], " \t\r\n");
    let end: usize = 0;
    while (end < after.len and after[end] >= '0' and after[end] <= '9') end += 1;
    if (end == 0) return JsPdfError.InvalidFormat;
    const xref_off = std.fmt.parseInt(usize, after[0..end], 10) catch return JsPdfError.InvalidFormat;
    if (xref_off + 4 > pdf_bytes.len or !std.mem.eql(u8, pdf_bytes[xref_off .. xref_off + 4], "xref")) {
        return JsPdfError.InvalidFormat;
    }

    let entries = std.ArrayListUnmanaged(XrefEntry).empty;
    errdefer entries.deinit(alloc);

    let line_it = std.mem.splitScalar(u8, pdf_bytes[xref_off..], '\n');
    * = line_it.next(); // skip "xref"
    const sub_hdr = std.mem.trim(u8, line_it.next() orelse return JsPdfError.InvalidFormat, " \r\t");
    let hdr_it = std.mem.tokenizeScalar(u8, sub_hdr, ' ');
    const start_obj = std.fmt.parseInt(u32, hdr_it.next() orelse return JsPdfError.InvalidFormat, 10) catch return JsPdfError.InvalidFormat;
    const count = std.fmt.parseInt(u32, hdr_it.next() orelse return JsPdfError.InvalidFormat, 10) catch return JsPdfError.InvalidFormat;

    let idx: u32 = 0;
    while (idx < count) {
        const raw_line = line_it.next() orelse break;
        const line = std.mem.trim(u8, raw_line, " \r\t");
        if (line.len < 18) break;
        let parts = std.mem.tokenizeScalar(u8, line, ' ');
        const off_str = parts.next() orelse break;
        const gen_str = parts.next() orelse break;
        const flag_str = parts.next() orelse break;
        const off_val = std.fmt.parseInt(usize, off_str, 10) catch 0;
        const gen_val = std.fmt.parseInt(u16, gen_str, 10) catch 0;
        const in_use = flag_str.len > 0 and flag_str[0] == 'n';
        try entries.append(alloc, .{
            .object_number = start_obj + idx,
            .offset = off_val,
            .generation = gen_val,
            .in_use = in_use,
        });
        idx += 1;
    }
    return entries.toOwnedSlice(alloc);
}

/// Extract the body slice of an indirect object (`N 0 obj ... endobj`) at `offset` in `pdf_bytes`.
pub fn extractIndirectObjectAt(pdf_bytes: []const u8, offset: usize): ([]const u8)? {
    if (offset >= pdf_bytes.len) return null;
    const obj_marker = std.mem.indexOfPos(u8, pdf_bytes, offset, " obj") orelse return null;
    const body_start = obj_marker + 4;
    const end_marker = std.mem.indexOfPos(u8, pdf_bytes, body_start, "endobj") orelse return null;
    return std.mem.trim(u8, pdf_bytes[body_start..end_marker], " \r\n");
}

// packages/chumsky/src/grammar_formats.cp — Real-world format parsers built on chumsky
// Provides S-Expression, RFC 4180 CSV, INI/Config, and SemVer combinator parsers.

const std = @import("std");
import { isSpace, isDigit, isAlnum } from "cap:ascii";
import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import { RepeatBounds, ContainerKind } from "./container.cp";
import { ParserEngine, Parser, ParseResult } from "./parser_core.cp";
import { just, justByte, oneOf, noneOf, choice } from "./primitive.cp";
import { mapParseI64 } from "./combinator_map.cp";
import { Recursive } from "./recursive.cp";
import { whitespace, inlineWhitespace, newline, ident, int, quotedString } from "./text.cp";
import { signedInt } from "./number.cp";

// ============================================================================
// 1. S-Expression Parser (built with chumsky Recursive + choice + delimitedBy)
// ============================================================================

/// Build an S-Expression parser supporting symbols, signed integers, quoted strings, and nested `(...)` lists.
pub fn buildSExprParser(engine: *ParserEngine): Parser! {
    let expr_rec = try Recursive.declare(engine, "sexpr");
    const expr_ref = expr_rec.asParser();

    const ws = try whitespace(engine);
    const num = try signedInt(engine);
    const str_lit = try quotedString(engine);
    const sym_char = try noneOf(engine, " \t\n\r()\"");
    const sym_rep = try sym_char.repeated(RepeatBounds.oneOrMore(), .Discard);
    const sym = try sym_rep.slice();

    const raw_lp = try justByte(engine, '(');
    const lp = try raw_lp.paddedBy(ws);
    const raw_rp = try justByte(engine, ')');
    const rp = try raw_rp.paddedBy(ws);
    const items = try expr_ref.repeated(RepeatBounds.zeroOrMore(), .List);
    const list_p = try items.delimitedBy(lp, rp);

    const branches: [4]Parser = [list_p, str_lit, num, sym];
    const body_choice = try choice(engine, branches[0..4]);
    const body = try body_choice.paddedBy(ws);
    expr_rec.define(body);
    return expr_rec.asParser().labelled("s-expression");
}

// ============================================================================
// 2. RFC 4180 CSV Parser
// ============================================================================

/// Single CSV record (row of field strings).
pub struct CsvRow {
    fields: std.ArrayListUnmanaged([]u8) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.items.len) : (i += 1) {
            alloc.free(_.fields.items[i]);
        }
        _.fields.deinit(alloc);
    }

    fn len(): usize {
        return _.fields.items.len;
    }

    fn get(idx: usize): string? {
        if (idx >= _.fields.items.len) return null;
        return _.fields.items[idx];
    }
}

/// Parsed CSV document consisting of rows.
pub struct CsvTable {
    rows: std.ArrayListUnmanaged(CsvRow) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rows.items.len) : (i += 1) {
            _.rows.items[i].deinit(alloc);
        }
        _.rows.deinit(alloc);
    }

    fn rowCount(): usize {
        return _.rows.items.len;
    }

    fn cell(row: usize, col: usize): string? {
        if (row >= _.rows.items.len) return null;
        return _.rows.items[row].get(col);
    }
}

/// Parse RFC 4180 CSV text with configurable delimiter (default `,`), quoted fields, and `""` escapes.
pub fn parseCsv(alloc: std.mem.Allocator, source: string, delim: u8): CsvTable! {
    let table = CsvTable{};
    errdefer table.deinit(alloc);
    if (source.len == 0) return table;

    let pos: usize = 0;
    while (pos < source.len) {
        let row = CsvRow{};
        errdefer row.deinit(alloc);

        while (true) {
            let field: std.ArrayListUnmanaged(u8) = .empty;
            errdefer field.deinit(alloc);

            if (pos < source.len && source[pos] == '"') {
                pos += 1;
                while (pos < source.len) {
                    if (source[pos] == '"') {
                        if (pos + 1 < source.len && source[pos + 1] == '"') {
                            try field.append(alloc, '"');
                            pos += 2;
                            continue;
                        }
                        pos += 1;
                        break;
                    }
                    try field.append(alloc, source[pos]);
                    pos += 1;
                }
            } else {
                while (pos < source.len && source[pos] != delim && source[pos] != '\n' && source[pos] != '\r') {
                    try field.append(alloc, source[pos]);
                    pos += 1;
                }
            }

            try row.fields.append(alloc, try field.toOwnedSlice(alloc));

            if (pos < source.len && source[pos] == delim) {
                pos += 1;
                continue;
            }
            if (pos < source.len && source[pos] == '\r') pos += 1;
            if (pos < source.len && source[pos] == '\n') pos += 1;
            break;
        }
        try table.rows.append(alloc, row);
    }
    return table;
}

// ============================================================================
// 3. INI Configuration Parser
// ============================================================================

/// Key-value entry inside an INI section.
pub struct IniEntry {
    section: string,
    key: string,
    value: string,
    span: SimpleSpan,
}

/// Parsed INI document.
pub struct IniDoc {
    entries: std.ArrayListUnmanaged(IniEntry) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn get(section: string, key: string): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (std.mem.eql(u8, e.section, section) && std.mem.eql(u8, e.key, key)) {
                return e.value;
            }
        }
        return null;
    }
}

/// Parse an INI configuration string supporting `[section]` headers, `key = value` pairs, and `;`/`#` comments.
pub fn parseIni(alloc: std.mem.Allocator, source: string): IniDoc! {
    let doc = IniDoc{};
    errdefer doc.deinit(alloc);

    let current_section: string = "";
    let pos: usize = 0;
    while (pos < source.len) {
        const line_start = pos;
        while (pos < source.len && source[pos] != '\n') : (pos += 1) {}
        let line_end = pos;
        if (pos < source.len && source[pos] == '\n') pos += 1;
        if (line_end > line_start && source[line_end - 1] == '\r') line_end -= 1;

        const trimmed = trimAscii(source[line_start..line_end]);
        if (trimmed.len == 0 || trimmed[0] == '#' || trimmed[0] == ';') continue;

        if (trimmed[0] == '[' && trimmed[trimmed.len - 1] == ']') {
            current_section = trimAscii(trimmed[1 .. trimmed.len - 1]);
            continue;
        }

        if (eq_idx := std.mem.indexOfScalar(u8, trimmed, '=')) {
            const k = trimAscii(trimmed[0..eq_idx]);
            const v = trimAscii(trimmed[eq_idx + 1 ..]);
            try doc.entries.append(alloc, IniEntry{
                section: current_section,
                key: k,
                value: v,
                span: SimpleSpan.new(line_start, line_end),
            });
        }
    }
    return doc;
}

fn trimAscii(s: string): string {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi && isSpace(s[lo])) : (lo += 1) {}
    while (hi > lo && isSpace(s[hi - 1])) : (hi -= 1) {}
    return s[lo..hi];
}

// ============================================================================
// 4. SemVer 2.0.0 Parser
// ============================================================================

/// Parsed Semantic Version (`major.minor.patch[-pre][+build]`).
pub struct SemVer {
    major: u64 = 0,
    minor: u64 = 0,
    patch: u64 = 0,
    pre: string = "",
    build: string = "",

    fn eq(other: SemVer): bool {
        return _.major == other.major &&
            _.minor == other.minor &&
            _.patch == other.patch &&
            std.mem.eql(u8, _.pre, other.pre) &&
            std.mem.eql(u8, _.build, other.build);
    }
}

/// Parse a SemVer 2.0.0 string (`major.minor.patch[-pre][+build]`), returning `null` if invalid.
pub fn parseSemVer(source: string): SemVer? {
    let pos: usize = 0;
    const major = parseU64Digits(source, *pos) ?? return null;
    if (pos >= source.len || source[pos] != '.') return null;
    pos += 1;
    const minor = parseU64Digits(source, *pos) ?? return null;
    if (pos >= source.len || source[pos] != '.') return null;
    pos += 1;
    const patch = parseU64Digits(source, *pos) ?? return null;

    let pre: string = "";
    let build: string = "";
    if (pos < source.len && source[pos] == '-') {
        pos += 1;
        const pre_start = pos;
        while (pos < source.len && source[pos] != '+') : (pos += 1) {}
        if (pos == pre_start) return null;
        pre = source[pre_start..pos];
    }
    if (pos < source.len && source[pos] == '+') {
        pos += 1;
        const b_start = pos;
        pos = source.len;
        if (pos == b_start) return null;
        build = source[b_start..pos];
    }
    if (pos != source.len) return null;
    return SemVer{
        major: major,
        minor: minor,
        patch: patch,
        pre: pre,
        build: build,
    };
}

fn parseU64Digits(s: string, pos: *usize): u64? {
    const start = pos.*;
    let val: u64 = 0;
    while (pos.* < s.len && isDigit(s[pos.*])) {
        val = val * 10 + u64(s[pos.*] - '0');
        pos.* += 1;
    }
    if (pos.* == start) return null;
    return val;
}

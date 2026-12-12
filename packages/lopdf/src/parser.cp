// Full PDF Lexer & Parser: objects, strings (literal/hex/octal), names (#XX), arrays, dicts, streams,
// indirect objects, content stream operations, and xref tables
// Ported from crates.io/lopdf@0.48.0 src/parser/mod.rs & src/reader.rs
const std = @import("std");
import { PdfErr, ObjectId, Object, Dictionary, Stream, StringFormat } from "./object.cp";
import { Operation, Content } from "./content.cp";
import { Xref, XrefEntry, XrefType } from "./xref.cp";

pub fn isPdfWhitespace(c: u8): bool {
    return c == 0x00 || c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20;
}

pub fn isPdfDelimiter(c: u8): bool {
    return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' ||
           c == '{' || c == '}' || c == '/' || c == '%';
}

pub struct PdfParser {
    pub alloc: std.mem.Allocator;
    pub data: []const u8;
    pub pos: usize = 0;

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): PdfParser {
        return PdfParser{ alloc: alloc, data: data, pos: 0 };
    }

    pub fn eof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn skipWhitespaceAndComments(*_) {
        while (_.pos < _.data.len) {
            const c = _.data[_.pos];
            if (isPdfWhitespace(c)) {
                _.pos += 1;
            } else if (c == '%') {
                while (_.pos < _.data.len && _.data[_.pos] != '\n' && _.data[_.pos] != '\r') {
                    _.pos += 1;
                }
            } else {
                break;
            }
        }
    }

    pub fn parseHeader(*_): ![]u8 {
        if (_.data.len < 8 || !std.mem.startsWith(u8, _.data, "%PDF-")) {
            return PdfErr.InvalidHeader;
        }
        let end: usize = 5;
        while (end < _.data.len && _.data[end] != '\r' && _.data[end] != '\n') {
            end += 1;
        }
        return _.alloc.dupe(u8, _.data[5..end]);
    }

    pub fn readToken(*_): []const u8 {
        _.skipWhitespaceAndComments();
        const start = _.pos;
        while (_.pos < _.data.len && !isPdfWhitespace(_.data[_.pos]) && !isPdfDelimiter(_.data[_.pos])) {
            _.pos += 1;
        }
        return _.data[start.._.pos];
    }

    pub fn parseName(*_): !Object {
        if (_.pos >= _.data.len || _.data[_.pos] != '/') {
            return PdfErr.SyntaxError;
        }
        _.pos += 1;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(_.alloc);
        while (_.pos < _.data.len && !isPdfWhitespace(_.data[_.pos]) && !isPdfDelimiter(_.data[_.pos])) {
            const c = _.data[_.pos];
            if (c == '#' && _.pos + 2 < _.data.len) {
                if (hi := hexNib(_.data[_.pos + 1])) {
                    if (lo := hexNib(_.data[_.pos + 2])) {
                        buf.append(_.alloc, (hi << 4) | lo)?;
                        _.pos += 3;
                        continue;
                    }
                }
            }
            buf.append(_.alloc, c)?;
            _.pos += 1;
        }
        return Object{ kind: .Name, bytes_val: buf.toOwnedSlice(_.alloc)? };
    }

    pub fn parseLiteralString(*_): !Object {
        if (_.pos >= _.data.len || _.data[_.pos] != '(') {
            return PdfErr.SyntaxError;
        }
        _.pos += 1;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(_.alloc);
        let depth: usize = 1;
        while (_.pos < _.data.len && depth > 0) {
            const c = _.data[_.pos];
            _.pos += 1;
            if (c == '\\' && _.pos < _.data.len) {
                const esc = _.data[_.pos];
                _.pos += 1;
                switch (esc) {
                    'n' => buf.append(_.alloc, '\n')?,
                    'r' => buf.append(_.alloc, '\r')?,
                    't' => buf.append(_.alloc, '\t')?,
                    'b' => buf.append(_.alloc, 0x08)?,
                    'f' => buf.append(_.alloc, 0x0c)?,
                    '(', ')', '\\' => buf.append(_.alloc, esc)?,
                    '\n' => {},
                    '\r' => {
                        if (_.pos < _.data.len && _.data[_.pos] == '\n') { _.pos += 1; }
                    },
                    else => {
                        if (esc >= '0' && esc <= '7') {
                            let oct: u32 = (esc - '0') as u32;
                            let k: usize = 0;
                            while (k < 2 && _.pos < _.data.len && _.data[_.pos] >= '0' && _.data[_.pos] <= '7') {
                                oct = (oct << 3) | ((_.data[_.pos] - '0') as u32);
                                _.pos += 1;
                                k += 1;
                            }
                            buf.append(_.alloc, (oct & 0xff) as u8)?;
                        } else {
                            buf.append(_.alloc, esc)?;
                        }
                    },
                }
            } else if (c == '(') {
                depth += 1;
                buf.append(_.alloc, '(')?;
            } else if (c == ')') {
                depth -= 1;
                if (depth > 0) {
                    buf.append(_.alloc, ')')?;
                }
            } else {
                buf.append(_.alloc, c)?;
            }
        }
        return Object{ kind: .String, bytes_val: buf.toOwnedSlice(_.alloc)?, str_format: .Literal };
    }

    pub fn parseHexString(*_): !Object {
        if (_.pos >= _.data.len || _.data[_.pos] != '<') {
            return PdfErr.SyntaxError;
        }
        _.pos += 1;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(_.alloc);
        let hi: u8? = null;
        while (_.pos < _.data.len) {
            const c = _.data[_.pos];
            _.pos += 1;
            if (c == '>') { break; }
            if (isPdfWhitespace(c)) { continue; }
            const nib = hexNib(c) orelse return PdfErr.SyntaxError;
            if (h := hi) {
                buf.append(_.alloc, (h << 4) | nib)?;
                hi = null;
            } else {
                hi = nib;
            }
        }
        if (h := hi) {
            buf.append(_.alloc, h << 4)?;
        }
        return Object{ kind: .String, bytes_val: buf.toOwnedSlice(_.alloc)?, str_format: .Hexadecimal };
    }

    pub fn parseArray(*_): !Object {
        if (_.pos >= _.data.len || _.data[_.pos] != '[') {
            return PdfErr.SyntaxError;
        }
        _.pos += 1;
        let arr = Object.array();
        errdefer arr.deinit(_.alloc);
        while (true) {
            _.skipWhitespaceAndComments();
            if (_.pos >= _.data.len) { return PdfErr.UnexpectedEof; }
            if (_.data[_.pos] == ']') {
                _.pos += 1;
                break;
            }
            const item = _.parseObject()?;
            arr.arrayPush(_.alloc, item)?;
        }
        return arr;
    }

    pub fn parseDictionary(*_): !Dictionary {
        if (_.pos + 1 >= _.data.len || _.data[_.pos] != '<' || _.data[_.pos + 1] != '<') {
            return PdfErr.SyntaxError;
        }
        _.pos += 2;
        let dict = Dictionary.init(_.alloc);
        errdefer dict.deinit();
        while (true) {
            _.skipWhitespaceAndComments();
            if (_.pos + 1 < _.data.len && _.data[_.pos] == '>' && _.data[_.pos + 1] == '>') {
                _.pos += 2;
                break;
            }
            if (_.pos >= _.data.len) { return PdfErr.UnexpectedEof; }
            let key_obj = _.parseName()?;
            defer key_obj.deinit(_.alloc);
            const val_obj = _.parseObject()?;
            dict.set(key_obj.bytes_val, val_obj)?;
        }
        return dict;
    }

    pub fn parseObject(*_): !Object {
        _.skipWhitespaceAndComments();
        if (_.pos >= _.data.len) {
            return PdfErr.UnexpectedEof;
        }
        const c = _.data[_.pos];
        if (c == '/') { return _.parseName(); }
        if (c == '(') { return _.parseLiteralString(); }
        if (c == '[') { return _.parseArray(); }
        if (c == '<') {
            if (_.pos + 1 < _.data.len && _.data[_.pos + 1] == '<') {
                let dict = _.parseDictionary()?;
                // Check if followed by "stream" keyword
                const save_pos = _.pos;
                _.skipWhitespaceAndComments();
                if (_.pos + 6 <= _.data.len && std.mem.eql(u8, _.data[_.pos..(_.pos + 6)], "stream")) {
                    _.pos += 6;
                    if (_.pos < _.data.len && _.data[_.pos] == '\r') { _.pos += 1; }
                    if (_.pos < _.data.len && _.data[_.pos] == '\n') { _.pos += 1; }
                    const stream_start = _.pos;
                    let stream_end = stream_start;
                    if (len_v := dict.getInteger("Length") catch null) {
                        if (len_v >= 0 && stream_start + (len_v as usize) <= _.data.len) {
                            stream_end = stream_start + (len_v as usize);
                            _.pos = stream_end;
                        }
                    }
                    if (stream_end == stream_start) {
                        if (found := std.mem.indexOf(u8, _.data[stream_start..], "endstream")) {
                            stream_end = stream_start + found;
                            while (stream_end > stream_start && (_.data[stream_end - 1] == '\n' || _.data[stream_end - 1] == '\r')) {
                                stream_end -= 1;
                            }
                            _.pos = stream_start + found;
                        }
                    }
                    _.skipWhitespaceAndComments();
                    if (_.pos + 9 <= _.data.len && std.mem.eql(u8, _.data[_.pos..(_.pos + 9)], "endstream")) {
                        _.pos += 9;
                    }
                    const st = Stream.init(_.alloc, dict, _.data[stream_start..stream_end])?;
                    return Object.stream(st);
                } else {
                    _.pos = save_pos;
                    return Object.dictionary(dict);
                }
            }
            return _.parseHexString();
        }

        const tok = _.readToken();
        if (tok.len == 0) { return PdfErr.SyntaxError; }
        if (std.mem.eql(u8, tok, "null")) { return Object.nullObj(); }
        if (std.mem.eql(u8, tok, "true")) { return Object.boolean(true); }
        if (std.mem.eql(u8, tok, "false")) { return Object.boolean(false); }

        // Check integer (and lookahead for indirect reference "N G R")
        if (int_v := std.fmt.parseInt(i64, tok, 10) catch null) {
            if (int_v >= 0) {
                const saved = _.pos;
                const tok2 = _.readToken();
                if (gen_v := std.fmt.parseInt(u16, tok2, 10) catch null) {
                    const tok3 = _.readToken();
                    if (std.mem.eql(u8, tok3, "R")) {
                        return Object.reference(ObjectId.init(int_v as u32, gen_v));
                    }
                }
                _.pos = saved;
            }
            return Object.integer(int_v);
        }

        // Check real number
        if (real_v := std.fmt.parseFloat(f64, tok) catch null) {
            return Object.real(real_v);
        }

        return PdfErr.SyntaxError;
    }

    // Decode a PDF content stream byte buffer into structured `Content` operations
    pub static fn parseContentStream(alloc: std.mem.Allocator, raw: []const u8): !Content {
        let content = Content.init(alloc);
        errdefer content.deinit();
        let parser = PdfParser.init(alloc, raw);
        let operands = std.ArrayListUnmanaged(Object).empty;
        defer {
            let k: usize = 0;
            while (k < operands.items.len) {
                operands.items[k].deinit(alloc);
                k += 1;
            }
            operands.deinit(alloc);
        }
        while (true) {
            parser.skipWhitespaceAndComments();
            if (parser.eof()) { break; }
            const save = parser.pos;
            const c = parser.data[parser.pos];
            if (c == '/' || c == '(' || c == '[' || c == '<') {
                const obj = parser.parseObject()?;
                operands.append(alloc, obj)?;
                continue;
            }
            const tok = parser.readToken();
            if (tok.len == 0) { break; }
            if (std.mem.eql(u8, tok, "true")) {
                operands.append(alloc, Object.boolean(true))?;
            } else if (std.mem.eql(u8, tok, "false")) {
                operands.append(alloc, Object.boolean(false))?;
            } else if (std.mem.eql(u8, tok, "null")) {
                operands.append(alloc, Object.nullObj())?;
            } else if (iv := std.fmt.parseInt(i64, tok, 10) catch null) {
                operands.append(alloc, Object.integer(iv))?;
            } else if (rv := std.fmt.parseFloat(f64, tok) catch null) {
                operands.append(alloc, Object.real(rv))?;
            } else {
                // Operator keyword
                * = save;
                let op = Operation.init(alloc, tok)?;
                op.operands = operands;
                operands = std.ArrayListUnmanaged(Object).empty;
                content.addOperation(op)?;
            }
        }
        return content;
    }
}

fn hexNib(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

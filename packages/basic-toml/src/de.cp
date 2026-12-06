// Pure-CP TOML v0.5.0 parser & deserializer, ported 1:1 from `basic-toml/src/de.rs`.
// Parses tables, arrays of tables, dotted keys, inline tables, arrays, strings,
// integers (dec/hex/oct/bin), floats (frac/exp/inf/nan), booleans, and comments.

import {
    Span,
    LineCol,
    DeErrorKind,
    TomlError,
    computeLineCol,
} from "./error.cp";
import {
    TokenKind,
    Token,
    Tokenizer,
    isKeylikeByte,
} from "./tokens.cp";
import {
    TomlValueKind,
    TomlDoc,
    INVALID_NODE,
    bytesEqual,
} from "./value.cp";

/// Result of parsing a TOML document via `fromStr` or `fromSlice`.
pub struct ParseResult {
    pub doc: TomlDoc;
    pub err: TomlError;

    pub static fn ok(doc: TomlDoc): ParseResult {
        return ParseResult { doc: doc, err: TomlError.none() };
    }

    pub static fn fail(err: TomlError): ParseResult {
        return ParseResult { doc: TomlDoc.init(), err: err };
    }

    pub fn isOk(): bool {
        return !_.err.isErr();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// Internal key segment storage for dotted keys and table headers.
struct KeyPath {
    buf: [512]u8;
    seg_off: [16]usize;
    seg_len: [16]usize;
    count: usize;
    used: usize;

    static fn init(): KeyPath {
        return KeyPath {
            buf: [0; 512],
            seg_off: [0; 16],
            seg_len: [0; 16],
            count: 0,
            used: 0,
        };
    }

    fn push(*_, s: []const u8): bool {
        if (_.count >= 16 || _.used + s.len > 512) {
            return false;
        }
        let off = _.used;
        let i: usize = 0;
        while (i < s.len) {
            _.buf[off + i] = s[i];
            i += 1;
        }
        _.seg_off[_.count] = off;
        _.seg_len[_.count] = s.len;
        _.count += 1;
        _.used = off + s.len;
        return true;
    }

    fn seg(idx: usize): []const u8 {
        let off = _.seg_off[idx];
        let len = _.seg_len[idx];
        return _.buf[off..(off + len)];
    }
}

struct ParsedNum {
    ok: bool;
    is_float: bool;
    int_val: i64;
    float_val: f64;

    static fn invalid(): ParsedNum {
        return ParsedNum { ok: false, is_float: false, int_val: 0, float_val: 0.0 };
    }

    static fn fromInt(v: i64): ParsedNum {
        return ParsedNum { ok: true, is_float: false, int_val: v, float_val: 0.0 };
    }

    static fn fromFloat(v: f64): ParsedNum {
        return ParsedNum { ok: true, is_float: true, int_val: 0, float_val: v };
    }
}

fn tomlNan(): f64 {
    let z: f64 = 0.0;
    return z / z;
}

fn tomlInf(): f64 {
    let z: f64 = 0.0;
    return 1.0 / z;
}

fn isDigitByte(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn digitValBase(b: u8, base: u32): i32 {
    if (b >= '0' && b <= '9') {
        let v = (b - '0') as u32;
        if (v < base) { return v as i32; }
        return -1;
    }
    if (base == 16) {
        if (b >= 'a' && b <= 'f') { return (b - 'a' + 10) as i32; }
        if (b >= 'A' && b <= 'F') { return (b - 'A' + 10) as i32; }
    }
    return -1;
}

/// Parses an integer with explicit radix (`0x`, `0o`, `0b`) without sign.
fn parseRadixInt(digits: []const u8, base: u32): ParsedNum {
    if (digits.len == 0) {
        return ParsedNum.invalid();
    }
    let acc: u64 = 0;
    let prev_underscore = false;
    let saw_digit = false;
    let i: usize = 0;
    while (i < digits.len) {
        let b = digits[i];
        if (b == '_') {
            if (!saw_digit || prev_underscore || i + 1 == digits.len) {
                return ParsedNum.invalid();
            }
            prev_underscore = true;
        } else {
            let dv = digitValBase(b, base);
            if (dv < 0) {
                return ParsedNum.invalid();
            }
            acc = acc * (base as u64) + (dv as u64);
            saw_digit = true;
            prev_underscore = false;
        }
        i += 1;
    }
    if (!saw_digit) {
        return ParsedNum.invalid();
    }
    return ParsedNum.fromInt(acc as i64);
}

fn pow10(exp_in: i32): f64 {
    let res: f64 = 1.0;
    let k = exp_in;
    if (k > 0) {
        let base: f64 = 10.0;
        while (k > 0) {
            if ((k & 1) != 0) {
                res = res * base;
            }
            k = k >> 1;
            if (k > 0) {
                base = base * base;
            }
        }
    } else if (k < 0) {
        let neg_k = -k;
        let base: f64 = 10.0;
        let denom: f64 = 1.0;
        while (neg_k > 0) {
            if ((neg_k & 1) != 0) {
                denom = denom * base;
            }
            neg_k = neg_k >> 1;
            if (neg_k > 0) {
                base = base * base;
            }
        }
        res = 1.0 / denom;
    }
    return res;
}

/// Parses a TOML integer or float literal (including `_` separators, radices, `inf`, `nan`).
pub fn parseTomlNumber(raw: []const u8): ParsedNum {
    if (raw.len == 0) {
        return ParsedNum.invalid();
    }
    let idx: usize = 0;
    let neg = false;
    let has_sign = false;
    if (raw[idx] == '+') {
        has_sign = true;
        idx += 1;
    } else if (raw[idx] == '-') {
        has_sign = true;
        neg = true;
        idx += 1;
    }
    if (idx >= raw.len) {
        return ParsedNum.invalid();
    }
    let rest = raw[idx..raw.len];

    // Special float values: inf, nan
    if (bytesEqual(rest, "inf")) {
        if (neg) { return ParsedNum.fromFloat(-tomlInf()); }
        return ParsedNum.fromFloat(tomlInf());
    }
    if (bytesEqual(rest, "nan")) {
        return ParsedNum.fromFloat(tomlNan());
    }

    // Prefixed radix integers (0x, 0o, 0b) — signs are disallowed per TOML spec
    if (rest.len >= 2 && rest[0] == '0') {
        if (rest[1] == 'x') {
            if (has_sign) { return ParsedNum.invalid(); }
            return parseRadixInt(rest[2..rest.len], 16);
        }
        if (rest[1] == 'o') {
            if (has_sign) { return ParsedNum.invalid(); }
            return parseRadixInt(rest[2..rest.len], 8);
        }
        if (rest[1] == 'b') {
            if (has_sign) { return ParsedNum.invalid(); }
            return parseRadixInt(rest[2..rest.len], 2);
        }
    }

    // Scan integer part
    let is_float = false;
    let int_acc: i64 = 0;
    let float_acc: f64 = 0.0;
    let int_digits: usize = 0;
    let prev_underscore = false;
    let first_zero = rest[0] == '0';
    let pos: usize = 0;

    while (pos < rest.len) {
        let b = rest[pos];
        if (b == '_') {
            if (int_digits == 0 || prev_underscore || pos + 1 >= rest.len || !isDigitByte(rest[pos + 1])) {
                return ParsedNum.invalid();
            }
            prev_underscore = true;
        } else if (isDigitByte(b)) {
            let d = (b - '0') as i64;
            int_acc = int_acc * 10 + d;
            float_acc = float_acc * 10.0 + (d as f64);
            int_digits += 1;
            prev_underscore = false;
        } else {
            break;
        }
        pos += 1;
    }

    if (int_digits == 0) {
        return ParsedNum.invalid();
    }
    // Leading zeros disallowed (e.g. `01`, `00`)
    if (first_zero && int_digits > 1) {
        return ParsedNum.invalid();
    }

    // Fractional part
    if (pos < rest.len && rest[pos] == '.') {
        is_float = true;
        pos += 1;
        let frac_digits: usize = 0;
        let frac_scale: f64 = 0.1;
        prev_underscore = false;
        while (pos < rest.len) {
            let b = rest[pos];
            if (b == '_') {
                if (frac_digits == 0 || prev_underscore || pos + 1 >= rest.len || !isDigitByte(rest[pos + 1])) {
                    return ParsedNum.invalid();
                }
                prev_underscore = true;
            } else if (isDigitByte(b)) {
                let d = (b - '0') as f64;
                float_acc = float_acc + d * frac_scale;
                frac_scale = frac_scale * 0.1;
                frac_digits += 1;
                prev_underscore = false;
            } else {
                break;
            }
            pos += 1;
        }
        if (frac_digits == 0) {
            return ParsedNum.invalid();
        }
    }

    // Exponent part
    if (pos < rest.len && (rest[pos] == 'e' || rest[pos] == 'E')) {
        is_float = true;
        pos += 1;
        let exp_neg = false;
        if (pos < rest.len && rest[pos] == '+') {
            pos += 1;
        } else if (pos < rest.len && rest[pos] == '-') {
            exp_neg = true;
            pos += 1;
        }
        let exp_digits: usize = 0;
        let exp_val: i32 = 0;
        prev_underscore = false;
        while (pos < rest.len) {
            let b = rest[pos];
            if (b == '_') {
                if (exp_digits == 0 || prev_underscore || pos + 1 >= rest.len || !isDigitByte(rest[pos + 1])) {
                    return ParsedNum.invalid();
                }
                prev_underscore = true;
            } else if (isDigitByte(b)) {
                exp_val = exp_val * 10 + ((b - '0') as i32);
                exp_digits += 1;
                prev_underscore = false;
            } else {
                break;
            }
            pos += 1;
        }
        if (exp_digits == 0) {
            return ParsedNum.invalid();
        }
        if (exp_neg) {
            exp_val = -exp_val;
        }
        float_acc = float_acc * pow10(exp_val);
    }

    if (pos != rest.len) {
        return ParsedNum.invalid();
    }

    if (is_float) {
        if (neg) { return ParsedNum.fromFloat(-float_acc); }
        return ParsedNum.fromFloat(float_acc);
    }
    if (neg) { return ParsedNum.fromInt(-int_acc); }
    return ParsedNum.fromInt(int_acc);
}

/// Recursive-descent TOML v0.5.0 deserializer (mirrors `basic_toml::de::Deserializer`).
pub struct Deserializer {
    pub input: []const u8;
    pub tokens: Tokenizer;
    pub doc: TomlDoc;
    pub err: TomlError;
    pub current_table: i32;

    pub static fn init(input: []const u8): Deserializer {
        return Deserializer {
            input: input,
            tokens: Tokenizer.init(input),
            doc: TomlDoc.init(),
            err: TomlError.none(),
            current_table: 0,
        };
    }

    fn setDeErr(*_, kind: DeErrorKind, at: usize, detail: []const u8) {
        if (!_.err.isErr()) {
            let lc = computeLineCol(_.input, at);
            _.err = TomlError.fromDe(kind, lc, detail);
        }
    }

    /// Parses the entire TOML document into `_.doc`.
    pub fn parse(*_): bool {
        while (!_.err.isErr()) {
            _.tokens.skipTrivia();
            if (_.tokens.isEof()) {
                break;
            }
            let start_pos = _.tokens.current();
            let peek = _.tokens.peek();
            if (!peek.isOk()) {
                _.err = TomlError.fromTokenError(_.input, peek.err);
                return false;
            }
            if (peek.token.kind == TokenKind.Eof) {
                break;
            }
            if (peek.token.kind == TokenKind.LeftBracket) {
                if (!_.parseTableHeader()) {
                    return false;
                }
            } else {
                if (!_.parseKeyVal(_.current_table)) {
                    return false;
                }
            }
            // Expect optional whitespace, optional comment, then newline or EOF
            _.tokens.eatWhitespace();
            * = _.tokens.eatComment();
            if (!_.tokens.isEof() && !_.tokens.eatNewline()) {
                _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected newline or eof after statement");
                return false;
            }
            * = start_pos;
        }
        return !_.err.isErr();
    }

    /// Parses a dotted key path (`a.b."c"`), stopping before `=`, `]`, etc.
    fn parseDottedKey(*_, path: *KeyPath): bool {
        let first = true;
        while (true) {
            _.tokens.eatWhitespace();
            if (!first) {
                if (!_.tokens.eat(TokenKind.Period)) {
                    break;
                }
                _.tokens.eatWhitespace();
            }
            let at = _.tokens.current();
            let res = _.tokens.next();
            if (!res.isOk()) {
                _.err = TomlError.fromTokenError(_.input, res.err);
                return false;
            }
            let tok = res.token;
            if (tok.kind == TokenKind.Keylike) {
                let s = tok.rawSlice(_.input);
                if (!path.push(s)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, at, "key path too deep or long");
                    return false;
                }
            } else if (tok.kind == TokenKind.String) {
                if (tok.multiline) {
                    _.setDeErr(DeErrorKind.MultilineStringKey, at, "multiline strings are not allowed for key");
                    return false;
                }
                let s = tok.decodedSlice(_.input);
                if (!path.push(s)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, at, "key path too deep or long");
                    return false;
                }
            } else {
                if (first) {
                    _.setDeErr(DeErrorKind.Wanted, at, "expected a table key");
                    return false;
                }
                _.setDeErr(DeErrorKind.Wanted, at, "expected a key segment after '.'");
                return false;
            }
            first = false;
            _.tokens.eatWhitespace();
            let p2 = _.tokens.peek();
            if (!p2.isOk() || p2.token.kind != TokenKind.Period) {
                break;
            }
        }
        return path.count > 0;
    }

    /// Parses `[table.path]` or `[[array.of.tables]]`.
    fn parseTableHeader(*_): bool {
        let start = _.tokens.current();
        if (!_.tokens.eat(TokenKind.LeftBracket)) {
            _.setDeErr(DeErrorKind.Wanted, start, "expected '['");
            return false;
        }
        let is_array = _.tokens.eat(TokenKind.LeftBracket);
        let path = KeyPath.init();
        if (!_.parseDottedKey(*path)) {
            return false;
        }
        _.tokens.eatWhitespace();
        if (!_.tokens.eat(TokenKind.RightBracket)) {
            _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected ']'");
            return false;
        }
        if (is_array) {
            if (!_.tokens.eat(TokenKind.RightBracket)) {
                _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected ']]'");
                return false;
            }
        }

        // Navigate intermediate segments from root
        let cur: i32 = 0;
        let i: usize = 0;
        while (i + 1 < path.count) {
            let seg = path.seg(i);
            let existing = _.doc.tableGet(cur, seg);
            if (existing < 0) {
                let sub = _.doc.newTable(false, false);
                if (sub < 0 || !_.doc.tableInsert(cur, seg, sub)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
                    return false;
                }
                cur = sub;
            } else {
                let ek = _.doc.nodes[existing as usize].kind;
                if (ek == TomlValueKind.Table) {
                    cur = existing;
                } else if (ek == TomlValueKind.Array && _.doc.nodes[existing as usize].is_array_of_tables) {
                    let last = _.doc.arrayLast(existing);
                    if (last < 0) {
                        _.setDeErr(DeErrorKind.DottedKeyInvalidType, start, "empty array of tables");
                        return false;
                    }
                    cur = last;
                } else {
                    _.setDeErr(DeErrorKind.DuplicateTable, start, "redefinition of table");
                    return false;
                }
            }
            i += 1;
        }

        let last_seg = path.seg(path.count - 1);
        let existing_last = _.doc.tableGet(cur, last_seg);

        if (!is_array) {
            if (existing_last < 0) {
                let tbl = _.doc.newTable(true, false);
                if (tbl < 0 || !_.doc.tableInsert(cur, last_seg, tbl)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
                    return false;
                }
                _.current_table = tbl;
                return true;
            }
            let eu = existing_last as usize;
            if (_.doc.nodes[eu].kind != TomlValueKind.Table) {
                _.setDeErr(DeErrorKind.DuplicateTable, start, "redefinition of table");
                return false;
            }
            if (_.doc.nodes[eu].is_explicit) {
                _.setDeErr(DeErrorKind.DuplicateTable, start, "redefinition of table");
                return false;
            }
            _.doc.nodes[eu].is_explicit = true;
            _.current_table = existing_last;
            return true;
        } else {
            // [[array.of.tables]]
            let arr_node: i32 = existing_last;
            if (arr_node < 0) {
                arr_node = _.doc.newArray(true);
                if (arr_node < 0 || !_.doc.tableInsert(cur, last_seg, arr_node)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
                    return false;
                }
            } else {
                let au = arr_node as usize;
                if (_.doc.nodes[au].kind != TomlValueKind.Array || !_.doc.nodes[au].is_array_of_tables) {
                    _.setDeErr(DeErrorKind.RedefineAsArray, start, "redefinition of table as array");
                    return false;
                }
            }
            let elem_tbl = _.doc.newTable(true, false);
            if (elem_tbl < 0 || !_.doc.arrayPush(arr_node, elem_tbl)) {
                _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
                return false;
            }
            _.current_table = elem_tbl;
            return true;
        }
    }

    /// Parses `key = value` (supporting dotted keys) into `target_table`.
    fn parseKeyVal(*_, target_table: i32): bool {
        let start = _.tokens.current();
        let path = KeyPath.init();
        if (!_.parseDottedKey(*path)) {
            return false;
        }
        _.tokens.eatWhitespace();
        if (!_.tokens.eat(TokenKind.Equals)) {
            _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected '='");
            return false;
        }
        _.tokens.eatWhitespace();

        let val_node = _.parseValue();
        if (val_node < 0 || _.err.isErr()) {
            return false;
        }

        // Resolve intermediate dotted key tables
        let cur = target_table;
        let i: usize = 0;
        while (i + 1 < path.count) {
            let seg = path.seg(i);
            let existing = _.doc.tableGet(cur, seg);
            if (existing < 0) {
                let sub = _.doc.newTable(false, false);
                if (sub < 0 || !_.doc.tableInsert(cur, seg, sub)) {
                    _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
                    return false;
                }
                cur = sub;
            } else {
                let eu = existing as usize;
                if (_.doc.nodes[eu].kind != TomlValueKind.Table || _.doc.nodes[eu].is_inline) {
                    _.setDeErr(DeErrorKind.DottedKeyInvalidType, start, "dotted key attempted to extend non-table");
                    return false;
                }
                cur = existing;
            }
            i += 1;
        }

        let final_key = path.seg(path.count - 1);
        if (_.doc.tableGet(cur, final_key) >= 0) {
            _.setDeErr(DeErrorKind.DuplicateKey, start, "duplicate key");
            return false;
        }
        if (!_.doc.tableInsert(cur, final_key, val_node)) {
            _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
            return false;
        }
        return true;
    }

    /// Parses any TOML value: string, bool, integer, float, array, or inline table.
    fn parseValue(*_): i32 {
        _.tokens.eatWhitespace();
        let start = _.tokens.current();
        let peek = _.tokens.peek();
        if (!peek.isOk()) {
            _.err = TomlError.fromTokenError(_.input, peek.err);
            return INVALID_NODE;
        }
        let kind = peek.token.kind;
        if (kind == TokenKind.Eof) {
            _.setDeErr(DeErrorKind.UnexpectedEof, start, "unexpected eof encountered");
            return INVALID_NODE;
        }
        if (kind == TokenKind.String) {
            let res = _.tokens.next();
            if (!res.isOk()) {
                _.err = TomlError.fromTokenError(_.input, res.err);
                return INVALID_NODE;
            }
            let s = res.token.decodedSlice(_.input);
            let n = _.doc.newString(s);
            if (n < 0) {
                _.setDeErr(DeErrorKind.CapacityExceeded, start, "string pool overflow");
                return INVALID_NODE;
            }
            return n;
        }
        if (kind == TokenKind.LeftBracket) {
            return _.parseArray();
        }
        if (kind == TokenKind.LeftBrace) {
            return _.parseInlineTable();
        }
        if (kind == TokenKind.Keylike || kind == TokenKind.Plus) {
            return _.parseNumberOrBool(start);
        }
        _.setDeErr(DeErrorKind.Unexpected, start, "expected a TOML value");
        return INVALID_NODE;
    }

    /// Parses a boolean (`true`/`false`), integer, or float (which may span `.` and `+` tokens).
    fn parseNumberOrBool(*_, start: usize): i32 {
        let num_start = start;
        let num_end = start;
        // Consume contiguous raw bytes belonging to a number/bool token sequence:
        // e.g. `+1.5e+10`, `-0.01`, `0xdead_beef`, `true`, `false`, `+inf`, `-nan`
        let res = _.tokens.next();
        if (!res.isOk()) {
            _.err = TomlError.fromTokenError(_.input, res.err);
            return INVALID_NODE;
        }
        num_end = res.token.span.end;

        // If we started with `+`, consume the following keylike token
        if (res.token.kind == TokenKind.Plus) {
            let n2 = _.tokens.next();
            if (!n2.isOk() || n2.token.kind != TokenKind.Keylike || n2.token.span.start != num_end) {
                _.setDeErr(DeErrorKind.NumberInvalid, start, "invalid number after '+'");
                return INVALID_NODE;
            }
            num_end = n2.token.span.end;
        }

        // Consume optional `.digits` and optional `e+digits`
        while (true) {
            let p = _.tokens.peek();
            if (!p.isOk()) {
                break;
            }
            if (p.token.span.start != num_end) {
                break;
            }
            if (p.token.kind == TokenKind.Period || p.token.kind == TokenKind.Plus || p.token.kind == TokenKind.Keylike) {
                let nxt = _.tokens.next();
                if (!nxt.isOk()) {
                    _.err = TomlError.fromTokenError(_.input, nxt.err);
                    return INVALID_NODE;
                }
                num_end = nxt.token.span.end;
            } else {
                break;
            }
        }

        let raw = _.input[num_start..num_end];
        if (bytesEqual(raw, "true")) {
            return _.doc.newBool(true);
        }
        if (bytesEqual(raw, "false")) {
            return _.doc.newBool(false);
        }

        let pn = parseTomlNumber(raw);
        if (!pn.ok) {
            _.setDeErr(DeErrorKind.NumberInvalid, start, "invalid number");
            return INVALID_NODE;
        }
        if (pn.is_float) {
            return _.doc.newFloat(pn.float_val);
        }
        return _.doc.newInt(pn.int_val);
    }

    /// Parses a TOML array `[ elem1, elem2, ... ]`.
    fn parseArray(*_): i32 {
        let start = _.tokens.current();
        if (!_.tokens.eat(TokenKind.LeftBracket)) {
            _.setDeErr(DeErrorKind.Wanted, start, "expected '['");
            return INVALID_NODE;
        }
        let arr = _.doc.newArray(false);
        if (arr < 0) {
            _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
            return INVALID_NODE;
        }
        while (true) {
            _.tokens.skipTrivia();
            if (_.tokens.eat(TokenKind.RightBracket)) {
                return arr;
            }
            if (_.tokens.isEof()) {
                _.setDeErr(DeErrorKind.UnexpectedEof, _.tokens.current(), "unterminated array");
                return INVALID_NODE;
            }
            let elem = _.parseValue();
            if (elem < 0 || _.err.isErr()) {
                return INVALID_NODE;
            }
            if (!_.doc.arrayPush(arr, elem)) {
                _.setDeErr(DeErrorKind.CapacityExceeded, start, "array element arena overflow");
                return INVALID_NODE;
            }
            _.tokens.skipTrivia();
            if (_.tokens.eat(TokenKind.Comma)) {
                continue;
            }
            if (_.tokens.eat(TokenKind.RightBracket)) {
                return arr;
            }
            _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected ',' or ']' in array");
            return INVALID_NODE;
        }
        return arr;
    }

    /// Parses an inline table `{ a = 1, b = "two" }`.
    fn parseInlineTable(*_): i32 {
        let start = _.tokens.current();
        if (!_.tokens.eat(TokenKind.LeftBrace)) {
            _.setDeErr(DeErrorKind.Wanted, start, "expected '{'");
            return INVALID_NODE;
        }
        let tbl = _.doc.newTable(true, true);
        if (tbl < 0) {
            _.setDeErr(DeErrorKind.CapacityExceeded, start, "arena capacity exceeded");
            return INVALID_NODE;
        }
        _.tokens.eatWhitespace();
        if (_.tokens.eat(TokenKind.RightBrace)) {
            return tbl;
        }
        while (true) {
            _.tokens.eatWhitespace();
            if (!_.parseKeyVal(tbl)) {
                return INVALID_NODE;
            }
            _.tokens.eatWhitespace();
            if (_.tokens.eat(TokenKind.Comma)) {
                _.tokens.eatWhitespace();
                let p = _.tokens.peek();
                if (p.isOk() && p.token.kind == TokenKind.RightBrace) {
                    _.setDeErr(DeErrorKind.Unexpected, _.tokens.current(), "trailing comma not allowed in inline table");
                    return INVALID_NODE;
                }
                continue;
            }
            if (_.tokens.eat(TokenKind.RightBrace)) {
                return tbl;
            }
            _.setDeErr(DeErrorKind.Wanted, _.tokens.current(), "expected ',' or '}' in inline table");
            return INVALID_NODE;
        }
        return tbl;
    }
}

/// Deserializes a TOML string into a `ParseResult` containing `TomlDoc`
/// (mirrors `basic_toml::from_str`).
pub fn fromStr(s: string): ParseResult {
    return fromSlice(s);
}

/// Deserializes a UTF-8 byte slice of TOML into a `ParseResult`
/// (mirrors `basic_toml::from_slice`).
pub fn fromSlice(bytes: []const u8): ParseResult {
    let de = Deserializer.init(bytes);
    if (!de.parse()) {
        return ParseResult.fail(de.err);
    }
    return ParseResult.ok(de.doc);
}

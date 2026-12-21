// JavaScript Tokenizer for js-beautify
const std = @import("std");
import { ManagedVec } from "cap:col";

import { isDigit, isHexDigit } from "cap:ascii";
import { encodeCodepoint } from "cap:utf8";
import { InputScanner, sliceInList, trimAscii } from "../core/input_scanner.cp";
import { Token, TokenType, TokenStream, NO_TOKEN } from "../core/token.cp";
import { JsOptions } from "../core/options.cp";
import { Directives, WhitespaceScanner, TemplatableReader } from "../core/directives.cp";
import { readJsIdentifier, normalizeAllLineBreaks } from "./acorn.cp";

pub const JS_POSITIONABLE_OPERATORS: [30][]const u8 = [
    ">>>", "===", "!==", "&&=", "??=", "||=",
    "<<", "&&", ">=", "**", "!=", "==", "<=", ">>", "||", "??", "|>",
    "<", "/", "-", "+", ">", ":", "&", "%", "?", "^", "|", "*",
    "==",
];

pub const JS_LINE_STARTERS: [17][]const u8 = [
    "continue", "try", "throw", "return", "var", "let", "const", "if",
    "switch", "case", "default", "for", "while", "break", "function", "import", "export",
];

pub const JS_RESERVED_WORDS: [34][]const u8 = [
    "continue", "try", "throw", "return", "var", "let", "const", "if",
    "switch", "case", "default", "for", "while", "break", "function", "import", "export",
    "do", "in", "of", "else", "get", "set", "new", "catch", "finally",
    "typeof", "yield", "async", "await", "from", "as", "class", "extends",
];

// Sorted longest-to-shortest
const JS_PUNCTUATORS: [53][]const u8 = [
    ">>>=",
    "...", ">>=", "<<=", "===", ">>>", "!==", "**=", "&&=", "??=", "||=",
    "=>", "^=", "::", "/=", "<<", "<=", "==", "&&", "-=", ">=", ">>", "!=",
    "--", "+=", "**", "||", "??", "++", "%=", "&=", "*=", "|=", "|>",
    "=", "!", "?", ">", "<", ":", "/", "^", "-", "+", "*", "&", "%", "~", "|",
    "=", "=", "=", "=",
];

pub fn isPositionableOperator(op: []const u8): bool {
    return sliceInList(op, JS_POSITIONABLE_OPERATORS[0..29]);
}

pub fn isLineStarter(word: []const u8): bool {
    return sliceInList(word, &JS_LINE_STARTERS);
}

pub fn isReservedWord(word: []const u8): bool {
    return sliceInList(word, &JS_RESERVED_WORDS);
}

pub struct JsTokenizer {
    pub input: InputScanner,
    pub options: JsOptions,
    pub ws: WhitespaceScanner,
    pub templatable: TemplatableReader,
    pub directives: Directives,
    pub in_html_comment: bool = false,
    pub has_char_escapes: bool = false,

    pub static fn init(input_string: []const u8, options: JsOptions): JsTokenizer {
        const opts = options.normalized();
        return JsTokenizer{
            input: InputScanner.init(input_string),
            options: opts,
            ws: WhitespaceScanner.init(true),
            templatable: TemplatableReader.fromConfig(opts.base.templating),
            directives: Directives.init("/*", "*/"),
            in_html_comment: false,
            has_char_escapes: false,
        };
    }

    pub fn tokenize(*_, allocator: std.mem.Allocator): TokenStream! {
        _.input.restart();
        _.in_html_comment = false;

        let stream = TokenStream.init();
        errdefer stream.deinit(allocator);

        let open_stack = ManagedVec<i32>.init(allocator);

        let pending_comments = ManagedVec<Token>.init(allocator);

        let previous_idx: i32 = NO_TOKEN;
        let previous_tok = Token.init(.Start, "", 0, "");
        let open_token_idx: i32 = NO_TOKEN;

        while (previous_tok.token_type != .Eof) {
            let current = try _.getNextToken(allocator, &stream, previous_tok, previous_idx);
            while (isJsComment(current.token_type)) {
                try pending_comments.push(current);
                current = try _.getNextToken(allocator, &stream, previous_tok, previous_idx);
            }

            if (pending_comments.items.len > 0) {
                const start_pos = stream.comments_pool.items.len;
                for (c_tok of pending_comments.items) {
                    * = try stream.addComment(allocator, c_tok);
                }
                current.comments_start = start_pos;
                current.comments_len = pending_comments.items.len;
                pending_comments.clearRetainingCapacity();
            }

            current.parent_idx = open_token_idx;
            current.prev_idx = previous_idx;

            const current_idx = try stream.add(allocator, current);

            if (previous_idx != NO_TOKEN) {
                if (prev_ptr := stream.getPtr(previous_idx)) {
                    prev_ptr.next_idx = current_idx;
                }
            }

            if (isJsOpening(current.token_type)) {
                try open_stack.push(open_token_idx);
                open_token_idx = current_idx;
            } else if (open_token_idx != NO_TOKEN) {
                const open_tok = stream.get(open_token_idx).?;
                if (isJsClosing(current, open_tok)) {
                    if (cur_ptr := stream.getPtr(current_idx)) {
                        cur_ptr.opened_idx = open_token_idx;
                    }
                    if (open_ptr := stream.getPtr(open_token_idx)) {
                        open_ptr.closed_idx = current_idx;
                    }
                    open_token_idx = if (open_stack.items.len > 0) open_stack.pop().? else NO_TOKEN;
                    if (cur_ptr := stream.getPtr(current_idx)) {
                        cur_ptr.parent_idx = open_token_idx;
                    }
                }
            }

            previous_idx = current_idx;
            previous_tok = stream.get(current_idx).?;
        }

        return stream;
    }

    fn createToken(token_type: TokenType, text: []const u8): Token {
        return Token.init(token_type, text, _.ws.newline_count, _.ws.whitespace_before_token);
    }

    fn getNextToken(*_, allocator: std.mem.Allocator, stream: *TokenStream, previous_token: Token, previous_idx: i32): Token! {
        * = _.ws.read(&_.input);
        const c_opt = _.input.peek0();
        if (c_opt == null) {
            return _.createToken(.Eof, "");
        }
        const c = c_opt.?;

        if (tok := try _.readNonJavascript(allocator, stream, c)) {
            return tok;
        }
        if (tok := try _.readString(allocator, stream, c)) {
            return tok;
        }
        if (tok := _.readPair(c, _.input.peek1() ?? 0)) {
            return tok;
        }
        if (tok := try _.readWord(allocator, stream, previous_token)) {
            return tok;
        }
        if (tok := _.readSingles(c)) {
            return tok;
        }
        if (tok := try _.readComment(allocator, stream, c)) {
            return tok;
        }
        if (tok := _.readRegexp(c, stream, previous_token, previous_idx)) {
            return tok;
        }
        if (tok := try _.readXml(allocator, stream, c, previous_token, previous_idx)) {
            return tok;
        }
        if (tok := _.readPunctuation()) {
            return tok;
        }
        const raw = _.input.nextSlice();
        return _.createToken(.Unknown, raw);
    }

    fn readWord(*_, allocator: std.mem.Allocator, stream: *TokenStream, previous_token: Token): Token?! {
        const start = _.input.position;
        let ident = readJsIdentifier(&_.input);
        if (ident.len > 0) {
            // Check if templates appear inside identifier
            while (_.templatable.isAtTemplateStart(&_.input)) {
                const tmpl = _.templatable.readTemplate(&_.input);
                if (tmpl.len == 0) {
                    break;
                }
                * = readJsIdentifier(&_.input);
            }
            ident = _.input.input[start.._.input.position];
            const norm = try normalizeAllLineBreaks(allocator, ident);
            const text = try stream.ownString(allocator, norm);

            const is_after_dot_or_accessor = previous_token.token_type == .Dot or
                (previous_token.token_type == .Reserved and
                (std.mem.eql(u8, previous_token.text, "set") or std.mem.eql(u8, previous_token.text, "get")));

            if (!is_after_dot_or_accessor and isReservedWord(text)) {
                if ((std.mem.eql(u8, text, "in") or std.mem.eql(u8, text, "of")) and
                    (previous_token.token_type == .Word or previous_token.token_type == .String)) {
                    return _.createToken(.Operator, text);
                }
                return _.createToken(.Reserved, text);
            }
            return _.createToken(.Word, text);
        }

        const num = _.readNumber();
        if (num.len > 0) {
            return _.createToken(.Word, num);
        }
        return null;
    }

    fn readNumber(*_): []const u8 {
        const start = _.input.position;
        const s = _.input.input;
        if (start >= s.len) {
            return "";
        }
        const b0 = s[start];
        if (!isDigit(b0) and !(b0 == '.' and start + 1 < s.len and isDigit(s[start + 1]))) {
            return "";
        }
        let pos = start;
        if (b0 == '0' and pos + 1 < s.len) {
            const b1 = s[pos + 1];
            if (b1 == 'x' or b1 == 'X') {
                pos += 2;
                while (pos < s.len and (isHexDigit(s[pos]) or s[pos] == '_')) : (pos += 1) {}
                if (pos < s.len and s[pos] == 'n') pos += 1;
                _.input.position = pos;
                return s[start..pos];
            }
            if (b1 == 'o' or b1 == 'O') {
                pos += 2;
                while (pos < s.len and ((s[pos] >= '0' and s[pos] <= '7') or s[pos] == '_')) : (pos += 1) {}
                if (pos < s.len and s[pos] == 'n') pos += 1;
                _.input.position = pos;
                return s[start..pos];
            }
            if (b1 == 'b' or b1 == 'B') {
                pos += 2;
                while (pos < s.len and (s[pos] == '0' or s[pos] == '1' or s[pos] == '_')) : (pos += 1) {}
                if (pos < s.len and s[pos] == 'n') pos += 1;
                _.input.position = pos;
                return s[start..pos];
            }
        }
        if (b0 == '.') {
            pos += 1;
            while (pos < s.len and (isDigit(s[pos]) or s[pos] == '_')) : (pos += 1) {}
        } else {
            while (pos < s.len and (isDigit(s[pos]) or s[pos] == '_')) : (pos += 1) {}
            if (pos < s.len and s[pos] == 'n') {
                pos += 1;
                _.input.position = pos;
                return s[start..pos];
            }
            if (pos < s.len and s[pos] == '.') {
                pos += 1;
                while (pos < s.len and (isDigit(s[pos]) or s[pos] == '_')) : (pos += 1) {}
            }
        }
        if (pos < s.len and (s[pos] == 'e' or s[pos] == 'E')) {
            let exp_pos = pos + 1;
            if (exp_pos < s.len and (s[exp_pos] == '+' or s[exp_pos] == '-')) {
                exp_pos += 1;
            }
            const digit_start = exp_pos;
            while (exp_pos < s.len and (isDigit(s[exp_pos]) or s[exp_pos] == '_')) : (exp_pos += 1) {}
            if (exp_pos > digit_start) {
                pos = exp_pos;
            }
        }
        _.input.position = pos;
        return s[start..pos];
    }

    fn readSingles(*_, c: u8): Token? {
        if (c == '(' or c == '[') {
            const slice = _.input.nextSlice();
            return _.createToken(.StartExpr, slice);
        }
        if (c == ')' or c == ']') {
            const slice = _.input.nextSlice();
            return _.createToken(.EndExpr, slice);
        }
        if (c == '{') {
            const slice = _.input.nextSlice();
            return _.createToken(.StartBlock, slice);
        }
        if (c == '}') {
            const slice = _.input.nextSlice();
            return _.createToken(.EndBlock, slice);
        }
        if (c == ';') {
            const slice = _.input.nextSlice();
            return _.createToken(.Semicolon, slice);
        }
        if (c == '.') {
            const p1 = _.input.peek1() ?? 0;
            if (!isDigit(p1) and p1 != '.') {
                const slice = _.input.nextSlice();
                return _.createToken(.Dot, slice);
            }
        }
        if (c == ',') {
            const slice = _.input.nextSlice();
            return _.createToken(.Comma, slice);
        }
        return null;
    }

    fn readPair(*_, c: u8, d: u8): Token? {
        if (c == '#' and d == '{') {
            const start = _.input.position;
            _.input.position += 2;
            return _.createToken(.StartBlock, _.input.input[start.._.input.position]);
        }
        return null;
    }

    fn readPunctuation(*_): Token? {
        // Optional chaining ?. not followed by digit
        if (_.input.hasPrefix("?.")) {
            const p2 = _.input.peek2() ?? 0;
            if (!isDigit(p2)) {
                const start = _.input.position;
                _.input.position += 2;
                return _.createToken(.Dot, _.input.input[start.._.input.position]);
            }
        }
        let i: usize = 0;
        while (i < 49) : (i += 1) {
            const p = JS_PUNCTUATORS[i];
            if (matched := _.input.matchLiteral(p)) {
                if (std.mem.eql(u8, matched, "=")) {
                    return _.createToken(.Equals, matched);
                }
                return _.createToken(.Operator, matched);
            }
        }
        return null;
    }

    fn readNonJavascript(*_, allocator: std.mem.Allocator, stream: *TokenStream, c: u8): Token?! {
        if (c == '#') {
            if (stream.isEmpty() and _.input.hasPrefix("#!")) {
                const raw = _.input.readUntilAfterNewline();
                const trimmed = trimAscii(raw);
                let buf: std.ArrayList(u8) = .empty;
                errdefer buf.deinit(allocator);
                try buf.appendSlice(allocator, trimmed);
                try buf.append(allocator, '\n');
                const owned = try stream.ownString(allocator, try buf.toOwnedSlice(allocator));
                return _.createToken(.Unknown, owned);
            }
            if (_.input.hasPrefix("#include")) {
                const raw = _.input.readUntilAfterNewline();
                const trimmed = trimAscii(raw);
                let buf: std.ArrayList(u8) = .empty;
                errdefer buf.deinit(allocator);
                try buf.appendSlice(allocator, trimmed);
                try buf.append(allocator, '\n');
                const owned = try stream.ownString(allocator, try buf.toOwnedSlice(allocator));
                return _.createToken(.Unknown, owned);
            }
            // SpiderMonkey sharp variables
            const start = _.input.position;
            * = _.input.nextByte();
            if (p := _.input.peek0()) {
                if (isDigit(p)) {
                    let last_c: u8 = 0;
                    while (_.input.hasNext()) {
                        last_c = _.input.nextByte().?;
                        if (last_c == '#' or last_c == '=') {
                            break;
                        }
                    }
                    if (last_c != '#') {
                        const n0 = _.input.peek0() ?? 0;
                        const n1 = _.input.peek1() ?? 0;
                        if ((n0 == '[' and n1 == ']') or (n0 == '{' and n1 == '}')) {
                            _.input.position += 2;
                        }
                    }
                    return _.createToken(.Word, _.input.input[start.._.input.position]);
                }
            }
            _.input.position = start;
        } else if (c == '<' and stream.isEmpty() and _.input.hasPrefix("<!--")) {
            const start = _.input.position;
            _.input.position += 4;
            * = _.input.readUntilNewline();
            _.in_html_comment = true;
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        } else if (_.in_html_comment and c == '-' and _.input.hasPrefix("-->")) {
            const matched = _.input.matchLiteral("-->").?;
            _.in_html_comment = false;
            return _.createToken(.Comment, matched);
        }
        return null;
    }

    fn readComment(*_, allocator: std.mem.Allocator, stream: *TokenStream, c: u8): Token?! {
        if (c != '/') {
            return null;
        }
        const p1 = _.input.peek1() ?? 0;
        if (p1 == '*') {
            const start = _.input.position;
            _.input.position += 2;
            * = _.input.readUntilLiteral("*/", true);
            let comment = _.input.input[start.._.input.position];
            const dirs = _.directives.getDirectives(comment);
            if (dirs.has_directives and std.mem.eql(u8, dirs.ignore, "start")) {
                * = _.directives.readIgnored(&_.input);
                comment = _.input.input[start.._.input.position];
            }
            const norm = try normalizeAllLineBreaks(allocator, comment);
            const owned = try stream.ownString(allocator, norm);
            let tok = _.createToken(.BlockComment, owned);
            tok.directives = dirs;
            return tok;
        }
        if (p1 == '/') {
            const start = _.input.position;
            _.input.position += 2;
            * = _.input.readUntilNewline();
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        }
        return null;
    }

    fn readString(*_, allocator: std.mem.Allocator, stream: *TokenStream, c: u8): Token?! {
        if (c != '`' and c != '\'' and c != '"') {
            return null;
        }
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);

        try buf.append(allocator, _.input.nextByte().?);
        _.has_char_escapes = false;

        if (c == '`') {
            try _.readStringRecursive(allocator, &buf, '`', true, "${");
        } else {
            try _.readStringRecursive(allocator, &buf, c, false, "");
        }

        if (_.input.peek0() == c) {
            try buf.append(allocator, _.input.nextByte().?);
        }

        let raw_slice = try buf.toOwnedSlice(allocator);
        if (_.has_char_escapes and _.options.unescape_strings) {
            const unesc = try unescapeJsString(allocator, raw_slice);
            unsafe { allocator.free(raw_slice); }
            raw_slice = unesc;
        }

        const norm = try normalizeAllLineBreaks(allocator, raw_slice);
        unsafe { allocator.free(raw_slice); }
        const owned = try stream.ownString(allocator, norm);
        return _.createToken(.String, owned);
    }

    fn readStringRecursive(
        *_,
        allocator: std.mem.Allocator,
        out: *std.ArrayList(u8),
        delimiter: u8,
        allow_unescaped_newlines: bool,
        start_sub: []const u8,
    )! {
        while (_.input.hasNext()) {
            const tmpl = _.templatable.readTemplate(&_.input);
            if (tmpl.len > 0) {
                try out.appendSlice(allocator, tmpl);
                continue;
            }
            const next_b = _.input.peek0().?;
            if (next_b == delimiter) {
                break;
            }
            if (!allow_unescaped_newlines and _.input.isAtNewline()) {
                break;
            }
            * = _.input.nextByte();
            try out.append(allocator, next_b);

            if (next_b == '\\' and _.input.hasNext()) {
                const cur = _.input.peek0().?;
                if (cur == 'x' or cur == 'u') {
                    _.has_char_escapes = true;
                } else if (cur == '\r' and (_.input.peek1() ?? 0) == '\n') {
                    * = _.input.nextByte();
                }
                try out.append(allocator, _.input.nextByte().?);
            } else if (start_sub.len > 0) {
                if (std.mem.eql(u8, start_sub, "${") and next_b == '$' and (_.input.peek0() ?? 0) == '{') {
                    try out.append(allocator, _.input.nextByte().?);
                    try _.readStringRecursive(allocator, out, '}', allow_unescaped_newlines, "`");
                    if (_.input.hasNext()) {
                        try out.append(allocator, _.input.nextByte().?);
                    }
                } else if (std.mem.eql(u8, start_sub, "`") and next_b == '`') {
                    try _.readStringRecursive(allocator, out, '`', allow_unescaped_newlines, "${");
                    if (_.input.hasNext()) {
                        try out.append(allocator, _.input.nextByte().?);
                    }
                }
            }
        }
    }

    fn allowRegexpOrXml(stream: *const TokenStream, previous_token: Token, previous_idx: i32): bool {
        if (previous_token.token_type == .Reserved) {
            const kw: [7][]const u8 = ["return", "case", "throw", "else", "do", "typeof", "yield"];
            if (sliceInList(previous_token.text, &kw)) {
                return true;
            }
        }
        if (previous_token.token_type == .EndExpr and std.mem.eql(u8, previous_token.text, ")")) {
            if (previous_idx != NO_TOKEN) {
                if (prev_stored := stream.get(previous_idx)) {
                    if (opened := stream.get(prev_stored.opened_idx)) {
                        if (before_open := stream.get(opened.prev_idx)) {
                            const ctrl: [3][]const u8 = ["if", "while", "for"];
                            if (before_open.token_type == .Reserved and sliceInList(before_open.text, &ctrl)) {
                                return true;
                            }
                        }
                    }
                }
            }
        }
        return switch (previous_token.token_type) {
            .Comment, .StartExpr, .StartBlock, .Start, .EndBlock,
            .Operator, .Equals, .Eof, .Semicolon, .Comma => true,
            else => false,
        };
    }

    fn readRegexp(*_, c: u8, stream: *const TokenStream, previous_token: Token, previous_idx: i32): Token? {
        if (c != '/' or !_.allowRegexpOrXml(stream, previous_token, previous_idx)) {
            return null;
        }
        const start = _.input.position;
        * = _.input.nextByte();
        let esc = false;
        let in_char_class = false;
        while (_.input.hasNext()) {
            const cur = _.input.peek0().?;
            if (!esc and !in_char_class and cur == '/') {
                break;
            }
            if (_.input.isAtNewline()) {
                break;
            }
            if (!esc) {
                if (cur == '\\') {
                    esc = true;
                } else if (cur == '[') {
                    in_char_class = true;
                } else if (cur == ']') {
                    in_char_class = false;
                }
            } else {
                esc = false;
            }
            * = _.input.nextByte();
        }
        if (_.input.peek0() == '/') {
            * = _.input.nextByte();
            * = readJsIdentifier(&_.input);
        }
        return _.createToken(.String, _.input.input[start.._.input.position]);
    }

    fn readXml(*_, allocator: std.mem.Allocator, stream: *TokenStream, c: u8, previous_token: Token, previous_idx: i32): Token?! {
        if (!_.options.e4x or c != '<' or !_.allowRegexpOrXml(stream, previous_token, previous_idx)) {
            return null;
        }
        const start = _.input.position;
        const p1 = _.input.peek1() ?? 0;
        if (!((p1 >= 'a' and p1 <= 'z') or (p1 >= 'A' and p1 <= 'Z') or p1 == '_' or p1 == '{' or p1 == '!')) {
            return null;
        }
        // Simple balanced E4X tag reader
        let depth: i32 = 0;
        let first = true;
        while (_.input.hasNext()) {
            const lt = _.input.readUntilLiteral("<", false);
            * = lt;
            if (!_.input.hasNext()) {
                break;
            }
            _.input.position += 1; // skip '<'
            const is_end = (_.input.peek0() ?? 0) == '/';
            if (is_end) {
                _.input.position += 1;
            }
            const tag_body = _.input.readUntilLiteral(">", true);
            const is_singleton = tag_body.len >= 2 and tag_body[tag_body.len - 2] == '/';
            if (!is_singleton) {
                if (is_end) {
                    depth -= 1;
                } else {
                    depth += 1;
                }
            }
            first = false;
            if (depth <= 0) {
                break;
            }
        }
        if (first) {
            _.input.position = start;
            return null;
        }
        const raw = _.input.input[start.._.input.position];
        const norm = try normalizeAllLineBreaks(allocator, raw);
        const owned = try stream.ownString(allocator, norm);
        return _.createToken(.String, owned);
    }
}

pub fn isJsComment(t: TokenType): bool {
    return t == .Comment or t == .BlockComment or t == .Unknown;
}

pub fn isJsOpening(t: TokenType): bool {
    return t == .StartBlock or t == .StartExpr;
}

pub fn isJsClosing(cur: Token, open_tok: Token): bool {
    if (cur.token_type != .EndBlock and cur.token_type != .EndExpr) {
        return false;
    }
    if (std.mem.eql(u8, cur.text, "]") and std.mem.eql(u8, open_tok.text, "[")) return true;
    if (std.mem.eql(u8, cur.text, ")") and std.mem.eql(u8, open_tok.text, "(")) return true;
    if (std.mem.eql(u8, cur.text, "}") and (std.mem.eql(u8, open_tok.text, "{") or std.mem.eql(u8, open_tok.text, "#{"))) return true;
    return false;
}

pub fn unescapeJsString(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < s.len) {
        if (s[i] != '\\') {
            try out.append(allocator, s[i]);
            i += 1;
            continue;
        }
        if (i + 1 >= s.len) {
            try out.append(allocator, '\\');
            break;
        }
        const next_c = s[i + 1];
        if (next_c == '\\') {
            try out.appendSlice(allocator, "\\\\");
            i += 2;
            continue;
        }
        if (next_c == 'x') {
            if (i + 4 > s.len or !isHexDigit(s[i + 2]) or !isHexDigit(s[i + 3])) {
                out.deinit(allocator);
                return try unsafe { allocator.dupe(u8, s) };
            }
            const val = std.fmt.parseInt(u32, s[i + 2 .. i + 4], 16) catch {
                out.deinit(allocator);
                return try unsafe { allocator.dupe(u8, s) };
            };
            if (val > 0x7e and val <= 0xff) {
                out.deinit(allocator);
                return try unsafe { allocator.dupe(u8, s) };
            } else if (val < 0x20) {
                try out.appendSlice(allocator, s[i .. i + 4]);
            } else if (val == 0x22 or val == 0x27 or val == 0x5c) {
                try out.append(allocator, '\\');
                try out.append(allocator, @intCast(val));
            } else {
                try out.append(allocator, @intCast(val));
            }
            i += 4;
            continue;
        }
        if (next_c == 'u') {
            let hex_slice: []const u8 = "";
            let seq_end: usize = i;
            if (i + 2 < s.len and s[i + 2] == '{') {
                let p = i + 3;
                while (p < s.len and isHexDigit(s[p])) : (p += 1) {}
                if (p == i + 3 or p >= s.len or s[p] != '}') {
                    out.deinit(allocator);
                    return try unsafe { allocator.dupe(u8, s) };
                }
                hex_slice = s[i + 3 .. p];
                seq_end = p + 1;
            } else if (i + 6 <= s.len and
                isHexDigit(s[i + 2]) and isHexDigit(s[i + 3]) and
                isHexDigit(s[i + 4]) and isHexDigit(s[i + 5])) {
                hex_slice = s[i + 2 .. i + 6];
                seq_end = i + 6;
            } else {
                out.deinit(allocator);
                return try unsafe { allocator.dupe(u8, s) };
            }
            const val = std.fmt.parseInt(u32, hex_slice, 16) catch {
                out.deinit(allocator);
                return try unsafe { allocator.dupe(u8, s) };
            };
            if (val < 0x20 or val > 0x10FFFF) {
                try out.appendSlice(allocator, s[i..seq_end]);
            } else if (val == 0x22 or val == 0x27 or val == 0x5c) {
                try out.append(allocator, '\\');
                try out.append(allocator, @intCast(val));
            } else {
                let enc_buf: [4]u8 = [0; 4];
                const enc_len = encodeCodepoint(val, &enc_buf);
                if (enc_len == 0) {
                    try out.appendSlice(allocator, s[i..seq_end]);
                    i = seq_end;
                    continue;
                }
                try out.appendSlice(allocator, enc_buf[0..enc_len]);
            }
            i = seq_end;
            continue;
        }
        try out.append(allocator, '\\');
        try out.append(allocator, next_c);
        i += 2;
    }

    return try out.toOwnedSlice(allocator);
}

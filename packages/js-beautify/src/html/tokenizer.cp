// HTML Tokenizer for js-beautify
const std = @import("std");
import { isAlpha, toLowerByte } from "cap:ascii";
import { InputScanner } from "../core/input_scanner.cp";
import { Token, TokenType, TokenStream, NO_TOKEN } from "../core/token.cp";
import { HtmlOptions, eqIgnoreCaseAscii } from "../core/options.cp";
import { Directives, WhitespaceScanner, TemplatableReader } from "../core/directives.cp";

pub struct HtmlTokenizer {
    pub input: InputScanner,
    pub options: HtmlOptions,
    pub ws: WhitespaceScanner,
    pub templatable: TemplatableReader,
    pub word_reader: TemplatableReader,
    pub directives: Directives,

    pub static fn init(input_string: []const u8, options: HtmlOptions): HtmlTokenizer {
        const opts = options.normalized();
        const tmpl = TemplatableReader.fromConfig(opts.base.templating);
        const wr = if (opts.indent_handlebars) tmpl.excludeHandlebars() else tmpl;
        return HtmlTokenizer{
            input: InputScanner.init(input_string),
            options: opts,
            ws: WhitespaceScanner.init(false),
            templatable: tmpl,
            word_reader: wr,
            directives: Directives.init("<!--", "-->"),
        };
    }

    pub fn tokenize(*_, allocator: std.mem.Allocator): TokenStream! {
        _.input.restart();
        let stream = TokenStream.init();
        errdefer stream.deinit(allocator);

        let open_stack: std.ArrayList(i32) = .empty;
        defer open_stack.deinit(allocator);

        let previous_idx: i32 = NO_TOKEN;
        let previous_tok = Token.init(.Start, "", 0, "");
        let open_token_idx: i32 = NO_TOKEN;

        while (previous_tok.token_type != .Eof) {
            const open_tok_opt = stream.get(open_token_idx);
            let current = try _.getNextToken(allocator, &stream, previous_tok, previous_idx, open_tok_opt);

            current.parent_idx = open_token_idx;
            current.prev_idx = previous_idx;

            const current_idx = try stream.add(allocator, current);

            if (previous_idx != NO_TOKEN) {
                if (prev_ptr := stream.getPtr(previous_idx)) {
                    prev_ptr.next_idx = current_idx;
                }
            }

            if (isHtmlOpening(current.token_type)) {
                try open_stack.append(allocator, open_token_idx);
                open_token_idx = current_idx;
            } else if (open_token_idx != NO_TOKEN) {
                const open_tok = stream.get(open_token_idx).?;
                if (isHtmlClosing(current, open_tok)) {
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

    fn getNextToken(*_, allocator: std.mem.Allocator, stream: *TokenStream, previous_token: Token, previous_idx: i32, open_token: Token?): Token! {
        * = _.ws.read(&_.input);
        const c_opt = _.input.peek0();
        if (c_opt == null) {
            return _.createToken(.Eof, "");
        }
        const c = c_opt.?;

        if (tok := _.readOpenHandlebars(c, open_token)) {
            return tok;
        }
        if (tok := _.readAttribute(c, previous_token, open_token)) {
            return tok;
        }
        if (tok := _.readClose(c, open_token)) {
            return tok;
        }
        if (tok := _.readScriptAndStyle(c, stream, previous_token, previous_idx)) {
            return tok;
        }
        if (tok := try _.readControlFlows(allocator, stream, c, open_token)) {
            return tok;
        }
        if (tok := _.readRawContent(stream, previous_token, previous_idx, open_token)) {
            return tok;
        }
        if (tok := _.readContentWord(c, open_token)) {
            return tok;
        }
        if (tok := _.readCommentOrCdata(c)) {
            return tok;
        }
        if (tok := _.readProcessing(c)) {
            return tok;
        }
        if (tok := _.readOpen(c, open_token)) {
            return tok;
        }
        return _.createToken(.Unknown, _.input.nextSlice());
    }

    fn readCommentOrCdata(*_, c: u8): Token? {
        if (c != '<' or (_.input.peek1() ?? 0) != '!') {
            return null;
        }
        if (_.input.hasPrefix("<!--")) {
            const start = _.input.position;
            _.input.position += 4;
            * = _.input.readUntilLiteral("-->", true);
            let text = _.input.input[start.._.input.position];
            const dirs = _.directives.getDirectives(text);
            if (dirs.has_directives and std.mem.eql(u8, dirs.ignore, "start")) {
                * = _.directives.readIgnored(&_.input);
                text = _.input.input[start.._.input.position];
            }
            let tok = _.createToken(.Comment, text);
            tok.directives = dirs;
            return tok;
        }
        if (_.input.hasPrefix("<![CDATA[")) {
            const start = _.input.position;
            _.input.position += 9;
            * = _.input.readUntilLiteral("]]>", true);
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        }
        return null;
    }

    fn readProcessing(*_, c: u8): Token? {
        if (c != '<') {
            return null;
        }
        const p1 = _.input.peek1() ?? 0;
        if (p1 == '!' and _.input.hasPrefix("<![")) {
            const start = _.input.position;
            _.input.position += 3;
            * = _.input.readUntilLiteral("]>", true);
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        }
        if (p1 == '?' and _.input.hasPrefix("<?")) {
            const start = _.input.position;
            _.input.position += 2;
            * = _.input.readUntilLiteral("?>", true);
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        }
        return null;
    }

    fn readOpen(*_, c: u8, open_token: Token?): Token? {
        const allowed = open_token == null or open_token.?.token_type == .ControlFlowOpen;
        if (!allowed or c != '<') {
            return null;
        }
        const start = _.input.position;
        * = _.input.nextByte();
        if ((_.input.peek0() ?? 0) == '/') {
            * = _.input.nextByte();
        }
        * = _.templatable.readUntilStopBytes(&_.input, "\n\r\t >/", false);
        return _.createToken(.TagOpen, _.input.input[start.._.input.position]);
    }

    fn readOpenHandlebars(*_, c: u8, open_token: Token?): Token? {
        const allowed = open_token == null or open_token.?.token_type == .ControlFlowOpen;
        if (!allowed) {
            return null;
        }
        const hb_enabled = _.options.base.templating.isEnabled("angular") or _.options.indent_handlebars;
        if (!hb_enabled or c != '{' or (_.input.peek1() ?? 0) != '{') {
            return null;
        }
        if (_.options.indent_handlebars and (_.input.peek2() ?? 0) == '!') {
            const start = _.input.position;
            if (_.input.hasPrefix("{{!--")) {
                _.input.position += 5;
                * = _.input.readUntilLiteral("--}}", true);
                return _.createToken(.Comment, _.input.input[start.._.input.position]);
            }
            _.input.position += 2;
            * = _.input.readUntilLiteral("}}", true);
            return _.createToken(.Comment, _.input.input[start.._.input.position]);
        }
        const text = _.input.readUntilAnyByte("\n\r\t }", false);
        return _.createToken(.TagOpen, text);
    }

    fn readControlFlows(*_, allocator: std.mem.Allocator, stream: *TokenStream, c: u8, open_token: Token?): Token?! {
        if (!_.options.base.templating.isEnabled("angular")) {
            return null;
        }
        if (c == '@') {
            const saved = _.input.position;
            _.input.position += 1;
            const alpha_start = _.input.position;
            while (_.input.hasNext() and isAlpha(_.input.peek0().?)) {
                _.input.position += 1;
            }
            if (_.input.position == alpha_start) {
                _.input.position = saved;
                return null;
            }
            while (_.input.hasNext()) {
                const b = _.input.peek0().?;
                if (b == '(' or b == '{') {
                    _.input.position += 1;
                    break;
                }
                _.input.position += 1;
            }
            const first_chunk = _.input.input[saved.._.input.position];
            if (first_chunk.len == 0 or (first_chunk[first_chunk.len - 1] != '(' and first_chunk[first_chunk.len - 1] != '{')) {
                _.input.position = saved;
                return null;
            }

            let open_parens: usize = if (first_chunk[first_chunk.len - 1] == '(') 1 else 0;
            let close_parens: usize = 0;
            while (!( _.input.input[_.input.position - 1] == '{' and open_parens == close_parens )) {
                const nb = _.input.nextByte();
                if (nb == null) {
                    break;
                }
                if (nb.? == '(') {
                    open_parens += 1;
                } else if (nb.? == ')') {
                    close_parens += 1;
                }
            }
            const full = try stream.dupeString(allocator, _.input.input[saved.._.input.position]);
            return _.createToken(.ControlFlowOpen, full);
        }
        if (c == '}' and open_token != null and open_token.?.token_type == .ControlFlowOpen) {
            return _.createToken(.ControlFlowClose, _.input.nextSlice());
        }
        return null;
    }

    fn readClose(*_, c: u8, open_token: Token?): Token? {
        if (open_token == null or open_token.?.token_type != .TagOpen) {
            return null;
        }
        const ot = open_token.?;
        if (ot.text.len > 0 and ot.text[0] == '<') {
            if (c == '>') {
                return _.createToken(.TagClose, _.input.nextSlice());
            }
            if (c == '/' and (_.input.peek1() ?? 0) == '>') {
                const start = _.input.position;
                _.input.position += 2;
                return _.createToken(.TagClose, _.input.input[start.._.input.position]);
            }
        } else if (ot.text.len > 0 and ot.text[0] == '{' and c == '}' and (_.input.peek1() ?? 0) == '}') {
            const start = _.input.position;
            _.input.position += 2;
            return _.createToken(.TagClose, _.input.input[start.._.input.position]);
        }
        return null;
    }

    fn readAttribute(*_, c: u8, previous_token: Token, open_token: Token?): Token? {
        if (open_token == null or open_token.?.text.len == 0 or open_token.?.text[0] != '<') {
            return null;
        }
        if (c == '=') {
            return _.createToken(.Equals, _.input.nextSlice());
        }
        if (c == '"' or c == '\'') {
            const start = _.input.position;
            * = _.input.nextByte();
            const stop: [1]u8 = [c];
            * = _.templatable.readUntilStopBytes(&_.input, &stop, true);
            return _.createToken(.Value, _.input.input[start.._.input.position]);
        }
        const start = _.input.position;
        while (_.input.hasNext()) {
            const tmpl = _.templatable.readTemplate(&_.input);
            if (tmpl.len > 0) {
                continue;
            }
            const b = _.input.peek0().?;
            if (b == '\n' or b == '\r' or b == '\t' or b == ' ' or b == '=' or b == '>') {
                break;
            }
            if (b == '/' and (_.input.peek1() ?? 0) == '>') {
                break;
            }
            _.input.position += 1;
        }
        const text = _.input.input[start.._.input.position];
        if (text.len > 0) {
            if (previous_token.token_type == .Equals) {
                return _.createToken(.Value, text);
            }
            return _.createToken(.Attribute, text);
        }
        return null;
    }

    fn isContentUnformatted(tag_name: []const u8): bool {
        return !_.options.isVoidElement(tag_name) and
            (_.options.isContentUnformatted(tag_name) or _.options.isUnformatted(tag_name));
    }

    fn readUntilClosingTag(*_, tag_name: []const u8): []const u8 {
        const start = _.input.position;
        const s = _.input.input;
        let pos = _.input.position;
        while (pos + 2 + tag_name.len < s.len) : (pos += 1) {
            if (s[pos] == '<' and s[pos + 1] == '/') {
                let matched = true;
                let k: usize = 0;
                while (k < tag_name.len) : (k += 1) {
                    if (toLowerByte(s[pos + 2 + k]) != toLowerByte(tag_name[k])) {
                        matched = false;
                        break;
                    }
                }
                if (matched) {
                    let p = pos + 2 + tag_name.len;
                    while (p < s.len and (s[p] == ' ' or s[p] == '\t' or s[p] == '\n' or s[p] == '\r')) : (p += 1) {}
                    if (p < s.len and s[p] == '>') {
                        _.input.position = pos;
                        return s[start..pos];
                    }
                }
            }
        }
        _.input.position = s.len;
        return s[start..s.len];
    }

    fn readRawContent(*_, stream: *const TokenStream, previous_token: Token, previous_idx: i32, open_token: Token?): Token? {
        if (open_token != null and open_token.?.text.len > 0 and open_token.?.text[0] == '{') {
            const text = _.input.readUntilLiteral("}}", false);
            if (text.len > 0) {
                return _.createToken(.Text, text);
            }
            return null;
        }
        if (previous_token.token_type == .TagClose and previous_token.text.len > 0 and previous_token.text[0] != '/') {
            if (prev_stored := stream.get(previous_idx)) {
                if (opened := stream.get(prev_stored.opened_idx)) {
                    if (opened.text.len > 1 and opened.text[0] == '<') {
                        const tag_name = opened.text[1..];
                        if (_.isContentUnformatted(tag_name)) {
                            const text = _.readUntilClosingTag(tag_name);
                            if (text.len > 0) {
                                return _.createToken(.Text, text);
                            }
                        }
                    }
                }
            }
        }
        return null;
    }

    fn readScriptAndStyle(*_, c: u8, stream: *const TokenStream, previous_token: Token, previous_idx: i32): Token? {
        if (previous_token.token_type == .TagClose and previous_token.text.len > 0 and previous_token.text[0] != '/') {
            if (prev_stored := stream.get(previous_idx)) {
                if (opened := stream.get(prev_stored.opened_idx)) {
                    if (opened.text.len > 1 and opened.text[0] == '<') {
                        const tag_name = opened.text[1..];
                        if (eqIgnoreCaseAscii(tag_name, "script") or eqIgnoreCaseAscii(tag_name, "style")) {
                            if (cmt := _.readCommentOrCdata(c)) {
                                return Token.init(.Text, cmt.text, cmt.newlines, cmt.whitespace_before);
                            }
                            const text = _.readUntilClosingTag(tag_name);
                            if (text.len > 0) {
                                return _.createToken(.Text, text);
                            }
                        }
                    }
                }
            }
        }
        return null;
    }

    fn readContentWord(*_, c: u8, open_token: Token?): Token? {
        if (_.options.unformatted_content_delimiter.len > 0 and c == _.options.unformatted_content_delimiter[0]) {
            if (_.input.hasPrefix(_.options.unformatted_content_delimiter)) {
                const start = _.input.position;
                _.input.position += _.options.unformatted_content_delimiter.len;
                * = _.input.readUntilLiteral(_.options.unformatted_content_delimiter, true);
                const text = _.input.input[start.._.input.position];
                if (text.len > 0) {
                    return _.createToken(.Text, text);
                }
            }
        }
        const stop_bytes = if (open_token != null and open_token.?.token_type == .ControlFlowOpen) "\n\r\t <}" else "\n\r\t <";
        const text = _.word_reader.readUntilStopBytes(&_.input, stop_bytes, false);
        if (text.len > 0) {
            return _.createToken(.Text, text);
        }
        return null;
    }
}

pub fn isHtmlOpening(t: TokenType): bool {
    return t == .TagOpen or t == .ControlFlowOpen;
}

pub fn isHtmlClosing(cur: Token, open_tok: Token): bool {
    if (cur.token_type == .TagClose) {
        if ((std.mem.eql(u8, cur.text, ">") or std.mem.eql(u8, cur.text, "/>")) and
            open_tok.text.len > 0 and open_tok.text[0] == '<') {
            return true;
        }
        if (std.mem.eql(u8, cur.text, "}}") and open_tok.text.len >= 2 and open_tok.text[0] == '{' and open_tok.text[1] == '{') {
            return true;
        }
    }
    if (cur.token_type == .ControlFlowClose and std.mem.eql(u8, cur.text, "}") and
        open_tok.text.len > 0 and open_tok.text[open_tok.text.len - 1] == '{') {
        return true;
    }
    return false;
}

// HTML Beautifier for js-beautify
const std = @import("std");
import { isSpace, toLowerByte } from "cap:ascii";
import { sliceInList, sliceContains, leadingHorizontalWhitespace } from "../core/input_scanner.cp";
import { Token, TokenType, TokenStream, NO_TOKEN } from "../core/token.cp";
import { HtmlOptions, WrapAttributes, IndentScripts, eqIgnoreCaseAscii } from "../core/options.cp";
import { Output } from "../core/output.cp";
import { containsLineBreak, detectFirstLineBreak, normalizeAsciiLineBreaks } from "../javascript/acorn.cp";
import { jsBeautify } from "../javascript/beautifier.cp";
import { cssBeautify } from "../css/beautifier.cp";
import { HtmlTokenizer } from "./tokenizer.cp";

pub enum CustomBeautifierKind {
    None,
    Javascript,
    Css,
    Html,
    Null,
}

pub struct HtmlPrinter {
    pub indent_level: isize = 0,
    pub alignment_size: usize = 0,
    pub max_preserve_newlines: usize = 32786,
    pub preserve_newlines: bool = true,
    pub output: Output,

    pub static fn init(allocator: std.mem.Allocator, options: HtmlOptions, base_indent_string: []const u8): HtmlPrinter! {
        let out = try Output.init(allocator, options.base, base_indent_string);
        return HtmlPrinter{
            indent_level: 0,
            alignment_size: 0,
            max_preserve_newlines: options.base.max_preserve_newlines,
            preserve_newlines: options.base.preserve_newlines,
            output: out,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.output.deinit(allocator);
    }

    pub fn currentLineContains(*_, needle: []const u8): bool {
        return _.output.currentLine().containsSubstring(needle);
    }

    pub fn setSpaceBeforeToken(*_, value: bool, non_breaking: bool) {
        _.output.space_before_token = value;
        _.output.non_breaking_space = non_breaking;
    }

    pub fn setWrapPoint(*_) {
        * = _.output.setIndent(_.indent_level, _.alignment_size);
        _.output.setWrapPoint();
    }

    pub fn addRawToken(*_, allocator: std.mem.Allocator, token: Token)! {
        try _.output.addRawToken(allocator, token);
    }

    pub fn printPreservedNewlines(*_, allocator: std.mem.Allocator, raw_token: Token, prev_type: TokenType): bool! {
        let newlines: usize = 0;
        if (raw_token.token_type != .Text and prev_type != .Text) {
            newlines = if (raw_token.newlines > 0) 1 else 0;
        }
        if (_.preserve_newlines) {
            newlines = if (raw_token.newlines < _.max_preserve_newlines + 1) raw_token.newlines else _.max_preserve_newlines + 1;
        }
        let n: usize = 0;
        while (n < newlines) : (n += 1) {
            try _.printNewline(allocator, n > 0);
        }
        return newlines != 0;
    }

    pub fn traverseWhitespace(*_, allocator: std.mem.Allocator, raw_token: Token, prev_type: TokenType): bool! {
        if (raw_token.whitespace_before.len > 0 or raw_token.newlines > 0) {
            if (!try _.printPreservedNewlines(allocator, raw_token, prev_type)) {
                _.output.space_before_token = true;
            }
            return true;
        }
        return false;
    }

    pub fn previousTokenWrapped(): bool {
        return _.output.previous_token_wrapped;
    }

    pub fn printNewline(*_, allocator: std.mem.Allocator, force: bool)! {
        * = try _.output.addNewLine(allocator, force);
    }

    pub fn printToken(*_, allocator: std.mem.Allocator, token: Token)! {
        if (token.text.len > 0) {
            * = _.output.setIndent(_.indent_level, _.alignment_size);
            try _.output.addToken(allocator, token.text);
        }
    }

    pub fn indent(*_) {
        _.indent_level += 1;
    }

    pub fn deindent(*_) {
        if (_.indent_level > 0) {
            _.indent_level -= 1;
            * = _.output.setIndent(_.indent_level, _.alignment_size);
        }
    }

    pub fn getFullIndentOwned(*_, allocator: std.mem.Allocator, delta: isize): ([]u8)! {
        const level = _.indent_level + delta;
        if (level < 1) {
            return try allocator.dupe(u8, "");
        }
        return try _.output.indent_cache.getIndentStringOwned(allocator, level, 0);
    }
}

pub struct ParserToken {
    pub text: []const u8 = "",
    pub token_type: TokenType = .Unknown,
}

pub struct TagOpenParserToken {
    pub id: i32 = NO_TOKEN,
    pub parent_id: i32 = NO_TOKEN,
    pub text: []const u8 = "",
    pub token_type: TokenType = .TagOpen,
    pub tag_name: []const u8 = "",
    pub is_inline_element: bool = false,
    pub is_unformatted: bool = false,
    pub is_content_unformatted: bool = false,
    pub is_empty_element: bool = false,
    pub is_start_tag: bool = false,
    pub is_end_tag: bool = false,
    pub indent_content: bool = false,
    pub multiline_content: bool = false,
    pub custom_beautifier_name: CustomBeautifierKind = .None,
    pub start_tag_id: i32 = NO_TOKEN,
    pub attr_count: usize = 0,
    pub has_wrapped_attrs: bool = false,
    pub alignment_size: usize = 0,
    pub tag_complete: bool = false,
    pub tag_start_char: u8 = 0,
    pub tag_check: []const u8 = "",

    pub static fn initEmpty(): TagOpenParserToken {
        return TagOpenParserToken{
            tag_complete: true,
        };
    }
}

pub struct TagFrame {
    pub parent_frame_idx: i32 = NO_TOKEN,
    pub tag: []const u8 = "",
    pub indent_level: isize = 0,
    pub parser_token_id: i32 = NO_TOKEN,
}

pub struct TagStack {
    pub frames: std.ArrayList(TagFrame) = .empty,
    pub current_frame_idx: i32 = NO_TOKEN,

    pub static fn init(): TagStack {
        return TagStack{
            frames: .empty,
            current_frame_idx: NO_TOKEN,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.frames.deinit(allocator);
    }

    pub fn getParserTokenId(): i32 {
        if (_.current_frame_idx == NO_TOKEN) {
            return NO_TOKEN;
        }
        return _.frames.items[usize(_.current_frame_idx)].parser_token_id;
    }

    pub fn recordTag(*_, allocator: std.mem.Allocator, tag_name: []const u8, parser_token_id: i32, indent_level: isize)! {
        const idx: i32 = @intCast(_.frames.items.len);
        try _.frames.append(allocator, TagFrame{
            parent_frame_idx: _.current_frame_idx,
            tag: tag_name,
            indent_level: indent_level,
            parser_token_id: parser_token_id,
        });
        _.current_frame_idx = idx;
    }

    fn getFrameIdx(tag_list: []const []const u8, stop_list: []const []const u8): i32 {
        let f_idx = _.current_frame_idx;
        while (f_idx != NO_TOKEN) {
            const frame = _.frames.items[usize(f_idx)];
            if (sliceInList(frame.tag, tag_list)) {
                return f_idx;
            }
            if (stop_list.len > 0 and sliceInList(frame.tag, stop_list)) {
                return NO_TOKEN;
            }
            f_idx = frame.parent_frame_idx;
        }
        return NO_TOKEN;
    }

    pub fn tryPop(*_, printer: *HtmlPrinter, tag: []const u8, stop_list: []const []const u8): i32 {
        const tags: [1][]const u8 = [tag];
        const f_idx = _.getFrameIdx(&tags, stop_list);
        if (f_idx == NO_TOKEN) {
            return NO_TOKEN;
        }
        const frame = _.frames.items[usize(f_idx)];
        printer.indent_level = frame.indent_level;
        _.current_frame_idx = frame.parent_frame_idx;
        return frame.parser_token_id;
    }

    pub fn indentToTag(*_, printer: *HtmlPrinter, tag_list: []const []const u8) {
        const empty_stop: [0][]const u8 = [];
        const f_idx = _.getFrameIdx(tag_list, &empty_stop);
        if (f_idx != NO_TOKEN) {
            printer.indent_level = _.frames.items[usize(f_idx)].indent_level;
        }
    }
}

const HTML_P_CLOSERS: [29][]const u8 = [
    "address", "article", "aside", "blockquote", "details", "div", "dl", "fieldset",
    "figcaption", "figure", "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6",
    "header", "hr", "main", "menu", "nav", "ol", "p", "pre", "section", "table", "ul",
];

const HTML_P_PARENT_EXCLUDES: [7][]const u8 = [
    "a", "audio", "del", "ins", "map", "noscript", "video",
];

fn getTypeAttribute(stream: *const TokenStream, start_token: Token): ([]const u8)? {
    let idx = start_token.next_idx;
    while (idx != NO_TOKEN and idx != start_token.closed_idx) {
        const tok = stream.get(idx) ?? break;
        if (tok.token_type == .Eof) {
            break;
        }
        if (tok.token_type == .Attribute and std.mem.eql(u8, tok.text, "type")) {
            if (next_tok := stream.get(tok.next_idx)) {
                if (next_tok.token_type == .Equals) {
                    if (val_tok := stream.get(next_tok.next_idx)) {
                        if (val_tok.token_type == .Value) {
                            return val_tok.text;
                        }
                    }
                }
            }
            break;
        }
        idx = tok.next_idx;
    }
    return null;
}

fn getCustomBeautifierName(stream: *const TokenStream, tag_check: []const u8, raw_token: Token): CustomBeautifierKind {
    if (raw_token.closed_idx == NO_TOKEN) {
        return .None;
    }
    let default_type: []const u8 = "";
    if (std.mem.eql(u8, tag_check, "script")) {
        default_type = "text/javascript";
    } else if (std.mem.eql(u8, tag_check, "style")) {
        default_type = "text/css";
    }
    const type_attr = getTypeAttribute(stream, raw_token) ?? default_type;
    if (type_attr.len == 0) {
        return .None;
    }

    if (sliceContains(type_attr, "text/css")) {
        return .Css;
    }
    if (sliceContains(type_attr, "module") or sliceContains(type_attr, "importmap") or
        sliceContains(type_attr, "javascript") or sliceContains(type_attr, "ecmascript") or
        sliceContains(type_attr, "jscript") or sliceContains(type_attr, "livescript") or
        sliceContains(type_attr, "json") or sliceContains(type_attr, "/method") or
        sliceContains(type_attr, "/aspect")) {
        return .Javascript;
    }
    if (sliceContains(type_attr, "text/html") or sliceContains(type_attr, "text/x-html") or
        sliceContains(type_attr, "application/html") or sliceContains(type_attr, "application/x-html")) {
        return .Html;
    }
    if (sliceContains(type_attr, "test/null")) {
        return .Null;
    }
    return .None;
}

fn toLowerOwned(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toLowerByte(s[i]);
    }
    return out;
}

fn stripTrailingEmptyLine(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 and (s[end - 1] == ' ' or s[end - 1] == '\t')) : (end -= 1) {}
    if (end > 0 and s[end - 1] == '\n') {
        return s[0 .. end - 1];
    }
    return s;
}

pub struct HtmlBeautifier {
    pub source_text: []const u8,
    pub options: HtmlOptions,
    pub tag_tokens: std.ArrayList(TagOpenParserToken) = .empty,
    pub tag_stack: TagStack = TagStack.init(),
    pub owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(source_text: []const u8, options: HtmlOptions): HtmlBeautifier {
        const opts = options.normalized();
        return HtmlBeautifier{
            source_text: source_text,
            options: opts,
            tag_tokens: .empty,
            tag_stack: TagStack.init(),
            owned_strings: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tag_tokens.deinit(allocator);
        _.tag_stack.deinit(allocator);
        for (s of _.owned_strings.items) {
            allocator.free(s);
        }
        _.owned_strings.deinit(allocator);
    }

    fn isWrapForce(): bool {
        return _.options.wrap_attributes == .Force or
            _.options.wrap_attributes == .ForceAligned or
            _.options.wrap_attributes == .ForceExpandMultiline;
    }

    fn isWrapPreserve(): bool {
        return _.options.wrap_attributes == .Preserve or
            _.options.wrap_attributes == .PreserveAligned;
    }

    fn getTagToken(id: i32): TagOpenParserToken? {
        if (id < 0) return null;
        const u: usize = @intCast(id);
        if (u < _.tag_tokens.items.len) {
            return _.tag_tokens.items[u];
        }
        return null;
    }

    fn getTagTokenPtr(*_, id: i32): (*TagOpenParserToken)? {
        if (id < 0) return null;
        const u: usize = @intCast(id);
        if (u < _.tag_tokens.items.len) {
            return &_.tag_tokens.items[u];
        }
        return null;
    }

    pub fn beautify(*_, allocator: std.mem.Allocator): ([]u8)! {
        if (_.options.base.disabled) {
            return try allocator.dupe(u8, _.source_text);
        }

        let eol = _.options.base.eol;
        if (std.mem.eql(u8, eol, "auto")) {
            eol = "\n";
            if (_.source_text.len > 0 and containsLineBreak(_.source_text)) {
                eol = detectFirstLineBreak(_.source_text);
            }
        }

        const norm_src = try normalizeAsciiLineBreaks(allocator, _.source_text);
        defer allocator.free(norm_src);

        const base_indent = leadingHorizontalWhitespace(norm_src);

        let printer = try HtmlPrinter.init(allocator, _.options, base_indent);
        defer printer.deinit(allocator);

        let tokenizer = HtmlTokenizer.init(norm_src, _.options);
        let tokens = try tokenizer.tokenize(allocator);
        defer tokens.deinit(allocator);

        const init_tag_id: i32 = @intCast(_.tag_tokens.items.len);
        try _.tag_tokens.append(allocator, TagOpenParserToken.initEmpty());
        let last_tag_id: i32 = init_tag_id;
        let last_token = ParserToken{};

        let raw_idx = tokens.nextIndex();
        while (raw_idx != NO_TOKEN) {
            const raw_token = tokens.get(raw_idx).?;
            if (raw_token.token_type == .Eof) {
                break;
            }
            const prev_type: TokenType = if (pt := tokens.get(raw_token.prev_idx)) pt.token_type else .Start;

            let parser_token = ParserToken{};
            if (raw_token.token_type == .TagOpen or raw_token.token_type == .Comment) {
                const new_tag_id = try _.handleTagOpen(allocator, &printer, raw_token, prev_type, last_tag_id, last_token, &tokens);
                last_tag_id = new_tag_id;
                const tt = _.tag_tokens.items[usize(new_tag_id)];
                parser_token = ParserToken{ text: tt.text, token_type: tt.token_type };
            } else if ((raw_token.token_type == .Attribute or raw_token.token_type == .Equals or raw_token.token_type == .Value) or
                (raw_token.token_type == .Text and !_.tag_tokens.items[usize(last_tag_id)].tag_complete)) {
                parser_token = try _.handleInsideTag(allocator, &printer, raw_token, prev_type, last_tag_id, last_token);
            } else if (raw_token.token_type == .TagClose) {
                parser_token = try _.handleTagClose(allocator, &printer, raw_token, last_tag_id);
            } else if (raw_token.token_type == .Text) {
                parser_token = try _.handleText(allocator, &printer, raw_token, prev_type, last_tag_id);
            } else if (raw_token.token_type == .ControlFlowOpen) {
                parser_token = try _.handleControlFlowOpen(allocator, &printer, raw_token, prev_type);
            } else if (raw_token.token_type == .ControlFlowClose) {
                parser_token = try _.handleControlFlowClose(allocator, &printer, raw_token, prev_type);
            } else {
                try printer.addRawToken(allocator, raw_token);
                parser_token = ParserToken{ text: raw_token.text, token_type: raw_token.token_type };
            }

            last_token = parser_token;
            raw_idx = tokens.nextIndex();
        }

        return try printer.output.getCode(allocator, eol);
    }

    fn handleControlFlowOpen(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, prev_type: TokenType): ParserToken! {
        printer.setSpaceBeforeToken(raw_token.newlines > 0 or raw_token.whitespace_before.len > 0, true);
        if (raw_token.newlines > 0) {
            * = try printer.printPreservedNewlines(allocator, raw_token, prev_type);
        }
        try printer.printToken(allocator, raw_token);
        printer.indent();
        return ParserToken{ text: raw_token.text, token_type: raw_token.token_type };
    }

    fn handleControlFlowClose(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, prev_type: TokenType): ParserToken! {
        printer.deindent();
        if (raw_token.newlines > 0) {
            * = try printer.printPreservedNewlines(allocator, raw_token, prev_type);
        } else {
            printer.setSpaceBeforeToken(raw_token.newlines > 0 or raw_token.whitespace_before.len > 0, true);
        }
        try printer.printToken(allocator, raw_token);
        return ParserToken{ text: raw_token.text, token_type: raw_token.token_type };
    }

    fn handleTagClose(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, last_tag_id: i32): ParserToken! {
        printer.alignment_size = 0;
        let last_tag = &_.tag_tokens.items[usize(last_tag_id)];
        last_tag.tag_complete = true;

        printer.setSpaceBeforeToken(raw_token.newlines > 0 or raw_token.whitespace_before.len > 0, true);
        if (last_tag.is_unformatted) {
            try printer.addRawToken(allocator, raw_token);
        } else {
            if (last_tag.tag_start_char == '<') {
                const space_before = raw_token.text.len > 0 and raw_token.text[0] == '/';
                printer.setSpaceBeforeToken(space_before, true);
                if (_.options.wrap_attributes == .ForceExpandMultiline and last_tag.has_wrapped_attrs) {
                    try printer.printNewline(allocator, false);
                }
            }
            try printer.printToken(allocator, raw_token);
        }

        if (last_tag.indent_content and !(last_tag.is_unformatted or last_tag.is_content_unformatted)) {
            printer.indent();
            last_tag.indent_content = false;
        }

        if (!last_tag.is_inline_element and !(last_tag.is_unformatted or last_tag.is_content_unformatted)) {
            printer.setWrapPoint();
        }

        return ParserToken{ text: raw_token.text, token_type: raw_token.token_type };
    }

    fn handleInsideTag(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, prev_type: TokenType, last_tag_id: i32, last_token: ParserToken): ParserToken! {
        let last_tag = &_.tag_tokens.items[usize(last_tag_id)];
        let wrapped = last_tag.has_wrapped_attrs;

        printer.setSpaceBeforeToken(raw_token.newlines > 0 or raw_token.whitespace_before.len > 0, true);
        if (last_tag.is_unformatted) {
            try printer.addRawToken(allocator, raw_token);
        } else if (last_tag.tag_start_char == '{' and raw_token.token_type == .Text) {
            if (try printer.printPreservedNewlines(allocator, raw_token, prev_type)) {
                const t = Token.init(raw_token.token_type, raw_token.text, 0, raw_token.whitespace_before);
                try printer.addRawToken(allocator, t);
            } else {
                try printer.printToken(allocator, raw_token);
            }
        } else {
            if (raw_token.token_type == .Attribute) {
                printer.setSpaceBeforeToken(true, false);
            } else if (raw_token.token_type == .Equals) {
                printer.setSpaceBeforeToken(false, false);
            } else if (raw_token.token_type == .Value and prev_type == .Equals) {
                printer.setSpaceBeforeToken(false, false);
            }

            if (raw_token.token_type == .Attribute and last_tag.tag_start_char == '<') {
                if (_.isWrapPreserve()) {
                    * = try printer.traverseWhitespace(allocator, raw_token, prev_type);
                    wrapped = wrapped or raw_token.newlines != 0;
                }
                if (_.isWrapForce() and
                    last_tag.attr_count >= _.options.wrap_attributes_min_attrs and
                    (last_token.token_type != .TagOpen or _.options.wrap_attributes == .ForceExpandMultiline)) {
                    try printer.printNewline(allocator, false);
                    wrapped = true;
                }
            }
            try printer.printToken(allocator, raw_token);
            wrapped = wrapped or printer.previousTokenWrapped();
            last_tag.has_wrapped_attrs = wrapped;
        }

        return ParserToken{ text: raw_token.text, token_type: raw_token.token_type };
    }

    fn handleText(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, prev_type: TokenType, last_tag_id: i32): ParserToken! {
        const last_tag = _.tag_tokens.items[usize(last_tag_id)];
        if (last_tag.custom_beautifier_name != .None) {
            try _.printCustomBeautifierText(allocator, printer, raw_token, last_tag);
        } else if (last_tag.is_unformatted or last_tag.is_content_unformatted) {
            try printer.addRawToken(allocator, raw_token);
        } else {
            * = try printer.traverseWhitespace(allocator, raw_token, prev_type);
            try printer.printToken(allocator, raw_token);
        }
        return ParserToken{ text: raw_token.text, token_type: .Content };
    }

    fn printCustomBeautifierText(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, last_tag: TagOpenParserToken)! {
        if (raw_token.text.len == 0) {
            return;
        }

        let script_indent_level: isize = 1;
        if (_.options.indent_scripts == .Keep) {
            script_indent_level = 0;
        } else if (_.options.indent_scripts == .Separate) {
            script_indent_level = -printer.indent_level;
        }

        const indentation = try printer.getFullIndentOwned(allocator, script_indent_level);
        defer allocator.free(indentation);

        let text = stripTrailingEmptyLine(raw_token.text);
        let pre: ([]u8)? = null;
        defer if (p := pre) allocator.free(p);
        let post: ([]u8)? = null;
        defer if (p := post) allocator.free(p);

        // Handle <!-- ... --> or <![CDATA[ ... ]]> wrapped content
        if (last_tag.custom_beautifier_name != .Html and text.len > 0 and text[0] == '<') {
            let open_end: usize = 0;
            let close_start: usize = 0;
            let found_wrap = false;
            if (std.mem.startsWith(u8, text, "<!--") and std.mem.endsWith(u8, text, "-->")) {
                if (nl := std.mem.indexOfScalar(u8, text, '\n')) {
                    open_end = nl;
                } else {
                    open_end = 4;
                }
                if (open_end + 3 <= text.len) {
                    close_start = text.len - 3;
                    found_wrap = true;
                }
            } else if (std.mem.startsWith(u8, text, "<![CDATA[") and std.mem.endsWith(u8, text, "]]>")) {
                open_end = 9;
                if (open_end + 3 <= text.len) {
                    close_start = text.len - 3;
                    found_wrap = true;
                }
            }
            if (found_wrap) {
                let pre_buf: std.ArrayList(u8) = .empty;
                errdefer pre_buf.deinit(allocator);
                try pre_buf.appendSlice(allocator, indentation);
                try pre_buf.appendSlice(allocator, text[0..open_end]);
                try pre_buf.append(allocator, '\n');
                pre = try pre_buf.toOwnedSlice(allocator);

                let post_buf: std.ArrayList(u8) = .empty;
                errdefer post_buf.deinit(allocator);
                try post_buf.appendSlice(allocator, indentation);
                try post_buf.appendSlice(allocator, text[close_start..]);
                post = try post_buf.toOwnedSlice(allocator);

                text = text[open_end..close_start];
                while (text.len > 0 and (text[0] == ' ' or text[0] == '\t' or text[0] == '\n')) {
                    text = text[1..];
                }
                text = stripTrailingEmptyLine(text);
            }
        }

        let formatted: ([]u8)? = null;
        defer if (f := formatted) allocator.free(f);

        if (text.len > 0) {
            if (last_tag.custom_beautifier_name == .Javascript or
                last_tag.custom_beautifier_name == .Css or
                last_tag.custom_beautifier_name == .Html) {
                let input_buf: std.ArrayList(u8) = .empty;
                errdefer input_buf.deinit(allocator);
                try input_buf.appendSlice(allocator, indentation);
                try input_buf.appendSlice(allocator, text);
                const sub_in = try input_buf.toOwnedSlice(allocator);
                defer allocator.free(sub_in);

                if (last_tag.custom_beautifier_name == .Javascript) {
                    formatted = try jsBeautify(allocator, sub_in, _.options.js);
                } else if (last_tag.custom_beautifier_name == .Css) {
                    formatted = try cssBeautify(allocator, sub_in, _.options.css);
                } else {
                    let sub_html_opts = _.options;
                    sub_html_opts.base.eol = "\n";
                    formatted = try htmlBeautify(allocator, sub_in, sub_html_opts);
                }
            } else {
                // Null beautifier: simply indent lines
                let ind_buf: std.ArrayList(u8) = .empty;
                errdefer ind_buf.deinit(allocator);
                try ind_buf.appendSlice(allocator, indentation);
                for (b of text) {
                    try ind_buf.append(allocator, b);
                    if (b == '\n') {
                        try ind_buf.appendSlice(allocator, indentation);
                    }
                }
                formatted = try ind_buf.toOwnedSlice(allocator);
            }
        }

        let final_buf: std.ArrayList(u8) = .empty;
        errdefer final_buf.deinit(allocator);
        if (p_pre := pre) {
            try final_buf.appendSlice(allocator, p_pre);
            if (f := formatted) {
                if (f.len > 0) {
                    try final_buf.appendSlice(allocator, f);
                    try final_buf.append(allocator, '\n');
                }
            }
            if (p_post := post) {
                try final_buf.appendSlice(allocator, p_post);
            }
        } else if (f := formatted) {
            if (f.len > 0) {
                try final_buf.appendSlice(allocator, f);
            }
        }

        try printer.printNewline(allocator, false);
        if (final_buf.items.len > 0) {
            const owned = try printer.output.ownSlice(allocator, try final_buf.toOwnedSlice(allocator));
            let tok = Token.init(.Text, owned, 0, "");
            try printer.addRawToken(allocator, tok);
            try printer.printNewline(allocator, true);
        } else {
            final_buf.deinit(allocator);
        }
    }

    fn handleTagOpen(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, prev_type: TokenType, last_tag_id: i32, last_token: ParserToken, tokens: *const TokenStream): i32! {
        const parser_id = try _.createTagOpenToken(allocator, raw_token, tokens);
        const last_tag = _.tag_tokens.items[usize(last_tag_id)];

        if ((last_tag.is_unformatted or last_tag.is_content_unformatted) and
            !last_tag.is_empty_element and
            raw_token.token_type == .TagOpen and !_.tag_tokens.items[usize(parser_id)].is_start_tag) {
            try printer.addRawToken(allocator, raw_token);
            const empty_stop: [0][]const u8 = [];
            _.tag_tokens.items[usize(parser_id)].start_tag_id = _.tag_stack.tryPop(printer, _.tag_tokens.items[usize(parser_id)].tag_name, &empty_stop);
        } else {
            * = try printer.traverseWhitespace(allocator, raw_token, prev_type);
            try _.setTagPosition(allocator, printer, raw_token, parser_id, last_tag_id, last_token, tokens);
            if (!_.tag_tokens.items[usize(parser_id)].is_inline_element) {
                printer.setWrapPoint();
            }
            try printer.printToken(allocator, raw_token);
        }

        if (_.tag_tokens.items[usize(parser_id)].is_start_tag and _.isWrapForce()) {
            let peek_offset: isize = 0;
            while (true) {
                const pt = tokens.get(tokens.peekIndex(peek_offset)) ?? break;
                if (pt.token_type == .Attribute) {
                    _.tag_tokens.items[usize(parser_id)].attr_count += 1;
                }
                if (pt.token_type == .Eof or pt.token_type == .TagClose) {
                    break;
                }
                peek_offset += 1;
            }
        }

        if (_.options.wrap_attributes == .ForceAligned or
            _.options.wrap_attributes == .AlignedMultiple or
            _.options.wrap_attributes == .PreserveAligned) {
            _.tag_tokens.items[usize(parser_id)].alignment_size = raw_token.text.len + 1;
        }

        const ptok = _.tag_tokens.items[usize(parser_id)];
        if (!ptok.tag_complete and !ptok.is_unformatted) {
            printer.alignment_size = ptok.alignment_size;
        }

        return parser_id;
    }

    fn createTagOpenToken(*_, allocator: std.mem.Allocator, raw_token: Token, tokens: *const TokenStream): i32! {
        let pt = TagOpenParserToken{
            id: @intCast(_.tag_tokens.items.len),
            parent_id: _.tag_stack.getParserTokenId(),
            text: raw_token.text,
            token_type: .TagOpen,
            alignment_size: _.options.wrap_attributes_indent_size,
        };

        if (raw_token.text.len > 0) {
            pt.tag_start_char = raw_token.text[0];
        }

        let raw_check: []const u8 = "";
        if (pt.tag_start_char == '<') {
            let end: usize = 1;
            while (end < raw_token.text.len and !isSpace(raw_token.text[end]) and raw_token.text[end] != '>') : (end += 1) {}
            raw_check = raw_token.text[1..end];
        } else if (pt.tag_start_char == '{') {
            let pos: usize = 2;
            if (pos < raw_token.text.len and raw_token.text[pos] == '~') pos += 1;
            if (pos < raw_token.text.len and (raw_token.text[pos] == '^' or raw_token.text[pos] == '#')) {
                pos += 1;
                if (pos < raw_token.text.len and raw_token.text[pos] == '*') pos += 1;
            }
            let end = pos;
            while (end < raw_token.text.len and !isSpace(raw_token.text[end]) and raw_token.text[end] != '}') : (end += 1) {}
            raw_check = raw_token.text[pos..end];
            if ((std.mem.startsWith(u8, raw_token.text, "{{#>") or std.mem.startsWith(u8, raw_token.text, "{{~#>")) and
                raw_check.len > 0 and raw_check[0] == '>') {
                if (std.mem.eql(u8, raw_check, ">")) {
                    if (nt := tokens.get(raw_token.next_idx)) {
                        let sp = nt.text.len;
                        if (idx := std.mem.indexOfScalar(u8, nt.text, ' ')) {
                            sp = idx;
                        }
                        raw_check = nt.text[0..sp];
                    }
                } else if (gt := std.mem.indexOfScalar(u8, raw_token.text, '>')) {
                    raw_check = raw_token.text[gt + 1 ..];
                }
            }
        }

        const lower_check = try toLowerOwned(allocator, raw_check);
        try _.owned_strings.append(allocator, lower_check);
        pt.tag_check = lower_check;

        if (raw_token.token_type == .Comment) {
            pt.tag_complete = true;
        }

        pt.is_start_tag = pt.tag_check.len == 0 or pt.tag_check[0] != '/';
        pt.tag_name = if (!pt.is_start_tag and pt.tag_check.len > 0) pt.tag_check[1..] else pt.tag_check;

        let closed_is_self = false;
        if (closed_tok := tokens.get(raw_token.closed_idx)) {
            closed_is_self = std.mem.eql(u8, closed_tok.text, "/>");
        }
        pt.is_end_tag = !pt.is_start_tag or closed_is_self;

        if (pt.tag_start_char == '{') {
            let hb_start: usize = 2;
            if (pt.text.len >= 3 and pt.text[2] == '~') {
                hb_start = 3;
            }
            const is_single_hb = !_.options.indent_handlebars or pt.text.len <= hb_start or
                (pt.text[hb_start] != '#' and pt.text[hb_start] != '^');
            pt.is_end_tag = pt.is_end_tag or is_single_hb;
        }

        pt.is_end_tag = pt.is_end_tag or _.options.isVoidElement(pt.tag_check);
        pt.is_empty_element = pt.tag_complete or (pt.is_start_tag and pt.is_end_tag);
        pt.is_unformatted = !pt.tag_complete and _.options.isUnformatted(pt.tag_check);
        pt.is_content_unformatted = !pt.is_empty_element and _.options.isContentUnformatted(pt.tag_check);
        pt.is_inline_element = _.options.isInlineTag(pt.tag_name) or pt.tag_start_char == '{';

        const id = pt.id;
        try _.tag_tokens.append(allocator, pt);
        return id;
    }

    fn setTagPosition(*_, allocator: std.mem.Allocator, printer: *HtmlPrinter, raw_token: Token, parser_id: i32, last_tag_id: i32, last_token: ParserToken, tokens: *const TokenStream)! {
        const empty_stop: [0][]const u8 = [];
        if (!_.tag_tokens.items[usize(parser_id)].is_empty_element) {
            if (_.tag_tokens.items[usize(parser_id)].is_end_tag) {
                const tn = _.tag_tokens.items[usize(parser_id)].tag_name;
                _.tag_tokens.items[usize(parser_id)].start_tag_id = _.tag_stack.tryPop(printer, tn, &empty_stop);
            } else {
                if (_.doOptionalEndElement(printer, parser_id)) {
                    if (!_.tag_tokens.items[usize(parser_id)].is_inline_element) {
                        try printer.printNewline(allocator, false);
                    }
                }
                const tn = _.tag_tokens.items[usize(parser_id)].tag_name;
                try _.tag_stack.recordTag(allocator, tn, parser_id, printer.indent_level);

                let ptok = &_.tag_tokens.items[usize(parser_id)];
                if ((std.mem.eql(u8, ptok.tag_name, "script") or std.mem.eql(u8, ptok.tag_name, "style")) and
                    !(ptok.is_unformatted or ptok.is_content_unformatted)) {
                    ptok.custom_beautifier_name = getCustomBeautifierName(tokens, ptok.tag_check, raw_token);
                }
            }
        }

        if (_.options.isExtraLiner(_.tag_tokens.items[usize(parser_id)].tag_check)) {
            try printer.printNewline(allocator, false);
            if (!printer.output.justAddedBlankline()) {
                try printer.printNewline(allocator, true);
            }
        }

        const ptok = _.tag_tokens.items[usize(parser_id)];
        const last_tag = _.tag_tokens.items[usize(last_tag_id)];

        if (ptok.is_empty_element) {
            if (ptok.tag_start_char == '{' and std.mem.eql(u8, ptok.tag_check, "else")) {
                const hb_tags: [3][]const u8 = ["if", "unless", "each"];
                _.tag_stack.indentToTag(printer, &hb_tags);
                _.tag_tokens.items[usize(parser_id)].indent_content = true;
                if (!printer.currentLineContains("{{#if")) {
                    try printer.printNewline(allocator, false);
                }
            }

            if (std.mem.eql(u8, ptok.tag_name, "!--") and last_token.token_type == .TagClose and
                last_tag.is_end_tag and std.mem.indexOfScalar(u8, ptok.text, '\n') == null) {
                // Leave inline comment on same line
            } else {
                if (!(ptok.is_inline_element or ptok.is_unformatted)) {
                    try printer.printNewline(allocator, false);
                }
                _.calculateParentMultiline(printer, parser_id);
            }
        } else if (ptok.is_end_tag) {
            let do_end_expand = false;
            if (start_tok := _.getTagToken(ptok.start_tag_id)) {
                do_end_expand = start_tok.multiline_content;
            }
            do_end_expand = do_end_expand or (!ptok.is_inline_element and
                !(last_tag.is_inline_element or last_tag.is_unformatted) and
                !(last_token.token_type == .TagClose and ptok.start_tag_id == last_tag_id) and
                last_token.token_type != .Content);
            if (ptok.is_content_unformatted or ptok.is_unformatted) {
                do_end_expand = false;
            }
            if (do_end_expand) {
                try printer.printNewline(allocator, false);
            }
        } else {
            let indent_c = ptok.custom_beautifier_name == .None;
            if (ptok.tag_start_char == '<') {
                if (std.mem.eql(u8, ptok.tag_name, "html")) {
                    indent_c = _.options.indent_inner_html;
                } else if (std.mem.eql(u8, ptok.tag_name, "head")) {
                    indent_c = _.options.indent_head_inner_html;
                } else if (std.mem.eql(u8, ptok.tag_name, "body")) {
                    indent_c = _.options.indent_body_inner_html;
                }
            }
            _.tag_tokens.items[usize(parser_id)].indent_content = indent_c;

            if (!(ptok.is_inline_element or ptok.is_unformatted) and
                (last_token.token_type != .Content or ptok.is_content_unformatted)) {
                try printer.printNewline(allocator, false);
            }
            _.calculateParentMultiline(printer, parser_id);
        }
    }

    fn calculateParentMultiline(*_, printer: *const HtmlPrinter, parser_id: i32) {
        const ptok = _.tag_tokens.items[usize(parser_id)];
        if (ptok.parent_id != NO_TOKEN and printer.output.justAddedNewline()) {
            let parent = &_.tag_tokens.items[usize(ptok.parent_id)];
            if (!((ptok.is_inline_element or ptok.is_unformatted) and parent.is_inline_element)) {
                parent.multiline_content = true;
            }
        }
    }

    fn doOptionalEndElement(*_, printer: *HtmlPrinter, parser_id: i32): bool {
        const ptok = _.tag_tokens.items[usize(parser_id)];
        if (ptok.is_empty_element or !ptok.is_start_tag or ptok.parent_id == NO_TOKEN) {
            return false;
        }
        const empty_stop: [0][]const u8 = [];
        let popped: i32 = NO_TOKEN;
        const tn = ptok.tag_name;

        if (std.mem.eql(u8, tn, "body")) {
            popped = _.tag_stack.tryPop(printer, "head", &empty_stop);
        } else if (std.mem.eql(u8, tn, "li")) {
            const stops: [3][]const u8 = ["ol", "ul", "menu"];
            popped = _.tag_stack.tryPop(printer, "li", &stops);
        } else if (std.mem.eql(u8, tn, "dd") or std.mem.eql(u8, tn, "dt")) {
            const stops: [1][]const u8 = ["dl"];
            popped = _.tag_stack.tryPop(printer, "dt", &stops);
            if (popped == NO_TOKEN) {
                popped = _.tag_stack.tryPop(printer, "dd", &stops);
            }
        } else if (std.mem.eql(u8, _.tag_tokens.items[usize(ptok.parent_id)].tag_name, "p") and sliceInList(tn, &HTML_P_CLOSERS)) {
            const p_parent_id = _.tag_tokens.items[usize(ptok.parent_id)].parent_id;
            const excluded = p_parent_id != NO_TOKEN and sliceInList(_.tag_tokens.items[usize(p_parent_id)].tag_name, &HTML_P_PARENT_EXCLUDES);
            if (!excluded) {
                popped = _.tag_stack.tryPop(printer, "p", &empty_stop);
            }
        } else if (std.mem.eql(u8, tn, "rp") or std.mem.eql(u8, tn, "rt")) {
            const stops: [2][]const u8 = ["ruby", "rtc"];
            popped = _.tag_stack.tryPop(printer, "rt", &stops);
            if (popped == NO_TOKEN) {
                popped = _.tag_stack.tryPop(printer, "rp", &stops);
            }
        } else if (std.mem.eql(u8, tn, "optgroup")) {
            const stops: [1][]const u8 = ["select"];
            popped = _.tag_stack.tryPop(printer, "optgroup", &stops);
        } else if (std.mem.eql(u8, tn, "option")) {
            const stops: [3][]const u8 = ["select", "datalist", "optgroup"];
            popped = _.tag_stack.tryPop(printer, "option", &stops);
        } else if (std.mem.eql(u8, tn, "colgroup")) {
            const stops: [1][]const u8 = ["table"];
            popped = _.tag_stack.tryPop(printer, "caption", &stops);
        } else if (std.mem.eql(u8, tn, "thead")) {
            const stops: [1][]const u8 = ["table"];
            popped = _.tag_stack.tryPop(printer, "caption", &stops);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "colgroup", &stops);
        } else if (std.mem.eql(u8, tn, "tbody") or std.mem.eql(u8, tn, "tfoot")) {
            const stops: [1][]const u8 = ["table"];
            popped = _.tag_stack.tryPop(printer, "caption", &stops);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "colgroup", &stops);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "thead", &stops);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "tbody", &stops);
        } else if (std.mem.eql(u8, tn, "tr")) {
            const stops_t: [1][]const u8 = ["table"];
            const stops_tr: [4][]const u8 = ["table", "thead", "tbody", "tfoot"];
            popped = _.tag_stack.tryPop(printer, "caption", &stops_t);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "colgroup", &stops_t);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "tr", &stops_tr);
        } else if (std.mem.eql(u8, tn, "th") or std.mem.eql(u8, tn, "td")) {
            const stops: [5][]const u8 = ["table", "thead", "tbody", "tfoot", "tr"];
            popped = _.tag_stack.tryPop(printer, "td", &stops);
            if (popped == NO_TOKEN) popped = _.tag_stack.tryPop(printer, "th", &stops);
        }

        _.tag_tokens.items[usize(parser_id)].parent_id = _.tag_stack.getParserTokenId();
        return popped != NO_TOKEN;
    }
}

pub fn htmlBeautify(allocator: std.mem.Allocator, source_text: []const u8, options: HtmlOptions): ([]u8)! {
    let b = HtmlBeautifier.init(source_text, options);
    defer b.deinit(allocator);
    return try b.beautify(allocator);
}

pub fn defaultHtmlOptions(): HtmlOptions {
    return HtmlOptions.default();
}

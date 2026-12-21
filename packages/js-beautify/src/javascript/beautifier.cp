// JavaScript Beautifier for js-beautify
const std = @import("std");
import { isDigit } from "cap:ascii";
import { sliceInList, ltrimAscii, trimAscii, leadingHorizontalWhitespace } from "../core/input_scanner.cp";
import { Token, TokenType, TokenStream, NO_TOKEN } from "../core/token.cp";
import { JsOptions, BraceStyle, OperatorPosition } from "../core/options.cp";
import { Output } from "../core/output.cp";
import { containsLineBreak, detectFirstLineBreak, normalizeAllLineBreaks } from "./acorn.cp";
import { JsTokenizer, isLineStarter, isPositionableOperator } from "./tokenizer.cp";

pub enum JsMode {
    BlockStatement,
    Statement,
    ObjectLiteral,
    ArrayLiteral,
    ForInitializer,
    Conditional,
    Expression,
}

pub const JS_SPECIAL_WORDS: [10][]const u8 = [
    "case", "return", "do", "if", "throw", "else", "await", "break", "continue", "async",
];

pub const JS_NEWLINE_RESTRICTED_TOKENS: [6][]const u8 = [
    "async", "break", "continue", "return", "throw", "yield",
];

const KW_GET_SET: [2][]const u8 = ["get", "set"];
const KW_OBJ_LIT_PREFIX: [4][]const u8 = ["return", "throw", "import", "default"];
const KW_CLASS_EXTENDS: [2][]const u8 = ["class", "extends"];
const KW_VAR_LET_CONST: [3][]const u8 = ["var", "let", "const"];
const KW_DECL_ACCESSOR: [5][]const u8 = ["var", "let", "const", "set", "get"];
const KW_CASE_DEFAULT: [2][]const u8 = ["case", "default"];
const KW_FN_PREFIX: [4][]const u8 = ["get", "set", "new", "export"];
const KW_AFTER_BLOCK: [4][]const u8 = ["else", "catch", "finally", "from"];
const KW_ELSE_CATCH_FINALLY: [3][]const u8 = ["else", "catch", "finally"];
const KW_FN_YIELD: [2][]const u8 = ["function", "yield"];

pub struct JsFlags {
    pub mode: JsMode = .BlockStatement,
    pub has_parent: bool = false,
    pub parent_mode: JsMode = .BlockStatement,
    pub parent_indentation_level: isize = 0,
    pub parent_class_start_block: bool = false,
    pub last_token: Token = Token.init(.StartBlock, "", 0, ""),
    pub last_token_idx: i32 = NO_TOKEN,
    pub last_word: []const u8 = "",
    pub declaration_statement: bool = false,
    pub declaration_assignment: bool = false,
    pub multiline_frame: bool = false,
    pub inline_frame: bool = false,
    pub if_block: bool = false,
    pub else_block: bool = false,
    pub class_start_block: bool = false,
    pub do_block: bool = false,
    pub do_while: bool = false,
    pub import_block: bool = false,
    pub in_case_statement: bool = false,
    pub in_case: bool = false,
    pub case_body: bool = false,
    pub case_block: bool = false,
    pub indentation_level: isize = 0,
    pub alignment: usize = 0,
    pub line_indent_level: isize = 0,
    pub start_line_index: usize = 0,
    pub ternary_depth: usize = 0,
}

fn isArrayMode(mode: JsMode): bool {
    return mode == .ArrayLiteral;
}

fn isExpressionMode(mode: JsMode): bool {
    return mode == .Expression or mode == .ForInitializer or mode == .Conditional;
}

fn isReservedWordTok(tok: Token, word: []const u8): bool {
    return tok.token_type == .Reserved and std.mem.eql(u8, tok.text, word);
}

fn isReservedArrayTok(tok: Token, words: []const []const u8): bool {
    return tok.token_type == .Reserved and sliceInList(tok.text, words);
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    for (b of s) {
        if (!isDigit(b)) {
            return false;
        }
    }
    return true;
}

fn splitLinebreaks(allocator: std.mem.Allocator, s: []const u8): std.ArrayList([]const u8)! {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let start: usize = 0;
    while (start < s.len) {
        if (idx := std.mem.indexOfScalarPos(u8, s, start, '\n')) {
            try out.append(allocator, s[start..idx]);
            start = idx + 1;
        } else {
            try out.append(allocator, s[start..]);
            break;
        }
    }
    return out;
}

fn allLinesStartWith(lines: []const []const u8, c: u8): bool {
    for (line of lines) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0 or trimmed[0] != c) {
            return false;
        }
    }
    return true;
}

fn eachLineMatchesIndent(lines: []const []const u8, indent: []const u8): bool {
    for (line of lines) {
        if (line.len > 0 and !std.mem.startsWith(u8, line, indent)) {
            return false;
        }
    }
    return true;
}

enum WordPrefix {
    None,
    Space,
    Newline,
}

pub struct JsBeautifier {
    pub source_text: []const u8,
    pub options: JsOptions,
    pub output: Output = undefined,
    pub output_initialized: bool = false,
    pub tokens: TokenStream = TokenStream.init(),
    pub last_last_text: []const u8 = "",
    pub flags: JsFlags = JsFlags{},
    pub previous_flags: JsFlags = JsFlags{},
    pub has_flags: bool = false,
    pub flag_store: std.ArrayList(JsFlags) = .empty,

    pub static fn init(source_text: []const u8, options: JsOptions): JsBeautifier {
        const opts = options.normalized();
        return JsBeautifier{
            source_text: source_text,
            options: opts,
            flag_store: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.output_initialized) {
            _.output.deinit(allocator);
            _.output_initialized = false;
        }
        _.tokens.deinit(allocator);
        _.flag_store.deinit(allocator);
    }

    fn createFlags(flags_base: JsFlags?, mode: JsMode): JsFlags {
        let next_indent_level: isize = 0;
        let last_tok = Token.init(.StartBlock, "", 0, "");
        let last_tok_idx: i32 = NO_TOKEN;
        let last_w: []const u8 = "";
        let line_ind: isize = 0;
        let has_p = false;
        let p_mode: JsMode = .BlockStatement;
        let p_ind: isize = 0;
        let p_cls = false;

        if (base := flags_base) {
            has_p = true;
            p_mode = base.mode;
            p_ind = base.indentation_level;
            p_cls = base.class_start_block;
            next_indent_level = base.indentation_level;
            if (!_.output.justAddedNewline() and base.line_indent_level > next_indent_level) {
                next_indent_level = base.line_indent_level;
            }
            last_tok = base.last_token;
            last_tok_idx = base.last_token_idx;
            last_w = base.last_word;
            line_ind = base.line_indent_level;
        } else {
            line_ind = next_indent_level;
        }

        return JsFlags{
            mode: mode,
            has_parent: has_p,
            parent_mode: p_mode,
            parent_indentation_level: p_ind,
            parent_class_start_block: p_cls,
            last_token: last_tok,
            last_token_idx: last_tok_idx,
            last_word: last_w,
            indentation_level: next_indent_level,
            alignment: 0,
            line_indent_level: line_ind,
            start_line_index: _.output.getLineNumber(),
            ternary_depth: 0,
        };
    }

    fn removeRedundantIndentation(*_, frame: JsFlags) {
        if (frame.multiline_frame or frame.mode == .ForInitializer or frame.mode == .Conditional) {
            return;
        }
        _.output.removeIndent(frame.start_line_index);
    }

    fn reset(*_, allocator: std.mem.Allocator)! {
        const base_indent = leadingHorizontalWhitespace(_.source_text);
        _.last_last_text = "";
        _.output = try Output.init(allocator, _.options.base, base_indent);
        _.output_initialized = true;
        _.output.raw = _.options.test_output_raw;

        _.flag_store.clearRetainingCapacity();
        _.has_flags = false;
        try _.setMode(allocator, .BlockStatement);

        let tokenizer = JsTokenizer.init(_.source_text, _.options);
        _.tokens = try tokenizer.tokenize(allocator);
    }

    pub fn beautify(*_, allocator: std.mem.Allocator): ([]u8)! {
        if (_.options.base.disabled) {
            return try unsafe { allocator.dupe(u8, _.source_text) };
        }

        try _.reset(allocator);

        let eol = _.options.base.eol;
        if (std.mem.eql(u8, eol, "auto")) {
            eol = "\n";
            if (_.source_text.len > 0 and containsLineBreak(_.source_text)) {
                eol = detectFirstLineBreak(_.source_text);
            }
        }

        let cur_idx = _.tokens.nextIndex();
        while (cur_idx != NO_TOKEN) {
            let current_token = _.tokens.get(cur_idx).?;
            try _.handleToken(allocator, &current_token, cur_idx, false);
            // Persist any token type mutations (e.g. Reserved -> Word)
            if (ptr := _.tokens.getPtr(cur_idx)) {
                ptr.token_type = current_token.token_type;
            }
            _.last_last_text = _.flags.last_token.text;
            _.flags.last_token = current_token;
            _.flags.last_token_idx = cur_idx;

            cur_idx = _.tokens.nextIndex();
        }

        return try _.output.getCode(allocator, eol);
    }

    fn handleToken(*_, allocator: std.mem.Allocator, current_token: *Token, current_idx: i32, preserve_statement_flags: bool)! {
        switch (current_token.token_type) {
            .StartExpr => try _.handleStartExpr(allocator, current_token.*),
            .EndExpr => try _.handleEndExpr(allocator, current_token.*),
            .StartBlock => try _.handleStartBlock(allocator, current_token.*, current_idx),
            .EndBlock => try _.handleEndBlock(allocator, current_token.*),
            .Word, .Reserved => try _.handleWord(allocator, current_token),
            .Semicolon => try _.handleSemicolon(allocator, current_token.*),
            .String => try _.handleString(allocator, current_token.*),
            .Equals => try _.handleEquals(allocator, current_token.*),
            .Operator => try _.handleOperator(allocator, current_token.*),
            .Comma => try _.handleComma(allocator, current_token.*),
            .BlockComment => try _.handleBlockComment(allocator, current_token.*, preserve_statement_flags),
            .Comment => try _.handleComment(allocator, current_token.*, preserve_statement_flags),
            .Dot => try _.handleDot(allocator, current_token.*),
            .Eof => try _.handleEof(allocator, current_token.*),
            else => try _.handleUnknown(allocator, current_token.*, preserve_statement_flags),
        }
    }

    fn handleWhitespaceAndComments(*_, allocator: std.mem.Allocator, current_token: Token, preserve_statement_flags: bool)! {
        let newlines = current_token.newlines;
        const keep_whitespace = _.options.keep_array_indentation and isArrayMode(_.flags.mode);

        if (current_token.hasComments()) {
            const comments = _.tokens.commentsSlice(current_token.comments_start, current_token.comments_len);
            let ci: usize = 0;
            while (ci < comments.len) : (ci += 1) {
                let c_tok = comments[ci];
                try _.handleWhitespaceAndComments(allocator, c_tok, preserve_statement_flags);
                try _.handleToken(allocator, &c_tok, NO_TOKEN, preserve_statement_flags);
            }
        }

        if (keep_whitespace) {
            let i: usize = 0;
            while (i < newlines) : (i += 1) {
                try _.printNewline(allocator, i > 0, preserve_statement_flags);
            }
        } else {
            if (_.options.base.max_preserve_newlines > 0 and newlines > _.options.base.max_preserve_newlines) {
                newlines = _.options.base.max_preserve_newlines;
            }
            if (_.options.base.preserve_newlines and newlines > 1) {
                try _.printNewline(allocator, false, preserve_statement_flags);
                let j: usize = 1;
                while (j < newlines) : (j += 1) {
                    try _.printNewline(allocator, true, preserve_statement_flags);
                }
            }
        }
    }

    fn allowWrapOrPreservedNewline(*_, allocator: std.mem.Allocator, current_token: Token, force_linewrap: bool)! {
        if (_.output.justAddedNewline()) {
            return;
        }
        let should_preserve_or_force = (_.options.base.preserve_newlines and current_token.newlines > 0) or force_linewrap;
        const last_is_pos_op = isPositionableOperator(_.flags.last_token.text);
        const cur_is_pos_op = isPositionableOperator(current_token.text);

        if (last_is_pos_op or cur_is_pos_op) {
            const before_or_preserve = _.options.operator_position == .BeforeNewline or _.options.operator_position == .PreserveNewline;
            const should_print_op_nl = (last_is_pos_op and before_or_preserve) or cur_is_pos_op;
            should_preserve_or_force = should_preserve_or_force and should_print_op_nl;
        }

        if (should_preserve_or_force) {
            try _.printNewline(allocator, false, true);
        } else if (_.options.base.wrap_line_length > 0) {
            if (isReservedArrayTok(_.flags.last_token, &JS_NEWLINE_RESTRICTED_TOKENS)) {
                return;
            }
            _.output.setWrapPoint();
        }
    }

    fn printNewline(*_, allocator: std.mem.Allocator, force_newline: bool, preserve_statement_flags: bool)! {
        if (!preserve_statement_flags) {
            const lt = _.flags.last_token;
            if (!std.mem.eql(u8, lt.text, ";") and
                !std.mem.eql(u8, lt.text, ",") and
                !std.mem.eql(u8, lt.text, "=") and
                (lt.token_type != .Operator or std.mem.eql(u8, lt.text, "--") or std.mem.eql(u8, lt.text, "++"))) {
                const next_tok = _.peekToken(0);
                while (_.flags.mode == .Statement and
                    !(_.flags.if_block and next_tok != null and isReservedWordTok(next_tok.?, "else")) and
                    !_.flags.do_block) {
                    _.restoreMode();
                }
            }
        }
        if (try _.output.addNewLine(allocator, force_newline)) {
            _.flags.multiline_frame = true;
        }
    }

    fn printTokenLineIndentation(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (_.output.justAddedNewline()) {
            if (_.options.keep_array_indentation and
                current_token.newlines > 0 and
                (std.mem.eql(u8, current_token.text, "[") or isArrayMode(_.flags.mode))) {
                _.output.currentLine().setIndent(&_.output.indent_cache, -1, 0);
                try _.output.currentLine().push(allocator, current_token.whitespace_before);
                _.output.space_before_token = false;
            } else if (_.output.setIndent(_.flags.indentation_level, _.flags.alignment)) {
                _.flags.line_indent_level = _.flags.indentation_level;
            }
        }
    }

    fn printToken(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (_.output.raw) {
            try _.output.addRawToken(allocator, current_token);
            return;
        }

        if (_.options.comma_first and current_token.prev_idx != NO_TOKEN and _.output.justAddedNewline()) {
            if (prev_tok := _.tokens.get(current_token.prev_idx)) {
                if (prev_tok.token_type == .Comma) {
                    if (prev_line := _.output.previousLine()) {
                        if (last_it := prev_line.last()) {
                            if (std.mem.eql(u8, last_it, ",")) {
                                const popped = prev_line.pop().?;
                                if (prev_line.isEmpty()) {
                                    try prev_line.push(allocator, popped);
                                    _.output.trim(allocator, true);
                                    * = _.output.currentLine().pop();
                                    _.output.trim(allocator, false);
                                }
                                try _.printTokenLineIndentation(allocator, current_token);
                                try _.output.addToken(allocator, ",");
                                _.output.space_before_token = true;
                            }
                        }
                    }
                }
            }
        }

        try _.printTokenLineIndentation(allocator, current_token);
        _.output.non_breaking_space = true;
        try _.output.addToken(allocator, current_token.text);
        if (_.output.previous_token_wrapped) {
            _.flags.multiline_frame = true;
        }
    }

    fn indent(*_) {
        _.flags.indentation_level += 1;
        * = _.output.setIndent(_.flags.indentation_level, _.flags.alignment);
    }

    fn deindent(*_) {
        if (_.flags.indentation_level > 0 and
            (!_.flags.has_parent or _.flags.indentation_level > _.flags.parent_indentation_level)) {
            _.flags.indentation_level -= 1;
            * = _.output.setIndent(_.flags.indentation_level, _.flags.alignment);
        }
    }

    fn setMode(*_, allocator: std.mem.Allocator, mode: JsMode)! {
        if (_.has_flags) {
            try _.flag_store.append(allocator, _.flags);
            _.previous_flags = _.flags;
        } else {
            _.previous_flags = _.createFlags(null, mode);
        }
        _.flags = _.createFlags(_.previous_flags, mode);
        _.has_flags = true;
        * = _.output.setIndent(_.flags.indentation_level, _.flags.alignment);
    }

    fn restoreMode(*_) {
        if (_.flag_store.items.len > 0) {
            _.previous_flags = _.flags;
            _.flags = _.flag_store.pop().?;
            if (_.previous_flags.mode == .Statement) {
                _.removeRedundantIndentation(_.previous_flags);
            }
            * = _.output.setIndent(_.flags.indentation_level, _.flags.alignment);
        }
    }

    fn peekToken(offset: isize): Token? {
        const idx = _.tokens.peekIndex(offset);
        return _.tokens.get(idx);
    }

    fn startOfObjectProperty(): bool {
        return _.flags.has_parent and _.flags.parent_mode == .ObjectLiteral and _.flags.mode == .Statement and
            ((std.mem.eql(u8, _.flags.last_token.text, ":") and _.flags.ternary_depth == 0) or
            isReservedArrayTok(_.flags.last_token, &KW_GET_SET));
    }

    fn startOfStatement(*_, allocator: std.mem.Allocator, current_token: Token): bool! {
        let start = false;
        const decl_kw: [3][]const u8 = ["var", "let", "const"];
        const get_set: [2][]const u8 = ["get", "set"];

        start = start or (isReservedArrayTok(_.flags.last_token, &decl_kw) and current_token.token_type == .Word);
        start = start or isReservedWordTok(_.flags.last_token, "do");
        start = start or (!(_.flags.has_parent and _.flags.parent_mode == .ObjectLiteral and _.flags.mode == .Statement) and
            isReservedArrayTok(_.flags.last_token, &JS_NEWLINE_RESTRICTED_TOKENS) and current_token.newlines == 0);
        start = start or (isReservedWordTok(_.flags.last_token, "else") and
            !(isReservedWordTok(current_token, "if") and !current_token.hasComments()));
        start = start or (_.flags.last_token.token_type == .EndExpr and
            (_.previous_flags.mode == .ForInitializer or _.previous_flags.mode == .Conditional));
        start = start or (_.flags.last_token.token_type == .Word and _.flags.mode == .BlockStatement and
            !_.flags.in_case and
            !(std.mem.eql(u8, current_token.text, "--") or std.mem.eql(u8, current_token.text, "++")) and
            !std.mem.eql(u8, _.last_last_text, "function") and
            current_token.token_type != .Word and current_token.token_type != .Reserved);
        start = start or (_.flags.mode == .ObjectLiteral and
            ((std.mem.eql(u8, _.flags.last_token.text, ":") and _.flags.ternary_depth == 0) or
            isReservedArrayTok(_.flags.last_token, &get_set)));

        if (start) {
            try _.setMode(allocator, .Statement);
            _.indent();
            try _.handleWhitespaceAndComments(allocator, current_token, true);
            if (!_.startOfObjectProperty()) {
                const force_kw: [4][]const u8 = ["do", "for", "if", "while"];
                try _.allowWrapOrPreservedNewline(allocator, current_token, isReservedArrayTok(current_token, &force_kw));
            }
            return true;
        }
        return false;
    }

    fn handleStartExpr(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (!try _.startOfStatement(allocator, current_token)) {
            try _.handleWhitespaceAndComments(allocator, current_token, false);
        }

        let next_mode: JsMode = .Expression;
        if (std.mem.eql(u8, current_token.text, "[")) {
            if (_.flags.last_token.token_type == .Word or std.mem.eql(u8, _.flags.last_token.text, ")")) {
                if (_.flags.last_token.token_type == .Reserved and isLineStarter(_.flags.last_token.text)) {
                    _.output.space_before_token = true;
                }
                try _.printToken(allocator, current_token);
                try _.setMode(allocator, next_mode);
                _.indent();
                if (_.options.space_in_paren) {
                    _.output.space_before_token = true;
                }
                return;
            }

            next_mode = .ArrayLiteral;
            if (isArrayMode(_.flags.mode)) {
                if (std.mem.eql(u8, _.flags.last_token.text, "[") or
                    (std.mem.eql(u8, _.flags.last_token.text, ",") and
                    (std.mem.eql(u8, _.last_last_text, "]") or std.mem.eql(u8, _.last_last_text, "}")))) {
                    if (!_.options.keep_array_indentation) {
                        try _.printNewline(allocator, false, false);
                    }
                }
            }

            const lt_t = _.flags.last_token.token_type;
            if (lt_t != .StartExpr and lt_t != .EndExpr and lt_t != .Word and lt_t != .Operator and lt_t != .Dot) {
                _.output.space_before_token = true;
            }
        } else {
            if (_.flags.last_token.token_type == .Reserved) {
                if (std.mem.eql(u8, _.flags.last_token.text, "for")) {
                    _.output.space_before_token = _.options.space_before_conditional;
                    next_mode = .ForInitializer;
                } else if (std.mem.eql(u8, _.flags.last_token.text, "if") or
                    std.mem.eql(u8, _.flags.last_token.text, "while") or
                    std.mem.eql(u8, _.flags.last_token.text, "switch")) {
                    _.output.space_before_token = _.options.space_before_conditional;
                    next_mode = .Conditional;
                } else if (std.mem.eql(u8, _.flags.last_word, "await") or std.mem.eql(u8, _.flags.last_word, "async")) {
                    _.output.space_before_token = true;
                } else if (std.mem.eql(u8, _.flags.last_token.text, "import") and current_token.whitespace_before.len == 0) {
                    _.output.space_before_token = false;
                } else if (isLineStarter(_.flags.last_token.text) or std.mem.eql(u8, _.flags.last_token.text, "catch")) {
                    _.output.space_before_token = true;
                }
            } else if (_.flags.last_token.token_type == .Equals or _.flags.last_token.token_type == .Operator) {
                if (!_.startOfObjectProperty()) {
                    try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                }
            } else if (_.flags.last_token.token_type == .Word) {
                _.output.space_before_token = false;
                if (_.options.space_after_named_function) {
                    if (peek_back_two := _.peekToken(-3)) {
                        const peek_back_three = _.peekToken(-4);
                        const af_kw: [2][]const u8 = ["async", "function"];
                        if (isReservedArrayTok(peek_back_two, &af_kw) or
                            (std.mem.eql(u8, peek_back_two.text, "*") and peek_back_three != null and isReservedArrayTok(peek_back_three.?, &af_kw))) {
                            _.output.space_before_token = true;
                        } else if (_.flags.mode == .ObjectLiteral) {
                            if ((std.mem.eql(u8, peek_back_two.text, "{") or std.mem.eql(u8, peek_back_two.text, ",")) or
                                (std.mem.eql(u8, peek_back_two.text, "*") and peek_back_three != null and
                                (std.mem.eql(u8, peek_back_three.?.text, "{") or std.mem.eql(u8, peek_back_three.?.text, ",")))) {
                                _.output.space_before_token = true;
                            }
                        } else if (_.flags.has_parent and _.flags.parent_class_start_block) {
                            _.output.space_before_token = true;
                        }
                    }
                }
            } else {
                try _.allowWrapOrPreservedNewline(allocator, current_token, false);
            }

            if ((_.flags.last_token.token_type == .Reserved and
                (std.mem.eql(u8, _.flags.last_word, "function") or std.mem.eql(u8, _.flags.last_word, "typeof"))) or
                (std.mem.eql(u8, _.flags.last_token.text, "*") and
                (std.mem.eql(u8, _.last_last_text, "function") or std.mem.eql(u8, _.last_last_text, "yield") or
                (_.flags.mode == .ObjectLiteral and (std.mem.eql(u8, _.last_last_text, "{") or std.mem.eql(u8, _.last_last_text, ",")))))) {
                _.output.space_before_token = _.options.space_after_anon_function;
            }
        }

        const lt = _.flags.last_token;
        if (std.mem.eql(u8, lt.text, ";") or lt.token_type == .StartBlock) {
            try _.printNewline(allocator, false, false);
        } else if (lt.token_type == .EndExpr or lt.token_type == .StartExpr or lt.token_type == .EndBlock or
            std.mem.eql(u8, lt.text, ".") or lt.token_type == .Comma) {
            try _.allowWrapOrPreservedNewline(allocator, current_token, current_token.newlines > 0);
        }

        try _.printToken(allocator, current_token);
        try _.setMode(allocator, next_mode);
        if (_.options.space_in_paren) {
            _.output.space_before_token = true;
        }
        _.indent();
    }

    fn handleEndExpr(*_, allocator: std.mem.Allocator, current_token: Token)! {
        while (_.flags.mode == .Statement) {
            _.restoreMode();
        }
        try _.handleWhitespaceAndComments(allocator, current_token, false);

        if (_.flags.multiline_frame) {
            const force_arr_nl = std.mem.eql(u8, current_token.text, "]") and isArrayMode(_.flags.mode) and !_.options.keep_array_indentation;
            try _.allowWrapOrPreservedNewline(allocator, current_token, force_arr_nl);
        }

        if (_.options.space_in_paren) {
            if (_.flags.last_token.token_type == .StartExpr and !_.options.space_in_empty_paren) {
                _.output.trim(allocator, false);
                _.output.space_before_token = false;
            } else {
                _.output.space_before_token = true;
            }
        }

        _.deindent();
        try _.printToken(allocator, current_token);
        _.restoreMode();
        _.removeRedundantIndentation(_.previous_flags);

        if (_.flags.do_while and _.previous_flags.mode == .Conditional) {
            _.previous_flags.mode = .Expression;
            _.flags.do_block = false;
            _.flags.do_while = false;
        }
    }

    fn handleStartBlock(*_, allocator: std.mem.Allocator, current_token: Token, current_idx: i32)! {
        try _.handleWhitespaceAndComments(allocator, current_token, false);

        const next_token = _.peekToken(0);
        const second_token = _.peekToken(1);

        if (std.mem.eql(u8, _.flags.last_word, "switch") and _.flags.last_token.token_type == .EndExpr) {
            try _.setMode(allocator, .BlockStatement);
            _.flags.in_case_statement = true;
        } else if (_.flags.case_body) {
            try _.setMode(allocator, .BlockStatement);
        } else if (next_token != null and second_token != null and
            (((std.mem.eql(u8, second_token.?.text, ":") or std.mem.eql(u8, second_token.?.text, ",")) and
            (next_token.?.token_type == .String or next_token.?.token_type == .Word or next_token.?.token_type == .Reserved)) or
            ((std.mem.eql(u8, next_token.?.text, "get") or std.mem.eql(u8, next_token.?.text, "set") or std.mem.eql(u8, next_token.?.text, "...")) and
            (second_token.?.token_type == .Word or second_token.?.token_type == .Reserved)))) {
            if ((std.mem.eql(u8, _.last_last_text, "class") or std.mem.eql(u8, _.last_last_text, "interface")) and
                !(std.mem.eql(u8, second_token.?.text, ":") or std.mem.eql(u8, second_token.?.text, ","))) {
                try _.setMode(allocator, .BlockStatement);
            } else {
                try _.setMode(allocator, .ObjectLiteral);
            }
        } else if (_.flags.last_token.token_type == .Operator and std.mem.eql(u8, _.flags.last_token.text, "=>")) {
            try _.setMode(allocator, .BlockStatement);
        } else if (_.flags.last_token.token_type == .Equals or _.flags.last_token.token_type == .StartExpr or
            _.flags.last_token.token_type == .Comma or _.flags.last_token.token_type == .Operator or
            isReservedArrayTok(_.flags.last_token, &KW_OBJ_LIT_PREFIX)) {
            try _.setMode(allocator, .ObjectLiteral);
        } else {
            try _.setMode(allocator, .BlockStatement);
        }

        if (_.flags.last_token.prev_idx != NO_TOKEN) {
            if (lt_prev := _.tokens.get(_.flags.last_token.prev_idx)) {
                if (isReservedArrayTok(lt_prev, &KW_CLASS_EXTENDS)) {
                    _.flags.class_start_block = true;
                }
            }
        }

        const empty_braces = next_token != null and !next_token.?.hasComments() and std.mem.eql(u8, next_token.?.text, "}");
        const empty_anon_fn = empty_braces and std.mem.eql(u8, _.flags.last_word, "function") and _.flags.last_token.token_type == .EndExpr;

        if (_.options.brace_preserve_inline) {
            let offset: isize = 0;
            _.flags.inline_frame = true;
            while (true) {
                const chk = _.peekToken(offset);
                if (chk == null) {
                    break;
                }
                const ct = chk.?;
                if (ct.newlines > 0) {
                    _.flags.inline_frame = false;
                    break;
                }
                if (ct.token_type == .Eof or (ct.token_type == .EndBlock and ct.opened_idx == current_idx)) {
                    break;
                }
                offset += 1;
            }
        }

        if ((_.options.brace_style == .Expand or (_.options.brace_style == .None and current_token.newlines > 0)) and !_.flags.inline_frame) {
            if (_.flags.last_token.token_type != .Operator and
                (empty_anon_fn or
                _.flags.last_token.token_type == .Equals or
                (isReservedArrayTok(_.flags.last_token, &JS_SPECIAL_WORDS) and !std.mem.eql(u8, _.flags.last_token.text, "else")))) {
                _.output.space_before_token = true;
            } else {
                try _.printNewline(allocator, false, true);
            }
        } else {
            if (isArrayMode(_.previous_flags.mode) and
                (_.flags.last_token.token_type == .StartExpr or _.flags.last_token.token_type == .Comma)) {
                if (_.flags.last_token.token_type == .Comma or _.options.space_in_paren) {
                    _.output.space_before_token = true;
                }
                if (_.flags.last_token.token_type == .Comma or
                    (_.flags.last_token.token_type == .StartExpr and _.flags.inline_frame)) {
                    try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                    _.previous_flags.multiline_frame = _.previous_flags.multiline_frame or _.flags.multiline_frame;
                    _.flags.multiline_frame = false;
                }
            }
            if (_.flags.last_token.token_type != .Operator and _.flags.last_token.token_type != .StartExpr) {
                if ((_.flags.last_token.token_type == .StartBlock or _.flags.last_token.token_type == .Semicolon) and !_.flags.inline_frame) {
                    try _.printNewline(allocator, false, false);
                } else {
                    _.output.space_before_token = true;
                }
            }
        }

        try _.printToken(allocator, current_token);
        _.indent();

        if (!empty_braces and !(_.options.brace_preserve_inline and _.flags.inline_frame)) {
            try _.printNewline(allocator, false, false);
        }
    }

    fn handleEndBlock(*_, allocator: std.mem.Allocator, current_token: Token)! {
        try _.handleWhitespaceAndComments(allocator, current_token, false);

        while (_.flags.mode == .Statement) {
            _.restoreMode();
        }

        const empty_braces = _.flags.last_token.token_type == .StartBlock;
        if (_.flags.inline_frame and !empty_braces) {
            _.output.space_before_token = true;
        } else if (_.options.brace_style == .Expand) {
            if (!empty_braces) {
                try _.printNewline(allocator, false, false);
            }
        } else {
            if (!empty_braces) {
                if (isArrayMode(_.flags.mode) and _.options.keep_array_indentation) {
                    _.options.keep_array_indentation = false;
                    try _.printNewline(allocator, false, false);
                    _.options.keep_array_indentation = true;
                } else {
                    try _.printNewline(allocator, false, false);
                }
            }
        }
        _.restoreMode();
        try _.printToken(allocator, current_token);
    }

    fn handleWord(*_, allocator: std.mem.Allocator, current_token: *Token)! {
        if (current_token.token_type == .Reserved) {
            if ((std.mem.eql(u8, current_token.text, "set") or std.mem.eql(u8, current_token.text, "get")) and _.flags.mode != .ObjectLiteral) {
                current_token.token_type = .Word;
            } else if (std.mem.eql(u8, current_token.text, "import")) {
                if (nt := _.peekToken(0)) {
                    if (std.mem.eql(u8, nt.text, "(") or std.mem.eql(u8, nt.text, ".")) {
                        current_token.token_type = .Word;
                    }
                }
            } else if ((std.mem.eql(u8, current_token.text, "as") or std.mem.eql(u8, current_token.text, "from")) and !_.flags.import_block) {
                current_token.token_type = .Word;
            } else if (_.flags.mode == .ObjectLiteral) {
                if (nt := _.peekToken(0)) {
                    if (std.mem.eql(u8, nt.text, ":")) {
                        current_token.token_type = .Word;
                    }
                }
            }
        }

        if (try _.startOfStatement(allocator, current_token.*)) {
            if (isReservedArrayTok(_.flags.last_token, &KW_VAR_LET_CONST) and current_token.token_type == .Word) {
                _.flags.declaration_statement = true;
            }
        } else if (current_token.newlines > 0 and !isExpressionMode(_.flags.mode) and
            (_.flags.last_token.token_type != .Operator or std.mem.eql(u8, _.flags.last_token.text, "--") or std.mem.eql(u8, _.flags.last_token.text, "++")) and
            _.flags.last_token.token_type != .Equals and
            (_.options.base.preserve_newlines or !isReservedArrayTok(_.flags.last_token, &KW_DECL_ACCESSOR))) {
            try _.handleWhitespaceAndComments(allocator, current_token.*, false);
            try _.printNewline(allocator, false, false);
        } else {
            try _.handleWhitespaceAndComments(allocator, current_token.*, false);
        }

        if (_.flags.do_block and !_.flags.do_while) {
            if (isReservedWordTok(current_token.*, "while")) {
                _.output.space_before_token = true;
                try _.printToken(allocator, current_token.*);
                _.output.space_before_token = true;
                _.flags.do_while = true;
                return;
            } else {
                try _.printNewline(allocator, false, false);
                _.flags.do_block = false;
            }
        }

        if (_.flags.if_block) {
            if (!_.flags.else_block and isReservedWordTok(current_token.*, "else")) {
                _.flags.else_block = true;
            } else {
                while (_.flags.mode == .Statement) {
                    _.restoreMode();
                }
                _.flags.if_block = false;
                _.flags.else_block = false;
            }
        }

        if (_.flags.in_case_statement and isReservedArrayTok(current_token.*, &KW_CASE_DEFAULT)) {
            try _.printNewline(allocator, false, false);
            if (!_.flags.case_block and (_.flags.case_body or _.options.jslint_happy)) {
                _.deindent();
            }
            _.flags.case_body = false;
            try _.printToken(allocator, current_token.*);
            _.flags.in_case = true;
            return;
        }

        if (_.flags.last_token.token_type == .Comma or _.flags.last_token.token_type == .StartExpr or
            _.flags.last_token.token_type == .Equals or _.flags.last_token.token_type == .Operator) {
            const is_signed_obj_prop = (std.mem.eql(u8, _.flags.last_token.text, "+") or std.mem.eql(u8, _.flags.last_token.text, "-")) and
                std.mem.eql(u8, _.last_last_text, ":") and _.flags.has_parent and _.flags.parent_mode == .ObjectLiteral;
            if (!_.startOfObjectProperty() and !is_signed_obj_prop) {
                try _.allowWrapOrPreservedNewline(allocator, current_token.*, false);
            }
        }

        if (isReservedWordTok(current_token.*, "function")) {
            const lt_txt = _.flags.last_token.text;
            const no_blank_before = std.mem.eql(u8, lt_txt, "(") or std.mem.eql(u8, lt_txt, "[") or
                std.mem.eql(u8, lt_txt, "{") or std.mem.eql(u8, lt_txt, ":") or
                std.mem.eql(u8, lt_txt, "=") or std.mem.eql(u8, lt_txt, ",") or
                _.flags.last_token.token_type == .Operator;
            if ((std.mem.eql(u8, lt_txt, "}") or std.mem.eql(u8, lt_txt, ";")) or
                (_.output.justAddedNewline() and !no_blank_before)) {
                if (!_.output.justAddedBlankline() and !current_token.hasComments()) {
                    try _.printNewline(allocator, false, false);
                    try _.printNewline(allocator, true, false);
                }
            }
            if (_.flags.last_token.token_type == .Reserved or _.flags.last_token.token_type == .Word) {
                if (isReservedArrayTok(_.flags.last_token, &KW_FN_PREFIX) or
                    isReservedArrayTok(_.flags.last_token, &JS_NEWLINE_RESTRICTED_TOKENS)) {
                    _.output.space_before_token = true;
                } else if (isReservedWordTok(_.flags.last_token, "default") and std.mem.eql(u8, _.last_last_text, "export")) {
                    _.output.space_before_token = true;
                } else if (std.mem.eql(u8, _.flags.last_token.text, "declare")) {
                    _.output.space_before_token = true;
                } else {
                    try _.printNewline(allocator, false, false);
                }
            } else if (_.flags.last_token.token_type == .Operator or std.mem.eql(u8, _.flags.last_token.text, "=")) {
                _.output.space_before_token = true;
            } else if (!_.flags.multiline_frame and (isExpressionMode(_.flags.mode) or isArrayMode(_.flags.mode))) {
                // (function
            } else {
                try _.printNewline(allocator, false, false);
            }
            try _.printToken(allocator, current_token.*);
            _.flags.last_word = current_token.text;
            return;
        }

        let prefix: WordPrefix = .None;
        if (_.flags.last_token.token_type == .EndBlock) {
            if (_.previous_flags.inline_frame) {
                prefix = .Space;
            } else if (!isReservedArrayTok(current_token.*, &KW_AFTER_BLOCK)) {
                prefix = .Newline;
            } else {
                if (_.options.brace_style == .Expand or _.options.brace_style == .EndExpand or
                    (_.options.brace_style == .None and current_token.newlines > 0)) {
                    prefix = .Newline;
                } else {
                    prefix = .Space;
                    _.output.space_before_token = true;
                }
            }
        } else if (_.flags.last_token.token_type == .Semicolon and _.flags.mode == .BlockStatement) {
            prefix = .Newline;
        } else if (_.flags.last_token.token_type == .Semicolon and isExpressionMode(_.flags.mode)) {
            prefix = .Space;
        } else if (_.flags.last_token.token_type == .String) {
            prefix = .Newline;
        } else if (_.flags.last_token.token_type == .Reserved or _.flags.last_token.token_type == .Word or
            (std.mem.eql(u8, _.flags.last_token.text, "*") and
            (std.mem.eql(u8, _.last_last_text, "function") or std.mem.eql(u8, _.last_last_text, "yield") or
            (_.flags.mode == .ObjectLiteral and (std.mem.eql(u8, _.last_last_text, "{") or std.mem.eql(u8, _.last_last_text, ",")))))) {
            prefix = .Space;
        } else if (_.flags.last_token.token_type == .StartBlock) {
            prefix = if (_.flags.inline_frame) .Space else .Newline;
        } else if (_.flags.last_token.token_type == .EndExpr) {
            _.output.space_before_token = true;
            prefix = .Newline;
        }

        if (current_token.token_type == .Reserved and isLineStarter(current_token.text) and !std.mem.eql(u8, _.flags.last_token.text, ")")) {
            if (_.flags.inline_frame or std.mem.eql(u8, _.flags.last_token.text, "else") or std.mem.eql(u8, _.flags.last_token.text, "export")) {
                prefix = .Space;
            } else {
                prefix = .Newline;
            }
        }

        if (isReservedArrayTok(current_token.*, &KW_ELSE_CATCH_FINALLY)) {
            if ((!(_.flags.last_token.token_type == .EndBlock and _.previous_flags.mode == .BlockStatement) or
                _.options.brace_style == .Expand or _.options.brace_style == .EndExpand or
                (_.options.brace_style == .None and current_token.newlines > 0)) and !_.flags.inline_frame) {
                try _.printNewline(allocator, false, false);
            } else {
                _.output.trim(allocator, true);
                const last_item = _.output.currentLine().last() ?? "";
                if (!std.mem.eql(u8, last_item, "}")) {
                    try _.printNewline(allocator, false, false);
                }
                _.output.space_before_token = true;
            }
        } else if (prefix == .Newline) {
            if (isReservedArrayTok(_.flags.last_token, &JS_SPECIAL_WORDS)) {
                _.output.space_before_token = true;
            } else if (std.mem.eql(u8, _.flags.last_token.text, "declare") and
                isReservedArrayTok(current_token.*, &KW_VAR_LET_CONST)) {
                _.output.space_before_token = true;
            } else if (_.flags.last_token.token_type != .EndExpr) {
                if ((_.flags.last_token.token_type != .StartExpr or !isReservedArrayTok(current_token.*, &KW_VAR_LET_CONST)) and
                    !std.mem.eql(u8, _.flags.last_token.text, ":")) {
                    let prev_is_else = false;
                    if (current_token.prev_idx != NO_TOKEN) {
                        if (pt := _.tokens.get(current_token.prev_idx)) {
                            prev_is_else = isReservedWordTok(pt, "else");
                        }
                    }
                    if (isReservedWordTok(current_token.*, "if") and prev_is_else) {
                        _.output.space_before_token = true;
                    } else {
                        try _.printNewline(allocator, false, false);
                    }
                }
            } else if (current_token.token_type == .Reserved and isLineStarter(current_token.text) and !std.mem.eql(u8, _.flags.last_token.text, ")")) {
                try _.printNewline(allocator, false, false);
            }
        } else if (_.flags.multiline_frame and isArrayMode(_.flags.mode) and
            std.mem.eql(u8, _.flags.last_token.text, ",") and std.mem.eql(u8, _.last_last_text, "}")) {
            try _.printNewline(allocator, false, false);
        } else if (prefix == .Space) {
            _.output.space_before_token = true;
        }

        if (current_token.prev_idx != NO_TOKEN) {
            if (pt := _.tokens.get(current_token.prev_idx)) {
                if (pt.token_type == .Word or pt.token_type == .Reserved) {
                    _.output.space_before_token = true;
                }
            }
        }

        try _.printToken(allocator, current_token.*);
        _.flags.last_word = current_token.text;

        if (current_token.token_type == .Reserved) {
            if (std.mem.eql(u8, current_token.text, "do")) {
                _.flags.do_block = true;
            } else if (std.mem.eql(u8, current_token.text, "if")) {
                _.flags.if_block = true;
            } else if (std.mem.eql(u8, current_token.text, "import")) {
                _.flags.import_block = true;
            } else if (_.flags.import_block and std.mem.eql(u8, current_token.text, "from")) {
                _.flags.import_block = false;
            }
        }
    }

    fn handleSemicolon(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (try _.startOfStatement(allocator, current_token)) {
            _.output.space_before_token = false;
        } else {
            try _.handleWhitespaceAndComments(allocator, current_token, false);
        }

        const next_token = _.peekToken(0);
        while (_.flags.mode == .Statement and
            !(_.flags.if_block and next_token != null and isReservedWordTok(next_token.?, "else")) and
            !_.flags.do_block) {
            _.restoreMode();
        }

        if (_.flags.import_block) {
            _.flags.import_block = false;
        }
        try _.printToken(allocator, current_token);
    }

    fn handleString(*_, allocator: std.mem.Allocator, current_token: Token)! {
        const is_backtick = current_token.text.len > 0 and current_token.text[0] == '`';
        let prev_text: []const u8 = "";
        if (current_token.prev_idx != NO_TOKEN) {
            if (pt := _.tokens.get(current_token.prev_idx)) {
                prev_text = pt.text;
            }
        }

        if (is_backtick and current_token.newlines == 0 and current_token.whitespace_before.len == 0 and
            (std.mem.eql(u8, prev_text, ")") or _.flags.last_token.token_type == .Word)) {
            // Tagged template literal: keep attached
        } else if (try _.startOfStatement(allocator, current_token)) {
            _.output.space_before_token = true;
        } else {
            try _.handleWhitespaceAndComments(allocator, current_token, false);
            if (_.flags.last_token.token_type == .Reserved or _.flags.last_token.token_type == .Word or _.flags.inline_frame) {
                _.output.space_before_token = true;
            } else if (_.flags.last_token.token_type == .Comma or _.flags.last_token.token_type == .StartExpr or
                _.flags.last_token.token_type == .Equals or _.flags.last_token.token_type == .Operator) {
                if (!_.startOfObjectProperty()) {
                    try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                }
            } else if (is_backtick and _.flags.last_token.token_type == .EndExpr and
                (std.mem.eql(u8, prev_text, "]") or std.mem.eql(u8, prev_text, ")")) and current_token.newlines == 0) {
                _.output.space_before_token = true;
            } else {
                try _.printNewline(allocator, false, false);
            }
        }
        try _.printToken(allocator, current_token);
    }

    fn handleEquals(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (!try _.startOfStatement(allocator, current_token)) {
            try _.handleWhitespaceAndComments(allocator, current_token, false);
        }
        if (_.flags.declaration_statement) {
            _.flags.declaration_assignment = true;
        }
        _.output.space_before_token = true;
        try _.printToken(allocator, current_token);
        _.output.space_before_token = true;
    }

    fn handleComma(*_, allocator: std.mem.Allocator, current_token: Token)! {
        try _.handleWhitespaceAndComments(allocator, current_token, true);
        try _.printToken(allocator, current_token);
        _.output.space_before_token = true;

        if (_.flags.declaration_statement) {
            if (_.flags.has_parent and isExpressionMode(_.flags.parent_mode)) {
                _.flags.declaration_assignment = false;
            }
            if (_.flags.declaration_assignment) {
                _.flags.declaration_assignment = false;
                try _.printNewline(allocator, false, true);
            } else if (_.options.comma_first) {
                try _.allowWrapOrPreservedNewline(allocator, current_token, false);
            }
        } else if (_.flags.mode == .ObjectLiteral or
            (_.flags.mode == .Statement and _.flags.has_parent and _.flags.parent_mode == .ObjectLiteral)) {
            if (_.flags.mode == .Statement) {
                _.restoreMode();
            }
            if (!_.flags.inline_frame) {
                try _.printNewline(allocator, false, false);
            }
        } else if (_.options.comma_first) {
            try _.allowWrapOrPreservedNewline(allocator, current_token, false);
        }
    }

    fn handleOperator(*_, allocator: std.mem.Allocator, current_token: Token)! {
        const lt = _.flags.last_token;
        const is_gen_star = std.mem.eql(u8, current_token.text, "*") and
            (isReservedArrayTok(lt, &KW_FN_YIELD) or
            lt.token_type == .StartBlock or lt.token_type == .Comma or
            lt.token_type == .EndBlock or lt.token_type == .Semicolon);

        const is_unary = (std.mem.eql(u8, current_token.text, "-") or std.mem.eql(u8, current_token.text, "+")) and
            (lt.token_type == .StartBlock or lt.token_type == .StartExpr or lt.token_type == .Equals or
            lt.token_type == .Operator or isLineStarter(lt.text) or std.mem.eql(u8, lt.text, ","));

        if (!try _.startOfStatement(allocator, current_token)) {
            try _.handleWhitespaceAndComments(allocator, current_token, !is_gen_star);
        }

        if (std.mem.eql(u8, current_token.text, "*") and lt.token_type == .Dot) {
            try _.printToken(allocator, current_token);
            return;
        }
        if (std.mem.eql(u8, current_token.text, "::")) {
            try _.printToken(allocator, current_token);
            return;
        }
        if ((std.mem.eql(u8, current_token.text, "-") or std.mem.eql(u8, current_token.text, "+")) and _.startOfObjectProperty()) {
            try _.printToken(allocator, current_token);
            return;
        }

        if (lt.token_type == .Operator and
            (_.options.operator_position == .BeforeNewline or _.options.operator_position == .PreserveNewline)) {
            try _.allowWrapOrPreservedNewline(allocator, current_token, false);
        }

        if (std.mem.eql(u8, current_token.text, ":") and _.flags.in_case) {
            try _.printToken(allocator, current_token);
            _.flags.in_case = false;
            _.flags.case_body = true;
            const next_tok = _.peekToken(0);
            if (next_tok == null or next_tok.?.token_type != .StartBlock) {
                _.indent();
                try _.printNewline(allocator, false, false);
                _.flags.case_block = false;
            } else {
                _.flags.case_block = true;
                _.output.space_before_token = true;
            }
            return;
        }

        let space_before = true;
        let space_after = true;
        let in_ternary = false;
        if (std.mem.eql(u8, current_token.text, ":")) {
            if (_.flags.ternary_depth == 0) {
                space_before = false;
            } else {
                _.flags.ternary_depth -= 1;
                in_ternary = true;
            }
        } else if (std.mem.eql(u8, current_token.text, "?")) {
            _.flags.ternary_depth += 1;
        }

        if (!is_unary and !is_gen_star and _.options.base.preserve_newlines and isPositionableOperator(current_token.text)) {
            const is_colon = std.mem.eql(u8, current_token.text, ":");
            const is_ternary_colon = is_colon and in_ternary;
            const is_other_colon = is_colon and !in_ternary;

            switch (_.options.operator_position) {
                .BeforeNewline => {
                    _.output.space_before_token = !is_other_colon;
                    try _.printToken(allocator, current_token);
                    if (!is_colon or is_ternary_colon) {
                        try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                    }
                    _.output.space_before_token = true;
                    return;
                },
                .AfterNewline => {
                    _.output.space_before_token = true;
                    if (!is_colon or is_ternary_colon) {
                        const nt = _.peekToken(0);
                        if (nt != null and nt.?.newlines > 0) {
                            try _.printNewline(allocator, false, true);
                        } else {
                            try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                        }
                    } else {
                        _.output.space_before_token = false;
                    }
                    try _.printToken(allocator, current_token);
                    _.output.space_before_token = true;
                    return;
                },
                .PreserveNewline => {
                    if (!is_other_colon) {
                        try _.allowWrapOrPreservedNewline(allocator, current_token, false);
                    }
                    space_before = !(_.output.justAddedNewline() or is_other_colon);
                    _.output.space_before_token = space_before;
                    try _.printToken(allocator, current_token);
                    _.output.space_before_token = true;
                    return;
                },
            }
        }

        if (is_gen_star) {
            try _.allowWrapOrPreservedNewline(allocator, current_token, false);
            space_before = false;
            const nt = _.peekToken(0);
            space_after = nt != null and (nt.?.token_type == .Word or nt.?.token_type == .Reserved);
        } else if (std.mem.eql(u8, current_token.text, "...")) {
            try _.allowWrapOrPreservedNewline(allocator, current_token, false);
            space_before = lt.token_type == .StartBlock;
            space_after = false;
        } else if (std.mem.eql(u8, current_token.text, "--") or std.mem.eql(u8, current_token.text, "++") or
            std.mem.eql(u8, current_token.text, "!") or std.mem.eql(u8, current_token.text, "~") or is_unary) {
            if (lt.token_type == .Comma or lt.token_type == .StartExpr) {
                try _.allowWrapOrPreservedNewline(allocator, current_token, false);
            }
            space_before = false;
            space_after = false;

            if (current_token.newlines > 0 and
                (std.mem.eql(u8, current_token.text, "--") or std.mem.eql(u8, current_token.text, "++") or std.mem.eql(u8, current_token.text, "~"))) {
                const new_line_needed = isReservedArrayTok(lt, &JS_SPECIAL_WORDS) and current_token.newlines > 0;
                if (new_line_needed and (_.previous_flags.if_block or _.previous_flags.else_block)) {
                    _.restoreMode();
                }
                try _.printNewline(allocator, new_line_needed, true);
            }

            if (std.mem.eql(u8, lt.text, ";") and isExpressionMode(_.flags.mode)) {
                space_before = true;
            }

            if (lt.token_type == .Reserved) {
                space_before = true;
            } else if (lt.token_type == .EndExpr) {
                space_before = !(std.mem.eql(u8, lt.text, "]") and
                    (std.mem.eql(u8, current_token.text, "--") or std.mem.eql(u8, current_token.text, "++")));
            } else if (lt.token_type == .Operator) {
                const cur_pm = std.mem.eql(u8, current_token.text, "--") or std.mem.eql(u8, current_token.text, "-") or
                    std.mem.eql(u8, current_token.text, "++") or std.mem.eql(u8, current_token.text, "+");
                const lt_pm = std.mem.eql(u8, lt.text, "--") or std.mem.eql(u8, lt.text, "-") or
                    std.mem.eql(u8, lt.text, "++") or std.mem.eql(u8, lt.text, "+");
                space_before = cur_pm and lt_pm;
                if ((std.mem.eql(u8, current_token.text, "+") or std.mem.eql(u8, current_token.text, "-")) and
                    (std.mem.eql(u8, lt.text, "--") or std.mem.eql(u8, lt.text, "++"))) {
                    space_after = true;
                }
            }

            if (((_.flags.mode == .BlockStatement and !_.flags.inline_frame) or _.flags.mode == .Statement) and
                (std.mem.eql(u8, lt.text, "{") or std.mem.eql(u8, lt.text, ";"))) {
                try _.printNewline(allocator, false, false);
            }
        }

        _.output.space_before_token = _.output.space_before_token or space_before;
        try _.printToken(allocator, current_token);
        _.output.space_before_token = space_after;
    }

    fn handleBlockComment(*_, allocator: std.mem.Allocator, current_token: Token, preserve_statement_flags: bool)! {
        if (_.output.raw) {
            try _.output.addRawToken(allocator, current_token);
            if (current_token.directives.has_directives and std.mem.eql(u8, current_token.directives.preserve, "end")) {
                _.output.raw = _.options.test_output_raw;
            }
            return;
        }

        if (current_token.directives.has_directives) {
            try _.printNewline(allocator, false, preserve_statement_flags);
            try _.printToken(allocator, current_token);
            if (std.mem.eql(u8, current_token.directives.preserve, "start")) {
                _.output.raw = true;
            }
            try _.printNewline(allocator, false, true);
            return;
        }

        if (!containsLineBreak(current_token.text) and current_token.newlines == 0) {
            _.output.space_before_token = true;
            try _.printToken(allocator, current_token);
            _.output.space_before_token = true;
            return;
        }
        try _.printBlockComment(allocator, current_token, preserve_statement_flags);
    }

    fn printBlockComment(*_, allocator: std.mem.Allocator, current_token: Token, preserve_statement_flags: bool)! {
        const norm = try normalizeAllLineBreaks(allocator, current_token.text);
        const owned_norm = try _.output.ownSlice(allocator, norm);
        let lines = try splitLinebreaks(allocator, owned_norm);
        defer lines.deinit(allocator);

        if (lines.items.len == 0) {
            return;
        }

        try _.printNewline(allocator, false, preserve_statement_flags);
        try _.printTokenLineIndentation(allocator, current_token);
        try _.output.addToken(allocator, lines.items[0]);
        try _.printNewline(allocator, false, preserve_statement_flags);

        if (lines.items.len > 1) {
            const rest = lines.items[1..];
            const javadoc = allLinesStartWith(rest, '*');
            const last_indent = current_token.whitespace_before;
            const starless = eachLineMatchesIndent(rest, last_indent);

            if (javadoc) {
                _.flags.alignment = 1;
            }

            for (line of rest) {
                if (javadoc) {
                    try _.printTokenLineIndentation(allocator, current_token);
                    try _.output.addToken(allocator, ltrimAscii(line));
                } else if (starless and line.len > 0) {
                    try _.printTokenLineIndentation(allocator, current_token);
                    try _.output.addToken(allocator, line[last_indent.len..]);
                } else {
                    _.output.currentLine().setIndent(&_.output.indent_cache, -1, 0);
                    try _.output.addToken(allocator, line);
                }
                try _.printNewline(allocator, false, preserve_statement_flags);
            }

            _.flags.alignment = 0;
        }
    }

    fn handleComment(*_, allocator: std.mem.Allocator, current_token: Token, preserve_statement_flags: bool)! {
        if (current_token.newlines > 0) {
            try _.printNewline(allocator, false, preserve_statement_flags);
        } else {
            _.output.trim(allocator, true);
        }
        _.output.space_before_token = true;
        try _.printToken(allocator, current_token);
        try _.printNewline(allocator, false, preserve_statement_flags);
    }

    fn handleDot(*_, allocator: std.mem.Allocator, current_token: Token)! {
        if (!try _.startOfStatement(allocator, current_token)) {
            try _.handleWhitespaceAndComments(allocator, current_token, true);
        }

        if (isAllDigits(_.flags.last_token.text)) {
            _.output.space_before_token = true;
        }

        if (isReservedArrayTok(_.flags.last_token, &JS_SPECIAL_WORDS)) {
            _.output.space_before_token = false;
        } else {
            const force_chain = std.mem.eql(u8, _.flags.last_token.text, ")") and _.options.break_chained_methods;
            try _.allowWrapOrPreservedNewline(allocator, current_token, force_chain);
        }

        if (_.options.unindent_chained_methods and _.output.justAddedNewline()) {
            _.deindent();
        }
        try _.printToken(allocator, current_token);
    }

    fn handleUnknown(*_, allocator: std.mem.Allocator, current_token: Token, preserve_statement_flags: bool)! {
        try _.printToken(allocator, current_token);
        if (current_token.text.len > 0 and current_token.text[current_token.text.len - 1] == '\n') {
            try _.printNewline(allocator, false, preserve_statement_flags);
        }
    }

    fn handleEof(*_, allocator: std.mem.Allocator, current_token: Token)! {
        while (_.flags.mode == .Statement) {
            _.restoreMode();
        }
        try _.handleWhitespaceAndComments(allocator, current_token, false);
    }
}

pub fn jsBeautify(allocator: std.mem.Allocator, source_text: []const u8, options: JsOptions): ([]u8)! {
    let b = JsBeautifier.init(source_text, options);
    defer b.deinit(allocator);
    return try b.beautify(allocator);
}

pub fn defaultJsOptions(): JsOptions {
    return JsOptions.default();
}

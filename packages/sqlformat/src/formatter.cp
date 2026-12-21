// formatter.cp — Full SQL whitespace and indentation formatter
// 1:1 port of `crates.io/sqlformat@0.5.1/src/formatter.rs`.

const std = @import("std");
import {
    FormatOptions,
    QueryParams,
    SpanInfo,
    Token,
    TokenKind,
} from "./types.cp";
import { Params } from "./params.cp";
import { Indentation } from "./indentation.cp";
import { InlineBlock } from "./inline_block.cp";
import {
    isAsciiSpace,
    toAsciiUpper,
    toAsciiLower,
    eqIgnoreAsciiCase,
} from "./keywords.cp";

/// Parse `-- fmt: off` / `-- fmt: on` directive comments using upstream's 9-state DFA.
/// Returns `true` for `fmt: off`, `false` for `fmt: on`, or `null` if not a directive.
pub fn checkFmtOff(s: []const u8): bool? {
    let mut_state: u8 = 0;
    let mut_i: usize = 0;
    while (mut_i < s.len) {
        const c = s[mut_i];
        if ((mut_state == 0 || mut_state == 1) && c == '-') {
            mut_state += 1;
        } else if (mut_state == 2 && c == ' ') {
            // stay
        } else if (mut_state == 2 && (c == 'f' || c == 'F')) {
            mut_state += 1;
        } else if (mut_state == 3 && (c == 'm' || c == 'M')) {
            mut_state += 1;
        } else if (mut_state == 4 && (c == 't' || c == 'T')) {
            mut_state += 1;
        } else if (mut_state == 5 && c == ' ') {
            // stay
        } else if (mut_state == 5 && c == ':') {
            mut_state += 1;
        } else if (mut_state == 6 && c == ' ') {
            // stay
        } else if (mut_state == 6 && (c == 'o' || c == 'O')) {
            mut_state += 1;
        } else if (mut_state == 7 && (c == 'n' || c == 'N')) {
            return false; // ON -> fmt_off = false
        } else if (mut_state == 7 && (c == 'f' || c == 'F')) {
            mut_state += 1;
        } else if (mut_state == 8 && (c == 'f' || c == 'F')) {
            return true; // OFF -> fmt_off = true
        } else {
            return null;
        }
        mut_i += 1;
    }
    return null;
}

/// Format a tokenized SQL stream according to `params` and `options`.
/// Returns an owned UTF-8 byte slice allocated from `alloc`.
pub fn formatTokens(
    alloc: std.mem.Allocator,
    tokens: []const Token,
    params: QueryParams,
    options: FormatOptions,
): ![]u8 {
    let mut_fmt = Formatter.init(alloc, tokens, params, options);
    defer mut_fmt.deinit();

    let mut_out = std.ArrayList(u8).empty;
    errdefer mut_out.deinit(alloc);

    let mut_is_fmt_enabled = true;
    let mut_prev_was_switch = false;

    let mut_idx: usize = 0;
    while (mut_idx < tokens.len) {
        const token = tokens[mut_idx];
        if (mut_prev_was_switch) {
            mut_prev_was_switch = false;
            mut_idx += 1;
            continue;
        }
        if (token.kind == TokenKind.LineComment || token.kind == TokenKind.BlockComment) {
            if (is_off := checkFmtOff(token.value)) {
                mut_is_fmt_enabled = !is_off;
                mut_prev_was_switch = true;
                mut_idx += 1;
                continue;
            }
        }

        mut_fmt.index = mut_idx;

        if (!mut_is_fmt_enabled) {
            try mut_fmt.formatNoChange(token, &mut_out);
            mut_idx += 1;
            continue;
        }

        if (token.kind == TokenKind.Whitespace) {
            // ignore; formatter emits its own whitespace
        } else if (token.kind == TokenKind.LineComment) {
            try mut_fmt.formatLineComment(token, &mut_out);
        } else if (token.kind == TokenKind.BlockComment) {
            try mut_fmt.formatBlockComment(token, &mut_out);
        } else if (token.kind == TokenKind.ReservedTopLevel) {
            const span_info = try mut_fmt.formatTopLevelReservedWord(token, &mut_out);
            try mut_fmt.setTopLevelSpan(token, span_info);
        } else if (token.kind == TokenKind.ReservedTopLevelNoIndent) {
            const span_info = try mut_fmt.formatTopLevelReservedWordNoIndent(token, &mut_out);
            try mut_fmt.setTopLevelSpan(token, span_info);
        } else if (token.kind == TokenKind.ReservedNewlineAfter) {
            const span_info = try mut_fmt.formatNewlineAfterReservedWord(token, &mut_out);
            try mut_fmt.setTopLevelSpan(token, span_info);
        } else if (token.kind == TokenKind.ReservedNewline) {
            try mut_fmt.formatNewlineReservedWord(token, &mut_out);
            try mut_fmt.indentation.setPreviousReserved(token);
        } else if (token.kind == TokenKind.Reserved) {
            try mut_fmt.formatWithSpaces(token, &mut_out);
            try mut_fmt.indentation.setPreviousReserved(token);
        } else if (token.kind == TokenKind.OpenParen) {
            try mut_fmt.formatOpeningParentheses(token, &mut_out);
        } else if (token.kind == TokenKind.CloseParen) {
            try mut_fmt.formatClosingParentheses(token, &mut_out);
        } else if (token.kind == TokenKind.Placeholder) {
            try mut_fmt.formatPlaceholder(token, &mut_out);
        } else if (token.kind == TokenKind.TypeSpecifier) {
            try mut_fmt.formatTypeSpecifier(token, &mut_out);
        } else {
            if (std.mem.eql(u8, token.value, ",")) {
                try mut_fmt.formatComma(token, &mut_out);
            } else if (std.mem.eql(u8, token.value, ":")) {
                try mut_fmt.formatWithSpaceAfter(token, &mut_out);
            } else if (std.mem.eql(u8, token.value, ".")) {
                try mut_fmt.formatWithoutSpaces(token, &mut_out);
            } else if (std.mem.eql(u8, token.value, ";")) {
                try mut_fmt.formatQuerySeparator(token, &mut_out);
            } else {
                try mut_fmt.formatWithSpaces(token, &mut_out);
            }
        }

        mut_idx += 1;
    }

    // Trim leading and trailing whitespace before returning owned slice
    const raw = mut_out.items;
    let mut_start: usize = 0;
    let mut_end: usize = raw.len;
    while (mut_start < mut_end && isAsciiSpace(raw[mut_start])) {
        mut_start += 1;
    }
    while (mut_end > mut_start && isAsciiSpace(raw[mut_end - 1])) {
        mut_end -= 1;
    }
    const trimmed_len = mut_end - mut_start;
    const result = try unsafe { alloc.alloc(u8, trimmed_len) };
    if (trimmed_len > 0) {
        @memcpy(result, raw[mut_start..mut_end]);
    }
    mut_out.deinit(alloc);
    return result;
}

/// Internal stateful SQL formatter matching `sqlformat::formatter::Formatter`.
pub struct Formatter {
    pub alloc: std.mem.Allocator,
    pub index: usize,
    pub tokens: []const Token,
    pub params: Params,
    pub options: FormatOptions,
    pub indentation: Indentation,
    pub inline_block: InlineBlock,
    pub block_level: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        tokens: []const Token,
        params: QueryParams,
        options: FormatOptions,
    ): Formatter {
        return Formatter {
            alloc: alloc,
            index: 0,
            tokens: tokens,
            params: Params.new(params),
            options: options,
            indentation: Indentation.init(alloc, options),
            inline_block: InlineBlock.init(
                alloc,
                options.max_inline_block,
                options.max_inline_arguments ?? 0,
                options.max_inline_top_level ?? 0,
            ),
            block_level: 0,
        };
    }

    pub fn deinit(*_) {
        _.indentation.deinit();
        _.inline_block.deinit();
    }

    pub fn setTopLevelSpan(*_, token: Token, span_info: SpanInfo): !void {
        try _.indentation.setPreviousTopLevel(token, span_info);
    }

    pub fn formatLineComment(*_, token: Token, query: *std.ArrayList(u8)): !void {
        let mut_ws_followed_by_special = false;
        if (next1 := _.nextToken(1)) {
            if (next1.kind == TokenKind.Whitespace) {
                if (next2 := _.nextToken(2)) {
                    if (next2.kind != TokenKind.Operator) {
                        mut_ws_followed_by_special = true;
                    }
                }
            }
        }

        let mut_prev_has_newline = false;
        if (prev1 := _.previousToken(1)) {
            mut_prev_has_newline = containsByte(prev1.value, '\n');
        }

        if (mut_prev_has_newline && mut_ws_followed_by_special) {
            try _.addNewLine(query);
        } else if (prev2 := _.previousToken(2)) {
            if (std.mem.eql(u8, prev2.value, ",")) {
                trimAllSpacesEnd(query);
                try query.appendSlice(_.alloc, "  ");
            }
        }

        try query.appendSlice(_.alloc, token.value);
        try _.addNewLine(query);
    }

    pub fn formatTypeSpecifier(token: Token, query: *std.ArrayList(u8)): !void {
        trimAllSpacesEnd(query);
        try query.appendSlice(_.alloc, token.value);
        if (next_nw := _.nextNonWhitespaceToken(1)) {
            if (next_nw.kind == TokenKind.Reserved
                || next_nw.kind == TokenKind.ReservedNewline
                || next_nw.kind == TokenKind.ReservedNewlineAfter)
            {
                try query.append(_.alloc, ' ');
            }
        }
    }

    pub fn formatBlockComment(*_, token: Token, query: *std.ArrayList(u8)): !void {
        try _.addNewLine(query);
        try _.appendIndentedComment(token.value, query);
        try _.addNewLine(query);
    }

    pub fn formatTopLevelReservedWord(*_, token: Token, query: *std.ArrayList(u8)): !SpanInfo {
        const span_info = _.topLevelTokensInfo();
        if (span_info.newline_before) {
            _.indentation.decreaseTopLevel();
            try _.addNewLine(query);
        }
        try _.appendFormattedKeyword(token.value, query);
        if (span_info.newline_after && !std.mem.eql(u8, token.alias, "CREATE")) {
            try _.indentation.increaseTopLevel(span_info);
            try _.addNewLine(query);
        } else {
            try query.append(_.alloc, ' ');
        }
        return span_info;
    }

    pub fn formatTopLevelReservedWordNoIndent(*_, token: Token, query: *std.ArrayList(u8)): !SpanInfo {
        const span_info = _.topLevelTokensInfo();
        if (span_info.newline_before) {
            _.indentation.decreaseTopLevel();
            try _.addNewLine(query);
        }
        try _.appendFormattedKeyword(token.value, query);
        if (span_info.newline_after) {
            try _.addNewLine(query);
        } else {
            try query.append(_.alloc, ' ');
        }
        return span_info;
    }

    pub fn formatNewlineAfterReservedWord(*_, token: Token, query: *std.ArrayList(u8)): !SpanInfo {
        const span_info = _.topLevelTokensInfo();
        let mut_newline_before = true;
        if (limit := _.options.max_inline_top_level) {
            if (prev_top := _.indentation.previousTopLevelReserved()) {
                mut_newline_before = limit < prev_top.span.full_span + token.value.len;
            }
        }

        if (mut_newline_before) {
            _.indentation.decreaseTopLevel();
            try _.addNewLine(query);
        } else {
            trimSpacesEnd(query);
            try query.append(_.alloc, ' ');
        }

        try _.appendFormattedKeyword(token.value, query);
        try _.indentation.increaseTopLevel(span_info);
        try _.addNewLine(query);
        return span_info;
    }

    pub fn formatNewlineReservedWord(*_, token: Token, query: *std.ArrayList(u8)): !void {
        let mut_after_line_comment = false;
        if (prev_nw := _.previousNonWhitespaceToken(1)) {
            mut_after_line_comment = (prev_nw.kind == TokenKind.LineComment);
        }

        let mut_exceeds_arg_limit = true;
        if (limit := _.options.max_inline_arguments) {
            mut_exceeds_arg_limit = limit < _.indentation.span();
        }

        if (mut_after_line_comment || (!_.inline_block.isActive() && mut_exceeds_arg_limit)) {
            if (prev_top := _.indentation.previousTopLevelReserved()) {
                if (!prev_top.span.newline_after) {
                    try _.indentation.increaseTopLevel(prev_top.span);
                }
            }
            if (mut_after_line_comment) {
                trimSpacesEnd(query);
            }
            try _.addNewLine(query);
        } else {
            trimSpacesEnd(query);
            try query.append(_.alloc, ' ');
        }

        try _.appendFormattedKeyword(token.value, query);
        try query.append(_.alloc, ' ');
    }

    pub fn formatWithSpaces(token: Token, query: *std.ArrayList(u8)): !void {
        if (token.kind == TokenKind.Reserved) {
            try _.appendFormattedKeyword(token.value, query);
            try query.append(_.alloc, ' ');
        } else {
            try query.appendSlice(_.alloc, token.value);
            try query.append(_.alloc, ' ');
        }
    }

    pub fn formatOpeningParentheses(*_, token: Token, query: *std.ArrayList(u8)): !void {
        _.block_level += 1;
        const inlined = try _.inline_block.beginIfPossible(_.tokens, _.index);
        const prev_nw_opt = _.previousNonWhitespaceToken(1);

        let mut_fold_in_top_level = false;
        if (!inlined && _.options.max_inline_top_level != null) {
            if (prev_nw := prev_nw_opt) {
                if (prev_nw.kind == TokenKind.ReservedTopLevel) {
                    if (prev_top := _.indentation.previousTopLevelReserved()) {
                        const sp = prev_top.span;
                        if (sp.blocks <= 2 && sp.newline_after && sp.arguments == 1) {
                            mut_fold_in_top_level = true;
                        }
                    }
                }
            }
        }

        let mut_preserve_ws = false;
        if (prev_tok := _.previousToken(1)) {
            mut_preserve_ws = prev_tok.kind == TokenKind.Whitespace
                || prev_tok.kind == TokenKind.OpenParen
                || prev_tok.kind == TokenKind.LineComment;
        }
        let mut_before_array = false;
        if (std.mem.eql(u8, token.value, "[")) {
            if (prev_nw := prev_nw_opt) {
                mut_before_array = prev_nw.kind == TokenKind.CloseParen
                    || prev_nw.kind == TokenKind.Word
                    || prev_nw.kind == TokenKind.Reserved;
            }
        }

        if (!mut_preserve_ws || mut_before_array) {
            trimSpacesEnd(query);
        }

        if (!std.mem.eql(u8, token.value, "[")) {
            if (prev_nw := prev_nw_opt) {
                if (prev_nw.kind == TokenKind.CloseParen || prev_nw.kind == TokenKind.Reserved) {
                    trimSpacesEnd(query);
                    try query.append(_.alloc, ' ');
                }
            }
        }

        if (mut_fold_in_top_level) {
            trimAllSpacesEnd(query);
            try query.append(_.alloc, ' ');
        }

        try _.indentation.increaseBlockLevel(mut_fold_in_top_level);
        try _.appendCaseConverted(token.value, query);

        if (!_.inline_block.isActive()) {
            try _.addNewLine(query);
        } else if (eqIgnoreAsciiCase(token.value, "case")) {
            try query.append(_.alloc, ' ');
        }
    }

    pub fn formatClosingParentheses(*_, token: Token, query: *std.ArrayList(u8)): !void {
        if (_.block_level > 0) {
            _.block_level -= 1;
        }

        const folded = _.indentation.decreaseBlockLevel();

        if (_.inline_block.isActive()) {
            _.inline_block.end();
            if (eqIgnoreAsciiCase(token.value, "end")) {
                trimSpacesEnd(query);
                try query.append(_.alloc, ' ');
                try _.appendCaseConverted(token.value, query);
                try query.append(_.alloc, ' ');
            } else {
                trimSpacesEnd(query);
                try _.appendCaseConverted(token.value, query);
                try query.append(_.alloc, ' ');
            }
        } else {
            try _.addNewLineInner(query, folded);
            try _.appendCaseConverted(token.value, query);
            try query.append(_.alloc, ' ');
        }
    }

    pub fn formatPlaceholder(*_, token: Token, query: *std.ArrayList(u8)): !void {
        const replaced = _.params.get(token);
        try query.appendSlice(_.alloc, replaced);
        try query.append(_.alloc, ' ');
    }

    pub fn formatComma(*_, token: Token, query: *std.ArrayList(u8)): !void {
        trimSpacesEnd(query);
        try query.appendSlice(_.alloc, token.value);
        try query.append(_.alloc, ' ');

        if (_.inline_block.isActive()) {
            return;
        }
        if (prev_res := _.indentation.previousReserved()) {
            if (eqIgnoreAsciiCase(prev_res.value, "limit")) {
                return;
            }
        }
        if (prev_top := _.indentation.previousTopLevelReserved()) {
            const limit = _.options.max_inline_arguments ?? 0;
            if (limit >= prev_top.span.full_span) {
                return;
            }
        }
        try _.addNewLine(query);
    }

    pub fn formatWithSpaceAfter(token: Token, query: *std.ArrayList(u8)): !void {
        trimSpacesEnd(query);
        try query.appendSlice(_.alloc, token.value);
        try query.append(_.alloc, ' ');
    }

    pub fn formatWithoutSpaces(token: Token, query: *std.ArrayList(u8)): !void {
        trimSpacesEnd(query);
        try query.appendSlice(_.alloc, token.value);
    }

    pub fn formatQuerySeparator(*_, token: Token, query: *std.ArrayList(u8)): !void {
        _.indentation.resetIndentation();
        trimSpacesEnd(query);
        try query.appendSlice(_.alloc, token.value);
        let mut_i: u8 = 0;
        while (mut_i < _.options.lines_between_queries) {
            try query.append(_.alloc, '\n');
            mut_i += 1;
        }
    }

    pub fn addNewLineInner(query: *std.ArrayList(u8), folded: bool): !void {
        trimSpacesEnd(query);
        if (_.options.inline_mode) {
            try query.append(_.alloc, ' ');
            return;
        }
        if (query.items.len == 0 || query.items[query.items.len - 1] != '\n') {
            try query.append(_.alloc, '\n');
        }
        try _.indentation.appendIndent(query, _.alloc, folded);
    }

    pub fn addNewLine(query: *std.ArrayList(u8)): !void {
        try _.addNewLineInner(query, false);
    }

    pub fn appendIndentedComment(comment: []const u8, query: *std.ArrayList(u8)): !void {
        let mut_line_idx: usize = 0;
        let mut_start: usize = 0;
        while (mut_start <= comment.len) {
            let mut_end = mut_start;
            while (mut_end < comment.len && comment[mut_end] != '\n') {
                mut_end += 1;
            }
            const line = comment[mut_start..mut_end];
            if (mut_line_idx == 0) {
                try query.appendSlice(_.alloc, line);
            } else if (line.len > 0 && (line[0] == ' ' || line[0] == '\t')) {
                try query.append(_.alloc, '\n');
                try _.indentation.appendIndent(query, _.alloc, false);
                try query.append(_.alloc, ' ');
                let mut_t: usize = 0;
                while (mut_t < line.len && (line[mut_t] == ' ' || line[mut_t] == '\t')) {
                    mut_t += 1;
                }
                try query.appendSlice(_.alloc, line[mut_t..line.len]);
            } else {
                try query.append(_.alloc, '\n');
                try query.appendSlice(_.alloc, line);
            }
            if (mut_end >= comment.len) { break; }
            mut_start = mut_end + 1;
            mut_line_idx += 1;
        }
    }

    pub fn shouldConvertCase(token_val: []const u8): bool {
        if (_.options.uppercase == null) { return false; }
        if (ignored := _.options.ignore_case_convert) {
            let mut_i: usize = 0;
            while (mut_i < ignored.len) {
                if (std.mem.eql(u8, ignored[mut_i], token_val)) {
                    return false;
                }
                mut_i += 1;
            }
        }
        return true;
    }

    pub fn appendCaseConverted(token_val: []const u8, query: *std.ArrayList(u8)): !void {
        if (!_.shouldConvertCase(token_val)) {
            try query.appendSlice(_.alloc, token_val);
            return;
        }
        const to_upper = _.options.uppercase.?;
        let mut_i: usize = 0;
        while (mut_i < token_val.len) {
            const ch = if (to_upper) toAsciiUpper(token_val[mut_i]) else toAsciiLower(token_val[mut_i]);
            try query.append(_.alloc, ch);
            mut_i += 1;
        }
    }

    /// Equalize internal whitespace runs to single spaces and apply keyword case conversion.
    pub fn appendFormattedKeyword(token_val: []const u8, query: *std.ArrayList(u8)): !void {
        const convert = _.shouldConvertCase(token_val);
        const to_upper = _.options.uppercase ?? false;
        let mut_in_ws = false;
        let mut_wrote_any = false;
        let mut_i: usize = 0;
        while (mut_i < token_val.len) {
            const b = token_val[mut_i];
            if (isAsciiSpace(b)) {
                mut_in_ws = true;
            } else {
                if (mut_in_ws && mut_wrote_any) {
                    try query.append(_.alloc, ' ');
                }
                mut_in_ws = false;
                mut_wrote_any = true;
                const out_b = if (convert) (if (to_upper) toAsciiUpper(b) else toAsciiLower(b)) else b;
                try query.append(_.alloc, out_b);
            }
            mut_i += 1;
        }
    }

    pub fn previousToken(offset: usize): Token? {
        if (offset > _.index) { return null; }
        const pos = _.index - offset;
        if (pos >= _.tokens.len) { return null; }
        return _.tokens[pos];
    }

    pub fn nextToken(offset: usize): Token? {
        const pos = _.index + offset;
        if (pos >= _.tokens.len) { return null; }
        return _.tokens[pos];
    }

    pub fn nextNonWhitespaceToken(offset: usize): Token? {
        let mut_pos = _.index + offset;
        while (mut_pos < _.tokens.len) {
            if (_.tokens[mut_pos].kind != TokenKind.Whitespace) {
                return _.tokens[mut_pos];
            }
            mut_pos += 1;
        }
        return null;
    }

    pub fn previousNonWhitespaceToken(offset: usize): Token? {
        if (offset > _.index) { return null; }
        let mut_pos = _.index - offset;
        while (true) {
            if (_.tokens[mut_pos].kind != TokenKind.Whitespace) {
                return _.tokens[mut_pos];
            }
            if (mut_pos == 0) { break; }
            mut_pos -= 1;
        }
        return null;
    }

    pub fn topLevelTokensInfo(): SpanInfo {
        let mut_block_level = _.block_level;
        let mut_full_span: usize = 0;
        let mut_blocks: usize = 0;
        let mut_arguments: usize = 0;

        let mut_i = _.index + 1;
        while (mut_i < _.tokens.len) {
            const tok = _.tokens[mut_i];
            if (tok.kind == TokenKind.OpenParen) {
                if (mut_block_level == _.block_level) {
                    mut_blocks += 1;
                }
                mut_block_level += 1;
            } else if (tok.kind == TokenKind.CloseParen) {
                if (mut_block_level > 0) {
                    mut_block_level -= 1;
                }
                if (mut_block_level < _.block_level) {
                    break;
                }
            } else if (tok.kind == TokenKind.ReservedTopLevel
                || tok.kind == TokenKind.ReservedTopLevelNoIndent
                || tok.kind == TokenKind.ReservedNewlineAfter)
            {
                if (mut_block_level == _.block_level) {
                    break;
                }
            } else if (tok.kind == TokenKind.Whitespace) {
                mut_full_span += 1;
                mut_i += 1;
                continue;
            } else if (tok.kind == TokenKind.Operator && std.mem.eql(u8, tok.value, ";")) {
                if (mut_block_level == _.block_level) {
                    break;
                }
            } else if (tok.kind == TokenKind.Operator && std.mem.eql(u8, tok.value, ",")) {
                if (mut_block_level == _.block_level) {
                    mut_arguments += 1;
                }
            } else {
                if (mut_arguments == 0) {
                    mut_arguments += 1;
                }
            }

            mut_full_span += tok.value.len;
            mut_i += 1;
        }

        const limit = _.options.max_inline_top_level ?? 0;
        const block_len = _.inline_block.curLen();
        const newline_before = (block_len == 0) || (limit < block_len);

        const arguments_limit = _.options.max_inline_arguments ?? 0;
        let mut_newline_after = false;
        if (mut_arguments > 1 && arguments_limit != 0) {
            const min_lim = if (arguments_limit < limit) arguments_limit else limit;
            mut_newline_after = min_lim < mut_full_span;
        } else {
            mut_newline_after = limit < mut_full_span;
        }

        return SpanInfo {
            full_span: mut_full_span,
            blocks: mut_blocks,
            newline_before: newline_before,
            newline_after: mut_newline_after,
            arguments: mut_arguments,
        };
    }

    pub fn formatNoChange(token: Token, query: *std.ArrayList(u8)): !void {
        try query.appendSlice(_.alloc, token.value);
    }
}

fn containsByte(s: []const u8, needle: u8): bool {
    let mut_i: usize = 0;
    while (mut_i < s.len) {
        if (s[mut_i] == needle) { return true; }
        mut_i += 1;
    }
    return false;
}

fn trimSpacesEnd(query: *std.ArrayList(u8)) {
    while (query.items.len > 0) {
        const last = query.items[query.items.len - 1];
        if (last == ' ' || last == '\t') {
            query.items.len -= 1;
        } else {
            break;
        }
    }
}

fn trimAllSpacesEnd(query: *std.ArrayList(u8)) {
    while (query.items.len > 0) {
        if (isAsciiSpace(query.items[query.items.len - 1])) {
            query.items.len -= 1;
        } else {
            break;
        }
    }
}

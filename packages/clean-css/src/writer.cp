// clean-css/src/writer.cp — CSS serializer for minified, formatted/beautified & source-map output
// Mirrors lib/writer/helpers.js, lib/writer/simple.js, lib/writer/one-time.js, lib/writer/source-maps.js
import { strEq, eqIgnoreCase, startsWith } from "cap:ascii";
import { writeU64 } from "cap:fmt";
import {
    TokenKind,
    CssToken,
    MARKER_COLON,
    MARKER_COMMA,
    MARKER_FORWARD_SLASH,
    MARKER_OPEN_CURLY,
    MARKER_CLOSE_CURLY,
    MARKER_SEMICOLON,
    MARKER_SPACE,
} from "./utils.cp";
import { CleanCssContext, FormatOptions } from "./options.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ---------------------------------------------------------------------------
// Serializer state
// ---------------------------------------------------------------------------
pub struct WriterState {
    pub out: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    pub indent_level: usize = 0,
    pub line_len: usize = 0,
    pub format: FormatOptions = FormatOptions{},
    pub space_after_closing_brace: bool = true,

    pub static fn init(context: CleanCssContext): WriterState {
        return WriterState{
            out: OwnedBytes.init(std.heap.page_allocator),
            indent_level: 0,
            line_len: 0,
            format: context.options.format,
            space_after_closing_brace: context.options.compatibility.properties.space_after_closing_brace,
        };
    }

    pub fn writeSlice(*_, allocator: std.mem.Allocator, s: string)! {
        if (_.out.buf.len == 0) _.out.alloc = allocator;
        _.out.appendSlice(s)?;
        _.line_len += s.len;
    }

    pub fn writeByte(*_, allocator: std.mem.Allocator, ch: u8)! {
        if (_.out.buf.len == 0) _.out.alloc = allocator;
        _.out.appendByte(ch)?;
        _.line_len += 1;
    }

    pub fn writeBreak(*_, allocator: std.mem.Allocator)! {
        if (!_.format.enabled) return;
        if (_.out.buf.len == 0) _.out.alloc = allocator;
        _.out.appendSlice(_.format.break_with)?;
        _.line_len = 0;
    }

    pub fn writeIndent(*_, allocator: std.mem.Allocator)! {
        if (!_.format.enabled || _.format.indent_by == 0 || _.indent_level == 0) return;
        if (_.out.buf.len == 0) _.out.alloc = allocator;
        let total = _.indent_level * _.format.indent_by;
        let i: usize = 0;
        while (i < total) {
            _.out.appendByte(_.format.indent_with)?;
            _.line_len += 1;
            i += 1;
        }
    }

    pub fn maybeWrap(*_, allocator: std.mem.Allocator)! {
        if (_.format.enabled && _.format.wrap_at > 0 && _.line_len >= _.format.wrap_at) {
            _.writeBreak(allocator)?;
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.out.deinit();
    }
}

// ---------------------------------------------------------------------------
// Public serialization entry points
// ---------------------------------------------------------------------------
pub fn serializeStyles(
    allocator: std.mem.Allocator,
    tokens: []const CssToken,
    context: CleanCssContext,
): string! {
    let state = WriterState.init(context);
    state.out = OwnedBytes.init(allocator);
    errdefer state.deinit(allocator);

    writeTokenList(allocator, *state, tokens, true)?;

    // Trim trailing line break if present
    if (state.format.enabled && state.format.break_with.len > 0) {
        let bw = state.format.break_with;
        while (state.out.items.len >= bw.len
            && strEq(state.out.items[(state.out.items.len - bw.len)..], bw))
        {
            state.out.truncate(state.out.items.len - bw.len);
        }
    }

    return state.out.toOwnedSlice();
}

// Simple JSON v3 source map stub generator (mirrors lib/writer/source-maps.js)
pub fn serializeSourceMap(
    allocator: std.mem.Allocator,
    source_name: string,
    styles: string,
    include_content: bool,
    original_content: string,
): string! {
    * = styles;
    let out = OwnedBytes.init(allocator);

    out.appendSlice("{\"version\":3,\"sources\":[\"")?;
    let sname = if (source_name.len > 0) source_name else "$stdin";
    appendJsonEscaped(allocator, *out, sname)?;
    out.appendSlice("\"],\"names\":[],\"mappings\":\"AAAA\"")?;
    if (include_content) {
        out.appendSlice(",\"sourcesContent\":[\"")?;
        appendJsonEscaped(allocator, *out, original_content)?;
        out.appendSlice("\"]")?;
    }
    out.appendByte('}')?;
    return out.toOwnedSlice();
}

fn appendJsonEscaped(allocator: std.mem.Allocator, out: *OwnedBytes, s: string)! {
    * = allocator;
    let i: usize = 0;
    while (i < s.len) {
        let ch = s[i];
        if (ch == '"') {
            out.appendSlice("\\\"")?;
        } else if (ch == '\\') {
            out.appendSlice("\\\\")?;
        } else if (ch == '\n') {
            out.appendSlice("\\n")?;
        } else if (ch == '\r') {
            out.appendSlice("\\r")?;
        } else if (ch == '\t') {
            out.appendSlice("\\t")?;
        } else {
            out.appendByte(ch)?;
        }
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Recursive token list writer
// ---------------------------------------------------------------------------
fn writeTokenList(
    allocator: std.mem.Allocator,
    state: *WriterState,
    tokens: []const CssToken,
    is_top: bool,
)! {
    let i: usize = 0;
    while (i < tokens.len) {
        let tok = tokens[i];
        if (tok.unused) {
            i += 1;
            continue;
        }
        let is_last = isLastActive(tokens, i);

        switch (tok.kind) {
            .AtRule => {
                state.writeIndent(allocator)?;
                state.writeSlice(allocator, tok.value)?;
                state.writeByte(allocator, MARKER_SEMICOLON)?;
                if (state.format.enabled && state.format.breaks.after_at_rule && !is_last) {
                    state.writeBreak(allocator)?;
                }
            }
            .Comment => {
                state.writeIndent(allocator)?;
                state.writeSlice(allocator, tok.value)?;
                if (state.format.enabled && state.format.breaks.after_comment && !is_last) {
                    state.writeBreak(allocator)?;
                }
            }
            .Raw => {
                state.writeSlice(allocator, tok.value)?;
            }
            .AtRuleBlock => {
                writeAtRuleBlock(allocator, state, tok, is_last)?;
            }
            .NestedBlock => {
                writeNestedBlock(allocator, state, tok, is_last)?;
            }
            .Rule => {
                writeRule(allocator, state, tok, is_last)?;
            }
            else => {}
        }

        if (is_top && !is_last) {
            state.maybeWrap(allocator)?;
        }
        i += 1;
    }
}

fn isLastActive(tokens: []const CssToken, idx: usize): bool {
    let k = idx + 1;
    while (k < tokens.len) {
        if (!tokens[k].unused) return false;
        k += 1;
    }
    return true;
}

fn writeRule(
    allocator: std.mem.Allocator,
    state: *WriterState,
    tok: CssToken,
    is_last: bool,
)! {
    state.writeIndent(allocator)?;

    // Write selectors
    let s: usize = 0;
    while (s < tok.scopes.items.len) {
        if (s > 0) {
            state.writeByte(allocator, MARKER_COMMA)?;
            if (state.format.enabled && state.format.breaks.between_selectors) {
                state.writeBreak(allocator)?;
                state.writeIndent(allocator)?;
            }
        }
        state.writeSlice(allocator, tok.scopes.items[s].value)?;
        s += 1;
    }

    if (state.format.enabled && state.format.spaces.before_block_begins) {
        state.writeByte(allocator, MARKER_SPACE)?;
    }
    state.writeByte(allocator, MARKER_OPEN_CURLY)?;
    if (state.format.enabled && state.format.breaks.after_rule_begins) {
        state.writeBreak(allocator)?;
    }

    state.indent_level += 1;
    writeDeclarationBody(allocator, state, tok.body.items)?;
    state.indent_level -= 1;

    if (state.format.enabled && state.format.breaks.after_rule_begins && tok.body.items.len > 0) {
        state.writeIndent(allocator)?;
    }
    state.writeByte(allocator, MARKER_CLOSE_CURLY)?;

    if (state.format.enabled && state.format.breaks.after_rule_ends && !is_last) {
        state.writeBreak(allocator)?;
    }
}

fn writeAtRuleBlock(
    allocator: std.mem.Allocator,
    state: *WriterState,
    tok: CssToken,
    is_last: bool,
)! {
    state.writeIndent(allocator)?;
    if (tok.scopes.items.len > 0) {
        state.writeSlice(allocator, tok.scopes.items[0].value)?;
    }
    if (state.format.enabled && state.format.spaces.before_block_begins) {
        state.writeByte(allocator, MARKER_SPACE)?;
    }
    state.writeByte(allocator, MARKER_OPEN_CURLY)?;
    if (state.format.enabled && state.format.breaks.after_block_begins) {
        state.writeBreak(allocator)?;
    }

    state.indent_level += 1;
    writeDeclarationBody(allocator, state, tok.body.items)?;
    state.indent_level -= 1;

    if (state.format.enabled && state.format.breaks.before_block_ends && tok.body.items.len > 0) {
        state.writeIndent(allocator)?;
    }
    state.writeByte(allocator, MARKER_CLOSE_CURLY)?;

    if (state.format.enabled && state.format.breaks.after_block_ends && !is_last) {
        state.writeBreak(allocator)?;
    }
}

fn writeNestedBlock(
    allocator: std.mem.Allocator,
    state: *WriterState,
    tok: CssToken,
    is_last: bool,
)! {
    state.writeIndent(allocator)?;
    let s: usize = 0;
    while (s < tok.scopes.items.len) {
        if (s > 0) {
            state.writeByte(allocator, MARKER_COMMA)?;
        }
        state.writeSlice(allocator, tok.scopes.items[s].value)?;
        s += 1;
    }

    if (state.format.enabled && state.format.spaces.before_block_begins) {
        state.writeByte(allocator, MARKER_SPACE)?;
    }
    state.writeByte(allocator, MARKER_OPEN_CURLY)?;
    if (state.format.enabled && state.format.breaks.after_block_begins) {
        state.writeBreak(allocator)?;
    }

    state.indent_level += 1;
    writeTokenList(allocator, state, tok.body.items, false)?;
    state.indent_level -= 1;

    if (state.format.enabled && state.format.breaks.before_block_ends) {
        if (tok.body.items.len > 0) {
            state.writeBreak(allocator)?;
        }
        state.writeIndent(allocator)?;
    }
    state.writeByte(allocator, MARKER_CLOSE_CURLY)?;

    if (state.format.enabled && state.format.breaks.after_block_ends && !is_last) {
        state.writeBreak(allocator)?;
    }
}

fn writeDeclarationBody(
    allocator: std.mem.Allocator,
    state: *WriterState,
    body: []const CssToken,
)! {
    let i: usize = 0;
    while (i < body.len) {
        let item = body[i];
        if (item.unused) {
            i += 1;
            continue;
        }
        let is_last = isLastActive(body, i);

        switch (item.kind) {
            .Property => {
                writeProperty(allocator, state, item, is_last)?;
            }
            .PropertyBlock => {
                state.writeIndent(allocator)?;
                if (item.scopes.items.len > 0) {
                    state.writeSlice(allocator, item.scopes.items[0].value)?;
                }
                state.writeByte(allocator, MARKER_COLON)?;
                state.writeByte(allocator, MARKER_OPEN_CURLY)?;
                writeDeclarationBody(allocator, state, item.body.items)?;
                state.writeByte(allocator, MARKER_CLOSE_CURLY)?;
                if (!is_last || state.format.semicolon_after_last_property) {
                    state.writeByte(allocator, MARKER_SEMICOLON)?;
                }
            }
            .AtRuleBlock => {
                writeAtRuleBlock(allocator, state, item, is_last)?;
            }
            .Comment => {
                state.writeIndent(allocator)?;
                state.writeSlice(allocator, item.value)?;
                if (state.format.enabled && state.format.breaks.after_comment) {
                    state.writeBreak(allocator)?;
                }
            }
            .Raw => {
                state.writeSlice(allocator, item.value)?;
            }
            else => {}
        }
        i += 1;
    }
}

fn writeProperty(
    allocator: std.mem.Allocator,
    state: *WriterState,
    prop: CssToken,
    is_last: bool,
)! {
    if (prop.body.items.len == 0) return;

    if (state.format.enabled && (state.format.breaks.after_rule_begins || state.format.breaks.after_property)) {
        state.writeIndent(allocator)?;
    }

    // Property name
    state.writeSlice(allocator, prop.body.items[0].value)?;
    state.writeByte(allocator, MARKER_COLON)?;
    if (state.format.enabled && state.format.spaces.before_value) {
        state.writeByte(allocator, MARKER_SPACE)?;
    }

    // Property values
    let j: usize = 1;
    while (j < prop.body.items.len) {
        let val = prop.body.items[j].value;
        if (j > 1) {
            let prev = prop.body.items[j - 1].value;
            let need_space = shouldInsertSpaceBetweenValues(prev, val, state.space_after_closing_brace);
            if (need_space) {
                state.writeByte(allocator, MARKER_SPACE)?;
            }
        }
        state.writeSlice(allocator, val)?;
        j += 1;
    }

    if (!is_last || state.format.semicolon_after_last_property) {
        state.writeByte(allocator, MARKER_SEMICOLON)?;
    }

    if (state.format.enabled && state.format.breaks.after_property) {
        state.writeBreak(allocator)?;
    }
}

fn shouldInsertSpaceBetweenValues(prev: string, cur: string, space_after_closing_brace: bool): bool {
    if (strEq(cur, ",") || strEq(prev, ",")) return false;
    if (strEq(cur, "/") || strEq(prev, "/")) return false;
    if (eqIgnoreCase(cur, "!important")) return false;
    if (!space_after_closing_brace && prev.len > 0 && prev[prev.len - 1] == ')') return false;
    return true;
}

// inline_block.cp — Heuristic inline parenthesized block tracker
// 1:1 port of `crates.io/sqlformat@0.5.1/src/inline_block.rs`.

const std = @import("std");
import { Token, TokenKind } from "./types.cp";

/// Summary metrics collected by lookahead over a parenthesized block.
pub struct BlockInfo {
    pub length: usize,
    pub has_forbidden_tokens: bool,
    pub has_reserved_tokens: bool,
    pub top_level_token_span: usize,
}

/// Tracks whether the formatter is currently inside a short inline parenthesized block.
pub struct InlineBlock {
    pub alloc: std.mem.Allocator,
    pub level: usize,
    pub inline_max_length: usize,
    pub reserved_limit: usize,
    pub reserved_top_limit: usize,
    pub info: std.ArrayList(BlockInfo),

    pub static fn init(
        alloc: std.mem.Allocator,
        inline_max_length: usize,
        reserved_limit: usize,
        reserved_top_limit: usize,
    ): InlineBlock {
        return InlineBlock {
            alloc: alloc,
            level: 0,
            inline_max_length: inline_max_length,
            reserved_limit: reserved_limit,
            reserved_top_limit: reserved_top_limit,
            info: std.ArrayList(BlockInfo).empty,
        };
    }

    pub fn deinit(*_) {
        _.info.deinit(_.alloc);
    }

    pub fn isInlineBlock(binfo: BlockInfo): bool {
        return !binfo.has_forbidden_tokens
            && binfo.length <= _.inline_max_length
            && binfo.top_level_token_span <= _.reserved_top_limit
            && (!binfo.has_reserved_tokens || binfo.length <= _.reserved_limit);
    }

    /// Begin an inline block at `tokens[index]` if it fits within configured limits.
    /// Returns `true` if the block is now active (inline), `false` otherwise.
    pub fn beginIfPossible(*_, tokens: []const Token, index: usize): !bool {
        const binfo = _.buildInfo(tokens, index);
        if (_.level == 0 && _.isInlineBlock(binfo)) {
            _.level = 1;
        } else if (_.level > 0) {
            _.level += 1;
        } else {
            _.level = 0;
        }
        if (_.level > 0) {
            try _.info.append(_.alloc, binfo);
            return true;
        }
        return false;
    }

    /// Close the innermost active inline block.
    pub fn end(*_) {
        if (_.info.items.len > 0) {
            * = _.info.pop();
        }
        if (_.level > 0) {
            _.level -= 1;
        }
    }

    /// Returns `true` if currently formatting inside an inline block.
    pub fn isActive(): bool {
        return _.level > 0;
    }

    /// Returns the measured byte length of the innermost active inline block, or `0`.
    pub fn curLen(): usize {
        const n = _.info.items.len;
        if (n == 0) { return 0; }
        return _.info.items[n - 1].length;
    }

    /// Look ahead from `index` to the matching closing parenthesis to measure block metrics.
    pub fn buildInfo(tokens: []const Token, index: usize): BlockInfo {
        let mut_length: usize = 0;
        let mut_level: i64 = 0;
        let mut_top_span: usize = 0;
        let mut_start_top: i64 = -1;
        let mut_start_span: usize = 0;
        let mut_forbidden = false;
        let mut_reserved = false;

        let mut_i = index;
        while (mut_i < tokens.len) {
            const tok = tokens[mut_i];
            mut_length += tok.value.len;
            if (tok.kind == TokenKind.ReservedTopLevel || tok.kind == TokenKind.ReservedTopLevelNoIndent) {
                if (mut_start_top != -1) {
                    if (mut_start_top == mut_level) {
                        const diff = mut_length - mut_start_span;
                        if (diff > mut_top_span) { mut_top_span = diff; }
                        mut_start_top = -1;
                    }
                } else {
                    mut_start_top = mut_level;
                    mut_start_span = mut_length;
                }
            } else if (tok.kind == TokenKind.ReservedNewline) {
                mut_reserved = true;
            } else if (tok.kind == TokenKind.OpenParen) {
                mut_level += 1;
            } else if (tok.kind == TokenKind.CloseParen) {
                mut_level -= 1;
                if (mut_level == 0) {
                    break;
                }
            }

            if (isForbiddenToken(tok)) {
                mut_forbidden = true;
            }
            mut_i += 1;
        }

        return BlockInfo {
            length: mut_length,
            has_forbidden_tokens: mut_forbidden,
            has_reserved_tokens: mut_reserved,
            top_level_token_span: mut_top_span,
        };
    }
}

pub fn isForbiddenToken(tok: Token): bool {
    return tok.kind == TokenKind.LineComment
        || tok.kind == TokenKind.BlockComment
        || std.mem.eql(u8, tok.value, ";");
}

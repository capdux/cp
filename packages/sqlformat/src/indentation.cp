// indentation.cp — Block and top-level SQL indentation stack
// 1:1 port of `crates.io/sqlformat@0.5.1/src/indentation.rs`.

const std = @import("std");
import { FormatOptions, IndentKind, SpanInfo, Token } from "./types.cp";

/// Indentation level category pushed onto the indentation stack.
pub enum IndentType {
    Top,
    Block,
    FoldedBlock,
}

/// Pair of `(Token, SpanInfo)` tracking the last top-level reserved keyword at a block level.
pub struct TopLevelEntry {
    pub token: Token,
    pub span: SpanInfo,
}

/// Previous reserved / top-level reserved tokens tracked per nesting level.
pub struct PreviousTokens {
    pub top_level_reserved: TopLevelEntry?,
    pub reserved: Token?,

    pub static fn default(): PreviousTokens {
        return PreviousTokens {
            top_level_reserved: null,
            reserved: null,
        };
    }
}

/// Manages nested top-level and block indentation state during SQL formatting.
pub struct Indentation {
    pub alloc: std.mem.Allocator,
    pub options: FormatOptions,
    pub indent_types: std.ArrayList(IndentType),
    pub top_level_span: std.ArrayList(SpanInfo),
    pub previous: std.ArrayList(PreviousTokens),

    pub static fn init(alloc: std.mem.Allocator, options: FormatOptions): Indentation {
        return Indentation {
            alloc: alloc,
            options: options,
            indent_types: std.ArrayList(IndentType).empty,
            top_level_span: std.ArrayList(SpanInfo).empty,
            previous: std.ArrayList(PreviousTokens).empty,
        };
    }

    pub fn deinit(*_) {
        _.indent_types.deinit(_.alloc);
        _.top_level_span.deinit(_.alloc);
        _.previous.deinit(_.alloc);
    }

    /// Compute the effective indentation depth (excluding `FoldedBlock` levels).
    pub fn indentLevel(folded: bool): usize {
        let mut_level: usize = 0;
        let mut_i: usize = 0;
        while (mut_i < _.indent_types.items.len) {
            if (_.indent_types.items[mut_i] != IndentType.FoldedBlock) {
                mut_level += 1;
            }
            mut_i += 1;
        }
        if (folded && mut_level > 0) {
            mut_level -= 1;
        }
        return mut_level;
    }

    /// Append the current indentation string directly onto `out`.
    pub fn appendIndent(out: *std.ArrayList(u8), out_alloc: std.mem.Allocator, folded: bool): !void {
        const level = _.indentLevel(folded);
        if (_.options.indent.kind == IndentKind.Tabs) {
            let mut_i: usize = 0;
            while (mut_i < level) {
                try out.append(out_alloc, '\t');
                mut_i += 1;
            }
        } else {
            const total_spaces = level * @as(usize, _.options.indent.count);
            let mut_i: usize = 0;
            while (mut_i < total_spaces) {
                try out.append(out_alloc, ' ');
                mut_i += 1;
            }
        }
    }

    /// Push a top-level clause indentation level along with its `SpanInfo`.
    pub fn increaseTopLevel(*_, span_info: SpanInfo): !void {
        try _.indent_types.append(_.alloc, IndentType.Top);
        try _.top_level_span.append(_.alloc, span_info);
    }

    /// Push a block (or folded block) indentation level and a fresh `PreviousTokens` slot.
    pub fn increaseBlockLevel(*_, folded: bool): !void {
        const kind = if (folded) IndentType.FoldedBlock else IndentType.Block;
        try _.indent_types.append(_.alloc, kind);
        try _.previous.append(_.alloc, PreviousTokens.default());
    }

    /// Pop the top indentation level if it is `IndentType.Top`.
    pub fn decreaseTopLevel(*_) {
        const n = _.indent_types.items.len;
        if (n > 0 && _.indent_types.items[n - 1] == IndentType.Top) {
            * = _.indent_types.pop();
            if (_.top_level_span.items.len > 0) {
                * = _.top_level_span.pop();
            }
            if (_.previous.items.len > 0) {
                * = _.previous.pop();
            }
        }
    }

    /// Pop indentation levels until a non-`Top` block level is popped.
    /// Returns `true` if the popped block was a `FoldedBlock`.
    pub fn decreaseBlockLevel(*_): bool {
        let mut_folded = false;
        while (_.indent_types.items.len > 0) {
            const kind = _.indent_types.pop().?;
            if (_.previous.items.len > 0) {
                * = _.previous.pop();
            }
            mut_folded = (kind == IndentType.FoldedBlock);
            if (kind != IndentType.Top) {
                break;
            } else {
                if (_.top_level_span.items.len > 0) {
                    * = _.top_level_span.pop();
                }
            }
        }
        return mut_folded;
    }

    /// Clear all indentation and previous-token state (called on `;` query separators).
    pub fn resetIndentation(*_) {
        _.indent_types.clearRetainingCapacity();
        _.top_level_span.clearRetainingCapacity();
        _.previous.clearRetainingCapacity();
    }

    /// Record the most recent reserved token at the current nesting level.
    pub fn setPreviousReserved(*_, token: Token): !void {
        const n = _.previous.items.len;
        if (n > 0) {
            _.previous.items[n - 1].reserved = token;
        } else {
            try _.previous.append(_.alloc, PreviousTokens {
                top_level_reserved: null,
                reserved: token,
            });
        }
    }

    /// Record the most recent top-level reserved token and its `SpanInfo`.
    pub fn setPreviousTopLevel(*_, token: Token, span_info: SpanInfo): !void {
        const n = _.previous.items.len;
        if (n > 0) {
            _.previous.items[n - 1].top_level_reserved = TopLevelEntry {
                token: token,
                span: span_info,
            };
        } else {
            try _.previous.append(_.alloc, PreviousTokens {
                top_level_reserved: TopLevelEntry {
                    token: token,
                    span: span_info,
                },
                reserved: token,
            });
        }
    }

    /// Return the most recent reserved token at the current nesting level, if any.
    pub fn previousReserved(): Token? {
        const n = _.previous.items.len;
        if (n == 0) { return null; }
        return _.previous.items[n - 1].reserved;
    }

    /// Return the most recent top-level reserved token and its `SpanInfo`, if any.
    pub fn previousTopLevelReserved(): TopLevelEntry? {
        const n = _.previous.items.len;
        if (n == 0) { return null; }
        return _.previous.items[n - 1].top_level_reserved;
    }

    /// Return the full span between the current and next top-level tokens.
    pub fn span(): usize {
        const n = _.top_level_span.items.len;
        if (n == 0) { return 0; }
        return _.top_level_span.items[n - 1].full_span;
    }
}

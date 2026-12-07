// Source: npm/astring@1.9.0 (https://github.com/davidbonnet/astring, MIT) | Upstream LOC: 1225 -> CP LOC: 1232 (100.6%)
const std = @import("std");

export {
    NO_NODE,
    NEEDS_PARENTHESES,
    CommentKind,
    Comment,
    SourcePos,
    LiteralKind,
    NodeKind,
    AstNode,
    operatorPrecedence,
    expressionPrecedence,
    AstArena,
} from "./ast.cp";

export {
    SourceMapMapping,
    SourceMapBuffer,
    GenerateOptions,
    State,
} from "./state.cp";

export {
    expressionNeedsParenthesis,
    hasCallExpression,
    generateNode,
} from "./generator.cp";

import { AstArena } from "./ast.cp";
import { GenerateOptions, State } from "./state.cp";
import { generateNode } from "./generator.cp";

/// Generates JavaScript source code from an ESTree AST rooted at `root_idx`.
pub fn generate(alloc: std.mem.Allocator, arena: *const AstArena, root_idx: usize, opts: GenerateOptions): ![]u8 {
    let state = State.init(alloc, opts);
    errdefer state.deinit();
    try generateNode(&state, arena, root_idx);
    return state.toOwnedSlice();
}

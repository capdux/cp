const std = @import("std");
import {
    AstArena,
    AstNode,
    NEEDS_PARENTHESES,
    NO_NODE,
    NodeKind,
    expressionPrecedence,
    operatorPrecedence,
} from "./ast.cp";
import { State } from "./state.cp";

pub fn expressionNeedsParenthesis(arena: *const AstArena, node_idx: usize, parent_idx: usize, is_right_hand: bool): bool {
    const node = arena.get(node_idx);
    const parent = arena.get(parent_idx);
    const node_prec = expressionPrecedence(node.kind);
    if (node_prec == NEEDS_PARENTHESES) return true;
    const parent_prec = expressionPrecedence(parent.kind);
    if (node_prec != parent_prec) {
        return (!is_right_hand && node_prec == 15 && parent_prec == 14) || node_prec < parent_prec;
    }
    if (node_prec != 10 && node_prec != 13 && node_prec != 14) return false;
    if (std.mem.eql(u8, node.operator, "**") && std.mem.eql(u8, parent.operator, "**")) {
        return !is_right_hand;
    }
    const op_prec = operatorPrecedence(node.operator);
    const parent_op_prec = operatorPrecedence(parent.operator);
    if (op_prec == parent_op_prec) {
        if (is_right_hand) {
            if (std.mem.eql(u8, parent.operator, "+") || std.mem.eql(u8, parent.operator, "*") ||
                std.mem.eql(u8, parent.operator, "&&") || std.mem.eql(u8, parent.operator, "||") ||
                std.mem.eql(u8, parent.operator, "&") || std.mem.eql(u8, parent.operator, "|") ||
                std.mem.eql(u8, parent.operator, "^")) {
                return !std.mem.eql(u8, node.operator, parent.operator);
            }
            return true;
        }
        return false;
    }
    return op_prec < parent_op_prec;
}

pub fn hasCallExpression(arena: *const AstArena, start_idx: usize): bool {
    let cur = start_idx;
    while (cur != NO_NODE) {
        const node = arena.get(cur);
        if (node.kind == .CallExpression) return true;
        if (node.kind == .MemberExpression) {
            cur = node.a;
        } else {
            return false;
        }
    }
    return false;
}

fn formatExpression(state: *State, arena: *const AstArena, node_idx: usize, parent_idx: usize, is_right_hand: bool): anyerror!void {
    if (expressionNeedsParenthesis(arena, node_idx, parent_idx, is_right_hand)) {
        try state.writeByte('(');
        try generateNode(state, arena, node_idx);
        try state.writeByte(')');
    } else {
        try generateNode(state, arena, node_idx);
    }
}

fn formatSequence(state: *State, arena: *const AstArena, nodes: []const usize): anyerror!void {
    try state.writeByte('(');
    for (i of 0..nodes.len) {
        if (i > 0) try state.write(", ");
        try generateNode(state, arena, nodes[i]);
    }
    try state.writeByte(')');
}

fn formatVariableDeclaration(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    const kind = if (node.decl_kind.len > 0) node.decl_kind else "var";
    try state.write(kind);
    try state.writeByte(' ');
    for (i of 0..node.children.len) {
        if (i > 0) try state.write(", ");
        try generateNode(state, arena, node.children[i]);
    }
}

fn formatStatementList(state: *State, arena: *const AstArena, stmts: []const usize): anyerror!void {
    for (stmt_idx of stmts) {
        const stmt = arena.get(stmt_idx);
        if (state.write_comments && stmt.comments.len > 0) {
            try state.formatComments(stmt.comments, state.indent_level);
        }
        try state.writeIndent();
        try generateNode(state, arena, stmt_idx);
        try state.writeLineEnd();
    }
}

fn formatBlockBody(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.writeByte('{');
    if (node.children.len > 0 || (state.write_comments && node.trailing_comments.len > 0)) {
        try state.writeLineEnd();
        state.indent_level += 1;
        try formatStatementList(state, arena, node.children);
        if (state.write_comments && node.trailing_comments.len > 0) {
            try state.formatComments(node.trailing_comments, state.indent_level);
        }
        state.indent_level -= 1;
        try state.writeIndent();
    }
    try state.writeByte('}');
}

fn formatPropertyKey(state: *State, arena: *const AstArena, key_idx: usize, computed: bool): anyerror!void {
    if (computed) {
        try state.writeByte('[');
        try generateNode(state, arena, key_idx);
        try state.writeByte(']');
    } else {
        try generateNode(state, arena, key_idx);
    }
}

fn formatFunctionHead(state: *State, arena: *const AstArena, node: *const AstNode, include_fn_kw: bool): anyerror!void {
    if (node.flag_async) try state.write("async ");
    if (include_fn_kw) {
        try state.write("function");
        if (node.flag_generator) try state.writeByte('*');
        if (node.a != NO_NODE) {
            try state.writeByte(' ');
            try generateNode(state, arena, node.a);
        }
    } else if (node.flag_generator) {
        try state.writeByte('*');
    }
    try formatSequence(state, arena, node.children);
    try state.writeByte(' ');
    if (node.b != NO_NODE) {
        try generateNode(state, arena, node.b);
    } else {
        try state.write("{}");
    }
}

fn formatClass(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("class");
    if (node.a != NO_NODE) {
        try state.writeByte(' ');
        try generateNode(state, arena, node.a);
    }
    if (node.b != NO_NODE) {
        try state.write(" extends ");
        try generateNode(state, arena, node.b);
    }
    try state.writeByte(' ');
    if (node.c != NO_NODE) {
        try generateNode(state, arena, node.c);
    } else {
        try state.write("{}");
    }
}

fn formatObjectLike(state: *State, arena: *const AstArena, props: []const usize): anyerror!void {
    try state.writeByte('{');
    if (props.len > 0) {
        try state.writeLineEnd();
        state.indent_level += 1;
        for (i of 0..props.len) {
            const prop = arena.get(props[i]);
            if (state.write_comments && prop.comments.len > 0) {
                try state.formatComments(prop.comments, state.indent_level);
            }
            try state.writeIndent();
            try generateNode(state, arena, props[i]);
            if (i + 1 < props.len) try state.writeByte(',');
            try state.writeLineEnd();
        }
        state.indent_level -= 1;
        try state.writeIndent();
    }
    try state.writeByte('}');
}

fn formatExpressionStatement(state: *State, arena: *const AstArena, expr_idx: usize): anyerror!void {
    const expr = arena.get(expr_idx);
    const prec = expressionPrecedence(expr.kind);
    const needs_parens = prec == NEEDS_PARENTHESES ||
        (expr.kind == .AssignmentExpression && expr.a != NO_NODE && arena.get(expr.a).kind == .ObjectPattern);
    if (needs_parens) {
        try state.writeByte('(');
        try generateNode(state, arena, expr_idx);
        try state.writeByte(')');
    } else {
        try generateNode(state, arena, expr_idx);
    }
    try state.writeByte(';');
}

fn formatBinaryOrLogical(state: *State, arena: *const AstArena, node_idx: usize, node: *const AstNode): anyerror!void {
    if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
    try state.writeByte(' ');
    try state.write(node.operator);
    try state.writeByte(' ');
    if (node.b != NO_NODE) try formatExpression(state, arena, node.b, node_idx, true);
}

fn formatForLoop(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("for (");
    if (node.a != NO_NODE) {
        const init_node = arena.get(node.a);
        if (init_node.kind == .VariableDeclaration) {
            try formatVariableDeclaration(state, arena, init_node);
        } else {
            try generateNode(state, arena, node.a);
        }
    }
    try state.writeByte(';');
    if (node.b != NO_NODE) {
        try state.writeByte(' ');
        try generateNode(state, arena, node.b);
    }
    try state.writeByte(';');
    if (node.c != NO_NODE) {
        try state.writeByte(' ');
        try generateNode(state, arena, node.c);
    }
    try state.write(") ");
    if (node.d != NO_NODE) try generateNode(state, arena, node.d);
}

fn formatForInOf(state: *State, arena: *const AstArena, node: *const AstNode, is_of: bool): anyerror!void {
    try state.write(if (is_of && node.flag_await) "for await (" else "for (");
    if (node.a != NO_NODE) {
        const left = arena.get(node.a);
        if (left.kind == .VariableDeclaration) {
            try formatVariableDeclaration(state, arena, left);
        } else {
            try generateNode(state, arena, node.a);
        }
    }
    try state.write(if (is_of) " of " else " in ");
    if (node.b != NO_NODE) try generateNode(state, arena, node.b);
    try state.write(") ");
    if (node.c != NO_NODE) try generateNode(state, arena, node.c);
}

fn formatSwitchStatement(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("switch (");
    if (node.a != NO_NODE) try generateNode(state, arena, node.a);
    try state.write(") {");
    if (node.children.len > 0) {
        try state.writeLineEnd();
        state.indent_level += 1;
        for (case_idx of node.children) {
            try state.writeIndent();
            try generateNode(state, arena, case_idx);
        }
        state.indent_level -= 1;
        try state.writeIndent();
    }
    try state.writeByte('}');
}

fn formatSwitchCase(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    if (node.a != NO_NODE) {
        try state.write("case ");
        try generateNode(state, arena, node.a);
        try state.writeByte(':');
    } else {
        try state.write("default:");
    }
    try state.writeLineEnd();
    if (node.children.len > 0) {
        state.indent_level += 1;
        try formatStatementList(state, arena, node.children);
        state.indent_level -= 1;
    }
}

fn formatTryStatement(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("try ");
    if (node.a != NO_NODE) try generateNode(state, arena, node.a);
    if (node.b != NO_NODE) {
        try state.writeByte(' ');
        try generateNode(state, arena, node.b);
    }
    if (node.c != NO_NODE) {
        try state.write(" finally ");
        try generateNode(state, arena, node.c);
    }
}

fn formatImportDeclaration(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("import ");
    if (node.children.len > 0) {
        let idx: usize = 0;
        let has_default_or_ns = false;
        while (idx < node.children.len) {
            const spec = arena.get(node.children[idx]);
            if (spec.kind == .ImportDefaultSpecifier || spec.kind == .ImportNamespaceSpecifier) {
                if (has_default_or_ns) try state.write(", ");
                try generateNode(state, arena, node.children[idx]);
                has_default_or_ns = true;
                idx += 1;
            } else {
                break;
            }
        }
        if (idx < node.children.len) {
            if (has_default_or_ns) try state.write(", ");
            try state.write("{");
            for (j of idx..node.children.len) {
                if (j > idx) try state.write(", ");
                try generateNode(state, arena, node.children[j]);
            }
            try state.write("}");
        }
        try state.write(" from ");
    }
    if (node.a != NO_NODE) try generateNode(state, arena, node.a);
    try state.writeByte(';');
}

fn formatExportNamedDeclaration(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.write("export ");
    if (node.a != NO_NODE) {
        try generateNode(state, arena, node.a);
        return;
    }
    try state.write("{");
    for (i of 0..node.children.len) {
        if (i > 0) try state.write(", ");
        try generateNode(state, arena, node.children[i]);
    }
    try state.write("}");
    if (node.b != NO_NODE) {
        try state.write(" from ");
        try generateNode(state, arena, node.b);
    }
    try state.writeByte(';');
}

fn formatArrowFunction(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    if (node.flag_async) try state.write("async ");
    if (node.children.len == 1 && arena.get(node.children[0]).kind == .Identifier) {
        try generateNode(state, arena, node.children[0]);
    } else {
        try formatSequence(state, arena, node.children);
    }
    try state.write(" => ");
    if (node.b != NO_NODE) {
        const body = arena.get(node.b);
        if (body.kind == .ObjectExpression) {
            try state.writeByte('(');
            try generateNode(state, arena, node.b);
            try state.writeByte(')');
        } else {
            try generateNode(state, arena, node.b);
        }
    } else {
        try state.write("{}");
    }
}

fn formatProperty(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    if (std.mem.eql(u8, node.decl_kind, "get") || std.mem.eql(u8, node.decl_kind, "set")) {
        try state.write(node.decl_kind);
        try state.writeByte(' ');
        if (node.a != NO_NODE) try formatPropertyKey(state, arena, node.a, node.flag_computed);
        if (node.b != NO_NODE) try formatFunctionHead(state, arena, arena.get(node.b), false);
        return;
    }
    if (node.flag_shorthand && node.a != NO_NODE) {
        try generateNode(state, arena, node.a);
        return;
    }
    if (node.a != NO_NODE) try formatPropertyKey(state, arena, node.a, node.flag_computed);
    try state.write(": ");
    if (node.b != NO_NODE) try generateNode(state, arena, node.b);
}

fn formatMethodDefinition(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    if (node.flag_static) try state.write("static ");
    if (std.mem.eql(u8, node.decl_kind, "get") || std.mem.eql(u8, node.decl_kind, "set")) {
        try state.write(node.decl_kind);
        try state.writeByte(' ');
    }
    const val = if (node.b != NO_NODE) arena.get(node.b) else null;
    if (v := val) {
        if (v.flag_async) try state.write("async ");
        if (v.flag_generator) try state.writeByte('*');
    }
    if (node.a != NO_NODE) try formatPropertyKey(state, arena, node.a, node.flag_computed);
    if (v := val) {
        try formatSequence(state, arena, v.children);
        try state.writeByte(' ');
        if (v.b != NO_NODE) try generateNode(state, arena, v.b) else try state.write("{}");
    }
}

fn formatTemplateLiteral(state: *State, arena: *const AstArena, node: *const AstNode): anyerror!void {
    try state.writeByte('`');
    for (i of 0..node.children.len) {
        const quasi = arena.get(node.children[i]);
        try state.write(quasi.raw);
        if (i < node.extra.len) {
            try state.write("${");
            try generateNode(state, arena, node.extra[i]);
            try state.writeByte('}');
        }
    }
    try state.writeByte('`');
}

/// Core recursive ESTree AST code generator dispatching all standard ES2022+ node kinds.
pub fn generateNode(state: *State, arena: *const AstArena, node_idx: usize): anyerror!void {
    const node = arena.get(node_idx);
    switch (node.kind) {
        .Program => {
            try formatStatementList(state, arena, node.children);
            if (state.write_comments && node.trailing_comments.len > 0) {
                try state.formatComments(node.trailing_comments, state.indent_level);
            }
        },
        .BlockStatement => try formatBlockBody(state, arena, node),
        .EmptyStatement => try state.writeByte(';'),
        .ExpressionStatement => {
            if (node.a != NO_NODE) try formatExpressionStatement(state, arena, node.a);
        },
        .IfStatement => {
            try state.write("if (");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.write(") ");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
            if (node.c != NO_NODE) {
                try state.write(" else ");
                try generateNode(state, arena, node.c);
            }
        },
        .LabeledStatement => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.write(": ");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .BreakStatement => {
            try state.write("break");
            if (node.a != NO_NODE) {
                try state.writeByte(' ');
                try generateNode(state, arena, node.a);
            }
            try state.writeByte(';');
        },
        .ContinueStatement => {
            try state.write("continue");
            if (node.a != NO_NODE) {
                try state.writeByte(' ');
                try generateNode(state, arena, node.a);
            }
            try state.writeByte(';');
        },
        .WithStatement => {
            try state.write("with (");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.write(") ");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .SwitchStatement => try formatSwitchStatement(state, arena, node),
        .SwitchCase => try formatSwitchCase(state, arena, node),
        .ReturnStatement => {
            try state.write("return");
            if (node.a != NO_NODE) {
                try state.writeByte(' ');
                try generateNode(state, arena, node.a);
            }
            try state.writeByte(';');
        },
        .ThrowStatement => {
            try state.write("throw ");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.writeByte(';');
        },
        .TryStatement => try formatTryStatement(state, arena, node),
        .CatchClause => {
            try state.write("catch");
            if (node.a != NO_NODE) {
                try state.write(" (");
                try generateNode(state, arena, node.a);
                try state.writeByte(')');
            }
            try state.writeByte(' ');
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .WhileStatement => {
            try state.write("while (");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.write(") ");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .DoWhileStatement => {
            try state.write("do ");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.write(" while (");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
            try state.write(");");
        },
        .ForStatement => try formatForLoop(state, arena, node),
        .ForInStatement => try formatForInOf(state, arena, node, false),
        .ForOfStatement => try formatForInOf(state, arena, node, true),
        .DebuggerStatement => try state.write("debugger;"),
        .FunctionDeclaration, .FunctionExpression => try formatFunctionHead(state, arena, node, true),
        .VariableDeclaration => {
            try formatVariableDeclaration(state, arena, node);
            try state.writeByte(';');
        },
        .VariableDeclarator => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            if (node.b != NO_NODE) {
                try state.write(" = ");
                try generateNode(state, arena, node.b);
            }
        },
        .ClassDeclaration, .ClassExpression => try formatClass(state, arena, node),
        .ClassBody => try formatBlockBody(state, arena, node),
        .MethodDefinition => try formatMethodDefinition(state, arena, node),
        .PropertyDefinition => {
            if (node.flag_static) try state.write("static ");
            if (node.a != NO_NODE) try formatPropertyKey(state, arena, node.a, node.flag_computed);
            if (node.b != NO_NODE) {
                try state.write(" = ");
                try generateNode(state, arena, node.b);
            }
            try state.writeByte(';');
        },
        .StaticBlock => {
            try state.write("static ");
            try formatBlockBody(state, arena, node);
        },
        .ImportDeclaration => try formatImportDeclaration(state, arena, node),
        .ImportSpecifier => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            if (node.b != NO_NODE && node.a != NO_NODE && !std.mem.eql(u8, arena.get(node.a).name, arena.get(node.b).name)) {
                try state.write(" as ");
                try generateNode(state, arena, node.b);
            }
        },
        .ImportDefaultSpecifier => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
        },
        .ImportNamespaceSpecifier => {
            try state.write("* as ");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
        },
        .ExportNamedDeclaration => try formatExportNamedDeclaration(state, arena, node),
        .ExportDefaultDeclaration => {
            try state.write("export default ");
            if (node.a != NO_NODE) {
                const decl = arena.get(node.a);
                try generateNode(state, arena, node.a);
                if (decl.kind != .FunctionDeclaration && decl.kind != .ClassDeclaration) {
                    try state.writeByte(';');
                }
            }
        },
        .ExportAllDeclaration => {
            try state.write("export *");
            if (node.b != NO_NODE) {
                try state.write(" as ");
                try generateNode(state, arena, node.b);
            }
            try state.write(" from ");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.writeByte(';');
        },
        .ExportSpecifier => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            if (node.b != NO_NODE && node.a != NO_NODE && !std.mem.eql(u8, arena.get(node.a).name, arena.get(node.b).name)) {
                try state.write(" as ");
                try generateNode(state, arena, node.b);
            }
        },
        .ThisExpression => try state.writeMapped("this", node),
        .Super => try state.writeMapped("super", node),
        .ArrayExpression, .ArrayPattern => {
            try state.writeByte('[');
            for (i of 0..node.children.len) {
                if (i > 0) try state.write(", ");
                if (node.children[i] != NO_NODE) try generateNode(state, arena, node.children[i]);
            }
            try state.writeByte(']');
        },
        .ObjectExpression => try formatObjectLike(state, arena, node.children),
        .ObjectPattern => {
            try state.writeByte('{');
            for (i of 0..node.children.len) {
                if (i > 0) try state.write(", ");
                try generateNode(state, arena, node.children[i]);
            }
            try state.writeByte('}');
        },
        .Property => try formatProperty(state, arena, node),
        .ArrowFunctionExpression => try formatArrowFunction(state, arena, node),
        .YieldExpression => {
            try state.write(if (node.flag_delegate) "yield*" else "yield");
            if (node.a != NO_NODE) {
                try state.writeByte(' ');
                try generateNode(state, arena, node.a);
            }
        },
        .AwaitExpression => {
            try state.write("await ");
            if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
        },
        .UnaryExpression => {
            try state.write(node.operator);
            if (node.operator.len > 1) try state.writeByte(' ');
            if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
        },
        .UpdateExpression => {
            if (node.flag_prefix) try state.write(node.operator);
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            if (!node.flag_prefix) try state.write(node.operator);
        },
        .BinaryExpression, .LogicalExpression => try formatBinaryOrLogical(state, arena, node_idx, node),
        .AssignmentExpression, .AssignmentPattern => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.writeByte(' ');
            try state.write(if (node.operator.len > 0) node.operator else "=");
            try state.writeByte(' ');
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .MemberExpression => {
            if (node.a != NO_NODE) {
                const obj = arena.get(node.a);
                const wrap_obj = expressionPrecedence(obj.kind) < expressionPrecedence(.MemberExpression) ||
                    (obj.kind == .Literal && obj.literal_kind == .Number);
                if (wrap_obj) {
                    try state.writeByte('(');
                    try generateNode(state, arena, node.a);
                    try state.writeByte(')');
                } else {
                    try generateNode(state, arena, node.a);
                }
            }
            if (node.flag_computed) {
                try state.write(if (node.flag_optional) "?.[" else "[");
                if (node.b != NO_NODE) try generateNode(state, arena, node.b);
                try state.writeByte(']');
            } else {
                try state.write(if (node.flag_optional) "?." else ".");
                if (node.b != NO_NODE) try generateNode(state, arena, node.b);
            }
        },
        .ConditionalExpression => {
            if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
            try state.write(" ? ");
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
            try state.write(" : ");
            if (node.c != NO_NODE) try generateNode(state, arena, node.c);
        },
        .CallExpression => {
            if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
            if (node.flag_optional) try state.write("?.");
            try formatSequence(state, arena, node.children);
        },
        .NewExpression => {
            try state.write("new ");
            if (node.a != NO_NODE) {
                const callee = arena.get(node.a);
                const needs_p = expressionPrecedence(callee.kind) < expressionPrecedence(.CallExpression) || hasCallExpression(arena, node.a);
                if (needs_p) {
                    try state.writeByte('(');
                    try generateNode(state, arena, node.a);
                    try state.writeByte(')');
                } else {
                    try generateNode(state, arena, node.a);
                }
            }
            try formatSequence(state, arena, node.children);
        },
        .SequenceExpression => try formatSequence(state, arena, node.children),
        .TemplateLiteral => try formatTemplateLiteral(state, arena, node),
        .TemplateElement => try state.write(node.raw),
        .TaggedTemplateExpression => {
            if (node.a != NO_NODE) try formatExpression(state, arena, node.a, node_idx, false);
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .ChainExpression => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
        },
        .ImportExpression => {
            try state.write("import(");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.writeByte(')');
        },
        .MetaProperty => {
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
            try state.writeByte('.');
            if (node.b != NO_NODE) try generateNode(state, arena, node.b);
        },
        .SpreadElement, .RestElement => {
            try state.write("...");
            if (node.a != NO_NODE) try generateNode(state, arena, node.a);
        },
        .Identifier => try state.writeMapped(node.name, node),
        .PrivateIdentifier => {
            try state.writeByte('#');
            try state.writeMapped(node.name, node);
        },
        .Literal => {
            if (node.literal_kind == .String) {
                try state.writeQuotedString(node.raw);
            } else {
                try state.writeMapped(node.raw, node);
            }
        },
    }
}

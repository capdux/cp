// Source: npm/jsep@1.6.0 (https://github.com/EricSmekens/jsep, MIT) | Upstream LOC: 1128 -> CP LOC: 1232 (109.2%)
const std = @import("std");
import { isDigit } from "cap:ascii";
import * as ast from "./ast.cp";
import * as cfg from "./config.cp";

export {
    COMPOUND,
    SEQUENCE_EXP,
    IDENTIFIER,
    MEMBER_EXP,
    LITERAL,
    THIS_EXP,
    CALL_EXP,
    UNARY_EXP,
    BINARY_EXP,
    ARRAY_EXP,
    CONDITIONAL_EXP,
    TAB_CODE,
    LF_CODE,
    CR_CODE,
    SPACE_CODE,
    PERIOD_CODE,
    COMMA_CODE,
    SQUOTE_CODE,
    DQUOTE_CODE,
    OPAREN_CODE,
    CPAREN_CODE,
    OBRACK_CODE,
    CBRACK_CODE,
    QUMARK_CODE,
    SEMCOL_CODE,
    COLON_CODE,
    JsepError,
    LiteralValue,
    CompoundExpr,
    SequenceExpr,
    IdentifierExpr,
    MemberExpr,
    LiteralExpr,
    CallExpr,
    UnaryExpr,
    BinaryExpr,
    ArrayExpr,
    ConditionalExpr,
    Expr,
    ParseErrorInfo,
    ParseResult,
    allocExpr,
} from "./ast.cp";

export {
    VERSION,
    DESCRIPTION,
    HookEnv,
    HookCallback,
    HookEntry,
    Hooks,
    PluginInitFn,
    Plugin,
    Plugins,
    JsepConfig,
} from "./config.cp";

struct BiopInfo {
    value: []const u8,
    prec: f64,
    right_a: bool,
}

union(enum) StackItem {
    expr: *ast.Expr,
    op: BiopInfo,
}

/// Core JavaScript Expression Parser (JSEP 1.6.0).
pub struct Jsep {
    pub expr: []const u8,
    pub index: usize,
    pub config: *const cfg.JsepConfig,
    pub arena: std.mem.Allocator,
    pub error_info: ast.ParseErrorInfo?,

    pub static fn init(arena: std.mem.Allocator, expr: []const u8, config: *const cfg.JsepConfig): Jsep {
        return Jsep{
            expr: expr,
            index: 0,
            config: config,
            arena: arena,
            error_info: null,
        };
    }

    pub static fn version(): []const u8 {
        return cfg.VERSION;
    }

    pub static fn toString(): []const u8 {
        return cfg.DESCRIPTION;
    }

    /// Returns the byte at `_.index`, or `0` if at/past end of expression.
    pub fn code(): u8 {
        if (_.index < _.expr.len) {
            return _.expr[_.index];
        }
        return 0;
    }

    /// Returns the byte at `pos`, or `0` if out of bounds.
    pub fn codeAt(pos: usize): u8 {
        if (pos < _.expr.len) {
            return _.expr[pos];
        }
        return 0;
    }

    fn fail(*_, err: ast.JsepError, message: []const u8): ast.JsepError {
        _.error_info = ast.ParseErrorInfo{
            message: message,
            index: _.index,
        };
        return err;
    }

    fn runHook(*_, name: []const u8, node: (*ast.Expr)?): ast.JsepError!(*ast.Expr)? {
        const cbs = _.config.hooks.getCallbacks(name);
        if (cbs.len == 0) return node;
        let env = cfg.HookEnv{
            node: node,
            expr: _.expr,
            index: &_.index,
            arena: _.arena,
        };
        try _.config.hooks.run(name, &env);
        return env.node;
    }

    fn searchHook(*_, name: []const u8): ast.JsepError!(*ast.Expr)? {
        const cbs = _.config.hooks.getCallbacks(name);
        if (cbs.len == 0) return null;
        let env = cfg.HookEnv{
            node: null,
            expr: _.expr,
            index: &_.index,
            arena: _.arena,
        };
        return try _.config.hooks.search(name, &env);
    }

    /// Advance `index` past all ASCII whitespace (`' '`, `'\t'`, `'\n'`, `'\r'`).
    pub fn gobbleSpaces(*_): ast.JsepError!void {
        let ch = _.code();
        while (
            ch == ast.SPACE_CODE
            || ch == ast.TAB_CODE
            || ch == ast.LF_CODE
            || ch == ast.CR_CODE
        ) {
            _.index += 1;
            ch = _.code();
        }
        * = try _.runHook("gobble-spaces", null);
    }

    /// Top-level parse method: parses all expressions and returns single or Compound node.
    pub fn parse(*_): ast.JsepError!*ast.Expr {
        * = try _.runHook("before-all", null);
        const nodes = try _.gobbleExpressions(null);

        let result_node: *ast.Expr = undefined;
        if (nodes.len == 1) {
            result_node = nodes[0];
        } else {
            result_node = try ast.allocExpr(_.arena, ast.Expr{
                compound: ast.CompoundExpr{ body: nodes },
            });
        }

        const hooked = try _.runHook("after-all", result_node);
        return hooked ?? result_node;
    }

    /// Parses zero or more expressions separated by `;`, `,`, or whitespace, optionally
    /// stopping when `until_code` is encountered.
    pub fn gobbleExpressions(*_, until_code: u8?): ast.JsepError![]*ast.Expr {
        let nodes: std.ArrayList(*ast.Expr) = .empty;

        while (_.index < _.expr.len) {
            const ch_i = _.code();
            if (ch_i == ast.SEMCOL_CODE || ch_i == ast.COMMA_CODE) {
                _.index += 1;
            } else {
                const node_opt = try _.gobbleExpression();
                if (node := node_opt) {
                    try nodes.append(_.arena, node);
                } else if (_.index < _.expr.len) {
                    if (stop := until_code) {
                        if (ch_i == stop) {
                            break;
                        }
                    }
                    return _.fail(ast.JsepError.UnexpectedToken, "Unexpected token");
                }
            }
        }

        return try nodes.toOwnedSlice(_.arena);
    }

    /// Main single-expression entry point (binary expression + ternary plugin + hooks).
    pub fn gobbleExpression(*_): ast.JsepError!(*ast.Expr)? {
        let node = try _.searchHook("gobble-expression");
        if (node == null) {
            node = try _.gobbleBinaryExpression();
        }
        try _.gobbleSpaces();

        // Built-in default ternary plugin: `test ? consequent : alternate`
        if (_.config.enable_ternary) {
            if (test_node := node) {
                if (_.code() == ast.QUMARK_CODE) {
                    node = try _.gobbleTernary(test_node);
                }
            }
        }

        return try _.runHook("after-expression", node);
    }

    fn gobbleTernary(*_, test_node: *ast.Expr): ast.JsepError!*ast.Expr {
        _.index += 1;
        const consequent_opt = try _.gobbleExpression();
        const consequent = consequent_opt ?? return _.fail(ast.JsepError.ExpectedExpression, "Expected expression");

        try _.gobbleSpaces();
        if (_.code() != ast.COLON_CODE) {
            return _.fail(ast.JsepError.ExpectedColon, "Expected :");
        }
        _.index += 1;

        const alternate_opt = try _.gobbleExpression();
        const alternate = alternate_opt ?? return _.fail(ast.JsepError.ExpectedExpression, "Expected expression");

        let cond_node = try ast.allocExpr(_.arena, ast.Expr{
            conditional: ast.ConditionalExpr{
                test_expr: test_node,
                consequent: consequent,
                alternate: alternate,
            },
        });

        // Operator precedence fixup for operators with precedence <= 0.9 (e.g. assignment)
        if (test_node.* == .binary && _.config.binaryPrecedence(test_node.binary.operator) <= 0.9) {
            let new_test = test_node;
            while (
                new_test.binary.right.* == .binary
                && _.config.binaryPrecedence(new_test.binary.right.binary.operator) <= 0.9
            ) {
                new_test = new_test.binary.right;
            }
            cond_node.conditional.test_expr = new_test.binary.right;
            new_test.binary.right = cond_node;
            return test_node;
        }

        return cond_node;
    }

    /// Searches for the longest matching binary operator at the current position.
    pub fn gobbleBinaryOp(*_): ast.JsepError!([]const u8)? {
        try _.gobbleSpaces();
        if (_.config.max_binop_len == 0 || _.index >= _.expr.len) {
            return null;
        }

        const avail = _.expr.len - _.index;
        let tc_len: usize = if (avail < _.config.max_binop_len) avail else _.config.max_binop_len;
        const first_code = _.code();
        const starts_ident = _.config.isIdentifierStart(first_code);

        while (tc_len > 0) {
            const to_check = _.expr[_.index .. _.index + tc_len];
            if (_.config.binary_ops.contains(to_check)) {
                const boundary_ok = !starts_ident
                    || (_.index + tc_len < _.expr.len && !_.config.isIdentifierPart(_.expr[_.index + tc_len]));
                if (boundary_ok) {
                    _.index += tc_len;
                    return to_check;
                }
            }
            tc_len -= 1;
        }
        return null;
    }

    /// Parses a binary expression with full operator precedence and associativity.
    pub fn gobbleBinaryExpression(*_): ast.JsepError!(*ast.Expr)? {
        const left_opt = try _.gobbleToken();
        const left = left_opt ?? return null;

        let biop_opt = try _.gobbleBinaryOp();
        const first_biop = biop_opt ?? return left;

        let biop_info = BiopInfo{
            value: first_biop,
            prec: _.config.binaryPrecedence(first_biop),
            right_a: _.config.isRightAssociative(first_biop),
        };

        const right_opt = try _.gobbleToken();
        const right = right_opt ?? return _.fail(ast.JsepError.ExpectedExpression, "Expected expression after binary op");

        let stack: std.ArrayList(StackItem) = .empty;
        try stack.append(_.arena, StackItem{ expr: left });
        try stack.append(_.arena, StackItem{ op: biop_info });
        try stack.append(_.arena, StackItem{ expr: right });

        while (next_biop := try _.gobbleBinaryOp()) {
            const prec = _.config.binaryPrecedence(next_biop);
            if (prec == 0.0) {
                _.index -= next_biop.len;
                break;
            }

            const cur_info = BiopInfo{
                value: next_biop,
                prec: prec,
                right_a: _.config.isRightAssociative(next_biop),
            };

            // Reduce top of stack according to precedence & associativity
            while (stack.items.len > 2) {
                const prev = stack.items[stack.items.len - 2].op;
                const should_reduce = if (cur_info.right_a && prev.right_a)
                    prec > prev.prec
                else
                    prec <= prev.prec;
                if (!should_reduce) break;

                const rhs = stack.pop().?.expr;
                const op_val = stack.pop().?.op.value;
                const lhs = stack.pop().?.expr;
                const bin_node = try ast.allocExpr(_.arena, ast.Expr{
                    binary: ast.BinaryExpr{
                        operator: op_val,
                        left: lhs,
                        right: rhs,
                    },
                });
                try stack.append(_.arena, StackItem{ expr: bin_node });
            }

            const next_rhs_opt = try _.gobbleToken();
            const next_rhs = next_rhs_opt ?? return _.fail(ast.JsepError.ExpectedExpression, "Expected expression after binary op");

            try stack.append(_.arena, StackItem{ op: cur_info });
            try stack.append(_.arena, StackItem{ expr: next_rhs });
        }

        let i: usize = stack.items.len - 1;
        let acc = stack.items[i].expr;
        while (i > 1) {
            const op_val = stack.items[i - 1].op.value;
            const lhs = stack.items[i - 2].expr;
            acc = try ast.allocExpr(_.arena, ast.Expr{
                binary: ast.BinaryExpr{
                    operator: op_val,
                    left: lhs,
                    right: acc,
                },
            });
            i -= 2;
        }

        return acc;
    }

    /// Parses an individual token (literal, identifier, unary op, array, group) and its property chain.
    pub fn gobbleToken(*_): ast.JsepError!(*ast.Expr)? {
        try _.gobbleSpaces();
        if (hooked := try _.searchHook("gobble-token")) {
            return try _.runHook("after-token", hooked);
        }

        const ch = _.code();
        if (isDigit(ch) || ch == ast.PERIOD_CODE) {
            return try _.gobbleNumericLiteral();
        }

        let node: (*ast.Expr)? = null;

        if (ch == ast.SQUOTE_CODE || ch == ast.DQUOTE_CODE) {
            node = try _.gobbleStringLiteral();
        } else if (ch == ast.OBRACK_CODE) {
            node = try _.gobbleArray();
        } else {
            // Try matching unary operators (longest first)
            if (_.config.max_unop_len > 0 && _.index < _.expr.len) {
                const avail = _.expr.len - _.index;
                let tc_len: usize = if (avail < _.config.max_unop_len) avail else _.config.max_unop_len;
                const starts_ident = _.config.isIdentifierStart(ch);

                while (tc_len > 0) {
                    const to_check = _.expr[_.index .. _.index + tc_len];
                    if (_.config.unary_ops.contains(to_check)) {
                        const boundary_ok = !starts_ident
                            || (_.index + tc_len < _.expr.len && !_.config.isIdentifierPart(_.expr[_.index + tc_len]));
                        if (boundary_ok) {
                            _.index += tc_len;
                            const arg_opt = try _.gobbleToken();
                            const arg = arg_opt ?? return _.fail(ast.JsepError.MissingUnaryOpArgument, "missing unaryOp argument");
                            const un_node = try ast.allocExpr(_.arena, ast.Expr{
                                unary: ast.UnaryExpr{
                                    operator: to_check,
                                    argument: arg,
                                    prefix: true,
                                },
                            });
                            return try _.runHook("after-token", un_node);
                        }
                    }
                    tc_len -= 1;
                }
            }

            if (_.config.isIdentifierStart(ch)) {
                const ident = try _.gobbleIdentifier();
                const name = ident.identifier.name;
                if (lit_val := _.config.literals.get(name)) {
                    node = try ast.allocExpr(_.arena, ast.Expr{
                        literal: ast.LiteralExpr{
                            value: lit_val,
                            raw: name,
                        },
                    });
                } else if (std.mem.eql(u8, name, _.config.this_str)) {
                    node = try ast.allocExpr(_.arena, ast.Expr{ this_expr: {} });
                } else {
                    node = ident;
                }
            } else if (ch == ast.OPAREN_CODE) {
                node = try _.gobbleGroup();
            }
        }

        if (node == null) {
            return try _.runHook("after-token", null);
        }

        const with_props = try _.gobbleTokenProperty(node.?);
        return try _.runHook("after-token", with_props);
    }

    /// Parses member access (`.a`, `[b]`, `?.a`, `?.[b]`) and function calls (`(x)`, `?.(x)`).
    pub fn gobbleTokenProperty(*_, start_node: *ast.Expr): ast.JsepError!*ast.Expr {
        let node = start_node;
        try _.gobbleSpaces();

        let ch = _.code();
        while (
            ch == ast.PERIOD_CODE
            || ch == ast.OBRACK_CODE
            || ch == ast.OPAREN_CODE
            || ch == ast.QUMARK_CODE
        ) {
            let optional = false;
            if (ch == ast.QUMARK_CODE) {
                if (_.codeAt(_.index + 1) != ast.PERIOD_CODE) {
                    break;
                }
                optional = true;
                _.index += 2;
                try _.gobbleSpaces();
                ch = _.code();
            }
            _.index += 1;

            if (ch == ast.OBRACK_CODE) {
                const prop_opt = try _.gobbleExpression();
                const prop = prop_opt ?? return _.fail(ast.JsepError.UnexpectedToken, "Unexpected token");
                node = try ast.allocExpr(_.arena, ast.Expr{
                    member: ast.MemberExpr{
                        computed: true,
                        object: node,
                        property: prop,
                        optional: optional,
                    },
                });
                try _.gobbleSpaces();
                ch = _.code();
                if (ch != ast.CBRACK_CODE) {
                    return _.fail(ast.JsepError.UnclosedBracket, "Unclosed [");
                }
                _.index += 1;
            } else if (ch == ast.OPAREN_CODE) {
                const args = try _.gobbleArguments(ast.CPAREN_CODE);
                let call_args: std.ArrayList(*ast.Expr) = .empty;
                for (a of args) {
                    if (expr_ptr := a) {
                        try call_args.append(_.arena, expr_ptr);
                    }
                }
                node = try ast.allocExpr(_.arena, ast.Expr{
                    call: ast.CallExpr{
                        callee: node,
                        arguments: try call_args.toOwnedSlice(_.arena),
                        optional: optional,
                    },
                });
            } else if (ch == ast.PERIOD_CODE || optional) {
                if (optional) {
                    _.index -= 1;
                }
                try _.gobbleSpaces();
                const prop = try _.gobbleIdentifier();
                node = try ast.allocExpr(_.arena, ast.Expr{
                    member: ast.MemberExpr{
                        computed: false,
                        object: node,
                        property: prop,
                        optional: optional,
                    },
                });
            }

            try _.gobbleSpaces();
            ch = _.code();
        }

        return node;
    }

    /// Parses decimal, floating-point, and scientific-notation numeric literals (`12`, `3.4`, `.5`, `1e-3`).
    pub fn gobbleNumericLiteral(*_): ast.JsepError!*ast.Expr {
        const start = _.index;

        while (isDigit(_.code())) {
            _.index += 1;
        }

        if (_.code() == ast.PERIOD_CODE) {
            _.index += 1;
            while (isDigit(_.code())) {
                _.index += 1;
            }
        }

        let ch = _.code();
        if (ch == 'e' || ch == 'E') {
            _.index += 1;
            ch = _.code();
            if (ch == '+' || ch == '-') {
                _.index += 1;
            }
            while (isDigit(_.code())) {
                _.index += 1;
            }
            if (_.index == 0 || !isDigit(_.expr[_.index - 1])) {
                return _.fail(ast.JsepError.ExpectedExponent, "Expected exponent");
            }
        }

        const raw = _.expr[start.._.index];
        const ch_code = _.code();

        if (_.config.isIdentifierStart(ch_code)) {
            return _.fail(ast.JsepError.InvalidIdentifierStart, "Variable names cannot start with a number");
        } else if (ch_code == ast.PERIOD_CODE || (raw.len == 1 && raw[0] == ast.PERIOD_CODE)) {
            return _.fail(ast.JsepError.UnexpectedPeriod, "Unexpected period");
        }

        const val = std.fmt.parseFloat(f64, raw) catch return _.fail(ast.JsepError.UnexpectedToken, "Invalid numeric literal");
        return try ast.allocExpr(_.arena, ast.Expr{
            literal: ast.LiteralExpr{
                value: ast.LiteralValue{ number: val },
                raw: raw,
            },
        });
    }

    /// Parses single- or double-quoted string literals with standard escape sequences.
    pub fn gobbleStringLiteral(*_): ast.JsepError!*ast.Expr {
        let buf: std.ArrayList(u8) = .empty;
        const start_index = _.index;
        const quote = _.expr[_.index];
        _.index += 1;
        let closed = false;

        while (_.index < _.expr.len) {
            let ch = _.expr[_.index];
            _.index += 1;

            if (ch == quote) {
                closed = true;
                break;
            } else if (ch == '\\') {
                if (_.index >= _.expr.len) break;
                ch = _.expr[_.index];
                _.index += 1;
                switch (ch) {
                    'n' => try buf.append(_.arena, '\n'),
                    'r' => try buf.append(_.arena, '\r'),
                    't' => try buf.append(_.arena, '\t'),
                    'b' => try buf.append(_.arena, 0x08),
                    'f' => try buf.append(_.arena, 0x0C),
                    'v' => try buf.append(_.arena, 0x0B),
                    else => try buf.append(_.arena, ch),
                }
            } else {
                try buf.append(_.arena, ch);
            }
        }

        if (!closed) {
            return _.fail(ast.JsepError.UnclosedQuote, "Unclosed quote");
        }

        const str_val = try buf.toOwnedSlice(_.arena);
        return try ast.allocExpr(_.arena, ast.Expr{
            literal: ast.LiteralExpr{
                value: ast.LiteralValue{ str: str_val },
                raw: _.expr[start_index.._.index],
            },
        });
    }

    /// Parses an identifier (`foo`, `_value`, `$x1`).
    pub fn gobbleIdentifier(*_): ast.JsepError!*ast.Expr {
        const start = _.index;
        const ch = _.code();

        if (_.config.isIdentifierStart(ch)) {
            _.index += 1;
        } else {
            return _.fail(ast.JsepError.UnexpectedToken, "Unexpected character in identifier");
        }

        while (_.index < _.expr.len) {
            if (_.config.isIdentifierPart(_.code())) {
                _.index += 1;
            } else {
                break;
            }
        }

        return try ast.allocExpr(_.arena, ast.Expr{
            identifier: ast.IdentifierExpr{
                name: _.expr[start.._.index],
            },
        });
    }

    /// Parses comma-separated arguments for function calls `(...)` or array literals `[...]`.
    pub fn gobbleArguments(*_, termination: u8): ast.JsepError![](*ast.Expr)? {
        let args: std.ArrayList((*ast.Expr)?) = .empty;
        let closed = false;
        let separator_count: usize = 0;

        while (_.index < _.expr.len) {
            try _.gobbleSpaces();
            const ch_i = _.code();

            if (ch_i == termination) {
                closed = true;
                _.index += 1;

                if (termination == ast.CPAREN_CODE && separator_count > 0 && separator_count >= args.items.len) {
                    return _.fail(ast.JsepError.UnexpectedToken, "Unexpected closing parenthesis");
                }
                break;
            } else if (ch_i == ast.COMMA_CODE) {
                _.index += 1;
                separator_count += 1;

                if (separator_count != args.items.len) {
                    if (termination == ast.CPAREN_CODE) {
                        return _.fail(ast.JsepError.UnexpectedToken, "Unexpected token ,");
                    } else if (termination == ast.CBRACK_CODE) {
                        while (args.items.len < separator_count) {
                            try args.append(_.arena, null);
                        }
                    }
                }
            } else if (args.items.len != separator_count && separator_count != 0) {
                return _.fail(ast.JsepError.ExpectedComma, "Expected comma");
            } else {
                const node_opt = try _.gobbleExpression();
                const node = node_opt ?? return _.fail(ast.JsepError.ExpectedComma, "Expected comma");
                if (node.isCompound()) {
                    return _.fail(ast.JsepError.ExpectedComma, "Expected comma");
                }
                try args.append(_.arena, node);
            }
        }

        if (!closed) {
            return _.fail(ast.JsepError.UnexpectedToken, "Expected closing delimiter");
        }

        return try args.toOwnedSlice(_.arena);
    }

    /// Parses a parenthesized expression or sequence `(a, b)`.
    pub fn gobbleGroup(*_): ast.JsepError!(*ast.Expr)? {
        _.index += 1;
        const nodes = try _.gobbleExpressions(ast.CPAREN_CODE);
        if (_.code() == ast.CPAREN_CODE) {
            _.index += 1;
            if (nodes.len == 1) {
                return nodes[0];
            } else if (nodes.len == 0) {
                return null;
            } else {
                return try ast.allocExpr(_.arena, ast.Expr{
                    sequence: ast.SequenceExpr{ expressions: nodes },
                });
            }
        }
        return _.fail(ast.JsepError.UnclosedParen, "Unclosed (");
    }

    /// Parses an array literal `[1, 2, 3]` (including sparse arrays `[1,,3]`).
    pub fn gobbleArray(*_): ast.JsepError!*ast.Expr {
        _.index += 1;
        const elems = try _.gobbleArguments(ast.CBRACK_CODE);
        return try ast.allocExpr(_.arena, ast.Expr{
            array: ast.ArrayExpr{ elements: elems },
        });
    }
}

/// Parse an expression string using a custom `JsepConfig`.
pub fn parseWithConfig(alloc: std.mem.Allocator, expr: []const u8, config: *const cfg.JsepConfig): ast.JsepError!ast.ParseResult {
    let arena = std.heap.ArenaAllocator.init(alloc);
    errdefer arena.deinit();
    let parser = Jsep.init(arena.allocator(), expr, config);
    const root = try parser.parse();
    return ast.ParseResult{
        arena: arena,
        expr: root,
    };
}

/// Parse an expression string using the default JSEP 1.6.0 configuration.
pub fn parse(alloc: std.mem.Allocator, expr: []const u8): ast.JsepError!ast.ParseResult {
    let config = try cfg.JsepConfig.initDefault(alloc);
    defer config.deinit(alloc);
    return try parseWithConfig(alloc, expr, &config);
}

const std = @import("std");

pub const NO_NODE: usize = std.math.maxInt(usize);
pub const NEEDS_PARENTHESES: u8 = 17;

pub enum CommentKind { Line, Block }

pub struct Comment {
    kind: CommentKind;
    value: []const u8;
}

pub struct SourcePos {
    line: u32;
    column: u32;
}

pub enum LiteralKind {
    String,
    Number,
    Boolean,
    Null,
    Raw,
    RegExp,
    BigInt,
}

pub enum NodeKind {
    Program,
    BlockStatement,
    EmptyStatement,
    ExpressionStatement,
    IfStatement,
    LabeledStatement,
    BreakStatement,
    ContinueStatement,
    WithStatement,
    SwitchStatement,
    SwitchCase,
    ReturnStatement,
    ThrowStatement,
    TryStatement,
    CatchClause,
    WhileStatement,
    DoWhileStatement,
    ForStatement,
    ForInStatement,
    ForOfStatement,
    DebuggerStatement,
    FunctionDeclaration,
    VariableDeclaration,
    VariableDeclarator,
    ClassDeclaration,
    ClassExpression,
    ClassBody,
    MethodDefinition,
    PropertyDefinition,
    StaticBlock,
    ImportDeclaration,
    ImportSpecifier,
    ImportDefaultSpecifier,
    ImportNamespaceSpecifier,
    ExportNamedDeclaration,
    ExportDefaultDeclaration,
    ExportAllDeclaration,
    ExportSpecifier,
    ThisExpression,
    Super,
    ArrayExpression,
    ObjectExpression,
    Property,
    FunctionExpression,
    ArrowFunctionExpression,
    YieldExpression,
    AwaitExpression,
    UnaryExpression,
    UpdateExpression,
    BinaryExpression,
    AssignmentExpression,
    LogicalExpression,
    MemberExpression,
    ConditionalExpression,
    CallExpression,
    NewExpression,
    SequenceExpression,
    TemplateLiteral,
    TemplateElement,
    TaggedTemplateExpression,
    ChainExpression,
    ImportExpression,
    MetaProperty,
    SpreadElement,
    RestElement,
    AssignmentPattern,
    ArrayPattern,
    ObjectPattern,
    Identifier,
    PrivateIdentifier,
    Literal,
}

pub struct AstNode {
    kind: NodeKind;
    name: []const u8 = "";
    operator: []const u8 = "";
    decl_kind: []const u8 = "";
    raw: []const u8 = "";
    literal_kind: LiteralKind = .Raw;
    flag_async: bool = false;
    flag_generator: bool = false;
    flag_computed: bool = false;
    flag_shorthand: bool = false;
    flag_prefix: bool = true;
    flag_optional: bool = false;
    flag_static: bool = false;
    flag_delegate: bool = false;
    flag_tail: bool = false;
    flag_await: bool = false;
    flag_expression: bool = false;
    a: usize = NO_NODE;
    b: usize = NO_NODE;
    c: usize = NO_NODE;
    d: usize = NO_NODE;
    children: []const usize = &.{};
    extra: []const usize = &.{};
    comments: []const Comment = &.{};
    trailing_comments: []const Comment = &.{};
    loc: SourcePos? = null;
}

/// Precedence table for binary and logical operators (mirrors astring OPERATOR_PRECEDENCE).
pub fn operatorPrecedence(op: []const u8): u8 {
    if (std.mem.eql(u8, op, "||") || std.mem.eql(u8, op, "??")) return 3;
    if (std.mem.eql(u8, op, "&&")) return 4;
    if (std.mem.eql(u8, op, "|")) return 5;
    if (std.mem.eql(u8, op, "^")) return 6;
    if (std.mem.eql(u8, op, "&")) return 7;
    if (std.mem.eql(u8, op, "==") || std.mem.eql(u8, op, "!=") || std.mem.eql(u8, op, "===") || std.mem.eql(u8, op, "!==")) return 8;
    if (std.mem.eql(u8, op, "<") || std.mem.eql(u8, op, ">") || std.mem.eql(u8, op, "<=") || std.mem.eql(u8, op, ">=") ||
        std.mem.eql(u8, op, "in") || std.mem.eql(u8, op, "instanceof")) return 9;
    if (std.mem.eql(u8, op, "<<") || std.mem.eql(u8, op, ">>") || std.mem.eql(u8, op, ">>>")) return 10;
    if (std.mem.eql(u8, op, "+") || std.mem.eql(u8, op, "-")) return 11;
    if (std.mem.eql(u8, op, "*") || std.mem.eql(u8, op, "%") || std.mem.eql(u8, op, "/")) return 12;
    if (std.mem.eql(u8, op, "**")) return 13;
    return 0;
}

/// Precedence table for ESTree expression nodes (mirrors astring EXPRESSIONS_PRECEDENCE).
pub fn expressionPrecedence(kind: NodeKind): u8 {
    return switch (kind) {
        .ArrayExpression, .TaggedTemplateExpression, .ThisExpression, .Identifier,
        .PrivateIdentifier, .Literal, .TemplateLiteral, .Super, .SequenceExpression => 20,
        .MemberExpression, .CallExpression, .NewExpression, .ChainExpression, .ImportExpression, .MetaProperty => 19,
        .FunctionExpression, .ClassExpression, .ObjectExpression => NEEDS_PARENTHESES,
        .UpdateExpression => 16,
        .UnaryExpression, .AwaitExpression => 15,
        .BinaryExpression, .LogicalExpression => 10,
        .ConditionalExpression => 4,
        .ArrowFunctionExpression, .AssignmentExpression, .YieldExpression => 3,
        .RestElement, .SpreadElement => 0,
        else => 20,
    };
}

/// Arena storing ESTree AST nodes and child index slices with deterministic cleanup.
pub struct AstArena {
    alloc: std.mem.Allocator;
    nodes: std.ArrayList(AstNode);
    owned_slices: std.ArrayList([]usize);
    owned_comments: std.ArrayList([]Comment);

    pub static fn init(alloc: std.mem.Allocator): AstArena {
        return AstArena {
            alloc: alloc,
            nodes: .empty,
            owned_slices: .empty,
            owned_comments: .empty,
        };
    }

    pub fn deinit(*_) {
        for (s of _.owned_slices.items) unsafe { _.alloc.free(s); }
        _.owned_slices.deinit(_.alloc);
        for (c of _.owned_comments.items) unsafe { _.alloc.free(c); }
        _.owned_comments.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    pub fn add(*_, node: AstNode): !usize {
        const idx = _.nodes.items.len;
        try _.nodes.append(_.alloc, node);
        return idx;
    }

    pub fn get(idx: usize): *const AstNode {
        const items = _.nodes.items;
        return &items[idx];
    }

    pub fn getMut(*_, idx: usize): *AstNode {
        return &_.nodes.items[idx];
    }

    pub fn slice(*_, items: []const usize): ![]const usize {
        const copy = try unsafe { _.alloc.dupe(usize, items) };
        try _.owned_slices.append(_.alloc, copy);
        return copy;
    }

    pub fn commentsSlice(*_, items: []const Comment): ![]const Comment {
        const copy = try unsafe { _.alloc.dupe(Comment, items) };
        try _.owned_comments.append(_.alloc, copy);
        return copy;
    }

    pub fn ident(*_, name: []const u8): !usize {
        return _.add(AstNode { kind: .Identifier, name: name });
    }

    pub fn strLit(*_, val: []const u8): !usize {
        return _.add(AstNode { kind: .Literal, raw: val, literal_kind: .String });
    }

    pub fn numLit(*_, raw_num: []const u8): !usize {
        return _.add(AstNode { kind: .Literal, raw: raw_num, literal_kind: .Number });
    }

    pub fn boolLit(*_, b: bool): !usize {
        return _.add(AstNode { kind: .Literal, raw: if (b) "true" else "false", literal_kind: .Boolean });
    }

    pub fn nullLit(*_): !usize {
        return _.add(AstNode { kind: .Literal, raw: "null", literal_kind: .Null });
    }

    pub fn binary(*_, op: []const u8, left: usize, right: usize): !usize {
        return _.add(AstNode { kind: .BinaryExpression, operator: op, a: left, b: right });
    }

    pub fn call(*_, callee: usize, args: []const usize): !usize {
        const sl = try _.slice(args);
        return _.add(AstNode { kind: .CallExpression, a: callee, children: sl });
    }

    pub fn member(*_, obj: usize, prop: usize, computed: bool): !usize {
        return _.add(AstNode { kind: .MemberExpression, a: obj, b: prop, flag_computed: computed });
    }

    pub fn exprStmt(*_, expr: usize): !usize {
        return _.add(AstNode { kind: .ExpressionStatement, a: expr });
    }

    pub fn block(*_, stmts: []const usize): !usize {
        const sl = try _.slice(stmts);
        return _.add(AstNode { kind: .BlockStatement, children: sl });
    }

    pub fn program(*_, stmts: []const usize): !usize {
        const sl = try _.slice(stmts);
        return _.add(AstNode { kind: .Program, children: sl });
    }
}

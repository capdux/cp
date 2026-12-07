// AST types, node constants, and error types for jsep (npm/jsep@1.6.0)
const std = @import("std");

// Node Type Names (matching Jsep static constants)
pub const COMPOUND: []const u8 = "Compound";
pub const SEQUENCE_EXP: []const u8 = "SequenceExpression";
pub const IDENTIFIER: []const u8 = "Identifier";
pub const MEMBER_EXP: []const u8 = "MemberExpression";
pub const LITERAL: []const u8 = "Literal";
pub const THIS_EXP: []const u8 = "ThisExpression";
pub const CALL_EXP: []const u8 = "CallExpression";
pub const UNARY_EXP: []const u8 = "UnaryExpression";
pub const BINARY_EXP: []const u8 = "BinaryExpression";
pub const ARRAY_EXP: []const u8 = "ArrayExpression";
pub const CONDITIONAL_EXP: []const u8 = "ConditionalExpression";

// Character Code Constants
pub const TAB_CODE: u8 = 9;
pub const LF_CODE: u8 = 10;
pub const CR_CODE: u8 = 13;
pub const SPACE_CODE: u8 = 32;
pub const PERIOD_CODE: u8 = 46; // '.'
pub const COMMA_CODE: u8 = 44;  // ','
pub const SQUOTE_CODE: u8 = 39; // single quote
pub const DQUOTE_CODE: u8 = 34; // double quote
pub const OPAREN_CODE: u8 = 40; // '('
pub const CPAREN_CODE: u8 = 41; // ')'
pub const OBRACK_CODE: u8 = 91; // '['
pub const CBRACK_CODE: u8 = 93; // ']'
pub const QUMARK_CODE: u8 = 63; // '?'
pub const SEMCOL_CODE: u8 = 59; // ';'
pub const COLON_CODE: u8 = 58;  // ':'

pub const JsepError = error{
    UnexpectedToken,
    ExpectedExpression,
    MissingUnaryOpArgument,
    UnclosedBracket,
    UnclosedParen,
    UnclosedQuote,
    ExpectedExponent,
    InvalidIdentifierStart,
    UnexpectedPeriod,
    ExpectedComma,
    ExpectedColon,
    InvalidPlugin,
    OutOfMemory,
};

pub union(enum) LiteralValue {
    number: f64,
    str: []const u8,
    boolean: bool,
    null_val: void,
}

pub struct CompoundExpr {
    pub body: []*Expr,
}

pub struct SequenceExpr {
    pub expressions: []*Expr,
}

pub struct IdentifierExpr {
    pub name: []const u8,
}

pub struct MemberExpr {
    pub computed: bool,
    pub object: *Expr,
    pub property: *Expr,
    pub optional: bool,
}

pub struct LiteralExpr {
    pub value: LiteralValue,
    pub raw: []const u8,
}

pub struct CallExpr {
    pub callee: *Expr,
    pub arguments: []*Expr,
    pub optional: bool,
}

pub struct UnaryExpr {
    pub operator: []const u8,
    pub argument: *Expr,
    pub prefix: bool,
}

pub struct BinaryExpr {
    pub operator: []const u8,
    pub left: *Expr,
    pub right: *Expr,
}

pub struct ArrayExpr {
    pub elements: [](*Expr)?,
}

pub struct ConditionalExpr {
    pub test_expr: *Expr,
    pub consequent: *Expr,
    pub alternate: *Expr,
}

pub union(enum) Expr {
    compound: CompoundExpr,
    sequence: SequenceExpr,
    identifier: IdentifierExpr,
    member: MemberExpr,
    literal: LiteralExpr,
    this_expr: void,
    call: CallExpr,
    unary: UnaryExpr,
    binary: BinaryExpr,
    array: ArrayExpr,
    conditional: ConditionalExpr,

    pub fn typeName(): []const u8 {
        switch (_.*) {
            .compound => return COMPOUND,
            .sequence => return SEQUENCE_EXP,
            .identifier => return IDENTIFIER,
            .member => return MEMBER_EXP,
            .literal => return LITERAL,
            .this_expr => return THIS_EXP,
            .call => return CALL_EXP,
            .unary => return UNARY_EXP,
            .binary => return BINARY_EXP,
            .array => return ARRAY_EXP,
            .conditional => return CONDITIONAL_EXP,
        }
    }

    pub fn isCompound(): bool {
        switch (_.*) {
            .compound => return true,
            else => return false,
        }
    }
}

pub struct ParseErrorInfo {
    pub message: []const u8,
    pub index: usize,
}

/// Owns the arena allocator backing all AST nodes returned by `parse`.
pub struct ParseResult {
    pub arena: std.heap.ArenaAllocator,
    pub expr: *Expr,

    pub fn deinit(*_) {
        _.arena.deinit();
    }
}

pub fn allocExpr(arena: std.mem.Allocator, value: Expr): !*Expr {
    let ptr = try arena.create(Expr);
    ptr.* = value;
    return ptr;
}

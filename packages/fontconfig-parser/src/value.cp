// packages/fontconfig-parser/src/value.cp — Expressions, operators, and runtime typed values
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/types/value.rs` & `src/types/config.rs`

import { Constant } from "./constant.cp";
import { PropertyKind } from "./property.cp";

const std = @import("std");

/// Represents either a single integer codepoint or an inclusive `[start, end]` range.
pub enum IntOrRangeKind {
    Int,
    Range,
}

pub struct IntOrRange {
    kind: IntOrRangeKind = IntOrRangeKind.Int;
    start: u32 = 0;
    end: u32 = 0;

    pub static fn single(v: u32): IntOrRange {
        return IntOrRange{ kind: IntOrRangeKind.Int, start: v, end: v };
    }

    pub static fn range(lo: u32, hi: u32): IntOrRange {
        return IntOrRange{ kind: IntOrRangeKind.Range, start: lo, end: hi };
    }

    pub fn eq(other: IntOrRange): bool {
        return _.kind == other.kind && _.start == other.start && _.end == other.end;
    }
}

/// N-ary list operators (`<times>`, `<divide>`, `<or>`, `<and>`, `<plus>`, `<minus>`).
pub enum ListOp {
    Times,
    Divide,
    Or,
    And,
    Plus,
    Minus,

    pub static fn fromStr(s: []const u8): ListOp? {
        if (std.mem.eql(u8, s, "times")) return ListOp.Times;
        if (std.mem.eql(u8, s, "divide")) return ListOp.Divide;
        if (std.mem.eql(u8, s, "or")) return ListOp.Or;
        if (std.mem.eql(u8, s, "and")) return ListOp.And;
        if (std.mem.eql(u8, s, "plus")) return ListOp.Plus;
        if (std.mem.eql(u8, s, "minus")) return ListOp.Minus;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Times => "times",
            .Divide => "divide",
            .Or => "or",
            .And => "and",
            .Plus => "plus",
            .Minus => "minus",
        };
    }
}

/// Unary expression operators (`<not>`, `<cecil>`, `<floor>`, `<round>`, `<trunc>`).
pub enum UnaryOp {
    Not,
    Cecil,
    Floor,
    Round,
    Trunc,

    pub static fn fromStr(s: []const u8): UnaryOp? {
        if (std.mem.eql(u8, s, "not")) return UnaryOp.Not;
        if (std.mem.eql(u8, s, "cecil")) return UnaryOp.Cecil;
        if (std.mem.eql(u8, s, "floor")) return UnaryOp.Floor;
        if (std.mem.eql(u8, s, "round")) return UnaryOp.Round;
        if (std.mem.eql(u8, s, "trunc")) return UnaryOp.Trunc;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Not => "not",
            .Cecil => "cecil",
            .Floor => "floor",
            .Round => "round",
            .Trunc => "trunc",
        };
    }
}

/// Binary comparison operators (`<eq>`, `<not_eq>`, `<less>`, `<less_eq>`, `<more>`, `<more_eq>`, `<contains>`, `<not_contains>`).
pub enum BinaryOp {
    Eq,
    NotEq,
    Less,
    LessEq,
    More,
    MoreEq,
    Contains,
    NotContains,

    pub static fn fromStr(s: []const u8): BinaryOp? {
        if (std.mem.eql(u8, s, "eq")) return BinaryOp.Eq;
        if (std.mem.eql(u8, s, "not_eq")) return BinaryOp.NotEq;
        if (std.mem.eql(u8, s, "less")) return BinaryOp.Less;
        if (std.mem.eql(u8, s, "less_eq")) return BinaryOp.LessEq;
        if (std.mem.eql(u8, s, "more")) return BinaryOp.More;
        if (std.mem.eql(u8, s, "more_eq")) return BinaryOp.MoreEq;
        if (std.mem.eql(u8, s, "contains")) return BinaryOp.Contains;
        if (std.mem.eql(u8, s, "not_contains")) return BinaryOp.NotContains;
        return null;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Eq => "eq",
            .NotEq => "not_eq",
            .Less => "less",
            .LessEq => "less_eq",
            .More => "more",
            .MoreEq => "more_eq",
            .Contains => "contains",
            .NotContains => "not_contains",
        };
    }
}

/// Ternary conditional operator (`<if>`).
pub enum TernaryOp {
    If,

    pub static fn fromStr(s: []const u8): TernaryOp? {
        if (std.mem.eql(u8, s, "if")) return TernaryOp.If;
        return null;
    }
}

/// Target for `<name target="...">` property references.
pub enum PropertyTarget {
    Default,
    Font,
    Pattern,

    pub static fn fromStr(s: []const u8): PropertyTarget? {
        if (std.mem.eql(u8, s, "default")) return PropertyTarget.Default;
        if (std.mem.eql(u8, s, "font")) return PropertyTarget.Font;
        if (std.mem.eql(u8, s, "pattern")) return PropertyTarget.Pattern;
        return null;
    }
}

/// Discriminant for `Value`.
pub enum ValueKind {
    Int,
    Double,
    String,
    Constant,
    Bool,
    Range,
    LangSet,
    CharSet,
    Property,
}

/// Runtime typed Fontconfig value.
pub struct Value {
    kind: ValueKind = ValueKind.String;
    int_val: u32 = 0;
    double_val: f64 = 0.0;
    str_val: []const u8 = "";
    const_val: Constant = Constant.Normal;
    bool_val: bool = false;
    range_start: u32 = 0;
    range_end: u32 = 0;
    charset_val: []const IntOrRange = [];
    prop_target: PropertyTarget = PropertyTarget.Default;
    prop_kind: PropertyKind = PropertyKind.default();

    pub static fn fromInt(v: u32): Value {
        return Value{ kind: ValueKind.Int, int_val: v };
    }

    pub static fn fromDouble(v: f64): Value {
        return Value{ kind: ValueKind.Double, double_val: v };
    }

    pub static fn fromString(s: []const u8): Value {
        return Value{ kind: ValueKind.String, str_val: s };
    }

    pub static fn fromConstant(c: Constant): Value {
        return Value{ kind: ValueKind.Constant, const_val: c };
    }

    pub static fn fromBool(b: bool): Value {
        return Value{ kind: ValueKind.Bool, bool_val: b };
    }

    pub static fn fromRange(lo: u32, hi: u32): Value {
        return Value{ kind: ValueKind.Range, range_start: lo, range_end: hi };
    }

    pub static fn fromLangSet(s: []const u8): Value {
        return Value{ kind: ValueKind.LangSet, str_val: s };
    }

    pub static fn fromCharSet(cs: []const IntOrRange): Value {
        return Value{ kind: ValueKind.CharSet, charset_val: cs };
    }

    pub static fn fromProperty(target: PropertyTarget, pk: PropertyKind): Value {
        return Value{ kind: ValueKind.Property, prop_target: target, prop_kind: pk };
    }
}

/// Discriminant for `Expression`.
pub enum ExpressionKind {
    Simple,
    Unary,
    Binary,
    Ternary,
    List,
    Matrix,
}

/// Recursive Fontconfig expression AST node.
pub struct Expression {
    kind: ExpressionKind = ExpressionKind.Simple;
    value: Value = Value.fromString("");
    unary_op: UnaryOp = UnaryOp.Not;
    binary_op: BinaryOp = BinaryOp.Eq;
    ternary_op: TernaryOp = TernaryOp.If;
    list_op: ListOp = ListOp.Plus;
    children: []const Expression = [];

    pub static fn simple(v: Value): Expression {
        return Expression{ kind: ExpressionKind.Simple, value: v };
    }

    pub static fn unary(op: UnaryOp, args: []const Expression): Expression {
        return Expression{ kind: ExpressionKind.Unary, unary_op: op, children: args };
    }

    pub static fn binary(op: BinaryOp, args: []const Expression): Expression {
        return Expression{ kind: ExpressionKind.Binary, binary_op: op, children: args };
    }

    pub static fn ternary(op: TernaryOp, args: []const Expression): Expression {
        return Expression{ kind: ExpressionKind.Ternary, ternary_op: op, children: args };
    }

    pub static fn list(op: ListOp, args: []const Expression): Expression {
        return Expression{ kind: ExpressionKind.List, list_op: op, children: args };
    }

    pub static fn matrix(args: []const Expression): Expression {
        return Expression{ kind: ExpressionKind.Matrix, children: args };
    }
}

/// Pairs a `PropertyKind` with its parsed `Expression` (`fontconfig_parser::Property`).
pub struct Property {
    kind: PropertyKind = PropertyKind.default();
    expr: Expression = Expression.simple(Value.fromString(""));

    pub static fn default(): Property {
        return Property{
            kind: PropertyKind.default(),
            expr: Expression.simple(Value.fromString("")),
        };
    }

    pub static fn make(kind: PropertyKind, expr: Expression): Property {
        return Property{ kind: kind, expr: expr };
    }
}

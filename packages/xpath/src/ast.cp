// Arena-allocated W3C XPath 1.0 AST definitions and expression formatter.

const std = @import("std");
import { XPathError } from "./types.cp";

pub const ExprId = usize;
pub const NULL_EXPR: ExprId = std.math.maxInt(usize);

pub const Axis = enum(u8) {
    Ancestor = 0,
    AncestorOrSelf = 1,
    Attribute = 2,
    Child = 3,
    Descendant = 4,
    DescendantOrSelf = 5,
    Following = 6,
    FollowingSibling = 7,
    Namespace = 8,
    Parent = 9,
    Preceding = 10,
    PrecedingSibling = 11,
    Self = 12,
};

pub fn axisFromName(name: []const u8): Axis? {
    if (std.mem.eql(u8, name, "ancestor")) return Axis.Ancestor;
    if (std.mem.eql(u8, name, "ancestor-or-self")) return Axis.AncestorOrSelf;
    if (std.mem.eql(u8, name, "attribute")) return Axis.Attribute;
    if (std.mem.eql(u8, name, "child")) return Axis.Child;
    if (std.mem.eql(u8, name, "descendant")) return Axis.Descendant;
    if (std.mem.eql(u8, name, "descendant-or-self")) return Axis.DescendantOrSelf;
    if (std.mem.eql(u8, name, "following")) return Axis.Following;
    if (std.mem.eql(u8, name, "following-sibling")) return Axis.FollowingSibling;
    if (std.mem.eql(u8, name, "namespace")) return Axis.Namespace;
    if (std.mem.eql(u8, name, "parent")) return Axis.Parent;
    if (std.mem.eql(u8, name, "preceding")) return Axis.Preceding;
    if (std.mem.eql(u8, name, "preceding-sibling")) return Axis.PrecedingSibling;
    if (std.mem.eql(u8, name, "self")) return Axis.Self;
    return null;
}

pub fn axisName(a: Axis): []const u8 {
    if (a == Axis.Ancestor) return "ancestor";
    if (a == Axis.AncestorOrSelf) return "ancestor-or-self";
    if (a == Axis.Attribute) return "attribute";
    if (a == Axis.Child) return "child";
    if (a == Axis.Descendant) return "descendant";
    if (a == Axis.DescendantOrSelf) return "descendant-or-self";
    if (a == Axis.Following) return "following";
    if (a == Axis.FollowingSibling) return "following-sibling";
    if (a == Axis.Namespace) return "namespace";
    if (a == Axis.Parent) return "parent";
    if (a == Axis.Preceding) return "preceding";
    if (a == Axis.PrecedingSibling) return "preceding-sibling";
    return "self";
}

pub fn isReverseAxis(a: Axis): bool {
    return a == Axis.Ancestor or a == Axis.AncestorOrSelf or
        a == Axis.Preceding or a == Axis.PrecedingSibling;
}

pub const NodeTestKind = enum(u8) {
    Wildcard = 0,
    PrefixWildcard = 1,
    Name = 2,
    AnyNode = 3,
    Text = 4,
    Comment = 5,
    ProcessingInstruction = 6,
};

pub struct NodeTest {
    kind: NodeTestKind = NodeTestKind.AnyNode,
    prefix: []const u8 = "",
    local_name: []const u8 = "",
    pi_target: []const u8 = "",
}

pub struct Step {
    axis: Axis = Axis.Child,
    test_spec: NodeTest = NodeTest{},
    predicates: std.ArrayList(ExprId) = std.ArrayList(ExprId).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.predicates.deinit(alloc);
    }
}

pub const BinaryOp = enum(u8) {
    Or = 0,
    And = 1,
    Eq = 2,
    Neq = 3,
    Lt = 4,
    Lte = 5,
    Gt = 6,
    Gte = 7,
    Add = 8,
    Sub = 9,
    Mul = 10,
    Div = 11,
    Mod = 12,
    Union = 13,
};

pub const ExprKind = enum(u8) {
    Literal = 0,
    Number = 1,
    VarRef = 2,
    UnaryNeg = 3,
    Binary = 4,
    FunctionCall = 5,
    LocationPath = 6,
    PathExpr = 7,
    FilterExpr = 8,
};

pub struct Expr {
    kind: ExprKind,
    text: []const u8 = "",
    prefix: []const u8 = "",
    num: f64 = 0.0,
    bin_op: BinaryOp = BinaryOp.Or,
    lhs: ExprId = NULL_EXPR,
    rhs: ExprId = NULL_EXPR,
    is_absolute: bool = false,
    args: std.ArrayList(ExprId) = std.ArrayList(ExprId).empty,
    steps: std.ArrayList(Step) = std.ArrayList(Step).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.args.deinit(alloc);
        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].deinit(alloc);
            i += 1;
        }
        _.steps.deinit(alloc);
    }
}

pub struct ExprArena {
    alloc: std.mem.Allocator,
    source_copy: []u8 = &.{},
    exprs: std.ArrayList(Expr) = std.ArrayList(Expr).empty,
    root: ExprId = NULL_EXPR,

    pub static fn init(alloc: std.mem.Allocator, source: []const u8): ExprArena ! XPathError {
        const copy = unsafe { alloc.dupe(u8, source) } catch return XPathError.OutOfMemory;
        return ExprArena{ .alloc = alloc, .source_copy = copy };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.exprs.items.len) {
            _.exprs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.exprs.deinit(_.alloc);
        if (_.source_copy.len > 0) {
            unsafe { _.alloc.free(_.source_copy); }
            _.source_copy = &.{};
        }
    }

    pub fn add(*_, expr: Expr): ExprId ! XPathError {
        const id = _.exprs.items.len;
        _.exprs.append(_.alloc, expr) catch return XPathError.OutOfMemory;
        return id;
    }

    pub fn get(id: ExprId): *const Expr {
        const items = _.exprs.items;
        return &items[id];
    }

    pub fn getMut(*_, id: ExprId): *Expr {
        return &_.exprs.items[id];
    }

    /// Formats an AST expression back into canonical XPath 1.0 syntax.
    pub fn formatExpr(alloc: std.mem.Allocator, id: ExprId): ([]u8) ! XPathError {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.formatRec(alloc, id, &out);
        return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
    }

    fn formatRec(alloc: std.mem.Allocator, id: ExprId, out: *std.ArrayList(u8)): void ! XPathError {
        const e = &_.exprs.items[id];
        if (e.kind == ExprKind.Literal) {
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, e.text) catch return XPathError.OutOfMemory;
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
        } else if (e.kind == ExprKind.Number) {
            out.appendSlice(alloc, e.text) catch return XPathError.OutOfMemory;
        } else if (e.kind == ExprKind.VarRef) {
            out.append(alloc, '$') catch return XPathError.OutOfMemory;
            if (e.prefix.len > 0) {
                out.appendSlice(alloc, e.prefix) catch return XPathError.OutOfMemory;
                out.append(alloc, ':') catch return XPathError.OutOfMemory;
            }
            out.appendSlice(alloc, e.text) catch return XPathError.OutOfMemory;
        } else if (e.kind == ExprKind.UnaryNeg) {
            out.append(alloc, '-') catch return XPathError.OutOfMemory;
            try _.formatRec(alloc, e.lhs, out);
        } else if (e.kind == ExprKind.Binary) {
            out.append(alloc, '(') catch return XPathError.OutOfMemory;
            try _.formatRec(alloc, e.lhs, out);
            out.appendSlice(alloc, binOpStr(e.bin_op)) catch return XPathError.OutOfMemory;
            try _.formatRec(alloc, e.rhs, out);
            out.append(alloc, ')') catch return XPathError.OutOfMemory;
        } else if (e.kind == ExprKind.FunctionCall) {
            if (e.prefix.len > 0) {
                out.appendSlice(alloc, e.prefix) catch return XPathError.OutOfMemory;
                out.append(alloc, ':') catch return XPathError.OutOfMemory;
            }
            out.appendSlice(alloc, e.text) catch return XPathError.OutOfMemory;
            out.append(alloc, '(') catch return XPathError.OutOfMemory;
            let i: usize = 0;
            while (i < e.args.items.len) {
                if (i > 0) out.appendSlice(alloc, ", ") catch return XPathError.OutOfMemory;
                try _.formatRec(alloc, e.args.items[i], out);
                i += 1;
            }
            out.append(alloc, ')') catch return XPathError.OutOfMemory;
        } else if (e.kind == ExprKind.LocationPath) {
            if (e.is_absolute) out.append(alloc, '/') catch return XPathError.OutOfMemory;
            let i: usize = 0;
            while (i < e.steps.items.len) {
                if (i > 0) out.append(alloc, '/') catch return XPathError.OutOfMemory;
                const st = &e.steps.items[i];
                out.appendSlice(alloc, axisName(st.axis)) catch return XPathError.OutOfMemory;
                out.appendSlice(alloc, "::") catch return XPathError.OutOfMemory;
                try formatNodeTest(alloc, st.test_spec, out);
                let p: usize = 0;
                while (p < st.predicates.items.len) {
                    out.append(alloc, '[') catch return XPathError.OutOfMemory;
                    try _.formatRec(alloc, st.predicates.items[p], out);
                    out.append(alloc, ']') catch return XPathError.OutOfMemory;
                    p += 1;
                }
                i += 1;
            }
        } else if (e.kind == ExprKind.FilterExpr) {
            try _.formatRec(alloc, e.lhs, out);
            let p: usize = 0;
            while (p < e.args.items.len) {
                out.append(alloc, '[') catch return XPathError.OutOfMemory;
                try _.formatRec(alloc, e.args.items[p], out);
                out.append(alloc, ']') catch return XPathError.OutOfMemory;
                p += 1;
            }
        } else if (e.kind == ExprKind.PathExpr) {
            try _.formatRec(alloc, e.lhs, out);
            out.append(alloc, '/') catch return XPathError.OutOfMemory;
            try _.formatRec(alloc, e.rhs, out);
        }
    }
}

fn formatNodeTest(alloc: std.mem.Allocator, nt: NodeTest, out: *std.ArrayList(u8)): void ! XPathError {
    if (nt.kind == NodeTestKind.Wildcard) {
        out.append(alloc, '*') catch return XPathError.OutOfMemory;
    } else if (nt.kind == NodeTestKind.PrefixWildcard) {
        out.appendSlice(alloc, nt.prefix) catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, ":*") catch return XPathError.OutOfMemory;
    } else if (nt.kind == NodeTestKind.Name) {
        if (nt.prefix.len > 0) {
            out.appendSlice(alloc, nt.prefix) catch return XPathError.OutOfMemory;
            out.append(alloc, ':') catch return XPathError.OutOfMemory;
        }
        out.appendSlice(alloc, nt.local_name) catch return XPathError.OutOfMemory;
    } else if (nt.kind == NodeTestKind.AnyNode) {
        out.appendSlice(alloc, "node()") catch return XPathError.OutOfMemory;
    } else if (nt.kind == NodeTestKind.Text) {
        out.appendSlice(alloc, "text()") catch return XPathError.OutOfMemory;
    } else if (nt.kind == NodeTestKind.Comment) {
        out.appendSlice(alloc, "comment()") catch return XPathError.OutOfMemory;
    } else {
        out.appendSlice(alloc, "processing-instruction(") catch return XPathError.OutOfMemory;
        if (nt.pi_target.len > 0) {
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, nt.pi_target) catch return XPathError.OutOfMemory;
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
        }
        out.append(alloc, ')') catch return XPathError.OutOfMemory;
    }
}

fn binOpStr(op: BinaryOp): []const u8 {
    if (op == BinaryOp.Or) return " or ";
    if (op == BinaryOp.And) return " and ";
    if (op == BinaryOp.Eq) return " = ";
    if (op == BinaryOp.Neq) return " != ";
    if (op == BinaryOp.Lt) return " < ";
    if (op == BinaryOp.Lte) return " <= ";
    if (op == BinaryOp.Gt) return " > ";
    if (op == BinaryOp.Gte) return " >= ";
    if (op == BinaryOp.Add) return " + ";
    if (op == BinaryOp.Sub) return " - ";
    if (op == BinaryOp.Mul) return " * ";
    if (op == BinaryOp.Div) return " div ";
    if (op == BinaryOp.Mod) return " mod ";
    return " | ";
}

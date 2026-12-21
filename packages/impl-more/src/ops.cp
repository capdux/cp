// impl_more::ops — Code generators for core::ops arithmetic, bitwise, unary, and Index/IndexMut traits
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Binary arithmetic and bitwise operator traits in `core::ops`.
pub const BinOpKind = enum {
    Add,
    Sub,
    Mul,
    Div,
    Rem,
    BitAnd,
    BitOr,
    BitXor,
    Shl,
    Shr,

    pub fn traitName(): []const u8 {
        return switch (_) {
            .Add => "Add",
            .Sub => "Sub",
            .Mul => "Mul",
            .Div => "Div",
            .Rem => "Rem",
            .BitAnd => "BitAnd",
            .BitOr => "BitOr",
            .BitXor => "BitXor",
            .Shl => "Shl",
            .Shr => "Shr",
        };
    }

    pub fn assignTraitName(): []const u8 {
        return switch (_) {
            .Add => "AddAssign",
            .Sub => "SubAssign",
            .Mul => "MulAssign",
            .Div => "DivAssign",
            .Rem => "RemAssign",
            .BitAnd => "BitAndAssign",
            .BitOr => "BitOrAssign",
            .BitXor => "BitXorAssign",
            .Shl => "ShlAssign",
            .Shr => "ShrAssign",
        };
    }

    pub fn methodName(): []const u8 {
        return switch (_) {
            .Add => "add",
            .Sub => "sub",
            .Mul => "mul",
            .Div => "div",
            .Rem => "rem",
            .BitAnd => "bitand",
            .BitOr => "bitor",
            .BitXor => "bitxor",
            .Shl => "shl",
            .Shr => "shr",
        };
    }

    pub fn assignMethodName(): []const u8 {
        return switch (_) {
            .Add => "add_assign",
            .Sub => "sub_assign",
            .Mul => "mul_assign",
            .Div => "div_assign",
            .Rem => "rem_assign",
            .BitAnd => "bitand_assign",
            .BitOr => "bitor_assign",
            .BitXor => "bitxor_assign",
            .Shl => "shl_assign",
            .Shr => "shr_assign",
        };
    }

    pub fn operatorSymbol(): []const u8 {
        return switch (_) {
            .Add => "+",
            .Sub => "-",
            .Mul => "*",
            .Div => "/",
            .Rem => "%",
            .BitAnd => "&",
            .BitOr => "|",
            .BitXor => "^",
            .Shl => "<<",
            .Shr => ">>",
        };
    }
};

/// Unary operator traits in `core::ops` (`Neg`, `Not`).
pub const UnaryOpKind = enum {
    Neg,
    Not,

    pub fn traitPath(): []const u8 {
        return switch (_) {
            .Neg => "::core::ops::Neg",
            .Not => "::core::ops::Not",
        };
    }

    pub fn methodName(): []const u8 {
        return switch (_) {
            .Neg => "neg",
            .Not => "not",
        };
    }

    pub fn prefixOp(): []const u8 {
        return switch (_) {
            .Neg => "-",
            .Not => "!",
        };
    }
};

/// Generate `impl core::ops::<Op> for Newtype` forwarding arithmetic/bitwise operation to inner field.
pub fn genNewtypeBinOp(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    op: BinOpKind,
): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const trait_path = try std.fmt.allocPrint(allocator, "::core::ops::{s}", .{op.traitName()});
    defer { unsafe { allocator.free(trait_path); } }

    const ctor = switch (field) {
        .tuple_index => try std.fmt.allocPrint(allocator, "Self(self.{s} {s} rhs.{s})", .{ member, op.operatorSymbol(), member }),
        .named => |n| try std.fmt.allocPrint(allocator, "Self {{ {s}: self.{s} {s} rhs.{s} }}", .{ n, n, op.operatorSymbol(), n }),
    };
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    type Output = Self;\n\n    fn {s}(self, rhs: Self) -> Self::Output {{\n        {s}\n    }}\n",
        .{ op.methodName(), ctor },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}

/// Generate `impl core::ops::<Op>Assign for Newtype`.
pub fn genNewtypeBinOpAssign(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    op: BinOpKind,
): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const trait_path = try std.fmt.allocPrint(allocator, "::core::ops::{s}", .{op.assignTraitName()});
    defer { unsafe { allocator.free(trait_path); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn {s}(&mut self, rhs: Self) {{\n        self.{s} {s}= rhs.{s};\n    }}\n",
        .{ op.assignMethodName(), member, op.operatorSymbol(), member },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}

/// Generate `impl core::ops::<UnaryOp> for Newtype`.
pub fn genNewtypeUnaryOp(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    op: UnaryOpKind,
): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const ctor = switch (field) {
        .tuple_index => try std.fmt.allocPrint(allocator, "Self({s}self.{s})", .{ op.prefixOp(), member }),
        .named => |n| try std.fmt.allocPrint(allocator, "Self {{ {s}: {s}self.{s} }}", .{ n, op.prefixOp(), n }),
    };
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    type Output = Self;\n\n    fn {s}(self) -> Self::Output {{\n        {s}\n    }}\n",
        .{ op.methodName(), ctor },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, op.traitPath(), body);
}

/// Generate `impl core::ops::Index<Idx>` and optionally `IndexMut<Idx>` forwarding to an inner field.
pub fn genForwardIndex(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    idx_type: []const u8,
    output_type: []const u8,
    include_mut: bool,
): ![]u8 {
    if (idx_type.len == 0 or output_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const idx_trait = try std.fmt.allocPrint(allocator, "::core::ops::Index<{s}>", .{idx_type});
    defer { unsafe { allocator.free(idx_trait); } }
    const idx_body = try std.fmt.allocPrint(
        allocator,
        "    type Output = {s};\n\n    fn index(&self, index: {s}) -> &Self::Output {{\n        ::core::ops::Index::index(&{s}, index)\n    }}\n",
        .{ output_type, idx_type, access },
    );
    defer { unsafe { allocator.free(idx_body); } }
    const idx_impl = try renderImplBlock(allocator, ty, idx_trait, idx_body);
    if (!include_mut) return idx_impl;
    defer { unsafe { allocator.free(idx_impl); } }

    const mut_trait = try std.fmt.allocPrint(allocator, "::core::ops::IndexMut<{s}>", .{idx_type});
    defer { unsafe { allocator.free(mut_trait); } }
    const mut_body = try std.fmt.allocPrint(
        allocator,
        "    fn index_mut(&mut self, index: {s}) -> &mut Self::Output {{\n        ::core::ops::IndexMut::index_mut(&mut {s}, index)\n    }}\n",
        .{ idx_type, access },
    );
    defer { unsafe { allocator.free(mut_body); } }
    const mut_impl = try renderImplBlock(allocator, ty, mut_trait, mut_body);
    defer { unsafe { allocator.free(mut_impl); } }

    return try std.fmt.allocPrint(allocator, "{s}\n{s}", .{ idx_impl, mut_impl });
}

/// Generate a full arithmetic suite (`Add`, `Sub`, `Mul`, `Div`, plus assign variants) for a numeric newtype.
pub fn genArithmeticSuite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const ops: [4]BinOpKind = .{ .Add, .Sub, .Mul, .Div };
    let out = OwnedBytes.init(allocator);
    for (op of ops) {
        const a = try genNewtypeBinOp(allocator, ty, field, op);
        defer { unsafe { allocator.free(a); } }
        try out.appendSlice(a);
        try out.appendByte('\n');
        const b = try genNewtypeBinOpAssign(allocator, ty, field, op);
        defer { unsafe { allocator.free(b); } }
        try out.appendSlice(b);
        try out.appendByte('\n');
    }
    return try out.toOwnedSlice();
}

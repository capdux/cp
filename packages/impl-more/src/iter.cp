// impl_more::iter — Code generators for Iterator, DoubleEndedIterator, ExactSizeIterator, FusedIterator & IntoIterator (src/iter.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Specification for forwarding iterator traits from a wrapper type to an inner iterator field.
pub struct IterForwardSpec {
    pub ty: TypeSpec,
    pub field: FieldSelector,
    pub item_type: []const u8,
    pub into_iter_type: ([]const u8)? = null,
    pub include_double_ended: bool = false,
    pub include_exact_size: bool = false,
    pub include_fused: bool = false,
}

/// Generate `impl core::iter::Iterator for Wrapper` (`forward_iterator!`).
pub fn genForwardIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    if (spec.item_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    type Item = {s};
        \\
        \\    fn next(&mut self) -> ::core::option::Option<Self::Item> {{
        \\        ::core::iter::Iterator::next(&mut {s})
        \\    }}
        \\
        \\    fn size_hint(&self) -> (usize, ::core::option::Option<usize>) {{
        \\        ::core::iter::Iterator::size_hint(&{s})
        \\    }}
        \\
        ,
        .{ spec.item_type, access, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, spec.ty, "::core::iter::Iterator", body);
}

/// Generate `impl core::iter::DoubleEndedIterator for Wrapper`.
pub fn genForwardDoubleEndedIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn next_back(&mut self) -> ::core::option::Option<Self::Item> {{\n        ::core::iter::DoubleEndedIterator::next_back(&mut {s})\n    }}\n",
        .{access},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, spec.ty, "::core::iter::DoubleEndedIterator", body);
}

/// Generate `impl core::iter::ExactSizeIterator for Wrapper`.
pub fn genForwardExactSizeIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn len(&self) -> usize {{\n        ::core::iter::ExactSizeIterator::len(&{s})\n    }}\n",
        .{access},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, spec.ty, "::core::iter::ExactSizeIterator", body);
}

/// Generate `impl core::iter::FusedIterator for Wrapper`.
pub fn genForwardFusedIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    return try renderImplBlock(allocator, spec.ty, "::core::iter::FusedIterator", "");
}

/// Generate `impl core::iter::IntoIterator for Wrapper` (`impl_into_iterator!`).
pub fn genIntoIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    if (spec.item_type.len == 0) return ImplMoreError.EmptyTypeName;
    const into_iter = spec.into_iter_type orelse return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    type Item = {s};
        \\    type IntoIter = {s};
        \\
        \\    fn into_iter(self) -> Self::IntoIter {{
        \\        ::core::iter::IntoIterator::into_iter({s})
        \\    }}
        \\
        ,
        .{ spec.item_type, into_iter, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, spec.ty, "::core::iter::IntoIterator", body);
}

/// Generate full iterator forwarding bundle (`Iterator` + optional `DoubleEndedIterator`/`ExactSizeIterator`/`FusedIterator`).
pub fn genForwardIteratorBundle(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const base = try genForwardIterator(allocator, spec);
    defer { unsafe { allocator.free(base); } }
    try out.appendSlice(base);

    if (spec.include_double_ended) {
        try out.appendByte('\n');
        const de = try genForwardDoubleEndedIterator(allocator, spec);
        defer { unsafe { allocator.free(de); } }
        try out.appendSlice(de);
    }
    if (spec.include_exact_size) {
        try out.appendByte('\n');
        const es = try genForwardExactSizeIterator(allocator, spec);
        defer { unsafe { allocator.free(es); } }
        try out.appendSlice(es);
    }
    if (spec.include_fused) {
        try out.appendByte('\n');
        const fu = try genForwardFusedIterator(allocator, spec);
        defer { unsafe { allocator.free(fu); } }
        try out.appendSlice(fu);
    }
    return try out.toOwnedSlice();
}

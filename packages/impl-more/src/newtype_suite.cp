// impl_more::newtype_suite — Composite newtype trait-bundle generator & syntax verification utilities
const std = @import("std");
import { AsRefSpec, genAsRefBundle } from "./as_ref.cp";
import { genForwardClone, genForwardDefault, genOrdHashBundle } from "./cmp_hash.cp";
import { DerefSpec, genBorrow, genDerefBundle } from "./deref.cp";
import { genForwardDisplay } from "./display.cp";
import { genForwardIntegerFmt } from "./fmt.cp";
import { genFromNewtype, genIntoInner } from "./from.cp";
import { genForwardFromStr } from "./from_str.cp";
import { FieldSelector, TypeSpec } from "./generics.cp";
import { genArithmeticSuite } from "./ops.cp";

/// Preset trait profile for generating idiomatic Rust newtype implementations.
pub const NewtypeProfile = enum {
    /// String newtype (`String` inner -> `Deref<Target=str>`, `AsRef<str>`, `Display`, `FromStr`, `Ord`, `Hash`).
    StringWrapper,
    /// Numeric ID newtype (`u64`/`i64` inner -> `From`, `Into`, `Display`, `FromStr`, `Ord`, `Hash`, radix fmt).
    NumericId,
    /// Numeric quantity newtype (adds `Add`/`Sub`/`Mul`/`Div` + Assign ops).
    NumericQuantity,
    /// Byte buffer newtype (`Vec<u8>` inner -> `Deref<Target=[u8]>`, `AsRef<[u8]>`, `AsMut<[u8]>`, `Default`).
    ByteBuffer,
    /// Minimal transparent wrapper (`From`, `Into`, `Deref`, `DerefMut`).
    MinimalWrapper,

    pub fn label(): []const u8 {
        return switch (_) {
            .StringWrapper => "string_wrapper",
            .NumericId => "numeric_id",
            .NumericQuantity => "numeric_quantity",
            .ByteBuffer => "byte_buffer",
            .MinimalWrapper => "minimal_wrapper",
        };
    }
};

/// Declarative blueprint describing a newtype and its desired trait suite.
pub struct NewtypeBlueprint {
    pub ty: TypeSpec,
    pub field: FieldSelector,
    pub inner_type: []const u8,
    pub deref_target: []const u8,
    pub profile: NewtypeProfile,

    pub static fn stringNewtype(name: []const u8): NewtypeBlueprint {
        return .{
            .ty = TypeSpec.simple(name),
            .field = FieldSelector.index(0),
            .inner_type = "String",
            .deref_target = "str",
            .profile = .StringWrapper,
        };
    }

    pub static fn numericId(name: []const u8, int_ty: []const u8): NewtypeBlueprint {
        return .{
            .ty = TypeSpec.simple(name),
            .field = FieldSelector.index(0),
            .inner_type = int_ty,
            .deref_target = int_ty,
            .profile = .NumericId,
        };
    }

    pub static fn numericQuantity(name: []const u8, num_ty: []const u8): NewtypeBlueprint {
        return .{
            .ty = TypeSpec.simple(name),
            .field = FieldSelector.index(0),
            .inner_type = num_ty,
            .deref_target = num_ty,
            .profile = .NumericQuantity,
        };
    }

    pub static fn byteBuffer(name: []const u8): NewtypeBlueprint {
        return .{
            .ty = TypeSpec.simple(name),
            .field = FieldSelector.index(0),
            .inner_type = "Vec<u8>",
            .deref_target = "[u8]",
            .profile = .ByteBuffer,
        };
    }
}

fn appendSection(allocator: std.mem.Allocator, out: *std.ArrayList(u8), part: []u8): !void {
    defer { unsafe { allocator.free(part); } }
    if (out.items.len > 0) try out.append(allocator, '\n');
    try out.appendSlice(allocator, part);
}

/// Generate a complete idiomatic Rust trait suite for a `NewtypeBlueprint`.
pub fn generateNewtypeSuite(allocator: std.mem.Allocator, bp: NewtypeBlueprint): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    const fname: ([]const u8)? = switch (bp.field) {
        .named => |n| n,
        .tuple_index => null,
    };

    try appendSection(allocator, &out, try genFromNewtype(allocator, .{
        .target = bp.ty,
        .source_type = bp.inner_type,
        .field_name = fname,
    }));
    try appendSection(allocator, &out, try genIntoInner(allocator, bp.ty, bp.field, bp.inner_type));

    switch (bp.profile) {
        .StringWrapper => {
            try appendSection(allocator, &out, try genDerefBundle(allocator, DerefSpec.forwarded(bp.ty, bp.field, bp.deref_target)));
            try appendSection(allocator, &out, try genAsRefBundle(allocator, AsRefSpec.forwarded(bp.ty, bp.field, bp.deref_target)));
            try appendSection(allocator, &out, try genBorrow(allocator, DerefSpec.forwarded(bp.ty, bp.field, bp.deref_target)));
            try appendSection(allocator, &out, try genForwardDisplay(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardFromStr(allocator, bp.ty, bp.inner_type, fname));
            try appendSection(allocator, &out, try genOrdHashBundle(allocator, bp.ty, bp.field));
        },
        .NumericId => {
            try appendSection(allocator, &out, try genForwardDisplay(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardIntegerFmt(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardFromStr(allocator, bp.ty, bp.inner_type, fname));
            try appendSection(allocator, &out, try genOrdHashBundle(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardClone(allocator, bp.ty, bp.field));
        },
        .NumericQuantity => {
            try appendSection(allocator, &out, try genForwardDisplay(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genArithmeticSuite(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genOrdHashBundle(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardDefault(allocator, bp.ty, bp.field));
        },
        .ByteBuffer => {
            try appendSection(allocator, &out, try genDerefBundle(allocator, DerefSpec.forwarded(bp.ty, bp.field, bp.deref_target).withMut()));
            try appendSection(allocator, &out, try genAsRefBundle(allocator, AsRefSpec.forwarded(bp.ty, bp.field, bp.deref_target).withAsMut()));
            try appendSection(allocator, &out, try genForwardDefault(allocator, bp.ty, bp.field));
            try appendSection(allocator, &out, try genForwardClone(allocator, bp.ty, bp.field));
        },
        .MinimalWrapper => {
            try appendSection(allocator, &out, try genDerefBundle(allocator, DerefSpec.direct(bp.ty, bp.field, bp.deref_target).withMut()));
        },
    }

    return try out.toOwnedSlice(allocator);
}

/// Count how many `impl` blocks appear in a generated Rust source string.
pub fn countImplBlocks(code: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, code, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trimStart(u8, line, " \t");
        if (std.mem.startsWith(u8, trimmed, "impl ") or std.mem.startsWith(u8, trimmed, "impl<")) {
            count += 1;
        }
    }
    return count;
}

/// Verify balanced curly braces across generated Rust `impl` output.
pub fn verifyBalancedBraces(code: []const u8): bool {
    let depth: i32 = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < code.len) : (i += 1) {
        const c = code[i];
        if (c == '"' and (i == 0 or code[i - 1] != '\\')) {
            in_str = !in_str;
            continue;
        }
        if (in_str) continue;
        if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            depth -= 1;
            if (depth < 0) return false;
        }
    }
    return depth == 0 and !in_str;
}

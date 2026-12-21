// impl_more::macro_engine — Declarative macro catalog, invocation parser & trait expansion batcher
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { AsRefSpec, genAsMut, genAsRef, genAsRefBundle } from "./as_ref.cp";
import { DerefSpec, genDeref, genDerefBundle, genDerefMut } from "./deref.cp";
import { genForwardDisplay } from "./display.cp";
import { genForwardAllFmt, genForwardFmtTrait, FmtTrait } from "./fmt.cp";
import { FieldSelector, ImplMoreError, TypeSpec } from "./generics.cp";

/// All declarative macro names exported by `impl-more`.
pub const MacroKind = enum {
    ImplAsRef,
    ImplAsMut,
    ForwardAsRef,
    ForwardAsMut,
    ImplDeref,
    ImplDerefMut,
    ImplDerefAndDerefMut,
    ForwardDeref,
    ForwardDerefMut,
    ForwardDerefAndDerefMut,
    ImplFrom,
    ImplInto,
    ImplFromEnum,
    ForwardFrom,
    ImplDisplayEnum,
    ForwardDisplay,
    ForwardFmt,
    ImplError,
    ImplFromStr,
    ForwardFromStr,
    ImplIntoIterator,
    ForwardIterator,

    pub fn macroName(): []const u8 {
        return switch (_) {
            .ImplAsRef => "impl_as_ref",
            .ImplAsMut => "impl_as_mut",
            .ForwardAsRef => "forward_as_ref",
            .ForwardAsMut => "forward_as_mut",
            .ImplDeref => "impl_deref",
            .ImplDerefMut => "impl_deref_mut",
            .ImplDerefAndDerefMut => "impl_deref_and_deref_mut",
            .ForwardDeref => "forward_deref",
            .ForwardDerefMut => "forward_deref_mut",
            .ForwardDerefAndDerefMut => "forward_deref_and_deref_mut",
            .ImplFrom => "impl_from",
            .ImplInto => "impl_into",
            .ImplFromEnum => "impl_from_enum",
            .ForwardFrom => "forward_from",
            .ImplDisplayEnum => "impl_display_enum",
            .ForwardDisplay => "forward_display",
            .ForwardFmt => "forward_fmt",
            .ImplError => "impl_error",
            .ImplFromStr => "impl_from_str",
            .ForwardFromStr => "forward_from_str",
            .ImplIntoIterator => "impl_into_iterator",
            .ForwardIterator => "forward_iterator",
        };
    }

    pub static fn parse(name: []const u8): MacroKind? {
        const clean = std.mem.trimEnd(u8, std.mem.trim(u8, name, " \t"), "!");
        if (std.mem.eql(u8, clean, "impl_as_ref")) return .ImplAsRef;
        if (std.mem.eql(u8, clean, "impl_as_mut")) return .ImplAsMut;
        if (std.mem.eql(u8, clean, "forward_as_ref")) return .ForwardAsRef;
        if (std.mem.eql(u8, clean, "forward_as_mut")) return .ForwardAsMut;
        if (std.mem.eql(u8, clean, "impl_deref")) return .ImplDeref;
        if (std.mem.eql(u8, clean, "impl_deref_mut")) return .ImplDerefMut;
        if (std.mem.eql(u8, clean, "impl_deref_and_deref_mut")) return .ImplDerefAndDerefMut;
        if (std.mem.eql(u8, clean, "forward_deref")) return .ForwardDeref;
        if (std.mem.eql(u8, clean, "forward_deref_mut")) return .ForwardDerefMut;
        if (std.mem.eql(u8, clean, "forward_deref_and_deref_mut")) return .ForwardDerefAndDerefMut;
        if (std.mem.eql(u8, clean, "impl_from")) return .ImplFrom;
        if (std.mem.eql(u8, clean, "impl_into")) return .ImplInto;
        if (std.mem.eql(u8, clean, "impl_from_enum")) return .ImplFromEnum;
        if (std.mem.eql(u8, clean, "forward_from")) return .ForwardFrom;
        if (std.mem.eql(u8, clean, "impl_display_enum")) return .ImplDisplayEnum;
        if (std.mem.eql(u8, clean, "forward_display")) return .ForwardDisplay;
        if (std.mem.eql(u8, clean, "forward_fmt")) return .ForwardFmt;
        if (std.mem.eql(u8, clean, "impl_error")) return .ImplError;
        if (std.mem.eql(u8, clean, "impl_from_str")) return .ImplFromStr;
        if (std.mem.eql(u8, clean, "forward_from_str")) return .ForwardFromStr;
        if (std.mem.eql(u8, clean, "impl_into_iterator")) return .ImplIntoIterator;
        if (std.mem.eql(u8, clean, "forward_iterator")) return .ForwardIterator;
        return null;
    }
};

/// Parsed simple macro invocation (`macro_name!(Type => Target)` or `macro_name!(Type.field => Target)`).
pub struct SimpleInvocation {
    pub kind: MacroKind,
    pub type_name: []u8,
    pub field_name: ([]u8)?,
    pub target_type: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.type_name); }
        if (f := _.field_name) unsafe { allocator.free(f); }
        unsafe { allocator.free(_.target_type); }
    }
}

/// Parse a concise `macro_name!(Type[.field] => Target)` invocation string.
pub fn parseSimpleInvocation(allocator: std.mem.Allocator, src: []const u8): !SimpleInvocation {
    const bang = std.mem.indexOfScalar(u8, src, '!') orelse return ImplMoreError.InvalidMacroSyntax;
    const macro_name = std.mem.trim(u8, src[0..bang], " \t\r\n");
    const kind = MacroKind.parse(macro_name) orelse return ImplMoreError.UnknownMacroName;

    const rest = std.mem.trim(u8, src[bang + 1 ..], " \t\r\n;");
    if (rest.len < 2 or rest[0] != '(' or rest[rest.len - 1] != ')') return ImplMoreError.InvalidMacroSyntax;
    const inner = std.mem.trim(u8, rest[1 .. rest.len - 1], " \t\r\n");

    const arrow = std.mem.indexOf(u8, inner, "=>") orelse return ImplMoreError.InvalidMacroSyntax;
    const lhs = std.mem.trim(u8, inner[0..arrow], " \t\r\n");
    const rhs = std.mem.trim(u8, inner[arrow + 2 ..], " \t\r\n");
    if (lhs.len == 0 or rhs.len == 0) return ImplMoreError.InvalidMacroSyntax;

    let type_name: []u8 = undefined;
    let field_name: ([]u8)? = null;
    if (dot := std.mem.indexOfScalar(u8, lhs, '.')) {
        type_name = try unsafe { allocator.dupe(u8, std.mem.trim(u8, lhs[0..dot], " \t")) };
        errdefer { unsafe { allocator.free(type_name); } }
        field_name = try unsafe { allocator.dupe(u8, std.mem.trim(u8, lhs[dot + 1 ..], " \t")) };
    } else {
        type_name = try unsafe { allocator.dupe(u8, lhs) };
    }
    errdefer {
        unsafe { allocator.free(type_name); }
        if (f := field_name) unsafe { allocator.free(f); }
    }

    return .{
        .kind = kind,
        .type_name = type_name,
        .field_name = field_name,
        .target_type = try unsafe { allocator.dupe(u8, rhs) },
    };
}

/// Expand a `SimpleInvocation` into generated Rust `impl` source code.
pub fn expandSimpleInvocation(allocator: std.mem.Allocator, inv: *const SimpleInvocation): ![]u8 {
    const ty = TypeSpec.simple(inv.type_name);
    const field: FieldSelector = if (fnm := inv.field_name) FieldSelector.field(fnm) else FieldSelector.index(0);

    return switch (inv.kind) {
        .ImplAsRef => try genAsRef(allocator, AsRefSpec.direct(ty, field, inv.target_type)),
        .ImplAsMut => try genAsMut(allocator, AsRefSpec.direct(ty, field, inv.target_type)),
        .ForwardAsRef => try genAsRef(allocator, AsRefSpec.forwarded(ty, field, inv.target_type)),
        .ForwardAsMut => try genAsMut(allocator, AsRefSpec.forwarded(ty, field, inv.target_type)),
        .ImplDeref => try genDeref(allocator, DerefSpec.direct(ty, field, inv.target_type)),
        .ImplDerefMut => try genDerefMut(allocator, DerefSpec.direct(ty, field, inv.target_type)),
        .ImplDerefAndDerefMut => try genDerefBundle(allocator, DerefSpec.direct(ty, field, inv.target_type).withMut()),
        .ForwardDeref => try genDeref(allocator, DerefSpec.forwarded(ty, field, inv.target_type)),
        .ForwardDerefMut => try genDerefMut(allocator, DerefSpec.forwarded(ty, field, inv.target_type)),
        .ForwardDerefAndDerefMut => try genDerefBundle(allocator, DerefSpec.forwarded(ty, field, inv.target_type).withMut()),
        .ForwardDisplay => try genForwardDisplay(allocator, ty, field),
        .ForwardFmt => blk: {
            if (ft := FmtTrait.parse(inv.target_type)) {
                break :blk try genForwardFmtTrait(allocator, ty, field, ft);
            }
            break :blk try genForwardAllFmt(allocator, ty, field);
        },
        else => ImplMoreError.UnknownMacroName,
    };
}

/// Collector accumulating multiple expanded `impl` blocks for a crate or module.
pub struct ExpansionBuffer {
    pub blocks: std.ArrayList([]u8),

    pub static fn init(): ExpansionBuffer {
        return .{ .blocks = .empty };
    }

    pub fn pushOwned(*_, allocator: std.mem.Allocator, code: []u8): !void {
        try _.blocks.append(allocator, code);
    }

    pub fn count(): usize {
        return _.blocks.items.len;
    }

    pub fn joinAll(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.blocks.items.len) : (i += 1) {
            if (i > 0) try out.appendByte('\n');
            try out.appendSlice(_.blocks.items[i]);
        }
        return try out.toOwnedSlice();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (b of _.blocks.items) unsafe { allocator.free(b); }
        _.blocks.deinit(allocator);
    }
}

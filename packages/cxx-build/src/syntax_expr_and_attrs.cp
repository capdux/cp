// Extended attribute validation, discriminant arithmetic expression evaluator,
// and incremental BridgeFile API diff analyzer.
// 1:1 port of dtolnay/cxx `syntax/{attrs,discriminant}.rs` validation & diff helpers.

const std = @import("std");
import { Atom, DeriveTrait, Diagnostics, Span } from "./syntax_atom.cp";
import { ParsedAttrs } from "./syntax_cfg.cp";
import { ApiKind, BridgeFile } from "./syntax_types.cp";

pub enum AttrTargetKind {
    Module,
    Struct,
    Enum,
    ExternBlock,
    ExternType,
    ExternFn,
    Field,
    Variant,
}

/// Validates whether parsed attributes are permitted on a given CXX bridge item target.
pub fn validateAttrsForTarget(
    alloc: std.mem.Allocator,
    target: AttrTargetKind,
    attrs: ParsedAttrs,
    sp: Span,
    diag: *Diagnostics,
): !void {
    if (attrs.repr != null && target != AttrTargetKind.Enum) {
        try diag.push(alloc, sp, "#[repr(...)] is only allowed on shared enums in cxx::bridge");
    }
    if (attrs.derives.items.len > 0 && target != AttrTargetKind.Struct && target != AttrTargetKind.Enum) {
        try diag.push(alloc, sp, "#[derive(...)] is only allowed on shared structs and enums");
    }
    if (attrs.must_use && target != AttrTargetKind.ExternFn) {
        try diag.push(alloc, sp, "#[must_use] is only supported on extern functions");
    }
    if (attrs.self_type != null && target != AttrTargetKind.ExternFn) {
        try diag.push(alloc, sp, "#[Self = \"...\"] is only supported on associated extern functions");
    }
    if (attrs.namespace != null && (target == AttrTargetKind.Field || target == AttrTargetKind.Variant)) {
        try diag.push(alloc, sp, "#[namespace = \"...\"] cannot be placed on individual fields or enum variants");
    }
}

/// Evaluates simple constant integer expressions used in enum discriminants
/// (supports decimal, hex `0x`, binary `0b`, octal `0o`, unary `-`, `+`, and `1 << N` shifts).
pub fn evalDiscriminantExpr(raw: []const u8): !i128 {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) {
        return error.EmptyDiscriminantExpr;
    }

    if (shl := std.mem.indexOf(u8, s, "<<")) {
        const lhs = try evalDiscriminantExpr(s[0..shl]);
        const rhs = try evalDiscriminantExpr(s[shl + 2 ..]);
        if (rhs < 0 || rhs >= 127) {
            return error.ShiftOutOfRange;
        }
        const shift_amt: u7 = @intCast(rhs);
        return lhs << shift_amt;
    }

    if (bor := std.mem.indexOfScalar(u8, s, '|')) {
        const lhs = try evalDiscriminantExpr(s[0..bor]);
        const rhs = try evalDiscriminantExpr(s[bor + 1 ..]);
        return lhs | rhs;
    }

    if (s[0] == '-') {
        const mag = try evalDiscriminantExpr(s[1..]);
        return -mag;
    }
    if (s[0] == '+') {
        return try evalDiscriminantExpr(s[1..]);
    }

    let radix: u8 = 10;
    let body = s;
    if (std.mem.startsWith(u8, s, "0x") || std.mem.startsWith(u8, s, "0X")) {
        radix = 16;
        body = s[2..];
    } else if (std.mem.startsWith(u8, s, "0b") || std.mem.startsWith(u8, s, "0B")) {
        radix = 2;
        body = s[2..];
    } else if (std.mem.startsWith(u8, s, "0o") || std.mem.startsWith(u8, s, "0O")) {
        radix = 8;
        body = s[2..];
    }

    return std.fmt.parseInt(i128, body, radix) catch return error.InvalidDiscriminantLiteral;
}

/// Selects the smallest integer `Atom` representation that fits all discriminant values `[min_v, max_v]`.
pub fn inferMinimalEnumRepr(min_v: i128, max_v: i128): Atom {
    if (min_v >= 0) {
        if (max_v <= 255) return Atom.U8;
        if (max_v <= 65535) return Atom.U16;
        if (max_v <= 4294967295) return Atom.U32;
        return Atom.U64;
    }
    if (min_v >= -128 && max_v <= 127) return Atom.I8;
    if (min_v >= -32768 && max_v <= 32767) return Atom.I16;
    if (min_v >= -2147483648 && max_v <= 2147483647) return Atom.I32;
    return Atom.I64;
}

pub struct BridgeApiDiff {
    pub added_items: usize;
    pub removed_items: usize;
    pub unchanged_items: usize;

    pub fn hasChanges(): bool {
        return _.added_items > 0 || _.removed_items > 0;
    }
}

/// Computes a structural summary diff between two `BridgeFile` snapshots to support
/// incremental C++ bridge regeneration diagnostics.
pub fn diffBridgeApis(old_bridge: BridgeFile, new_bridge: BridgeFile): BridgeApiDiff {
    let unchanged: usize = 0;
    for (na of new_bridge.apis.items) {
        const n_name = apiPrimaryName(na);
        let found = false;
        for (oa of old_bridge.apis.items) {
            if (oa.kind == na.kind && std.mem.eql(u8, apiPrimaryName(oa), n_name)) {
                found = true;
                break;
            }
        }
        if (found) {
            unchanged += 1;
        }
    }
    const added = new_bridge.apis.items.len - unchanged;
    const removed = if (old_bridge.apis.items.len >= unchanged) old_bridge.apis.items.len - unchanged else 0;
    return BridgeApiDiff{
        .added_items = added,
        .removed_items = removed,
        .unchanged_items = unchanged,
    };
}

fn apiPrimaryName(api: anytype): []const u8 {
    switch (api.kind) {
        ApiKind.Include => {
            if (x := api.include_item) return x.path;
        },
        ApiKind.Struct => {
            if (x := api.struct_item) return x.name.rust;
        },
        ApiKind.Enum => {
            if (x := api.enum_item) return x.name.rust;
        },
        ApiKind.CxxType, ApiKind.RustType => {
            if (x := api.extern_type) return x.name.rust;
        },
        ApiKind.CxxFunction, ApiKind.RustFunction => {
            if (x := api.extern_fn) return x.name.rust;
        },
        ApiKind.TypeAlias => {
            if (x := api.type_alias) return x.name.rust;
        },
        ApiKind.Impl => return "impl",
    }
    return "";
}

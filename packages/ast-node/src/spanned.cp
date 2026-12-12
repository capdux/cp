// `#[derive(Spanned)]` codegen mirroring `ast_node/src/spanned.rs`.

const std = @import("std");
import {
    AstNodeError,
    DeriveInput,
    FieldDef,
    FieldsKind,
    VariantDef,
    extractAttrParen,
    hasEmptySpanAttr,
    isAttrName,
    isSpanUnknown,
} from "./types.cp";

pub struct SpanFieldFlags {
    pub lo: bool,
    pub hi: bool,
}

/// Parse `#[span(lo)]`, `#[span(hi)]`, or `#[span(lo, hi)]` on a field.
pub fn parseFieldSpanFlags(attrs: []const []const u8): !SpanFieldFlags {
    let lo = false;
    let hi = false;
    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (!isAttrName(raw, "span")) {
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, raw, "span")) {
            i += 1;
            continue;
        }
        if (inner := extractAttrParen(raw, "span")) {
            let start: usize = 0;
            let p: usize = 0;
            while (p <= inner.len) {
                if (p == inner.len or inner[p] == ',') {
                    const tok = std.mem.trim(u8, inner[start..p], " \t\r\n");
                    if (tok.len > 0) {
                        if (std.mem.eql(u8, tok, "lo")) {
                            lo = true;
                        } else if (std.mem.eql(u8, tok, "hi")) {
                            hi = true;
                        } else {
                            return AstNodeError.UnknownSpanAttr;
                        }
                    }
                    start = p + 1;
                }
                p += 1;
            }
        } else {
            return AstNodeError.UnknownSpanAttr;
        }
        i += 1;
    }
    return .{ .lo = lo, .hi = hi };
}

fn formatBindingName(allocator: std.mem.Allocator, idx: usize, field: FieldDef): ![]u8 {
    if (n := field.ident) {
        return std.fmt.allocPrint(allocator, "_{s}", .{n});
    }
    return std.fmt.allocPrint(allocator, "_{d}", .{idx});
}

fn formatVariantPattern(
    allocator: std.mem.Allocator,
    qual_path: []const u8,
    kind: FieldsKind,
    fields: []const FieldDef,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, qual_path);
    switch (kind) {
        .Unit => {},
        .Named => {
            try out.appendSlice(allocator, " { ");
            let i: usize = 0;
            while (i < fields.len) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                const fname = fields[i].ident orelse "_";
                const bind = try formatBindingName(allocator, i, fields[i]);
                defer allocator.free(bind);
                try out.appendSlice(allocator, fname);
                try out.appendSlice(allocator, ": ref ");
                try out.appendSlice(allocator, bind);
                i += 1;
            }
            try out.appendSlice(allocator, " }");
        },
        .Unnamed => {
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < fields.len) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                const bind = try formatBindingName(allocator, i, fields[i]);
                defer allocator.free(bind);
                try out.appendSlice(allocator, "ref ");
                try out.appendSlice(allocator, bind);
                i += 1;
            }
            try out.append(allocator, ')');
        },
    }
    return out.toOwnedSlice(allocator);
}

fn makeBodyForFields(
    allocator: std.mem.Allocator,
    variant_attrs: []const []const u8,
    kind: FieldsKind,
    fields: []const FieldDef,
): ![]u8 {
    if (isSpanUnknown(variant_attrs)) {
        return allocator.dupe(u8, "{ swc_common::DUMMY_SP }");
    }
    if (fields.len == 0) return AstNodeError.MissingSpanField;

    // Single unnamed field -> call `Spanned::span(_0)`
    if (fields.len == 1 and kind == .Unnamed) {
        const b0 = try formatBindingName(allocator, 0, fields[0]);
        defer allocator.free(b0);
        return std.fmt.allocPrint(allocator, "{{ swc_common::Spanned::span({s}) }}", .{b0});
    }

    // Explicit `#[span]` marker on a field
    let i: usize = 0;
    while (i < fields.len) {
        if (hasEmptySpanAttr(fields[i].attrs)) {
            const b = try formatBindingName(allocator, i, fields[i]);
            defer allocator.free(b);
            return std.fmt.allocPrint(allocator, "{{ swc_common::Spanned::span({s}) }}", .{b});
        }
        i += 1;
    }

    // Check if any field carries `#[span(...)]`
    let has_any_span = false;
    i = 0;
    while (i < fields.len) {
        let j: usize = 0;
        while (j < fields[i].attrs.len) {
            if (isAttrName(fields[i].attrs[j], "span")) {
                has_any_span = true;
                break;
            }
            j += 1;
        }
        if (has_any_span) break;
        i += 1;
    }

    if (!has_any_span) {
        i = 0;
        while (i < fields.len) {
            if (n := fields[i].ident) {
                if (std.mem.eql(u8, n, "span")) {
                    const b = try formatBindingName(allocator, i, fields[i]);
                    defer allocator.free(b);
                    return std.fmt.allocPrint(allocator, "{{ swc_common::Spanned::span({s}) }}", .{b});
                }
            }
            i += 1;
        }
        return AstNodeError.MissingSpanField;
    }

    // Look for `#[span(lo)]` and `#[span(hi)]`
    let lo_idx: usize? = null;
    let hi_idx: usize? = null;
    i = 0;
    while (i < fields.len) {
        const fl = try parseFieldSpanFlags(fields[i].attrs);
        if (fl.lo and lo_idx == null) lo_idx = i;
        if (fl.hi and hi_idx == null) hi_idx = i;
        i += 1;
    }
    const li = lo_idx orelse return AstNodeError.MissingSpanLoOrHi;
    const hi = hi_idx orelse return AstNodeError.MissingSpanLoOrHi;
    const lb = try formatBindingName(allocator, li, fields[li]);
    defer allocator.free(lb);
    const hb = try formatBindingName(allocator, hi, fields[hi]);
    defer allocator.free(hb);
    return std.fmt.allocPrint(
        allocator,
        "swc_common::Spanned::span({s}).with_hi(swc_common::Spanned::span({s}).hi())",
        .{ lb, hb },
    );
}

/// Emit `#[automatically_derived] impl swc_common::Spanned for <Ident>`.
pub fn deriveSpanned(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    if (input.data_kind == .Union) return AstNodeError.UnionUnsupported;

    let arms: std.ArrayListUnmanaged(u8) = .empty;
    defer arms.deinit(allocator);

    switch (input.data_kind) {
        .Struct => {
            const pat = try formatVariantPattern(allocator, input.ident, input.struct_fields_kind, input.struct_fields);
            defer allocator.free(pat);
            const body = try makeBodyForFields(allocator, input.attrs, input.struct_fields_kind, input.struct_fields);
            defer allocator.free(body);
            try arms.appendSlice(allocator, "            ");
            try arms.appendSlice(allocator, pat);
            try arms.appendSlice(allocator, " => ");
            try arms.appendSlice(allocator, body);
            try arms.appendSlice(allocator, ",\n");
        },
        .Enum => {
            let i: usize = 0;
            while (i < input.variants.len) {
                const v = input.variants[i];
                let a: usize = 0;
                while (a < v.attrs.len) {
                    if (isAttrName(v.attrs[a], "cfg")) {
                        try arms.appendSlice(allocator, "            #[");
                        try arms.appendSlice(allocator, v.attrs[a]);
                        try arms.appendSlice(allocator, "]\n");
                    }
                    a += 1;
                }
                const qual = try std.fmt.allocPrint(allocator, "{s}::{s}", .{ input.ident, v.ident });
                defer allocator.free(qual);
                const pat = try formatVariantPattern(allocator, qual, v.fields_kind, v.fields);
                defer allocator.free(pat);
                const body = try makeBodyForFields(allocator, v.attrs, v.fields_kind, v.fields);
                defer allocator.free(body);
                try arms.appendSlice(allocator, "            ");
                try arms.appendSlice(allocator, pat);
                try arms.appendSlice(allocator, " => ");
                try arms.appendSlice(allocator, body);
                try arms.appendSlice(allocator, ",\n");
                i += 1;
            }
        },
        .Union => return AstNodeError.UnionUnsupported,
    }

    return std.fmt.allocPrint(
        allocator,
        "#[automatically_derived]\nimpl{s} swc_common::Spanned for {s}{s}{s} {{\n    #[inline]\n    fn span(&self) -> swc_common::Span {{\n        match self {{\n{s}        }}\n    }}\n}}",
        .{ input.impl_generics, input.ident, input.ty_generics, input.where_clause, arms.items },
    );
}

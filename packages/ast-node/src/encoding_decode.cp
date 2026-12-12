// `#[derive(Decode)]` CBOR decoder codegen mirroring `ast_node/src/encoding/decode.rs`.

const std = @import("std");
import {
    AstNodeError,
    DeriveInput,
    EnumEncodingKind,
    classifyEnumEncoding,
    encodingWith,
    isEncodingIgnore,
    isEncodingUnknown,
} from "./types.cp";

fn expandStructDecode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    const is_named = input.struct_fields_kind == .Named;
    let field_lets: std.ArrayListUnmanaged(u8) = .empty;
    defer field_lets.deinit(allocator);
    let build_names: std.ArrayListUnmanaged(u8) = .empty;
    defer build_names.deinit(allocator);

    let count: usize = 0;
    let i: usize = 0;
    while (i < input.struct_fields.len) {
        const f = input.struct_fields[i];
        const fname = if (n := f.ident)
            try allocator.dupe(u8, n)
        else
            try std.fmt.allocPrint(allocator, "unit{d}", .{i});
        defer allocator.free(fname);

        if (i > 0) try build_names.appendSlice(allocator, ", ");
        try build_names.appendSlice(allocator, fname);

        const with_opt = encodingWith(f.attrs);
        const ignored = isEncodingIgnore(f.attrs);
        if (with_opt != null and ignored) return AstNodeError.BothWithAndIgnoreOnField;

        if (!ignored) count += 1;

        if (ignored) {
            const line = try std.fmt.allocPrint(
                allocator,
                "            let {s} = <{s} as Default>::default();\n",
                .{ fname, f.ty },
            );
            defer allocator.free(line);
            try field_lets.appendSlice(allocator, line);
        } else if (w := with_opt) {
            const line = try std.fmt.allocPrint(
                allocator,
                "            let {s} = <{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0;\n",
                .{ fname, w, f.ty },
            );
            defer allocator.free(line);
            try field_lets.appendSlice(allocator, line);
        } else {
            const line = try std.fmt.allocPrint(
                allocator,
                "            let {s} = <{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;\n",
                .{ fname, f.ty },
            );
            defer allocator.free(line);
            try field_lets.appendSlice(allocator, line);
        }
        i += 1;
    }

    const build_expr = if (is_named)
        try std.fmt.allocPrint(allocator, "{s} {{ {s} }}", .{ input.ident, build_names.items })
    else
        try std.fmt.allocPrint(allocator, "{s}({s})", .{ input.ident, build_names.items });
    defer allocator.free(build_expr);

    const head = if (count != 1)
        try allocator.dupe(u8, "        let len = <cbor4ii::core::types::Array<()>>::len(reader)?.unwrap();\n")
    else
        try allocator.dupe(u8, "");
    defer allocator.free(head);

    const tail = if (count != 1)
        try std.fmt.allocPrint(
            allocator,
            "        for _ in 0..(len - {d}) {{\n            cbor4ii::core::dec::IgnoredAny::decode(reader)?;\n        }}\n",
            .{count},
        )
    else
        try allocator.dupe(u8, "");
    defer allocator.free(tail);

    return std.fmt.allocPrint(
        allocator,
        "impl<'de> cbor4ii::core::dec::Decode<'de> for {s} {{\n    #[inline]\n    fn decode<R: cbor4ii::core::dec::Read<'de>>(reader: &mut R) -> Result<Self, cbor4ii::core::error::DecodeError<R::Error>> {{\n{s}        let value = {{\n{s}            {s}\n        }};\n{s}        Ok(value)\n    }}\n}}",
        .{ input.ident, head, field_lets.items, build_expr, tail },
    );
}

fn expandEnumDecode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    const enum_kind = try classifyEnumEncoding(input.variants);

    let arms: std.ArrayListUnmanaged(u8) = .empty;
    defer arms.deinit(allocator);
    let unknown_arm: ([]u8)? = null;
    defer if (u := unknown_arm) allocator.free(u);

    let start_idx: usize = 0;
    if (input.variants.len > 0 and isEncodingUnknown(input.variants[0].attrs)) {
        const uv = input.variants[0];
        if (uv.discriminant != null) return AstNodeError.UnknownVariantHasDiscriminant;
        if (encodingWith(uv.attrs) != null) return AstNodeError.UnknownVariantHasWith;
        if (enum_kind == .Struct) return AstNodeError.UnknownVariantNotAllowedInStructEnum;
        if (uv.fields_kind != .Unnamed) return AstNodeError.InvalidUnknownVariantFields;
        if (uv.fields.len == 1) {
            if (enum_kind != .Unit) return AstNodeError.InconsistentEnumMemberTypes;
            unknown_arm = try std.fmt.allocPrint(
                allocator,
                "            tag => {s}::{s}(tag as u32),\n",
                .{ input.ident, uv.ident },
            );
        } else if (uv.fields.len == 2) {
            if (enum_kind != .One) return AstNodeError.InconsistentEnumMemberTypes;
            const val_ty = uv.fields[1].ty;
            unknown_arm = try std.fmt.allocPrint(
                allocator,
                "            tag => {{\n                let tag: u32 = tag.try_into().map_err(|_| cbor4ii::core::error::DecodeError::CastOverflow {{ name: &\"unknown-tag\" }})?;\n                let val = <{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;\n                {s}::{s}(tag, val)\n            }},\n",
                .{ val_ty, input.ident, uv.ident },
            );
        } else {
            return AstNodeError.InvalidUnknownVariantFields;
        }
        start_idx = 1;
    }

    let disc: u32 = 0;
    let i = start_idx;
    while (i < input.variants.len) {
        const v = input.variants[i];
        if (isEncodingUnknown(v.attrs)) return AstNodeError.UnknownVariantMustBeFirst;
        if (d := v.discriminant) {
            disc = d;
        }
        disc += 1;
        const idx = disc;

        switch (enum_kind) {
            .Unit => {
                if (encodingWith(v.attrs) != null) return AstNodeError.UnitVariantHasWith;
                const line = try std.fmt.allocPrint(
                    allocator,
                    "            {d} => {s}::{s},\n",
                    .{ idx, input.ident, v.ident },
                );
                defer allocator.free(line);
                try arms.appendSlice(allocator, line);
            },
            .One => {
                const val_ty = v.fields[0].ty;
                const expr = if (w := encodingWith(v.attrs))
                    try std.fmt.allocPrint(allocator, "<{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0", .{ w, val_ty })
                else
                    try std.fmt.allocPrint(allocator, "<{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?", .{val_ty});
                defer allocator.free(expr);
                const line = try std.fmt.allocPrint(
                    allocator,
                    "            {d} => {s}::{s}({s}),\n",
                    .{ idx, input.ident, v.ident, expr },
                );
                defer allocator.free(line);
                try arms.appendSlice(allocator, line);
            },
            .Struct => {
                const is_named = v.fields_kind == .Named;
                let names_buf: std.ArrayListUnmanaged(u8) = .empty;
                defer names_buf.deinit(allocator);
                let stmts_buf: std.ArrayListUnmanaged(u8) = .empty;
                defer stmts_buf.deinit(allocator);

                let fi: usize = 0;
                while (fi < v.fields.len) {
                    const f = v.fields[fi];
                    const fname = if (n := f.ident)
                        try allocator.dupe(u8, n)
                    else
                        try std.fmt.allocPrint(allocator, "unit{d}", .{fi});
                    defer allocator.free(fname);

                    if (fi > 0) try names_buf.appendSlice(allocator, ", ");
                    try names_buf.appendSlice(allocator, fname);

                    if (w := encodingWith(f.attrs)) {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                    let {s} = <{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0;\n",
                            .{ fname, w, f.ty },
                        );
                        defer allocator.free(s);
                        try stmts_buf.appendSlice(allocator, s);
                    } else {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                    let {s} = <{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;\n",
                            .{ fname, f.ty },
                        );
                        defer allocator.free(s);
                        try stmts_buf.appendSlice(allocator, s);
                    }
                    fi += 1;
                }

                const build_v = if (is_named)
                    try std.fmt.allocPrint(allocator, "{s}::{s} {{ {s} }}", .{ input.ident, v.ident, names_buf.items })
                else
                    try std.fmt.allocPrint(allocator, "{s}::{s}({s})", .{ input.ident, v.ident, names_buf.items });
                defer allocator.free(build_v);

                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            {d} => {{\n                let len = cbor4ii::core::types::Array::len(reader)?.unwrap();\n                let value = {{\n{s}                    {s}\n                }};\n                for _ in 0..(len - {d}) {{\n                    cbor4ii::core::dec::IgnoredAny::decode(reader)?;\n                }}\n                value\n            }},\n",
                    .{ idx, stmts_buf.items, build_v, v.fields.len },
                );
                defer allocator.free(arm);
                try arms.appendSlice(allocator, arm);
            },
        }
        i += 1;
    }

    if (u := unknown_arm) {
        try arms.appendSlice(allocator, u);
    } else {
        const fallback = try std.fmt.allocPrint(
            allocator,
            "            tag => {{\n                let err = cbor4ii::core::error::DecodeError::Custom {{ name: &\"{s}\", num: tag as u32 }};\n                return Err(err);\n            }},\n",
            .{input.ident},
        );
        defer allocator.free(fallback);
        try arms.appendSlice(allocator, fallback);
    }

    const tag_stmt = if (enum_kind == .Unit)
        "        let tag = <u64 as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;"
    else
        "        let tag = <cbor4ii::core::types::Tag<()>>::tag(reader)?;";

    return std.fmt.allocPrint(
        allocator,
        "impl<'de> cbor4ii::core::dec::Decode<'de> for {s} {{\n    #[inline]\n    fn decode<R: cbor4ii::core::dec::Read<'de>>(reader: &mut R) -> Result<Self, cbor4ii::core::error::DecodeError<R::Error>> {{\n{s}\n        let value = match tag {{\n{s}        }};\n        Ok(value)\n    }}\n}}",
        .{ input.ident, tag_stmt, arms.items },
    );
}

/// Emit `impl<'de> cbor4ii::core::dec::Decode<'de> for <Ident>`.
pub fn deriveDecode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    return switch (input.data_kind) {
        .Struct => expandStructDecode(allocator, input),
        .Enum => expandEnumDecode(allocator, input),
        .Union => AstNodeError.UnionUnsupported,
    };
}

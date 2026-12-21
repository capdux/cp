// `#[derive(Decode)]` CBOR decoder codegen mirroring `ast_node/src/encoding/decode.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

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
    let field_lets = OwnedBytes.init(allocator);
    let build_names = OwnedBytes.init(allocator);

    let count: usize = 0;
    let i: usize = 0;
    while (i < input.struct_fields.len) {
        const f = input.struct_fields[i];
        const fname = if (n := f.ident)
            try unsafe { allocator.dupe(u8, n) }
        else
            try std.fmt.allocPrint(allocator, "unit{d}", .{i});
        defer { unsafe { allocator.free(fname); } }

        if (i > 0) try build_names.appendSlice(", ");
        try build_names.appendSlice(fname);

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
            defer { unsafe { allocator.free(line); } }
            try field_lets.appendSlice(line);
        } else if (w := with_opt) {
            const line = try std.fmt.allocPrint(
                allocator,
                "            let {s} = <{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0;\n",
                .{ fname, w, f.ty },
            );
            defer { unsafe { allocator.free(line); } }
            try field_lets.appendSlice(line);
        } else {
            const line = try std.fmt.allocPrint(
                allocator,
                "            let {s} = <{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;\n",
                .{ fname, f.ty },
            );
            defer { unsafe { allocator.free(line); } }
            try field_lets.appendSlice(line);
        }
        i += 1;
    }

    const build_expr = if (is_named)
        try std.fmt.allocPrint(allocator, "{s} {{ {s} }}", .{ input.ident, build_names.items })
    else
        try std.fmt.allocPrint(allocator, "{s}({s})", .{ input.ident, build_names.items });
    defer { unsafe { allocator.free(build_expr); } }

    const head = if (count != 1)
        try unsafe { allocator.dupe(u8, "        let len = <cbor4ii::core::types::Array<()>>::len(reader)?.unwrap();\n") }
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(head); } }

    const tail = if (count != 1)
        try std.fmt.allocPrint(
            allocator,
            "        for _ in 0..(len - {d}) {{\n            cbor4ii::core::dec::IgnoredAny::decode(reader)?;\n        }}\n",
            .{count},
        )
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(tail); } }

    return std.fmt.allocPrint(
        allocator,
        "impl<'de> cbor4ii::core::dec::Decode<'de> for {s} {{\n    #[inline]\n    fn decode<R: cbor4ii::core::dec::Read<'de>>(reader: &mut R) -> Result<Self, cbor4ii::core::error::DecodeError<R::Error>> {{\n{s}        let value = {{\n{s}            {s}\n        }};\n{s}        Ok(value)\n    }}\n}}",
        .{ input.ident, head, field_lets.items, build_expr, tail },
    );
}

fn expandEnumDecode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    const enum_kind = try classifyEnumEncoding(input.variants);

    let arms = OwnedBytes.init(allocator);
    let unknown_arm: ([]u8)? = null;
    defer if (u := unknown_arm) unsafe { allocator.free(u); }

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
                defer { unsafe { allocator.free(line); } }
                try arms.appendSlice(line);
            },
            .One => {
                const val_ty = v.fields[0].ty;
                const expr = if (w := encodingWith(v.attrs))
                    try std.fmt.allocPrint(allocator, "<{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0", .{ w, val_ty })
                else
                    try std.fmt.allocPrint(allocator, "<{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?", .{val_ty});
                defer { unsafe { allocator.free(expr); } }
                const line = try std.fmt.allocPrint(
                    allocator,
                    "            {d} => {s}::{s}({s}),\n",
                    .{ idx, input.ident, v.ident, expr },
                );
                defer { unsafe { allocator.free(line); } }
                try arms.appendSlice(line);
            },
            .Struct => {
                const is_named = v.fields_kind == .Named;
                let names_buf = OwnedBytes.init(allocator);
                let stmts_buf = OwnedBytes.init(allocator);

                let fi: usize = 0;
                while (fi < v.fields.len) {
                    const f = v.fields[fi];
                    const fname = if (n := f.ident)
                        try unsafe { allocator.dupe(u8, n) }
                    else
                        try std.fmt.allocPrint(allocator, "unit{d}", .{fi});
                    defer { unsafe { allocator.free(fname); } }

                    if (fi > 0) try names_buf.appendSlice(", ");
                    try names_buf.appendSlice(fname);

                    if (w := encodingWith(f.attrs)) {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                    let {s} = <{s}<{s}> as cbor4ii::core::dec::Decode<'_>>::decode(reader)?.0;\n",
                            .{ fname, w, f.ty },
                        );
                        defer { unsafe { allocator.free(s); } }
                        try stmts_buf.appendSlice(s);
                    } else {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                    let {s} = <{s} as cbor4ii::core::dec::Decode<'_>>::decode(reader)?;\n",
                            .{ fname, f.ty },
                        );
                        defer { unsafe { allocator.free(s); } }
                        try stmts_buf.appendSlice(s);
                    }
                    fi += 1;
                }

                const build_v = if (is_named)
                    try std.fmt.allocPrint(allocator, "{s}::{s} {{ {s} }}", .{ input.ident, v.ident, names_buf.items })
                else
                    try std.fmt.allocPrint(allocator, "{s}::{s}({s})", .{ input.ident, v.ident, names_buf.items });
                defer { unsafe { allocator.free(build_v); } }

                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            {d} => {{\n                let len = cbor4ii::core::types::Array::len(reader)?.unwrap();\n                let value = {{\n{s}                    {s}\n                }};\n                for _ in 0..(len - {d}) {{\n                    cbor4ii::core::dec::IgnoredAny::decode(reader)?;\n                }}\n                value\n            }},\n",
                    .{ idx, stmts_buf.items, build_v, v.fields.len },
                );
                defer { unsafe { allocator.free(arm); } }
                try arms.appendSlice(arm);
            },
        }
        i += 1;
    }

    if (u := unknown_arm) {
        try arms.appendSlice(u);
    } else {
        const fallback = try std.fmt.allocPrint(
            allocator,
            "            tag => {{\n                let err = cbor4ii::core::error::DecodeError::Custom {{ name: &\"{s}\", num: tag as u32 }};\n                return Err(err);\n            }},\n",
            .{input.ident},
        );
        defer { unsafe { allocator.free(fallback); } }
        try arms.appendSlice(fallback);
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

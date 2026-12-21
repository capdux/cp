// `#[derive(Encode)]` CBOR encoder codegen mirroring `ast_node/src/encoding/encode.rs`.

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

fn expandStructEncode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    let stmts = OwnedBytes.init(allocator);
    let count: usize = 0;

    let i: usize = 0;
    while (i < input.struct_fields.len) {
        const f = input.struct_fields[i];
        if (isEncodingIgnore(f.attrs)) {
            i += 1;
            continue;
        }
        const field_path = if (n := f.ident)
            try std.fmt.allocPrint(allocator, "self.{s}", .{n})
        else
            try std.fmt.allocPrint(allocator, "self.{d}", .{i});
        defer { unsafe { allocator.free(field_path); } }

        if (w := encodingWith(f.attrs)) {
            const line = try std.fmt.allocPrint(
                allocator,
                "        cbor4ii::core::enc::Encode::encode(&{s}(&{s}), writer)?;\n",
                .{ w, field_path },
            );
            defer { unsafe { allocator.free(line); } }
            try stmts.appendSlice(line);
        } else {
            const line = try std.fmt.allocPrint(
                allocator,
                "        cbor4ii::core::enc::Encode::encode(&{s}, writer)?;\n",
                .{field_path},
            );
            defer { unsafe { allocator.free(line); } }
            try stmts.appendSlice(line);
        }
        count += 1;
        i += 1;
    }

    const head = if (count != 1)
        try std.fmt.allocPrint(allocator, "        <cbor4ii::core::types::Array<()>>::bounded({d}, writer)?;\n", .{count})
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(head); } }

    return std.fmt.allocPrint(
        allocator,
        "impl cbor4ii::core::enc::Encode for {s} {{\n    #[inline]\n    fn encode<W: cbor4ii::core::enc::Write>(&self, writer: &mut W) -> Result<(), cbor4ii::core::error::EncodeError<W::Error>> {{\n{s}{s}        Ok(())\n    }}\n}}",
        .{ input.ident, head, stmts.items },
    );
}

fn expandEnumEncode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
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
                "            {s}::{s}(tag) => tag.encode(writer)?,\n",
                .{ input.ident, uv.ident },
            );
        } else if (uv.fields.len == 2) {
            if (enum_kind != .One) return AstNodeError.InconsistentEnumMemberTypes;
            unknown_arm = try std.fmt.allocPrint(
                allocator,
                "            {s}::{s}(tag, value) => cbor4ii::core::types::Tag((*tag).into(), &*value).encode(writer)?,\n",
                .{ input.ident, uv.ident },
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
                    "            {s}::{s} => {d}.encode(writer)?,\n",
                    .{ input.ident, v.ident, idx },
                );
                defer { unsafe { allocator.free(line); } }
                try arms.appendSlice(line);
            },
            .One => {
                const val_expr = if (w := encodingWith(v.attrs))
                    try std.fmt.allocPrint(allocator, "&{s}(&*value)", .{w})
                else
                    try unsafe { allocator.dupe(u8, "&*value") };
                defer { unsafe { allocator.free(val_expr); } }
                const line = try std.fmt.allocPrint(
                    allocator,
                    "            {s}::{s}(value) => {{\n                cbor4ii::core::types::Tag({d}.into(), {s}).encode(writer)?;\n            }},\n",
                    .{ input.ident, v.ident, idx, val_expr },
                );
                defer { unsafe { allocator.free(line); } }
                try arms.appendSlice(line);
            },
            .Struct => {
                const is_named = v.fields_kind == .Named;
                let bind_list = OwnedBytes.init(allocator);
                let field_stmts = OwnedBytes.init(allocator);

                let fi: usize = 0;
                while (fi < v.fields.len) {
                    const f = v.fields[fi];
                    const fname = if (n := f.ident)
                        try unsafe { allocator.dupe(u8, n) }
                    else
                        try std.fmt.allocPrint(allocator, "unit{d}", .{fi});
                    defer { unsafe { allocator.free(fname); } }

                    if (fi > 0) try bind_list.appendSlice(", ");
                    try bind_list.appendSlice(fname);

                    if (w := encodingWith(f.attrs)) {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                cbor4ii::core::enc::Encode::encode(&{s}(&*{s}), writer)?;\n",
                            .{ w, fname },
                        );
                        defer { unsafe { allocator.free(s); } }
                        try field_stmts.appendSlice(s);
                    } else {
                        const s = try std.fmt.allocPrint(
                            allocator,
                            "                cbor4ii::core::enc::Encode::encode(&*{s}, writer)?;\n",
                            .{fname},
                        );
                        defer { unsafe { allocator.free(s); } }
                        try field_stmts.appendSlice(s);
                    }
                    fi += 1;
                }

                const open_d = if (is_named) " { " else "(";
                const close_d = if (is_named) " }" else ")";
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            {s}::{s}{s}{s}{s} => {{\n                cbor4ii::core::types::Tag({d}.into(), cbor4ii::core::types::Nothing).encode(writer)?;\n                cbor4ii::core::types::Array::bounded({d}, writer)?;\n{s}            }},\n",
                    .{ input.ident, v.ident, open_d, bind_list.items, close_d, idx, v.fields.len, field_stmts.items },
                );
                defer { unsafe { allocator.free(arm); } }
                try arms.appendSlice(arm);
            },
        }
        i += 1;
    }

    if (u := unknown_arm) {
        try arms.appendSlice(u);
    }

    return std.fmt.allocPrint(
        allocator,
        "impl cbor4ii::core::enc::Encode for {s} {{\n    #[inline]\n    fn encode<W: cbor4ii::core::enc::Write>(&self, writer: &mut W) -> Result<(), cbor4ii::core::error::EncodeError<W::Error>> {{\n        match self {{\n{s}        }}\n        Ok(())\n    }}\n}}",
        .{ input.ident, arms.items },
    );
}

/// Emit `impl cbor4ii::core::enc::Encode for <Ident>`.
pub fn deriveEncode(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    return switch (input.data_kind) {
        .Struct => expandStructEncode(allocator, input),
        .Enum => expandEnumEncode(allocator, input),
        .Union => AstNodeError.UnionUnsupported,
    };
}

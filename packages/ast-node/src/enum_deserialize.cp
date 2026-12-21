// `#[derive(DeserializeEnum)]` tag-based serde deserializer codegen mirroring `enum_deserialize.rs`.

const std = @import("std");
import {
    AstNodeError,
    DeriveInput,
    extractAttrParen,
    isAttrName,
    isEncodingUnknown,
} from "./types.cp";

/// Extract all string literals from `#[tag("A")]` or `#[tag("A", "B")]` attributes on a variant.
pub fn extractVariantTags(allocator: std.mem.Allocator, attrs: []const []const u8): ![][]const u8 {
    let tags: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer tags.deinit(allocator);

    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (!isAttrName(raw, "tag")) {
            i += 1;
            continue;
        }
        const inner = extractAttrParen(raw, "tag") orelse return AstNodeError.InvalidTagAttribute;
        let p: usize = 0;
        while (p < inner.len) {
            while (p < inner.len and (inner[p] == ' ' or inner[p] == '\t' or inner[p] == ',' or inner[p] == '\r' or inner[p] == '\n')) : (p += 1) {}
            if (p >= inner.len) break;
            if (inner[p] != '"') return AstNodeError.InvalidTagAttribute;
            const end_q = std.mem.indexOfScalarPos(u8, inner, p + 1, '"') orelse return AstNodeError.InvalidTagAttribute;
            try tags.append(allocator, inner[p + 1 .. end_q]);
            p = end_q + 1;
        }
        i += 1;
    }

    if (tags.items.len == 0) return AstNodeError.EnumVariantMissingTag;
    return tags.toOwnedSlice(allocator);
}

/// Emit `#[cfg(feature = "serde-impl")] impl<'de> serde::Deserialize<'de> for <Ident>`.
pub fn deriveDeserializeEnum(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    if (input.data_kind != .Enum) return AstNodeError.NonEnumForDeserializeEnum;

    let has_wildcard = false;
    let all_tags: std.ArrayListUnmanaged([]const u8) = .empty;
    defer all_tags.deinit(allocator);

    let variants_enum_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer variants_enum_buf.deinit(allocator);

    let match_arms_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer match_arms_buf.deinit(allocator);

    let visit_str_arms: std.ArrayListUnmanaged(u8) = .empty;
    defer visit_str_arms.deinit(allocator);

    let visit_bytes_arms: std.ArrayListUnmanaged(u8) = .empty;
    defer visit_bytes_arms.deinit(allocator);

    let i: usize = 0;
    while (i < input.variants.len) {
        const v = input.variants[i];
        if (isEncodingUnknown(v.attrs)) {
            i += 1;
            continue;
        }
        if (v.fields_kind != .Unnamed or v.fields.len != 1) {
            return AstNodeError.EnumVariantMustBeSingleUnnamed;
        }
        const field_ty = v.fields[0].ty;
        const tags = try extractVariantTags(allocator, v.attrs);
        defer { unsafe { allocator.free(tags); } }

        try variants_enum_buf.appendSlice(allocator, "            ");
        try variants_enum_buf.appendSlice(allocator, v.ident);
        try variants_enum_buf.appendSlice(allocator, ",\n");

        const arm = try std.fmt.allocPrint(
            allocator,
            "            __TypeVariant::{s} => swc_common::private::serde::Result::map(<{s} as serde::Deserialize>::deserialize(swc_common::private::serde::de::ContentDeserializer::<__D::Error>::new(__content)), Self::{s}),\n",
            .{ v.ident, field_ty, v.ident },
        );
        defer { unsafe { allocator.free(arm); } }
        try match_arms_buf.appendSlice(allocator, arm);

        const is_wild = tags.len == 1 and std.mem.eql(u8, tags[0], "*");
        if (is_wild) {
            has_wildcard = true;
            const s_arm = try std.fmt.allocPrint(allocator, "                        _ => Ok(__TypeVariant::{s}),\n", .{v.ident});
            defer { unsafe { allocator.free(s_arm); } }
            try visit_str_arms.appendSlice(allocator, s_arm);
            try visit_bytes_arms.appendSlice(allocator, s_arm);
        } else {
            try visit_str_arms.appendSlice(allocator, "                        ");
            try visit_bytes_arms.appendSlice(allocator, "                        ");
            let t: usize = 0;
            while (t < tags.len) {
                try all_tags.append(allocator, tags[t]);
                if (t > 0) {
                    try visit_str_arms.appendSlice(allocator, " | ");
                    try visit_bytes_arms.appendSlice(allocator, " | ");
                }
                try visit_str_arms.append(allocator, '"');
                try visit_str_arms.appendSlice(allocator, tags[t]);
                try visit_str_arms.append(allocator, '"');

                try visit_bytes_arms.appendSlice(allocator, "b\"");
                try visit_bytes_arms.appendSlice(allocator, tags[t]);
                try visit_bytes_arms.append(allocator, '"');
                t += 1;
            }
            const tail = try std.fmt.allocPrint(allocator, " => Ok(__TypeVariant::{s}),\n", .{v.ident});
            defer { unsafe { allocator.free(tail); } }
            try visit_str_arms.appendSlice(allocator, tail);
            try visit_bytes_arms.appendSlice(allocator, tail);
        }
        i += 1;
    }

    if (!has_wildcard) {
        try visit_str_arms.appendSlice(
            allocator,
            "                        _ => swc_common::private::serde::Err(serde::de::Error::unknown_variant(__value, VARIANTS)),\n",
        );
        try visit_bytes_arms.appendSlice(
            allocator,
            "                        _ => { let __value = &swc_common::private::serde::from_utf8_lossy(__value); swc_common::private::serde::Err(serde::de::Error::unknown_variant(__value, VARIANTS)) },\n",
        );
    }

    let variants_slice_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer variants_slice_buf.deinit(allocator);
    let k: usize = 0;
    while (k < all_tags.items.len) {
        if (k > 0) try variants_slice_buf.appendSlice(allocator, ", ");
        try variants_slice_buf.append(allocator, '"');
        try variants_slice_buf.appendSlice(allocator, all_tags.items[k]);
        try variants_slice_buf.append(allocator, '"');
        k += 1;
    }

    return std.fmt.allocPrint(
        allocator,
        "#[cfg(feature = \"serde-impl\")]\nimpl<'de> serde::Deserialize<'de> for {s}{s}{s} {{\n    #[allow(unreachable_code)]\n    fn deserialize<__D>(__deserializer: __D) -> ::std::result::Result<Self, __D::Error>\n    where\n        __D: serde::Deserializer<'de>,\n    {{\n        enum __TypeVariant {{\n{s}        }}\n        let __content = swc_common::private::content::deserialize_content(__deserializer)?;\n        let __tagged = {{\n            static VARIANTS: &[&str] = &[{s}];\n            struct __TypeVariantVisitor;\n            impl<'de> serde::de::Visitor<'de> for __TypeVariantVisitor {{\n                type Value = __TypeVariant;\n                fn expecting(&self, __formatter: &mut swc_common::private::serde::Formatter) -> swc_common::private::serde::fmt::Result {{\n                    swc_common::private::serde::Formatter::write_str(__formatter, \"variant identifier\")\n                }}\n                fn visit_str<__E>(self, __value: &str) -> swc_common::private::serde::Result<Self::Value, __E> where __E: serde::de::Error {{\n                    match __value {{\n{s}                    }}\n                }}\n                fn visit_bytes<__E>(self, __value: &[u8]) -> swc_common::private::serde::Result<Self::Value, __E> where __E: serde::de::Error {{\n                    match __value {{\n{s}                    }}\n                }}\n            }}\n            impl<'de> serde::Deserialize<'de> for __TypeVariant {{\n                #[inline]\n                fn deserialize<__D>(__deserializer: __D) -> swc_common::private::serde::Result<Self, __D::Error> where __D: serde::Deserializer<'de> {{\n                    serde::Deserializer::deserialize_identifier(__deserializer, __TypeVariantVisitor)\n                }}\n            }}\n            let ty = swc_common::serializer::Type::deserialize(swc_common::private::serde::de::ContentRefDeserializer::<__D::Error>::new(&__content))?;\n            __TypeVariant::deserialize(swc_common::private::serde::de::ContentDeserializer::<__D::Error>::new(swc_common::private::serde::de::Content::Str(&ty.ty)))?\n        }};\n        match __tagged {{\n{s}        }}\n    }}\n}}",
        .{
            input.ident,
            input.ty_generics,
            input.where_clause,
            variants_enum_buf.items,
            variants_slice_buf.items,
            visit_str_arms.items,
            visit_bytes_arms.items,
            match_arms_buf.items,
        },
    );
}

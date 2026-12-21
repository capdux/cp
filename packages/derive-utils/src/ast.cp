// `EnumData` AST validator and accessor mirroring `derive_utils/src/ast.rs`.

const std = @import("std");

pub const DeriveUtilsError = error{
    EmptyEnum,
    EnumWithDiscriminant,
    VariantWithZeroFields,
    VariantWithMultipleFields,
    VariantWithNamedFields,
    MethodHasBody,
    MethodMissingReceiver,
    ReceiverNotFirstArg,
    UnsupportedReceiverType,
    OutOfMemory,
};

pub enum VariantFieldsKind {
    Unnamed,
    Named,
    Unit,
}

const EMPTY_TYPES_BACKING: [1][]const u8 = .{""};
const EMPTY_TYPES: []const []const u8 = EMPTY_TYPES_BACKING[0..0];

pub struct EnumVariantDef {
    pub ident: []const u8,
    pub fields_kind: VariantFieldsKind,
    pub field_types: []const []const u8,
    pub has_discriminant: bool,

    pub static fn unit(ident: []const u8): EnumVariantDef {
        return .{
            .ident = ident,
            .fields_kind = .Unit,
            .field_types = EMPTY_TYPES,
            .has_discriminant = false,
        };
    }
}

pub struct EnumVariantSingle {
    pub ident: []const u8,
    pub field_type: []const u8,
}

pub struct EnumInput {
    pub ident: []const u8,
    pub generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub variants: []const EnumVariantDef,
}

/// Validated enum representation where every variant has exactly one unnamed field and no discriminant.
pub struct EnumData {
    pub ident: []const u8,
    pub generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub variants: []EnumVariantSingle,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.variants.len > 0) unsafe { allocator.free(_.variants); }
    }

    /// Validate `input` and construct `EnumData`, mirroring `impl Parse for EnumData`.
    pub static fn parse(allocator: std.mem.Allocator, input: EnumInput): !EnumData {
        if (input.variants.len == 0) return DeriveUtilsError.EmptyEnum;

        let out: std.ArrayListUnmanaged(EnumVariantSingle) = .empty;
        errdefer out.deinit(allocator);

        let i: usize = 0;
        while (i < input.variants.len) {
            const v = input.variants[i];
            if (v.has_discriminant) return DeriveUtilsError.EnumWithDiscriminant;
            switch (v.fields_kind) {
                .Unit => return DeriveUtilsError.VariantWithZeroFields,
                .Named => return DeriveUtilsError.VariantWithNamedFields,
                .Unnamed => {
                    if (v.field_types.len == 0) return DeriveUtilsError.VariantWithZeroFields;
                    if (v.field_types.len != 1) return DeriveUtilsError.VariantWithMultipleFields;
                    try out.append(allocator, .{ .ident = v.ident, .field_type = v.field_types[0] });
                },
            }
            i += 1;
        }

        return .{
            .ident = input.ident,
            .generics = input.generics,
            .ty_generics = input.ty_generics,
            .where_clause = input.where_clause,
            .variants = try out.toOwnedSlice(allocator),
        };
    }

    /// Construct `EnumData` directly from validated `(ident, field_type)` pairs.
    pub static fn fromPairs(
        allocator: std.mem.Allocator,
        ident: []const u8,
        generics: []const u8,
        ty_generics: []const u8,
        where_clause: []const u8,
        pairs: []const EnumVariantSingle,
    ): !EnumData {
        if (pairs.len == 0) return DeriveUtilsError.EmptyEnum;
        const owned = try unsafe { allocator.dupe(EnumVariantSingle, pairs) };
        return .{
            .ident = ident,
            .generics = generics,
            .ty_generics = ty_generics,
            .where_clause = where_clause,
            .variants = owned,
        };
    }

    pub fn variantCount(): usize {
        return _.variants.len;
    }

    pub fn firstFieldType(): []const u8 {
        return _.variants[0].field_type;
    }
}

// Type definitions for CP

export class VariantSpec {
    name: &[]u8,
    field_types: &[]&[]u8,
    is_tuple: bool,
    ignore: bool,
    fn init(name: &[]u8, field_types: &[]&[]u8, is_tuple: bool, ignore: bool): VariantSpec;
}

export class EnumSpec {
    ident: &[]u8,
    generics: &[]u8,
    variants: &[]VariantSpec,
    fn init(ident: &[]u8, generics: &[]u8, variants: &[]VariantSpec): EnumSpec;
}

export fn isIgnoredAttr(attr_str: &[]u8): bool;
export fn deriveFromVariant(allocator: std.mem.Allocator, spec: EnumSpec): ![]u8;

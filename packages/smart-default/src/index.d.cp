// Type definitions for CP

export enum ConversionStrategy {
    NoConversion,
    Into
}

export enum DefaultAttrKind {
    Path,
    NameValue,
    List,
    CodeHack
}

export class DefaultAttr {
    kind: DefaultAttrKind,
    code: (&[]u8)?,
    explicit_strategy: ConversionStrategy?,
    fn marker(): DefaultAttr;
    fn nameValue(expr: &[]u8): DefaultAttr;
    fn list(expr: &[]u8): DefaultAttr;
    fn codeHack(raw_code: &[]u8): DefaultAttr;
    fn conversionStrategy(): ConversionStrategy;
}

export fn isStrOrByteStrLiteral(s: &[]u8): bool;
export fn parseDefaultList(inner: &[]u8): !DefaultAttr;
export fn parseAttribute(raw_attr: &[]u8): !DefaultAttr?;
export fn findOnlyDefaultAttr(attrs: &[]&[]u8): !DefaultAttr?;
export enum FieldsKind {
    Named,
    Unnamed,
    Unit
}

export class FieldDef {
    name: (&[]u8)?,
    attrs: &[]&[]u8,
    fn named(name: &[]u8, attrs: &[]&[]u8): FieldDef;
    fn unnamed(attrs: &[]&[]u8): FieldDef;
}

export class VariantDef {
    ident: &[]u8,
    attrs: &[]&[]u8,
    fields_kind: FieldsKind,
    fields: &[]FieldDef,
}

export enum DataKind {
    Struct,
    Enum,
    Union
}

export class DeriveInput {
    ident: &[]u8,
    impl_generics: &[]u8,
    ty_generics: &[]u8,
    where_clause: &[]u8,
    data_kind: DataKind,
    struct_fields_kind: FieldsKind,
    struct_fields: &[]FieldDef,
    variants: &[]VariantDef,
}

export class FieldDefault {
    expr: []u8,
    doc: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn fieldDefaultExprAndDoc(allocator: std.mem.Allocator, field: FieldDef): !FieldDefault;
export class BodyTokens {
    body: []u8,
    doc: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn defaultBody(allocator: std.mem.Allocator, kind: FieldsKind, fields: &[]FieldDef): !BodyTokens;
export fn deriveSmartDefault(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;

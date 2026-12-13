// Type definitions for CP

export enum FieldAttrKind {
    None,
    Default,
    Into,
    IntoIter,
    Value
}

export class FieldAttr {
    kind: FieldAttrKind,
    payload: &[]u8,
    fn none(): FieldAttr;
    fn defaultAttr(): FieldAttr;
    fn intoAttr(): FieldAttr;
    fn intoIterAttr(item_ty: &[]u8): FieldAttr;
    fn valueAttr(expr: &[]u8): FieldAttr;
    fn asTokens(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
}

export class NewOptions {
    visibility: &[]u8,
    fn defaultOptions(): NewOptions;
    fn isValidVisibility(vis: &[]u8): bool;
    fn fromAttributes(attrs: &[]&[]u8): !NewOptions;
}

export fn extractNewParenBody(raw_attr: &[]u8): (&[]u8)?;
export fn unquoteStringLiteral(s: &[]u8): (&[]u8)?;
export fn parseFieldAttr(attrs: &[]&[]u8): !FieldAttr;
export fn isLintAttr(raw_attr: &[]u8): bool;
export fn collectParentLintAttrs(allocator: std.mem.Allocator, attrs: &[]&[]u8): ![]&[]u8;
export fn isPhantomDataType(ty: &[]u8): bool;
export fn toSnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export enum FieldsKind {
    Named,
    Unnamed,
    Unit
}

export enum DataKind {
    Struct,
    Enum,
    Union
}

export class FieldDef {
    name: (&[]u8)?,
    ty: &[]u8,
    attrs: &[]&[]u8,
    fn named(name: &[]u8, ty: &[]u8, attrs: &[]&[]u8): FieldDef;
    fn unnamed(ty: &[]u8, attrs: &[]&[]u8): FieldDef;
}

export class VariantDef {
    ident: &[]u8,
    has_discriminant: bool,
    fields_kind: FieldsKind,
    fields: &[]FieldDef,
}

export class DeriveInput {
    ident: &[]u8,
    impl_generics: &[]u8,
    ty_generics: &[]u8,
    where_clause: &[]u8,
    attrs: &[]&[]u8,
    data_kind: DataKind,
    struct_fields_kind: FieldsKind,
    struct_fields: &[]FieldDef,
    variants: &[]VariantDef,
}

export class FieldExt {
    ty: &[]u8,
    attr: FieldAttr,
    ident: []u8,
    named: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fromField(allocator: std.mem.Allocator, field: FieldDef, idx: usize, named: bool): !FieldExt;
    fn isPhantomData(): bool;
    fn asArg(allocator: std.mem.Allocator): !([]u8)?;
    fn asInit(allocator: std.mem.Allocator): ![]u8;
}

export fn generateConstructorImpl(allocator: std.mem.Allocator, input: DeriveInput, fields_kind: FieldsKind, fields: &[]FieldDef, variant_name: (&[]u8)?, options: NewOptions): ![]u8;
export fn deriveNew(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;

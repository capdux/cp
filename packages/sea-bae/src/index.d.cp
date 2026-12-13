// Type definitions for CP

export class FieldSpec {
    ident: (&[]u8)?,
    ty: &[]u8,
    fn named(ident: &[]u8, ty: &[]u8): FieldSpec;
}

export class StructSpec {
    ident: &[]u8,
    fields: &[]FieldSpec,
}

export fn toSnakeCase(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn extractOptionInnerType(ty: &[]u8): (&[]u8)?;
export fn fieldIsOptional(field: FieldSpec): bool;
export fn fieldIsSwitch(field: FieldSpec): bool;
export fn formatSupportedArgs(allocator: std.mem.Allocator, fields: &[]FieldSpec): ![]u8;
export fn deriveFromAttributes(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;
export class ParsedArg {
    key: &[]u8,
    value: (&[]u8)?,
}

export fn parseAttributeBody(allocator: std.mem.Allocator, spec: StructSpec, body: &[]u8): ![]ParsedArg;
export fn findArgValue(args: &[]ParsedArg, key: &[]u8): (&[]u8)?;
export fn hasArg(args: &[]ParsedArg, key: &[]u8): bool;
export fn tryFromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): !([]ParsedArg)?;
export fn fromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): ![]ParsedArg;

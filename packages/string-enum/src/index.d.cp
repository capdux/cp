// Type definitions for CP

export class StringVariant {
    ident: &[]u8,
    str_value: &[]u8,
    aliases: &[]&[]u8,
    fn init(ident: &[]u8, str_value: &[]u8): StringVariant;
    fn withAliases(ident: &[]u8, str_value: &[]u8, aliases: &[]&[]u8): StringVariant;
    fn matches(input: &[]u8): bool;
}

export class StringEnumSpec {
    ident: &[]u8,
    generics: &[]u8,
    variants: &[]StringVariant,
    fn init(ident: &[]u8, variants: &[]StringVariant): StringEnumSpec;
    fn asStr(index: usize): (&[]u8)?;
    fn asStrByIdent(ident_name: &[]u8): (&[]u8)?;
    fn fromStrIndex(input: &[]u8): usize?;
    fn fromStrIdent(input: &[]u8): (&[]u8)?;
    fn validateUnique(): !void;
}

export fn extractDocStrValue(doc_lines: &[]&[]u8): !&[]u8;
export fn generateAsStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn generateFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn generateFmtImpl(allocator: std.mem.Allocator, spec: StringEnumSpec, trait_path: &[]u8): ![]u8;
export fn generateSerdeSerialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn generateSerdeDeserialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn deriveStringEnum(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn formatExpectedValues(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn totalMatchableStrings(spec: StringEnumSpec): usize;
export fn isValidString(spec: StringEnumSpec, input: &[]u8): bool;
export fn formatDebug(allocator: std.mem.Allocator, spec: StringEnumSpec, index: usize): ![]u8;
export fn generateTryFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn generateIntoStaticStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;
export fn primaryValueForIdent(spec: StringEnumSpec, ident: &[]u8): (&[]u8)?;
export fn hasDuplicateStrings(spec: StringEnumSpec): bool;

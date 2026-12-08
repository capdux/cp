// Type definitions for CP

export fn fromInt(comptime E: type, value: auto): E?;
export fn toI64(comptime E: type, variant: E): i64;
export fn isValidDiscriminant(comptime E: type, value: i128): bool;
export fn isValidReprType(name: &[]u8): bool;
export class VariantDecl {
    name: &[]u8,
    discriminant: i64?,
    has_data: bool,
    fn unit(name: &[]u8): VariantDecl;
    fn withValue(name: &[]u8, disc: i64): VariantDecl;
    fn withData(name: &[]u8): VariantDecl;
}

export class EnumDecl {
    ident: &[]u8,
    repr: (&[]u8)?,
    variants: &[]VariantDecl,
    fn init(ident: &[]u8, repr: (&[]u8)?, variants: &[]VariantDecl): EnumDecl;
    fn effectiveRepr(): &[]u8;
    fn hasExplicitRepr(): bool;
}

export fn deriveN(allocator: std.mem.Allocator, decl: EnumDecl): ![]u8;
export fn resolveDiscriminant(decl: EnumDecl, target_value: i64): (&[]u8)?;
export fn variantCount(decl: EnumDecl): usize;
export fn fromIntOr(comptime E: type, value: auto, fallback: E): E;
export fn hasDataVariants(decl: EnumDecl): bool;

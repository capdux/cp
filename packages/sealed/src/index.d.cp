// Type definitions for CP

export enum SealVisibility {
    Private,
    PubCrate,
    PubSuper,
    PubInPath
}

export class TraitArguments {
    visibility: SealVisibility,
    in_path: &[]u8,
    erased: bool,
    fn default(): TraitArguments;
    fn parse(raw_args: &[]u8): !TraitArguments;
}

export fn sealModuleName(allocator: std.mem.Allocator, trait_ident: &[]u8): ![]u8;
export class TraitDecl {
    visibility: &[]u8,
    ident: &[]u8,
    generics: &[]u8,
    supertraits: &[]u8,
    where_clause: &[]u8,
    body: &[]u8,
    fn init(visibility: &[]u8, ident: &[]u8, body: &[]u8): TraitDecl;
    fn withGenerics(generics: &[]u8, supertraits: &[]u8, where_clause: &[]u8): TraitDecl;
}

export class ImplDecl {
    generics: &[]u8,
    trait_path: &[]u8,
    self_ty: &[]u8,
    where_clause: &[]u8,
    body: &[]u8,
    fn init(trait_path: &[]u8, self_ty: &[]u8, body: &[]u8): ImplDecl;
    fn withGenerics(generics: &[]u8, where_clause: &[]u8): ImplDecl;
}

export fn expandSealedTrait(allocator: std.mem.Allocator, decl: TraitDecl, args: TraitArguments): ![]u8;
export fn expandSealedImpl(allocator: std.mem.Allocator, decl: ImplDecl): ![]u8;
export fn lastDoubleColon(s: &[]u8): usize?;
export fn findTopLevelComma(s: &[]u8, start: usize): usize?;

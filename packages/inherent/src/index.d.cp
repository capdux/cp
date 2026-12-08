// Type definitions for CP

export enum ReceiverKind {
    None,
    Value,
    Ref,
    RefMut
}

export class MethodParam {
    name: &[]u8,
    ty: &[]u8,
    fn init(name: &[]u8, ty: &[]u8): MethodParam;
}

export class TraitMethod {
    visibility: &[]u8,
    is_async: bool,
    is_unsafe: bool,
    is_const: bool,
    name: &[]u8,
    generics: &[]u8,
    receiver: ReceiverKind,
    params: &[]MethodParam,
    return_type: &[]u8,
    body: &[]u8,
    doc: (&[]u8)?,
    fn init(visibility: &[]u8, name: &[]u8, receiver: ReceiverKind, params: &[]MethodParam, return_type: &[]u8, body: &[]u8): TraitMethod;
    fn withAsync(flag: bool): TraitMethod;
    fn withDoc(doc_str: &[]u8): TraitMethod;
}

export class TraitImpl {
    generics: &[]u8,
    trait_path: &[]u8,
    self_ty: &[]u8,
    where_clause: &[]u8,
    methods: &[]TraitMethod,
    fn init(trait_path: &[]u8, self_ty: &[]u8, methods: &[]TraitMethod): TraitImpl;
    fn withGenerics(generics: &[]u8, where_clause: &[]u8): TraitImpl;
}

export fn expandInherent(allocator: std.mem.Allocator, trait_impl: TraitImpl): ![]u8;
export fn formatForwardingMethod(allocator: std.mem.Allocator, trait_path: &[]u8, m: TraitMethod): ![]u8;
export fn formatTraitImplMethod(allocator: std.mem.Allocator, m: TraitMethod): ![]u8;
export fn appendMethodSignature(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), m: TraitMethod): !void;
export fn formatImplHeader(allocator: std.mem.Allocator, generics: &[]u8, trait_path: (&[]u8)?, self_ty: &[]u8, where_clause: &[]u8): ![]u8;
export fn validateEmptyArgs(raw_args: &[]u8): !void;

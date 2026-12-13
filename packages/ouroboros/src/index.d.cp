// Type definitions for CP

export fn AliasableBox(comptime T: type): type;
export fn SelfCell(comptime Head: type, comptime Dependent: type): type;
export class BorrowEdge {
    target_field: &[]u8,
    is_mut: bool,
    fn shared(target: &[]u8): BorrowEdge;
    fn mutable(target: &[]u8): BorrowEdge;
}

export enum FieldRole {
    Head,
    EmptyBorrows,
    SelfReferencing
}

export class SelfRefField {
    name: &[]u8,
    ty: &[]u8,
    visibility: &[]u8,
    role: FieldRole,
    borrows: &[]BorrowEdge,
    covariant: bool,
}

export class SelfRefStructSpec {
    name: &[]u8,
    visibility: &[]u8,
    pub_extras: bool,
    no_doc: bool,
    fields: &[]SelfRefField,
}

export class FieldBorrowSummary {
    immutably_borrowed: bool,
    mutably_borrowed: bool,
    fn isTail(): bool;
    fn allowsSharedAccess(): bool;
    fn allowsMutableAccess(): bool;
}

export fn validateBorrowGraph(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]FieldBorrowSummary;
export fn generateSelfReferencingApi(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]u8;
export fn isStdHeapPointerType(ty: &[]u8): bool;
export fn parseBorrowsAttr(allocator: std.mem.Allocator, inner: &[]u8): ![]BorrowEdge;
export fn countHeadFields(spec: SelfRefStructSpec): usize;

// Type definitions for CP

export enum Visibility {
    Public,
    Crate,
    Restricted,
    Inherited
}

export enum ItemKind {
    Type,
    Enum,
    Struct,
    Fn,
    Mod,
    Trait,
    Const,
    Static,
    Use,
    Impl
}

export class ChildField {
    name: &[]u8,
    ty: &[]u8,
    visibility: Visibility,
    fn init(name: &[]u8, ty: &[]u8, visibility: Visibility): ChildField;
}

export class ItemDecl {
    kind: ItemKind,
    visibility: Visibility,
    name: &[]u8,
    body: &[]u8,
    doc_comment: (&[]u8)?,
    fields: (&[]ChildField)?,
    fn init(kind: ItemKind, visibility: Visibility, name: &[]u8, body: &[]u8): ItemDecl;
    fn withDoc(doc: &[]u8): ItemDecl;
    fn withFields(fields: &[]ChildField): ItemDecl;
    fn isPublic(): bool;
    fn render(allocator: std.mem.Allocator, vis_override: Visibility?): ![]u8;
}

export class UnstableAttribute {
    feature: (&[]u8)?,
    issue: (&[]u8)?,
    disable_unstable_docs: bool,
    fn default(): UnstableAttribute;
    fn init(feature: (&[]u8)?, issue: (&[]u8)?): UnstableAttribute;
    fn withDisableUnstableDocs(flag: bool): UnstableAttribute;
    fn featureFlag(allocator: std.mem.Allocator): ![]u8;
    fn stabilityDoc(allocator: std.mem.Allocator): ![]u8;
    fn issueDoc(allocator: std.mem.Allocator): !([]u8)?;
    fn expand(allocator: std.mem.Allocator, item: ItemDecl): ![]u8;
    fn expandImpl(allocator: std.mem.Allocator, item: ItemDecl): ![]u8;
}

export class StableAttribute {
    since: (&[]u8)?,
    issue: (&[]u8)?,
    fn default(): StableAttribute;
    fn init(since: (&[]u8)?, issue: (&[]u8)?): StableAttribute;
    fn stabilityDoc(allocator: std.mem.Allocator): ![]u8;
    fn issueDoc(allocator: std.mem.Allocator): !([]u8)?;
    fn expand(allocator: std.mem.Allocator, item: ItemDecl): ![]u8;
}

export class ParsedAttrArgs {
    feature: (&[]u8)?,
    since: (&[]u8)?,
    issue: (&[]u8)?,
    fn toUnstable(): UnstableAttribute;
    fn toStable(): StableAttribute;
}

export fn parseAttributeArgs(raw: &[]u8): !ParsedAttrArgs;
export fn appendDocAttr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), doc: &[]u8): !void;

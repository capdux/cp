// Type definitions for CP

export enum DomNodeType {
    element = 1,
    document = 9,
    document_fragment = 11
}

export class ShadowElement {
    nodeType: DomNodeType,
    tagName: &[]u8,
    id: &[]u8,
    classList: &[]&[]u8,
    attrs: &[]AttrPair,
    parent: (&mut ShadowElement)?,
    host: (&mut ShadowElement)?,
    shadowRoot: (&mut ShadowElement)?,
    children: std.ArrayList(*ShadowElement),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn matches(selector: &[]u8): bool;
    fn matchesAttr(expr: &[]u8): bool;
}

export class AttrPair {
    name: &[]u8,
    value: &[]u8,
}

export fn isWs(c: u8): bool;
export fn isCombinator(c: u8): bool;
export fn normalizeSelector(allocator: std.mem.Allocator, rawSel: &[]u8): ![]u8;
export fn splitByCharacterUnlessQuoted(allocator: std.mem.Allocator, selector: &[]u8, ch: u8): ![][]u8;
export fn isDocumentNode(node: &ShadowElement): bool;
export fn findParentOrHost(element: &ShadowElement, root: &ShadowElement): (&ShadowElement)?;
export fn collectRec(allocator: std.mem.Allocator, node: &ShadowElement, out: &mut std.ArrayList(*const ShadowElement)): !void;
export fn collectAllElementsDeep(allocator: std.mem.Allocator, selector: (&[]u8)?, root: &ShadowElement): ![]&ShadowElement;
export fn elementMatchesChain(el: &ShadowElement, parts: &[]&[]u8, root: &ShadowElement): bool;
export fn querySelectorAllDeep(allocator: std.mem.Allocator, rawSelector: &[]u8, root: &ShadowElement): ![]&ShadowElement;
export fn querySelectorDeep(allocator: std.mem.Allocator, rawSelector: &[]u8, root: &ShadowElement): !(&ShadowElement)?;

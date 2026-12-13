// Type definitions for CP

export enum IcssMode {
    Auto,
    Rule,
    AtRule
}

export enum CssNodeKind {
    Rule,
    AtRule,
    Decl
}

export class CssRaws {
    before: (&[]u8)?,
    after: (&[]u8)?,
}

export class CssNode {
    kind: CssNodeKind,
    selector: (&[]u8)?,
    name: (&[]u8)?,
    params: (&[]u8)?,
    prop: (&[]u8)?,
    value: (&[]u8)?,
    raws: CssRaws,
    nodes: std.ArrayList(CssNode),
    removed: bool,
    fn decl(prop: &[]u8, value: &[]u8, raws: CssRaws): CssNode;
    fn rule(selector: &[]u8, raws: CssRaws): CssNode;
    fn atRule(name: &[]u8, params: (&[]u8)?, raws: CssRaws): CssNode;
    fn append(_: auto, allocator: std.mem.Allocator, child: CssNode): !void;
}

export class CssRoot {
    nodes: std.ArrayList(CssNode),
    fn init(): CssRoot;
    fn append(_: auto, allocator: std.mem.Allocator, node: CssNode): !void;
    fn compactRemoved(_: auto);
}

export class ExtractedIcss {
    icssImports: ImportsMap,
    icssExports: StringMap,
}

export fn isWordOrDash(ch: u8): bool;
export fn replaceValueSymbols(allocator: std.mem.Allocator, value: &[]u8, replacements: &StringMap): ![]u8;
export fn walkAndReplace(allocator: std.mem.Allocator, node: &mut CssNode, replacements: &StringMap): !void;
export fn replaceSymbols(allocator: std.mem.Allocator, root: &mut CssRoot, replacements: &StringMap): !void;
export fn matchBalancedQuotes(input: &[]u8): (&[]u8)?;
export fn matchImportSelector(selector: &[]u8): (&[]u8)?;
export fn stripQuotes(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn collectDeclsInto(allocator: std.mem.Allocator, node: &CssNode, target: &mut StringMap): !void;
export fn extractImportGroup(allocator: std.mem.Allocator, imports: &mut ImportsMap, node: &mut CssNode, matched: &[]u8, remove_rules: bool): !void;
export fn extractICSS(allocator: std.mem.Allocator, root: &mut CssRoot, remove_rules: bool, mode: IcssMode): !ExtractedIcss;
export fn createICSSRules(allocator: std.mem.Allocator, imports: &ImportsMap, exports_map: &StringMap, mode: IcssMode): !std.ArrayList(CssNode);

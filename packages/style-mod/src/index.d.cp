// Type definitions for CP

export error StyleModError { InvalidNestedProperty, OutOfMemory }

export enum StyleEntryKind {
    Decl,
    Block,
    AtEmpty
}

export class StyleEntry {
    key: &[]u8,
    kind: StyleEntryKind,
    value: &[]u8,
    children: &[]StyleEntry,
    fn decl(prop: &[]u8, val: &[]u8): StyleEntry;
    fn block(selector: &[]u8, children: &[]StyleEntry): StyleEntry;
    fn atEmpty(rule: &[]u8): StyleEntry;
}

export class StyleOptions {
    prefix: (&[]u8)?,
}

export fn splitSelector(alloc: std.mem.Allocator, selector: &[]u8): ![][]u8;
export fn freeSlices(alloc: std.mem.Allocator, slices: [][]u8);
export fn formatPropName(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn expandAmpersand(alloc: std.mem.Allocator, prop: &[]u8, parents: &[]&[]u8): ![][]u8;
export fn renderRule(alloc: std.mem.Allocator, selectors: &[]&[]u8, entries: &[]StyleEntry, is_empty_at: bool, target: &mut std.ArrayList([]u8), is_keyframes: bool, opts: StyleOptions): !void;
export class StyleModule {
    rules: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, spec: &[]StyleEntry, opts: StyleOptions): !StyleModule;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getRules(alloc: std.mem.Allocator): ![]u8;
    fn newName(alloc: std.mem.Allocator): ![]u8;
}

export class StyleSet {
    modules: std.ArrayList(*const StyleModule),
    nonce: ([]u8)?,
    fn init(): StyleSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setNonce(_: auto, alloc: std.mem.Allocator, value: &[]u8): !void;
    fn mount(_: auto, alloc: std.mem.Allocator, mods: &[]&StyleModule): !bool;
    fn renderText(alloc: std.mem.Allocator): ![]u8;
}


// Type definitions for CP

export enum InvocationKind {
    Apply,
    MacroRulesAttribute,
    MacroRulesDerive
}

export class MacroTarget {
    path: &[]u8,
    extra_args: (&[]u8)?,
    had_bang: bool,
    fn parse(raw: &[]u8): !MacroTarget;
    fn formatMacroCall(allocator: std.mem.Allocator): ![]u8;
}

export fn expandApply(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;
export fn expandMacroRulesAttribute(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;
export fn expandDerive(allocator: std.mem.Allocator, derive_list: &[]u8, item_src: &[]u8): ![]u8;
export fn parseTargetList(allocator: std.mem.Allocator, raw: &[]u8): !std.ArrayListUnmanaged(MacroTarget);
export class AttributeAlias {
    alias_name: &[]u8,
    expanded_attrs: &[]&[]u8,
    fn init(alias_name: &[]u8, expanded_attrs: &[]&[]u8): AttributeAlias;
    fn generateMacroRules(allocator: std.mem.Allocator): ![]u8;
    fn applyToItem(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;
}

export class AliasRegistry {
    aliases: std.ArrayListUnmanaged(AttributeAlias),
    fn init(): AliasRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, alias: AttributeAlias): !void;
    fn find(name: &[]u8): AttributeAlias?;
    fn expandOrApply(allocator: std.mem.Allocator, name_or_macro: &[]u8, item_src: &[]u8): ![]u8;
}

export fn expandApplyChain(allocator: std.mem.Allocator, macro_paths: &[]&[]u8, item_src: &[]u8): ![]u8;
export class ParsedSourceAttr {
    kind: InvocationKind,
    args: &[]u8,
    item_src: &[]u8,
}

export fn parseLeadingMacroAttr(src: &[]u8): ParsedSourceAttr?;
export fn isValidRustPath(path_str: &[]u8): bool;
export fn stripTrailingBang(raw: &[]u8): &[]u8;
export fn expandSource(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn hasMacroRulesAttr(src: &[]u8): bool;
export fn countMacroInvocations(expanded: &[]u8): usize;
export fn wrapInAnonymousConst(allocator: std.mem.Allocator, body: &[]u8): ![]u8;
export fn generateReexport(allocator: std.mem.Allocator, macro_name: &[]u8): ![]u8;
export fn validateMacroList(allocator: std.mem.Allocator, raw_list: &[]u8): bool;
export fn isIdentChar(ch: u8): bool;
export fn skipWs(s: &[]u8, start: usize): usize;
export fn findClosingBracket(s: &[]u8, open_idx: usize): usize?;
export fn formatApplyAttr(allocator: std.mem.Allocator, macro_path: &[]u8): ![]u8;
export fn formatDeriveAttr(allocator: std.mem.Allocator, derive_list: &[]u8): ![]u8;
export fn normalizeMacroPath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn pathSegmentCount(path_str: &[]u8): usize;
export fn macroBaseName(path_str: &[]u8): &[]u8;
export fn isBuiltinAttrName(name: &[]u8): bool;
export fn joinMacroList(allocator: std.mem.Allocator, names: &[]&[]u8): ![]u8;
export fn hasDeriveExpansion(expanded: &[]u8, macro_name: &[]u8): bool;
export fn hasExtraArgs(target: MacroTarget): bool;
export fn applyAliasAndMacro(allocator: std.mem.Allocator, alias: AttributeAlias, macro_path: &[]u8, item_src: &[]u8): ![]u8;
export fn errorDescription(err_code: MacroAttrError): &[]u8;

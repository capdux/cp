// Type definitions for CP

export enum AttrMatcher {
    eq,
    includes,
    dash_match,
    prefix,
    suffix,
    substring
}

export enum AttrModifier {
    i,
    s
}

export enum CombinatorKind {
    descendant,
    adjacent,
    child,
    sibling,
    column
}

export class UniversalSelector {
    namespace: (&[]u8)?,
    specificity: Specificity,
}

export class TagSelector {
    name: &[]u8,
    namespace: (&[]u8)?,
    specificity: Specificity,
}

export class ClassSelector {
    name: &[]u8,
    specificity: Specificity,
}

export class IdSelector {
    name: &[]u8,
    specificity: Specificity,
}

export class AttributePresenceSelector {
    name: &[]u8,
    namespace: (&[]u8)?,
    specificity: Specificity,
}

export class AttributeValueSelector {
    name: &[]u8,
    namespace: (&[]u8)?,
    matcher: AttrMatcher,
    value: &[]u8,
    modifier: AttrModifier?,
    specificity: Specificity,
}

export class PseudoClassSelector {
    name: &[]u8,
    specificity: Specificity,
}

export class IsSelector {
    name: &[]u8,
    list: []CompoundSelector,
    specificity: Specificity,
}

export class WhereSelector {
    name: &[]u8,
    list: []CompoundSelector,
    specificity: Specificity,
}

export class NotSelector {
    name: &[]u8,
    list: []CompoundSelector,
    specificity: Specificity,
}

export class Combinator {
    combinator: CombinatorKind,
    left: &mut CompoundSelector,
    specificity: Specificity,
}

export union SimpleSelector {
    universal: UniversalSelector,
    tag: TagSelector,
    class: ClassSelector,
    id: IdSelector,
    attr_presence: AttributePresenceSelector,
    attr_value: AttributeValueSelector,
    pc: PseudoClassSelector,
    fpc_is: IsSelector,
    fpc_where: WhereSelector,
    fpc_not: NotSelector,
    combinator: Combinator,
    fn getSpecificity(): Specificity;
}

export class CompoundSelector {
    list: []SimpleSelector,
    specificity: Specificity,
}

export class ListSelector {
    list: []CompoundSelector,
}

export union Selector {
    list: ListSelector,
    compound: CompoundSelector,
    simple: SimpleSelector,
}

export enum NormalizeMode {
    html,
    xml
}

export class NormalizeOptions {
    mode: NormalizeMode,
    attributes_with_normalized_values: &[]&[]u8,
    allow_unspecified_case_sensitivity_for_attributes: bool,
}

export fn sumSpec(a: Specificity, b: Specificity): Specificity;
export fn maxSpec(a: Specificity, b: Specificity): Specificity;
export fn compareSpecificity(a: Specificity, b: Specificity): i8;
export fn compareSelectors(a: SimpleSelector, b: SimpleSelector): i8;
export fn compareCompoundSelectors(a: CompoundSelector, b: CompoundSelector): i8;
export enum TokKind {
    ws,
    hash,
    ident,
    str1,
    str2,
    star,
    dot,
    comma,
    lbrack,
    rbrack,
    eq,
    gt,
    pipe,
    plus,
    tilde,
    caret,
    dollar,
    colon,
    lparen,
    rparen
}

export class CssToken {
    kind: TokKind,
    text: &[]u8,
    offset: usize,
    len: usize,
}

export fn isCssWs(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export fn hexVal(c: u8): u32;
export fn isNonAscii(c: u8): bool;
export fn matchUnicodeEscape(s: &[]u8, pos: usize): usize;
export fn matchSimpleEscape(s: &[]u8, pos: usize): usize;
export fn matchNmStart(s: &[]u8, pos: usize): usize;
export fn matchNmChar(s: &[]u8, pos: usize): usize;
export fn matchIdent(s: &[]u8, pos: usize): usize;
export fn matchHash(s: &[]u8, pos: usize): usize;
export fn matchQuotedString(s: &[]u8, pos: usize, quote: u8): usize;
export fn tokenizeSelector(allocator: std.mem.Allocator, input: &[]u8): []CssToken ! AnyErr;
export fn unescapeCss(allocator: std.mem.Allocator, escaped: &[]u8): []u8 ! AnyErr;
export fn prettyPrintPosition(allocator: std.mem.Allocator, str: &[]u8, offset: usize, len: usize): []u8 ! AnyErr;
export class QualifiedName {
    name: &[]u8,
    namespace: (&[]u8)?,
}

export class AttrValPart {
    value: &[]u8,
    modifier: AttrModifier?,
}

export class Parser {
    allocator: std.mem.Allocator,
    tokens: &[]CssToken,
    pos: usize,
    fn peek(): CssToken?;
    fn peekKind(): TokKind?;
    fn skipWs(_: auto);
    fn consumeKind(_: auto, k: TokKind): bool;
    fn parseIdent(_: auto): (&[]u8)? ! AnyErr;
    fn parseString(_: auto): (&[]u8)? ! AnyErr;
    fn parseNamespace(_: auto): (&[]u8)? ! AnyErr;
    fn parseQualifiedName(_: auto): QualifiedName? ! AnyErr;
    fn parseTypeSelector(_: auto): SimpleSelector? ! AnyErr;
    fn parseAttrMatcher(_: auto): AttrMatcher?;
    fn parseAttrModifier(_: auto): AttrModifier?;
    fn parseAttrValue(_: auto): AttrValPart? ! AnyErr;
    fn parseAttrSelector(_: auto): SimpleSelector? ! AnyErr;
    fn parsePseudoSelector(_: auto): SimpleSelector? ! AnyErr;
    fn parseSubclassSelector(_: auto): SimpleSelector? ! AnyErr;
    fn parseCompoundSelector(_: auto): CompoundSelector? ! AnyErr;
    fn parseCombinatorSeparator(_: auto): CombinatorKind?;
    fn parseComplexSelector(_: auto): CompoundSelector? ! AnyErr;
    fn parseListSelector(_: auto): ListSelector? ! AnyErr;
}

export fn parse(allocator: std.mem.Allocator, str: &[]u8): ListSelector ! AnyErr;
export fn parse1(allocator: std.mem.Allocator, str: &[]u8): CompoundSelector ! AnyErr;
export fn appendCodePointEscape(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), byte_val: u8): usize ! AnyErr;
export fn serIdent(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;
export fn serStr(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;
export fn serNs(allocator: std.mem.Allocator, ns_opt: (&[]u8)?): []u8 ! AnyErr;
export fn serializeSimple(allocator: std.mem.Allocator, node: SimpleSelector): []u8 ! AnyErr;
export fn serializeFpc(allocator: std.mem.Allocator, name: &[]u8, list: &[]CompoundSelector): []u8 ! AnyErr;
export fn serializeCompound(allocator: std.mem.Allocator, comp: CompoundSelector): []u8 ! AnyErr;
export fn serializeList(allocator: std.mem.Allocator, list_sel: ListSelector): []u8 ! AnyErr;
export fn serialize(allocator: std.mem.Allocator, selector: Selector): []u8 ! AnyErr;
export fn allocLower(allocator: std.mem.Allocator, s: &[]u8): []u8 ! AnyErr;
export fn containsAttrIgnoreCase(list: &[]&[]u8, target: &[]u8): bool;
export fn selectorPriorityRank(node: SimpleSelector): u8;
export fn selectorPriorityKey(allocator: std.mem.Allocator, node: SimpleSelector): ([]u8)? ! AnyErr;
export fn compareSimplePriority(allocator: std.mem.Allocator, a: SimpleSelector, b: SimpleSelector): bool ! AnyErr;
export fn sortCompoundSlice(allocator: std.mem.Allocator, items: []CompoundSelector): usize ! AnyErr;
export fn sortSimpleSlice(allocator: std.mem.Allocator, items: []SimpleSelector): usize ! AnyErr;
export fn normalizeSimple(allocator: std.mem.Allocator, node: &mut SimpleSelector, options: NormalizeOptions): bool ! AnyErr;
export fn normalizeCompound(allocator: std.mem.Allocator, comp: &mut CompoundSelector, options: NormalizeOptions): bool ! AnyErr;
export fn normalize(allocator: std.mem.Allocator, selector: &mut Selector, options: NormalizeOptions): &mut Selector ! AnyErr;

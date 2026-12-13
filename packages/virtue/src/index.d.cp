// Type definitions for CP

export enum VirtueErrorKind {
    InvalidRustSyntax,
    ExpectedIdent,
    ExpectedPunct,
    ExpectedGroup,
    ExpectedLiteral,
    UnexpectedEndOfStream,
    UnexpectedToken,
    Custom,
    PushParseError,
    UnsupportedConstruct
}

export class VirtueError {
    kind: VirtueErrorKind,
    expected: &[]u8,
    found: &[]u8,
    message: &[]u8,
    line: usize,
    col: usize,
    fn invalidSyntax(expected: &[]u8, found: &[]u8): VirtueError;
    fn expectedIdent(found: &[]u8): VirtueError;
    fn expectedPunct(expected_ch: &[]u8, found: &[]u8): VirtueError;
    fn expectedGroup(expected_delim: &[]u8, found: &[]u8): VirtueError;
    fn expectedLiteral(found: &[]u8): VirtueError;
    fn unexpectedEof(expected: &[]u8): VirtueError;
    fn unexpectedToken(found: &[]u8, expected: &[]u8): VirtueError;
    fn custom(msg: &[]u8): VirtueError;
    fn customAt(msg: &[]u8, line: usize, col: usize): VirtueError;
    fn pushParse(msg: &[]u8): VirtueError;
    fn unsupported(msg: &[]u8): VirtueError;
    fn isEof(): bool;
    fn isSyntax(): bool;
    fn formatInto(out: &mut []u8);
}

export class VirtueResult {
    ok: bool,
    value: T,
    err: VirtueError,
    fn success(v: T): VirtueResult<T>;
    fn fail(e: VirtueError): VirtueResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn strStartsWith(s: &[]u8, prefix: &[]u8): bool;
export fn appendStr(out: &mut []u8, s: &[]u8);
export fn appendUsize(out: &mut []u8, val: usize);
export fn appendI64(out: &mut []u8, val: i64);
export fn parseUsizeDecimal(s: &[]u8): usize?;
export enum Delimiter {
    Parenthesis,
    Brace,
    Bracket,
    None
}

export enum Spacing {
    Alone,
    Joint
}

export enum TokenKind {
    Group,
    Ident,
    Punct,
    Literal
}

export class Span {
    start: usize,
    end: usize,
    line: usize,
    col: usize,
    fn callSite(): Span;
    fn new(start: usize, end: usize, line: usize, col: usize): Span;
}

export class TokenTree {
    kind: TokenKind,
    text_start: usize,
    text_len: usize,
    punct_char: u8,
    spacing: Spacing,
    delimiter: Delimiter,
    stream_start: usize,
    stream_len: usize,
    span: Span,
    fn isGroup(): bool;
    fn isIdent(): bool;
    fn isPunct(): bool;
    fn isLiteral(): bool;
    fn isPunctChar(ch: u8): bool;
    fn isDelim(d: Delimiter): bool;
}

export class TokenArena {
    tokens: []TokenTree,
    text: []u8,
    stream_items: []usize,
    fn new(): TokenArena;
    fn allocText(_: auto, s: &[]u8): [usize, usize];
    fn getToken(id: usize): TokenTree;
    fn tokenText(id: usize): &[]u8;
    fn addIdent(_: auto, name: &[]u8, span: Span): usize;
    fn addLiteral(_: auto, raw: &[]u8, span: Span): usize;
    fn addPunct(_: auto, ch: u8, spacing: Spacing, span: Span): usize;
    fn addGroup(_: auto, delim: Delimiter, children: &[]usize, span: Span): usize;
    fn groupChildren(group_id: usize): &[]usize;
    fn renderTokenInto(id: usize, out: &mut []u8);
    fn renderSliceInto(ids: &[]usize, out: &mut []u8);
    fn renderToString(ids: &[]usize): []u8;
}

export class TokenStream {
    items: []usize,
    fn new(): TokenStream;
    fn fromSlice(ids: &[]usize): TokenStream;
    fn push(_: auto, id: usize);
    fn extend(_: auto, ids: &[]usize);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]usize;
    fn toString(arena: TokenArena): []u8;
}

export class TokenCursor {
    items: &[]usize,
    pos: usize,
    fn new(items: &[]usize): TokenCursor;
    fn isEof(): bool;
    fn remaining(): usize;
    fn peek(): usize?;
    fn peekNth(offset: usize): usize?;
    fn next(_: auto): usize?;
    fn save(): usize;
    fn restore(_: auto, saved: usize);
}

export class TokenLexer {
    src: &[]u8,
    pos: usize,
    line: usize,
    col: usize,
    fn new(src: &[]u8): TokenLexer;
    fn peek(): u8;
    fn peekAt(offset: usize): u8;
    fn advance(_: auto): u8;
    fn skipWhitespaceAndComments(_: auto);
    fn tokenize(_: auto, arena: &mut TokenArena): VirtueResult<TokenStream>;
    fn lexUntil(_: auto, arena: &mut TokenArena, closing: u8): VirtueResult<TokenStream>;
}

export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn isPunctChar(c: u8): bool;
export fn parseTokenStream(arena: &mut TokenArena, src: &[]u8): VirtueResult<TokenStream>;
export fn assumeGroup(arena: TokenArena, tok_opt: usize?): usize?;
export fn assumeIdent(arena: TokenArena, tok_opt: usize?): usize?;
export fn assumePunct(arena: TokenArena, tok_opt: usize?, ch: u8): usize?;
export fn identEq(arena: TokenArena, ident_id: usize, text: &[]u8): bool;
export fn consumeIdent(arena: TokenArena, cursor: &mut TokenCursor): usize?;
export fn consumeIdentIf(arena: TokenArena, cursor: &mut TokenCursor, expected: &[]u8): usize?;
export fn consumePunctIf(arena: TokenArena, cursor: &mut TokenCursor, ch: u8): usize?;
export fn checkIfArrow(arena: TokenArena, tokens: &[]usize, punct_ch: u8): bool;
export fn readTokensUntilPunct(arena: TokenArena, cursor: &mut TokenCursor, stop_chars: &[]u8): VirtueResult<TokenIdList>;
export enum ParsedAttributeKind {
    Tag,
    Property,
    TaggedProperty
}

export class ParsedAttribute {
    kind: ParsedAttributeKind,
    tag_id: usize,
    key_id: usize,
    val_id: usize,
    fn makeTag(tag_id: usize): ParsedAttribute;
    fn makeProperty(key_id: usize, val_id: usize): ParsedAttribute;
    fn isTag(): bool;
    fn isProperty(): bool;
}

export fn parseTaggedAttribute(arena: TokenArena, group_id: usize, prefix: &[]u8): VirtueResult<ParsedAttrList>;
export enum VisibilityKind {
    Default,
    Pub,
    PubCrate,
    PubSuper,
    PubSelf,
    PubIn
}

export class Visibility {
    kind: VisibilityKind,
    pub_token_id: usize?,
    scope_group_id: usize?,
    fn defaultVis(): Visibility;
    fn pubVis(tok_id: usize): Visibility;
    fn isPublic(): bool;
    fn isDefault(): bool;
    fn isPub(): bool;
    fn isPubCrate(): bool;
    fn tryTake(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<Visibility>;
}

export enum AttributeLocation {
    Container,
    Variant,
    Field
}

export class Attribute {
    hash_id: usize,
    group_id: usize,
    is_inner: bool,
    fn name(arena: TokenArena): &[]u8;
    fn parseTagged(arena: TokenArena, prefix: &[]u8): VirtueResult<ParsedAttrList>;
    fn tryTake(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<AttributeList>;
}

export fn findParsedAttributes(arena: TokenArena, attrs: &[]Attribute, prefix: &[]u8): VirtueResult<ParsedAttrList>;
export class Lifetime {
    ident_id: usize,
    bounds: []usize,
    fn name(arena: TokenArena): &[]u8;
    fn hasBounds(): bool;
    fn take(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<Lifetime>;
}

export class SimpleGeneric {
    ident_id: usize,
    bounds: []usize,
    default_type: []usize,
    fn name(arena: TokenArena): &[]u8;
    fn hasBounds(): bool;
    fn hasDefault(): bool;
    fn take(arena: TokenArena, cursor: &mut TokenCursor, ident_id: usize): VirtueResult<SimpleGeneric>;
}

export class ConstGeneric {
    ident_id: usize,
    ty: []usize,
    default_val: []usize,
    fn name(arena: TokenArena): &[]u8;
    fn hasDefault(): bool;
    fn take(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<ConstGeneric>;
}

export enum GenericKind {
    Lifetime,
    Simple,
    Const
}

export class Generic {
    kind: GenericKind,
    lifetime: Lifetime,
    simple: SimpleGeneric,
    const_gen: ConstGeneric,
    fn fromLifetime(lt: Lifetime): Generic;
    fn fromSimple(sg: SimpleGeneric): Generic;
    fn fromConst(cg: ConstGeneric): Generic;
    fn isLifetime(): bool;
    fn isSimple(): bool;
    fn isConst(): bool;
    fn identId(): usize;
    fn name(arena: TokenArena): &[]u8;
}

export class Generics {
    items: []Generic,
    fn empty(): Generics;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): Generic;
    fn lifetimeCount(): usize;
    fn typeParamCount(): usize;
    fn constParamCount(): usize;
    fn tryTake(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<Generics>;
}

export class WherePredicate {
    subject: []usize,
    bounds: []usize,
}

export class GenericConstraints {
    predicates: []WherePredicate,
    fn empty(): GenericConstraints;
    fn isEmpty(): bool;
    fn len(): usize;
    fn get(idx: usize): WherePredicate;
    fn pushConstraint(_: auto, subject: []usize, bounds: []usize);
    fn tryTake(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<GenericConstraints>;
}

export enum DataType {
    Struct,
    Enum
}

export enum IdentOrIndexKind {
    Ident,
    Index
}

export class IdentOrIndex {
    kind: IdentOrIndexKind,
    ident_id: usize,
    index: usize,
    fn fromIdent(id: usize): IdentOrIndex;
    fn fromIndex(idx: usize): IdentOrIndex;
    fn isIdent(): bool;
    fn isIndex(): bool;
}

export class UnnamedField {
    vis: Visibility,
    ty: []usize,
    attributes: []Attribute,
    fn typeString(arena: TokenArena): []u8;
}

export class NamedField {
    name_id: usize,
    field: UnnamedField,
    fn name(arena: TokenArena): &[]u8;
}

export enum FieldsKind {
    Unit,
    Tuple,
    Struct
}

export class Fields {
    kind: FieldsKind,
    tuple_fields: []UnnamedField,
    struct_fields: []NamedField,
    fn unit(): Fields;
    fn isUnit(): bool;
    fn isTuple(): bool;
    fn isStruct(): bool;
    fn len(): usize;
    fn parseParenGroup(arena: TokenArena, group_id: usize): VirtueResult<Fields>;
    fn parseBraceGroup(arena: TokenArena, group_id: usize): VirtueResult<Fields>;
}

export class StructBody {
    fields: Fields,
    fn isUnit(): bool;
    fn isTuple(): bool;
    fn isStruct(): bool;
    fn fieldCount(): usize;
    fn take(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<StructBody>;
}

export class EnumVariant {
    name_id: usize,
    fields: Fields,
    value: []usize,
    attributes: []Attribute,
    fn name(arena: TokenArena): &[]u8;
    fn hasDiscriminant(): bool;
}

export class EnumBody {
    variants: []EnumVariant,
    fn variantCount(): usize;
    fn getVariant(idx: usize): EnumVariant;
    fn take(arena: TokenArena, cursor: &mut TokenCursor): VirtueResult<EnumBody>;
}

export enum BodyKind {
    Struct,
    Enum
}

export class Body {
    kind: BodyKind,
    struct_body: StructBody,
    enum_body: EnumBody,
    fn isStruct(): bool;
    fn isEnum(): bool;
}

export class Parse {
    data_type: DataType,
    attributes: []Attribute,
    visibility: Visibility,
    name_id: usize,
    generics: Generics,
    generic_constraints: GenericConstraints,
    body: Body,
    fn name(arena: TokenArena): &[]u8;
    fn isStruct(): bool;
    fn isEnum(): bool;
    fn fromStr(arena: &mut TokenArena, src: &[]u8): VirtueResult<Parse>;
    fn new(arena: TokenArena, stream: TokenStream): VirtueResult<Parse>;
}

export class StreamBuilder {
    stream: TokenStream,
    fn new(): StreamBuilder;
    fn withTokens(ids: &[]usize): StreamBuilder;
    fn isEmpty(): bool;
    fn len(): usize;
    fn asTokens(): &[]usize;
    fn toString(arena: TokenArena): []u8;
    fn push(_: auto, token_id: usize);
    fn append(_: auto, other: StreamBuilder);
    fn extend(_: auto, ids: &[]usize);
    fn ident(_: auto, arena: &mut TokenArena, name: &[]u8);
    fn identStr(_: auto, arena: &mut TokenArena, name: &[]u8);
    fn punct(_: auto, arena: &mut TokenArena, ch: u8);
    fn punctJoint(_: auto, arena: &mut TokenArena, ch: u8);
    fn puncts(_: auto, arena: &mut TokenArena, chars: &[]u8);
    fn group(_: auto, arena: &mut TokenArena, delim: Delimiter, inner: StreamBuilder);
    fn parenGroup(_: auto, arena: &mut TokenArena, inner: StreamBuilder);
    fn braceGroup(_: auto, arena: &mut TokenArena, inner: StreamBuilder);
    fn bracketGroup(_: auto, arena: &mut TokenArena, inner: StreamBuilder);
    fn litStr(_: auto, arena: &mut TokenArena, s: &[]u8);
    fn litUsize(_: auto, arena: &mut TokenArena, val: usize);
    fn litI64(_: auto, arena: &mut TokenArena, val: i64);
    fn litBool(_: auto, arena: &mut TokenArena, val: bool);
    fn lifetimeStr(_: auto, arena: &mut TokenArena, name: &[]u8);
    fn pushParsed(_: auto, arena: &mut TokenArena, src: &[]u8): VirtueResult<bool>;
}

export enum StringOrIdentKind {
    Str,
    IdentId
}

export class StringOrIdent {
    kind: StringOrIdentKind,
    str_val: &[]u8,
    ident_id: usize,
    fn fromStr(s: &[]u8): StringOrIdent;
    fn fromIdent(id: usize): StringOrIdent;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export class Path {
    segments: []StringOrIdent,
    leading_colon: bool,
    fn new(): Path;
    fn fromStr(seg: &[]u8): Path;
    fn withLeadingColon(_: auto);
    fn pushStr(_: auto, seg: &[]u8);
    fn pushIdent(_: auto, id: usize);
    fn len(): usize;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export fn writeVisibility(arena: &mut TokenArena, out: &mut StreamBuilder, vis: Visibility);
export fn writeAttribute(arena: &mut TokenArena, out: &mut StreamBuilder, attr_src: &[]u8): VirtueResult<bool>;
export fn writeGenericsDecl(arena: &mut TokenArena, out: &mut StreamBuilder, generics: Generics);
export fn writeGenericsArgs(arena: &mut TokenArena, out: &mut StreamBuilder, generics: Generics);
export fn writeWhereClause(arena: &mut TokenArena, out: &mut StreamBuilder, constraints: GenericConstraints);
export class Field {
    name: &[]u8,
    ty: &[]u8,
    vis: Visibility,
    attributes: []&[]u8,
    is_named: bool,
    fn named(name: &[]u8, ty: &[]u8): Field;
    fn unnamed(ty: &[]u8): Field;
    fn makePub(_: auto);
    fn makePubCrate(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class GenConst {
    name: &[]u8,
    ty: &[]u8,
    vis: Visibility,
    attributes: []&[]u8,
    value_src: &[]u8,
    fn new(name: &[]u8, ty: &[]u8): GenConst;
    fn makePub(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn withValue(_: auto, val_src: &[]u8);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export enum FnSelfArg {
    None,
    TakeSelf,
    MutTakeSelf,
    RefSelf,
    MutRefSelf
}

export class FnArg {
    name: &[]u8,
    ty: &[]u8,
}

export class FnBuilder {
    name: &[]u8,
    vis: Visibility,
    is_async: bool,
    is_const: bool,
    is_unsafe: bool,
    self_arg: FnSelfArg,
    generics_src: []&[]u8,
    args: []FnArg,
    return_type: &[]u8,
    where_clauses: []&[]u8,
    attributes: []&[]u8,
    body_tokens: StreamBuilder,
    fn new(name: &[]u8): FnBuilder;
    fn makePub(_: auto);
    fn makeAsync(_: auto);
    fn makeConst(_: auto);
    fn makeUnsafe(_: auto);
    fn withSelfArg(_: auto, sa: FnSelfArg);
    fn withGeneric(_: auto, gen_src: &[]u8);
    fn withArg(_: auto, name: &[]u8, ty: &[]u8);
    fn withReturnType(_: auto, ret_ty: &[]u8);
    fn withWhere(_: auto, clause: &[]u8);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn body(_: auto, arena: &mut TokenArena, body_src: &[]u8): VirtueResult<bool>;
    fn bodyBuilder(_: auto, sb: StreamBuilder);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export enum StructType {
    Named,
    Tuple,
    Unit
}

export class GenStruct {
    name: &[]u8,
    vis: Visibility,
    struct_type: StructType,
    attributes: []&[]u8,
    generics: []&[]u8,
    where_clauses: []&[]u8,
    fields: []Field,
    fn new(name: &[]u8): GenStruct;
    fn makePub(_: auto);
    fn makeTuple(_: auto);
    fn makeUnit(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn withGeneric(_: auto, gen_src: &[]u8);
    fn withWhere(_: auto, clause: &[]u8);
    fn addField(_: auto, field: Field);
    fn addNamedField(_: auto, name: &[]u8, ty: &[]u8, is_pub: bool);
    fn addUnnamedField(_: auto, ty: &[]u8, is_pub: bool);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export enum ValueType {
    Unit,
    Tuple,
    Struct
}

export class EnumValue {
    name: &[]u8,
    value_type: ValueType,
    attributes: []&[]u8,
    fields: []Field,
    discriminant: &[]u8,
    fn unit(name: &[]u8): EnumValue;
    fn tuple(name: &[]u8): EnumValue;
    fn named(name: &[]u8): EnumValue;
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn withDiscriminant(_: auto, expr: &[]u8);
    fn addField(_: auto, field: Field);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class GenEnum {
    name: &[]u8,
    vis: Visibility,
    attributes: []&[]u8,
    generics: []&[]u8,
    where_clauses: []&[]u8,
    variants: []EnumValue,
    fn new(name: &[]u8): GenEnum;
    fn makePub(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn withGeneric(_: auto, gen_src: &[]u8);
    fn withWhere(_: auto, clause: &[]u8);
    fn addValue(_: auto, val: EnumValue);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class GenerateMod {
    name: &[]u8,
    vis: Visibility,
    attributes: []&[]u8,
    body: StreamBuilder,
    fn new(name: &[]u8): GenerateMod;
    fn makePub(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn addConst(_: auto, arena: &mut TokenArena, c: GenConst): VirtueResult<bool>;
    fn addFn(_: auto, arena: &mut TokenArena, f: FnBuilder): VirtueResult<bool>;
    fn addStruct(_: auto, arena: &mut TokenArena, s: GenStruct): VirtueResult<bool>;
    fn addEnum(_: auto, arena: &mut TokenArena, e: GenEnum): VirtueResult<bool>;
    fn addRaw(_: auto, arena: &mut TokenArena, src: &[]u8): VirtueResult<bool>;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class Impl {
    target_name: &[]u8,
    generics: Generics,
    constraints: GenericConstraints,
    extra_where: []&[]u8,
    attributes: []&[]u8,
    body: StreamBuilder,
    fn new(target_name: &[]u8, generics: Generics, constraints: GenericConstraints): Impl;
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn modifyGenericConstraints(_: auto, clause: &[]u8);
    fn generateConst(_: auto, arena: &mut TokenArena, c: GenConst): VirtueResult<bool>;
    fn generateFn(_: auto, arena: &mut TokenArena, f: FnBuilder): VirtueResult<bool>;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class ImplFor {
    trait_name: &[]u8,
    target_name: &[]u8,
    is_unsafe: bool,
    generics: Generics,
    constraints: GenericConstraints,
    extra_lifetimes: []&[]u8,
    extra_generics: []&[]u8,
    trait_generics: []&[]u8,
    extra_where: []&[]u8,
    attributes: []&[]u8,
    body: StreamBuilder,
    fn new(trait_name: &[]u8, target_name: &[]u8, generics: Generics, constraints: GenericConstraints): ImplFor;
    fn makeUnsafe(_: auto);
    fn withAttribute(_: auto, attr_src: &[]u8);
    fn withLifetimes(_: auto, lt_name: &[]u8);
    fn withImplGenerics(_: auto, gen_src: &[]u8);
    fn withTraitGenerics(_: auto, gen_src: &[]u8);
    fn modifyGenericConstraints(_: auto, clause: &[]u8);
    fn generateConst(_: auto, arena: &mut TokenArena, c: GenConst): VirtueResult<bool>;
    fn generateFn(_: auto, arena: &mut TokenArena, f: FnBuilder): VirtueResult<bool>;
    fn implType(_: auto, arena: &mut TokenArena, assoc_name: &[]u8, assoc_ty: &[]u8): VirtueResult<bool>;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export class Generator {
    target_name: &[]u8,
    generics: Generics,
    constraints: GenericConstraints,
    stream: StreamBuilder,
    fn new(target_name: &[]u8, generics: Generics, constraints: GenericConstraints): Generator;
    fn fromParse(arena: TokenArena, parsed: Parse): Generator;
    fn targetName(): &[]u8;
    fn newImpl(): Impl;
    fn newImplFor(trait_name: &[]u8): ImplFor;
    fn emitImpl(_: auto, arena: &mut TokenArena, imp: Impl): VirtueResult<bool>;
    fn emitImplFor(_: auto, arena: &mut TokenArena, imp: ImplFor): VirtueResult<bool>;
    fn emitStruct(_: auto, arena: &mut TokenArena, s: GenStruct): VirtueResult<bool>;
    fn emitEnum(_: auto, arena: &mut TokenArena, e: GenEnum): VirtueResult<bool>;
    fn emitMod(_: auto, arena: &mut TokenArena, m: GenerateMod): VirtueResult<bool>;
    fn emitConst(_: auto, arena: &mut TokenArena, c: GenConst): VirtueResult<bool>;
    fn emitFn(_: auto, arena: &mut TokenArena, f: FnBuilder): VirtueResult<bool>;
    fn finish(): TokenStream;
    fn finishString(arena: TokenArena): []u8;
}

export enum ReprKind {
    Rust,
    C,
    Transparent,
    U8,
    U16,
    U32,
    U64,
    Usize,
    I8,
    I16,
    I32,
    I64,
    Isize,
    Packed,
    Align
}

export class ReprInfo {
    kinds: []ReprKind,
    align_val: usize?,
    packed_val: usize?,
    fn empty(): ReprInfo;
    fn hasC(): bool;
    fn hasTransparent(): bool;
    fn hasPacked(): bool;
    fn hasIntRepr(): bool;
    fn contains(k: ReprKind): bool;
    fn len(): usize;
}

export fn parseReprAttributes(arena: TokenArena, attrs: &[]Attribute): ReprInfo;
export fn hasAttributeNamed(arena: TokenArena, attrs: &[]Attribute, target: &[]u8): bool;
export fn countAttributesNamed(arena: TokenArena, attrs: &[]Attribute, target: &[]u8): usize;
export fn collectDeriveNames(arena: TokenArena, attrs: &[]Attribute): []&[]u8;
export fn hasDerive(arena: TokenArena, attrs: &[]Attribute, derive_name: &[]u8): bool;
export fn collectDocComments(arena: TokenArena, attrs: &[]Attribute): []&[]u8;
export fn getAttributeProperty(arena: TokenArena, attrs: &[]Attribute, prefix: &[]u8, key: &[]u8): (&[]u8)?;
export fn hasAttributeTag(arena: TokenArena, attrs: &[]Attribute, prefix: &[]u8, tag: &[]u8): bool;
export class FieldBuilder {
    fields: []Field,
    fn new(): FieldBuilder;
    fn addNamed(_: auto, name: &[]u8, ty: &[]u8);
    fn addPubNamed(_: auto, name: &[]u8, ty: &[]u8);
    fn addPubCrateNamed(_: auto, name: &[]u8, ty: &[]u8);
    fn addUnnamed(_: auto, ty: &[]u8);
    fn addPubUnnamed(_: auto, ty: &[]u8);
    fn addWithAttr(_: auto, name: &[]u8, ty: &[]u8, attr_src: &[]u8, is_pub: bool);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): Field;
    fn writeStructFields(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
    fn writeTupleFields(arena: &mut TokenArena, out: &mut StreamBuilder): VirtueResult<bool>;
}

export fn hasLifetimeParam(arena: TokenArena, generics: Generics, name: &[]u8): bool;
export fn hasTypeParam(arena: TokenArena, generics: Generics, name: &[]u8): bool;
export fn hasConstParam(arena: TokenArena, generics: Generics, name: &[]u8): bool;
export fn collectTypeParamNames(arena: TokenArena, generics: Generics): []&[]u8;
export fn collectLifetimeNames(arena: TokenArena, generics: Generics): []&[]u8;
export fn buildImplGenericsStream(arena: &mut TokenArena, generics: Generics): StreamBuilder;
export fn buildTypeGenericsStream(arena: &mut TokenArena, generics: Generics): StreamBuilder;
export fn buildWhereClauseStream(arena: &mut TokenArena, constraints: GenericConstraints): StreamBuilder;
export fn pushBoundForAllTypeParams(arena: &mut TokenArena, generics: Generics, constraints: &mut GenericConstraints, bound_src: &[]u8): VirtueResult<bool>;
export class MatchArm {
    pattern: StreamBuilder,
    guard: StreamBuilder,
    body: StreamBuilder,
    has_guard: bool,
    use_braces: bool,
    fn new(): MatchArm;
    fn withPattern(_: auto, arena: &mut TokenArena, pat_src: &[]u8): VirtueResult<bool>;
    fn withPatternBuilder(_: auto, sb: StreamBuilder);
    fn withGuard(_: auto, arena: &mut TokenArena, guard_src: &[]u8): VirtueResult<bool>;
    fn withBody(_: auto, arena: &mut TokenArena, body_src: &[]u8): VirtueResult<bool>;
    fn withBodyBuilder(_: auto, sb: StreamBuilder);
    fn setUseBraces(_: auto, braces: bool);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export class MatchBuilder {
    scrutinee: StreamBuilder,
    arms: []MatchArm,
    fn new(): MatchBuilder;
    fn onExpr(_: auto, arena: &mut TokenArena, expr_src: &[]u8): VirtueResult<bool>;
    fn onSelf(_: auto, arena: &mut TokenArena);
    fn addArm(_: auto, arm: MatchArm);
    fn addSimpleArm(_: auto, arena: &mut TokenArena, pat_src: &[]u8, body_src: &[]u8): VirtueResult<bool>;
    fn armCount(): usize;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export class StructInitField {
    name: &[]u8,
    expr: StreamBuilder,
    shorthand: bool,
}

export class StructInitBuilder {
    type_path: StreamBuilder,
    fields: []StructInitField,
    spread_expr: StreamBuilder,
    has_spread: bool,
    fn new(): StructInitBuilder;
    fn forType(_: auto, arena: &mut TokenArena, path_src: &[]u8): VirtueResult<bool>;
    fn field(_: auto, arena: &mut TokenArena, name: &[]u8, expr_src: &[]u8): VirtueResult<bool>;
    fn fieldBuilder(_: auto, name: &[]u8, expr_sb: StreamBuilder);
    fn shorthandField(_: auto, name: &[]u8);
    fn withDefaultSpread(_: auto, arena: &mut TokenArena, spread_src: &[]u8): VirtueResult<bool>;
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export class TupleCallBuilder {
    callee: StreamBuilder,
    args: []StreamBuilder,
    fn new(): TupleCallBuilder;
    fn setCallee(_: auto, arena: &mut TokenArena, callee_src: &[]u8): VirtueResult<bool>;
    fn arg(_: auto, arena: &mut TokenArena, arg_src: &[]u8): VirtueResult<bool>;
    fn argBuilder(_: auto, sb: StreamBuilder);
    fn writeTo(arena: &mut TokenArena, out: &mut StreamBuilder);
}

export fn generateFieldNamesConst(arena: &mut TokenArena, parsed: Parse, const_name: &[]u8): StreamBuilder;
export fn generateDefaultBody(arena: &mut TokenArena, parsed: Parse): VirtueResult<StreamBuilder>;
export fn generateVariantNameMatch(arena: &mut TokenArena, parsed: Parse): VirtueResult<StreamBuilder>;

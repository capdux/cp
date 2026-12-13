// Type definitions for CP

export class DiagSpan {
    start_line: usize,
    start_col: usize,
    end_line: usize,
    end_col: usize,
    label: string,
    fn unknown(): DiagSpan;
    fn at(line: usize, col: usize, label: string): DiagSpan;
    fn range(start_line: usize, start_col: usize, end_line: usize, end_col: usize, label: string): DiagSpan;
    fn isKnown(): bool;
}

export enum DeriveErrorKind {
    ParseError,
    EmptyAttribute,
    DuplicateOption,
    UnknownOption,
    UnknownTrait,
    DuplicateTrait,
    DuplicateGeneric,
    SkipOnItem,
    InvalidSkipInner,
    InvalidSkipGroup,
    DuplicateSkipGroup,
    UnusedSkip,
    DefaultOnStruct,
    DuplicateDefaultVariant,
    MissingDefaultVariant,
    DefaultEmptyEnum,
    UnusedIncomparable,
    IncomparableWithTotalOrder,
    IncomparableOnStruct,
    InvalidCratePath,
    DuplicateCratePath,
    UnusedZeroizeFqs,
    InvalidZeroizeCrate,
    UnusedZeroizeNoDrop,
    CopyWithoutClone,
    EqWithoutPartialEq,
    OrdWithoutPrerequisites,
    UnsupportedUnionTrait,
    InvalidCustomBound,
    NonGenericItem,
    SerdeBoundError,
    InternalError
}

export fn errorKindMessage(kind: DeriveErrorKind): string;
export fn errorKindCode(kind: DeriveErrorKind): string;
export class DeriveError {
    kind: DeriveErrorKind,
    message: string,
    detail: string,
    span: DiagSpan,
    fn new(kind: DeriveErrorKind): DeriveError;
    fn withDetail(kind: DeriveErrorKind, detail: string): DeriveError;
    fn atSpan(kind: DeriveErrorKind, detail: string, span: DiagSpan): DeriveError;
    fn code(): string;
    fn hasDetail(): bool;
}

export class ErrorBag {
    errors: []DeriveError,
    fn new(): ErrorBag;
    fn deinit(_: auto);
    fn push(_: auto, err: DeriveError);
    fn pushKind(_: auto, kind: DeriveErrorKind, detail: string);
    fn isEmpty(): bool;
    fn len(): usize;
    fn first(): DeriveError?;
    fn hasKind(kind: DeriveErrorKind): bool;
    fn clear(_: auto);
}

export enum TraitKind {
    Clone,
    Copy,
    Debug,
    Default,
    Deserialize,
    Eq,
    Hash,
    Ord,
    PartialEq,
    PartialOrd,
    Serialize,
    Zeroize,
    ZeroizeOnDrop
}

export enum SkipGroup {
    Debug,
    EqHashOrd,
    Zeroize
}

export fn skipGroupName(group: SkipGroup): string;
export fn parseSkipGroup(name: string): SkipGroup?;
export fn traitKindName(kind: TraitKind): string;
export fn parseTraitKind(name: string): TraitKind?;
export fn traitQualifiedPath(kind: TraitKind, zeroize_crate: string, serde_crate: string): string;
export fn traitSkipGroup(kind: TraitKind): SkipGroup?;
export fn traitSupportsUnion(kind: TraitKind): bool;
export fn traitNeedsBounds(kind: TraitKind): bool;
export fn traitIsTotalOrder(kind: TraitKind): bool;
export fn traitSupportsIncomparable(kind: TraitKind): bool;
export fn traitBit(kind: TraitKind): u32;
export class DeriveTraitSpec {
    kind: TraitKind,
    custom_crate: string,
    zeroize_no_drop: bool,
    custom_bound: string,
    fn simple(kind: TraitKind): DeriveTraitSpec;
    fn zeroizeWithCrate(crate_path: string): DeriveTraitSpec;
    fn zeroizeOnDrop(no_drop: bool, crate_path: string): DeriveTraitSpec;
    fn name(): string;
    fn qualifiedPath(): string;
}

export class TraitBitSet {
    bits: u32,
    fn empty(): TraitBitSet;
    fn insert(_: auto, kind: TraitKind): bool;
    fn contains(kind: TraitKind): bool;
    fn remove(_: auto, kind: TraitKind);
    fn isEmpty(): bool;
    fn count(): usize;
    fn hasAnyEqHashOrd(): bool;
    fn hasAnyZeroize(): bool;
    fn hasAnySerde(): bool;
    fn hasAnySkipTarget(group: SkipGroup): bool;
}

export class CustomBound {
    target: string,
    explicit_bound: string,
    fn forType(target: string): CustomBound;
    fn withBound(target: string, bound: string): CustomBound;
    fn hasExplicitBound(): bool;
}

export class SkipAttr {
    skip_debug: bool,
    skip_eq_hash_ord: bool,
    skip_zeroize: bool,
    any_set: bool,
    fn none(): SkipAttr;
    fn all(): SkipAttr;
    fn addGroup(_: auto, group: SkipGroup): bool;
    fn skipsGroup(group: SkipGroup): bool;
    fn skipsTrait(kind: TraitKind): bool;
    fn merge(_: auto, other: SkipAttr);
    fn isEmpty(): bool;
}

export class ZeroizeFqsAttr {
    enabled: bool,
    fn off(): ZeroizeFqsAttr;
    fn on(): ZeroizeFqsAttr;
}

export class CrateAttr {
    path: string,
    fn none(): CrateAttr;
    fn custom(path: string): CrateAttr;
    fn isSet(): bool;
}

export class DefaultAttr {
    is_default: bool,
    fn off(): DefaultAttr;
    fn on(): DefaultAttr;
}

export class IncomparableAttr {
    incomparable: bool,
    fn off(): IncomparableAttr;
    fn on(): IncomparableAttr;
}

export class FieldAttr {
    skip: SkipAttr,
    zeroize_fqs: ZeroizeFqsAttr,
    fn empty(): FieldAttr;
    fn skipsTrait(kind: TraitKind): bool;
    fn useZeroizeFqs(): bool;
}

export class VariantAttr {
    default_attr: DefaultAttr,
    incomparable: IncomparableAttr,
    skip_inner: SkipAttr,
    fn empty(): VariantAttr;
    fn isDefault(): bool;
    fn isIncomparable(): bool;
}

export class DeriveWhereClause {
    traits: []DeriveTraitSpec,
    bounds: []CustomBound,
    fn new(): DeriveWhereClause;
    fn deinit(_: auto);
    fn addTrait(_: auto, spec: DeriveTraitSpec);
    fn addBound(_: auto, bound: CustomBound);
}

export class ItemAttr {
    clauses: []DeriveWhereClause,
    crate_attr: CrateAttr,
    skip_inner: SkipAttr,
    incomparable: IncomparableAttr,
    zeroize_fqs: ZeroizeFqsAttr,
    fn new(): ItemAttr;
    fn deinit(_: auto);
    fn addClause(_: auto, clause: DeriveWhereClause);
    fn clauseCount(): usize;
}

export fn trimAscii(s: string): string;
export fn findTopLevelByte(s: string, delim: u8): usize?;
export fn splitTopLevel(s: string, delim: u8): []string;
export fn startsWith(s: string, prefix: string): bool;
export fn parseSkipToken(token: string, out_skip: &mut SkipAttr, errors: &mut ErrorBag): bool;
export fn parseTraitSpecToken(token: string, errors: &mut ErrorBag): DeriveTraitSpec?;
export fn parseItemAttribute(raw_body: string, item_attr: &mut ItemAttr, errors: &mut ErrorBag);
export fn parseFieldAttribute(raw_body: string, field_attr: &mut FieldAttr, errors: &mut ErrorBag);
export fn parseVariantAttribute(raw_body: string, variant_attr: &mut VariantAttr, errors: &mut ErrorBag);
export enum FieldsStyle {
    Named,
    Unnamed,
    Unit
}

export enum ItemKind {
    Struct,
    Enum,
    Union
}

export enum GenericParamKind {
    Type,
    Lifetime,
    Const
}

export class GenericParam {
    kind: GenericParamKind,
    name: string,
    constraint: string,
    fn typeParam(name: string): GenericParam;
    fn lifetimeParam(name: string): GenericParam;
    fn constParam(name: string, ty: string): GenericParam;
}

export class FieldModel {
    index: usize,
    name: string,
    ty: string,
    attr: FieldAttr,
    effective_skip: SkipAttr,
    fn named(index: usize, name: string, ty: string): FieldModel;
    fn unnamed(index: usize, ty: string): FieldModel;
    fn isNamed(): bool;
    fn isSkipped(kind: TraitKind): bool;
    fn useZeroizeFqs(): bool;
}

export class FieldsModel {
    style: FieldsStyle,
    items: []FieldModel,
    fn unit(): FieldsModel;
    fn named(): FieldsModel;
    fn unnamed(): FieldsModel;
    fn deinit(_: auto);
    fn addNamed(_: auto, name: string, ty: string, attr: FieldAttr);
    fn addUnnamed(_: auto, ty: string, attr: FieldAttr);
    fn len(): usize;
    fn isEmpty(): bool;
    fn activeFieldCount(kind: TraitKind): usize;
    fn applySkipInner(_: auto, skip_inner: SkipAttr);
}

export class VariantModel {
    index: usize,
    name: string,
    fields: FieldsModel,
    attr: VariantAttr,
    discriminant: string,
    fn new(index: usize, name: string, fields: FieldsModel, attr: VariantAttr): VariantModel;
    fn deinit(_: auto);
    fn isDefault(): bool;
    fn isIncomparable(): bool;
    fn isUnit(): bool;
    fn hasExplicitDiscriminant(): bool;
}

export class DeriveInput {
    name: string,
    kind: ItemKind,
    generics: []GenericParam,
    existing_where: []string,
    item_attr: ItemAttr,
    fields: FieldsModel,
    variants: []VariantModel,
    repr: string,
    fn newStruct(name: string, style: FieldsStyle): DeriveInput;
    fn newEnum(name: string): DeriveInput;
    fn newUnion(name: string): DeriveInput;
    fn deinit(_: auto);
    fn addTypeParam(_: auto, name: string);
    fn addLifetimeParam(_: auto, name: string);
    fn addConstParam(_: auto, name: string, ty: string);
    fn addWherePredicate(_: auto, pred: string);
    fn addField(_: auto, name: string, ty: string, attr: FieldAttr);
    fn addVariant(_: auto, name: string, fields: FieldsModel, attr: VariantAttr);
    fn hasGenerics(): bool;
    fn isEnum(): bool;
    fn isStruct(): bool;
    fn isUnion(): bool;
    fn isUnitOnlyEnum(): bool;
    fn hasAnyIncomparable(): bool;
    fn defaultVariantIndex(): usize?;
}

export class ValidationSummary {
    derived_traits: TraitBitSet,
    default_variant_idx: usize?,
    has_incomparable: bool,
    any_zeroize_fqs: bool,
    valid: bool,
}

export fn validateInput(input: &mut DeriveInput, errors: &mut ErrorBag): ValidationSummary;
export class CodeBuffer {
    bytes: []u8,
    indent_level: usize,
    fn new(): CodeBuffer;
    fn withCapacity(cap: usize): CodeBuffer;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn pushStr(_: auto, s: string);
    fn pushByte(_: auto, b: u8);
    fn pushUsize(_: auto, value: usize);
    fn writeIndent(_: auto);
    fn pushLine(_: auto, line: string);
    fn pushNewline(_: auto);
    fn indent(_: auto);
    fn dedent(_: auto);
    fn asString(): string;
    fn contains(needle: string): bool;
}

export fn writeImplGenerics(buf: &mut CodeBuffer, input: DeriveInput, extra_lifetime: string);
export fn writeTypeGenerics(buf: &mut CodeBuffer, input: DeriveInput);
export fn writeWhereClause(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn writeTempBinding(buf: &mut CodeBuffer, prefix: string, index: usize);
export fn writeFieldAccess(buf: &mut CodeBuffer, receiver: string, field: FieldModel);
export fn writeDestructurePattern(buf: &mut CodeBuffer, fields: FieldsModel, prefix: string);
export fn writeWildcardPattern(buf: &mut CodeBuffer, style: FieldsStyle);
export fn beginImplBlock(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound, extra_lifetime: string, trait_override: string);
export fn endImplBlock(buf: &mut CodeBuffer);
export fn emitClone(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound, has_copy: bool);
export fn emitCopy(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitDebug(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitDefault(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound, default_variant_idx: usize?);
export fn emitEq(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitPartialEq(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitHash(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitOrd(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitPartialOrd(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound, has_ord: bool);
export fn emitZeroize(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitZeroizeOnDrop(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound, has_zeroize: bool);
export fn emitSerialize(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export fn emitDeserialize(buf: &mut CodeBuffer, input: DeriveInput, spec: DeriveTraitSpec, bounds: []CustomBound);
export class DeriveOutput {
    code: CodeBuffer,
    errors: ErrorBag,
    derived_traits: TraitBitSet,
    impl_count: usize,
    fn new(): DeriveOutput;
    fn deinit(_: auto);
    fn isOk(): bool;
    fn generatedCode(): string;
    fn containsCode(needle: string): bool;
}

export fn deriveWhere(input: &mut DeriveInput): DeriveOutput;
export class DeriveWhereBuilder {
    input: DeriveInput,
    errors: ErrorBag,
    fn forStruct(name: string, style: FieldsStyle): DeriveWhereBuilder;
    fn forEnum(name: string): DeriveWhereBuilder;
    fn forUnion(name: string): DeriveWhereBuilder;
    fn deinit(_: auto);
    fn addTypeParam(_: auto, name: string);
    fn addLifetimeParam(_: auto, name: string);
    fn addConstParam(_: auto, name: string, ty: string);
    fn addAttr(_: auto, attr_body: string);
    fn addField(_: auto, name: string, ty: string, attr_body: string);
    fn addUnitVariant(_: auto, name: string, attr_body: string);
    fn addTupleVariant(_: auto, name: string, field_tys: &[]string, attr_body: string);
    fn expand(_: auto): DeriveOutput;
}

export enum EnumReprKind {
    RustDefault,
    C,
    U8,
    U16,
    U32,
    U64,
    U128,
    Usize,
    I8,
    I16,
    I32,
    I64,
    I128,
    Isize
}

export class ReprInfo {
    kind: EnumReprKind,
    is_c: bool,
    is_transparent: bool,
    is_packed: bool,
    align_bytes: usize,
    int_type_name: string,
    fn defaultRepr(): ReprInfo;
    fn hasExplicitIntRepr(): bool;
    fn isSigned(): bool;
    fn bitWidth(): usize;
}

export fn parseReprAttr(raw: string): ReprInfo;
export fn parseIntLiteral(raw: string): i64?;
export class ResolvedDiscriminant {
    variant_index: usize,
    variant_name: string,
    value: i64,
    is_explicit: bool,
    is_unit: bool,
}

export class DiscriminantTable {
    repr: ReprInfo,
    entries: []ResolvedDiscriminant,
    has_duplicates: bool,
    is_contiguous_zero_based: bool,
    all_unit: bool,
    fn build(input: DeriveInput): DiscriminantTable;
    fn deinit(_: auto);
    fn len(): usize;
    fn canUseDirectCast(): bool;
    fn valueOf(variant_name: string): i64?;
    fn emitDiscriminantHelper(buf: &mut CodeBuffer, enum_name: string, input: DeriveInput);
}

export class SourceScanner {
    src: string,
    pos: usize,
    fn new(src: string): SourceScanner;
    fn isEof(): bool;
    fn peek(): u8;
    fn skipWsAndComments(_: auto);
    fn readIdent(_: auto): string;
    fn readBalanced(_: auto, open_ch: u8, close_ch: u8): string?;
    fn readAttribute(_: auto): string?;
    fn skipVisibility(_: auto);
}

export fn parseDeriveInputFromSource(source: string, errors: &mut ErrorBag): DeriveInput;
export fn expandDeriveWhereSource(source: string): DeriveOutput;
export class GenericUsage {
    param_name: string,
    used_in_fields: bool,
    only_in_phantom_data: bool,
    mention_count: usize,
}

export fn containsIdent(haystack: string, needle: string): bool;
export fn isPhantomDataType(ty: string): bool;
export fn analyzeGenericUsage(input: DeriveInput): []GenericUsage;
export class BoundSet {
    bounds: []CustomBound,
    fn new(): BoundSet;
    fn deinit(_: auto);
    fn contains(target: string, explicit_bound: string): bool;
    fn insert(_: auto, bound: CustomBound): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn formatSerdeBoundAttr(spec: DeriveTraitSpec): CodeBuffer;
}

export fn inferMinimalBounds(input: DeriveInput): BoundSet;
export fn hasPhantomOnlyGenerics(input: DeriveInput): bool;
export class BoundAudit {
    total_type_params: usize,
    active_type_params: usize,
    phantom_only_params: usize,
    unused_params: usize,
}

export fn auditItemBounds(input: DeriveInput): BoundAudit;

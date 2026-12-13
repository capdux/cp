// Type definitions for CP

export class GenericParam {
    kind: GenericParamKind,
    name: &[]u8,
    bounds: (&[]u8)?,
    const_type: (&[]u8)?,
    fn lifetime(name: &[]u8): GenericParam;
    fn typeParam(name: &[]u8, bounds: (&[]u8)?): GenericParam;
    fn constParam(name: &[]u8, ty: &[]u8): GenericParam;
    fn formatDecl(allocator: std.mem.Allocator): ![]u8;
    fn formatArg(allocator: std.mem.Allocator): ![]u8;
}

export class TypeSpec {
    name: &[]u8,
    generics: &[]GenericParam,
    where_bounds: &[]&[]u8,
    fn simple(name: &[]u8): TypeSpec;
    fn withGenerics(name: &[]u8, generics: &[]GenericParam): TypeSpec;
    fn validate(): !void;
    fn formatImplGenerics(allocator: std.mem.Allocator): ![]u8;
    fn formatFullType(allocator: std.mem.Allocator): ![]u8;
    fn formatWhereClause(allocator: std.mem.Allocator): ![]u8;
}

export fn renderImplBlock(allocator: std.mem.Allocator, ty: TypeSpec, trait_path: &[]u8, body: &[]u8): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class AsRefSpec {
    ty: TypeSpec,
    field: FieldSelector,
    target_type: &[]u8,
    forward_via_trait: bool,
    also_as_mut: bool,
    fn direct(ty: TypeSpec, field: FieldSelector, target_type: &[]u8): AsRefSpec;
    fn forwarded(ty: TypeSpec, field: FieldSelector, target_type: &[]u8): AsRefSpec;
    fn withAsMut(): AsRefSpec;
}

export fn genAsRef(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8;
export fn genAsMut(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8;
export fn genAsRefBundle(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8;
export fn genMultiAsRef(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, targets: &[]&[]u8, forward_via_trait: bool): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class DerefSpec {
    ty: TypeSpec,
    field: FieldSelector,
    target_type: &[]u8,
    forward_via_deref: bool,
    include_mut: bool,
    fn direct(ty: TypeSpec, field: FieldSelector, target_type: &[]u8): DerefSpec;
    fn forwarded(ty: TypeSpec, field: FieldSelector, target_type: &[]u8): DerefSpec;
    fn withMut(): DerefSpec;
}

export fn genDeref(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8;
export fn genDerefMut(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8;
export fn genDerefBundle(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8;
export fn genBorrow(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class FromNewtypeSpec {
    target: TypeSpec,
    source_type: &[]u8,
    field_name: (&[]u8)?,
    convert_via_into: bool,
}

export class EnumFromVariant {
    variant_name: &[]u8,
    source_type: &[]u8,
    convert_via_into: bool,
}

export fn genFromNewtype(allocator: std.mem.Allocator, spec: FromNewtypeSpec): ![]u8;
export fn genIntoInner(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, inner_type: &[]u8): ![]u8;
export fn genFromEnumVariants(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumFromVariant): ![]u8;
export fn genForwardFrom(allocator: std.mem.Allocator, target: TypeSpec, source_type: &[]u8, intermediate_type: &[]u8): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class DisplayVariant {
    name: &[]u8,
    kind: DisplayVariantKind,
    bindings: &[]&[]u8,
    fmt_str: &[]u8,
    fn unit(name: &[]u8, msg: &[]u8): DisplayVariant;
    fn tuple(name: &[]u8, bindings: &[]&[]u8, fmt_str: &[]u8): DisplayVariant;
    fn structVar(name: &[]u8, bindings: &[]&[]u8, fmt_str: &[]u8): DisplayVariant;
    fn transparent(name: &[]u8): DisplayVariant;
}

export fn genDisplayEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]DisplayVariant): ![]u8;
export fn genForwardDisplay(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
import { FieldSelector, TypeSpec, renderImplBlock } from "./generics.cp";
export fn genForwardFmtTrait(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, fmt_trait: FmtTrait): ![]u8;
export fn genForwardFmtList(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, traits: &[]FmtTrait): ![]u8;
export fn genForwardIntegerFmt(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardAllFmt(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class ErrorVariant {
    name: &[]u8,
    source_kind: ErrorSourceKind,
    source_field: (&[]u8)?,
    fn leaf(name: &[]u8): ErrorVariant;
    fn wrapping(name: &[]u8): ErrorVariant;
    fn namedSource(name: &[]u8, field_name: &[]u8): ErrorVariant;
    fn transparent(name: &[]u8): ErrorVariant;
}

export fn genErrorStruct(allocator: std.mem.Allocator, ty: TypeSpec, source_field: FieldSelector?, use_core_error: bool): ![]u8;
export fn genErrorEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]ErrorVariant, use_core_error: bool): ![]u8;
import { ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class FromStrArm {
    literal: &[]u8,
    variant_name: &[]u8,
}

export fn genFromStrEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, err_type: &[]u8, err_expr: &[]u8, arms: &[]FromStrArm, case_insensitive: bool): ![]u8;
export fn genForwardFromStr(allocator: std.mem.Allocator, ty: TypeSpec, inner_type: &[]u8, field_name: (&[]u8)?): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class IterForwardSpec {
    ty: TypeSpec,
    field: FieldSelector,
    item_type: &[]u8,
    into_iter_type: (&[]u8)?,
    include_double_ended: bool,
    include_exact_size: bool,
    include_fused: bool,
}

export fn genForwardIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
export fn genForwardDoubleEndedIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
export fn genForwardExactSizeIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
export fn genForwardFusedIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
export fn genIntoIterator(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
export fn genForwardIteratorBundle(allocator: std.mem.Allocator, spec: IterForwardSpec): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export fn genNewtypeBinOp(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, op: BinOpKind): ![]u8;
export fn genNewtypeBinOpAssign(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, op: BinOpKind): ![]u8;
export fn genNewtypeUnaryOp(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, op: UnaryOpKind): ![]u8;
export fn genForwardIndex(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, idx_type: &[]u8, output_type: &[]u8, include_mut: bool): ![]u8;
export fn genArithmeticSuite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
import { FieldSelector, TypeSpec, renderImplBlock } from "./generics.cp";
export fn genForwardPartialEq(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, rhs_type: (&[]u8)?): ![]u8;
export fn genForwardEq(allocator: std.mem.Allocator, ty: TypeSpec): ![]u8;
export fn genForwardPartialOrd(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardOrd(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardHash(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardDefault(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardClone(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genOrdHashBundle(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
import { ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class TryFromIntArm {
    value: i64,
    variant_name: &[]u8,
}

export fn genTryFromIntEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, int_type: &[]u8, err_type: &[]u8, err_expr: &[]u8, arms: &[]TryFromIntArm): ![]u8;
export fn genTryFromBoundedRange(allocator: std.mem.Allocator, ty: TypeSpec, int_type: &[]u8, min_val: i64, max_val: i64, err_type: &[]u8, err_expr: &[]u8): ![]u8;
export fn genForwardTryFrom(allocator: std.mem.Allocator, ty: TypeSpec, source_type: &[]u8, inner_type: &[]u8, field_name: (&[]u8)?): ![]u8;
import { ImplMoreError } from "./generics.cp";
export class FormatPlaceholder {
    kind: PlaceholderKind,
    start_offset: usize,
    end_offset: usize,
    has_format_spec: bool,
}

export class FormatAnalysis {
    implicit_positional: usize,
    indexed_positional: usize,
    named_placeholders: usize,
    escaped_braces: usize,
    fn totalPlaceholders(): usize;
    fn hasAnyPlaceholder(): bool;
}

export fn analyzeFormatString(fmt: &[]u8): !FormatAnalysis;
export fn escapeRustString(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn validateBindingCount(fmt: &[]u8, binding_count: usize): !void;
export fn snakeToUpperCamel(allocator: std.mem.Allocator, snake: &[]u8): ![]u8;
export fn upperCamelToSnake(allocator: std.mem.Allocator, camel: &[]u8): ![]u8;
import { DisplayVariant, DisplayVariantKind } from "./display.cp";
import { FmtTrait } from "./fmt.cp";
import { FromStrArm } from "./from_str.cp";
import { ImplMoreError } from "./generics.cp";
export class DslArm {
    lhs: []u8,
    rhs: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn splitTopLevelItems(allocator: std.mem.Allocator, src: &[]u8, delim: u8): ![]&[]u8;
export fn parseDslArms(allocator: std.mem.Allocator, body: &[]u8, sep: u8): ![]DslArm;
export fn parseFmtTraitList(allocator: std.mem.Allocator, list_str: &[]u8): ![]FmtTrait;
export fn unquoteLiteral(raw: &[]u8): &[]u8;
export class OwnedFromStrArm {
    literal: []u8,
    variant_name: []u8,
    fn asBorrowed(): FromStrArm;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseFromStrDsl(allocator: std.mem.Allocator, body: &[]u8): ![]OwnedFromStrArm;
export class OwnedDisplayArm {
    name: []u8,
    kind: DisplayVariantKind,
    fmt_str: []u8,
    fn asBorrowed(): DisplayVariant;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseDisplayEnumDsl(allocator: std.mem.Allocator, body: &[]u8): ![]OwnedDisplayArm;
import { MacroKind } from "./macro_engine.cp";
export class MacroDocEntry {
    kind: MacroKind,
    category: MacroCategory,
    target_trait: &[]u8,
    summary: &[]u8,
    example: &[]u8,
}

export fn lookupMacroDoc(kind: MacroKind): MacroDocEntry?;
export fn countMacrosInCategory(cat: MacroCategory): usize;
export fn suggestMacroForTrait(trait_name: &[]u8): MacroKind?;
export fn formatCatalogMarkdown(allocator: std.mem.Allocator): ![]u8;
import { AsRefSpec, genAsMut, genAsRef, genAsRefBundle } from "./as_ref.cp";
import { DerefSpec, genDeref, genDerefBundle, genDerefMut } from "./deref.cp";
import { genForwardDisplay } from "./display.cp";
import { genForwardAllFmt, genForwardFmtTrait, FmtTrait } from "./fmt.cp";
import { FieldSelector, ImplMoreError, TypeSpec } from "./generics.cp";
export class SimpleInvocation {
    kind: MacroKind,
    type_name: []u8,
    field_name: ([]u8)?,
    target_type: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseSimpleInvocation(allocator: std.mem.Allocator, src: &[]u8): !SimpleInvocation;
export fn expandSimpleInvocation(allocator: std.mem.Allocator, inv: &SimpleInvocation): ![]u8;
export class ExpansionBuffer {
    blocks: std.ArrayList([]u8),
    fn init(): ExpansionBuffer;
    fn pushOwned(_: auto, allocator: std.mem.Allocator, code: []u8): !void;
    fn count(): usize;
    fn joinAll(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export class SerdeEnumArm {
    variant_name: &[]u8,
    wire_name: &[]u8,
}

export fn genForwardSerialize(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardDeserialize(allocator: std.mem.Allocator, ty: TypeSpec, inner_type: &[]u8, field_name: (&[]u8)?): ![]u8;
export fn genSerializeStringEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, arms: &[]SerdeEnumArm): ![]u8;
export fn genDeserializeViaFromStr(allocator: std.mem.Allocator, ty: TypeSpec): ![]u8;
export fn genSerdeNewtypeBundle(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, inner_type: &[]u8): ![]u8;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export fn genForwardFuture(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, output_type: &[]u8): ![]u8;
export fn genForwardIoRead(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardIoWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardIoBufRead(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardFmtWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
export fn genForwardIoReadWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8;
import { AsRefSpec, genAsRefBundle } from "./as_ref.cp";
import { genForwardClone, genForwardDefault, genOrdHashBundle } from "./cmp_hash.cp";
import { DerefSpec, genBorrow, genDerefBundle } from "./deref.cp";
import { genForwardDisplay } from "./display.cp";
import { genForwardIntegerFmt } from "./fmt.cp";
import { genFromNewtype, genIntoInner } from "./from.cp";
import { genForwardFromStr } from "./from_str.cp";
import { FieldSelector, TypeSpec } from "./generics.cp";
import { genArithmeticSuite } from "./ops.cp";
export class NewtypeBlueprint {
    ty: TypeSpec,
    field: FieldSelector,
    inner_type: &[]u8,
    deref_target: &[]u8,
    profile: NewtypeProfile,
    fn stringNewtype(name: &[]u8): NewtypeBlueprint;
    fn numericId(name: &[]u8, int_ty: &[]u8): NewtypeBlueprint;
    fn numericQuantity(name: &[]u8, num_ty: &[]u8): NewtypeBlueprint;
    fn byteBuffer(name: &[]u8): NewtypeBlueprint;
}

export fn appendSection(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), part: []u8): !void;
export fn generateNewtypeSuite(allocator: std.mem.Allocator, bp: NewtypeBlueprint): ![]u8;
export fn countImplBlocks(code: &[]u8): usize;
export fn verifyBalancedBraces(code: &[]u8): bool;
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";
export fn genForwardFromIterator(allocator: std.mem.Allocator, ty: TypeSpec, item_type: &[]u8, field_name: (&[]u8)?): ![]u8;
export fn genForwardExtend(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, item_type: &[]u8): ![]u8;
export class CollectionDelegationOpts {
    delegate_len: bool,
    delegate_is_empty: bool,
    delegate_clear: bool,
    delegate_capacity: bool,
    delegate_reserve: bool,
    delegate_shrink_to_fit: bool,
    fn vecDefaults(): CollectionDelegationOpts;
    fn sliceDefaults(): CollectionDelegationOpts;
}

export fn genCollectionInherentMethods(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, opts: CollectionDelegationOpts): ![]u8;
import { upperCamelToSnake } from "./format_spec.cp";
import { ImplMoreError, TypeSpec } from "./generics.cp";
export class EnumVariantInfo {
    name: &[]u8,
    payload_type: (&[]u8)?,
    fn unit(name: &[]u8): EnumVariantInfo;
    fn tuple(name: &[]u8, payload_ty: &[]u8): EnumVariantInfo;
}

export fn genEnumIsPredicates(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumVariantInfo): ![]u8;
export fn genEnumAccessors(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumVariantInfo): ![]u8;
export fn genEnumAllAndCount(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumVariantInfo): ![]u8;
export fn genEnumAsStr(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumVariantInfo): ![]u8;
export fn genEnumDiscriminantIndex(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: &[]EnumVariantInfo): ![]u8;

// Source: crates.io/derive-where@1.7.0 (https://github.com/ModProg/derive-where, MIT OR Apache-2.0) | Upstream LOC: 5736 -> CP LOC: 4593 (80.1%)
//
// Pure-CP port of `derive-where` (crates.io/derive-where@1.7.0):
// Custom derive engine supporting fine-grained generic where-bounds, field skip groups,
// incomparable enum variants, explicit #[repr(...)] discriminants, Zeroize / ZeroizeOnDrop,
// and Serde Serialize / Deserialize derivation.

export {
    DiagSpan,
    DeriveErrorKind,
    errorKindMessage,
    errorKindCode,
    DeriveError,
    ErrorBag,
} from "./error.cp";

export {
    TraitKind,
    SkipGroup,
    skipGroupName,
    parseSkipGroup,
    traitKindName,
    parseTraitKind,
    traitQualifiedPath,
    traitSkipGroup,
    traitSupportsUnion,
    traitNeedsBounds,
    traitIsTotalOrder,
    traitSupportsIncomparable,
    traitBit,
    DeriveTraitSpec,
    TraitBitSet,
} from "./trait_spec.cp";

export {
    CustomBound,
    SkipAttr,
    ZeroizeFqsAttr,
    CrateAttr,
    DefaultAttr,
    IncomparableAttr,
    FieldAttr,
    VariantAttr,
    DeriveWhereClause,
    ItemAttr,
    trimAscii,
    findTopLevelByte,
    splitTopLevel,
    startsWith,
    parseSkipToken,
    parseTraitSpecToken,
    parseItemAttribute,
    parseFieldAttribute,
    parseVariantAttribute,
} from "./attr.cp";

export {
    FieldsStyle,
    ItemKind,
    GenericParamKind,
    GenericParam,
    FieldModel,
    FieldsModel,
    VariantModel,
    DeriveInput,
    ValidationSummary,
    validateInput,
} from "./data.cp";

export {
    CodeBuffer,
    writeImplGenerics,
    writeTypeGenerics,
    writeWhereClause,
    writeTempBinding,
    writeFieldAccess,
    writeDestructurePattern,
    writeWildcardPattern,
} from "./codegen_buf.cp";

export {
    beginImplBlock,
    endImplBlock,
    emitClone,
    emitCopy,
    emitDebug,
    emitDefault,
    emitEq,
    emitPartialEq,
    emitHash,
    emitOrd,
    emitPartialOrd,
} from "./codegen_core.cp";

export {
    emitZeroize,
    emitZeroizeOnDrop,
    emitSerialize,
    emitDeserialize,
    DeriveOutput,
    deriveWhere,
    DeriveWhereBuilder,
} from "./codegen_ext.cp";

export {
    EnumReprKind,
    ReprInfo,
    parseReprAttr,
    parseIntLiteral,
    ResolvedDiscriminant,
    DiscriminantTable,
} from "./discriminant.cp";

export {
    SourceScanner,
    parseDeriveInputFromSource,
    expandDeriveWhereSource,
} from "./source_parser.cp";

export {
    GenericUsage,
    containsIdent,
    isPhantomDataType,
    analyzeGenericUsage,
    BoundSet,
    inferMinimalBounds,
    hasPhantomOnlyGenerics,
    BoundAudit,
    auditItemBounds,
} from "./bounds.cp";

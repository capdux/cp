// Source: crates.io/virtue@0.0.19 (https://github.com/bincode-org/virtue, MIT) | Upstream LOC: 5553 -> CP LOC: 4550 (81.9%)
//
// A sinless derive-macro token parser and code generator in pure CP.
// Ported 1:1 from `virtue@0.0.19` (`src/lib.rs`, `src/error.rs`, `src/utils.rs`,
// `src/parse/*`, `src/generate/*`).

export {
    VirtueErrorKind,
    VirtueError,
    VirtueResult,
    strEq,
    strStartsWith,
    appendStr,
    appendUsize,
    appendI64,
    parseUsizeDecimal,
} from "./error.cp";

export {
    Delimiter,
    Spacing,
    TokenKind,
    Span,
    TokenTree,
    TokenArena,
    TokenStream,
    TokenCursor,
    TokenLexer,
    isIdentStart,
    isIdentContinue,
    isPunctChar,
    parseTokenStream,
} from "./token.cp";

export {
    TokenIdList,
    assumeGroup,
    assumeIdent,
    assumePunct,
    identEq,
    consumeIdent,
    consumeIdentIf,
    consumePunctIf,
    checkIfArrow,
    readTokensUntilPunct,
    ParsedAttributeKind,
    ParsedAttribute,
    ParsedAttrList,
    parseTaggedAttribute,
} from "./parse_utils.cp";

export {
    VisibilityKind,
    Visibility,
    AttributeLocation,
    Attribute,
    AttributeList,
    findParsedAttributes,
} from "./parse_visibility.cp";

export {
    Lifetime,
    SimpleGeneric,
    ConstGeneric,
    GenericKind,
    Generic,
    Generics,
    WherePredicate,
    GenericConstraints,
} from "./parse_generics.cp";

export {
    DataType,
    IdentOrIndexKind,
    IdentOrIndex,
    UnnamedField,
    NamedField,
    FieldsKind,
    Fields,
    StructBody,
    EnumVariant,
    EnumBody,
    BodyKind,
    Body,
    Parse,
} from "./parse_body.cp";

export {
    StreamBuilder,
} from "./stream_builder.cp";

export {
    StringOrIdentKind,
    StringOrIdent,
    Path,
    writeVisibility,
    writeAttribute,
    writeGenericsDecl,
    writeGenericsArgs,
    writeWhereClause,
    Field,
    GenConst,
    FnSelfArg,
    FnArg,
    FnBuilder,
} from "./gen_item.cp";

export {
    StructType,
    GenStruct,
    ValueType,
    EnumValue,
    GenEnum,
    GenerateMod,
} from "./gen_struct_enum.cp";

export {
    Impl,
    ImplFor,
    Generator,
} from "./gen_impl.cp";

export {
    ReprKind,
    ReprInfo,
    parseReprAttributes,
    hasAttributeNamed,
    countAttributesNamed,
    collectDeriveNames,
    hasDerive,
    collectDocComments,
    getAttributeProperty,
    hasAttributeTag,
    FieldBuilder,
    hasLifetimeParam,
    hasTypeParam,
    hasConstParam,
    collectTypeParamNames,
    collectLifetimeNames,
    buildImplGenericsStream,
    buildTypeGenericsStream,
    buildWhereClauseStream,
    pushBoundForAllTypeParams,
} from "./derive_helpers.cp";

export {
    MatchArm,
    MatchBuilder,
    StructInitField,
    StructInitBuilder,
    TupleCallBuilder,
    generateFieldNamesConst,
    generateDefaultBody,
    generateVariantNameMatch,
} from "./codegen_patterns.cp";

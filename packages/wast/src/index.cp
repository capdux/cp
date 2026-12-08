// Source: crates.io/wast@264.0.0 (https://github.com/bytecodealliance/wasm-tools/tree/main/crates/wast, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 22669 -> CP LOC: 18767 (82.8%)
//
// WebAssembly Text Format (WAT & WAST) lexer, parser, name resolver, and binary encoder
// for Core Modules and Component Model (`wast` v264.0.0).
// Built on `cap:leb128`.

const std = @import("std");

// Error & Span
export {
    WastErr,
    LineCol,
    Span,
    LexErrorKind,
    LexError,
    ErrorKind,
    ErrorText,
    WastError,
    DiagnosticSink,
} from "./error.cp";

// Tokens & Numeric/String Parsing
export {
    Id,
    IndexKind,
    Index,
    NameAnnotation,
    Float32,
    Float64,
    NanPatternKind,
    NanPatternF32,
    NanPatternF64,
    V128Shape,
    V128Const,
    Ordering,
    MemArg,
    TokenKind,
    Token,
    isIdChar,
    hexDigitValue,
    parseWatU64,
    parseWatI64,
    parseWatU32,
    parseWatI32,
    parseWatI8,
    parseWatI16,
    parseWatF32,
    parseWatF64,
    unescapeWatString,
    isValidUtf8,
} from "./token.cp";

// Annotations
export {
    ANN_NAME,
    ANN_CUSTOM,
    ANN_PRODUCERS,
    ANN_DYLINK_0,
    ANN_BRANCH_HINT,
    ANN_COMPILATION_HINTS,
    AnnotationKind,
    classifyAnnotation,
    CustomPlaceKind,
    CustomPlaceAnchor,
    CustomPlace,
    AnnotationRegistry,
    BranchHint,
} from "./annotation.cp";

// Lexer
export { NumberKind, Lexer, classifyNumber } from "./lexer.cp";

// Namespaces & Gensym
export {
    Gensym,
    NamespaceEntry,
    Namespace,
    LabelStack,
    ResolvedNames,
} from "./names.cp";

// Binary Encoding Primitives
export {
    CORE_WASM_HEADER,
    COMPONENT_WASM_HEADER,
    SEC_CUSTOM,
    SEC_TYPE,
    SEC_IMPORT,
    SEC_FUNCTION,
    SEC_TABLE,
    SEC_MEMORY,
    SEC_GLOBAL,
    SEC_EXPORT,
    SEC_START,
    SEC_ELEMENT,
    SEC_CODE,
    SEC_DATA,
    SEC_DATA_COUNT,
    SEC_TAG,
    COMP_SEC_CUSTOM,
    COMP_SEC_CORE_MODULE,
    COMP_SEC_CORE_INSTANCE,
    COMP_SEC_CORE_TYPE,
    COMP_SEC_COMPONENT,
    COMP_SEC_INSTANCE,
    COMP_SEC_ALIAS,
    COMP_SEC_TYPE,
    COMP_SEC_CANON,
    COMP_SEC_START,
    COMP_SEC_IMPORT,
    COMP_SEC_EXPORT,
    COMP_SEC_VALUE,
    GenerateDwarf,
    EncodeOptions,
    BinaryWriter,
    u32EncodedLen,
    i64EncodedLen,
    decodeU32From,
    decodeI32From,
    EncodedSection,
    SectionBuilder,
} from "./encode.cp";

// Parser Framework
export { DEFAULT_MAX_DEPTH, ParseBuffer, Cursor, Parser } from "./parser.cp";

// Core WAT Types
export {
    HeapTypeKind,
    HeapType,
    RefType,
    ValTypeKind,
    ValType,
    StorageTypeKind,
    StorageType,
    FieldType,
    Param,
    FuncType,
    StructType,
    ArrayType,
    ContType,
    CompositeTypeKind,
    CompositeType,
    SubType,
    TypeDef,
    RecGroup,
    TypeUse,
    BlockType,
    Limits,
    TableType,
    MemoryType,
    GlobalType,
    TagType,
    peekValType,
    parseHeapType,
    parseRefType,
    parseValType,
    parseStorageType,
    parseTypeUse,
    parseBlockType,
    parseLimits,
    parseGlobalType,
    parseTableType,
    parseMemoryType,
} from "./core/types.cp";

// Core Expressions, SIMD, GC, Atomics
export { SimdImmKind, SimdOpInfo, lookupSimdOp, parseV128Const, parseShuffleLanes } from "./core/expr_simd.cp";
export {
    GcImmKind,
    GcOpInfo,
    lookupGcOp,
    MiscFcImmKind,
    MiscFcOpInfo,
    lookupMiscFcOp,
    AtomicImmKind,
    AtomicOpInfo,
    lookupAtomicOp,
    CatchKind,
    TryTableCatch,
    BrOnCastImm,
} from "./core/expr_gc.cp";
export {
    InstrKind,
    Instruction,
    Expression,
    lookupSimpleOp,
    lookupMemOp,
    parseExpression,
    parseFlatInstruction,
} from "./core/expr.cp";

// Core Module Items
export {
    ExportKind,
    exportKindByte,
    InlineExport,
    Export,
    InlineImport,
    ItemSig,
    Import,
} from "./core/import_export.cp";
export { Local, FuncKind, Func, Start, TagKind, Tag } from "./core/func.cp";
export { ElemPayloadKind, ElemPayload, ElemKind, Elem, TableKind, Table } from "./core/table.cp";
export { MemoryKind, Memory, DataKind, Data } from "./core/memory.cp";
export { GlobalKind, Global } from "./core/global.cp";
export {
    CustomKind,
    RawCustomSection,
    ProducerValue,
    ProducerField,
    Producers,
    Dylink0MemInfo,
    Dylink0,
    Custom,
} from "./core/custom.cp";
export {
    ModuleFieldKind,
    ModuleField,
    ModuleKind,
    Module,
    parseCoreModule,
} from "./core/module.cp";
export { resolveModule } from "./core/resolve.cp";
export { encodeCoreModule } from "./core/binary.cp";

// Component Model
export {
    PrimitiveValType,
    primitiveValTypeByte,
    ComponentValTypeKind,
    ComponentValType,
    RecordField,
    VariantCase,
    ComponentDefinedTypeKind,
    ComponentDefinedType,
    ComponentParam,
    ComponentFuncType,
    TypeBoundsKind,
    TypeBounds,
    ComponentTypeDefKind,
    ResourceType,
    ComponentTypeDef,
    CoreTypeDefKind,
    ModuleTypeDeclKind,
    ModuleTypeDecl,
    CoreTypeDef,
    ComponentTypeUse,
} from "./component/types.cp";
export {
    StringEncoding,
    CanonOptKind,
    CanonOpt,
    CanonicalFuncKind,
    CanonicalFunc,
} from "./component/func.cp";
export {
    ComponentSort,
    CoreInstanceArg,
    CoreInstanceExport,
    CoreInstanceKind,
    CoreInstance,
    ComponentInstanceArg,
    ComponentInstanceKind,
    ComponentInstance,
    AliasTargetKind,
    Alias,
} from "./component/instance.cp";
export {
    ComponentExternDescKind,
    ComponentExternDesc,
    ComponentImport,
    ComponentExport,
    ComponentStartFunction,
} from "./component/import_export.cp";
export {
    ComponentFieldKind,
    ComponentField,
    ComponentKind,
    Component,
    parseComponent,
    WatKind,
    Wat,
    parseWatDoc,
} from "./component/component.cp";
export { expandComponent } from "./component/expand.cp";
export { ComponentNamespaces, resolveComponent } from "./component/resolve.cp";
export { encodeComponent } from "./component/binary.cp";

// WAST Script Directives
export {
    WastArgCoreKind,
    WastArgCore,
    WastRetCoreKind,
    WastRetCore,
    QuoteWatKind,
    QuoteWat,
    WastInvoke,
    WastExecuteKind,
    WastExecute,
    WastDirectiveKind,
    WastDirective,
    Wast,
    parseWast,
    parseWastDirective,
    parseWastArgCore,
    parseWastRetCore,
} from "./wast.cp";

// Keyword Registry
export {
    KeywordCategory,
    isModuleFieldKeyword,
    isCoreTypeKeyword,
    isComponentKeyword,
    isWastDirectiveKeyword,
    isSimdKeywordPrefix,
    isGcKeywordPrefix,
    isAtomicKeyword,
    classifyKeyword,
} from "./kw.cp";

// DWARF Debug Info & Extended Name Section
export {
    DwarfLineRow,
    DwarfSubprogram,
    DwarfStringTable,
    DwarfBuilder,
} from "./core/dwarf.cp";
export {
    NAME_SUBSEC_MODULE,
    NAME_SUBSEC_FUNCTION,
    NAME_SUBSEC_LOCAL,
    NAME_SUBSEC_LABEL,
    NAME_SUBSEC_TYPE,
    NAME_SUBSEC_TABLE,
    NAME_SUBSEC_MEMORY,
    NAME_SUBSEC_GLOBAL,
    NAME_SUBSEC_ELEM,
    NAME_SUBSEC_DATA,
    NAME_SUBSEC_FIELD,
    NAME_SUBSEC_TAG,
    NameMapEntry,
    NameMap,
    IndirectNameMapEntry,
    IndirectNameMap,
    NameSectionBuilder,
    encodeBranchHintsSection,
} from "./core/names_section.cp";

// Stack Switching, Opcode Metadata, Stack Effects, Validation & Formatting
export {
    ResumeHandlerKind,
    ResumeHandler,
    ExtInstrKind,
    ExtInstruction,
    tryParseExtInstruction,
    simpleOpName,
} from "./core/expr_stack.cp";
export {
    gcOpName,
    miscFcOpName,
    atomicOpName,
    simdOpName,
    isBranchInstruction,
    isCallInstruction,
    isMemoryInstruction,
} from "./core/expr_info.cp";
export { StackEffect, instructionStackEffect, ExprMetrics } from "./core/expr_fold.cp";
export {
    IssueSeverity,
    ValidationIssue,
    ValidationReport,
    validateCoreModule,
} from "./core/validate.cp";
export { WatFormatter, formatCoreModule } from "./core/pretty.cp";
export {
    V128Pattern,
    matchesF32Pattern,
    matchesF64Pattern,
    matchesWastRetCore,
    matchesWastResults,
} from "./core/wast_match.cp";
export {
    parseV128Pattern,
    WastEither,
    parseWastEither,
    formatWastArgCore,
    formatWastRetCore,
    WastScriptSummary,
} from "./core/wast_core.cp";
export {
    DecodedExport,
    DecodedImport,
    DecodedFuncSig,
    DecodedCoreSummary,
    decodeCoreBinarySummary,
} from "./core/binary_decode.cp";

// Component Model Extended Tooling
export { WastValKind, WastValField, WastVal, parseWastVal } from "./component/wast_comp.cp";
export {
    ItemRef,
    parseItemRef,
    CoreItemRef,
    parseCoreItemRef,
    ComponentSummary,
} from "./component/item_ref.cp";
export { ComponentFormatter, formatComponent, formatWastVal } from "./component/pretty.cp";
export { ComponentValidationReport, validateComponent } from "./component/validate.cp";
export {
    DecodedComponentSummary,
    decodeComponentBinarySummary,
    componentSectionIdName,
} from "./component/binary_decode.cp";

// Binary Inspector
export {
    BinaryKind,
    WasmSectionInfo,
    BinaryInspection,
    inspectWasmBinary,
    coreSectionIdName,
} from "./wasm_inspect.cp";

// ============================================================================
// High-Level Convenience API (parseWat, watToWasm, parseWastScript)
// ============================================================================

import { ParseBuffer } from "./parser.cp";
import { EncodeOptions } from "./encode.cp";
import { Module, parseCoreModule } from "./core/module.cp";
import { encodeCoreModule } from "./core/binary.cp";
import { Component, Wat, WatKind, parseComponent, parseWatDoc } from "./component/component.cp";
import { encodeComponent } from "./component/binary.cp";
import { Wast, parseWast } from "./wast.cp";

/// Parses a WAT string (Core Module or Component) and encodes it directly to `.wasm` binary bytes.
pub fn watToWasm(alloc: std.mem.Allocator, wat_src: []const u8): []u8! {
    return watToWasmWithOptions(alloc, wat_src, EncodeOptions.default());
}

/// Parses a WAT string (Core Module or Component) and encodes it to `.wasm` binary bytes with `EncodeOptions`.
pub fn watToWasmWithOptions(alloc: std.mem.Allocator, wat_src: []const u8, opts: EncodeOptions): []u8! {
    let buf = try ParseBuffer.init(alloc, wat_src);
    defer buf.deinit();

    let p = buf.parser();
    let doc = try parseWatDoc(&p);
    defer doc.deinit(alloc);
    try p.expectEmpty();

    if (doc.kind == WatKind.Component) {
        return try encodeComponent(alloc, &doc.component.?, opts);
    }
    return try encodeCoreModule(alloc, &doc.module.?, opts);
}

/// Parses a Core WebAssembly WAT string into a `Module` AST (caller owns `ParseBuffer` lifetime for string slices).
pub fn parseModuleFromBuffer(buf: *ParseBuffer): Module! {
    let p = buf.parser();
    const m = try parseCoreModule(&p);
    try p.expectEmpty();
    return m;
}

/// Parses a Component Model WAT string into a `Component` AST.
pub fn parseComponentFromBuffer(buf: *ParseBuffer): Component! {
    let p = buf.parser();
    const c = try parseComponent(&p);
    try p.expectEmpty();
    return c;
}

/// Parses a WAST spec test script from a `ParseBuffer`.
pub fn parseWastFromBuffer(buf: *ParseBuffer): Wast! {
    let p = buf.parser();
    const w = try parseWast(&p);
    try p.expectEmpty();
    return w;
}

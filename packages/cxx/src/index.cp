// Source: crates.io/cxx@1.0.206 (https://github.com/dtolnay/cxx, MIT OR Apache-2.0) | Upstream LOC: 3866 -> CP LOC: 3118 (80.7%)
//
// Safe C++/Rust/CP interop runtime and bridge specification library ported 1:1 from `crates.io/cxx@1.0.206`.
//
// Core components:
// - `CxxString`: Binding to C++ `std::string` with UTF-8 validation & lossy formatting
// - `CxxVector<T>`: Binding to C++ `std::vector<T>` with slice & iterator views
// - `UniquePtr<T>`: Binding to C++ `std::unique_ptr<T>` with single-owner semantics
// - `SharedPtr<T>`, `WeakPtr<T>`, `SharedPtrArena<T>`: Binding to C++ `std::shared_ptr` & `std::weak_ptr`
// - `CxxException`, `CxxResult<T>`, `UnwindGuard`: C++ exception propagation & unwind protection
// - `RustSlice<T>`, `RustStr`, `RustString`, `RustVec<T>`: C++-visible Rust/CP types & ABI layouts
// - `ExternTypeEntry`, `CxxTypeId`, `OpaqueHandle`, `ExternTypeRegistry`: FFI type identity & layout checks
// - `BridgeModule`, `generateBridgeCpp`, `standardRuntimeSymbols`: `#[cxx::bridge]` IR & C++ codegen

export {
    PtrLen,
    CxxException,
    CxxResult,
    FfiExceptionSlot,
    UnwindGuard,
    preventUnwindI64,
} from "./exception.cp";

export {
    UTF8_REPLACEMENT_0,
    UTF8_REPLACEMENT_1,
    UTF8_REPLACEMENT_2,
    Utf8Step,
    decodeUtf8Step,
    isValidUtf8,
    firstUtf8ErrorOffset,
    toUtf8Lossy,
    formatDebugLossy,
    cxxHashBytes,
    compareBytes,
} from "./lossy.cp";

export {
    Utf8Error,
    CxxStrResult,
    CxxString,
} from "./cxx_string.cp";

export {
    VectorElementKind,
    vectorElementCppName,
    CxxVectorIter,
    CxxVector,
} from "./cxx_vector.cp";

export {
    UniquePtrStats,
    uniquePtrStats,
    UniquePtr,
    SmartPtrTargetSpec,
} from "./unique_ptr.cp";

export {
    ControlBlock,
    SharedPtrArena,
    SharedPtr,
    WeakPtr,
} from "./shared_ptr.cp";

export {
    RustSlice,
    RustStr,
    RustString,
    RustVec,
    CxxFnSpec,
    AbiLayoutSpec,
    ABI_RUST_STR,
    ABI_RUST_STRING,
    ABI_RUST_SLICE,
    ABI_RUST_VEC,
} from "./rust_types.cp";

export {
    ExternTypeKind,
    CxxTypeId,
    ExternTypeEntry,
    OpaqueHandle,
    ExternTypeRegistry,
    LayoutAssertion,
    verifyExternTypeLayout,
} from "./extern_type.cp";

export {
    SYM_EXCEPTION,
    SYM_STRING_NEW,
    SYM_STRING_CLONE,
    SYM_STRING_FROM_UTF8,
    SYM_STRING_FROM_UTF16,
    SYM_STRING_FROM_UTF8_LOSSY,
    SYM_STRING_FROM_UTF16_LOSSY,
    SYM_STRING_DROP,
    SYM_STRING_PTR,
    SYM_STRING_LEN,
    SYM_STRING_CAPACITY,
    SYM_STRING_RESERVE_ADDITIONAL,
    SYM_STRING_RESERVE_TOTAL,
    SYM_STR_VALID,
    SYM_STR_FROM,
    SYM_STR_PTR,
    SYM_STR_LEN,
    SYM_SLICE_NEW,
    SYM_SLICE_PTR,
    SYM_SLICE_LEN,
    SYM_CXX_STRING_INIT,
    SYM_CXX_STRING_DESTROY,
    SYM_CXX_STRING_DATA,
    SYM_CXX_STRING_LENGTH,
    SYM_CXX_STRING_CLEAR,
    SYM_CXX_STRING_RESERVE_TOTAL,
    SYM_CXX_STRING_PUSH,
    SYM_ERROR,
    SymbolCategory,
    BridgeSymbol,
    standardRuntimeSymbols,
    symbolStrValid,
    decodeUtf16ToRustString,
    cxxStringToRustString,
    rustStrToCxxString,
    CxxBuildConfig,
} from "./symbols.cp";

export {
    BridgeLang,
    IncludeKind,
    BridgeInclude,
    BridgeField,
    SharedStructSpec,
    SharedEnumVariant,
    SharedEnumSpec,
    BridgeParam,
    BridgeFnSpec,
    BridgeExternType,
    BridgeValidationError,
    BridgeModule,
} from "./bridge_spec.cp";

export {
    CppCodeBuf,
    GeneratedBridgeCpp,
    generateBridgeCpp,
} from "./bridge_codegen.cp";

export {
    BridgeTypeCategory,
    TypeMapping,
    lookupBuiltinTypeMapping,
    cppToRustTypeName,
    isCxxPrimitive,
    requiresPinnedMut,
    ComputedStructLayout,
    computeSharedStructLayout,
    splitCppNamespace,
    isCppReservedKeyword,
    allPrimitiveTypeNames,
    verifyPrimitiveTypeMappings,
    canReturnByValue,
    builtinSizeBytes64,
    builtinAlignBytes64,
    TypeCheckIssue,
    CxxTypeChecker,
} from "./type_map.cp";

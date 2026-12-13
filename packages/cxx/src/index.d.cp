// Type definitions for CP

export class PtrLen {
    ptr_offset: usize,
    len: usize,
    fn empty(): PtrLen;
    fn create(offset: usize, len: usize): PtrLen;
    fn isNull(): bool;
}

export class CxxException {
    what_buf: []u8,
    code: i32,
    fn new(msg: string): CxxException;
    fn withCode(code: i32, msg: string): CxxException;
    fn empty(): CxxException;
    fn deinit(_: auto);
    fn what(): string;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clone(): CxxException;
    fn eq(other: CxxException): bool;
}

export class CxxResult {
    is_ok: bool,
    value: T?,
    err: CxxException,
    fn ok(val: T): CxxResult<T>;
    fn fromException(ex: CxxException): CxxResult<T>;
    fn errMsg(msg: string): CxxResult<T>;
    fn deinit(_: auto);
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(fallback: T): T;
    fn errorMessage(): string;
}

export class FfiExceptionSlot {
    has_exception: bool,
    message: string,
    symbol_name: string,
    fn ok(): FfiExceptionSlot;
    fn caught(symbol_name: string, message: string): FfiExceptionSlot;
    fn toException(): CxxException?;
}

export class UnwindGuard {
    label: string,
    disarmed: bool,
    unwind_detected: bool,
    fn arm(label: string): UnwindGuard;
    fn disarm(_: auto);
    fn checkUnwind(_: auto): bool;
    fn isArmed(): bool;
}

export fn preventUnwindI64(label: string, f: () => i64): i64;
export class Utf8Step {
    valid: bool,
    byte_len: usize,
    codepoint: u32,
}

export fn decodeUtf8Step(bytes: &[]u8, offset: usize): Utf8Step;
export fn isValidUtf8(bytes: &[]u8): bool;
export fn firstUtf8ErrorOffset(bytes: &[]u8): usize?;
export fn toUtf8Lossy(bytes: &[]u8): []u8;
export fn formatDebugLossy(bytes: &[]u8): []u8;
export fn cxxHashBytes(bytes: &[]u8): u64;
export fn compareBytes(a: &[]u8, b: &[]u8): i32;
export class Utf8Error {
    valid_up_to: usize,
    message: string,
}

export class CxxStrResult {
    ok: bool,
    text: string,
    err: Utf8Error,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class CxxString {
    data: []u8,
    fn new(): CxxString;
    fn fromStr(s: string): CxxString;
    fn fromBytes(bytes: &[]u8): CxxString;
    fn withCapacity(cap: usize): CxxString;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(): &[]u8;
    fn asBytesWithNul(): &[]u8;
    fn toStr(): CxxStrResult;
    fn isValidUtf8(): bool;
    fn toStringLossy(): []u8;
    fn toDebugString(): []u8;
    fn clear(_: auto);
    fn pushByte(_: auto, b: u8);
    fn pushBytes(_: auto, bytes: &[]u8);
    fn pushStr(_: auto, s: string);
    fn truncate(_: auto, new_len: usize);
    fn byteAt(idx: usize): u8?;
    fn clone(): CxxString;
    fn eq(other: CxxString): bool;
    fn eqStr(s: string): bool;
    fn cmp(other: CxxString): i32;
    fn hash(): u64;
}

export enum VectorElementKind {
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
    F32,
    F64,
    CxxString,
    ExternTrivial,
    ExternOpaque
}

export fn vectorElementCppName(kind: VectorElementKind): string;
export class CxxVectorIter {
    slice: &[]T,
    index: usize,
    fn fromSlice(slice: &[]T): CxxVectorIter<T>;
    fn next(_: auto): T?;
    fn remaining(): usize;
}

export class CxxVector {
    items: []T,
    fn new(): CxxVector<T>;
    fn withCapacity(cap: usize): CxxVector<T>;
    fn fromSlice(src: &[]T): CxxVector<T>;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): T?;
    fn getMut(_: auto, index: usize): (&mut T)?;
    fn set(_: auto, index: usize, value: T): bool;
    fn first(): T?;
    fn last(): T?;
    fn push(_: auto, value: T);
    fn pop(_: auto): T?;
    fn clear(_: auto);
    fn asSlice(): &[]T;
    fn iter(): CxxVectorIter<T>;
    fn reverse(_: auto);
    fn swapWith(_: auto, other: &mut CxxVector<T>);
}

export class UniquePtrStats {
    allocations: u64,
    releases: u64,
    resets: u64,
}

export fn uniquePtrStats(): UniquePtrStats;
export class UniquePtr {
    slot: T?,
    alloc_id: u64,
    fn nullPtr(): UniquePtr<T>;
    fn new(value: T): UniquePtr<T>;
    fn isNull(): bool;
    fn isNonNull(): bool;
    fn id(): u64;
    fn asRef(): T?;
    fn setValue(_: auto, value: T): bool;
    fn reset(_: auto);
    fn resetWith(_: auto, new_value: T);
    fn release(_: auto): T?;
    fn take(_: auto): T?;
    fn moveFrom(_: auto, other: &mut UniquePtr<T>);
    fn swapWith(_: auto, other: &mut UniquePtr<T>);
    fn unwrapOr(fallback: T): T;
}

export class SmartPtrTargetSpec {
    cpp_type_name: string,
    supports_unique_ptr: bool,
    supports_shared_ptr: bool,
    supports_weak_ptr: bool,
    is_opaque: bool,
    fn trivial(cpp_name: string): SmartPtrTargetSpec;
    fn opaqueTarget(cpp_name: string): SmartPtrTargetSpec;
}

export class ControlBlock {
    value: T?,
    strong_count: usize,
    weak_count: usize,
    alive: bool,
    fn create(val: T): ControlBlock<T>;
    fn isExpired(): bool;
}

export class SharedPtrArena {
    blocks: []ControlBlock<T>,
    total_created: usize,
    total_destroyed: usize,
    fn new(): SharedPtrArena<T>;
    fn deinit(_: auto);
    fn makeShared(_: auto, value: T): SharedPtr<T>;
    fn cloneShared(_: auto, ptr: SharedPtr<T>): SharedPtr<T>;
    fn dropShared(_: auto, ptr: &mut SharedPtr<T>);
    fn downgrade(_: auto, ptr: SharedPtr<T>): WeakPtr<T>;
    fn cloneWeak(_: auto, ptr: WeakPtr<T>): WeakPtr<T>;
    fn dropWeak(_: auto, ptr: &mut WeakPtr<T>);
    fn upgrade(_: auto, ptr: WeakPtr<T>): SharedPtr<T>;
    fn get(ptr: SharedPtr<T>): T?;
    fn set(_: auto, ptr: SharedPtr<T>, value: T): bool;
    fn strongCount(ptr: SharedPtr<T>): usize;
    fn weakCount(ptr: SharedPtr<T>): usize;
    fn isWeakExpired(ptr: WeakPtr<T>): bool;
    fn ptrEq(a: SharedPtr<T>, b: SharedPtr<T>): bool;
    fn liveObjects(): usize;
}

export class SharedPtr {
    block_id: usize,
    fn nullPtr(): SharedPtr<T>;
    fn isNull(): bool;
    fn isNonNull(): bool;
    fn id(): usize;
}

export class WeakPtr {
    block_id: usize,
    fn nullPtr(): WeakPtr<T>;
    fn isNull(): bool;
    fn id(): usize;
}

export class RustSlice {
    data: &[]T,
    fn empty(): RustSlice<T>;
    fn fromSlice(slice: &[]T): RustSlice<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): T?;
    fn subslice(start: usize, end: usize): RustSlice<T>;
    fn asSlice(): &[]T;
}

export class RustStr {
    data: string,
    fn empty(): RustStr;
    fn fromStr(s: string): RustStr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asStr(): string;
    fn asBytes(): &[]u8;
    fn isValidUtf8(): bool;
    fn hash(): u64;
    fn eq(other: RustStr): bool;
}

export class RustString {
    buf: []u8,
    fn new(): RustString;
    fn fromStr(s: string): RustString;
    fn fromLossyBytes(bytes: &[]u8): RustString;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn pushStr(_: auto, s: string);
    fn clear(_: auto);
    fn asStr(): string;
    fn toRustStr(): RustStr;
    fn hash(): u64;
}

export class RustVec {
    items: []T,
    fn new(): RustVec<T>;
    fn withCapacity(cap: usize): RustVec<T>;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, val: T);
    fn pop(_: auto): T?;
    fn get(index: usize): T?;
    fn clear(_: auto);
    fn asRustSlice(): RustSlice<T>;
}

export class CxxFnSpec {
    name: string,
    ret_type: string,
    arg_count: usize,
    is_noexcept: bool,
    fn create(name: string, ret_type: string, arg_count: usize, is_noexcept: bool): CxxFnSpec;
}

export class AbiLayoutSpec {
    symbol: string,
    size_bytes: usize,
    align_bytes: usize,
    is_repr_c: bool,
    fn create(symbol: string, size_bytes: usize, align_bytes: usize): AbiLayoutSpec;
    fn matches(expected_size: usize, expected_align: usize): bool;
}

export enum ExternTypeKind {
    Trivial,
    Opaque
}

export class CxxTypeId {
    qualified_name: string,
    hash_id: u64,
    fn of(qualified_name: string): CxxTypeId;
    fn eq(other: CxxTypeId): bool;
    fn hash(): u64;
}

export class ExternTypeEntry {
    type_id: CxxTypeId,
    kind: ExternTypeKind,
    size_bytes: usize,
    align_bytes: usize,
    is_send: bool,
    is_sync: bool,
    fn trivial(name: string, size_bytes: usize, align_bytes: usize): ExternTypeEntry;
    fn opaqueType(name: string): ExternTypeEntry;
    fn isTrivial(): bool;
    fn isOpaque(): bool;
    fn verifyTrivialLayout(expected_size: usize, expected_align: usize): bool;
}

export class OpaqueHandle {
    type_id: CxxTypeId,
    raw_address: usize,
    pinned: bool,
    fn create(cpp_type_name: string, raw_address: usize): OpaqueHandle;
    fn isNull(): bool;
    fn isPinned(): bool;
}

export class ExternTypeRegistry {
    entries: []ExternTypeEntry,
    fn new(): ExternTypeRegistry;
    fn deinit(_: auto);
    fn register(_: auto, entry: ExternTypeEntry): bool;
    fn findByName(name: string): ExternTypeEntry?;
    fn findById(id: CxxTypeId): ExternTypeEntry?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class LayoutAssertion {
    passed: bool,
    type_name: string,
    expected_size: usize,
    actual_size: usize,
    expected_align: usize,
    actual_align: usize,
}

export fn verifyExternTypeLayout(entry: ExternTypeEntry, expected_size: usize, expected_align: usize): LayoutAssertion;
export enum SymbolCategory {
    Exception,
    RustString,
    RustStr,
    RustSlice,
    RustVec,
    CxxString,
    CxxVector,
    SmartPtr
}

export class BridgeSymbol {
    name: string,
    category: SymbolCategory,
    c_signature: string,
    is_noexcept: bool,
    fn create(name: string, cat: SymbolCategory, sig: string, noexcept: bool): BridgeSymbol;
}

export fn standardRuntimeSymbols(): []BridgeSymbol;
export fn symbolStrValid(bytes: &[]u8): bool;
export fn decodeUtf16ToRustString(units: &[]u16, lossy: bool): RustString?;
export fn cxxStringToRustString(s: CxxString): RustString?;
export fn rustStrToCxxString(s: RustStr): CxxString;
export class CxxBuildConfig {
    cxx_standard: string,
    include_dir: string,
    cpp_source: string,
    version: string,
    fn defaultConfig(): CxxBuildConfig;
}

export enum BridgeLang {
    Rust,
    Cxx
}

export enum IncludeKind {
    Quoted,
    Bracketed
}

export class BridgeInclude {
    path: string,
    kind: IncludeKind,
    fn quoted(path: string): BridgeInclude;
    fn bracketed(path: string): BridgeInclude;
}

export class BridgeField {
    name: string,
    rust_type: string,
    cpp_type: string,
    fn create(name: string, rust_type: string, cpp_type: string): BridgeField;
}

export class SharedStructSpec {
    name: string,
    namespace: string,
    fields: []BridgeField,
    derive_clone: bool,
    derive_debug: bool,
    derive_partial_eq: bool,
    fn new(name: string, namespace: string): SharedStructSpec;
    fn deinit(_: auto);
    fn addField(_: auto, name: string, rust_type: string, cpp_type: string);
    fn fieldCount(): usize;
}

export class SharedEnumVariant {
    name: string,
    value: i64,
}

export class SharedEnumSpec {
    name: string,
    namespace: string,
    repr_cpp: string,
    repr_rust: string,
    variants: []SharedEnumVariant,
    fn new(name: string, namespace: string, repr_rust: string, repr_cpp: string): SharedEnumSpec;
    fn deinit(_: auto);
    fn addVariant(_: auto, name: string, value: i64);
    fn variantCount(): usize;
}

export class BridgeParam {
    name: string,
    rust_type: string,
    cpp_type: string,
}

export class BridgeFnSpec {
    lang: BridgeLang,
    name: string,
    namespace: string,
    receiver: string,
    params: []BridgeParam,
    ret_rust: string,
    ret_cpp: string,
    is_unsafe: bool,
    throws_exception: bool,
    fn new(lang: BridgeLang, name: string, ret_rust: string, ret_cpp: string): BridgeFnSpec;
    fn deinit(_: auto);
    fn addParam(_: auto, name: string, rust_type: string, cpp_type: string);
    fn isMethod(): bool;
}

export class BridgeExternType {
    lang: BridgeLang,
    name: string,
    namespace: string,
    kind: ExternTypeKind,
    type_id: CxxTypeId,
    fn create(lang: BridgeLang, name: string, namespace: string, kind: ExternTypeKind): BridgeExternType;
}

export class BridgeValidationError {
    code: string,
    message: string,
    symbol: string,
}

export class BridgeModule {
    module_name: string,
    namespace: string,
    includes: []BridgeInclude,
    shared_structs: []SharedStructSpec,
    shared_enums: []SharedEnumSpec,
    extern_types: []BridgeExternType,
    functions: []BridgeFnSpec,
    fn new(module_name: string, namespace: string): BridgeModule;
    fn deinit(_: auto);
    fn addInclude(_: auto, inc: BridgeInclude);
    fn addSharedStruct(_: auto, spec: SharedStructSpec);
    fn addSharedEnum(_: auto, spec: SharedEnumSpec);
    fn addExternType(_: auto, ty: BridgeExternType);
    fn addFunction(_: auto, func: BridgeFnSpec);
    fn validate(): []BridgeValidationError;
}

export class CppCodeBuf {
    bytes: []u8,
    fn new(): CppCodeBuf;
    fn deinit(_: auto);
    fn pushStr(_: auto, s: string);
    fn pushLine(_: auto, s: string);
    fn pushI64(_: auto, value: i64);
    fn asString(): string;
    fn len(): usize;
    fn contains(needle: string): bool;
}

export class GeneratedBridgeCpp {
    header: CppCodeBuf,
    source: CppCodeBuf,
    fn deinit(_: auto);
    fn headerText(): string;
    fn sourceText(): string;
}

export fn generateBridgeCpp(mod: BridgeModule): GeneratedBridgeCpp;
export enum BridgeTypeCategory {
    Primitive,
    StringLike,
    SliceLike,
    VectorLike,
    SmartPointer,
    SharedStruct,
    SharedEnum,
    OpaqueExtern,
    ResultWrapper,
    Unknown
}

export class TypeMapping {
    rust_name: string,
    cpp_name: string,
    category: BridgeTypeCategory,
    size_bytes_64: usize,
    align_bytes_64: usize,
    pass_by_value: bool,
    requires_pin_mut: bool,
}

export fn lookupBuiltinTypeMapping(rust_name: string): TypeMapping?;
export fn cppToRustTypeName(cpp_name: string): string?;
export fn isCxxPrimitive(rust_name: string): bool;
export fn requiresPinnedMut(rust_name: string): bool;
export class ComputedStructLayout {
    total_size: usize,
    max_align: usize,
    field_count: usize,
    all_fields_known: bool,
}

export fn computeSharedStructLayout(field_types: &[]string): ComputedStructLayout;
export fn splitCppNamespace(qualified: string): []string;
export fn isCppReservedKeyword(name: string): bool;
export fn allPrimitiveTypeNames(): [13]string;
export fn verifyPrimitiveTypeMappings(): bool;
export fn canReturnByValue(rust_name: string): bool;
export fn builtinSizeBytes64(rust_name: string): usize?;
export fn builtinAlignBytes64(rust_name: string): usize?;
export class TypeCheckIssue {
    code: string,
    symbol: string,
    reason: string,
}

export class CxxTypeChecker {
    issues: []TypeCheckIssue,
    checked_count: usize,
    fn new(): CxxTypeChecker;
    fn deinit(_: auto);
    fn isClean(): bool;
    fn issueCount(): usize;
    fn checkIdentifier(_: auto, ident: string): bool;
    fn checkByValueParam(_: auto, param_name: string, rust_type: string): bool;
    fn checkTypePair(_: auto, symbol: string, rust_type: string, cpp_type: string): bool;
    fn checkNamespace(_: auto, ns: string): bool;
    fn clear(_: auto);
}


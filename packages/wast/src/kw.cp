// WebAssembly WAT/WAST keyword registry, classification, and validation tables.
// Ported from crates.io/wast@264.0.0 src/lib.rs `kw` module.

const std = @import("std");

/// High-level grammatical category for a WAT/WAST keyword.
pub enum KeywordCategory {
    ModuleField,
    TypeKeyword,
    CoreInstruction,
    SimdInstruction,
    GcInstruction,
    AtomicInstruction,
    BulkMiscInstruction,
    ComponentKeyword,
    WastDirective,
    Modifier,
    Unknown,
}

/// Canonical keyword string constants matching upstream `wast::kw`.
pub const KW_MODULE: []const u8 = "module";
pub const KW_COMPONENT: []const u8 = "component";
pub const KW_CORE: []const u8 = "core";
pub const KW_TYPE: []const u8 = "type";
pub const KW_REC: []const u8 = "rec";
pub const KW_SUB: []const u8 = "sub";
pub const KW_FINAL: []const u8 = "final";
pub const KW_FUNC: []const u8 = "func";
pub const KW_PARAM: []const u8 = "param";
pub const KW_RESULT: []const u8 = "result";
pub const KW_LOCAL: []const u8 = "local";
pub const KW_IMPORT: []const u8 = "import";
pub const KW_EXPORT: []const u8 = "export";
pub const KW_TABLE: []const u8 = "table";
pub const KW_MEMORY: []const u8 = "memory";
pub const KW_GLOBAL: []const u8 = "global";
pub const KW_START: []const u8 = "start";
pub const KW_ELEM: []const u8 = "elem";
pub const KW_DATA: []const u8 = "data";
pub const KW_TAG: []const u8 = "tag";
pub const KW_OFFSET: []const u8 = "offset";
pub const KW_ITEM: []const u8 = "item";
pub const KW_DECLARE: []const u8 = "declare";
pub const KW_MUT: []const u8 = "mut";
pub const KW_SHARED: []const u8 = "shared";
pub const KW_PAGESIZE: []const u8 = "pagesize";
pub const KW_BINARY: []const u8 = "binary";
pub const KW_QUOTE: []const u8 = "quote";
pub const KW_DEFINITION: []const u8 = "definition";
pub const KW_INSTANCE: []const u8 = "instance";
pub const KW_INSTANTIATE: []const u8 = "instantiate";
pub const KW_WITH: []const u8 = "with";
pub const KW_ALIAS: []const u8 = "alias";
pub const KW_OUTER: []const u8 = "outer";
pub const KW_CANON: []const u8 = "canon";
pub const KW_LIFT: []const u8 = "lift";
pub const KW_LOWER: []const u8 = "lower";
pub const KW_RESOURCE: []const u8 = "resource";
pub const KW_REP: []const u8 = "rep";
pub const KW_DTOR: []const u8 = "dtor";
pub const KW_RECORD: []const u8 = "record";
pub const KW_FIELD: []const u8 = "field";
pub const KW_VARIANT: []const u8 = "variant";
pub const KW_CASE: []const u8 = "case";
pub const KW_REFINES: []const u8 = "refines";
pub const KW_LIST: []const u8 = "list";
pub const KW_TUPLE: []const u8 = "tuple";
pub const KW_FLAGS: []const u8 = "flags";
pub const KW_ENUM: []const u8 = "enum";
pub const KW_OPTION: []const u8 = "option";
pub const KW_OWN: []const u8 = "own";
pub const KW_BORROW: []const u8 = "borrow";
pub const KW_FUTURE: []const u8 = "future";
pub const KW_STREAM: []const u8 = "stream";
pub const KW_ERROR: []const u8 = "error";
pub const KW_VALUE: []const u8 = "value";
pub const KW_EQ: []const u8 = "eq";
pub const KW_ASYNC: []const u8 = "async";
pub const KW_REALLOC: []const u8 = "realloc";
pub const KW_POST_RETURN: []const u8 = "post-return";
pub const KW_CALLBACK: []const u8 = "callback";
pub const KW_CORE_TYPE: []const u8 = "core-type";
pub const KW_GC: []const u8 = "gc";
pub const KW_STRUCT: []const u8 = "struct";
pub const KW_ARRAY: []const u8 = "array";
pub const KW_CONT: []const u8 = "cont";
pub const KW_REF: []const u8 = "ref";
pub const KW_NULL: []const u8 = "null";
pub const KW_EXACT: []const u8 = "exact";
pub const KW_THEN: []const u8 = "then";
pub const KW_ELSE: []const u8 = "else";
pub const KW_END: []const u8 = "end";
pub const KW_CATCH: []const u8 = "catch";
pub const KW_CATCH_REF: []const u8 = "catch_ref";
pub const KW_CATCH_ALL: []const u8 = "catch_all";
pub const KW_CATCH_ALL_REF: []const u8 = "catch_all_ref";
pub const KW_REGISTER: []const u8 = "register";
pub const KW_INVOKE: []const u8 = "invoke";
pub const KW_GET: []const u8 = "get";
pub const KW_THREAD: []const u8 = "thread";
pub const KW_WAIT: []const u8 = "wait";
pub const KW_ASSERT_RETURN: []const u8 = "assert_return";
pub const KW_ASSERT_TRAP: []const u8 = "assert_trap";
pub const KW_ASSERT_EXHAUSTION: []const u8 = "assert_exhaustion";
pub const KW_ASSERT_MALFORMED: []const u8 = "assert_malformed";
pub const KW_ASSERT_INVALID: []const u8 = "assert_invalid";
pub const KW_ASSERT_UNLINKABLE: []const u8 = "assert_unlinkable";
pub const KW_ASSERT_EXCEPTION: []const u8 = "assert_exception";
pub const KW_BEFORE: []const u8 = "before";
pub const KW_AFTER: []const u8 = "after";
pub const KW_FIRST: []const u8 = "first";
pub const KW_LAST: []const u8 = "last";

/// Returns true if `kw` is a Core WebAssembly module-level field keyword.
pub fn isModuleFieldKeyword(kw: []const u8): bool {
    return std.mem.eql(u8, kw, KW_TYPE)
        || std.mem.eql(u8, kw, KW_REC)
        || std.mem.eql(u8, kw, KW_IMPORT)
        || std.mem.eql(u8, kw, KW_FUNC)
        || std.mem.eql(u8, kw, KW_TABLE)
        || std.mem.eql(u8, kw, KW_MEMORY)
        || std.mem.eql(u8, kw, KW_GLOBAL)
        || std.mem.eql(u8, kw, KW_EXPORT)
        || std.mem.eql(u8, kw, KW_START)
        || std.mem.eql(u8, kw, KW_ELEM)
        || std.mem.eql(u8, kw, KW_DATA)
        || std.mem.eql(u8, kw, KW_TAG);
}

/// Returns true if `kw` is a Core WebAssembly value/reference/heap type keyword.
pub fn isCoreTypeKeyword(kw: []const u8): bool {
    return std.mem.eql(u8, kw, "i32")
        || std.mem.eql(u8, kw, "i64")
        || std.mem.eql(u8, kw, "f32")
        || std.mem.eql(u8, kw, "f64")
        || std.mem.eql(u8, kw, "v128")
        || std.mem.eql(u8, kw, "i8")
        || std.mem.eql(u8, kw, "i16")
        || std.mem.eql(u8, kw, "funcref")
        || std.mem.eql(u8, kw, "externref")
        || std.mem.eql(u8, kw, "anyref")
        || std.mem.eql(u8, kw, "eqref")
        || std.mem.eql(u8, kw, "i31ref")
        || std.mem.eql(u8, kw, "structref")
        || std.mem.eql(u8, kw, "arrayref")
        || std.mem.eql(u8, kw, "exnref")
        || std.mem.eql(u8, kw, "nullref")
        || std.mem.eql(u8, kw, "nullfuncref")
        || std.mem.eql(u8, kw, "nullexternref")
        || std.mem.eql(u8, kw, "nullexnref")
        || std.mem.eql(u8, kw, "contref")
        || std.mem.eql(u8, kw, "nullcontref")
        || std.mem.eql(u8, kw, "ref")
        || std.mem.eql(u8, kw, "any")
        || std.mem.eql(u8, kw, "eq")
        || std.mem.eql(u8, kw, "i31")
        || std.mem.eql(u8, kw, "struct")
        || std.mem.eql(u8, kw, "array")
        || std.mem.eql(u8, kw, "extern")
        || std.mem.eql(u8, kw, "nofunc")
        || std.mem.eql(u8, kw, "noextern")
        || std.mem.eql(u8, kw, "none")
        || std.mem.eql(u8, kw, "exn")
        || std.mem.eql(u8, kw, "noexn")
        || std.mem.eql(u8, kw, "cont")
        || std.mem.eql(u8, kw, "nocont");
}

/// Returns true if `kw` is a Component Model specific keyword.
pub fn isComponentKeyword(kw: []const u8): bool {
    return std.mem.eql(u8, kw, KW_COMPONENT)
        || std.mem.eql(u8, kw, KW_CORE)
        || std.mem.eql(u8, kw, KW_INSTANCE)
        || std.mem.eql(u8, kw, KW_INSTANTIATE)
        || std.mem.eql(u8, kw, KW_WITH)
        || std.mem.eql(u8, kw, KW_ALIAS)
        || std.mem.eql(u8, kw, KW_OUTER)
        || std.mem.eql(u8, kw, KW_CANON)
        || std.mem.eql(u8, kw, KW_LIFT)
        || std.mem.eql(u8, kw, KW_LOWER)
        || std.mem.eql(u8, kw, KW_RESOURCE)
        || std.mem.eql(u8, kw, KW_RECORD)
        || std.mem.eql(u8, kw, KW_VARIANT)
        || std.mem.eql(u8, kw, KW_LIST)
        || std.mem.eql(u8, kw, KW_TUPLE)
        || std.mem.eql(u8, kw, KW_FLAGS)
        || std.mem.eql(u8, kw, KW_ENUM)
        || std.mem.eql(u8, kw, KW_OPTION)
        || std.mem.eql(u8, kw, KW_OWN)
        || std.mem.eql(u8, kw, KW_BORROW)
        || std.mem.eql(u8, kw, KW_FUTURE)
        || std.mem.eql(u8, kw, KW_STREAM)
        || std.mem.eql(u8, kw, KW_VALUE)
        || std.mem.eql(u8, kw, "bool")
        || std.mem.eql(u8, kw, "s8")
        || std.mem.eql(u8, kw, "u8")
        || std.mem.eql(u8, kw, "s16")
        || std.mem.eql(u8, kw, "u16")
        || std.mem.eql(u8, kw, "s32")
        || std.mem.eql(u8, kw, "u32")
        || std.mem.eql(u8, kw, "s64")
        || std.mem.eql(u8, kw, "u64")
        || std.mem.eql(u8, kw, "char")
        || std.mem.eql(u8, kw, "string")
        || std.mem.eql(u8, kw, "error-context");
}

/// Returns true if `kw` is a WAST spec test script directive keyword.
pub fn isWastDirectiveKeyword(kw: []const u8): bool {
    return std.mem.eql(u8, kw, KW_ASSERT_RETURN)
        || std.mem.eql(u8, kw, KW_ASSERT_TRAP)
        || std.mem.eql(u8, kw, KW_ASSERT_EXHAUSTION)
        || std.mem.eql(u8, kw, KW_ASSERT_MALFORMED)
        || std.mem.eql(u8, kw, KW_ASSERT_INVALID)
        || std.mem.eql(u8, kw, KW_ASSERT_UNLINKABLE)
        || std.mem.eql(u8, kw, KW_ASSERT_EXCEPTION)
        || std.mem.eql(u8, kw, KW_REGISTER)
        || std.mem.eql(u8, kw, KW_INVOKE)
        || std.mem.eql(u8, kw, KW_GET)
        || std.mem.eql(u8, kw, KW_THREAD)
        || std.mem.eql(u8, kw, KW_WAIT);
}

/// Returns true if `kw` is a SIMD (`v128`/`i8x16`/`i16x8`/`i32x4`/`i64x2`/`f32x4`/`f64x2`) instruction prefix.
pub fn isSimdKeywordPrefix(kw: []const u8): bool {
    return std.mem.startsWith(u8, kw, "v128.")
        || std.mem.startsWith(u8, kw, "i8x16.")
        || std.mem.startsWith(u8, kw, "i16x8.")
        || std.mem.startsWith(u8, kw, "i32x4.")
        || std.mem.startsWith(u8, kw, "i64x2.")
        || std.mem.startsWith(u8, kw, "f32x4.")
        || std.mem.startsWith(u8, kw, "f64x2.");
}

/// Returns true if `kw` is a GC instruction prefix.
pub fn isGcKeywordPrefix(kw: []const u8): bool {
    return std.mem.startsWith(u8, kw, "struct.")
        || std.mem.startsWith(u8, kw, "array.")
        || std.mem.startsWith(u8, kw, "i31.")
        || std.mem.startsWith(u8, kw, "any.")
        || std.mem.startsWith(u8, kw, "extern.")
        || std.mem.eql(u8, kw, "ref.test")
        || std.mem.eql(u8, kw, "ref.cast")
        || std.mem.eql(u8, kw, "ref.i31")
        || std.mem.eql(u8, kw, "br_on_cast")
        || std.mem.eql(u8, kw, "br_on_cast_fail");
}

/// Returns true if `kw` is an Atomics/Threads instruction.
pub fn isAtomicKeyword(kw: []const u8): bool {
    return std.mem.indexOf(u8, kw, ".atomic.") != null
        || std.mem.eql(u8, kw, "atomic.fence");
}

/// Classifies any WAT/WAST keyword into its `KeywordCategory`.
pub fn classifyKeyword(kw: []const u8): KeywordCategory {
    if (isWastDirectiveKeyword(kw)) return KeywordCategory.WastDirective;
    if (isModuleFieldKeyword(kw)) return KeywordCategory.ModuleField;
    if (isSimdKeywordPrefix(kw)) return KeywordCategory.SimdInstruction;
    if (isGcKeywordPrefix(kw)) return KeywordCategory.GcInstruction;
    if (isAtomicKeyword(kw)) return KeywordCategory.AtomicInstruction;
    if (isCoreTypeKeyword(kw)) return KeywordCategory.TypeKeyword;
    if (isComponentKeyword(kw)) return KeywordCategory.ComponentKeyword;
    if (std.mem.eql(u8, kw, KW_MUT)
        || std.mem.eql(u8, kw, KW_SHARED)
        || std.mem.eql(u8, kw, KW_FINAL)
        || std.mem.eql(u8, kw, KW_SUB)
        || std.mem.eql(u8, kw, KW_DECLARE)
        || std.mem.eql(u8, kw, KW_BINARY)
        || std.mem.eql(u8, kw, KW_QUOTE)
        || std.mem.eql(u8, kw, KW_THEN)
        || std.mem.eql(u8, kw, KW_ELSE)
        || std.mem.eql(u8, kw, KW_END)
        || std.mem.eql(u8, kw, KW_BEFORE)
        || std.mem.eql(u8, kw, KW_AFTER))
    {
        return KeywordCategory.Modifier;
    }
    if (std.mem.startsWith(u8, kw, "i32.")
        || std.mem.startsWith(u8, kw, "i64.")
        || std.mem.startsWith(u8, kw, "f32.")
        || std.mem.startsWith(u8, kw, "f64.")
        || std.mem.startsWith(u8, kw, "local.")
        || std.mem.startsWith(u8, kw, "global.")
        || std.mem.startsWith(u8, kw, "table.")
        || std.mem.startsWith(u8, kw, "memory.")
        || std.mem.startsWith(u8, kw, "ref.")
        || std.mem.startsWith(u8, kw, "br")
        || std.mem.startsWith(u8, kw, "call")
        || std.mem.startsWith(u8, kw, "return")
        || std.mem.eql(u8, kw, "block")
        || std.mem.eql(u8, kw, "loop")
        || std.mem.eql(u8, kw, "if")
        || std.mem.eql(u8, kw, "nop")
        || std.mem.eql(u8, kw, "unreachable")
        || std.mem.eql(u8, kw, "drop")
        || std.mem.eql(u8, kw, "select")
        || std.mem.eql(u8, kw, "try_table")
        || std.mem.eql(u8, kw, "throw")
        || std.mem.eql(u8, kw, "throw_ref"))
    {
        return KeywordCategory.CoreInstruction;
    }
    return KeywordCategory.Unknown;
}

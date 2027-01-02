// Core WebAssembly type definitions, GC types, TypeUse, Limits, BlockType, and parsers.
// Ported from crates.io/wast@264.0.0 src/core/types.rs.

import { Span } from "../error.cp";
import { Id, Index, NameAnnotation } from "../token.cp";
import { Parser } from "../parser.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Abstract or concrete heap type discriminant (Reference Types + GC + Exceptions + Stack Switching).
pub enum HeapTypeKind {
    Func,
    Extern,
    Any,
    Eq,
    I31,
    Struct,
    Array,
    NoFunc,
    NoExtern,
    None,
    Exn,
    NoExn,
    Cont,
    NoCont,
    Concrete,
    Exact,
}

/// WebAssembly heap type (abstract or concrete type index).
pub struct HeapType {
    pub kind: HeapTypeKind,
    pub shared: bool,
    pub index: Index,

    pub static fn abstract(kind: HeapTypeKind): HeapType {
        return HeapType {
            kind: kind,
            shared: false,
            index: Index.fromNum(0, Span.zero()),
        };
    }

    pub static fn concrete(index: Index): HeapType {
        return HeapType {
            kind: HeapTypeKind.Concrete,
            shared: false,
            index: index,
        };
    }

    pub static fn exact(index: Index): HeapType {
        return HeapType {
            kind: HeapTypeKind.Exact,
            shared: false,
            index: index,
        };
    }

    /// Returns the abstract heap type binary byte encoding (negative 7-bit SLEB128).
    pub fn abstractByte(): u8 {
        return switch (_.kind) {
            HeapTypeKind.Func => 0x70,
            HeapTypeKind.Extern => 0x6F,
            HeapTypeKind.Any => 0x6E,
            HeapTypeKind.Eq => 0x6D,
            HeapTypeKind.I31 => 0x6C,
            HeapTypeKind.Struct => 0x6B,
            HeapTypeKind.Array => 0x6A,
            HeapTypeKind.NoFunc => 0x73,
            HeapTypeKind.NoExtern => 0x72,
            HeapTypeKind.None => 0x71,
            HeapTypeKind.Exn => 0x69,
            HeapTypeKind.NoExn => 0x74,
            HeapTypeKind.Cont => 0x68,
            HeapTypeKind.NoCont => 0x75,
            else => 0x70,
        };
    }

    pub fn eql(other: HeapType): bool {
        if (_.kind != other.kind || _.shared != other.shared) return false;
        if (_.kind == HeapTypeKind.Concrete || _.kind == HeapTypeKind.Exact) {
            return _.index.kind == other.index.kind && _.index.num == other.index.num;
        }
        return true;
    }
}

/// WebAssembly reference type `(ref [null] heaptype)`.
pub struct RefType {
    pub nullable: bool,
    pub heap: HeapType,

    pub static fn funcref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Func) };
    }

    pub static fn externref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Extern) };
    }

    pub static fn anyref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Any) };
    }

    pub static fn eqref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Eq) };
    }

    pub static fn i31ref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.I31) };
    }

    pub static fn structref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Struct) };
    }

    pub static fn arrayref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Array) };
    }

    pub static fn exnref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Exn) };
    }

    pub static fn nullref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.None) };
    }

    pub static fn nullfuncref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.NoFunc) };
    }

    pub static fn nullexternref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.NoExtern) };
    }

    pub static fn nullexnref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.NoExn) };
    }

    pub static fn contref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.Cont) };
    }

    pub static fn nullcontref(): RefType {
        return RefType { nullable: true, heap: HeapType.abstract(HeapTypeKind.NoCont) };
    }

    pub fn eql(other: RefType): bool {
        return _.nullable == other.nullable && _.heap.eql(other.heap);
    }
}

/// Core WebAssembly value type discriminant.
pub enum ValTypeKind {
    I32,
    I64,
    F32,
    F64,
    V128,
    Ref,
}

/// Core WebAssembly value type.
pub struct ValType {
    pub kind: ValTypeKind,
    pub ref_type: RefType,

    pub static fn tI32(): ValType {
        return ValType { kind: ValTypeKind.I32, ref_type: RefType.funcref() };
    }

    pub static fn tI64(): ValType {
        return ValType { kind: ValTypeKind.I64, ref_type: RefType.funcref() };
    }

    pub static fn tF32(): ValType {
        return ValType { kind: ValTypeKind.F32, ref_type: RefType.funcref() };
    }

    pub static fn tF64(): ValType {
        return ValType { kind: ValTypeKind.F64, ref_type: RefType.funcref() };
    }

    pub static fn tV128(): ValType {
        return ValType { kind: ValTypeKind.V128, ref_type: RefType.funcref() };
    }

    pub static fn fromRef(rt: RefType): ValType {
        return ValType { kind: ValTypeKind.Ref, ref_type: rt };
    }

    pub fn eql(other: ValType): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == ValTypeKind.Ref) {
            return _.ref_type.eql(other.ref_type);
        }
        return true;
    }
}

/// Packed or value storage type for GC struct fields and array elements.
pub enum StorageTypeKind {
    I8,
    I16,
    Val,
}

/// Storage type for GC struct/array fields.
pub struct StorageType {
    pub kind: StorageTypeKind,
    pub val: ValType,

    pub static fn tI8(): StorageType {
        return StorageType { kind: StorageTypeKind.I8, val: ValType.tI32() };
    }

    pub static fn tI16(): StorageType {
        return StorageType { kind: StorageTypeKind.I16, val: ValType.tI32() };
    }

    pub static fn fromVal(vt: ValType): StorageType {
        return StorageType { kind: StorageTypeKind.Val, val: vt };
    }

    pub fn eql(other: StorageType): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == StorageTypeKind.Val) return _.val.eql(other.val);
        return true;
    }
}

/// Field type (mutability + storage type) used in GC structs and arrays.
pub struct FieldType {
    pub id: Id?,
    pub mutable: bool,
    pub storage: StorageType,

    pub static fn init(id: Id?, mutable: bool, storage: StorageType): FieldType {
        return FieldType {
            id: id,
            mutable: mutable,
            storage: storage,
        };
    }
}

/// Named or unnamed function parameter.
pub struct Param {
    pub id: Id?,
    pub name: NameAnnotation?,
    pub val_type: ValType,
}

/// Core WebAssembly function type `(func (param ...) (result ...))`.
pub struct FuncType {
    pub params: ManagedVec<Param>,
    pub results: ManagedVec<ValType>,

    pub static fn init(): FuncType {
        return FuncType {
            params: ManagedVec<Param>.init(std.heap.page_allocator),
            results: ManagedVec<ValType>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.params.deinit();
        _.results.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): FuncType! {
        let out = FuncType.init();
        out.params.alloc = alloc;
        out.results.alloc = alloc;
        errdefer out.deinit(alloc);
        try out.params.appendSlice(_.params.items);
        try out.results.appendSlice(_.results.items);
        return out;
    }

    /// Structural signature equality (ignoring parameter names).
    pub fn sigEql(other: *const FuncType): bool {
        if (_.params.items.len != other.params.items.len) return false;
        if (_.results.items.len != other.results.items.len) return false;
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (!_.params.items[i].val_type.eql(other.params.items[i].val_type)) return false;
            i += 1;
        }
        let j: usize = 0;
        while (j < _.results.items.len) {
            if (!_.results.items[j].eql(other.results.items[j])) return false;
            j += 1;
        }
        return true;
    }
}

/// GC struct type `(struct (field ...)*)`.
pub struct StructType {
    pub fields: ManagedVec<FieldType>,

    pub static fn init(): StructType {
        return StructType {
            fields: ManagedVec<FieldType>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
    }
}

/// GC array type `(array fieldtype)`.
pub struct ArrayType {
    pub field: FieldType,
}

/// Stack switching continuation type `(cont $func_type)`.
pub struct ContType {
    pub func_type: Index,
}

/// Composite type discriminant inside a `SubType`.
pub enum CompositeTypeKind {
    Func,
    Struct,
    Array,
    Cont,
}

/// Composite type inside a WebAssembly GC `SubType`.
pub struct CompositeType {
    pub kind: CompositeTypeKind,
    pub shared: bool,
    pub descriptor: Index?,
    pub describes: Index?,
    pub func: FuncType,
    pub struct_ty: StructType,
    pub array_ty: ArrayType,
    pub cont_ty: ContType,

    pub static fn fromFunc(ft: FuncType): CompositeType {
        return CompositeType {
            kind: CompositeTypeKind.Func,
            shared: false,
            descriptor: null,
            describes: null,
            func: ft,
            struct_ty: StructType.init(),
            array_ty: ArrayType { field: FieldType.init(null, false, StorageType.tI8()) },
            cont_ty: ContType { func_type: Index.fromNum(0, Span.zero()) },
        };
    }

    pub static fn fromStruct(st: StructType): CompositeType {
        return CompositeType {
            kind: CompositeTypeKind.Struct,
            shared: false,
            descriptor: null,
            describes: null,
            func: FuncType.init(),
            struct_ty: st,
            array_ty: ArrayType { field: FieldType.init(null, false, StorageType.tI8()) },
            cont_ty: ContType { func_type: Index.fromNum(0, Span.zero()) },
        };
    }

    pub static fn fromArray(at: ArrayType): CompositeType {
        return CompositeType {
            kind: CompositeTypeKind.Array,
            shared: false,
            descriptor: null,
            describes: null,
            func: FuncType.init(),
            struct_ty: StructType.init(),
            array_ty: at,
            cont_ty: ContType { func_type: Index.fromNum(0, Span.zero()) },
        };
    }

    pub static fn fromCont(ct: ContType): CompositeType {
        return CompositeType {
            kind: CompositeTypeKind.Cont,
            shared: false,
            descriptor: null,
            describes: null,
            func: FuncType.init(),
            struct_ty: StructType.init(),
            array_ty: ArrayType { field: FieldType.init(null, false, StorageType.tI8()) },
            cont_ty: ct,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.func.deinit(alloc);
        _.struct_ty.deinit(alloc);
    }
}

/// WebAssembly GC `SubType` (`(sub [final] [$super] composite_type)`).
pub struct SubType {
    pub is_final: bool,
    pub super_type: Index?,
    pub composite: CompositeType,

    pub static fn finalComposite(comp: CompositeType): SubType {
        return SubType {
            is_final: true,
            super_type: null,
            composite: comp,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.composite.deinit(alloc);
    }
}

/// A single `(type $id ...)` definition in a module.
pub struct TypeDef {
    pub span: Span,
    pub id: Id?,
    pub name: NameAnnotation?,
    pub sub_type: SubType,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sub_type.deinit(alloc);
    }
}

/// A recursive type group `(rec (type ...) (type ...) ...)`.
pub struct RecGroup {
    pub span: Span,
    pub types: ManagedVec<TypeDef>,

    pub static fn init(span: Span): RecGroup {
        return RecGroup {
            span: span,
            types: ManagedVec<TypeDef>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.types.items.len) {
            _.types.items[i].deinit(alloc);
            i += 1;
        }
        _.types.deinit();
    }
}

/// A `(type $idx) (param ...) (result ...)` type reference used on funcs, blocks, call_indirect, tags.
pub struct TypeUse {
    pub index: Index?,
    pub inline_ty: FuncType?,

    pub static fn empty(): TypeUse {
        return TypeUse {
            index: null,
            inline_ty: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.inline_ty != null) {
            _.inline_ty.?.deinit(alloc);
            _.inline_ty = null;
        }
    }
}

/// Block type for `block`, `loop`, `if`, `try_table`.
pub struct BlockType {
    pub label: Id?,
    pub label_name: NameAnnotation?,
    pub ty: TypeUse,

    pub static fn empty(): BlockType {
        return BlockType {
            label: null,
            label_name: null,
            ty: TypeUse.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ty.deinit(alloc);
    }
}

/// Limits for tables and memories (supports 32-bit, 64-bit, shared, and custom page size).
pub struct Limits {
    pub is_64: bool,
    pub shared: bool,
    pub min: u64,
    pub max: u64?,
    pub page_size_log2: u32?,

    pub static fn init(min: u64, max: u64?): Limits {
        return Limits {
            is_64: false,
            shared: false,
            min: min,
            max: max,
            page_size_log2: null,
        };
    }
}

/// Table type: `limits reftype`.
pub struct TableType {
    pub limits: Limits,
    pub elem: RefType,
}

/// Memory type: `limits` (with memory64, shared, and custom page size flags).
pub struct MemoryType {
    pub limits: Limits,
}

/// Global type: `valtype` or `(mut valtype)` or `(shared ...)`.
pub struct GlobalType {
    pub ty: ValType,
    pub mutable: bool,
    pub shared: bool,
}

/// Tag type (exception handling): `(param ...)`.
pub struct TagType {
    pub ty: TypeUse,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ty.deinit(alloc);
    }
}

// ============================================================================
// Core Type Parsers
// ============================================================================

/// Returns true if the parser is currently positioned at a `ValType`.
pub fn peekValType(p: *Parser): bool {
    if (kw := p.peekAnyKeyword()) {
        if (std.mem.eql(u8, kw, "i32")
            || std.mem.eql(u8, kw, "i64")
            || std.mem.eql(u8, kw, "f32")
            || std.mem.eql(u8, kw, "f64")
            || std.mem.eql(u8, kw, "v128")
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
            || std.mem.eql(u8, kw, "nullcontref"))
        {
            return true;
        }
    }
    if (p.peek2Keyword("ref")) return true;
    return false;
}

/// Parses a `HeapType` (abstract keyword, `(shared ...)`, `(exact $idx)`, or concrete `$idx`).
pub fn parseHeapType(p: *Parser): HeapType! {
    if (p.peek2Keyword("shared")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("shared");
        let ht = try parseHeapType(&sub);
        try sub.expectEmpty();
        ht.shared = true;
        return ht;
    }
    if (p.peek2Keyword("exact")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("exact");
        const idx = try sub.parseIndex();
        try sub.expectEmpty();
        return HeapType.exact(idx);
    }
    if (p.peekIndex()) {
        const idx = try p.parseIndex();
        return HeapType.concrete(idx);
    }
    const kw = try p.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "func")) return HeapType.abstract(HeapTypeKind.Func);
    if (std.mem.eql(u8, kw, "extern")) return HeapType.abstract(HeapTypeKind.Extern);
    if (std.mem.eql(u8, kw, "any")) return HeapType.abstract(HeapTypeKind.Any);
    if (std.mem.eql(u8, kw, "eq")) return HeapType.abstract(HeapTypeKind.Eq);
    if (std.mem.eql(u8, kw, "i31")) return HeapType.abstract(HeapTypeKind.I31);
    if (std.mem.eql(u8, kw, "struct")) return HeapType.abstract(HeapTypeKind.Struct);
    if (std.mem.eql(u8, kw, "array")) return HeapType.abstract(HeapTypeKind.Array);
    if (std.mem.eql(u8, kw, "nofunc")) return HeapType.abstract(HeapTypeKind.NoFunc);
    if (std.mem.eql(u8, kw, "noextern")) return HeapType.abstract(HeapTypeKind.NoExtern);
    if (std.mem.eql(u8, kw, "none")) return HeapType.abstract(HeapTypeKind.None);
    if (std.mem.eql(u8, kw, "exn")) return HeapType.abstract(HeapTypeKind.Exn);
    if (std.mem.eql(u8, kw, "noexn")) return HeapType.abstract(HeapTypeKind.NoExn);
    if (std.mem.eql(u8, kw, "cont")) return HeapType.abstract(HeapTypeKind.Cont);
    if (std.mem.eql(u8, kw, "nocont")) return HeapType.abstract(HeapTypeKind.NoCont);
    p.fail("expected heap type");
    return error.UnexpectedToken;
}

/// Parses a `RefType` (shorthand keyword like `funcref` or `(ref [null] heaptype)`).
pub fn parseRefType(p: *Parser): RefType! {
    if (p.peek2Keyword("ref")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("ref");
        const nullable = sub.tryParseKeyword("null");
        const ht = try parseHeapType(&sub);
        try sub.expectEmpty();
        return RefType { nullable: nullable, heap: ht };
    }
    const kw = try p.parseAnyKeyword();
    if (std.mem.eql(u8, kw, "funcref")) return RefType.funcref();
    if (std.mem.eql(u8, kw, "externref")) return RefType.externref();
    if (std.mem.eql(u8, kw, "anyref")) return RefType.anyref();
    if (std.mem.eql(u8, kw, "eqref")) return RefType.eqref();
    if (std.mem.eql(u8, kw, "i31ref")) return RefType.i31ref();
    if (std.mem.eql(u8, kw, "structref")) return RefType.structref();
    if (std.mem.eql(u8, kw, "arrayref")) return RefType.arrayref();
    if (std.mem.eql(u8, kw, "exnref")) return RefType.exnref();
    if (std.mem.eql(u8, kw, "nullref")) return RefType.nullref();
    if (std.mem.eql(u8, kw, "nullfuncref")) return RefType.nullfuncref();
    if (std.mem.eql(u8, kw, "nullexternref")) return RefType.nullexternref();
    if (std.mem.eql(u8, kw, "nullexnref")) return RefType.nullexnref();
    if (std.mem.eql(u8, kw, "contref")) return RefType.contref();
    if (std.mem.eql(u8, kw, "nullcontref")) return RefType.nullcontref();
    p.fail("expected reference type");
    return error.UnexpectedToken;
}

/// Parses a `ValType` (`i32`, `i64`, `f32`, `f64`, `v128`, or reference type).
pub fn parseValType(p: *Parser): ValType! {
    if (p.peek2Keyword("ref")) {
        const rt = try parseRefType(p);
        return ValType.fromRef(rt);
    }
    if (p.tryParseKeyword("i32")) return ValType.tI32();
    if (p.tryParseKeyword("i64")) return ValType.tI64();
    if (p.tryParseKeyword("f32")) return ValType.tF32();
    if (p.tryParseKeyword("f64")) return ValType.tF64();
    if (p.tryParseKeyword("v128")) return ValType.tV128();
    const rt = try parseRefType(p);
    return ValType.fromRef(rt);
}

/// Parses a `StorageType` (`i8`, `i16`, or `ValType`).
pub fn parseStorageType(p: *Parser): StorageType! {
    if (p.tryParseKeyword("i8")) return StorageType.tI8();
    if (p.tryParseKeyword("i16")) return StorageType.tI16();
    const vt = try parseValType(p);
    return StorageType.fromVal(vt);
}

/// Parses a `FieldType` (either `(mut storagetype)` or `storagetype`).
pub fn parseFieldTypeBody(p: *Parser, id: Id?): FieldType! {
    if (p.peek2Keyword("mut")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("mut");
        const st = try parseStorageType(&sub);
        try sub.expectEmpty();
        return FieldType.init(id, true, st);
    }
    const st = try parseStorageType(p);
    return FieldType.init(id, false, st);
}

/// Parses `(param ...)*` and `(result ...)*` into a `FuncType`.
pub fn parseFuncTypeParamsResults(p: *Parser): FuncType! {
    const alloc = p.alloc();
    let ft = FuncType.init();
    ft.params.alloc = alloc;
    ft.results.alloc = alloc;
    errdefer ft.deinit(alloc);

    while (p.peek2Keyword("param")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("param");
        if (sub.peekId()) {
            const id = try sub.parseId();
            const name_ann = try sub.tryParseNameAnnotation();
            const vt = try parseValType(&sub);
            try sub.expectEmpty();
            try ft.params.push(Param { id: id, name: name_ann, val_type: vt });
        } else {
            while (!sub.isEmpty()) {
                const vt = try parseValType(&sub);
                try ft.params.push(Param { id: null, name: null, val_type: vt });
            }
        }
    }

    while (p.peek2Keyword("result")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("result");
        while (!sub.isEmpty()) {
            const vt = try parseValType(&sub);
            try ft.results.push(vt);
        }
    }

    return ft;
}

/// Parses a `TypeUse`: optional `(type $idx)` followed by optional `(param ...)* (result ...)*`.
pub fn parseTypeUse(p: *Parser): TypeUse! {
    const alloc = p.alloc();
    let tu = TypeUse.empty();
    errdefer tu.deinit(alloc);

    if (p.peek2Keyword("type")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("type");
        tu.index = try sub.parseIndex();
        try sub.expectEmpty();
    }

    if (p.peek2Keyword("param") || p.peek2Keyword("result")) {
        tu.inline_ty = try parseFuncTypeParamsResults(p);
    }

    return tu;
}

/// Parses a `BlockType`: optional `$label`, optional `(@name ...)`, and `TypeUse`.
pub fn parseBlockType(p: *Parser): BlockType! {
    let bt = BlockType.empty();
    bt.label = try p.tryParseId();
    bt.label_name = try p.tryParseNameAnnotation();
    bt.ty = try parseTypeUse(p);
    return bt;
}

/// Parses a `StructType` interior after the `struct` keyword.
pub fn parseStructTypeBody(p: *Parser): StructType! {
    const alloc = p.alloc();
    let st = StructType.init();
    st.fields.alloc = alloc;
    errdefer st.deinit(alloc);

    while (p.peek2Keyword("field")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("field");
        if (sub.peekId()) {
            const id = try sub.parseId();
            const f = try parseFieldTypeBody(&sub, id);
            try sub.expectEmpty();
            try st.fields.push(f);
        } else {
            while (!sub.isEmpty()) {
                const f = try parseFieldTypeBody(&sub, null);
                try st.fields.push(f);
            }
        }
    }
    return st;
}

/// Parses a `CompositeType`: `(func ...)`, `(struct ...)`, `(array ...)`, `(cont ...)`, or `(shared ...)`.
pub fn parseCompositeType(p: *Parser): CompositeType! {
    let sub = try p.enterParens();
    let shared: bool = false;
    if (sub.tryParseKeyword("shared")) {
        let inner = try parseCompositeType(&sub);
        try sub.expectEmpty();
        inner.shared = true;
        return inner;
    }

    if (sub.tryParseKeyword("func")) {
        const ft = try parseFuncTypeParamsResults(&sub);
        try sub.expectEmpty();
        let comp = CompositeType.fromFunc(ft);
        comp.shared = shared;
        return comp;
    }
    if (sub.tryParseKeyword("struct")) {
        const st = try parseStructTypeBody(&sub);
        try sub.expectEmpty();
        let comp = CompositeType.fromStruct(st);
        comp.shared = shared;
        return comp;
    }
    if (sub.tryParseKeyword("array")) {
        const f = try parseFieldTypeBody(&sub, null);
        try sub.expectEmpty();
        let comp = CompositeType.fromArray(ArrayType { field: f });
        comp.shared = shared;
        return comp;
    }
    if (sub.tryParseKeyword("cont")) {
        const idx = try sub.parseIndex();
        try sub.expectEmpty();
        let comp = CompositeType.fromCont(ContType { func_type: idx });
        comp.shared = shared;
        return comp;
    }
    sub.fail("expected 'func', 'struct', 'array', or 'cont' in type definition");
    return error.UnexpectedToken;
}

/// Parses a `SubType` (either `(sub [final] [$super] composite)` or bare `composite`).
pub fn parseSubType(p: *Parser): SubType! {
    if (p.peek2Keyword("sub")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("sub");
        const is_final = sub.tryParseKeyword("final");
        let super_ty: Index? = null;
        if (sub.peekIndex()) {
            super_ty = try sub.parseIndex();
        }
        const comp = try parseCompositeType(&sub);
        try sub.expectEmpty();
        return SubType {
            is_final: is_final,
            super_type: super_ty,
            composite: comp,
        };
    }
    const comp = try parseCompositeType(p);
    return SubType.finalComposite(comp);
}

/// Parses a `(type [$id] [@name] subtype)` field body (after `type` keyword).
pub fn parseTypeDefBody(p: *Parser, span: Span): TypeDef! {
    const id = try p.tryParseId();
    const name = try p.tryParseNameAnnotation();
    const st = try parseSubType(p);
    try p.expectEmpty();
    return TypeDef {
        span: span,
        id: id,
        name: name,
        sub_type: st,
    };
}

/// Parses a `(rec (type ...)*)` group body (after `rec` keyword).
pub fn parseRecGroupBody(p: *Parser, span: Span): RecGroup! {
    const alloc = p.alloc();
    let rec = RecGroup.init(span);
    rec.types.alloc = alloc;
    errdefer rec.deinit(alloc);

    while (!p.isEmpty()) {
        let sub = try p.enterParens();
        const tspan = try sub.parseKeyword("type");
        const td = try parseTypeDefBody(&sub, tspan);
        try rec.types.push(td);
    }
    return rec;
}

/// Parses `Limits` for memories or tables: `[i32|i64] min [max] [shared] [(pagesize N)]`.
pub fn parseLimits(p: *Parser, allow_shared: bool, allow_pagesize: bool): Limits! {
    let lim = Limits.init(0, null);
    if (p.tryParseKeyword("i64")) {
        lim.is_64 = true;
    } else if (p.tryParseKeyword("i32")) {
        lim.is_64 = false;
    }
    lim.min = try p.parseU64();
    if (p.peekInteger()) {
        lim.max = try p.parseU64();
    }
    if (allow_shared && p.tryParseKeyword("shared")) {
        lim.shared = true;
    }
    if (allow_pagesize && p.peek2Keyword("pagesize")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("pagesize");
        const ps = try sub.parseU64();
        try sub.expectEmpty();
        if (ps == 0 || (ps & (ps - 1)) != 0) {
            p.fail("page size must be a power of two");
            return error.InvalidNumber;
        }
        let log2: u32 = 0;
        let v = ps;
        while (v > 1) {
            v >>= 1;
            log2 += 1;
        }
        lim.page_size_log2 = log2;
    }
    return lim;
}

/// Parses a `GlobalType`: `valtype` or `(mut valtype)` or `(shared ...)`.
pub fn parseGlobalType(p: *Parser): GlobalType! {
    let shared: bool = false;
    if (p.peek2Keyword("shared")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("shared");
        let inner = try parseGlobalType(&sub);
        try sub.expectEmpty();
        inner.shared = true;
        return inner;
    }
    if (p.peek2Keyword("mut")) {
        let sub = try p.enterParens();
        * = try sub.parseKeyword("mut");
        const vt = try parseValType(&sub);
        try sub.expectEmpty();
        return GlobalType { ty: vt, mutable: true, shared: shared };
    }
    const vt = try parseValType(p);
    return GlobalType { ty: vt, mutable: false, shared: shared };
}

/// Parses a `TableType`: `limits reftype`.
pub fn parseTableType(p: *Parser): TableType! {
    const limits = try parseLimits(p, false, false);
    const elem = try parseRefType(p);
    return TableType { limits: limits, elem: elem };
}

/// Parses a `MemoryType`: `limits` (with optional `shared` and `pagesize`).
pub fn parseMemoryType(p: *Parser): MemoryType! {
    const limits = try parseLimits(p, true, true);
    return MemoryType { limits: limits };
}

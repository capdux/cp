// cpc_cp/src/sema/types.cp
// Indexed SemaType arena pool (`SemaTypePool`, `SemaTypeId = u32`) for the self-hosted
// CP semantic analyzer. Zero recursive heap pointers, zero manual allocations,
// deterministic `~init()` RAII cleanup.
// Source parity: `cpc/src/ast.rs::Type` + `cpc/src/sema/mod.rs` semantic type model.

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    TypeId, ExprId, FieldId, Field, ErrorType, ArraySize, TypeNode,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";

pub type SemaTypeId = u32;
pub const NO_SEMA_TYPE: SemaTypeId = 0xFFFFFFFF;

// Well-known primitive/singleton SemaTypeId constants (0..22).
// Dynamic compound types begin at FIRST_DYN_TYPE_ID (32).
pub const TY_U8: SemaTypeId = 0;
pub const TY_I8: SemaTypeId = 1;
pub const TY_U16: SemaTypeId = 2;
pub const TY_I16: SemaTypeId = 3;
pub const TY_I32: SemaTypeId = 4;
pub const TY_U32: SemaTypeId = 5;
pub const TY_I64: SemaTypeId = 6;
pub const TY_U64: SemaTypeId = 7;
pub const TY_I128: SemaTypeId = 8;
pub const TY_U128: SemaTypeId = 9;
pub const TY_ISIZE: SemaTypeId = 10;
pub const TY_USIZE: SemaTypeId = 11;
pub const TY_F32: SemaTypeId = 12;
pub const TY_F64: SemaTypeId = 13;
pub const TY_BOOL: SemaTypeId = 14;
pub const TY_STRING: SemaTypeId = 15;
pub const TY_VOID: SemaTypeId = 16;
pub const TY_ANY: SemaTypeId = 17;
pub const TY_PID: SemaTypeId = 18;
pub const TY_UNKNOWN: SemaTypeId = 19;
pub const TY_CSTR: SemaTypeId = 20;
pub const TY_AUTO: SemaTypeId = 21;
pub const TY_NEVER: SemaTypeId = 22;
pub const FIRST_DYN_TYPE_ID: SemaTypeId = 32;

/// Compact POD string slice handle into `SemaTypePool.str_pool`.
pub struct SemaStr {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub static fn empty(): SemaStr {
        return SemaStr{ start: 0, len: 0 };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(buf: []const u8): []const u8 {
        if (_.len == 0) return &.{};
        const s = _.start as usize;
        const e = s + (_.len as usize);
        if (s <= buf.len && e <= buf.len) {
            return buf[s..e];
        }
        return &.{};
    }
}

/// Contiguous slice range inside `SemaTypePool` side tables (`extra_types`, `fields`, `extra_strs`).
pub struct SemaIdRange {
    pub start: u32 = 0,
    pub len: u32 = 0,

    pub static fn empty(): SemaIdRange {
        return SemaIdRange{ start: 0, len: 0 };
    }

    pub static fn new(start: u32, len: u32): SemaIdRange {
        return SemaIdRange{ start: start, len: len };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn count(): u32 {
        return _.len;
    }
}

pub enum SemaArraySizeKind {
    Literal,
    Ident,
    Expr,
}

pub struct SemaFixedArray {
    pub elem: SemaTypeId = TY_UNKNOWN,
    pub size_kind: SemaArraySizeKind = SemaArraySizeKind.Literal,
    pub size_lit: usize = 0,
    pub size_text: SemaStr = SemaStr.empty(),
}

pub struct SemaTypePair {
    pub key: SemaTypeId = TY_UNKNOWN,
    pub val: SemaTypeId = TY_UNKNOWN,
}

pub struct SemaFnType {
    /// Range of SemaTypeId in `SemaTypePool.extra_types`
    pub params: SemaIdRange = SemaIdRange.empty(),
    pub ret: SemaTypeId = TY_VOID,
    pub is_c: bool = false,
    pub is_async: bool = false,
}

pub enum SemaErrorKind {
    Named,
    Union,
    AnonSet,
    BoxDyn,
    DefaultError,
    AnyErr,
}

pub struct SemaResultType {
    pub ok_ty: SemaTypeId = TY_VOID,
    pub err_kind: SemaErrorKind = SemaErrorKind.DefaultError,
    pub err_name: SemaStr = SemaStr.empty(),
    /// Range of SemaStr in `SemaTypePool.extra_strs` (for Union/AnonSet)
    pub err_names: SemaIdRange = SemaIdRange.empty(),
}

pub struct SemaBorrowType {
    pub inner: SemaTypeId = TY_UNKNOWN,
    pub is_mut: bool = false,
    /// Range of SemaStr in `SemaTypePool.extra_strs`
    pub lifetimes: SemaIdRange = SemaIdRange.empty(),
}

pub struct SemaRawPtr {
    pub inner: SemaTypeId = TY_UNKNOWN,
    pub depth: usize = 1,
}

pub struct SemaSentinelType {
    pub inner: SemaTypeId = TY_UNKNOWN,
    pub sentinel: SemaStr = SemaStr.empty(),
}

pub struct SemaAlignedType {
    pub qual: SemaStr = SemaStr.empty(),
    pub inner: SemaTypeId = TY_UNKNOWN,
}

pub struct SemaConditionalType {
    pub cond_expr: ExprId = NO_NODE,
    pub then_ty: SemaTypeId = TY_UNKNOWN,
    pub else_ty: SemaTypeId = TY_UNKNOWN,
}

pub struct SemaGenericInstance {
    pub name: SemaStr = SemaStr.empty(),
    /// Range of SemaTypeId in `SemaTypePool.extra_types`
    pub type_args: SemaIdRange = SemaIdRange.empty(),
}

pub struct SemaField {
    pub name: SemaStr = SemaStr.empty(),
    pub ty: SemaTypeId = TY_UNKNOWN,
    pub is_pub: bool = false,
    pub is_static: bool = false,
    pub has_default: bool = false,
    pub span: Span = Span.empty(),
}

/// Complete semantic type enum covering all AST types + semantic extensions
/// (Never, GenericInstance, TypeParam, Union, ErrorSet). Zero recursive heap pointers.
pub enum SemaType {
    U8,
    I8,
    U16,
    I16,
    I32,
    U32,
    I64,
    U64,
    I128,
    U128,
    ISize,
    USize,
    F32,
    F64,
    Bool,
    String,
    CStr,
    Void,
    Any,
    Never,
    Auto,
    Unknown,
    PID,
    /// Dynamic slice (`[]T`, corresponds to `ast::Type::Array`)
    Slice: SemaTypeId,
    FixedArray: SemaFixedArray,
    Map: SemaTypePair,
    Dict: SemaTypePair,
    Set: SemaTypeId,
    /// Range of SemaTypeId in `extra_types`
    Tuple: SemaIdRange,
    /// Range of SemaField in `fields` (anonymous struct / object literal type)
    Object: SemaIdRange,
    /// Range of SemaField in `fields` (tagged or untagged union)
    Union: SemaIdRange,
    /// Named reference to Class / Struct / Enum / Trait / TypeAlias / @Vector(...) / [N]T
    Ref: SemaStr,
    /// Named error set reference
    ErrorSet: SemaStr,
    /// Instantiated generic type `Foo<A, B>`
    GenericInstance: SemaGenericInstance,
    /// Uninstantiated generic type parameter `T`
    TypeParam: SemaStr,
    Fn: SemaFnType,
    ErrorUnion: SemaTypeId,
    ResultType: SemaResultType,
    Optional: SemaTypeId,
    BorrowType: SemaBorrowType,
    Shared: SemaTypeId,
    BoxDyn: SemaStr,
    BareDyn: SemaStr,
    RawPtr: SemaRawPtr,
    ManyRawPtr: SemaTypeId,
    CPtr: SemaTypeId,
    SentinelPtr: SemaSentinelType,
    SentinelSlice: SemaSentinelType,
    Aligned: SemaAlignedType,
    Conditional: SemaConditionalType,
}

/// Arena-backed pool owning all compound `SemaType` nodes, parameter lists,
/// struct/object fields, and interned type names. Deterministic `~init()`.
pub struct SemaTypePool {
    pub alloc: std.mem.Allocator,
    pub str_pool: OwnedBytes,
    pub nodes: ManagedVec<SemaType>,
    pub extra_types: ManagedVec<SemaTypeId>,
    pub fields: ManagedVec<SemaField>,
    pub extra_strs: ManagedVec<SemaStr>,

    pub static fn init(alloc: std.mem.Allocator): SemaTypePool {
        return SemaTypePool{
            alloc: alloc,
            str_pool: OwnedBytes.init(alloc),
            nodes: ManagedVec<SemaType>.init(alloc),
            extra_types: ManagedVec<SemaTypeId>.init(alloc),
            fields: ManagedVec<SemaField>.init(alloc),
            extra_strs: ManagedVec<SemaStr>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.str_pool.deinit();
        _.nodes.deinit();
        _.extra_types.deinit();
        _.fields.deinit();
        _.extra_strs.deinit();
    }

    // ------------------------------------------------------------------------
    // String & Slice Helpers
    // ------------------------------------------------------------------------

    pub fn internStr(*_, text: []const u8): RaiiColError!SemaStr {
        if (text.len == 0) return SemaStr.empty();
        // Self-aliasing guard: if `text` already slices into `_.str_pool`, reuse its
        // immutable range in O(1) instead of appending (which would reallocate & UAF `text`).
        if (_.str_pool.len > 0) {
            const base = _.str_pool.asSlice();
            let off_opt: usize? = null;
            unsafe {
                const base_addr = @intFromPtr(base.ptr);
                const text_addr = @intFromPtr(text.ptr);
                if (text_addr >= base_addr && text_addr <= base_addr + base.len && text.len <= (base_addr + base.len) - text_addr) {
                    off_opt = text_addr - base_addr;
                }
            }
            if (off := off_opt) return SemaStr{ start: off as u32, len: text.len as u32 };
        }
        const start = _.str_pool.len as u32;
        _.str_pool.appendSlice(text)?;
        return SemaStr{ start: start, len: text.len as u32 };
    }

    pub fn strSlice(s: SemaStr): []const u8 {
        return s.slice(_.str_pool.asSlice());
    }

    pub fn pushTypeList(*_, ids: []const SemaTypeId): RaiiColError!SemaIdRange {
        if (ids.len == 0) return SemaIdRange.empty();
        if (_.extra_types.len > 0) {
            const base = _.extra_types.items;
            let start_opt: usize? = null;
            unsafe {
                const base_addr = @intFromPtr(base.ptr);
                const ids_addr = @intFromPtr(ids.ptr);
                const byte_len = base.len * @sizeOf(SemaTypeId);
                const ids_bytes = ids.len * @sizeOf(SemaTypeId);
                if (ids_addr >= base_addr && ids_addr <= base_addr + byte_len && ids_bytes <= (base_addr + byte_len) - ids_addr) {
                    start_opt = (ids_addr - base_addr) / @sizeOf(SemaTypeId);
                }
            }
            if (start_idx := start_opt) return SemaIdRange.new(start_idx as u32, ids.len as u32);
        }
        const start = _.extra_types.len as u32;
        _.extra_types.appendSlice(ids)?;
        return SemaIdRange.new(start, ids.len as u32);
    }

    pub fn getTypeList(range: SemaIdRange): []const SemaTypeId {
        if (range.len == 0) return &.{};
        const s = range.start as usize;
        const e = s + (range.len as usize);
        if (s > _.extra_types.len || e > _.extra_types.len) return &.{};
        return _.extra_types.items[s..e];
    }

    pub fn pushFieldList(*_, items: []const SemaField): RaiiColError!SemaIdRange {
        if (items.len == 0) return SemaIdRange.empty();
        if (_.fields.len > 0) {
            const base = _.fields.items;
            let start_opt: usize? = null;
            unsafe {
                const base_addr = @intFromPtr(base.ptr);
                const it_addr = @intFromPtr(items.ptr);
                const byte_len = base.len * @sizeOf(SemaField);
                const it_bytes = items.len * @sizeOf(SemaField);
                if (it_addr >= base_addr && it_addr <= base_addr + byte_len && it_bytes <= (base_addr + byte_len) - it_addr) {
                    start_opt = (it_addr - base_addr) / @sizeOf(SemaField);
                }
            }
            if (start_idx := start_opt) return SemaIdRange.new(start_idx as u32, items.len as u32);
        }
        const start = _.fields.len as u32;
        _.fields.appendSlice(items)?;
        return SemaIdRange.new(start, items.len as u32);
    }

    pub fn getFieldList(range: SemaIdRange): []const SemaField {
        if (range.len == 0) return &.{};
        const s = range.start as usize;
        const e = s + (range.len as usize);
        if (s > _.fields.len || e > _.fields.len) return &.{};
        return _.fields.items[s..e];
    }

    pub fn pushStrList(*_, items: []const SemaStr): RaiiColError!SemaIdRange {
        if (items.len == 0) return SemaIdRange.empty();
        if (_.extra_strs.len > 0) {
            const base = _.extra_strs.items;
            let start_opt: usize? = null;
            unsafe {
                const base_addr = @intFromPtr(base.ptr);
                const it_addr = @intFromPtr(items.ptr);
                const byte_len = base.len * @sizeOf(SemaStr);
                const it_bytes = items.len * @sizeOf(SemaStr);
                if (it_addr >= base_addr && it_addr <= base_addr + byte_len && it_bytes <= (base_addr + byte_len) - it_addr) {
                    start_opt = (it_addr - base_addr) / @sizeOf(SemaStr);
                }
            }
            if (start_idx := start_opt) return SemaIdRange.new(start_idx as u32, items.len as u32);
        }
        const start = _.extra_strs.len as u32;
        _.extra_strs.appendSlice(items)?;
        return SemaIdRange.new(start, items.len as u32);
    }

    pub fn getStrList(range: SemaIdRange): []const SemaStr {
        if (range.len == 0) return &.{};
        const s = range.start as usize;
        const e = s + (range.len as usize);
        if (s > _.extra_strs.len || e > _.extra_strs.len) return &.{};
        return _.extra_strs.items[s..e];
    }

    // ------------------------------------------------------------------------
    // Core Lookup & Node Allocation
    // ------------------------------------------------------------------------

    pub fn get(id: SemaTypeId): SemaType {
        if (id == NO_SEMA_TYPE) return SemaType.Unknown;
        if (id < FIRST_DYN_TYPE_ID) {
            return switch (id) {
                TY_U8 => SemaType.U8,
                TY_I8 => SemaType.I8,
                TY_U16 => SemaType.U16,
                TY_I16 => SemaType.I16,
                TY_I32 => SemaType.I32,
                TY_U32 => SemaType.U32,
                TY_I64 => SemaType.I64,
                TY_U64 => SemaType.U64,
                TY_I128 => SemaType.I128,
                TY_U128 => SemaType.U128,
                TY_ISIZE => SemaType.ISize,
                TY_USIZE => SemaType.USize,
                TY_F32 => SemaType.F32,
                TY_F64 => SemaType.F64,
                TY_BOOL => SemaType.Bool,
                TY_STRING => SemaType.String,
                TY_VOID => SemaType.Void,
                TY_ANY => SemaType.Any,
                TY_PID => SemaType.PID,
                TY_UNKNOWN => SemaType.Unknown,
                TY_CSTR => SemaType.CStr,
                TY_AUTO => SemaType.Auto,
                TY_NEVER => SemaType.Never,
                else => SemaType.Unknown,
            };
        }
        const idx = (id - FIRST_DYN_TYPE_ID) as usize;
        if (idx >= _.nodes.len) return SemaType.Unknown;
        return _.nodes.items[idx];
    }

    pub fn pushNode(*_, node: SemaType): RaiiColError!SemaTypeId {
        switch (node) {
            .U8 => return TY_U8,
            .I8 => return TY_I8,
            .U16 => return TY_U16,
            .I16 => return TY_I16,
            .I32 => return TY_I32,
            .U32 => return TY_U32,
            .I64 => return TY_I64,
            .U64 => return TY_U64,
            .I128 => return TY_I128,
            .U128 => return TY_U128,
            .ISize => return TY_ISIZE,
            .USize => return TY_USIZE,
            .F32 => return TY_F32,
            .F64 => return TY_F64,
            .Bool => return TY_BOOL,
            .String => return TY_STRING,
            .Void => return TY_VOID,
            .Any => return TY_ANY,
            .PID => return TY_PID,
            .Unknown => return TY_UNKNOWN,
            .CStr => return TY_CSTR,
            .Auto => return TY_AUTO,
            .Never => return TY_NEVER,
            else => {
                const id = FIRST_DYN_TYPE_ID + (_.nodes.len as u32);
                _.nodes.push(node)?;
                return id;
            },
        }
    }

    // ------------------------------------------------------------------------
    // Ergonomic Type Constructors
    // ------------------------------------------------------------------------

    pub fn mkSlice(*_, elem: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Slice: elem });
    }

    pub fn mkFixedArrayLit(*_, elem: SemaTypeId, n: usize): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{
            FixedArray: SemaFixedArray{
                elem: elem,
                size_kind: SemaArraySizeKind.Literal,
                size_lit: n,
                size_text: SemaStr.empty(),
            },
        });
    }

    pub fn mkFixedArrayIdent(*_, elem: SemaTypeId, name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(name)?;
        return _.pushNode(SemaType{
            FixedArray: SemaFixedArray{
                elem: elem,
                size_kind: SemaArraySizeKind.Ident,
                size_lit: 0,
                size_text: s,
            },
        });
    }

    pub fn mkFixedArrayExpr(*_, elem: SemaTypeId, expr_text: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(expr_text)?;
        return _.pushNode(SemaType{
            FixedArray: SemaFixedArray{
                elem: elem,
                size_kind: SemaArraySizeKind.Expr,
                size_lit: 0,
                size_text: s,
            },
        });
    }

    pub fn mkOptional(*_, inner: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Optional: inner });
    }

    pub fn mkErrorUnion(*_, inner: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ ErrorUnion: inner });
    }

    pub fn mkBorrow(*_, inner: SemaTypeId, is_mut: bool): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{
            BorrowType: SemaBorrowType{
                inner: inner,
                is_mut: is_mut,
                lifetimes: SemaIdRange.empty(),
            },
        });
    }

    pub fn mkShared(*_, inner: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Shared: inner });
    }

    pub fn mkRef(*_, name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(name)?;
        return _.pushNode(SemaType{ Ref: s });
    }

    pub fn mkErrorSet(*_, name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(name)?;
        return _.pushNode(SemaType{ ErrorSet: s });
    }

    pub fn mkTypeParam(*_, name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(name)?;
        return _.pushNode(SemaType{ TypeParam: s });
    }

    pub fn mkGenericInstance(*_, name: []const u8, args: []const SemaTypeId): RaiiColError!SemaTypeId {
        const s = _.internStr(name)?;
        const range = _.pushTypeList(args)?;
        return _.pushNode(SemaType{
            GenericInstance: SemaGenericInstance{ name: s, type_args: range },
        });
    }

    pub fn mkBoxDyn(*_, trait_name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(trait_name)?;
        return _.pushNode(SemaType{ BoxDyn: s });
    }

    pub fn mkBareDyn(*_, trait_name: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(trait_name)?;
        return _.pushNode(SemaType{ BareDyn: s });
    }

    pub fn mkRawPtr(*_, inner: SemaTypeId, depth: usize): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ RawPtr: SemaRawPtr{ inner: inner, depth: depth } });
    }

    pub fn mkManyRawPtr(*_, inner: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ ManyRawPtr: inner });
    }

    pub fn mkCPtr(*_, inner: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ CPtr: inner });
    }

    pub fn mkSentinelPtr(*_, inner: SemaTypeId, sentinel: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(sentinel)?;
        return _.pushNode(SemaType{ SentinelPtr: SemaSentinelType{ inner: inner, sentinel: s } });
    }

    pub fn mkSentinelSlice(*_, inner: SemaTypeId, sentinel: []const u8): RaiiColError!SemaTypeId {
        const s = _.internStr(sentinel)?;
        return _.pushNode(SemaType{ SentinelSlice: SemaSentinelType{ inner: inner, sentinel: s } });
    }

    pub fn mkTuple(*_, elems: []const SemaTypeId): RaiiColError!SemaTypeId {
        const range = _.pushTypeList(elems)?;
        return _.pushNode(SemaType{ Tuple: range });
    }

    pub fn mkObject(*_, field_list: []const SemaField): RaiiColError!SemaTypeId {
        const range = _.pushFieldList(field_list)?;
        return _.pushNode(SemaType{ Object: range });
    }

    pub fn mkUnion(*_, field_list: []const SemaField): RaiiColError!SemaTypeId {
        const range = _.pushFieldList(field_list)?;
        return _.pushNode(SemaType{ Union: range });
    }

    pub fn mkFn(*_, params: []const SemaTypeId, ret: SemaTypeId, is_c: bool, is_async: bool): RaiiColError!SemaTypeId {
        const range = _.pushTypeList(params)?;
        return _.pushNode(SemaType{
            Fn: SemaFnType{ params: range, ret: ret, is_c: is_c, is_async: is_async },
        });
    }

    pub fn mkMap(*_, key_ty: SemaTypeId, val_ty: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Map: SemaTypePair{ key: key_ty, val: val_ty } });
    }

    pub fn mkDict(*_, key_ty: SemaTypeId, val_ty: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Dict: SemaTypePair{ key: key_ty, val: val_ty } });
    }

    pub fn mkSet(*_, elem_ty: SemaTypeId): RaiiColError!SemaTypeId {
        return _.pushNode(SemaType{ Set: elem_ty });
    }

    /// 1:1 port of `Codegen::type_from_name_static`.
    pub fn typeFromName(*_, name: []const u8): RaiiColError!SemaTypeId {
        if (std.mem.eql(u8, name, "i8")) return TY_I8;
        if (std.mem.eql(u8, name, "u8")) return TY_U8;
        if (std.mem.eql(u8, name, "i16")) return TY_I16;
        if (std.mem.eql(u8, name, "u16")) return TY_U16;
        if (std.mem.eql(u8, name, "i32")) return TY_I32;
        if (std.mem.eql(u8, name, "u32")) return TY_U32;
        if (std.mem.eql(u8, name, "i64")) return TY_I64;
        if (std.mem.eql(u8, name, "u64")) return TY_U64;
        if (std.mem.eql(u8, name, "i128")) return TY_I128;
        if (std.mem.eql(u8, name, "u128")) return TY_U128;
        if (std.mem.eql(u8, name, "isize")) return TY_ISIZE;
        if (std.mem.eql(u8, name, "usize")) return TY_USIZE;
        if (std.mem.eql(u8, name, "f32")) return TY_F32;
        if (std.mem.eql(u8, name, "f64")) return TY_F64;
        if (std.mem.eql(u8, name, "bool")) return TY_BOOL;
        if (std.mem.eql(u8, name, "string")) return TY_STRING;
        if (std.mem.eql(u8, name, "void")) return TY_VOID;
        if (std.mem.eql(u8, name, "cstr")) return TY_CSTR;
        if (std.mem.eql(u8, name, "any")) return TY_ANY;
        if (std.mem.eql(u8, name, "auto")) return TY_AUTO;
        if (std.mem.eql(u8, name, "never")) return TY_NEVER;
        return _.mkRef(name);
    }

    /// Strip all outer `BorrowType` layers.
    pub fn stripBorrow(id: SemaTypeId): SemaTypeId {
        let cur = id;
        let depth: usize = 0;
        while (depth < 16) : (depth += 1) {
            switch (_.get(cur)) {
                .BorrowType => |b| { cur = b.inner; },
                else => return cur,
            }
        }
        return cur;
    }

    /// Unwrap one level of `Optional` (including through a `BorrowType`).
    pub fn unwrapOptional(*_, id: SemaTypeId): RaiiColError!SemaTypeId {
        switch (_.get(id)) {
            .Optional => |inner| return inner,
            .BorrowType => |b| {
                switch (_.get(b.inner)) {
                    .Optional => |opt_inner| {
                        return _.pushNode(SemaType{
                            BorrowType: SemaBorrowType{
                                inner: opt_inner,
                                is_mut: b.is_mut,
                                lifetimes: b.lifetimes,
                            },
                        });
                    },
                    else => return id,
                }
            },
            else => return id,
        }
    }

    // ------------------------------------------------------------------------
    // AST TypeNode -> SemaTypeId Lowering (all 46 variants)
    // ------------------------------------------------------------------------

    pub fn fromAstType(*_, pool: *AstPool, source: []const u8, ast_ty: TypeId): RaiiColError!SemaTypeId {
        if (ast_ty == NO_NODE) return TY_UNKNOWN;
        const node = pool.getType(ast_ty);
        switch (node) {
            .U8 => return TY_U8,
            .I8 => return TY_I8,
            .U16 => return TY_U16,
            .I16 => return TY_I16,
            .I32 => return TY_I32,
            .U32 => return TY_U32,
            .I64 => return TY_I64,
            .U64 => return TY_U64,
            .I128 => return TY_I128,
            .U128 => return TY_U128,
            .ISize => return TY_ISIZE,
            .USize => return TY_USIZE,
            .F32 => return TY_F32,
            .F64 => return TY_F64,
            .Bool => return TY_BOOL,
            .String => return TY_STRING,
            .Void => return TY_VOID,
            .Any => return TY_ANY,
            .PID => return TY_PID,
            .Unknown => return TY_UNKNOWN,
            .CStr => return TY_CSTR,
            .Auto => return TY_AUTO,
            .Array => |elem_id| {
                const elem = _.fromAstType(pool, source, elem_id)?;
                return _.mkSlice(elem);
            },
            .FixedArray => |fa| {
                const elem = _.fromAstType(pool, source, fa.elem)?;
                switch (fa.size) {
                    .Literal => |n| return _.mkFixedArrayLit(elem, n),
                    .Ident => |id| return _.mkFixedArrayIdent(elem, pool.identText(source, id)),
                    .Expr => |sref| return _.mkFixedArrayExpr(elem, pool.strSlice(source, sref)),
                }
            },
            .Map => |pair| {
                const k = _.fromAstType(pool, source, pair.key)?;
                const v = _.fromAstType(pool, source, pair.val)?;
                return _.mkMap(k, v);
            },
            .Dict => |pair| {
                const k = _.fromAstType(pool, source, pair.key)?;
                const v = _.fromAstType(pool, source, pair.val)?;
                return _.mkDict(k, v);
            },
            .Set => |elem_id| {
                const elem = _.fromAstType(pool, source, elem_id)?;
                return _.mkSet(elem);
            },
            .Tuple => |range| {
                const raw_ids = pool.getIdSlice(range);
                let tmp = ManagedVec<SemaTypeId>.init(_.alloc);
                let i: usize = 0;
                while (i < raw_ids.len) : (i += 1) {
                    tmp.push(_.fromAstType(pool, source, raw_ids[i])?)?;
                }
                return _.mkTuple(tmp.asSlice());
            },
            .Object => |range| {
                const raw_ids = pool.getIdSlice(range);
                let tmp = ManagedVec<SemaField>.init(_.alloc);
                let i: usize = 0;
                while (i < raw_ids.len) : (i += 1) {
                    const f: Field = pool.getField(raw_ids[i] as FieldId);
                    const fname = _.internStr(pool.identText(source, f.ident))?;
                    const fty = _.fromAstType(pool, source, f.ty)?;
                    tmp.push(SemaField{
                        name: fname,
                        ty: fty,
                        is_pub: f.is_pub,
                        is_static: f.is_static,
                        has_default: f.default_expr != NO_NODE,
                        span: f.span,
                    })?;
                }
                return _.mkObject(tmp.asSlice());
            },
            .Ref => |ident| {
                return _.mkRef(pool.identText(source, ident));
            },
            .Fn => |ft| {
                const raw_params = pool.getIdSlice(ft.params);
                let tmp = ManagedVec<SemaTypeId>.init(_.alloc);
                let i: usize = 0;
                while (i < raw_params.len) : (i += 1) {
                    tmp.push(_.fromAstType(pool, source, raw_params[i])?)?;
                }
                const ret_ty = if (ft.ret != NO_NODE) _.fromAstType(pool, source, ft.ret)? else TY_VOID;
                return _.mkFn(tmp.asSlice(), ret_ty, false, false);
            },
            .CFn => |ft| {
                const raw_params = pool.getIdSlice(ft.params);
                let tmp = ManagedVec<SemaTypeId>.init(_.alloc);
                let i: usize = 0;
                while (i < raw_params.len) : (i += 1) {
                    tmp.push(_.fromAstType(pool, source, raw_params[i])?)?;
                }
                const ret_ty = if (ft.ret != NO_NODE) _.fromAstType(pool, source, ft.ret)? else TY_VOID;
                return _.mkFn(tmp.asSlice(), ret_ty, true, false);
            },
            .ErrorUnion => |inner_id| {
                const inner = _.fromAstType(pool, source, inner_id)?;
                return _.mkErrorUnion(inner);
            },
            .ResultType => |rt| {
                const ok_ty = _.fromAstType(pool, source, rt.ok_ty)?;
                let err_kind = SemaErrorKind.DefaultError;
                let err_name = SemaStr.empty();
                let err_names = SemaIdRange.empty();
                switch (rt.err_ty) {
                    .Named => |id| {
                        err_kind = SemaErrorKind.Named;
                        err_name = _.internStr(pool.identText(source, id))?;
                    },
                    .BoxDyn => |id| {
                        err_kind = SemaErrorKind.BoxDyn;
                        err_name = _.internStr(pool.identText(source, id))?;
                    },
                    .Union => |ur| {
                        err_kind = SemaErrorKind.Union;
                        const id_slice = pool.getIdSlice(ur);
                        let strs = ManagedVec<SemaStr>.init(_.alloc);
                        let i: usize = 0;
                        while (i < id_slice.len) : (i += 1) {
                            const ident = pool.getIdent(id_slice[i]);
                            strs.push(_.internStr(pool.identText(source, ident))?)?;
                        }
                        err_names = _.pushStrList(strs.asSlice())?;
                    },
                    .AnonSet => |ar| {
                        err_kind = SemaErrorKind.AnonSet;
                        const id_slice = pool.getIdSlice(ar);
                        let strs = ManagedVec<SemaStr>.init(_.alloc);
                        let i: usize = 0;
                        while (i < id_slice.len) : (i += 1) {
                            const ident = pool.getIdent(id_slice[i]);
                            strs.push(_.internStr(pool.identText(source, ident))?)?;
                        }
                        err_names = _.pushStrList(strs.asSlice())?;
                    },
                    .DefaultError => { err_kind = SemaErrorKind.DefaultError; },
                    .AnyErr => { err_kind = SemaErrorKind.AnyErr; },
                }
                return _.pushNode(SemaType{
                    ResultType: SemaResultType{
                        ok_ty: ok_ty,
                        err_kind: err_kind,
                        err_name: err_name,
                        err_names: err_names,
                    },
                });
            },
            .Optional => |inner_id| {
                const inner = _.fromAstType(pool, source, inner_id)?;
                return _.mkOptional(inner);
            },
            .BorrowType => |bt| {
                const inner = _.fromAstType(pool, source, bt.inner)?;
                const raw_lts = pool.getIdSlice(bt.lifetimes);
                let lt_strs = ManagedVec<SemaStr>.init(_.alloc);
                let i: usize = 0;
                while (i < raw_lts.len) : (i += 1) {
                    const sref = pool.getStr(raw_lts[i]);
                    lt_strs.push(_.internStr(pool.strSlice(source, sref))?)?;
                }
                const lt_range = _.pushStrList(lt_strs.asSlice())?;
                return _.pushNode(SemaType{
                    BorrowType: SemaBorrowType{
                        inner: inner,
                        is_mut: bt.is_mut,
                        lifetimes: lt_range,
                    },
                });
            },
            .Shared => |inner_id| {
                const inner = _.fromAstType(pool, source, inner_id)?;
                return _.mkShared(inner);
            },
            .BoxDyn => |ident| {
                return _.mkBoxDyn(pool.identText(source, ident));
            },
            .BareDyn => |ident| {
                return _.mkBareDyn(pool.identText(source, ident));
            },
            .RawPtr => |rp| {
                const inner = _.fromAstType(pool, source, rp.inner)?;
                return _.mkRawPtr(inner, rp.depth);
            },
            .ManyRawPtr => |inner_id| {
                const inner = _.fromAstType(pool, source, inner_id)?;
                return _.mkManyRawPtr(inner);
            },
            .CPtr => |inner_id| {
                const inner = _.fromAstType(pool, source, inner_id)?;
                return _.mkCPtr(inner);
            },
            .SentinelPtr => |sp| {
                const inner = _.fromAstType(pool, source, sp.inner)?;
                return _.mkSentinelPtr(inner, pool.strSlice(source, sp.sentinel));
            },
            .SentinelSlice => |ss| {
                const inner = _.fromAstType(pool, source, ss.inner)?;
                return _.mkSentinelSlice(inner, pool.strSlice(source, ss.sentinel));
            },
            .Aligned => |al| {
                const inner = _.fromAstType(pool, source, al.inner)?;
                const qual = _.internStr(pool.strSlice(source, al.qual))?;
                return _.pushNode(SemaType{ Aligned: SemaAlignedType{ qual: qual, inner: inner } });
            },
            .Conditional => |ct| {
                const then_ty = _.fromAstType(pool, source, ct.then_ty)?;
                const else_ty = _.fromAstType(pool, source, ct.else_ty)?;
                return _.pushNode(SemaType{
                    Conditional: SemaConditionalType{
                        cond_expr: ct.cond,
                        then_ty: then_ty,
                        else_ty: else_ty,
                    },
                });
            },
        }
    }

    // ------------------------------------------------------------------------
    // Pretty Formatting (1:1 parity with `type_repr` + full compound rendering)
    // ------------------------------------------------------------------------

    pub fn formatType(id: SemaTypeId, out: *OwnedBytes): RaiiColError!void {
        _.formatTypeDepth(id, out, 0)?;
    }

    pub fn formatTypeOwned(id: SemaTypeId): RaiiColError!OwnedBytes {
        let buf = OwnedBytes.init(_.alloc);
        _.formatTypeDepth(id, &buf, 0)?;
        return buf;
    }

    fn formatTypeDepth(id: SemaTypeId, out: *OwnedBytes, depth: u32): RaiiColError!void {
        if (depth > 24) {
            out.appendSlice("...")?;
            return;
        }
        switch (_.get(id)) {
            .U8 => out.appendSlice("u8")?,
            .I8 => out.appendSlice("i8")?,
            .U16 => out.appendSlice("u16")?,
            .I16 => out.appendSlice("i16")?,
            .I32 => out.appendSlice("i32")?,
            .U32 => out.appendSlice("u32")?,
            .I64 => out.appendSlice("i64")?,
            .U64 => out.appendSlice("u64")?,
            .I128 => out.appendSlice("i128")?,
            .U128 => out.appendSlice("u128")?,
            .ISize => out.appendSlice("isize")?,
            .USize => out.appendSlice("usize")?,
            .F32 => out.appendSlice("f32")?,
            .F64 => out.appendSlice("f64")?,
            .Bool => out.appendSlice("bool")?,
            .String => out.appendSlice("string")?,
            .CStr => out.appendSlice("cstr")?,
            .Void => out.appendSlice("void")?,
            .Any => out.appendSlice("any")?,
            .Never => out.appendSlice("never")?,
            .Auto => out.appendSlice("auto")?,
            .Unknown => out.appendSlice("unknown")?,
            .PID => out.appendSlice("PID")?,
            .Slice => |elem| {
                out.appendSlice("[]")?;
                _.formatTypeDepth(elem, out, depth + 1)?;
            },
            .FixedArray => |fa| {
                out.appendByte('[')?;
                switch (fa.size_kind) {
                    .Literal => out.appendFmt("{d}", .{fa.size_lit})?,
                    .Ident => out.appendSlice(_.strSlice(fa.size_text))?,
                    .Expr => out.appendSlice(_.strSlice(fa.size_text))?,
                }
                out.appendByte(']')?;
                _.formatTypeDepth(fa.elem, out, depth + 1)?;
            },
            .Map => |pair| {
                out.appendSlice("Map<")?;
                _.formatTypeDepth(pair.key, out, depth + 1)?;
                out.appendSlice(", ")?;
                _.formatTypeDepth(pair.val, out, depth + 1)?;
                out.appendByte('>')?;
            },
            .Dict => |pair| {
                out.appendSlice("Dict<")?;
                _.formatTypeDepth(pair.key, out, depth + 1)?;
                out.appendSlice(", ")?;
                _.formatTypeDepth(pair.val, out, depth + 1)?;
                out.appendByte('>')?;
            },
            .Set => |elem| {
                out.appendSlice("Set<")?;
                _.formatTypeDepth(elem, out, depth + 1)?;
                out.appendByte('>')?;
            },
            .Tuple => |range| {
                const items = _.getTypeList(range);
                out.appendByte('(')?;
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    _.formatTypeDepth(items[i], out, depth + 1)?;
                }
                out.appendByte(')')?;
            },
            .Object => |range| {
                const flds = _.getFieldList(range);
                out.appendSlice("{ ")?;
                let i: usize = 0;
                while (i < flds.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    out.appendSlice(_.strSlice(flds[i].name))?;
                    out.appendSlice(": ")?;
                    _.formatTypeDepth(flds[i].ty, out, depth + 1)?;
                }
                out.appendSlice(" }")?;
            },
            .Union => |range| {
                const flds = _.getFieldList(range);
                out.appendSlice("union { ")?;
                let i: usize = 0;
                while (i < flds.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    out.appendSlice(_.strSlice(flds[i].name))?;
                    out.appendSlice(": ")?;
                    _.formatTypeDepth(flds[i].ty, out, depth + 1)?;
                }
                out.appendSlice(" }")?;
            },
            .Ref => |s| out.appendSlice(_.strSlice(s))?,
            .ErrorSet => |s| out.appendSlice(_.strSlice(s))?,
            .TypeParam => |s| out.appendSlice(_.strSlice(s))?,
            .GenericInstance => |gi| {
                out.appendSlice(_.strSlice(gi.name))?;
                const args = _.getTypeList(gi.type_args);
                out.appendByte('<')?;
                let i: usize = 0;
                while (i < args.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    _.formatTypeDepth(args[i], out, depth + 1)?;
                }
                out.appendByte('>')?;
            },
            .Fn => |ft| {
                if (ft.is_c) out.appendSlice("cfn(")? else out.appendSlice("fn(")?;
                const params = _.getTypeList(ft.params);
                let i: usize = 0;
                while (i < params.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    _.formatTypeDepth(params[i], out, depth + 1)?;
                }
                out.appendSlice("): ")?;
                _.formatTypeDepth(ft.ret, out, depth + 1)?;
            },
            .ErrorUnion => |inner| {
                out.appendByte('!')?;
                _.formatTypeDepth(inner, out, depth + 1)?;
            },
            .ResultType => |rt| {
                switch (rt.err_kind) {
                    .Named => {
                        out.appendSlice(_.strSlice(rt.err_name))?;
                        out.appendByte('!')?;
                    },
                    .BoxDyn => {
                        out.appendSlice("dyn ")?;
                        out.appendSlice(_.strSlice(rt.err_name))?;
                        out.appendByte('!')?;
                    },
                    .Union => {
                        const names = _.getStrList(rt.err_names);
                        let i: usize = 0;
                        while (i < names.len) : (i += 1) {
                            if (i > 0) out.appendSlice(" | ")?;
                            out.appendSlice(_.strSlice(names[i]))?;
                        }
                        out.appendByte('!')?;
                    },
                    .AnonSet => {
                        out.appendSlice("err{")?;
                        const names = _.getStrList(rt.err_names);
                        let i: usize = 0;
                        while (i < names.len) : (i += 1) {
                            if (i > 0) out.appendSlice(", ")?;
                            out.appendSlice(_.strSlice(names[i]))?;
                        }
                        out.appendSlice("}!")?;
                    },
                    .DefaultError => out.appendByte('!')?,
                    .AnyErr => out.appendSlice("anyerr!")?,
                }
                _.formatTypeDepth(rt.ok_ty, out, depth + 1)?;
            },
            .Optional => |inner| {
                _.formatTypeDepth(inner, out, depth + 1)?;
                out.appendByte('?')?;
            },
            .BorrowType => |bt| {
                if (bt.is_mut) out.appendByte('*')? else out.appendByte('&')?;
                _.formatTypeDepth(bt.inner, out, depth + 1)?;
            },
            .Shared => |inner| {
                out.appendSlice("Shared<")?;
                _.formatTypeDepth(inner, out, depth + 1)?;
                out.appendByte('>')?;
            },
            .BoxDyn => |s| {
                out.appendSlice("Box<dyn ")?;
                out.appendSlice(_.strSlice(s))?;
                out.appendByte('>')?;
            },
            .BareDyn => |s| {
                out.appendSlice("dyn ")?;
                out.appendSlice(_.strSlice(s))?;
            },
            .RawPtr => |rp| {
                let d: usize = 0;
                while (d < rp.depth) : (d += 1) { out.appendByte('*')?; }
                _.formatTypeDepth(rp.inner, out, depth + 1)?;
                out.appendByte('!')?;
            },
            .ManyRawPtr => |inner| {
                out.appendSlice("[*]")?;
                _.formatTypeDepth(inner, out, depth + 1)?;
            },
            .CPtr => |inner| {
                out.appendSlice("[*c]")?;
                _.formatTypeDepth(inner, out, depth + 1)?;
            },
            .SentinelPtr => |sp| {
                out.appendSlice("[*:")?;
                out.appendSlice(_.strSlice(sp.sentinel))?;
                out.appendByte(']')?;
                _.formatTypeDepth(sp.inner, out, depth + 1)?;
            },
            .SentinelSlice => |ss| {
                out.appendSlice("[:")?;
                out.appendSlice(_.strSlice(ss.sentinel))?;
                out.appendByte(']')?;
                _.formatTypeDepth(ss.inner, out, depth + 1)?;
            },
            .Aligned => |al| {
                out.appendSlice(_.strSlice(al.qual))?;
                out.appendByte(' ')?;
                _.formatTypeDepth(al.inner, out, depth + 1)?;
            },
            .Conditional => |ct| {
                out.appendSlice("@if (...) ")?;
                _.formatTypeDepth(ct.then_ty, out, depth + 1)?;
                out.appendSlice(" else ")?;
                _.formatTypeDepth(ct.else_ty, out, depth + 1)?;
            },
        }
    }
}

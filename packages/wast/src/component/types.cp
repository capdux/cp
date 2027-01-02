// WebAssembly Component Model type AST and parsers.
// Ported from crates.io/wast@264.0.0 src/component/types.rs.

import { Span } from "../error.cp";
import { Id, Index } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    FuncType,
    TableType,
    MemoryType,
    GlobalType,
    TagType,
    TypeDef,
    RecGroup,
    parseTypeDefBody,
    parseRecGroupBody,
    parseFuncTypeParamsResults,
    parseTableType,
    parseMemoryType,
    parseGlobalType,
    parseTypeUse,
} from "../core/types.cp";
import { ExportKind, ItemSig, parseItemSig } from "../core/import_export.cp";
import { ManagedVec } from "cap:col";

const std = @import("std");

/// Component Model primitive value types.
pub enum PrimitiveValType {
    Bool,
    S8,
    U8,
    S16,
    U16,
    S32,
    U32,
    S64,
    U64,
    F32,
    F64,
    Char,
    String,
    ErrorContext,
}

/// Returns the Component Model binary opcode byte for a `PrimitiveValType`.
pub fn primitiveValTypeByte(p: PrimitiveValType): u8 {
    return switch (p) {
        PrimitiveValType.Bool => 0x7f,
        PrimitiveValType.S8 => 0x7e,
        PrimitiveValType.U8 => 0x7d,
        PrimitiveValType.S16 => 0x7c,
        PrimitiveValType.U16 => 0x7b,
        PrimitiveValType.S32 => 0x7a,
        PrimitiveValType.U32 => 0x79,
        PrimitiveValType.S64 => 0x78,
        PrimitiveValType.U64 => 0x77,
        PrimitiveValType.F32 => 0x76,
        PrimitiveValType.F64 => 0x75,
        PrimitiveValType.Char => 0x74,
        PrimitiveValType.String => 0x73,
        PrimitiveValType.ErrorContext => 0x64,
    };
}

/// Parses a `PrimitiveValType` keyword if present.
pub fn tryParsePrimitiveValType(p: *Parser): PrimitiveValType? {
    if (p.tryParseKeyword("bool")) return PrimitiveValType.Bool;
    if (p.tryParseKeyword("s8")) return PrimitiveValType.S8;
    if (p.tryParseKeyword("u8")) return PrimitiveValType.U8;
    if (p.tryParseKeyword("s16")) return PrimitiveValType.S16;
    if (p.tryParseKeyword("u16")) return PrimitiveValType.U16;
    if (p.tryParseKeyword("s32")) return PrimitiveValType.S32;
    if (p.tryParseKeyword("u32")) return PrimitiveValType.U32;
    if (p.tryParseKeyword("s64")) return PrimitiveValType.S64;
    if (p.tryParseKeyword("u64")) return PrimitiveValType.U64;
    if (p.tryParseKeyword("f32") || p.tryParseKeyword("float32")) return PrimitiveValType.F32;
    if (p.tryParseKeyword("f64") || p.tryParseKeyword("float64")) return PrimitiveValType.F64;
    if (p.tryParseKeyword("char")) return PrimitiveValType.Char;
    if (p.tryParseKeyword("string")) return PrimitiveValType.String;
    if (p.tryParseKeyword("error-context")) return PrimitiveValType.ErrorContext;
    return null;
}

/// Component value type: either a primitive or a type index reference.
pub enum ComponentValTypeKind {
    Primitive,
    Ref,
}

/// A Component Model value type (primitive or `$type_idx`).
pub struct ComponentValType {
    pub kind: ComponentValTypeKind,
    pub prim: PrimitiveValType,
    pub index: Index,

    pub static fn fromPrim(prim: PrimitiveValType): ComponentValType {
        return ComponentValType {
            kind: ComponentValTypeKind.Primitive,
            prim: prim,
            index: Index.fromNum(0, Span.zero()),
        };
    }

    pub static fn fromRef(idx: Index): ComponentValType {
        return ComponentValType {
            kind: ComponentValTypeKind.Ref,
            prim: PrimitiveValType.Bool,
            index: idx,
        };
    }
}

/// A named field in a Component Model `record` type.
pub struct RecordField {
    pub name: []const u8,
    pub ty: ComponentValType,
}

/// A case in a Component Model `variant` type.
pub struct VariantCase {
    pub name: []const u8,
    pub ty: ComponentValType?,
    pub refines: ([]const u8)?,
}

/// Discriminant for a Component Model `ComponentDefinedType`.
pub enum ComponentDefinedTypeKind {
    Primitive,
    Record,
    Variant,
    List,
    FixedSizeList,
    Tuple,
    Flags,
    Enum,
    Option,
    Result,
    Own,
    Borrow,
    Future,
    Stream,
}

/// A defined value type in the Component Model (`record`, `variant`, `list`, `tuple`, `flags`, `enum`, `option`, `result`, `own`, `borrow`, `future`, `stream`).
pub struct ComponentDefinedType {
    pub kind: ComponentDefinedTypeKind,
    pub prim: PrimitiveValType,
    pub fields: ManagedVec<RecordField>,
    pub cases: ManagedVec<VariantCase>,
    pub elem_ty: ComponentValType?,
    pub err_ty: ComponentValType?,
    pub fixed_len: u32,
    pub tuple_types: ManagedVec<ComponentValType>,
    pub names: ManagedVec<[]const u8>,
    pub resource_idx: Index,

    pub static fn empty(kind: ComponentDefinedTypeKind): ComponentDefinedType {
        return ComponentDefinedType {
            kind: kind,
            prim: PrimitiveValType.Bool,
            fields: ManagedVec<RecordField>.init(std.heap.page_allocator),
            cases: ManagedVec<VariantCase>.init(std.heap.page_allocator),
            elem_ty: null,
            err_ty: null,
            fixed_len: 0,
            tuple_types: ManagedVec<ComponentValType>.init(std.heap.page_allocator),
            names: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            resource_idx: Index.fromNum(0, Span.zero()),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
        _.cases.deinit();
        _.tuple_types.deinit();
        _.names.deinit();
    }
}

/// Named parameter of a Component Model function type.
pub struct ComponentParam {
    pub name: []const u8,
    pub ty: ComponentValType,
}

/// Component Model function type `(func [async] (param "a" u32)* (result ...))`.
pub struct ComponentFuncType {
    pub is_async: bool,
    pub params: ManagedVec<ComponentParam>,
    pub result: ComponentValType?,

    pub static fn init(): ComponentFuncType {
        return ComponentFuncType {
            is_async: false,
            params: ManagedVec<ComponentParam>.init(std.heap.page_allocator),
            result: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.params.deinit();
    }
}

/// Type bounds for imported/exported abstract types (`(eq $t)` or `(sub resource)`).
pub enum TypeBoundsKind {
    Eq,
    SubResource,
}

/// Component Model type bounds.
pub struct TypeBounds {
    pub kind: TypeBoundsKind,
    pub index: Index,

    pub static fn eq(idx: Index): TypeBounds {
        return TypeBounds { kind: TypeBoundsKind.Eq, index: idx };
    }

    pub static fn subResource(): TypeBounds {
        return TypeBounds { kind: TypeBoundsKind.SubResource, index: Index.fromNum(0, Span.zero()) };
    }
}

/// A `(type ...)` definition inside a Component Model `(component ...)`.
pub enum ComponentTypeDefKind {
    Defined,
    Func,
    Component,
    Instance,
    Resource,
}

/// Component Model resource type declaration `(resource (rep i32) [(dtor $f)])`.
pub struct ResourceType {
    pub rep_i32: bool,
    pub dtor: Index?,
}

/// Component Model type declaration (`(type $id ...)`).
pub struct ComponentTypeDef {
    pub span: Span,
    pub id: Id?,
    pub kind: ComponentTypeDefKind,
    pub defined: ComponentDefinedType,
    pub func: ComponentFuncType,
    pub resource: ResourceType,
    pub decl_count: u32,

    pub static fn init(span: Span, id: Id?, kind: ComponentTypeDefKind): ComponentTypeDef {
        return ComponentTypeDef {
            span: span,
            id: id,
            kind: kind,
            defined: ComponentDefinedType.empty(ComponentDefinedTypeKind.Primitive),
            func: ComponentFuncType.init(),
            resource: ResourceType { rep_i32: true, dtor: null },
            decl_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.defined.deinit(alloc);
        _.func.deinit(alloc);
    }
}

/// Core type declaration inside a Component Model `(core type $id ...)`.
pub enum CoreTypeDefKind {
    DefType,
    Module,
}

/// A single declaration inside a `(core type (module ...))`.
pub enum ModuleTypeDeclKind {
    Type,
    Import,
    Export,
}

/// A declaration inside a core module type.
pub struct ModuleTypeDecl {
    pub kind: ModuleTypeDeclKind,
    pub module_name: []const u8,
    pub field_name: []const u8,
    pub item_sig: ItemSig?,
    pub type_def: TypeDef?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.item_sig != null) _.item_sig.?.deinit(alloc);
        if (_.type_def != null) _.type_def.?.deinit(alloc);
    }
}

/// A `(core type $id ...)` inside a Component Model.
pub struct CoreTypeDef {
    pub span: Span,
    pub id: Id?,
    pub kind: CoreTypeDefKind,
    pub def_type: TypeDef?,
    pub module_decls: ManagedVec<ModuleTypeDecl>,

    pub static fn initDefType(span: Span, id: Id?, td: TypeDef): CoreTypeDef {
        return CoreTypeDef {
            span: span,
            id: id,
            kind: CoreTypeDefKind.DefType,
            def_type: td,
            module_decls: ManagedVec<ModuleTypeDecl>.init(std.heap.page_allocator),
        };
    }

    pub static fn initModule(span: Span, id: Id?): CoreTypeDef {
        return CoreTypeDef {
            span: span,
            id: id,
            kind: CoreTypeDefKind.Module,
            def_type: null,
            module_decls: ManagedVec<ModuleTypeDecl>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.def_type != null) _.def_type.?.deinit(alloc);
        let i: usize = 0;
        while (i < _.module_decls.items.len) {
            _.module_decls.items[i].deinit(alloc);
            i += 1;
        }
        _.module_decls.deinit();
    }
}

/// Component type-use: either `(type $idx)` or inline `ComponentFuncType`.
pub struct ComponentTypeUse {
    pub index: Index?,
    pub inline_func: ComponentFuncType?,

    pub static fn empty(): ComponentTypeUse {
        return ComponentTypeUse {
            index: null,
            inline_func: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.inline_func != null) {
            _.inline_func.?.deinit(alloc);
            _.inline_func = null;
        }
    }
}

// ============================================================================
// Component Model Type Parsers
// ============================================================================

/// Parses a `ComponentValType` (primitive keyword or `$type_idx`).
pub fn parseComponentValType(p: *Parser): ComponentValType! {
    if (prim := tryParsePrimitiveValType(p)) {
        return ComponentValType.fromPrim(prim);
    }
    if (p.peekIndex()) {
        return ComponentValType.fromRef(try p.parseIndex());
    }
    p.fail("expected component value type or type index");
    return error.UnexpectedToken;
}

/// Parses a `ComponentDefinedType` (primitive or parenthesized `record`/`variant`/`list`/`tuple`/`flags`/`enum`/`option`/`result`/`own`/`borrow`/`future`/`stream`).
pub fn parseComponentDefinedType(p: *Parser): ComponentDefinedType! {
    const alloc = p.alloc();
    if (prim := tryParsePrimitiveValType(p)) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Primitive);
        dt.prim = prim;
        return dt;
    }

    let sub = try p.enterParens();
    if (sub.tryParseKeyword("record")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Record);
        dt.fields.alloc = alloc;
        errdefer dt.deinit(alloc);
        while (!sub.isEmpty()) {
            let fsub = try sub.enterParens();
            * = try fsub.parseKeyword("field");
            const fname = try fsub.parseString();
            const fty = try parseComponentValType(&fsub);
            try fsub.expectEmpty();
            try dt.fields.push(RecordField { name: fname, ty: fty });
        }
        return dt;
    }

    if (sub.tryParseKeyword("variant")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Variant);
        dt.cases.alloc = alloc;
        errdefer dt.deinit(alloc);
        while (!sub.isEmpty()) {
            let csub = try sub.enterParens();
            * = try csub.parseKeyword("case");
            const cname = try csub.parseString();
            let cty: ComponentValType? = null;
            if (!csub.isEmpty() && !csub.peek2Keyword("refines")) {
                cty = try parseComponentValType(&csub);
            }
            let refines: ([]const u8)? = null;
            if (csub.peek2Keyword("refines")) {
                let rsub = try csub.enterParens();
                * = try rsub.parseKeyword("refines");
                refines = try rsub.parseString();
                try rsub.expectEmpty();
            }
            try csub.expectEmpty();
            try dt.cases.push(VariantCase { name: cname, ty: cty, refines: refines });
        }
        return dt;
    }

    if (sub.tryParseKeyword("list")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.List);
        dt.elem_ty = try parseComponentValType(&sub);
        if (sub.peekInteger()) {
            dt.kind = ComponentDefinedTypeKind.FixedSizeList;
            dt.fixed_len = try sub.parseU32();
        }
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("tuple")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Tuple);
        dt.tuple_types.alloc = alloc;
        errdefer dt.deinit(alloc);
        while (!sub.isEmpty()) {
            try dt.tuple_types.push(try parseComponentValType(&sub));
        }
        return dt;
    }

    if (sub.tryParseKeyword("flags")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Flags);
        dt.names.alloc = alloc;
        errdefer dt.deinit(alloc);
        while (!sub.isEmpty()) {
            try dt.names.push(try sub.parseString());
        }
        return dt;
    }

    if (sub.tryParseKeyword("enum")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Enum);
        dt.names.alloc = alloc;
        errdefer dt.deinit(alloc);
        while (!sub.isEmpty()) {
            try dt.names.push(try sub.parseString());
        }
        return dt;
    }

    if (sub.tryParseKeyword("option")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Option);
        dt.elem_ty = try parseComponentValType(&sub);
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("result")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Result);
        if (!sub.isEmpty() && !sub.peek2Keyword("error")) {
            dt.elem_ty = try parseComponentValType(&sub);
        }
        if (sub.peek2Keyword("error")) {
            let esub = try sub.enterParens();
            * = try esub.parseKeyword("error");
            dt.err_ty = try parseComponentValType(&esub);
            try esub.expectEmpty();
        }
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("own")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Own);
        dt.resource_idx = try sub.parseIndex();
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("borrow")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Borrow);
        dt.resource_idx = try sub.parseIndex();
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("future")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Future);
        if (!sub.isEmpty()) {
            dt.elem_ty = try parseComponentValType(&sub);
        }
        try sub.expectEmpty();
        return dt;
    }

    if (sub.tryParseKeyword("stream")) {
        let dt = ComponentDefinedType.empty(ComponentDefinedTypeKind.Stream);
        if (!sub.isEmpty()) {
            dt.elem_ty = try parseComponentValType(&sub);
        }
        try sub.expectEmpty();
        return dt;
    }

    sub.fail("unknown component defined type");
    return error.UnexpectedToken;
}

/// Parses a `ComponentFuncType` interior (after `func` keyword).
pub fn parseComponentFuncTypeBody(p: *Parser): ComponentFuncType! {
    const alloc = p.alloc();
    let ft = ComponentFuncType.init();
    ft.params.alloc = alloc;
    errdefer ft.deinit(alloc);

    if (p.tryParseKeyword("async")) {
        ft.is_async = true;
    }

    while (p.peek2Keyword("param")) {
        let psub = try p.enterParens();
        * = try psub.parseKeyword("param");
        const pname = try psub.parseString();
        const pty = try parseComponentValType(&psub);
        try psub.expectEmpty();
        try ft.params.push(ComponentParam { name: pname, ty: pty });
    }

    if (p.peek2Keyword("result")) {
        let rsub = try p.enterParens();
        * = try rsub.parseKeyword("result");
        ft.result = try parseComponentValType(&rsub);
        try rsub.expectEmpty();
    }

    return ft;
}

/// Parses a `ComponentTypeUse` (`(type $idx)` or inline `(param ...)* (result ...)`).
pub fn parseComponentTypeUse(p: *Parser): ComponentTypeUse! {
    const alloc = p.alloc();
    let tu = ComponentTypeUse.empty();
    errdefer tu.deinit(alloc);

    if (p.peek2Keyword("type")) {
        let tsub = try p.enterParens();
        * = try tsub.parseKeyword("type");
        tu.index = try tsub.parseIndex();
        try tsub.expectEmpty();
        return tu;
    }

    if (p.peekKeyword("async") || p.peek2Keyword("param") || p.peek2Keyword("result")) {
        tu.inline_func = try parseComponentFuncTypeBody(p);
    }
    return tu;
}

/// Parses a `TypeBounds`: `(eq $t)` or `(sub resource)`.
pub fn parseTypeBounds(p: *Parser): TypeBounds! {
    let sub = try p.enterParens();
    if (sub.tryParseKeyword("eq")) {
        const idx = try sub.parseIndex();
        try sub.expectEmpty();
        return TypeBounds.eq(idx);
    }
    if (sub.tryParseKeyword("sub")) {
        * = try sub.parseKeyword("resource");
        try sub.expectEmpty();
        return TypeBounds.subResource();
    }
    sub.fail("expected '(eq $type)' or '(sub resource)' type bounds");
    return error.UnexpectedToken;
}

/// Parses a `(type [$id] ...)` component field body (after `type` keyword).
pub fn parseComponentTypeDefBody(p: *Parser, span: Span): ComponentTypeDef! {
    const alloc = p.alloc();
    const id = try p.tryParseId();

    if (p.peek2Keyword("func")) {
        let fsub = try p.enterParens();
        * = try fsub.parseKeyword("func");
        const ft = try parseComponentFuncTypeBody(&fsub);
        try fsub.expectEmpty();
        try p.expectEmpty();
        let td = ComponentTypeDef.init(span, id, ComponentTypeDefKind.Func);
        td.func = ft;
        return td;
    }

    if (p.peek2Keyword("resource")) {
        let rsub = try p.enterParens();
        * = try rsub.parseKeyword("resource");
        let res = ResourceType { rep_i32: true, dtor: null };
        if (rsub.peek2Keyword("rep")) {
            let repsub = try rsub.enterParens();
            * = try repsub.parseKeyword("rep");
            * = try repsub.parseKeyword("i32");
            try repsub.expectEmpty();
        }
        if (rsub.peek2Keyword("dtor")) {
            let dsub = try rsub.enterParens();
            * = try dsub.parseKeyword("dtor");
            let fsub = try dsub.enterParens();
            * = try fsub.parseKeyword("func");
            res.dtor = try fsub.parseIndex();
            try fsub.expectEmpty();
            try dsub.expectEmpty();
        }
        try rsub.expectEmpty();
        try p.expectEmpty();
        let td = ComponentTypeDef.init(span, id, ComponentTypeDefKind.Resource);
        td.resource = res;
        return td;
    }

    if (p.peek2Keyword("instance") || p.peek2Keyword("component")) {
        const is_comp = p.peek2Keyword("component");
        let isub = try p.enterParens();
        * = try isub.parseAnyKeyword();
        let decl_cnt: u32 = 0;
        while (!isub.isEmpty()) {
            try isub.skipBalanced();
            decl_cnt += 1;
        }
        try p.expectEmpty();
        let td = ComponentTypeDef.init(span, id, if (is_comp) ComponentTypeDefKind.Component else ComponentTypeDefKind.Instance);
        td.decl_count = decl_cnt;
        return td;
    }

    const defined = try parseComponentDefinedType(p);
    try p.expectEmpty();
    let td = ComponentTypeDef.init(span, id, ComponentTypeDefKind.Defined);
    td.defined = defined;
    * = alloc;
    return td;
}

/// Parses a `(core type [$id] ...)` field body (after `core` and `type` keywords).
pub fn parseCoreTypeDefBody(p: *Parser, span: Span): CoreTypeDef! {
    const alloc = p.alloc();
    const id = try p.tryParseId();

    if (p.peek2Keyword("module")) {
        let msub = try p.enterParens();
        * = try msub.parseKeyword("module");
        let ct = CoreTypeDef.initModule(span, id);
        ct.module_decls.alloc = alloc;
        errdefer ct.deinit(alloc);
        while (!msub.isEmpty()) {
            let dsub = try msub.enterParens();
            const dspan = dsub.curSpan();
            if (dsub.tryParseKeyword("type")) {
                const td = try parseTypeDefBody(&dsub, dspan);
                try ct.module_decls.push(ModuleTypeDecl {
                    kind: ModuleTypeDeclKind.Type,
                    module_name: "",
                    field_name: "",
                    item_sig: null,
                    type_def: td,
                });
            } else if (dsub.tryParseKeyword("import")) {
                const mname = try dsub.parseString();
                const fname = try dsub.parseString();
                const sig = try parseItemSig(&dsub);
                try dsub.expectEmpty();
                try ct.module_decls.push(ModuleTypeDecl {
                    kind: ModuleTypeDeclKind.Import,
                    module_name: mname,
                    field_name: fname,
                    item_sig: sig,
                    type_def: null,
                });
            } else if (dsub.tryParseKeyword("export")) {
                const ename = try dsub.parseString();
                const sig = try parseItemSig(&dsub);
                try dsub.expectEmpty();
                try ct.module_decls.push(ModuleTypeDecl {
                    kind: ModuleTypeDeclKind.Export,
                    module_name: "",
                    field_name: ename,
                    item_sig: sig,
                    type_def: null,
                });
            } else {
                while (!dsub.isEmpty()) {
                    try dsub.skipBalanced();
                }
            }
        }
        try p.expectEmpty();
        return ct;
    }

    const td = try parseTypeDefBody(p, span);
    return CoreTypeDef.initDefType(span, id, td);
}

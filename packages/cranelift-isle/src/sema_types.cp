// Semantic analysis: IDs, built-in types, type definitions, and `TypeEnv`.
// Ported from `crates.io/cranelift-isle@0.138.1/src/sema.rs` (Part 1: TypeEnv & Types).

const std = @import("std");
import { ManagedVec, ManagedAutoMap, ManagedStringMap } from "cap:col";

import { Pos } from "./files.cp";
import { IsleError, Span } from "./error.cp";
import {
    Def,
    DefKind,
    Ident,
    Type as AstType,
    TypeValueKind as AstTypeValueKind,
    Fields as AstFields,
    StructFields as AstStructFields,
    TupleFields as AstTupleFields,
    Variant as AstVariant,
    ExternKind as AstExternKind,
} from "./ast.cp";

/// The id of an interned symbol.
pub type Sym = usize;
/// The id of an interned type inside `TypeEnv`.
pub type TypeId = usize;
/// The id of a variant inside an enum.
pub type VariantId = usize;
/// The id of a field inside a struct or enum variant.
pub type FieldId = usize;
/// The id of an interned term inside `TermEnv`.
pub type TermId = usize;
/// The id of an interned rule inside `TermEnv`.
pub type RuleId = usize;
/// The id of a bound variable inside `Bindings` / `SemaRule`.
pub type VarId = usize;

/// Built-in fixed-width integer type.
pub enum IntType {
    U8,
    U16,
    U32,
    U64,
    U128,
    USize,
    I8,
    I16,
    I32,
    I64,
    I128,
    ISize,
}

/// Return the canonical ISLE/Rust name of an `IntType`.
pub fn intTypeName(it: IntType): []const u8 {
    switch (it) {
        .U8 => return "u8",
        .U16 => return "u16",
        .U32 => return "u32",
        .U64 => return "u64",
        .U128 => return "u128",
        .USize => return "usize",
        .I8 => return "i8",
        .I16 => return "i16",
        .I32 => return "i32",
        .I64 => return "i64",
        .I128 => return "i128",
        .ISize => return "isize",
    }
}

/// Return `true` if the integer type is signed.
pub fn intTypeIsSigned(it: IntType): bool {
    switch (it) {
        .U8, .U16, .U32, .U64, .U128, .USize => return false,
        .I8, .I16, .I32, .I64, .I128, .ISize => return true,
    }
}

/// Built-in type discriminant.
pub enum BuiltinTypeKind {
    Bool,
    Int,
}

/// A built-in type always in scope in ISLE.
pub struct BuiltinType {
    pub kind: BuiltinTypeKind = BuiltinTypeKind.Bool;
    pub int_ty: IntType = IntType.U8;

    pub static fn boolTy(): BuiltinType {
        return BuiltinType { kind: BuiltinTypeKind.Bool };
    }

    pub static fn intTy(it: IntType): BuiltinType {
        return BuiltinType {
            kind: BuiltinTypeKind.Int,
            int_ty: it,
        };
    }

    /// Return the built-in type's name.
    pub fn name(): []const u8 {
        if (_.kind == .Bool) return "bool";
        return intTypeName(_.int_ty);
    }

    /// Return the built-in type's canonical `TypeId` index.
    pub fn toUsize(): usize {
        if (_.kind == .Bool) return 0;
        return @intFromEnum(_.int_ty) + 1;
    }

    /// Check equality with another `BuiltinType`.
    pub fn eql(other: BuiltinType): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Bool) return true;
        return _.int_ty == other.int_ty;
    }
}

/// Canonical `TypeId` constants for all 13 built-in types.
pub const TYPE_ID_BOOL: TypeId = 0;
pub const TYPE_ID_U8: TypeId = 1;
pub const TYPE_ID_U16: TypeId = 2;
pub const TYPE_ID_U32: TypeId = 3;
pub const TYPE_ID_U64: TypeId = 4;
pub const TYPE_ID_U128: TypeId = 5;
pub const TYPE_ID_USIZE: TypeId = 6;
pub const TYPE_ID_I8: TypeId = 7;
pub const TYPE_ID_I16: TypeId = 8;
pub const TYPE_ID_I32: TypeId = 9;
pub const TYPE_ID_I64: TypeId = 10;
pub const TYPE_ID_I128: TypeId = 11;
pub const TYPE_ID_ISIZE: TypeId = 12;
pub const BUILTIN_TYPE_COUNT: usize = 13;

/// Return the `BuiltinType` for a built-in index `0..12`.
pub fn builtinTypeAt(idx: usize): BuiltinType {
    switch (idx) {
        0 => return BuiltinType.boolTy(),
        1 => return BuiltinType.intTy(IntType.U8),
        2 => return BuiltinType.intTy(IntType.U16),
        3 => return BuiltinType.intTy(IntType.U32),
        4 => return BuiltinType.intTy(IntType.U64),
        5 => return BuiltinType.intTy(IntType.U128),
        6 => return BuiltinType.intTy(IntType.USize),
        7 => return BuiltinType.intTy(IntType.I8),
        8 => return BuiltinType.intTy(IntType.I16),
        9 => return BuiltinType.intTy(IntType.I32),
        10 => return BuiltinType.intTy(IntType.I64),
        11 => return BuiltinType.intTy(IntType.I128),
        else => return BuiltinType.intTy(IntType.ISize),
    }
}

/// One named field of a semantic struct or enum variant.
pub struct SemaStructField {
    pub name: Sym = 0;
    pub id: FieldId = 0;
    pub ty: TypeId = 0;
}

/// A list of named fields of a semantic struct.
pub struct SemaStructFields {
    pub fields: ManagedVec<SemaStructField> = ManagedVec<SemaStructField>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !SemaStructFields {
        let out = ManagedVec<SemaStructField>.init(alloc);
        try out.appendSlice(_.fields.items);
        return SemaStructFields { fields: out };
    }
}

/// One unnamed field of a semantic tuple.
pub struct SemaTupleField {
    pub id: FieldId = 0;
    pub ty: TypeId = 0;
}

/// A list of unnamed fields of a semantic tuple.
pub struct SemaTupleFields {
    pub fields: ManagedVec<SemaTupleField> = ManagedVec<SemaTupleField>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !SemaTupleFields {
        let out = ManagedVec<SemaTupleField>.init(alloc);
        try out.appendSlice(_.fields.items);
        return SemaTupleFields { fields: out };
    }
}

/// Discriminant for `SemaFields`.
pub enum SemaFieldsKind {
    Unit,
    Struct,
    Tuple,
}

/// Semantic fields of a struct or enum variant.
pub struct SemaFields {
    pub kind: SemaFieldsKind = SemaFieldsKind.Unit;
    pub struct_fields: SemaStructFields = SemaStructFields {},
    pub tuple_fields: SemaTupleFields = SemaTupleFields {},

    pub static fn unit(): SemaFields {
        return SemaFields { kind: SemaFieldsKind.Unit };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Unit => {},
            .Struct => _.struct_fields.deinit(alloc),
            .Tuple => _.tuple_fields.deinit(alloc),
        }
    }

    /// Collect all field `TypeId`s in declaration order.
    pub fn types(alloc: std.mem.Allocator): !ManagedVec<TypeId> {
        let out = ManagedVec<TypeId>.init(alloc);
        switch (_.kind) {
            .Unit => {},
            .Struct => {
                for (f of _.struct_fields.fields.items) {
                    try out.push(f.ty);
                }
            },
            .Tuple => {
                for (f of _.tuple_fields.fields.items) {
                    try out.push(f.ty);
                }
            },
        }
        return out;
    }

    /// Return the number of fields.
    pub fn len(): usize {
        switch (_.kind) {
            .Unit => return 0,
            .Struct => return _.struct_fields.fields.items.len,
            .Tuple => return _.tuple_fields.fields.items.len,
        }
    }
}

/// A variant of a semantic enum type.
pub struct SemaVariant {
    pub name: Sym = 0;
    pub fullname: Sym = 0;
    pub id: VariantId = 0;
    pub fields: SemaFields = SemaFields {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.fields.deinit(alloc);
    }
}

/// Discriminant for semantic `SemaType`.
pub enum SemaTypeKind {
    Builtin,
    Primitive,
    Enum,
    Struct,
}

/// A semantic type definition in `TypeEnv`.
pub struct SemaType {
    pub kind: SemaTypeKind = SemaTypeKind.Builtin;
    pub id: TypeId = 0;
    pub name_sym: Sym = 0;
    pub builtin: BuiltinType = BuiltinType {};
    pub is_extern: bool = false;
    pub is_nodebug: bool = false;
    pub variants: ManagedVec<SemaVariant> = ManagedVec<SemaVariant>.init(std.heap.page_allocator);
    pub fields: SemaFields = SemaFields {},
    pub pos: Pos = Pos.defaultPos();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Enum => {
                let i: usize = 0;
                while (i < _.variants.items.len) {
                    _.variants.items[i].deinit(alloc);
                    i += 1;
                }
                _.variants.deinit();
            },
            .Struct => _.fields.deinit(alloc),
            else => {},
        }
    }

    /// Return the type's name string.
    pub fn name(tyenv: *const TypeEnv): []const u8 {
        if (_.kind == .Builtin) {
            return _.builtin.name();
        }
        return tyenv.symName(_.name_sym);
    }

    /// Return the source position where this type was defined, or `null` for built-ins.
    pub fn declPos(): Pos? {
        if (_.kind == .Builtin) return null;
        return _.pos;
    }

    /// Return `true` if this is a primitive external type.
    pub fn isPrim(): bool {
        return _.kind == .Primitive;
    }

    /// Return `true` if this is a built-in integer type.
    pub fn isInt(): bool {
        return _.kind == .Builtin and _.builtin.kind == .Int;
    }

    /// Return `true` if this is a built-in `bool` type.
    pub fn isBool(): bool {
        return _.kind == .Builtin and _.builtin.kind == .Bool;
    }
}

/// Result of constructing a `TypeEnv` from AST definitions.
pub struct TypeEnvResult {
    pub ok: bool = true;
    pub tyenv: TypeEnv = TypeEnv {},
    pub errors: ManagedVec<IsleError> = ManagedVec<IsleError>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tyenv.deinit(alloc);
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(alloc);
            i += 1;
        }
        _.errors.deinit();
    }
}

/// The type environment: tracks interned symbols, type definitions, and constant types.
pub struct TypeEnv {
    /// Arena of interned symbol names, indexed by `Sym`.
    pub syms: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator);
    /// Map of interned symbol string to `Sym`.
    pub sym_map: ManagedStringMap<Sym> = ManagedStringMap<Sym>.init(std.heap.page_allocator);
    /// Arena of type definitions, indexed by `TypeId`.
    pub types: ManagedVec<SemaType> = ManagedVec<SemaType>.init(std.heap.page_allocator);
    /// Map from a type name `Sym` to its `TypeId`.
    pub type_map: ManagedAutoMap<Sym, TypeId> = ManagedAutoMap<Sym, TypeId>.init(std.heap.page_allocator);
    /// Types of external constant symbols.
    pub const_types: ManagedAutoMap<Sym, TypeId> = ManagedAutoMap<Sym, TypeId>.init(std.heap.page_allocator);
    /// Accumulated type errors during semantic analysis.
    pub errors: ManagedVec<IsleError> = ManagedVec<IsleError>.init(std.heap.page_allocator);

    /// Initialize a default `TypeEnv` pre-populated with all 13 built-in types.
    pub static fn initDefault(alloc: std.mem.Allocator): !TypeEnv {
        let env = TypeEnv {
            syms: ManagedVec<[]u8>.init(alloc),
            sym_map: ManagedStringMap<Sym>.init(alloc),
            types: ManagedVec<SemaType>.init(alloc),
            type_map: ManagedAutoMap<Sym, TypeId>.init(alloc),
            const_types: ManagedAutoMap<Sym, TypeId>.init(alloc),
            errors: ManagedVec<IsleError>.init(alloc),
        };
        errdefer env.deinit(alloc);

        let idx: usize = 0;
        while (idx < BUILTIN_TYPE_COUNT) {
            const bt = builtinTypeAt(idx);
            const dup = try unsafe { alloc.dupe(u8, bt.name()) };
            errdefer { unsafe { alloc.free(dup); } }
            try env.syms.push(dup);
            try env.sym_map.put(dup, idx);
            try env.types.push(SemaType {
                kind: SemaTypeKind.Builtin,
                id: idx,
                name_sym: idx,
                builtin: bt,
            });
            try env.type_map.put(idx, idx);
            idx += 1;
        }
        return env;
    }

    /// Free all owned memory in this `TypeEnv`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sym_map.deinit();
        for (s of _.syms.items) {
            unsafe { alloc.free(s); }
        }
        _.syms.deinit();

        let i: usize = 0;
        while (i < _.types.items.len) {
            _.types.items[i].deinit(alloc);
            i += 1;
        }
        _.types.deinit();
        _.type_map.deinit();
        _.const_types.deinit();

        i = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(alloc);
            i += 1;
        }
        _.errors.deinit();
    }

    /// Return the string name of an interned symbol.
    pub fn symName(sym: Sym): []const u8 {
        if (sym < _.syms.items.len) {
            return _.syms.items[sym];
        }
        return "<unknown>";
    }

    /// Intern a string slice, creating a new `Sym` if not already present.
    pub fn internStr(*_, alloc: std.mem.Allocator, name: []const u8): !Sym {
        if (existing := _.sym_map.get(name)) {
            return existing;
        }
        if (_.syms.capacity() == 0) _.syms.alloc = alloc;
        if (_.sym_map.capacity() == 0) _.sym_map.alloc = alloc;
        const s: Sym = _.syms.items.len;
        const dup = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.syms.push(dup);
        try _.sym_map.put(dup, s);
        return s;
    }

    /// Intern an `ast.Ident`, creating a new `Sym` if not already present.
    pub fn internMut(*_, alloc: std.mem.Allocator, ident: Ident): !Sym {
        return _.internStr(alloc, ident.name);
    }

    /// Look up an existing `Sym` by string slice without mutating.
    pub fn lookupSym(name: []const u8): Sym? {
        return _.sym_map.get(name);
    }

    /// Look up an existing `Sym` for an `ast.Ident`.
    pub fn intern(ident: Ident): Sym? {
        return _.sym_map.get(ident.name);
    }

    /// Look up a `TypeId` by `ast.Ident`.
    pub fn getTypeByName(ident: Ident): TypeId? {
        const sym = _.intern(ident) orelse return null;
        return _.type_map.get(sym);
    }

    /// Look up a `TypeId` by string name.
    pub fn getTypeByStr(name: []const u8): TypeId? {
        const sym = _.lookupSym(name) orelse return null;
        return _.type_map.get(sym);
    }

    /// Report a `TypeError` at `pos` with `msg`.
    pub fn reportError(*_, alloc: std.mem.Allocator, pos: Pos, msg: []const u8): !void {
        if (_.errors.capacity() == 0) _.errors.alloc = alloc;
        try _.errors.push(try IsleError.typeError(alloc, msg, Span.newSingle(pos)));
    }

    /// Take accumulated errors out of `TypeEnv` and reset `_.errors` to empty.
    pub fn takeErrors(*_): ManagedVec<IsleError> {
        const out = _.errors;
        _.errors = ManagedVec<IsleError>.init(_.errors.alloc);
        return out;
    }

    /// Construct a `TypeEnv` from parsed AST definitions.
    pub static fn fromAst(alloc: std.mem.Allocator, defs: []const Def): !TypeEnvResult {
        let tyenv = try TypeEnv.initDefault(alloc);
        errdefer tyenv.deinit(alloc);

        // Pass 1: assign TypeIds to all type declarations.
        for (def of defs) {
            if (def.kind == .Type) {
                const td = &def.ty;
                const tid: TypeId = tyenv.type_map.count();
                const name = try tyenv.internMut(alloc, td.name);
                if (existing := tyenv.type_map.get(name)) {
                    const msg = try std.fmt.allocPrint(alloc, "Type with name '{s}' defined more than once", .{td.name.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, td.pos, msg);
                    if (existing < tyenv.types.items.len) {
                        if (prev_pos := tyenv.types.items[existing].declPos()) {
                            const m2 = try std.fmt.allocPrint(alloc, "Type with name '{s}' already defined here", .{td.name.name});
                            defer { unsafe { alloc.free(m2); } }
                            try tyenv.reportError(alloc, prev_pos, m2);
                        } else {
                            const m2 = try std.fmt.allocPrint(alloc, "Type with name '{s}' is a built-in type", .{td.name.name});
                            defer { unsafe { alloc.free(m2); } }
                            try tyenv.reportError(alloc, td.pos, m2);
                        }
                    }
                    continue;
                }
                try tyenv.type_map.put(name, tid);
            }
        }

        // Pass 2: lower AST type declarations into SemaType entries.
        for (def of defs) {
            if (def.kind == .Type) {
                const tid: TypeId = tyenv.types.items.len;
                if (sty := try tyenv.typeFromAst(alloc, tid, &def.ty)) {
                    try tyenv.types.push(sty);
                }
            }
        }

        // Pass 3: collect extern constant types.
        for (def of defs) {
            if (def.kind == .Extern and def.ext.kind == .Const) {
                const c_ty = tyenv.getTypeByName(def.ext.func) orelse {
                    try tyenv.reportError(alloc, def.ext.pos, "Unknown type for constant");
                    continue;
                };
                const c_name = try tyenv.internMut(alloc, def.ext.term);
                try tyenv.const_types.put(c_name, c_ty);
            }
        }

        if (tyenv.errors.items.len > 0) {
            const errs = tyenv.takeErrors();
            return TypeEnvResult {
                ok: false,
                tyenv: tyenv,
                errors: errs,
            };
        }

        return TypeEnvResult {
            ok: true,
            tyenv: tyenv,
            errors: ManagedVec<IsleError>.init(alloc),
        };
    }

    fn typeFromAst(*_, alloc: std.mem.Allocator, tid: TypeId, ty: *const AstType): !SemaType? {
        const name = _.intern(ty.name) orelse return null;
        switch (ty.ty.kind) {
            .Primitive => {
                if (ty.is_nodebug) {
                    try _.reportError(alloc, ty.pos, "primitive types cannot be marked `nodebug`");
                    return null;
                }
                if (ty.is_extern) {
                    try _.reportError(alloc, ty.pos, "primitive types cannot be marked `extern`");
                    return null;
                }
                const prim_sym = try _.internMut(alloc, ty.ty.primitive_ident);
                return SemaType {
                    kind: SemaTypeKind.Primitive,
                    id: tid,
                    name_sym: prim_sym,
                    pos: ty.pos,
                };
            },
            .Enum => {
                if (ty.is_extern and ty.is_nodebug) {
                    try _.reportError(alloc, ty.pos, "external types cannot be marked `nodebug`");
                    return null;
                }
                let variants = ManagedVec<SemaVariant>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < variants.items.len) {
                        variants.items[j].deinit(alloc);
                        j += 1;
                    }
                    variants.deinit();
                }
                for (v of ty.ty.variants.items) {
                    let combined = try AstVariant.fullName(alloc, ty.name, v.name);
                    defer combined.deinit(alloc);
                    const fullname = try _.internMut(alloc, combined);
                    const vname = try _.internMut(alloc, v.name);
                    const vid: VariantId = variants.items.len;

                    let dup = false;
                    for (existing of variants.items) {
                        if (existing.name == vname) {
                            dup = true;
                            break;
                        }
                    }
                    if (dup) {
                        const msg = try std.fmt.allocPrint(alloc, "Duplicate variant name in type: '{s}'", .{v.name.name});
                        defer { unsafe { alloc.free(msg); } }
                        try _.reportError(alloc, v.pos, msg);
                        let j: usize = 0;
                        while (j < variants.items.len) {
                            variants.items[j].deinit(alloc);
                            j += 1;
                        }
                        variants.deinit();
                        return null;
                    }

                    const fields_opt = try _.fieldsFromAst(alloc, &v.fields, v.name.name);
                    const sfields = fields_opt orelse {
                        let j: usize = 0;
                        while (j < variants.items.len) {
                            variants.items[j].deinit(alloc);
                            j += 1;
                        }
                        variants.deinit();
                        return null;
                    };
                    try variants.push(SemaVariant {
                        name: vname,
                        fullname: fullname,
                        id: vid,
                        fields: sfields,
                        pos: v.pos,
                    });
                }
                return SemaType {
                    kind: SemaTypeKind.Enum,
                    id: tid,
                    name_sym: name,
                    is_extern: ty.is_extern,
                    is_nodebug: ty.is_nodebug,
                    variants: variants,
                    pos: ty.pos,
                };
            },
            .Struct => {
                if (ty.is_extern and ty.is_nodebug) {
                    try _.reportError(alloc, ty.pos, "external types cannot be marked `nodebug`");
                    return null;
                }
                const fields_opt = try _.fieldsFromAst(alloc, &ty.ty.struct_fields, null);
                const sfields = fields_opt orelse return null;
                return SemaType {
                    kind: SemaTypeKind.Struct,
                    id: tid,
                    name_sym: name,
                    is_extern: ty.is_extern,
                    is_nodebug: ty.is_nodebug,
                    fields: sfields,
                    pos: ty.pos,
                };
            },
        }
    }

    fn fieldsFromAst(*_, alloc: std.mem.Allocator, fields: *const AstFields, variant_name: ([]const u8)?): !SemaFields? {
        switch (fields.kind) {
            .Unit => return SemaFields.unit(),
            .Struct => {
                const sf_opt = try _.structFieldsFromAst(alloc, &fields.struct_fields, variant_name);
                const sf = sf_opt orelse return null;
                return SemaFields {
                    kind: SemaFieldsKind.Struct,
                    struct_fields: sf,
                };
            },
            .Tuple => {
                const tf_opt = try _.tupleFieldsFromAst(alloc, &fields.tuple_fields, variant_name);
                const tf = tf_opt orelse return null;
                return SemaFields {
                    kind: SemaFieldsKind.Tuple,
                    tuple_fields: tf,
                };
            },
        }
    }

    fn structFieldsFromAst(*_, alloc: std.mem.Allocator, fields: *const AstStructFields, variant_name: ([]const u8)?): !SemaStructFields? {
        let out = ManagedVec<SemaStructField>.init(alloc);

        for (field of fields.fields.items) {
            const fname = try _.internMut(alloc, field.name);
            let dup = false;
            for (existing of out.items) {
                if (existing.name == fname) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                if (vname := variant_name) {
                    const msg = try std.fmt.allocPrint(alloc, "Duplicate field name '{s}' in variant '{s}' of type", .{ field.name.name, vname });
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.pos, msg);
                } else {
                    const msg = try std.fmt.allocPrint(alloc, "Duplicate field name '{s}'", .{field.name.name});
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.pos, msg);
                }
                out.deinit();
                return null;
            }

            const ftid = _.getTypeByName(field.ty) orelse {
                if (vname := variant_name) {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown type '{s}' for field '{s}' in variant '{s}'", .{ field.ty.name, field.name.name, vname });
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.ty.pos, msg);
                } else {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown type '{s}' for field '{s}'", .{ field.ty.name, field.name.name });
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.ty.pos, msg);
                }
                out.deinit();
                return null;
            };

            try out.push(SemaStructField {
                name: fname,
                id: out.items.len,
                ty: ftid,
            });
        }
        return SemaStructFields { fields: out };
    }

    fn tupleFieldsFromAst(*_, alloc: std.mem.Allocator, fields: *const AstTupleFields, variant_name: ([]const u8)?): !SemaTupleFields? {
        let out = ManagedVec<SemaTupleField>.init(alloc);

        for (field of fields.fields.items) {
            const ftid = _.getTypeByName(field.ty) orelse {
                if (vname := variant_name) {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown type '{s}' for tuple field '{d}' in variant '{s}'", .{ field.ty.name, field.index, vname });
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.ty.pos, msg);
                } else {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown type '{s}' for tuple field '{d}'", .{ field.ty.name, field.index });
                    defer { unsafe { alloc.free(msg); } }
                    try _.reportError(alloc, field.ty.pos, msg);
                }
                out.deinit();
                return null;
            };
            try out.push(SemaTupleField {
                id: out.items.len,
                ty: ftid,
            });
        }
        return SemaTupleFields { fields: out };
    }
}

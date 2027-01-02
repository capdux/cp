// MSL core writer state, Metal header, packed/array/buffer-length types,
// struct/type/constant/global emission, literals, const expressions, and barriers.
// Ported from `naga-31.0.1/src/back/msl/writer.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Handle, Arena, UniqueArena, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    StorageFormat,
    MemoryDecorations,
    ImageDimension,
    ImageClass,
    StructMember,
    BuiltIn,
    Binding,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    GlobalVariable,
    LocalVariable,
    AtomicFunction,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    Module,
    Barrier,
    GlobalUse,
    ShaderStage,
    PredeclaredType,
} from "./ir_stmt.cp";
import { NameKey, NameMap, Namer, EntryPointIndex } from "./proc_namer.cp";
import { Layouter } from "./proc_layouter.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import { INDENT, Level, ContinueCtx } from "./back_common.cp";
import {
    MSL_NAMESPACE,
    WRAPPED_ARRAY_FIELD,
    ATOMIC_COMP_EXCH_FUNCTION,
    MODF_FUNCTION,
    FREXP_FUNCTION,
    ARGUMENT_BUFFER_WRAPPER_STRUCT,
    EXTERNAL_TEXTURE_WRAPPER_STRUCT,
    MslVersion,
    BoundsCheckPolicy,
    BoundsCheckPolicies,
    PipelineOptions,
    FunctionOrigin,
    WrappedFunction,
    WrappedFunctionSet,
    MslError,
} from "./back_msl_types.cp";

/// Metal raytracing namespace (`metal::raytracing`).
pub const RT_NAMESPACE: string = "metal::raytracing";

/// Metal raytracing intersection query type string.
pub const METAL_INTERSECTOR_TY: string = "metal::raytracing::intersection_query<metal::raytracing::instancing, metal::raytracing::triangle_data>";

/// Named baked expression entry `(Handle(Expression), owned name)`.
pub struct ExprNameEntry {
    handle: Handle(Expression),
    name: []u8,
}

/// Map from `Handle(Expression)` to baked variable name string.
pub struct ExprNameMap {
    entries: ManagedVec<ExprNameEntry> = ManagedVec<ExprNameEntry>.init(std.heap.page_allocator),

    pub static fn init(): ExprNameMap {
        return ExprNameMap{
            entries: ManagedVec<ExprNameEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.name); }
        }
        _.entries.deinit();
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.name); }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn put(*_, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): void! {
        for (*e of _.entries.items) {
            if (e.handle.eql(handle)) {
                unsafe { allocator.free(e.name); }
                e.name = name;
                return;
            }
        }
        try _.entries.push(ExprNameEntry{ handle: handle, name: name });
    }

    pub fn get(handle: Handle(Expression)): string? {
        for (e of _.entries.items) {
            if (e.handle.eql(handle)) {
                return e.name;
            }
        }
        return null;
    }

    pub fn remove(*_, handle: Handle(Expression)): ([]u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].handle.eql(handle)) {
                if (removed := _.entries.orderedRemove(i)) {
                    return removed.name;
                }
            }
            i += 1;
        }
        return null;
    }

    pub fn contains(handle: Handle(Expression)): bool {
        return _.get(handle) != null;
    }
}

/// Tracks `(struct Type handle, member index)` pairs that received explicit padding fields.
pub struct StructMemberPad {
    ty: Handle(Type),
    member_index: u32,

    pub fn eql(other: StructMemberPad): bool {
        return _.ty.eql(other.ty) && _.member_index == other.member_index;
    }
}

/// Shared mutable state for all MSL writer modules (`MslWriterCore`).
pub struct MslWriterCore {
    out: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    names: NameMap = NameMap.init(),
    namer: Namer = Namer.init(),
    named_expressions: ExprNameMap = ExprNameMap.init(),
    hoisted_loop_expressions: ExprNameMap = ExprNameMap.init(),
    need_bake_expressions: HandleSet(Expression) = HandleSet(Expression).init(),
    wrapped_functions: WrappedFunctionSet = WrappedFunctionSet.init(),
    struct_member_pads: ManagedVec<StructMemberPad> = ManagedVec<StructMemberPad>.init(std.heap.page_allocator),
    continue_ctx: ContinueCtx = ContinueCtx.init(),
    layouter: Layouter = Layouter.init(),
    put_default_constructible: bool = false,
    put_argument_buffer_wrapper: bool = false,
    put_external_texture_wrapper: bool = false,
    put_sizes_buffer_struct: bool = false,
    temp_counter: u32 = 0,

    pub static fn init(): MslWriterCore {
        return MslWriterCore{
            out: OwnedBytes.init(std.heap.page_allocator),
            names: NameMap.init(),
            namer: Namer.init(),
            named_expressions: ExprNameMap.init(),
            hoisted_loop_expressions: ExprNameMap.init(),
            need_bake_expressions: HandleSet(Expression).init(),
            wrapped_functions: WrappedFunctionSet.init(),
            struct_member_pads: ManagedVec<StructMemberPad>.init(std.heap.page_allocator),
            continue_ctx: ContinueCtx.init(),
            layouter: Layouter.init(),
            put_default_constructible: false,
            put_argument_buffer_wrapper: false,
            put_external_texture_wrapper: false,
            put_sizes_buffer_struct: false,
            temp_counter: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.out.deinit();
        _.names.deinit(allocator);
        _.namer.deinit(allocator);
        _.named_expressions.deinit(allocator);
        _.hoisted_loop_expressions.deinit(allocator);
        _.need_bake_expressions.deinit(allocator);
        _.wrapped_functions.deinit(allocator);
        _.struct_member_pads.deinit();
        _.continue_ctx.deinit(allocator);
        _.layouter.deinit(allocator);
    }

    pub fn resetState(*_, allocator: std.mem.Allocator) {
        _.out.clearRetainingCapacity();
        _.named_expressions.clear(allocator);
        _.hoisted_loop_expressions.clear(allocator);
        _.need_bake_expressions.clear();
        _.wrapped_functions.clear();
        _.struct_member_pads.clearRetainingCapacity();
        _.continue_ctx.clear();
        _.put_default_constructible = false;
        _.put_argument_buffer_wrapper = false;
        _.put_external_texture_wrapper = false;
        _.put_sizes_buffer_struct = false;
        _.temp_counter = 0;
    }

    pub fn writeStr(*_, allocator: std.mem.Allocator, s: string): void! {
        * = allocator;
        try _.out.appendSlice(s);
    }

    pub fn writeByte(*_, allocator: std.mem.Allocator, b: u8): void! {
        * = allocator;
        try _.out.appendByte(b);
    }

    pub fn writeLine(*_, allocator: std.mem.Allocator, s: string): void! {
        * = allocator;
        try _.out.appendSlice(s);
        try _.out.appendByte('\n');
    }

    pub fn writeNewline(*_, allocator: std.mem.Allocator): void! {
        * = allocator;
        try _.out.appendByte('\n');
    }

    pub fn writeLevel(*_, allocator: std.mem.Allocator, level: Level): void! {
        try level.write(allocator, &_.out);
    }

    pub fn writeU32(*_, allocator: std.mem.Allocator, val: u32): void! {
        * = allocator;
        let buf: [24]u8 = [0; 24];
        const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0";
        try _.out.appendSlice(s);
    }

    pub fn writeUsize(*_, allocator: std.mem.Allocator, val: usize): void! {
        * = allocator;
        let buf: [32]u8 = [0; 32];
        const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0";
        try _.out.appendSlice(s);
    }

    pub fn writeI32(*_, allocator: std.mem.Allocator, val: i32): void! {
        * = allocator;
        let buf: [24]u8 = [0; 24];
        const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0";
        try _.out.appendSlice(s);
    }

    pub fn writeI64(*_, allocator: std.mem.Allocator, val: i64): void! {
        * = allocator;
        let buf: [32]u8 = [0; 32];
        const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0";
        try _.out.appendSlice(s);
    }

    pub fn writeU64(*_, allocator: std.mem.Allocator, val: u64): void! {
        * = allocator;
        let buf: [32]u8 = [0; 32];
        const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0";
        try _.out.appendSlice(s);
    }

    pub fn writeHexU32(*_, allocator: std.mem.Allocator, val: u32): void! {
        * = allocator;
        let buf: [24]u8 = [0; 24];
        const s = std.fmt.bufPrint(&buf, "0x{x}", [val]) catch "0x0";
        try _.out.appendSlice(s);
    }

    pub fn getName(key: NameKey): string {
        return _.names.get(key) ?? "_unnamed";
    }

    pub fn hasStructMemberPad(ty: Handle(Type), member_index: u32): bool {
        const probe = StructMemberPad{ ty: ty, member_index: member_index };
        for (item of _.struct_member_pads.items) {
            if (item.eql(probe)) {
                return true;
            }
        }
        return false;
    }

    pub fn markStructMemberPad(*_, allocator: std.mem.Allocator, ty: Handle(Type), member_index: u32): void! {
        * = allocator;
        if (!_.hasStructMemberPad(ty, member_index)) {
            try _.struct_member_pads.push(StructMemberPad{ ty: ty, member_index: member_index });
        }
    }

    pub fn nextTempName(*_, allocator: std.mem.Allocator, prefix: string): ([]u8)! {
        const id = _.temp_counter;
        _.temp_counter += 1;
        return try std.fmt.allocPrint(allocator, "{s}{d}", [prefix, id]);
    }
}

/// Expression emission context passed across expression, image, ray, and statement emitters.
/// Mirrors `naga::back::msl::writer::ExpressionContext`.
pub struct ExpressionContext {
    function: *const Function,
    origin: FunctionOrigin,
    info: *const FunctionInfo,
    lang_version: MslVersion,
    policies: BoundsCheckPolicies,
    module: *const Module,
    mod_info: *const ModuleInfo,
    pipeline_options: *const PipelineOptions,
    emit_int_div_checks: bool = true,
    ray_query_initialization_tracking: bool = true,

    pub fn resolveType(handle: Handle(Expression)): TypeInner {
        const mod_ptr = _.module;
        return _.info.getExpressionType(handle).innerWith(&mod_ptr.types);
    }

    pub fn resolveTypeResolution(handle: Handle(Expression)): TypeResolution {
        return _.info.getExpressionType(handle);
    }

    /// Returns true if `expr` is an access chain rooted at a `GlobalVariable`.
    pub fn isGlobalAccessChain(expr: Handle(Expression)): bool {
        let current = expr;
        while (true) {
            switch (_.function.expressions.get(current)) {
                .GlobalVariable => return true,
                .Access { base } => current = base,
                .AccessIndex { base } => current = base,
                else => return false,
            }
        }
    }

    /// Returns true if accessing a struct member through `base` requires `->` instead of `.`.
    /// This happens for buffers inside a `BindingArray` (`device T*`).
    pub fn structMemberNeedsArrow(base: Handle(Expression)): bool {
        let is_arrow = false;
        switch (_.function.expressions.get(base)) {
            .Access { base: inner_base } => {
                const inner_ty = _.resolveType(inner_base);
                is_arrow = switch (inner_ty) {
                    .BindingArray => true,
                    else => false,
                };
            },
            .AccessIndex { base: inner_base } => {
                const inner_ty = _.resolveType(inner_base);
                is_arrow = switch (inner_ty) {
                    .BindingArray => true,
                    else => false,
                };
            },
            else => {},
        }
        return is_arrow;
    }

    /// Returns true if the given image expression supports explicit mipmap level-of-detail.
    pub fn imageNeedsLod(image: Handle(Expression)): bool {
        const ty = _.resolveType(image);
        return switch (ty) {
            .Image { dim, class: img_class } => switch (img_class) {
                .Sampled { multi } => !multi && dim != .D1,
                .Depth { multi } => !multi && dim != .D1,
                .Storage | .External => false,
            },
            else => false,
        };
    }

    /// Selects the active `BoundsCheckPolicy` for indexing into `base`.
    pub fn chooseBoundsCheckPolicy(base: Handle(Expression)): BoundsCheckPolicy {
        const ty = _.resolveType(base);
        let policy = _.policies.index;
        switch (ty) {
            .BindingArray => {
                policy = _.policies.binding_array;
            },
            .Pointer { space } => {
                if (space == .Storage || space == .Uniform) {
                    policy = _.policies.buffer;
                }
            },
            .ValuePointer { space } => {
                if (space == .Storage || space == .Uniform) {
                    policy = _.policies.buffer;
                }
            },
            else => {},
        }
        return policy;
    }

    /// Returns true if an `Access` or `AccessIndex` expression requires runtime bounds checking.
    pub fn accessNeedsCheck(base: Handle(Expression), index: Handle(Expression)?): bool {
        const policy = _.chooseBoundsCheckPolicy(base);
        if (policy == .Unchecked) {
            return false;
        }
        if (idx_h := index) {
            const idx_expr = _.function.expressions.get(idx_h);
            return idx_expr.isDynamicIndex();
        }
        return false;
    }

    /// Returns the packed vector scalar if `expr_handle` refers to a packed `vec3` struct member.
    pub fn getPackedVecKind(expr_handle: Handle(Expression)): Scalar? {
        let result: Scalar? = null;
        switch (_.function.expressions.get(expr_handle)) {
            .AccessIndex { base, index } => {
                const base_ty = _.resolveType(base);
                const struct_ty_handle: Handle(Type)? = switch (base_ty) {
                    .Pointer { base: ptr_base } => ptr_base,
                    else => switch (_.resolveTypeResolution(base)) {
                        .Handle(h) => h,
                        .Value => null,
                    },
                };
                if (sth := struct_ty_handle) {
                    switch (_.module.types.get(sth).inner) {
                        .Struct { members, span } => {
                            if (usize(index) < members.len) {
                                result = shouldPackStructMember(members, span, usize(index), _.module);
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        return result;
    }

    /// Returns the `GlobalVariable` handle at the root of a binding array access chain, if any.
    pub fn bindingArrayGlobalFromChain(expr: Handle(Expression)): Handle(GlobalVariable)? {
        let current = expr;
        let result: Handle(GlobalVariable)? = null;
        let running = true;
        while (running) {
            switch (_.function.expressions.get(current)) {
                .GlobalVariable(gv) => {
                    const gv_ty = _.module.types.get(_.module.global_variables.get(gv).ty).inner;
                    if (gv_ty == .BindingArray) {
                        result = gv;
                    }
                    running = false;
                },
                .Access { base } => current = base,
                .AccessIndex { base } => current = base,
                else => {
                    running = false;
                },
            }
        }
        return result;
    }
}

/// Callback type for recursive expression emission across modular MSL writer files.
pub type PutExprFn = *const fn(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    expr: Handle(Expression),
    context: *const ExpressionContext,
    has_parens: bool,
) void!anyerror;

/// Maps a Naga `Scalar` to its Metal Shading Language type keyword.
/// Mirrors `Scalar::to_msl_name`.
pub fn scalarToMslName(scalar: Scalar): string {
    return switch (scalar.kind) {
        .Sint => switch (scalar.width) {
            1 => "char",
            2 => "short",
            4 => "int",
            8 => "long",
            else => "int",
        },
        .Uint => switch (scalar.width) {
            1 => "uchar",
            2 => "ushort",
            4 => "uint",
            8 => "ulong",
            else => "uint",
        },
        .Float => switch (scalar.width) {
            2 => "half",
            4 => "float",
            8 => "double",
            else => "float",
        },
        .Bool => "bool",
        .AbstractInt => "int",
        .AbstractFloat => "float",
    };
}

/// Maps a Naga `Scalar` to its atomic Metal suffix (`atomic_int`, `atomic_uint`, etc.).
pub fn scalarToMslAtomicName(scalar: Scalar): string {
    return switch (scalar.kind) {
        .Sint => switch (scalar.width) {
            4 => "atomic_int",
            8 => "atomic_ulong",
            else => "atomic_int",
        },
        .Uint => switch (scalar.width) {
            4 => "atomic_uint",
            8 => "atomic_ulong",
            else => "atomic_uint",
        },
        .Float => "atomic_float",
        else => "atomic_uint",
    };
}

/// Returns true if `scalar` is an integer type (`Sint`, `Uint`, or `AbstractInt`).
pub fn scalarIsInt(scalar: Scalar): bool {
    return switch (scalar.kind) {
        .Sint | .Uint | .AbstractInt => true,
        .Float | .Bool | .AbstractFloat => false,
    };
}

/// Maps a Naga `AddressSpace` to its Metal address space qualifier (`device`, `constant`, `threadgroup`, `thread`).
/// Mirrors `AddressSpace::to_msl_name`.
pub fn addressSpaceToMsl(space: AddressSpace): string? {
    return switch (space) {
        .Function | .Private => "thread",
        .WorkGroup => "threadgroup",
        .Uniform => "constant",
        .Storage => "device",
        .Immediate => "constant",
        .TaskPayload => "object_data",
        .Handle | .RayPayload | .IncomingRayPayload => null,
    };
}

/// Returns true if a global variable in `space` needs a `const` qualifier when not written.
pub fn addressSpaceNeedsAccessQualifier(space: AddressSpace): bool {
    return switch (space) {
        .Storage => true,
        else => false,
    };
}

/// Maps a `StorageFormat` to the Metal texture template scalar type.
pub fn storageFormatScalar(fmt: StorageFormat): Scalar {
    return switch (fmt) {
        .R8Uint | .R16Uint | .Rg8Uint | .R32Uint | .Rg16Uint | .Rgba8Uint | .Rg32Uint | .Rgba16Uint | .Rgba32Uint | .Rgb10a2Uint | .R64Uint => Scalar.U32,
        .R8Sint | .R16Sint | .Rg8Sint | .R32Sint | .Rg16Sint | .Rgba8Sint | .Rg32Sint | .Rgba16Sint | .Rgba32Sint => Scalar.I32,
        else => Scalar.F32,
    };
}

/// Returns true if a `Type` needs a named C++/Metal `struct` or `typedef` alias.
/// Mirrors `Type::needs_alias`.
pub fn typeNeedsAlias(ty: *const Type): bool {
    return switch (ty.inner) {
        .Array | .Struct => true,
        else => false,
    };
}

/// Writes a scalar, vector (`metal::float4`), or matrix (`metal::float4x4`) type name.
/// Mirrors `put_numeric_type`.
pub fn putNumericType(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    scalar: Scalar,
    dims: []const VectorSize,
): void! {
    const base_name = scalarToMslName(scalar);
    if (dims.len == 0) {
        try writer.writeStr(allocator, base_name);
        return;
    }
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::");
    try writer.writeStr(allocator, base_name);
    if (dims.len == 1) {
        try writer.writeU32(allocator, dims[0].asU32());
    } else if (dims.len == 2) {
        // Metal matrix dimensions are `floatCxR` (columns x rows).
        // Naga passes &[rows, columns] in put_numeric_type -> columns x rows in MSL!
        try writer.writeU32(allocator, dims[1].asU32());
        try writer.writeByte(allocator, 'x');
        try writer.writeU32(allocator, dims[0].asU32());
    }
}

/// Writes a Metal type name for a `TypeInner` value directly (without requiring a `Handle(Type)`).
pub fn writeTypeInner(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    inner: TypeInner,
    access: StorageAccess,
): void! {
    switch (inner) {
        .Scalar(scalar) => try putNumericType(writer, allocator, scalar, []),
        .Atomic(scalar) => {
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::");
            try writer.writeStr(allocator, scalarToMslAtomicName(scalar));
        },
        .Vector { size, scalar } => {
            const dims: [1]VectorSize = [size];
            try putNumericType(writer, allocator, scalar, &dims);
        },
        .Matrix { columns, rows, scalar } => {
            const dims: [2]VectorSize = [rows, columns];
            try putNumericType(writer, allocator, scalar, &dims);
        },
        .CooperativeMatrix { columns, rows, scalar } => {
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::simdgroup_");
            try writer.writeStr(allocator, scalarToMslName(scalar));
            try writer.writeU32(allocator, columns.asU32());
            try writer.writeByte(allocator, 'x');
            try writer.writeU32(allocator, rows.asU32());
        },
        .Pointer { base, space } => {
            if (space_name := addressSpaceToMsl(space)) {
                try writer.writeStr(allocator, space_name);
                try writer.writeByte(allocator, ' ');
                try writeTypeHandle(writer, allocator, module, base, access, false);
                try writer.writeByte(allocator, '&');
            }
        },
        .ValuePointer { size, scalar, space } => {
            if (space_name := addressSpaceToMsl(space)) {
                try writer.writeStr(allocator, space_name);
                try writer.writeByte(allocator, ' ');
                if (vs := size) {
                    const dims: [1]VectorSize = [vs];
                    try putNumericType(writer, allocator, scalar, &dims);
                } else {
                    try putNumericType(writer, allocator, scalar, []);
                }
                try writer.writeByte(allocator, '&');
            }
        },
        .Array { base } => {
            try writeTypeHandle(writer, allocator, module, base, access, false);
        },
        .Struct => {
            try writer.writeStr(allocator, "/* struct */");
        },
        .Image { dim, arrayed, class: img_class } => {
            if (img_class == .External) {
                try writer.writeStr(allocator, EXTERNAL_TEXTURE_WRAPPER_STRUCT);
                return;
            }
            const dim_str: string = switch (dim) {
                .D1 => "1d",
                .D2 => "2d",
                .D3 => "3d",
                .Cube => "cube",
            };
            let texture_str: string = "texture";
            let msaa_str: string = "";
            let scalar: Scalar = Scalar.F32;
            let access_str: string = "sample";
            switch (img_class) {
                .Sampled { kind, multi } => {
                    texture_str = "texture";
                    msaa_str = if (multi) "_ms" else "";
                    access_str = if (multi) "read" else "sample";
                    scalar = Scalar{ kind: kind, width: 4 };
                },
                .Depth { multi } => {
                    texture_str = "depth";
                    msaa_str = if (multi) "_ms" else "";
                    access_str = if (multi) "read" else "sample";
                    scalar = Scalar.F32;
                },
                .Storage { format, access: img_access } => {
                    texture_str = "texture";
                    msaa_str = "";
                    scalar = storageFormatScalar(format);
                    const eff_access = if (access.bits != 0) access else img_access;
                    if (eff_access.contains(StorageAccess.LOAD_STORE)) {
                        access_str = "read_write";
                    } else if (eff_access.contains(StorageAccess.STORE)) {
                        access_str = "write";
                    } else {
                        access_str = "read";
                    }
                },
                .External => {},
            }
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::");
            try writer.writeStr(allocator, texture_str);
            try writer.writeStr(allocator, dim_str);
            try writer.writeStr(allocator, msaa_str);
            if (arrayed) {
                try writer.writeStr(allocator, "_array");
            }
            try writer.writeByte(allocator, '<');
            try writer.writeStr(allocator, scalarToMslName(scalar));
            try writer.writeStr(allocator, ", ");
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::access::");
            try writer.writeStr(allocator, access_str);
            try writer.writeByte(allocator, '>');
        },
        .Sampler => {
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::sampler");
        },
        .AccelerationStructure => {
            try writer.writeStr(allocator, RT_NAMESPACE);
            try writer.writeStr(allocator, "::instance_acceleration_structure");
        },
        .RayQuery => {
            try writer.writeStr(allocator, METAL_INTERSECTOR_TY);
        },
        .HitObject => {
            return error.FeatureNotImplemented;
        },
        .BindingArray { base } => {
            const base_inner = module.types.get(base).inner;
            switch (base_inner) {
                .Struct => {
                    try writer.writeStr(allocator, "device ");
                    try writer.writeStr(allocator, ARGUMENT_BUFFER_WRAPPER_STRUCT);
                    try writer.writeStr(allocator, "<device ");
                    try writeTypeHandle(writer, allocator, module, base, access, false);
                    try writer.writeStr(allocator, "*>*");
                },
                else => {
                    try writer.writeStr(allocator, "constant ");
                    try writer.writeStr(allocator, ARGUMENT_BUFFER_WRAPPER_STRUCT);
                    try writer.writeByte(allocator, '<');
                    try writeTypeHandle(writer, allocator, module, base, access, false);
                    try writer.writeStr(allocator, ">*");
                },
            }
        },
    }
}

/// Writes the Metal type representation for `handle`.
/// Mirrors `TypeContext::fmt`.
pub fn writeTypeHandle(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    handle: Handle(Type),
    access: StorageAccess,
    first_time: bool,
): void! {
    const ty = module.types.get(handle);
    if (typeNeedsAlias(&ty) && !first_time) {
        try writer.writeStr(allocator, writer.getName(.Type(handle)));
        return;
    }
    try writeTypeInner(writer, allocator, module, ty.inner, access);
}

/// Formats a `GlobalVariable` declaration (`<coherent> <space> <type> <const><&> <name>`).
/// Mirrors `TypedGlobalVariable::try_fmt`.
pub fn writeTypedGlobalVariable(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    handle: Handle(GlobalVariable),
    usage: GlobalUse,
    reference: bool,
): void! {
    const gvar = module.global_variables.get(handle);
    const name = writer.getName(.GlobalVariable(handle));
    const ty_inner = module.types.get(gvar.ty).inner;

    const storage_access: StorageAccess = switch (gvar.space) {
        .Storage { access } => access,
        else => switch (ty_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage { access } => access,
                else => StorageAccess.EMPTY,
            },
            .BindingArray { base } => switch (module.types.get(base).inner) {
                .Image { class: img_class } => switch (img_class) {
                    .Storage { access } => access,
                    else => StorageAccess.EMPTY,
                },
                else => StorageAccess.EMPTY,
            },
            else => StorageAccess.EMPTY,
        },
    };

    const is_binding_array = ty_inner == .BindingArray;
    if (!is_binding_array) {
        const is_const = addressSpaceNeedsAccessQualifier(gvar.space) && !usage.contains(GlobalUse.WRITE);
        if (space_str := addressSpaceToMsl(gvar.space)) {
            if (gvar.space == .WorkGroup) {
                try writer.writeStr(allocator, space_str);
                try writer.writeByte(allocator, ' ');
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
                if (is_const) {
                    try writer.writeStr(allocator, " const");
                }
                if (reference) {
                    try writer.writeByte(allocator, '&');
                }
            } else if (reference) {
                if (gvar.memory_decorations.contains(MemoryDecorations.COHERENT)) {
                    try writer.writeStr(allocator, "coherent ");
                }
                try writer.writeStr(allocator, space_str);
                try writer.writeByte(allocator, ' ');
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
                if (is_const) {
                    try writer.writeStr(allocator, " const");
                }
                try writer.writeByte(allocator, '&');
            } else {
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
            }
        } else {
            try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
        }
    } else {
        try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
    }

    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, name);
}

/// Formats only the type portion of a `TypedGlobalVariable` into an owned buffer.
pub fn formatTypedGlobalType(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    handle: Handle(GlobalVariable),
    usage: GlobalUse,
    reference: bool,
): ([]u8)! {
    const start_len = writer.out.items.len;
    const gvar = module.global_variables.get(handle);
    const ty_inner = module.types.get(gvar.ty).inner;

    const storage_access: StorageAccess = switch (gvar.space) {
        .Storage { access } => access,
        else => switch (ty_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage { access } => access,
                else => StorageAccess.EMPTY,
            },
            .BindingArray { base } => switch (module.types.get(base).inner) {
                .Image { class: img_class } => switch (img_class) {
                    .Storage { access } => access,
                    else => StorageAccess.EMPTY,
                },
                else => StorageAccess.EMPTY,
            },
            else => StorageAccess.EMPTY,
        },
    };

    const is_binding_array = ty_inner == .BindingArray;
    if (!is_binding_array) {
        const is_const = addressSpaceNeedsAccessQualifier(gvar.space) && !usage.contains(GlobalUse.WRITE);
        if (space_str := addressSpaceToMsl(gvar.space)) {
            if (gvar.space == .WorkGroup) {
                try writer.writeStr(allocator, space_str);
                try writer.writeByte(allocator, ' ');
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
                if (is_const) {
                    try writer.writeStr(allocator, " const");
                }
                if (reference) {
                    try writer.writeByte(allocator, '&');
                }
            } else if (reference) {
                if (gvar.memory_decorations.contains(MemoryDecorations.COHERENT)) {
                    try writer.writeStr(allocator, "coherent ");
                }
                try writer.writeStr(allocator, space_str);
                try writer.writeByte(allocator, ' ');
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
                if (is_const) {
                    try writer.writeStr(allocator, " const");
                }
                try writer.writeByte(allocator, '&');
            } else {
                try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
            }
        } else {
            try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
        }
    } else {
        try writeTypeHandle(writer, allocator, module, gvar.ty, storage_access, false);
    }

    const result = try unsafe { allocator.dupe(u8, writer.out.items[start_len..]) };
    writer.out.truncate(start_len);
    return result;
}

/// Determines whether a struct member (specifically a 3-component vector) must be emitted as
/// `metal::packed_<type>3` to match Naga IR's byte offset layout.
/// Mirrors `should_pack_struct_member`.
pub fn shouldPackStructMember(
    members: []const StructMember,
    span: u32,
    index: usize,
    module: *const Module,
): Scalar? {
    const member = members[index];
    const ty_inner = module.types.get(member.ty).inner;
    let result: Scalar? = null;
    switch (ty_inner) {
        .Vector { size, scalar } => {
            if (size == .Tri) {
                const next_offset: u32 = if (index + 1 < members.len) members[index + 1].offset else span;
                const natural_size: u32 = 4 * u32(scalar.width);
                if (member.offset % natural_size != 0 || next_offset - member.offset < natural_size) {
                    result = scalar;
                }
            }
        },
        else => {},
    }
    return result;
}

/// Returns true if `binding` is `BuiltIn.FragDepth`.
pub fn isFragDepth(binding: Binding?): bool {
    if (b := binding) {
        return switch (b) {
            .BuiltIn(bi) => bi == .FragDepth,
            else => false,
        };
    }
    return false;
}

/// Returns true if `entry_point`'s only output is `BuiltIn.FragDepth`.
pub fn onlyWritesFragDepth(module: *const Module, ep: *const EntryPoint): bool {
    if (res := ep.function.result) {
        if (isFragDepth(res.binding)) {
            return true;
        }
        switch (module.types.get(res.ty).inner) {
            .Struct { members } => {
                if (members.len == 1 && isFragDepth(members[0].binding)) {
                    return true;
                }
            },
            else => {},
        }
    }
    return false;
}

/// Returns true if `entry_point` enables early depth testing with `ConservativeDepth.Unchanged`
/// or no conservative depth (causing fragment depth writes to be discarded).
pub fn discardsFragDepth(ep: *const EntryPoint): bool {
    if (edt := ep.early_depth_test) {
        return switch (edt) {
            .Force => true,
            .Allow { conservative } => conservative == .Unchanged,
        };
    }
    return false;
}

/// Returns true if `entry_point` only writes fragment depth AND discards it.
pub fn onlyWritesDiscardedDepth(module: *const Module, ep: *const EntryPoint): bool {
    return onlyWritesFragDepth(module, ep) && discardsFragDepth(ep);
}

/// Returns `", "` when `need_separator` is true, else `""`.
pub fn separate(need_separator: bool): string {
    return if (need_separator) ", " else "";
}

/// Writes the standard Metal Shading Language file header.
pub fn writeMetalHeader(writer: *MslWriterCore, allocator: std.mem.Allocator): void! {
    try writer.writeLine(allocator, "// language: metal");
    try writer.writeLine(allocator, "#include <metal_stdlib>");
    try writer.writeLine(allocator, "#include <simd/simd.h>");
    try writer.writeNewline(allocator);
    try writer.writeLine(allocator, "using metal::uint;");
    try writer.writeNewline(allocator);
}

/// Emits the `DefaultConstructible` helper struct used for `ReadZeroSkipWrite` bounds checks.
/// Mirrors `Writer::put_default_constructible`.
pub fn writeDefaultConstructible(writer: *MslWriterCore, allocator: std.mem.Allocator): void! {
    if (writer.put_default_constructible) {
        return;
    }
    writer.put_default_constructible = true;
    try writer.writeLine(allocator, "struct DefaultConstructible {");
    try writer.writeStr(allocator, INDENT);
    try writer.writeLine(allocator, "template<typename T>");
    try writer.writeStr(allocator, INDENT);
    try writer.writeLine(allocator, "operator T() && {");
    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, INDENT);
    try writer.writeLine(allocator, "return T {};");
    try writer.writeStr(allocator, INDENT);
    try writer.writeLine(allocator, "}");
    try writer.writeLine(allocator, "};");
}

/// Emits the `_mslBufferSizes` struct holding runtime buffer lengths for dynamic arrays.
pub fn writeNagaBufferLengthsStruct(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
): void! {
    let has_dynamic = false;
    let gv_idx: usize = 0;
    while (gv_idx < module.global_variables.len()) {
        const gvh = Handle(GlobalVariable).fromUsize(gv_idx);
        const gv = module.global_variables.get(gvh);
        if (module.types.get(gv.ty).inner.isDynamicallySized(&module.types)) {
            has_dynamic = true;
            break;
        }
        gv_idx += 1;
    }
    if (!has_dynamic) {
        return;
    }
    writer.put_sizes_buffer_struct = true;
    try writer.writeLine(allocator, "struct _mslBufferSizes {");
    gv_idx = 0;
    while (gv_idx < module.global_variables.len()) {
        const gvh = Handle(GlobalVariable).fromUsize(gv_idx);
        const gv = module.global_variables.get(gvh);
        if (module.types.get(gv.ty).inner.isDynamicallySized(&module.types)) {
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "uint size");
            try writer.writeUsize(allocator, gv_idx);
            try writer.writeLine(allocator, ";");
        }
        gv_idx += 1;
    }
    try writer.writeLine(allocator, "};");
    try writer.writeNewline(allocator);
}

/// Emits all type definitions (wrapper structs, arrays, structs, predeclared helpers).
/// Mirrors `Writer::write_type_defs`.
pub fn writeTypeDefs(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
): void! {
    let ty_idx: usize = 0;
    while (ty_idx < module.types.len()) {
        const handle = Handle(Type).fromUsize(ty_idx);
        const ty = module.types.get(handle);

        switch (ty.inner) {
            .BindingArray => {
                if (!writer.put_argument_buffer_wrapper) {
                    try writer.writeLine(allocator, "template <typename T>");
                    try writer.writeStr(allocator, "struct ");
                    try writer.writeStr(allocator, ARGUMENT_BUFFER_WRAPPER_STRUCT);
                    try writer.writeLine(allocator, " {");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, "T ");
                    try writer.writeStr(allocator, WRAPPED_ARRAY_FIELD);
                    try writer.writeLine(allocator, ";");
                    try writer.writeLine(allocator, "};");
                    writer.put_argument_buffer_wrapper = true;
                }
            },
            .Image { class: img_class } => {
                if (img_class == .External && !writer.put_external_texture_wrapper) {
                    const params_ty_name: string = if (p_h := module.special_types.external_texture_params)
                        writer.getName(.Type(p_h))
                    else
                        "NagaExternalTextureParams";
                    try writer.writeStr(allocator, "struct ");
                    try writer.writeStr(allocator, EXTERNAL_TEXTURE_WRAPPER_STRUCT);
                    try writer.writeLine(allocator, " {");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "metal::texture2d<float, metal::access::sample> plane0;");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "metal::texture2d<float, metal::access::sample> plane1;");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "metal::texture2d<float, metal::access::sample> plane2;");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, params_ty_name);
                    try writer.writeLine(allocator, " params;");
                    try writer.writeLine(allocator, "};");
                    writer.put_external_texture_wrapper = true;
                }
            },
            else => {},
        }

        if (!typeNeedsAlias(&ty)) {
            ty_idx += 1;
            continue;
        }

        const name = writer.getName(.Type(handle));
        switch (ty.inner) {
            .Array { base, size } => {
                switch (size) {
                    .Constant(count) => {
                        try writer.writeStr(allocator, "struct ");
                        try writer.writeStr(allocator, name);
                        try writer.writeLine(allocator, " {");
                        try writer.writeStr(allocator, INDENT);
                        try writeTypeHandle(writer, allocator, module, base, StorageAccess.EMPTY, false);
                        try writer.writeByte(allocator, ' ');
                        try writer.writeStr(allocator, WRAPPED_ARRAY_FIELD);
                        try writer.writeByte(allocator, '[');
                        try writer.writeU32(allocator, count);
                        try writer.writeLine(allocator, "];");
                        try writer.writeLine(allocator, "};");
                    },
                    .Dynamic => {
                        try writer.writeStr(allocator, "typedef ");
                        try writeTypeHandle(writer, allocator, module, base, StorageAccess.EMPTY, false);
                        try writer.writeByte(allocator, ' ');
                        try writer.writeStr(allocator, name);
                        try writer.writeLine(allocator, "[1];");
                    },
                    .Pending => {
                        return error.Override;
                    },
                }
            },
            .Struct { members, span } => {
                try writer.writeStr(allocator, "struct ");
                try writer.writeStr(allocator, name);
                try writer.writeLine(allocator, " {");
                let last_offset: u32 = 0;
                let m_idx: usize = 0;
                while (m_idx < members.len) {
                    const member = members[m_idx];
                    if (member.offset > last_offset) {
                        try writer.markStructMemberPad(allocator, handle, u32(m_idx));
                        const pad = member.offset - last_offset;
                        try writer.writeStr(allocator, INDENT);
                        try writer.writeStr(allocator, "char _pad");
                        try writer.writeUsize(allocator, m_idx);
                        try writer.writeByte(allocator, '[');
                        try writer.writeU32(allocator, pad);
                        try writer.writeLine(allocator, "];");
                    }
                    const member_ty_inner = module.types.get(member.ty).inner;
                    last_offset = member.offset + member_ty_inner.size();

                    const member_name = writer.getName(.StructMember { ty: handle, member: u32(m_idx) });
                    if (packed_scalar := shouldPackStructMember(members, span, m_idx, module)) {
                        try writer.writeStr(allocator, INDENT);
                        try writer.writeStr(allocator, MSL_NAMESPACE);
                        try writer.writeStr(allocator, "::packed_");
                        try writer.writeStr(allocator, scalarToMslName(packed_scalar));
                        try writer.writeStr(allocator, "3 ");
                        try writer.writeStr(allocator, member_name);
                        try writer.writeLine(allocator, ";");
                    } else {
                        try writer.writeStr(allocator, INDENT);
                        try writeTypeHandle(writer, allocator, module, member.ty, StorageAccess.EMPTY, false);
                        try writer.writeByte(allocator, ' ');
                        try writer.writeStr(allocator, member_name);
                        try writer.writeLine(allocator, ";");

                        switch (member_ty_inner) {
                            .Vector { size: vs, scalar: sc } => {
                                if (vs == .Tri) {
                                    last_offset += u32(sc.width);
                                }
                            },
                            else => {},
                        }
                    }
                    m_idx += 1;
                }
                if (last_offset < span) {
                    const pad = span - last_offset;
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, "char _pad");
                    try writer.writeUsize(allocator, members.len);
                    try writer.writeByte(allocator, '[');
                    try writer.writeU32(allocator, pad);
                    try writer.writeLine(allocator, "];");
                }
                try writer.writeLine(allocator, "};");
            },
            else => {
                try writer.writeStr(allocator, "typedef ");
                try writeTypeHandle(writer, allocator, module, handle, StorageAccess.EMPTY, true);
                try writer.writeByte(allocator, ' ');
                try writer.writeStr(allocator, name);
                try writer.writeLine(allocator, ";");
            },
        }
        ty_idx += 1;
    }

    // Write helper constructors for predeclared special types (`modf`, `frexp`, `atomicCompareExchangeWeak`).
    for (entry of module.special_types.predeclared_types.items) {
        const struct_name = writer.getName(.Type(entry.handle));
        switch (entry.key) {
            .ModfResult { size, scalar } => {
                try writePredeclaredModfOrFrexp(writer, allocator, struct_name, MODF_FUNCTION, "modf", size, scalar, false);
            },
            .FrexpResult { size, scalar } => {
                try writePredeclaredModfOrFrexp(writer, allocator, struct_name, FREXP_FUNCTION, "frexp", size, scalar, true);
            },
            .AtomicCompareExchangeWeakResult(scalar) => {
                const arg_ty = scalarToMslName(scalar);
                const spaces: [2]string = ["device", "threadgroup"];
                for (sp of spaces) {
                    try writer.writeNewline(allocator);
                    try writer.writeLine(allocator, "template <typename A>");
                    try writer.writeStr(allocator, struct_name);
                    try writer.writeByte(allocator, ' ');
                    try writer.writeStr(allocator, ATOMIC_COMP_EXCH_FUNCTION);
                    try writer.writeLine(allocator, "(");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, sp);
                    try writer.writeLine(allocator, " A *atomic_ptr,");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, arg_ty);
                    try writer.writeLine(allocator, " cmp,");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, arg_ty);
                    try writer.writeLine(allocator, " v");
                    try writer.writeLine(allocator, ") {");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "bool swapped = metal::atomic_compare_exchange_weak_explicit(");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "atomic_ptr, &cmp, v,");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, "metal::memory_order_relaxed, metal::memory_order_relaxed");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeLine(allocator, ");");
                    try writer.writeStr(allocator, INDENT);
                    try writer.writeStr(allocator, "return ");
                    try writer.writeStr(allocator, struct_name);
                    try writer.writeLine(allocator, "{cmp, swapped};");
                    try writer.writeLine(allocator, "}");
                }
            },
        }
    }
}

fn writePredeclaredModfOrFrexp(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    struct_name: string,
    defined_name: string,
    called_name: string,
    size: VectorSize?,
    scalar: Scalar,
    is_frexp: bool,
): void! {
    const float_base: string = if (scalar.width == 8) "double" else if (scalar.width == 2) "half" else "float";
    try writer.writeNewline(allocator);
    try writer.writeStr(allocator, struct_name);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, defined_name);
    try writer.writeByte(allocator, '(');
    if (vs := size) {
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::");
        try writer.writeStr(allocator, float_base);
        try writer.writeU32(allocator, vs.asU32());
    } else {
        try writer.writeStr(allocator, float_base);
    }
    try writer.writeLine(allocator, " arg) {");

    try writer.writeStr(allocator, INDENT);
    if (is_frexp) {
        if (vs := size) {
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::int");
            try writer.writeU32(allocator, vs.asU32());
        } else {
            try writer.writeStr(allocator, "int");
        }
    } else {
        if (vs := size) {
            try writer.writeStr(allocator, MSL_NAMESPACE);
            try writer.writeStr(allocator, "::");
            try writer.writeStr(allocator, float_base);
            try writer.writeU32(allocator, vs.asU32());
        } else {
            try writer.writeStr(allocator, float_base);
        }
    }
    try writer.writeLine(allocator, " other;");

    try writer.writeStr(allocator, INDENT);
    if (vs := size) {
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::");
        try writer.writeStr(allocator, float_base);
        try writer.writeU32(allocator, vs.asU32());
    } else {
        try writer.writeStr(allocator, float_base);
    }
    try writer.writeStr(allocator, " fract = ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::");
    try writer.writeStr(allocator, called_name);
    try writer.writeLine(allocator, "(arg, other);");

    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "return ");
    try writer.writeStr(allocator, struct_name);
    try writer.writeLine(allocator, "{ fract, other };");
    try writer.writeLine(allocator, "}");
}

/// Emits a Metal literal value (`1u`, `-2147483647 - 1`, `1.5`, `1.5h`, `true`, etc.).
/// Mirrors `Writer::put_literal`.
pub fn writeLiteral(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    lit: Literal,
): void! {
    switch (lit) {
        .F64(value) => {
            if (std.math.isNan(value)) {
                try writer.writeStr(allocator, "NAN");
            } else if (std.math.isPositiveInf(value)) {
                try writer.writeStr(allocator, "INFINITY");
            } else if (std.math.isNegativeInf(value)) {
                try writer.writeStr(allocator, "-INFINITY");
            } else {
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{d}", [value]) catch "0.0";
                try writer.writeStr(allocator, s);
                if (!containsFloatMarker(s)) {
                    try writer.writeStr(allocator, ".0");
                }
            }
        },
        .F32(value) => {
            if (std.math.isNan(value)) {
                try writer.writeStr(allocator, "NAN");
            } else if (std.math.isPositiveInf(value)) {
                try writer.writeStr(allocator, "INFINITY");
            } else if (std.math.isNegativeInf(value)) {
                try writer.writeStr(allocator, "-INFINITY");
            } else {
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{d}", [value]) catch "0.0";
                try writer.writeStr(allocator, s);
                if (!containsFloatMarker(s)) {
                    try writer.writeStr(allocator, ".0");
                }
            }
        },
        .F16(value) => {
            const fval = f32(value);
            if (std.math.isNan(fval)) {
                try writer.writeStr(allocator, "static_cast<half>(NAN)");
            } else if (std.math.isPositiveInf(fval)) {
                try writer.writeStr(allocator, "static_cast<half>(INFINITY)");
            } else if (std.math.isNegativeInf(fval)) {
                try writer.writeStr(allocator, "static_cast<half>(-INFINITY)");
            } else {
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{d}", [fval]) catch "0.0";
                try writer.writeStr(allocator, s);
                if (!containsFloatMarker(s)) {
                    try writer.writeStr(allocator, ".0");
                }
                try writer.writeByte(allocator, 'h');
            }
        },
        .U32(value) => {
            try writer.writeU32(allocator, value);
            try writer.writeByte(allocator, 'u');
        },
        .U16(value) => {
            try writer.writeU32(allocator, @intCast(value));
            try writer.writeByte(allocator, 'u');
        },
        .I16(value) => {
            try writer.writeI32(allocator, @intCast(value));
        },
        .I32(value) => {
            if (value == -2147483648) {
                try writer.writeStr(allocator, "(-2147483647 - 1)");
            } else {
                try writer.writeI32(allocator, value);
            }
        },
        .U64(value) => {
            try writer.writeU64(allocator, value);
            try writer.writeStr(allocator, "uL");
        },
        .I64(value) => {
            if (value == -9223372036854775808) {
                try writer.writeStr(allocator, "(-9223372036854775807L - 1L)");
            } else {
                try writer.writeI64(allocator, value);
                try writer.writeByte(allocator, 'L');
            }
        },
        .Bool(value) => {
            try writer.writeStr(allocator, if (value) "true" else "false");
        },
        .AbstractInt(value) => {
            try writer.writeI64(allocator, value);
        },
        .AbstractFloat(value) => {
            let buf: [64]u8 = [0; 64];
            const s = std.fmt.bufPrint(&buf, "{d}", [value]) catch "0.0";
            try writer.writeStr(allocator, s);
            if (!containsFloatMarker(s)) {
                try writer.writeStr(allocator, ".0");
            }
        },
    }
}

fn containsFloatMarker(s: string): bool {
    for (ch of s) {
        if (ch == '.' || ch == 'e' || ch == 'E') {
            return true;
        }
    }
    return false;
}

/// Emits a constant expression from `global_expressions` (or a function's constant sub-expression).
/// Mirrors `Writer::put_const_expression`.
pub fn putConstExpression(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    expr_handle: Handle(Expression),
    module: *const Module,
    mod_info: *const ModuleInfo,
    expressions: *const Arena(Expression),
): void! {
    const expr = expressions.get(expr_handle);
    switch (expr) {
        .Literal(lit) => try writeLiteral(writer, allocator, lit),
        .Constant(c_handle) => {
            const constant = module.constants.get(c_handle);
            if (constant.name != null) {
                try writer.writeStr(allocator, writer.getName(.Constant(c_handle)));
            } else {
                try putConstExpression(writer, allocator, constant.init, module, mod_info, &module.global_expressions);
            }
        },
        .ZeroValue(ty_handle) => {
            try writeTypeHandle(writer, allocator, module, ty_handle, StorageAccess.EMPTY, false);
            try writer.writeStr(allocator, " {}");
        },
        .Compose { ty, components } => {
            const ty_inner = module.types.get(ty).inner;
            switch (ty_inner) {
                .Vector | .Matrix => {
                    try writeTypeHandle(writer, allocator, module, ty, StorageAccess.EMPTY, false);
                    try writer.writeByte(allocator, '(');
                    let i: usize = 0;
                    while (i < components.len) {
                        if (i > 0) {
                            try writer.writeStr(allocator, ", ");
                        }
                        try putConstExpression(writer, allocator, components[i], module, mod_info, expressions);
                        i += 1;
                    }
                    try writer.writeByte(allocator, ')');
                },
                .Array => {
                    try writeTypeHandle(writer, allocator, module, ty, StorageAccess.EMPTY, false);
                    try writer.writeStr(allocator, " {");
                    let i: usize = 0;
                    while (i < components.len) {
                        if (i > 0) {
                            try writer.writeStr(allocator, ", ");
                        }
                        try putConstExpression(writer, allocator, components[i], module, mod_info, expressions);
                        i += 1;
                    }
                    try writer.writeByte(allocator, '}');
                },
                .Struct { members } => {
                    try writeTypeHandle(writer, allocator, module, ty, StorageAccess.EMPTY, false);
                    try writer.writeStr(allocator, " {");
                    let i: usize = 0;
                    while (i < components.len) {
                        if (i > 0) {
                            try writer.writeStr(allocator, ", ");
                        }
                        if (i < members.len && writer.hasStructMemberPad(ty, u32(i))) {
                            try writer.writeStr(allocator, "{}, ");
                        }
                        try putConstExpression(writer, allocator, components[i], module, mod_info, expressions);
                        i += 1;
                    }
                    try writer.writeByte(allocator, '}');
                },
                else => return error.UnsupportedCompose,
            }
        },
        .Splat { size, value } => {
            const val_ty = mod_info.getConstExpressionType(value).innerWith(&module.types);
            const scalar = val_ty.scalar() ?? Scalar.F32;
            const dims: [1]VectorSize = [size];
            try putNumericType(writer, allocator, scalar, &dims);
            try writer.writeByte(allocator, '(');
            try putConstExpression(writer, allocator, value, module, mod_info, expressions);
            try writer.writeByte(allocator, ')');
        },
        else => {
            return error.FeatureNotImplemented;
        },
    }
}

/// Emits all named global constants (`constant <T> <name> = <init>;`).
/// Mirrors `Writer::write_global_constants`.
pub fn writeGlobalConstants(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    mod_info: *const ModuleInfo,
): void! {
    let c_idx: usize = 0;
    while (c_idx < module.constants.len()) {
        const handle = Handle(Constant).fromUsize(c_idx);
        const constant = module.constants.get(handle);
        if (constant.name != null) {
            try writer.writeStr(allocator, "constant ");
            try writeTypeHandle(writer, allocator, module, constant.ty, StorageAccess.EMPTY, false);
            try writer.writeByte(allocator, ' ');
            try writer.writeStr(allocator, writer.getName(.Constant(handle)));
            try writer.writeStr(allocator, " = ");
            try putConstExpression(writer, allocator, constant.init, module, mod_info, &module.global_expressions);
            try writer.writeLine(allocator, ";");
        }
        c_idx += 1;
    }
}

/// Emits a Metal threadgroup or simdgroup memory/control barrier.
/// Mirrors `Writer::write_barrier`.
pub fn writeBarrier(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    barrier: Barrier,
    level: Level,
): void! {
    let mem_flags = ManagedVec<string>.init(allocator);
    defer mem_flags.deinit();

    if (barrier.contains(Barrier.STORAGE)) {
        try mem_flags.push("metal::mem_flags::mem_device");
    }
    if (barrier.contains(Barrier.WORK_GROUP)) {
        try mem_flags.push("metal::mem_flags::mem_threadgroup");
    }
    if (barrier.contains(Barrier.TEXTURE)) {
        try mem_flags.push("metal::mem_flags::mem_texture");
    }

    const is_subgroup = barrier.contains(Barrier.SUB_GROUP);
    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    if (is_subgroup) {
        try writer.writeStr(allocator, "::simdgroup_barrier(");
    } else {
        try writer.writeStr(allocator, "::threadgroup_barrier(");
    }
    if (mem_flags.items.len == 0) {
        try writer.writeStr(allocator, "metal::mem_flags::mem_none");
    } else {
        let i: usize = 0;
        while (i < mem_flags.items.len) {
            if (i > 0) {
                try writer.writeStr(allocator, " | ");
            }
            try writer.writeStr(allocator, mem_flags.items[i]);
            i += 1;
        }
    }
    try writer.writeLine(allocator, ");");
}

/// Maps a 32-bit `AtomicFunction` to its Metal `atomic_fetch_*_explicit` / `atomic_exchange_explicit` name.
pub fn atomicFunctionToMsl32(fun: AtomicFunction): string {
    return switch (fun) {
        .Add => "atomic_fetch_add_explicit",
        .Subtract => "atomic_fetch_sub_explicit",
        .And => "atomic_fetch_and_explicit",
        .InclusiveOr => "atomic_fetch_or_explicit",
        .ExclusiveOr => "atomic_fetch_xor_explicit",
        .Min => "atomic_fetch_min_explicit",
        .Max => "atomic_fetch_max_explicit",
        .Exchange { compare } => if (compare != null) ATOMIC_COMP_EXCH_FUNCTION else "atomic_exchange_explicit",
    };
}

/// Maps a 64-bit `AtomicFunction` to its Metal 64-bit atomic name (only `Min` and `Max` are supported).
/// Mirrors `AtomicFunction::to_msl_64_bit`.
pub fn atomicFunctionToMsl64(fun: AtomicFunction): string! {
    return switch (fun) {
        .Min => "atomic_min_explicit",
        .Max => "atomic_max_explicit",
        else => return error.CapabilityNotSupported,
    };
}

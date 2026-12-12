// GLSL Frontend function registration, overload resolution, entry point synthesis,
// global/local variable lowering, std140/std430 layout engine, and type utilities.
// Ported from `naga-31.0.1/src/front/glsl/{functions,variables,types,offset}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, AddressSpace, StorageAccess,
    MemoryDecorations, StorageFormat, ResourceBinding, BuiltIn, Binding,
    Interpolation, Sampling, StructMember, ArraySize, ImageDimension, ImageClass,
} from "./ir_types.cp";
import {
    Expression, Constant, Override, GlobalVariable, LocalVariable, Literal,
    UnaryOperator, BinaryOperator, FunctionRef,
} from "./ir_expr.cp";
import {
    Module, Function, FunctionArgument, FunctionResult, EntryPoint,
    Block, Statement, ShaderStage, EarlyDepthTest, ConservativeDepth,
} from "./ir_stmt.cp";
import { roundUp } from "./proc_layouter.cp";
import { GlslError, GlslErrorKind } from "./front_glsl_error.cp";
import {
    GlslProfile, Precision, StorageQualifier, StructLayout, ParameterQualifier,
    ParameterInfo, TypeQualifiers, GlobalLookup, GlobalLookupKind, FunctionKind,
    Overload, FunctionDeclaration, EntryArg, VariableReference, HirExpr,
    HirExprKind, ProgramMeta, GlslTypeLayout, calculateOffset, layoutStructMembers,
} from "./front_glsl_ast.cp";
import {
    StmtContext, ExprPos, LoweredExpr, GlslContext, isPointerType,
    derefTypeInner, canImplicitlyConvert, implicitConversionRank,
} from "./front_glsl_context.cp";
import { BuiltinVarDesc, lookupBuiltinVariable } from "./front_glsl_builtins.cp";
import {
    GlslProgramState, lowerHirExpr, evalHirConstI64, evalHirConstU32,
} from "./front_glsl_parser_expr.cp";

// ============================================================================
// Section 1: Type Compatibility & Scalar/Vector/Matrix/Array Helpers (types.rs)
// ============================================================================

/// Returns true if `s` is an integer scalar (`Sint` or `Uint`).
pub fn isIntegerScalar(s: Scalar): bool { return s.kind == .Sint || s.kind == .Uint; }

/// Returns true if `s` is a signed integer scalar (`Sint`).
pub fn isSignedIntegerScalar(s: Scalar): bool { return s.kind == .Sint; }

/// Returns true if `s` is an unsigned integer scalar (`Uint`).
pub fn isUnsignedIntegerScalar(s: Scalar): bool { return s.kind == .Uint; }

/// Returns true if `s` is a floating-point scalar (`Float`).
pub fn isFloatScalar(s: Scalar): bool { return s.kind == .Float; }

/// Returns true if `s` is a boolean scalar (`Bool`).
pub fn isBoolScalar(s: Scalar): bool { return s.kind == .Bool; }

/// Returns true if `s` is numeric (`Sint`, `Uint`, or `Float`).
pub fn isNumericScalar(s: Scalar): bool {
    return s.kind == .Sint || s.kind == .Uint || s.kind == .Float;
}

/// Type classification predicates.
pub fn isScalarType(inner: TypeInner): bool { return inner == .Scalar; }
pub fn isVectorType(inner: TypeInner): bool { return inner == .Vector; }
pub fn isMatrixType(inner: TypeInner): bool { return inner == .Matrix; }
pub fn isArrayType(inner: TypeInner): bool { return inner == .Array; }
pub fn isStructType(inner: TypeInner): bool { return inner == .Struct; }
pub fn isImageType(inner: TypeInner): bool { return inner == .Image; }
pub fn isSamplerType(inner: TypeInner): bool { return inner == .Sampler; }

/// Returns true if `inner` is an opaque handle type.
pub fn isOpaqueType(inner: TypeInner): bool {
    return switch (inner) {
        .Image | .Sampler | .BindingArray | .AccelerationStructure | .RayQuery => true,
        else => false,
    };
}

/// Recursively checks whether `ty` is or contains an opaque handle type.
pub fn typeContainsOpaque(ty: Handle(Type), types: *const UniqueArena(Type)): bool {
    const inner = types.get(ty).inner;
    if (isOpaqueType(inner)) {
        return true;
    }
    return switch (inner) {
        .Array { base } => typeContainsOpaque(base, types),
        .Struct { members } => blk: {
            for (m of members) {
                if (typeContainsOpaque(m.ty, types)) {
                    break :blk true;
                }
            }
            break :blk false;
        },
        else => false,
    };
}

/// Returns true if `ty` contains an unsized/runtime array.
pub fn typeContainsRuntimeArray(ty: Handle(Type), types: *const UniqueArena(Type)): bool {
    const inner = types.get(ty).inner;
    return switch (inner) {
        .Array { base, size } => switch (size) {
            .Dynamic => true,
            else => typeContainsRuntimeArray(base, types),
        },
        .Struct { members } => blk: {
            for (m of members) {
                if (typeContainsRuntimeArray(m.ty, types)) {
                    break :blk true;
                }
            }
            break :blk false;
        },
        else => false,
    };
}

/// Extracts the underlying `Scalar` of a scalar, vector, matrix, or atomic type.
pub fn scalarOfType(inner: TypeInner): Scalar? {
    return switch (inner) {
        .Scalar(s) => s,
        .Vector { scalar } => scalar,
        .Matrix { scalar } => scalar,
        .Atomic(s) => s,
        else => null,
    };
}

/// Extracts the `VectorSize` of a `Vector` type.
pub fn vectorSizeOfType(inner: TypeInner): VectorSize? {
    return switch (inner) {
        .Vector { size } => size,
        else => null,
    };
}

/// Returns the element type of an `Array` or `BindingArray`.
pub fn arrayElementType(inner: TypeInner): Handle(Type)? {
    return switch (inner) {
        .Array { base } => base,
        .BindingArray { base } => base,
        else => null,
    };
}

/// Returns the constant element count of an `Array` or `BindingArray` if statically known.
pub fn arrayLengthConstant(inner: TypeInner): u32? {
    return switch (inner) {
        .Array { size } => switch (size) {
            .Constant(n) => n,
            else => null,
        },
        .BindingArray { size } => size,
        else => null,
    };
}

/// Deep structural/handle equality check between two `Type` handles in `types`.
pub fn typesEqual(a: Handle(Type), b: Handle(Type), types: *const UniqueArena(Type)): bool {
    if (a.eql(b)) {
        return true;
    }
    return typeInnersEqual(types.get(a).inner, types.get(b).inner, types);
}

/// Deep equality check between two `TypeInner` values.
pub fn typeInnersEqual(a: TypeInner, b: TypeInner, types: *const UniqueArena(Type)): bool {
    if (a.nonStructEquivalent(b, types)) {
        return true;
    }
    return switch (a) {
        .Struct { members: ma, span: sa } => switch (b) {
            .Struct { members: mb, span: sb } => blk: {
                if (sa != sb || ma.len != mb.len) {
                    break :blk false;
                }
                let i: usize = 0;
                while (i < ma.len) {
                    if (!typesEqual(ma[i].ty, mb[i].ty, types) || ma[i].offset != mb[i].offset) {
                        break :blk false;
                    }
                    i += 1;
                }
                break :blk true;
            },
            else => false,
        },
        .Pointer { base: ba, space: spa } => switch (b) {
            .Pointer { base: bb, space: spb } => spa.eql(spb) && typesEqual(ba, bb, types),
            else => false,
        },
        .Array { base: ba, size: sza, stride: sta } => switch (b) {
            .Array { base: bb, size: szb, stride: stb } => sta == stb && sza.eql(szb) && typesEqual(ba, bb, types),
            else => false,
        },
        else => false,
    };
}

/// Wraps `base` in an `Array` type (or `BindingArray` if `base` is an opaque handle type).
pub fn wrapInArrayType(
    allocator: std.mem.Allocator,
    types: *UniqueArena(Type),
    base: Handle(Type),
    size: ArraySize,
    span: Span,
): Handle(Type)! {
    const base_inner = types.get(base).inner;
    if (isOpaqueType(base_inner)) {
        const count: u32? = switch (size) {
            .Constant(n) => n,
            else => null,
        };
        return types.insert(allocator, Type.unnamed(.BindingArray { base: base, size: count }), span);
    }
    const elem_size = base_inner.naturalSize(types);
    const elem_align = base_inner.naturalAlignment();
    const stride = if (elem_align > 0) roundUp(elem_align, elem_size) else elem_size;
    return types.insert(allocator, Type.unnamed(.Array { base: base, size: size, stride: stride }), span);
}

/// Wraps `base` in a `Pointer` type in the given `AddressSpace`.
pub fn wrapInPointerType(
    allocator: std.mem.Allocator,
    types: *UniqueArena(Type),
    base: Handle(Type),
    space: AddressSpace,
    span: Span,
): Handle(Type)! {
    return types.insert(allocator, Type.unnamed(.Pointer { base: base, space: space }), span);
}

/// Applies a `layout(rgba32f, ...)` storage format and `readonly`/`writeonly` access
/// to a GLSL storage image type, returning the updated `Handle(Type)`.
pub fn applyImageFormatAndAccess(
    allocator: std.mem.Allocator,
    types: *UniqueArena(Type),
    ty: Handle(Type),
    format_opt: StorageFormat?,
    access_opt: StorageAccess?,
    span: Span,
): Handle(Type)! {
    const inner = types.get(ty).inner;
    let res: Handle(Type) = ty;
    switch (inner) {
        .Image { dim, arrayed, class: img_class } => {
            switch (img_class) {
                .Storage { format: old_fmt, access: old_acc } => {
                    const new_fmt = format_opt ?? old_fmt;
                    const new_acc = access_opt ?? old_acc;
                    res = try types.insert(allocator, Type.unnamed(.Image {
                        dim: dim,
                        arrayed: arrayed,
                        class: .Storage { format: new_fmt, access: new_acc },
                    }), span);
                },
                else => {},
            }
        },
        .BindingArray { base, size } => {
            const updated_base = try applyImageFormatAndAccess(allocator, types, base, format_opt, access_opt, span);
            if (!updated_base.eql(base)) {
                res = try types.insert(allocator, Type.unnamed(.BindingArray { base: updated_base, size: size }), span);
            }
        },
        else => {},
    }
    return res;
}

/// Computes the default Naga `Interpolation` for a stage input/output location variable.
pub fn defaultInterpolationForType(ty: Handle(Type), types: *const UniqueArena(Type)): Interpolation? {
    const inner = types.get(ty).inner;
    if (sc := scalarOfType(inner)) {
        if (sc.kind == .Sint || sc.kind == .Uint || sc.kind == .Bool) {
            return .Flat;
        }
        return .Perspective;
    }
    return null;
}

/// Computes the number of 16-byte location slots consumed by a stage input/output type.
pub fn locationSlotsUsed(ty: Handle(Type), types: *const UniqueArena(Type)): u32 {
    const inner = types.get(ty).inner;
    return switch (inner) {
        .Scalar => 1,
        .Vector { size, scalar } => if (scalar.width == 8 && (size == .Tri || size == .Quad)) 2 else 1,
        .Matrix { columns, rows, scalar } => blk: {
            const per_col: u32 = if (scalar.width == 8 && (rows == .Tri || rows == .Quad)) 2 else 1;
            break :blk columns.asU32() * per_col;
        },
        .Array { base, size } => blk: {
            const elem_slots = locationSlotsUsed(base, types);
            const count: u32 = switch (size) {
                .Constant(n) => n,
                else => 1,
            };
            break :blk elem_slots * count;
        },
        .Struct { members } => blk: {
            let total: u32 = 0;
            for (m of members) {
                total += locationSlotsUsed(m.ty, types);
            }
            break :blk total;
        },
        else => 1,
    };
}

/// Validates whether `ty` is legal for a stage `in`/`out` location binding.
pub fn isValidLocationType(ty: Handle(Type), types: *const UniqueArena(Type)): bool {
    const inner = types.get(ty).inner;
    return switch (inner) {
        .Scalar(s) => s.kind != .Bool,
        .Vector { scalar } => scalar.kind != .Bool,
        .Matrix => true,
        .Array { base, size } => switch (size) {
            .Constant => isValidLocationType(base, types),
            else => false,
        },
        .Struct { members } => blk: {
            for (m of members) {
                if (!isValidLocationType(m.ty, types)) {
                    break :blk false;
                }
            }
            break :blk true;
        },
        else => false,
    };
}

/// Converts a lowered expression to match `target_ty` when GLSL allows implicit conversion.
pub fn convertExprToType(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    expr: Handle(Expression),
    target_ty: Handle(Type),
    span: Span,
    body: *Block,
): Handle(Expression)! {
    const target_inner = ctx.module.types.get(target_ty).inner;
    const src_inner = try ctx.resolveTypeInner(allocator, expr, span);
    if (typeInnersEqual(src_inner, target_inner, &ctx.module.types)) {
        return expr;
    }
    if (dst_scalar := scalarOfType(target_inner)) {
        if (src_scalar := scalarOfType(src_inner)) {
            if (!src_scalar.eql(dst_scalar) && canImplicitlyConvert(src_scalar, dst_scalar)) {
                return ctx.addExpression(allocator, .As { expr: expr, target: dst_scalar }, span, body);
            }
        }
    }
    return expr;
}

/// Emits a zero-value expression in the current function for `ty`.
pub fn makeZeroLocalExpr(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    ty: Handle(Type),
    span: Span,
    body: *Block,
): Handle(Expression)! {
    const inner = ctx.module.types.get(ty).inner;
    let res: Handle(Expression) = undefined;
    switch (inner) {
        .Scalar(s) => {
            const lit = Literal.zero(s) ?? .F32(0.0);
            res = try ctx.addLiteral(allocator, lit, span, body);
        },
        else => {
            res = try ctx.addExpression(allocator, .ZeroValue(ty), span, body);
        },
    }
    return res;
}

// ============================================================================
// Section 2: std140 / std430 Layout & Offset Engine (`offset.rs`)
// ============================================================================

/// Detailed layout metrics returned for a type under a `StructLayout` rule.
pub struct DetailedTypeLayout {
    size: u32,
    alignment: u32,
    stride: u32,
    has_runtime_array: bool,
}

/// Explicit member layout overrides parsed from `layout(offset = N, align = M)`.
pub struct MemberLayoutOverride {
    explicit_offset: u32? = null,
    explicit_align: u32? = null,
}

/// Result of recursively rewriting a type for `std140` / `std430` block layout.
pub struct RewrittenLayoutType {
    ty: Handle(Type),
    layout: DetailedTypeLayout,
}

/// Aligns `value` up to a multiple of `alignment` (safe when `alignment <= 1`).
pub fn alignUpU32(alignment: u32, value: u32): u32 {
    if (alignment <= 1) {
        return value;
    }
    return roundUp(alignment, value);
}

/// Returns true if `alignment` is a non-zero power of two.
pub fn isPowerOfTwo(alignment: u32): bool {
    return alignment > 0 && (alignment & (alignment - 1)) == 0;
}

/// Computes the byte stride of an array whose element has layout `elem` under `layout`.
pub fn computeArrayStride(elem: GlslTypeLayout, layout: StructLayout): u32 {
    let arr_align = elem.alignment;
    if (layout == .Std140) {
        arr_align = alignUpU32(16, arr_align);
    }
    return alignUpU32(arr_align, elem.size);
}

/// Rewrites `ty` recursively so all nested `Array` strides and `Struct` member offsets/spans
/// conform to `layout` (`std140` or `std430`), validating unsupported `std140` matrix forms.
pub fn rewriteTypeForBlockLayout(
    allocator: std.mem.Allocator,
    ty: Handle(Type),
    meta: Span,
    layout: StructLayout,
    types: *UniqueArena(Type),
    errors: *std.ArrayListUnmanaged(GlslError),
): RewrittenLayoutType! {
    const type_obj = types.get(ty);
    const inner = type_obj.inner;
    return switch (inner) {
        .Scalar(s) => RewrittenLayoutType{
            ty: ty,
            layout: DetailedTypeLayout{ size: u32(s.width), alignment: u32(s.width), stride: u32(s.width), has_runtime_array: false },
        },
        .Atomic(s) => RewrittenLayoutType{
            ty: ty,
            layout: DetailedTypeLayout{ size: u32(s.width), alignment: u32(s.width), stride: u32(s.width), has_runtime_array: false },
        },
        .Vector { size, scalar } => blk: {
            const count = size.asU32();
            const align_count: u32 = if (size == .Tri) 4 else count;
            const sz = count * u32(scalar.width);
            const al = align_count * u32(scalar.width);
            break :blk RewrittenLayoutType{
                ty: ty,
                layout: DetailedTypeLayout{ size: sz, alignment: al, stride: al, has_runtime_array: false },
            };
        },
        .Matrix { columns, rows, scalar } => blk: {
            if (layout == .Std140) {
                if (scalar.kind == .Float && scalar.width == 2) {
                    try errors.append(allocator, GlslError.new(
                        .UnsupportedF16MatrixInStd140 { columns: columns.asU8(), rows: rows.asU8() },
                        meta,
                    ));
                } else if (rows == .Bi) {
                    try errors.append(allocator, GlslError.new(
                        .UnsupportedMatrixWithTwoRowsInStd140 { columns: columns.asU8() },
                        meta,
                    ));
                }
            }
            const row_align_count: u32 = if (rows == .Tri) 4 else rows.asU32();
            let col_align: u32 = row_align_count * u32(scalar.width);
            if (layout == .Std140 && col_align < 16) {
                col_align = 16;
            }
            const total_size = columns.asU32() * col_align;
            break :blk RewrittenLayoutType{
                ty: ty,
                layout: DetailedTypeLayout{ size: total_size, alignment: col_align, stride: col_align, has_runtime_array: false },
            };
        },
        .Array { base, size, stride: existing_stride } => blk: {
            const elem_rw = try rewriteTypeForBlockLayout(allocator, base, meta, layout, types, errors);
            let arr_align = elem_rw.layout.alignment;
            if (layout == .Std140) {
                arr_align = alignUpU32(16, arr_align);
            }
            const computed_stride = alignUpU32(arr_align, elem_rw.layout.size);
            const final_stride = if (computed_stride > 0) computed_stride else existing_stride;
            const new_ty = try types.insert(allocator, Type.unnamed(.Array {
                base: elem_rw.ty,
                size: size,
                stride: final_stride,
            }), meta);
            const is_dyn = (size == .Dynamic);
            const total_size: u32 = switch (size) {
                .Constant(n) => n * final_stride,
                .Pending | .Dynamic => final_stride,
            };
            break :blk RewrittenLayoutType{
                ty: new_ty,
                layout: DetailedTypeLayout{
                    size: total_size,
                    alignment: arr_align,
                    stride: final_stride,
                    has_runtime_array: is_dyn || elem_rw.layout.has_runtime_array,
                },
            };
        },
        .Struct { members } => blk: {
            let new_members = try allocator.alloc(StructMember, members.len);
            let max_align: u32 = if (layout == .Std140) 16 else 1;
            let cur_offset: u32 = 0;
            let has_rt = false;
            let i: usize = 0;
            while (i < members.len) {
                const m = members[i];
                const mrw = try rewriteTypeForBlockLayout(allocator, m.ty, meta, layout, types, errors);
                if (mrw.layout.has_runtime_array) {
                    has_rt = true;
                    if (i + 1 < members.len) {
                        try errors.append(allocator, GlslError.semantic("Runtime-sized array must be the last member of a buffer block", meta));
                    }
                }
                if (mrw.layout.alignment > max_align) {
                    max_align = mrw.layout.alignment;
                }
                cur_offset = alignUpU32(mrw.layout.alignment, cur_offset);
                new_members[i] = StructMember{ name: m.name, ty: mrw.ty, binding: m.binding, offset: cur_offset };
                cur_offset += mrw.layout.size;
                i += 1;
            }
            const total_span = alignUpU32(max_align, cur_offset);
            const new_ty = try types.insert(allocator, Type{
                name: type_obj.name,
                inner: .Struct { members: new_members, span: total_span },
            }, meta);
            break :blk RewrittenLayoutType{
                ty: new_ty,
                layout: DetailedTypeLayout{ size: total_span, alignment: max_align, stride: total_span, has_runtime_array: has_rt },
            };
        },
        else => RewrittenLayoutType{
            ty: ty,
            layout: DetailedTypeLayout{ size: 0, alignment: 1, stride: 1, has_runtime_array: false },
        },
    };
}

/// Computes offsets and total span for a slice of `StructMember`s with optional per-member
/// `layout(offset = N, align = M)` overrides, rewriting nested array/struct types for `layout`.
pub fn layoutStructMembersWithOverrides(
    allocator: std.mem.Allocator,
    members: []StructMember,
    overrides: []const MemberLayoutOverride,
    meta: Span,
    layout: StructLayout,
    types: *UniqueArena(Type),
    errors: *std.ArrayListUnmanaged(GlslError),
): DetailedTypeLayout! {
    let max_align: u32 = if (layout == .Std140) 16 else 1;
    let cur_offset: u32 = 0;
    let has_rt = false;

    let m_ptr = members.ptr;
    let i: usize = 0;
    while (i < members.len) {
        const rw = try rewriteTypeForBlockLayout(allocator, m_ptr[i].ty, meta, layout, types, errors);
        m_ptr[i].ty = rw.ty;

        if (rw.layout.has_runtime_array) {
            has_rt = true;
            if (i + 1 < members.len) {
                try errors.append(allocator, GlslError.semantic("Runtime-sized array must be the last member of a block", meta));
            }
        }

        let member_align = rw.layout.alignment;
        if (i < overrides.len) {
            if (exp_align := overrides[i].explicit_align) {
                if (!isPowerOfTwo(exp_align)) {
                    try errors.append(allocator, GlslError.semantic("layout(align) qualifier must be a power of two", meta));
                } else if (exp_align > member_align) {
                    member_align = exp_align;
                }
            }
        }
        if (member_align > max_align) {
            max_align = member_align;
        }
        cur_offset = alignUpU32(member_align, cur_offset);

        if (i < overrides.len) {
            if (exp_off := overrides[i].explicit_offset) {
                if (exp_off < cur_offset) {
                    try errors.append(allocator, GlslError.semantic("Explicit layout(offset) overlaps previous struct member", meta));
                } else if (member_align > 1 && (exp_off % member_align) != 0) {
                    try errors.append(allocator, GlslError.semantic("Explicit layout(offset) is not properly aligned for member type", meta));
                } else {
                    cur_offset = exp_off;
                }
            }
        }
        m_ptr[i].offset = cur_offset;
        cur_offset += rw.layout.size;
        i += 1;
    }

    const total_span = alignUpU32(max_align, cur_offset);
    return DetailedTypeLayout{ size: total_span, alignment: max_align, stride: total_span, has_runtime_array: has_rt };
}

// ============================================================================
// Section 3: Built-in Variable Management (`variables.rs`)
// ============================================================================

/// Resolved built-in variable descriptor with interned `Handle(Type)`.
pub struct BuiltinVarResolved {
    name: string,
    builtin: BuiltIn,
    ty: Handle(Type),
    storage: StorageQualifier,
    mutable: bool,
}

/// Extended lookup for GLSL built-in variables including `gl_ClipDistance`,
/// `gl_CullDistance`, `gl_SampleIndex`, plus all builtins from `front_glsl_builtins`.
pub fn lookupExtendedBuiltinVariable(
    allocator: std.mem.Allocator,
    types: *UniqueArena(Type),
    name: string,
    stage: ShaderStage,
    span: Span,
): BuiltinVarResolved?! {
    if (desc := lookupBuiltinVariable(name, stage)) {
        const ty_h = try types.insert(allocator, Type.unnamed(desc.ty), span);
        return BuiltinVarResolved{
            name: desc.name,
            builtin: desc.builtin,
            ty: ty_h,
            storage: desc.storage,
            mutable: desc.mutable,
        };
    }

    if (std.mem.eql(u8, name, "gl_ClipDistance")) {
        const f32_ty = try types.insert(allocator, Type.unnamed(.Scalar(Scalar.F32)), span);
        const arr_ty = try types.insert(allocator, Type.unnamed(.Array { base: f32_ty, size: .Constant(1), stride: 4 }), span);
        const is_out = (stage == .Vertex);
        return BuiltinVarResolved{
            name: name,
            builtin: .ClipDistances,
            ty: arr_ty,
            storage: if (is_out) .Output else .Input,
            mutable: is_out,
        };
    }

    if (std.mem.eql(u8, name, "gl_CullDistance")) {
        const f32_ty = try types.insert(allocator, Type.unnamed(.Scalar(Scalar.F32)), span);
        const arr_ty = try types.insert(allocator, Type.unnamed(.Array { base: f32_ty, size: .Constant(1), stride: 4 }), span);
        const is_out = (stage == .Vertex);
        return BuiltinVarResolved{
            name: name,
            builtin: .CullDistance,
            ty: arr_ty,
            storage: if (is_out) .Output else .Input,
            mutable: is_out,
        };
    }

    if (std.mem.eql(u8, name, "gl_SampleIndex")) {
        const u32_ty = try types.insert(allocator, Type.unnamed(.Scalar(Scalar.U32)), span);
        return BuiltinVarResolved{
            name: name,
            builtin: .SampleIndex,
            ty: u32_ty,
            storage: .Input,
            mutable: false,
        };
    }

    return null;
}

/// Ensures a GLSL built-in variable exists in `module.global_variables`, `entry_args`, and `lookup_global`.
pub fn ensureBuiltinVariable(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    name: string,
    span: Span,
): GlobalLookup?! {
    if (existing := state.findGlobal(name)) {
        return existing;
    }
    const resolved_opt = try lookupExtendedBuiltinVariable(allocator, &state.module.types, name, state.meta.stage, span);
    if (resolved_opt == null) {
        return null;
    }
    const resolved = resolved_opt.?;

    const gv = try state.module.global_variables.append(allocator, GlobalVariable{
        name: resolved.name,
        space: .Private,
        binding: null,
        ty: resolved.ty,
        init: null,
    }, span);

    const entry_idx = state.entry_args.items.len;
    try state.entry_args.append(allocator, EntryArg{
        name: resolved.name,
        binding: .BuiltIn(resolved.builtin),
        handle: gv,
        storage: resolved.storage,
    });

    const lookup = GlobalLookup{ kind: .Variable(gv), entry_arg: entry_idx, mutable: resolved.mutable };
    try state.registerGlobal(allocator, resolved.name, lookup);
    return lookup;
}

/// Handles GLSL built-in redeclarations (`invariant gl_Position`, `gl_FragDepth`, `gl_ClipDistance[N]`, etc.).
pub fn redeclareBuiltinVariable(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    name: string,
    ty_override: Handle(Type)?,
    qualifiers: *TypeQualifiers,
    span: Span,
): bool! {
    if (std.mem.eql(u8, name, "gl_FragDepth")) {
        if (qualifiers.takeLayoutFlag("depth_greater")) {
            state.meta.depth_mode = .Allow { conservative: .GreaterEqual };
        } else if (qualifiers.takeLayoutFlag("depth_less")) {
            state.meta.depth_mode = .Allow { conservative: .LessEqual };
        } else if (qualifiers.takeLayoutFlag("depth_unchanged")) {
            state.meta.depth_mode = .Allow { conservative: .Unchanged };
        } else if (qualifiers.takeLayoutFlag("depth_any")) {
            state.meta.depth_mode = null;
        }
    }

    if (std.mem.eql(u8, name, "gl_FragCoord")) {
        * = qualifiers.takeLayoutFlag("origin_upper_left");
        * = qualifiers.takeLayoutFlag("pixel_center_integer");
    }

    const ensured_opt = try ensureBuiltinVariable(allocator, state, name, span);
    if (ensured_opt == null) {
        return false;
    }
    const ensured = ensured_opt.?;

    if (qualifiers.invariant != null && std.mem.eql(u8, name, "gl_Position")) {
        if (idx := ensured.entry_arg) {
            if (idx < state.entry_args.items.len) {
                state.entry_args.items[idx].binding = .BuiltIn(.Position { invariant: true });
            }
        }
        qualifiers.invariant = null;
    }

    if (override_ty := ty_override) {
        if (std.mem.eql(u8, name, "gl_ClipDistance") || std.mem.eql(u8, name, "gl_CullDistance")) {
            switch (ensured.kind) {
                .Variable(gv_handle) => {
                    state.module.global_variables.getPtr(gv_handle).ty = override_ty;
                },
                else => {},
            }
        }
    }

    return true;
}

// ============================================================================
// Section 4: Global Constant Expression Evaluation (`variables.rs`)
// ============================================================================

/// Evaluates a constant HIR expression into a `Module.global_expressions` handle.
pub fn hirToGlobalConstExpr(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    stmt: *const StmtContext,
    hir_handle: Handle(HirExpr),
): Handle(Expression)?! {
    const hir = stmt.getConstPtr(hir_handle);
    let result: Handle(Expression)? = null;

    switch (hir.kind) {
        .Literal(lit) => {
            result = try state.module.global_expressions.append(allocator, .Literal(lit), hir.meta);
        },
        .Variable(vref) => {
            if (c := vref.constant) {
                result = try state.module.global_expressions.append(allocator, .Constant(c), hir.meta);
            }
        },
        .Unary { op, expr } => {
            const inner_opt = try hirToGlobalConstExpr(allocator, state, stmt, expr);
            if (inner := inner_opt) {
                result = try state.module.global_expressions.append(allocator, .Unary { op: op, expr: inner }, hir.meta);
            }
        },
        .Binary { left, op, right } => {
            const l_opt = try hirToGlobalConstExpr(allocator, state, stmt, left);
            const r_opt = try hirToGlobalConstExpr(allocator, state, stmt, right);
            if (l := l_opt) {
                if (r := r_opt) {
                    result = try state.module.global_expressions.append(allocator, .Binary { op: op, left: l, right: r }, hir.meta);
                }
            }
        },
        .Call(call) => {
            switch (call.kind) {
                .TypeConstructor(ty_handle) => {
                    result = try lowerConstTypeConstructor(allocator, state, stmt, ty_handle, call.args.items, hir.meta);
                },
                .Function => {},
            }
        },
        .Conditional { condition, accept, reject } => {
            const c_opt = try hirToGlobalConstExpr(allocator, state, stmt, condition);
            const a_opt = try hirToGlobalConstExpr(allocator, state, stmt, accept);
            const r_opt = try hirToGlobalConstExpr(allocator, state, stmt, reject);
            if (c := c_opt) {
                if (a := a_opt) {
                    if (r := r_opt) {
                        result = try state.module.global_expressions.append(allocator, .Select { condition: c, accept: a, reject: r }, hir.meta);
                    }
                }
            }
        },
        else => {},
    }
    return result;
}

/// Lowers a constant type constructor into `Module.global_expressions`.
fn lowerConstTypeConstructor(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    stmt: *const StmtContext,
    ty_handle: Handle(Type),
    args: []const Handle(HirExpr),
    span: Span,
): Handle(Expression)?! {
    const target_inner = state.module.types.get(ty_handle).inner;
    let handled = false;
    let special_res: Handle(Expression)? = null;
    switch (target_inner) {
        .Scalar(dst_scalar) => {
            handled = true;
            if (args.len == 1) {
                const arg_opt = try hirToGlobalConstExpr(allocator, state, stmt, args[0]);
                if (arg := arg_opt) {
                    special_res = try state.module.global_expressions.append(allocator, .As { expr: arg, target: dst_scalar }, span);
                }
            }
        },
        .Vector { size } => {
            if (args.len == 1) {
                handled = true;
                const arg_opt = try hirToGlobalConstExpr(allocator, state, stmt, args[0]);
                if (arg := arg_opt) {
                    special_res = try state.module.global_expressions.append(allocator, .Splat { size: size, value: arg }, span);
                }
            }
        },
        else => {},
    }
    if (handled) {
        return special_res;
    }

    let comps = try allocator.alloc(Handle(Expression), args.len);
    let i: usize = 0;
    while (i < args.len) {
        const arg_opt = try hirToGlobalConstExpr(allocator, state, stmt, args[i]);
        if (arg_opt == null) {
            allocator.free(comps);
            return null;
        }
        comps[i] = arg_opt.?;
        i += 1;
    }
    return try state.module.global_expressions.append(allocator, .Compose { ty: ty_handle, components: comps }, span);
}

/// Evaluates a constant HIR expression to an `i64`, resolving module-level `Constant` handles.
pub fn evalConstExprI64(state: *const GlslProgramState, stmt: *const StmtContext, handle: Handle(HirExpr)): i64? {
    if (v := evalHirConstI64(stmt, handle)) {
        return v;
    }
    const hir = stmt.getConstPtr(handle);
    return switch (hir.kind) {
        .Variable(vref) => blk: {
            if (c_handle := vref.constant) {
                break :blk evalGlobalExprI64(state, state.module.constants.get(c_handle).init);
            }
            break :blk null;
        },
        .Unary { op, expr } => blk: {
            const v = evalConstExprI64(state, stmt, expr) ?? break :blk null;
            break :blk switch (op) {
                .Negate => -v,
                .BitwiseNot => ~v,
                else => null,
            };
        },
        .Binary { left, op, right } => blk: {
            const l = evalConstExprI64(state, stmt, left) ?? break :blk null;
            const r = evalConstExprI64(state, stmt, right) ?? break :blk null;
            break :blk switch (op) {
                .Add => l + r,
                .Subtract => l - r,
                .Multiply => l * r,
                .Divide => if (r != 0) @divTrunc(l, r) else null,
                .Modulo => if (r != 0) @rem(l, r) else null,
                .And => l & r,
                .InclusiveOr => l | r,
                .ExclusiveOr => l ^ r,
                .ShiftLeft => if (r >= 0 && r < 63) (l << u6(@intCast(r))) else null,
                .ShiftRight => if (r >= 0 && r < 63) (l >> u6(@intCast(r))) else null,
                else => null,
            };
        },
        else => null,
    };
}

/// Evaluates a `Module.global_expressions` handle to an `i64` if it is a constant integer expression.
pub fn evalGlobalExprI64(state: *const GlslProgramState, expr_handle: Handle(Expression)): i64? {
    const expr = state.module.global_expressions.get(expr_handle);
    return switch (expr) {
        .Literal(lit) => switch (lit) {
            .I32(v) => i64(v),
            .U32(v) => i64(v),
            .I64(v) => v,
            .U64(v) => i64(@intCast(v)),
            .AbstractInt(v) => v,
            else => null,
        },
        .Constant(c_handle) => evalGlobalExprI64(state, state.module.constants.get(c_handle).init),
        .Unary { op, expr: sub } => blk: {
            const v = evalGlobalExprI64(state, sub) ?? break :blk null;
            break :blk switch (op) {
                .Negate => -v,
                .BitwiseNot => ~v,
                else => null,
            };
        },
        .Binary { op, left, right } => blk: {
            const l = evalGlobalExprI64(state, left) ?? break :blk null;
            const r = evalGlobalExprI64(state, right) ?? break :blk null;
            break :blk switch (op) {
                .Add => l + r,
                .Subtract => l - r,
                .Multiply => l * r,
                .Divide => if (r != 0) @divTrunc(l, r) else null,
                .Modulo => if (r != 0) @rem(l, r) else null,
                .And => l & r,
                .InclusiveOr => l | r,
                .ExclusiveOr => l ^ r,
                else => null,
            };
        },
        else => null,
    };
}

/// Evaluates a constant HIR expression to a non-negative `u32`.
pub fn evalConstExprU32(state: *const GlslProgramState, stmt: *const StmtContext, handle: Handle(HirExpr)): u32? {
    const v = evalConstExprI64(state, stmt, handle) ?? return null;
    if (v < 0 || v > i64(std.math.maxInt(u32))) {
        return null;
    }
    return u32(@intCast(v));
}

/// Appends a `ZeroValue` global expression for `ty`.
pub fn makeZeroGlobalExpr(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ty: Handle(Type),
    span: Span,
): Handle(Expression)! {
    const inner = state.module.types.get(ty).inner;
    let res: Handle(Expression) = undefined;
    switch (inner) {
        .Scalar(s) => {
            const lit = Literal.zero(s) ?? .F32(0.0);
            res = try state.module.global_expressions.append(allocator, .Literal(lit), span);
        },
        else => {
            res = try state.module.global_expressions.append(allocator, .ZeroValue(ty), span);
        },
    }
    return res;
}

// ============================================================================
// Section 5: Global Variable, Interface Block & Local Variable Lowering
// ============================================================================

/// Specification for declaring a global variable in a GLSL shader.
pub struct GlobalVarSpec {
    name: string,
    ty: Handle(Type),
    init_expr: Handle(Expression)? = null,
    memory_decorations: MemoryDecorations = MemoryDecorations.EMPTY,
    span: Span,
}

/// Specification for a single member inside a GLSL interface block.
pub struct InterfaceBlockMemberSpec {
    name: string,
    ty: Handle(Type),
    binding: Binding? = null,
    layout_override: MemberLayoutOverride = MemberLayoutOverride{},
    span: Span,
}

/// Specification for a GLSL interface block (`uniform`/`buffer`/`in`/`out` block).
pub struct InterfaceBlockSpec {
    block_name: string,
    instance_name: string? = null,
    instance_array_size: ArraySize? = null,
    members: []const InterfaceBlockMemberSpec,
    memory_decorations: MemoryDecorations = MemoryDecorations.EMPTY,
    span: Span,
}

/// Specification for declaring a local variable inside a GLSL function body.
pub struct LocalVarSpec {
    name: string,
    ty: Handle(Type),
    is_const: bool = false,
    init_hir: Handle(HirExpr)? = null,
    span: Span,
}

/// Declares a module-level GLSL variable (`in`, `out`, `uniform`, `buffer`, `shared`, `const`, or `Private`),
/// creating the corresponding Naga `GlobalVariable`, `Constant`, `Override`, and/or `EntryArg`.
pub fn addGlobalVariable(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    qualifiers: *TypeQualifiers,
    spec: GlobalVarSpec,
): GlobalLookup! {
    if (std.mem.startsWith(u8, spec.name, "gl_")) {
        const was_builtin = try redeclareBuiltinVariable(allocator, state, spec.name, spec.ty, qualifiers, spec.span);
        if (was_builtin) {
            if (existing := state.findGlobal(spec.name)) {
                return existing;
            }
        }
    }

    if (state.findGlobal(spec.name) != null) {
        try state.errors.append(allocator, GlslError.new(.VariableAlreadyDeclared(spec.name), spec.span));
    }

    const binding_num = qualifiers.takeLayoutUint("binding");
    const set_num = qualifiers.takeLayoutUint("set");
    const location_num = qualifiers.takeLayoutUint("location");
    const index_num = qualifiers.takeIndex();
    const constant_id = qualifiers.takeLayoutUint("constant_id");
    const is_push_constant = qualifiers.takeLayoutFlag("push_constant");
    const storage_fmt = qualifiers.takeStorageFormat();
    * = qualifiers.takeLayoutUint("input_attachment_index");
    * = qualifiers.takeLayoutUint("component");

    let storage_acc_opt: StorageAccess? = null;
    if (sa := qualifiers.storage_access) {
        storage_acc_opt = sa.value;
    }
    const final_ty = try applyImageFormatAndAccess(allocator, &state.module.types, spec.ty, storage_fmt, storage_acc_opt, spec.span);
    const storage_q = qualifiers.storage.value;

    // Case 1: `const` (or `layout(constant_id = N) const` -> Override)
    if (storage_q == .Const) {
        if (cid := constant_id) {
            const ov_handle = try state.module.overrides.append(allocator, Override{
                name: spec.name,
                id: u16(@truncate(cid)),
                ty: final_ty,
                init: spec.init_expr,
            }, spec.span);
            const lookup = GlobalLookup{ kind: .Override { override_handle: ov_handle, ty: final_ty }, entry_arg: null, mutable: false };
            try state.registerGlobal(allocator, spec.name, lookup);
            return lookup;
        }

        let init_h: Handle(Expression) = undefined;
        if (ie := spec.init_expr) {
            init_h = ie;
        } else {
            init_h = try makeZeroGlobalExpr(allocator, state, final_ty, spec.span);
        }
        const const_handle = try state.module.constants.append(allocator, Constant{
            name: spec.name,
            ty: final_ty,
            init: init_h,
        }, spec.span);
        const lookup = GlobalLookup{ kind: .Constant { constant: const_handle, ty: final_ty }, entry_arg: null, mutable: false };
        try state.registerGlobal(allocator, spec.name, lookup);
        return lookup;
    }

    // Case 2: Stage `in` or `out` variable -> Private global + EntryArg
    if (storage_q == .Input || storage_q == .Output) {
        const loc = location_num ?? 0;
        const is_fragment_output = (state.meta.stage == .Fragment && storage_q == .Output);
        const is_vertex_input = (state.meta.stage == .Vertex && storage_q == .Input);

        let interp: Interpolation? = null;
        if (iq := qualifiers.interpolation) {
            interp = iq.value;
            qualifiers.interpolation = null;
        } else if (!is_fragment_output && !is_vertex_input) {
            interp = defaultInterpolationForType(final_ty, &state.module.types);
        }

        let samp: Sampling? = null;
        if (sq := qualifiers.sampling) {
            samp = sq.value;
            qualifiers.sampling = null;
        }
        if (qualifiers.invariant != null) {
            qualifiers.invariant = null;
        }

        const binding_val: Binding = .Location {
            location: loc,
            interpolation: interp,
            sampling: samp,
            blend_src: index_num,
            per_primitive: false,
        };

        const gv_handle = try state.module.global_variables.append(allocator, GlobalVariable{
            name: spec.name,
            space: .Private,
            binding: null,
            ty: final_ty,
            init: null,
        }, spec.span);

        const entry_idx = state.entry_args.items.len;
        try state.entry_args.append(allocator, EntryArg{
            name: spec.name,
            binding: binding_val,
            handle: gv_handle,
            storage: storage_q,
        });

        const lookup = GlobalLookup{ kind: .Variable(gv_handle), entry_arg: entry_idx, mutable: storage_q == .Output };
        try state.registerGlobal(allocator, spec.name, lookup);
        return lookup;
    }

    // Case 3: AddressSpace-backed globals (`uniform`, `buffer`, `shared`, `push_constant`, `Private`)
    let space: AddressSpace = .Private;
    let mutable = true;
    let res_binding: ResourceBinding? = null;

    if (is_push_constant) {
        space = .Immediate;
        mutable = false;
    } else {
        switch (storage_q) {
            .AddressSpace(as_val) => {
                switch (as_val) {
                    .Uniform => {
                        space = if (typeContainsOpaque(final_ty, &state.module.types)) .Handle else .Uniform;
                        mutable = false;
                        if (b := binding_num) {
                            res_binding = ResourceBinding.new(set_num ?? 0, b);
                        }
                    },
                    .Storage => {
                        const acc = storage_acc_opt ?? StorageAccess.LOAD_STORE;
                        qualifiers.storage_access = null;
                        space = .Storage { access: acc };
                        mutable = acc.contains(StorageAccess.STORE);
                        if (b := binding_num) {
                            res_binding = ResourceBinding.new(set_num ?? 0, b);
                        }
                    },
                    .WorkGroup => { space = .WorkGroup; mutable = true; },
                    .Immediate => { space = .Immediate; mutable = false; },
                    else => { space = .Private; mutable = true; },
                }
            },
            else => { space = .Private; mutable = true; },
        }
    }

    if (space == .Handle && qualifiers.storage_access != null) {
        qualifiers.storage_access = null;
    }

    const gv_handle = try state.module.global_variables.append(allocator, GlobalVariable{
        name: spec.name,
        space: space,
        binding: res_binding,
        ty: final_ty,
        init: if (space == .Private) spec.init_expr else null,
        memory_decorations: spec.memory_decorations,
    }, spec.span);

    const lookup = GlobalLookup{ kind: .Variable(gv_handle), entry_arg: null, mutable: mutable };
    try state.registerGlobal(allocator, spec.name, lookup);
    return lookup;
}

/// Declares a GLSL interface block (`uniform`/`buffer`/`push_constant`/`in`/`out` block).
pub fn addInterfaceBlock(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    qualifiers: *TypeQualifiers,
    spec: InterfaceBlockSpec,
    default_uniform_layout: StructLayout,
    default_buffer_layout: StructLayout,
): void! {
    if (std.mem.eql(u8, spec.block_name, "gl_PerVertex")) {
        for (m of spec.members) {
            if (std.mem.startsWith(u8, m.name, "gl_")) {
                * = try redeclareBuiltinVariable(allocator, state, m.name, m.ty, qualifiers, m.span);
            }
        }
        return;
    }

    const storage_q = qualifiers.storage.value;
    const is_push_constant = qualifiers.takeLayoutFlag("push_constant");
    const binding_num = qualifiers.takeLayoutUint("binding");
    const set_num = qualifiers.takeLayoutUint("set");
    const base_location = qualifiers.takeLayoutUint("location");
    const explicit_layout = qualifiers.takeStructLayout();

    let block_layout: StructLayout = default_uniform_layout;
    if (el := explicit_layout) {
        block_layout = el;
    } else if (is_push_constant) {
        block_layout = .Std430;
    } else {
        switch (storage_q) {
            .AddressSpace(as_val) => {
                if (as_val == .Storage) {
                    block_layout = default_buffer_layout;
                }
            },
            else => { block_layout = .Std430; },
        }
    }

    // Case A: Stage `in` / `out` interface block
    if (storage_q == .Input || storage_q == .Output) {
        let cur_loc: u32 = base_location ?? 0;
        let members = try allocator.alloc(StructMember, spec.members.len);
        let overrides = try allocator.alloc(MemberLayoutOverride, spec.members.len);
        defer allocator.free(overrides);

        let i: usize = 0;
        while (i < spec.members.len) {
            const m = spec.members[i];
            let member_binding: Binding? = m.binding;
            if (member_binding == null) {
                let interp: Interpolation? = defaultInterpolationForType(m.ty, &state.module.types);
                if (iq := qualifiers.interpolation) {
                    interp = iq.value;
                }
                let samp: Sampling? = null;
                if (sq := qualifiers.sampling) {
                    samp = sq.value;
                }
                member_binding = .Location {
                    location: cur_loc,
                    interpolation: interp,
                    sampling: samp,
                    blend_src: null,
                    per_primitive: false,
                };
                cur_loc += locationSlotsUsed(m.ty, &state.module.types);
            }
            members[i] = StructMember{ name: m.name, ty: m.ty, binding: member_binding, offset: 0 };
            overrides[i] = m.layout_override;
            i += 1;
        }

        const layout_info = try layoutStructMembersWithOverrides(
            allocator, members, overrides, spec.span, .Std430, &state.module.types, &state.errors,
        );
        const struct_ty = try state.module.types.insert(
            allocator, Type.named(spec.block_name, .Struct { members: members, span: layout_info.size }), spec.span,
        );
        let block_ty = struct_ty;
        if (arr_sz := spec.instance_array_size) {
            block_ty = try wrapInArrayType(allocator, &state.module.types, struct_ty, arr_sz, spec.span);
        }

        const gv_name = spec.instance_name ?? spec.block_name;
        const gv_handle = try state.module.global_variables.append(allocator, GlobalVariable{
            name: gv_name,
            space: .Private,
            binding: null,
            ty: block_ty,
            init: null,
        }, spec.span);

        if (inst := spec.instance_name) {
            try state.registerGlobal(allocator, inst, GlobalLookup{
                kind: .Variable(gv_handle),
                entry_arg: null,
                mutable: storage_q == .Output,
            });
        } else {
            let mi: usize = 0;
            while (mi < spec.members.len) {
                const m = spec.members[mi];
                const m_gv = try state.module.global_variables.append(allocator, GlobalVariable{
                    name: m.name,
                    space: .Private,
                    binding: null,
                    ty: members[mi].ty,
                    init: null,
                }, m.span);
                const eidx = state.entry_args.items.len;
                try state.entry_args.append(allocator, EntryArg{
                    name: m.name,
                    binding: members[mi].binding ?? Binding.location(u32(mi), null, null),
                    handle: m_gv,
                    storage: storage_q,
                });
                try state.registerGlobal(allocator, m.name, GlobalLookup{
                    kind: .Variable(m_gv),
                    entry_arg: eidx,
                    mutable: storage_q == .Output,
                });
                mi += 1;
            }
        }
        qualifiers.interpolation = null;
        qualifiers.sampling = null;
        qualifiers.invariant = null;
        return;
    }

    // Case B: UBO (`uniform`), SSBO (`buffer`), or Push Constant (`layout(push_constant) uniform`)
    let members = try allocator.alloc(StructMember, spec.members.len);
    let overrides = try allocator.alloc(MemberLayoutOverride, spec.members.len);
    defer allocator.free(overrides);

    let i: usize = 0;
    while (i < spec.members.len) {
        const m = spec.members[i];
        members[i] = StructMember{ name: m.name, ty: m.ty, binding: null, offset: 0 };
        overrides[i] = m.layout_override;
        i += 1;
    }

    const layout_info = try layoutStructMembersWithOverrides(
        allocator, members, overrides, spec.span, block_layout, &state.module.types, &state.errors,
    );
    const struct_ty = try state.module.types.insert(
        allocator, Type.named(spec.block_name, .Struct { members: members, span: layout_info.size }), spec.span,
    );
    let block_ty = struct_ty;
    if (arr_sz := spec.instance_array_size) {
        block_ty = try wrapInArrayType(allocator, &state.module.types, struct_ty, arr_sz, spec.span);
    }

    let space: AddressSpace = .Uniform;
    let mutable = false;
    let res_binding: ResourceBinding? = null;

    if (is_push_constant) {
        space = .Immediate;
        mutable = false;
    } else {
        switch (storage_q) {
            .AddressSpace(as_val) => {
                if (as_val == .Storage) {
                    let acc: StorageAccess = StorageAccess.LOAD_STORE;
                    if (sa := qualifiers.storage_access) {
                        acc = sa.value;
                    }
                    qualifiers.storage_access = null;
                    space = .Storage { access: acc };
                    mutable = acc.contains(StorageAccess.STORE);
                } else {
                    space = .Uniform;
                    mutable = false;
                }
            },
            else => { space = .Uniform; mutable = false; },
        }
        if (b := binding_num) {
            res_binding = ResourceBinding.new(set_num ?? 0, b);
        }
    }

    const gv_name = spec.instance_name ?? spec.block_name;
    const gv_handle = try state.module.global_variables.append(allocator, GlobalVariable{
        name: gv_name,
        space: space,
        binding: res_binding,
        ty: block_ty,
        init: null,
        memory_decorations: spec.memory_decorations,
    }, spec.span);

    if (inst := spec.instance_name) {
        try state.registerGlobal(allocator, inst, GlobalLookup{
            kind: .Variable(gv_handle),
            entry_arg: null,
            mutable: mutable,
        });
    } else {
        let mi: usize = 0;
        while (mi < spec.members.len) {
            const m = spec.members[mi];
            try state.registerGlobal(allocator, m.name, GlobalLookup{
                kind: .BlockSelect { variable: gv_handle, member_index: u32(mi) },
                entry_arg: null,
                mutable: mutable,
            });
            mi += 1;
        }
    }
}

/// Declares a local variable inside a GLSL function body, lowering its optional initializer
/// and registering it in `ctx.symbol_table`.
pub fn addLocalVariable(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    spec: LocalVarSpec,
    body: *Block,
): VariableReference! {
    if (ctx.symbol_table.lookupCurrentScope(spec.name) != null) {
        try state.errors.append(allocator, GlslError.new(.VariableAlreadyDeclared(spec.name), spec.span));
    }

    let folded_const: Handle(Constant)? = null;
    if (spec.is_const) {
        if (init_hir := spec.init_hir) {
            if (gexpr := try hirToGlobalConstExpr(allocator, state, stmt, init_hir)) {
                folded_const = try state.module.constants.append(allocator, Constant{
                    name: spec.name,
                    ty: spec.ty,
                    init: gexpr,
                }, spec.span);
            }
        }
    }

    if (c_handle := folded_const) {
        const c_expr = try ctx.addExpression(allocator, .Constant(c_handle), spec.span, body);
        const var_ref = VariableReference{
            expr: c_expr,
            load: false,
            mutable: false,
            constant: c_handle,
            constant_ty: spec.ty,
            entry_arg: null,
        };
        * = try ctx.addVar(allocator, spec.name, var_ref);
        return var_ref;
    }

    const ptr_expr = try ctx.addLocalVar(allocator, spec.name, spec.ty, null, spec.span, body);
    if (init_hir := spec.init_hir) {
        const init_low = try lowerHirExpr(allocator, state, ctx, stmt, init_hir, .Rhs, body);
        let init_val = try ctx.loadIfPointer(allocator, init_low.handle, spec.span, body);
        init_val = try convertExprToType(allocator, ctx, init_val, spec.ty, spec.span, body);
        try ctx.emitRestart(allocator, body, spec.span);
        try body.push(allocator, .Store { pointer: ptr_expr, value: init_val }, spec.span);
    }

    const var_ref = VariableReference{
        expr: ptr_expr,
        load: true,
        mutable: !spec.is_const,
        constant: null,
        constant_ty: null,
        entry_arg: null,
    };
    * = try ctx.addVar(allocator, spec.name, var_ref);
    return var_ref;
}

// ============================================================================
// Section 6: Function Registration & Overload Resolution (`functions.rs`)
// ============================================================================

/// A parsed GLSL function parameter before Naga IR function creation.
pub struct ParsedParam {
    name: string? = null,
    ty: Handle(Type),
    qualifier: ParameterQualifier = .In,
    is_depth: bool = false,
    span: Span,
}

/// A parsed GLSL function prototype signature.
pub struct FunctionSignature {
    name: string,
    return_ty: Handle(Type)? = null,
    params: []const ParsedParam,
    span: Span,
}

/// Result of registering a function prototype or beginning a function definition.
pub struct RegisteredOverload {
    fn_handle: Handle(Function),
    overload_index: usize,
    is_redefinition: bool,
}

/// Outcome of resolving a function call against all overloads of a `FunctionDeclaration`.
pub enum OverloadMatchResult {
    Matched: { index: usize, rank: u32 },
    Ambiguous: { first_index: usize, second_index: usize },
    NoMatch,
}

/// Checks whether two parameter type lists are an exact type match.
pub fn areParamListsExactMatch(
    a: []const Handle(Type),
    b: []const Handle(Type),
    types: *const UniqueArena(Type),
): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (!typesEqual(a[i], b[i], types)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Finds an existing overload in `decl` whose parameter types exactly match `params`.
pub fn findExactOverload(
    decl: *const FunctionDeclaration,
    params: []const ParsedParam,
    types: *const UniqueArena(Type),
): usize? {
    let i: usize = 0;
    while (i < decl.overloads.items.len) {
        const ov = &decl.overloads.items[i];
        if (ov.parameters.items.len == params.len) {
            let all_match = true;
            let pi: usize = 0;
            while (pi < params.len) {
                if (!typesEqual(ov.parameters.items[pi], params[pi].ty, types)) {
                    all_match = false;
                    break;
                }
                pi += 1;
            }
            if (all_match) {
                return i;
            }
        }
        i += 1;
    }
    return null;
}

/// Performs full GLSL overload resolution for `arg_types` against `decl.overloads`.
pub fn resolveFunctionOverload(
    decl: *const FunctionDeclaration,
    arg_types: []const TypeInner,
    types: *const UniqueArena(Type),
): OverloadMatchResult {
    let best_idx: usize? = null;
    let best_rank: u32 = std.math.maxInt(u32);
    let tied_idx: usize? = null;

    let oi: usize = 0;
    while (oi < decl.overloads.items.len) {
        const ov = &decl.overloads.items[oi];
        if (ov.parameters.items.len == arg_types.len) {
            let total_rank: u32 = 0;
            let matched = true;
            let pi: usize = 0;
            while (pi < ov.parameters.items.len) {
                const param_inner = types.get(ov.parameters.items[pi]).inner;
                const p_info = ov.parameters_info.items[pi];
                if (rank := implicitConversionRank(arg_types[pi], param_inner, types)) {
                    if (p_info.qualifier.isLhs() && rank != 0) {
                        matched = false;
                        break;
                    }
                    total_rank += rank;
                } else {
                    matched = false;
                    break;
                }
                pi += 1;
            }

            if (matched) {
                if (total_rank < best_rank) {
                    best_rank = total_rank;
                    best_idx = oi;
                    tied_idx = null;
                } else if (total_rank == best_rank) {
                    tied_idx = oi;
                }
            }
        }
        oi += 1;
    }

    if (bi := best_idx) {
        if (ti := tied_idx) {
            return .Ambiguous { first_index: bi, second_index: ti };
        }
        return .Matched { index: bi, rank: best_rank };
    }
    return .NoMatch;
}

/// Registers a GLSL function prototype (or matches an existing forward declaration).
pub fn registerFunctionPrototype(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    sig: FunctionSignature,
    is_definition: bool,
): RegisteredOverload! {
    const decl = try state.getOrCreateFunctionDecl(allocator, sig.name);

    if (existing_idx := findExactOverload(decl, sig.params, &state.module.types)) {
        let ov = &decl.overloads.items[existing_idx];
        const already_defined = ov.defined;
        if (is_definition) {
            if (already_defined) {
                try state.errors.append(allocator, GlslError.semantic("Function overload is already defined", sig.span));
            }
            ov.defined = true;
        }
        const existing_fn_handle: Handle(Function) = switch (ov.kind) {
            .Call(h) => h,
            .Macro => try createEmptyNagaFunction(allocator, state, sig),
        };
        return RegisteredOverload{
            fn_handle: existing_fn_handle,
            overload_index: existing_idx,
            is_redefinition: already_defined && is_definition,
        };
    }

    const fn_handle = try createEmptyNagaFunction(allocator, state, sig);
    let param_types = std.ArrayListUnmanaged(Handle(Type)).empty;
    errdefer param_types.deinit(allocator);
    let param_infos = std.ArrayListUnmanaged(ParameterInfo).empty;
    errdefer param_infos.deinit(allocator);

    for (p of sig.params) {
        try param_types.append(allocator, p.ty);
        try param_infos.append(allocator, ParameterInfo{ qualifier: p.qualifier, depth: p.is_depth });
    }

    const ov_idx = decl.overloads.items.len;
    try decl.overloads.append(allocator, Overload{
        parameters: param_types,
        parameters_info: param_infos,
        kind: .Call(fn_handle),
        defined: is_definition,
        internal: false,
        void: sig.return_ty == null,
    });

    return RegisteredOverload{ fn_handle: fn_handle, overload_index: ov_idx, is_redefinition: false };
}

/// Allocates a Naga `Function` with arguments and return type populated from `sig`.
fn createEmptyNagaFunction(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    sig: FunctionSignature,
): Handle(Function)! {
    let func = Function.init();
    errdefer func.deinit(allocator);
    func.name = sig.name;
    if (ret_ty := sig.return_ty) {
        func.result = FunctionResult{ ty: ret_ty, binding: null };
    }
    for (p of sig.params) {
        const arg_ty = if (p.qualifier.isLhs())
            try wrapInPointerType(allocator, &state.module.types, p.ty, .Function, p.span)
        else
            p.ty;
        try func.arguments.append(allocator, FunctionArgument{ name: p.name, ty: arg_ty, binding: null });
    }
    return state.module.functions.append(allocator, func, sig.span);
}

/// Binds function parameters into the function's root lexical scope.
pub fn bindFunctionParameters(
    allocator: std.mem.Allocator,
    ctx: *GlslContext,
    params: []const ParsedParam,
    body: *Block,
): void! {
    let i: usize = 0;
    while (i < params.len) {
        const p = params[i];
        const arg_expr = try ctx.addExpression(allocator, .FunctionArgument(u32(i)), p.span, body);

        if (pname := p.name) {
            if (p.qualifier.isLhs()) {
                * = try ctx.addVar(allocator, pname, VariableReference{
                    expr: arg_expr, load: true, mutable: true,
                    constant: null, constant_ty: null, entry_arg: null,
                });
            } else if (p.qualifier == .Const || isOpaqueType(ctx.module.types.get(p.ty).inner)) {
                * = try ctx.addVar(allocator, pname, VariableReference{
                    expr: arg_expr, load: false, mutable: false,
                    constant: null, constant_ty: null, entry_arg: null,
                });
            } else {
                const local_ptr = try ctx.addLocalVar(allocator, pname, p.ty, null, p.span, body);
                try ctx.emitRestart(allocator, body, p.span);
                try body.push(allocator, .Store { pointer: local_ptr, value: arg_expr }, p.span);
                * = try ctx.addVar(allocator, pname, VariableReference{
                    expr: local_ptr, load: true, mutable: true,
                    constant: null, constant_ty: null, entry_arg: null,
                });
            }
        }
        i += 1;
    }
}

/// Validates and lowers a `return expr?;` statement against the enclosing function's return type.
pub fn lowerReturnStatement(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    stmt: *const StmtContext,
    expr_opt: Handle(HirExpr)?,
    expected_return_ty: Handle(Type)?,
    span: Span,
    body: *Block,
): void! {
    if (ret_hir := expr_opt) {
        if (exp_ty := expected_return_ty) {
            const low = try lowerHirExpr(allocator, state, ctx, stmt, ret_hir, .Rhs, body);
            let val = try ctx.loadIfPointer(allocator, low.handle, span, body);
            val = try convertExprToType(allocator, ctx, val, exp_ty, span, body);
            try ctx.emitRestart(allocator, body, span);
            try body.push(allocator, .Return { value: val }, span);
        } else {
            try state.errors.append(allocator, GlslError.semantic("Void function cannot return a value", span));
            try ctx.emitRestart(allocator, body, span);
            try body.push(allocator, .Return { value: null }, span);
        }
    } else {
        if (expected_return_ty != null) {
            try state.errors.append(allocator, GlslError.semantic("Non-void function must return a value", span));
        }
        try ctx.emitRestart(allocator, body, span);
        try body.push(allocator, .Return { value: null }, span);
    }
}

/// Finalizes a parsed function definition and records `main` if applicable.
pub fn finishFunctionDefinition(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
    ctx: *GlslContext,
    fn_handle: Handle(Function),
    sig: FunctionSignature,
    body: Block,
): void! {
    let final_body = Block{ body: body.body, span_info: body.span_info };
    try ctx.emitFlush(allocator, &final_body, sig.span);

    if (sig.return_ty == null) {
        const needs_return = if (final_body.len() == 0)
            true
        else
            !final_body.slice()[final_body.len() - 1].isTerminator();
        if (needs_return) {
            try final_body.push(allocator, .Return { value: null }, sig.span);
        }
    }

    ctx.function.body = final_body;
    let slot = state.module.functions.getPtr(fn_handle);
    slot.deinit(allocator);
    slot.* = ctx.function.*;
    ctx.function.* = Function.init();

    if (std.mem.eql(u8, sig.name, "main") && sig.params.len == 0) {
        if (sig.return_ty != null) {
            try state.errors.append(allocator, GlslError.semantic("Entry point 'main' must have void return type", sig.span));
        }
        state.main_function = fn_handle;
    }
}

// ============================================================================
// Section 7: Entry Point Synthesis (`functions.rs`)
// ============================================================================

/// Summary of the synthesized Naga `EntryPoint` wrapper for `main`.
pub struct EntryPointSynthesisInfo {
    input_count: usize,
    output_count: usize,
    has_output_struct: bool,
    workgroup_size: [3]u32,
}

/// Synthesizes the Naga `EntryPoint` wrapper for GLSL's `main()` function.
pub fn synthesizeEntryPoint(
    allocator: std.mem.Allocator,
    state: *GlslProgramState,
): EntryPointSynthesisInfo! {
    if (state.main_function == null) {
        try state.errors.append(allocator, GlslError.semantic("Shader is missing a 'void main()' entry point", Span.UNDEFINED));
        return EntryPointSynthesisInfo{
            input_count: 0,
            output_count: 0,
            has_output_struct: false,
            workgroup_size: state.meta.workgroup_size,
        };
    }
    const main_handle = state.main_function.?;

    let ep_fn = Function.init();
    errdefer ep_fn.deinit(allocator);
    ep_fn.name = "main";

    let body = Block.init();
    errdefer body.deinit(allocator);

    let input_indices = std.ArrayListUnmanaged(usize).empty;
    defer input_indices.deinit(allocator);
    let output_indices = std.ArrayListUnmanaged(usize).empty;
    defer output_indices.deinit(allocator);

    let ai: usize = 0;
    while (ai < state.entry_args.items.len) {
        const arg = state.entry_args.items[ai];
        if (arg.storage == .Input) {
            try input_indices.append(allocator, ai);
        } else if (arg.storage == .Output) {
            try output_indices.append(allocator, ai);
        }
        ai += 1;
    }

    // Step 1: Copy all input EntryArgs from FunctionArguments into Private GlobalVariables
    let arg_idx: u32 = 0;
    for (ei of input_indices.items) {
        const earg = state.entry_args.items[ei];
        const gv = state.module.global_variables.get(earg.handle);
        try ep_fn.arguments.append(allocator, FunctionArgument{
            name: earg.name,
            ty: gv.ty,
            binding: earg.binding,
        });
        const arg_expr = try ep_fn.expressions.append(allocator, .FunctionArgument(arg_idx), Span.UNDEFINED);
        const gv_expr = try ep_fn.expressions.append(allocator, .GlobalVariable(earg.handle), Span.UNDEFINED);
        try body.push(allocator, .Store { pointer: gv_expr, value: arg_expr }, Span.UNDEFINED);
        arg_idx += 1;
    }

    // Step 2: Call user's `main()` function
    try body.push(allocator, .Call {
        function: main_handle,
        arguments: std.ArrayListUnmanaged(Handle(Expression)).empty,
        result: null,
    }, Span.UNDEFINED);

    // Step 3: Load all output EntryArgs and return
    let has_output_struct = false;
    if (output_indices.items.len == 0) {
        ep_fn.result = null;
        try body.push(allocator, .Return { value: null }, Span.UNDEFINED);
    } else if (output_indices.items.len == 1) {
        const earg = state.entry_args.items[output_indices.items[0]];
        const gv = state.module.global_variables.get(earg.handle);
        ep_fn.result = FunctionResult{ ty: gv.ty, binding: earg.binding };

        const gv_expr = try ep_fn.expressions.append(allocator, .GlobalVariable(earg.handle), Span.UNDEFINED);
        const load_start = ep_fn.expressions.len();
        const load_expr = try ep_fn.expressions.append(allocator, .Load { pointer: gv_expr }, Span.UNDEFINED);
        const load_range = ep_fn.expressions.rangeFrom(load_start);
        if (!load_range.isEmpty()) {
            try body.push(allocator, .Emit(load_range), Span.UNDEFINED);
        }
        try body.push(allocator, .Return { value: load_expr }, Span.UNDEFINED);
    } else {
        has_output_struct = true;
        const out_count = output_indices.items.len;
        let members = try allocator.alloc(StructMember, out_count);
        let load_exprs = try allocator.alloc(Handle(Expression), out_count);

        let cur_offset: u32 = 0;
        let max_align: u32 = 1;
        let oi: usize = 0;
        while (oi < out_count) {
            const earg = state.entry_args.items[output_indices.items[oi]];
            const gv = state.module.global_variables.get(earg.handle);
            const m_inner = state.module.types.get(gv.ty).inner;
            const m_align = m_inner.naturalAlignment();
            const m_size = m_inner.naturalSize(&state.module.types);
            if (m_align > max_align) {
                max_align = m_align;
            }
            cur_offset = alignUpU32(m_align, cur_offset);

            members[oi] = StructMember{ name: earg.name, ty: gv.ty, binding: earg.binding, offset: cur_offset };
            cur_offset += m_size;

            const gv_expr = try ep_fn.expressions.append(allocator, .GlobalVariable(earg.handle), Span.UNDEFINED);
            const load_start = ep_fn.expressions.len();
            const ld = try ep_fn.expressions.append(allocator, .Load { pointer: gv_expr }, Span.UNDEFINED);
            const load_range = ep_fn.expressions.rangeFrom(load_start);
            if (!load_range.isEmpty()) {
                try body.push(allocator, .Emit(load_range), Span.UNDEFINED);
            }
            load_exprs[oi] = ld;
            oi += 1;
        }

        const total_span = alignUpU32(max_align, cur_offset);
        const struct_name: string = switch (state.meta.stage) {
            .Vertex => "VertexOutput",
            .Fragment => "FragmentOutput",
            else => "StageOutput",
        };
        const out_struct_ty = try state.module.types.insert(
            allocator, Type.named(struct_name, .Struct { members: members, span: total_span }), Span.UNDEFINED,
        );
        ep_fn.result = FunctionResult{ ty: out_struct_ty, binding: null };

        const compose_start = ep_fn.expressions.len();
        const composed = try ep_fn.expressions.append(
            allocator, .Compose { ty: out_struct_ty, components: load_exprs }, Span.UNDEFINED,
        );
        const compose_range = ep_fn.expressions.rangeFrom(compose_start);
        if (!compose_range.isEmpty()) {
            try body.push(allocator, .Emit(compose_range), Span.UNDEFINED);
        }
        try body.push(allocator, .Return { value: composed }, Span.UNDEFINED);
    }

    ep_fn.body = body;
    const wg_size: [3]u32 = if (state.meta.stage == .Compute) state.meta.workgroup_size else [0, 0, 0];

    let early_depth: EarlyDepthTest? = null;
    if (state.meta.stage == .Fragment) {
        if (state.meta.early_fragment_tests) {
            early_depth = .Force;
        } else if (dm := state.meta.depth_mode) {
            early_depth = dm;
        }
    }

    try state.module.entry_points.append(allocator, EntryPoint{
        name: "main",
        stage: state.meta.stage,
        early_depth_test: early_depth,
        workgroup_size: wg_size,
        workgroup_size_overrides: null,
        function: ep_fn,
    });

    return EntryPointSynthesisInfo{
        input_count: input_indices.items.len,
        output_count: output_indices.items.len,
        has_output_struct: has_output_struct,
        workgroup_size: wg_size,
    };
}

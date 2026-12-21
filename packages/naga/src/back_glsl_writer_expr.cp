// GLSL backend expression, statement, image, math, atomic, and polyfill emitter.
// Ported from `naga-31.0.1/src/back/glsl/writer.rs` (expressions, statements,
// images, math functions, barriers, zero-init, and polyfill helpers).

const std = @import("std");
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    BuiltIn,
    Binding,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
} from "./ir_stmt.cp";
import { NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { TypeResolution } from "./proc_typifier.cp";
import {
    BoundsCheckPolicy,
    BoundsCheckPolicies,
    IndexableLength,
    indexableLength,
} from "./proc_emitter.cp";
import {
    Level,
    COMPONENTS,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
    BinaryOperation,
    ContinueCtx,
} from "./back_common.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    CLAMPED_LOD_SUFFIX,
    MODF_FUNCTION,
    FREXP_FUNCTION,
    Version,
    WriterFlags,
    Options,
    Features,
    FeaturesManager,
    TextureMapping,
    glslScalar,
    glslStorageFormat,
    glslDimension,
    glslAtomicFunction,
    glslStorageAccessQualifier,
    glslDerivativeFunction,
} from "./back_glsl_features.cp";

// ============================================================================
// Constants & Helper Types
// ============================================================================

/// Prefix used for baked temporary expression names in GLSL output.
pub const GLSL_BAKE_PREFIX: string = "_e";

/// Name prefix for polyfill helper functions emitted in GLSL.
pub const GLSL_POLYFILL_PREFIX: string = "naga_";

/// Maps an expression handle to its baked GLSL temporary identifier.
pub struct GlslBakedName {
    handle: Handle(Expression),
    name: []u8,
}

/// Mapping from a combined `(texture, sampler)` pair to its synthesized GLSL sampler name.
pub struct CombinedSamplerEntry {
    texture: Handle(GlobalVariable),
    sampler: Handle(GlobalVariable)?,
    name: []u8,
}

/// Tracks which GLSL polyfill helpers are needed by the emitted module.
pub struct GlslPolyfillFlags {
    modf_f32: bool = false,
    modf_f32_vec2: bool = false,
    modf_f32_vec3: bool = false,
    modf_f32_vec4: bool = false,
    frexp_f32: bool = false,
    frexp_f32_vec2: bool = false,
    frexp_f32_vec3: bool = false,
    frexp_f32_vec4: bool = false,
    extract_bits_i32: bool = false,
    extract_bits_u32: bool = false,
    insert_bits_i32: bool = false,
    insert_bits_u32: bool = false,
    count_leading_zeros_u32: bool = false,
    count_trailing_zeros_u32: bool = false,
    first_leading_bit_i32: bool = false,
    first_leading_bit_u32: bool = false,
    first_trailing_bit_i32: bool = false,
    first_trailing_bit_u32: bool = false,
    neg_i32: bool = false,
    div_i32: bool = false,
    div_u32: bool = false,
    mod_i32: bool = false,
    mod_u32: bool = false,
    f2i32: bool = false,
    f2u32: bool = false,
    unpack4xI8: bool = false,
    unpack4xU8: bool = false,
    pack4xI8: bool = false,
    pack4xU8: bool = false,
    pack4xI8Clamp: bool = false,
    pack4xU8Clamp: bool = false,
    dot4I8Packed: bool = false,
    dot4U8Packed: bool = false,

    static fn empty(): GlslPolyfillFlags {
        return GlslPolyfillFlags{};
    }

    fn anyUsed(): bool {
        return _.modf_f32 || _.modf_f32_vec2 || _.modf_f32_vec3 || _.modf_f32_vec4 ||
            _.frexp_f32 || _.frexp_f32_vec2 || _.frexp_f32_vec3 || _.frexp_f32_vec4 ||
            _.extract_bits_i32 || _.extract_bits_u32 ||
            _.insert_bits_i32 || _.insert_bits_u32 ||
            _.count_leading_zeros_u32 || _.count_trailing_zeros_u32 ||
            _.first_leading_bit_i32 || _.first_leading_bit_u32 ||
            _.first_trailing_bit_i32 || _.first_trailing_bit_u32 ||
            _.neg_i32 || _.div_i32 || _.div_u32 || _.mod_i32 || _.mod_u32 ||
            _.f2i32 || _.f2u32 ||
            _.unpack4xI8 || _.unpack4xU8 ||
            _.pack4xI8 || _.pack4xU8 || _.pack4xI8Clamp || _.pack4xU8Clamp ||
            _.dot4I8Packed || _.dot4U8Packed;
    }
}

/// Format-append helper for `std.ArrayListUnmanaged(u8)` buffers.
pub fn glslAppendFmt(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), comptime fmt: string, args: anytype,
): void! {
    const tmp = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(tmp); } }
    try out.appendSlice(allocator, tmp);
}

/// Writes indentation spaces for `level` into `out`.
pub fn writeGlslIndent(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), level: Level): void! {
    let i: usize = 0;
    while (i < level.depth) {
        try out.appendSlice(allocator, "    ");
        i += 1;
    }
}

/// Returns the vector size as `u32`.
pub fn glslVectorSizeU32(size: VectorSize): u32 {
    return switch (size) {
        .Bi => 2,
        .Tri => 3,
        .Quad => 4,
    };
}

/// Returns the vector size as `u8`.
pub fn glslVectorSizeU8(size: VectorSize): u8 {
    return switch (size) {
        .Bi => 2,
        .Tri => 3,
        .Quad => 4,
    };
}

/// Returns the single-character swizzle component (`x`, `y`, `z`, `w`).
pub fn glslSwizzleChar(comp: SwizzleComponent): u8 {
    return switch (comp) {
        .X => 'x',
        .Y => 'y',
        .Z => 'z',
        .W => 'w',
    };
}

/// Returns the integer index (0..3) of a `SwizzleComponent`.
pub fn glslSwizzleIndex(comp: SwizzleComponent): u32 {
    return switch (comp) {
        .X => 0,
        .Y => 1,
        .Z => 2,
        .W => 3,
    };
}

/// Returns the GLSL vector type name for `(size, scalar)` (e.g. `vec3`, `ivec4`, `uvec2`, `bvec3`, `dvec4`).
pub fn writeGlslVectorType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), size: VectorSize, scalar: Scalar,
): void! {
    const sc = try glslScalar(scalar);
    try glslAppendFmt(allocator, out, "{s}vec{d}", .{ sc.prefix, glslVectorSizeU32(size) });
}

/// Returns the GLSL matrix type name for `(columns, rows, scalar)` (e.g. `mat4`, `mat3x4`, `dmat2x3`).
pub fn writeGlslMatrixType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), columns: VectorSize, rows: VectorSize,
    scalar: Scalar,
): void! {
    const sc = try glslScalar(scalar);
    const cols = glslVectorSizeU32(columns);
    const rws = glslVectorSizeU32(rows);
    if (cols == rws) {
        try glslAppendFmt(allocator, out, "{s}mat{d}", .{ sc.prefix, cols });
    } else {
        try glslAppendFmt(allocator, out, "{s}mat{d}x{d}", .{ sc.prefix, cols, rws });
    }
}

/// Writes the GLSL array size suffix (e.g. `[16]` or `[]`) for an `ArraySize`.
/// Mirrors `Writer::write_array_size`.
pub fn writeGlslArraySize(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), base: Handle(Type), size: ArraySize,
    module: *const Module,
): void! {
    try out.append(allocator, '[');
    switch (size) {
        .Constant => |n| {
            try glslAppendFmt(allocator, out, "{d}", .{n});
        },
        .Pending => |ov| {
            const override = module.overrides.get(ov.handle);
            if (nm := override.name) {
                try out.appendSlice(allocator, nm);
            } else {
                try glslAppendFmt(allocator, out, "_override_{d}", .{ov.handle.index});
            }
        },
        .Dynamic => {},
    }
    try out.append(allocator, ']');

    // Recurse for nested arrays
    switch (module.types.get(base).inner) {
        .Array { base: inner_base, size: inner_size } => {
            try writeGlslArraySize(allocator, out, inner_base, inner_size, module);
        },
        else => {},
    }
}

/// Writes the GLSL value type name for `inner` (without array brackets).
/// Mirrors `Writer::write_value_type`.
pub fn writeGlslValueType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), inner: TypeInner,
    module: *const Module, names: *const NameMap,
): void! {
    switch (inner) {
        .Scalar => |scalar| {
            const sc = try glslScalar(scalar);
            try out.appendSlice(allocator, sc.full);
        },
        .Vector { size, scalar } => try writeGlslVectorType(allocator, out, size, scalar),
        .Matrix { columns, rows, scalar } => try writeGlslMatrixType(allocator, out, columns, rows, scalar),
        .Atomic => |scalar| {
            const sc = try glslScalar(scalar);
            try out.appendSlice(allocator, sc.full);
        },
        .Array { base } => try writeGlslType(allocator, out, base, module, names),
        .Struct => return error.UnsupportedType,
        .Image { dim, arrayed, class: img_class } => {
            try writeGlslImageType(allocator, out, dim, arrayed, img_class);
        },
        .Sampler => try out.appendSlice(allocator, "sampler"),
        .Pointer { base } => try writeGlslType(allocator, out, base, module, names),
        .ValuePointer { size, scalar } => {
            if (sz := size) {
                try writeGlslVectorType(allocator, out, sz, scalar);
            } else {
                const sc = try glslScalar(scalar);
                try out.appendSlice(allocator, sc.full);
            }
        },
        .BindingArray { base } => try writeGlslType(allocator, out, base, module, names),
        else => return error.UnsupportedType,
    }
}

/// Writes the GLSL type name for a `Handle(Type)` (handling structs and nested arrays).
/// Mirrors `Writer::write_type`.
pub fn writeGlslType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ty: Handle(Type),
    module: *const Module, names: *const NameMap,
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Struct => {
            if (nm := names.get(.Type(ty))) {
                try out.appendSlice(allocator, nm);
            } else {
                try glslAppendFmt(allocator, out, "_type_{d}", .{ty.index});
            }
        },
        .Array { base } => try writeGlslType(allocator, out, base, module, names),
        .BindingArray { base } => try writeGlslType(allocator, out, base, module, names),
        else => {
            try writeGlslValueType(allocator, out, inner, module, names);
        },
    }
}

/// Writes a full GLSL type including any trailing array dimensions (for constructors/casts).
pub fn writeGlslFullType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ty: Handle(Type),
    module: *const Module, names: *const NameMap,
): void! {
    try writeGlslType(allocator, out, ty, module, names);
    switch (module.types.get(ty).inner) {
        .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, module),
        .BindingArray { base, size } => try writeGlslArraySize(allocator, out, base, size, module),
        else => {},
    }
}

/// Writes the GLSL image / sampler type name (e.g. `sampler2D`, `usampler2DArray`, `image2D`, `sampler2DShadow`).
/// Mirrors `Writer::write_image_type`.
pub fn writeGlslImageType(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool,
    img_class: ImageClass,
): void! {
    const base_prefix: string = switch (img_class) {
        .Sampled { kind } => switch (kind) {
            .Float => "",
            .Sint => "i",
            .Uint => "u",
            else => "",
        },
        .Depth => "",
        .Storage { format } => switch (format.scalarKind()) {
            .Float => "",
            .Sint => "i",
            .Uint => "u",
            else => "",
        },
        .External => "",
    };

    const kind_str: string = switch (img_class) {
        .Storage => "image",
        else => "sampler",
    };

    const dim_str = glslDimension(dim);

    const ms_str: string = switch (img_class) {
        .Sampled { multi } => if (multi) "MS" else "",
        .Depth { multi } => if (multi) "MS" else "",
        else => "",
    };

    const array_str: string = if (arrayed) "Array" else "";

    const shadow_str: string = switch (img_class) {
        .Depth => "Shadow",
        else => "",
    };

    try glslAppendFmt(
        allocator,
        out,
        "{s}{s}{s}{s}{s}{s}",
        .{ base_prefix, kind_str, dim_str, ms_str, array_str, shadow_str },
    );
}

/// Writes a GLSL zero-initialized scalar literal (`0.0`, `0`, `0u`, `false`).
/// Mirrors `Writer::write_zero_init_scalar`.
pub fn writeGlslZeroInitScalar(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), scalar: Scalar,
): void! {
    switch (scalar.kind) {
        .Sint => try out.append(allocator, '0'),
        .Uint => try out.appendSlice(allocator, "0u"),
        .Float => {
            if (scalar.width == 8) {
                try out.appendSlice(allocator, "0.0lf");
            } else {
                try out.appendSlice(allocator, "0.0");
            }
        },
        .Bool => try out.appendSlice(allocator, "false"),
        .AbstractInt => try out.append(allocator, '0'),
        .AbstractFloat => try out.appendSlice(allocator, "0.0"),
    }
}

/// Writes a GLSL zero-initializer expression for any value type `ty`.
/// Mirrors `Writer::write_zero_init_value`.
pub fn writeGlslZeroInitValue(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ty: Handle(Type),
    module: *const Module, names: *const NameMap,
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Scalar => |scalar| {
            try writeGlslZeroInitScalar(allocator, out, scalar);
        },
        .Vector { size, scalar } => {
            try writeGlslVectorType(allocator, out, size, scalar);
            try out.append(allocator, '(');
            try writeGlslZeroInitScalar(allocator, out, scalar);
            try out.append(allocator, ')');
        },
        .Matrix { columns, rows, scalar } => {
            try writeGlslMatrixType(allocator, out, columns, rows, scalar);
            try out.append(allocator, '(');
            try writeGlslZeroInitScalar(allocator, out, scalar);
            try out.append(allocator, ')');
        },
        .Atomic => |scalar| {
            try writeGlslZeroInitScalar(allocator, out, scalar);
        },
        .Array { base, size } => {
            try writeGlslType(allocator, out, ty, module, names);
            try writeGlslArraySize(allocator, out, base, size, module);
            try out.append(allocator, '(');
            switch (size) {
                .Constant => |count| {
                    let i: u32 = 0;
                    while (i < count) {
                        if (i != 0) {
                            try out.appendSlice(allocator, ", ");
                        }
                        try writeGlslZeroInitValue(allocator, out, base, module, names);
                        i += 1;
                    }
                },
                else => {},
            }
            try out.append(allocator, ')');
        },
        .Struct { members } => {
            try writeGlslType(allocator, out, ty, module, names);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < members.len) {
                if (i != 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeGlslZeroInitValue(allocator, out, members[i].ty, module, names);
                i += 1;
            }
            try out.append(allocator, ')');
        },
        else => return error.UnsupportedType,
    }
}

/// Writes a GLSL literal value (`Literal`).
pub fn writeGlslLiteral(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), lit: Literal): void! {
    switch (lit) {
        .F64 => |v| {
            try glslAppendFmt(allocator, out, "{d}lf", .{v});
        },
        .F32 => |v| {
            if (std.math.isNan(v)) {
                try out.appendSlice(allocator, "intBitsToFloat(0x7fc00000)");
            } else if (std.math.isPositiveInf(v)) {
                try out.appendSlice(allocator, "intBitsToFloat(0x7f800000)");
            } else if (std.math.isNegativeInf(v)) {
                try out.appendSlice(allocator, "intBitsToFloat(0xff800000)");
            } else {
                const formatted = try std.fmt.allocPrint(allocator, "{d}", .{v});
                defer { unsafe { allocator.free(formatted); } }
                try out.appendSlice(allocator, formatted);
                // Ensure float literal has a decimal point or exponent
                let has_dot = false;
                for (ch of formatted) {
                    if (ch == '.' || ch == 'e' || ch == 'E') {
                        has_dot = true;
                    }
                }
                if (!has_dot) {
                    try out.appendSlice(allocator, ".0");
                }
            }
        },
        .F16 => |v| {
            try glslAppendFmt(allocator, out, "float16_t({d})", .{v});
        },
        .U32 => |v| {
            try glslAppendFmt(allocator, out, "{d}u", .{v});
        },
        .U16 => |v| {
            try glslAppendFmt(allocator, out, "{d}u", .{v});
        },
        .I16 => |v| {
            try glslAppendFmt(allocator, out, "{d}", .{v});
        },
        .I32 => |v| {
            if (v == std.math.minInt(i32)) {
                // Avoid overflow on unary negation of -2147483648 in GLSL
                try out.appendSlice(allocator, "(-2147483647 - 1)");
            } else {
                try glslAppendFmt(allocator, out, "{d}", .{v});
            }
        },
        .U64 => |v| {
            try glslAppendFmt(allocator, out, "{d}ul", .{v});
        },
        .I64 => |v| {
            if (v == std.math.minInt(i64)) {
                try out.appendSlice(allocator, "(-9223372036854775807l - 1l)");
            } else {
                try glslAppendFmt(allocator, out, "{d}l", .{v});
            }
        },
        .Bool => |b| {
            try out.appendSlice(allocator, if (b) "true" else "false");
        },
        .AbstractInt => |v| {
            try glslAppendFmt(allocator, out, "{d}", .{v});
        },
        .AbstractFloat => |v| {
            const formatted = try std.fmt.allocPrint(allocator, "{d}", .{v});
            defer { unsafe { allocator.free(formatted); } }
            try out.appendSlice(allocator, formatted);
            let has_dot = false;
            for (ch of formatted) {
                if (ch == '.' || ch == 'e' || ch == 'E') {
                    has_dot = true;
                }
            }
            if (!has_dot) {
                try out.appendSlice(allocator, ".0");
            }
        },
    }
}

/// Returns the coordinate vector component count for a GLSL texture lookup.
/// Mirrors `Writer::get_coordinate_vector_size`.
pub fn getGlslCoordinateVectorSize(dim: ImageDimension, arrayed: bool): u8 {
    const base: u8 = switch (dim) {
        .D1 => 1,
        .D2 => 2,
        .D3 | .Cube => 3,
    };
    return if (arrayed) base + 1 else base;
}

/// Writes a GLSL global expression (`module.global_expressions`), used for constants and overrides.
/// Mirrors `Writer::write_const_expr`.
pub fn writeGlslConstExpr(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), expr_handle: Handle(Expression),
    module: *const Module, names: *const NameMap,
): void! {
    const expr = module.global_expressions.get(expr_handle);
    switch (expr) {
        .Literal => |lit| {
            try writeGlslLiteral(allocator, out, lit);
        },
        .Constant => |ch| {
            if (nm := names.get(.Constant(ch))) {
                try out.appendSlice(allocator, nm);
            } else {
                const c = module.constants.get(ch);
                try writeGlslConstExpr(allocator, out, c.init, module, names);
            }
        },
        .Override => |oh| {
            if (nm := names.get(.Override(oh))) {
                try out.appendSlice(allocator, nm);
            } else {
                const ov = module.overrides.get(oh);
                if (init_h := ov.init) {
                    try writeGlslConstExpr(allocator, out, init_h, module, names);
                } else {
                    try writeGlslZeroInitValue(allocator, out, ov.ty, module, names);
                }
            }
        },
        .ZeroValue => |ty| {
            try writeGlslZeroInitValue(allocator, out, ty, module, names);
        },
        .Compose { ty, components } => {
            try writeGlslFullType(allocator, out, ty, module, names);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < components.len) {
                if (i != 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeGlslConstExpr(allocator, out, components[i], module, names);
                i += 1;
            }
            try out.append(allocator, ')');
        },
        .Splat { size, value } => {
            // Determine scalar kind from value literal/constant if available
            const sc = inferGlobalExprScalar(module, value);
            try writeGlslVectorType(allocator, out, size, sc);
            try out.append(allocator, '(');
            try writeGlslConstExpr(allocator, out, value, module, names);
            try out.append(allocator, ')');
        },
        .Swizzle { size, vector, pattern } => {
            try writeGlslConstExpr(allocator, out, vector, module, names);
            try out.append(allocator, '.');
            const count = glslVectorSizeU32(size);
            let i: u32 = 0;
            while (i < count) {
                try out.append(allocator, glslSwizzleChar(pattern[i]));
                i += 1;
            }
        },
        .AccessIndex { base, index } => {
            try writeGlslConstExpr(allocator, out, base, module, names);
            try glslAppendFmt(allocator, out, "[{d}]", .{index});
        },
        .Unary { op, expr: inner_e } => {
            const op_str: string = switch (op) {
                .Negate => "-",
                .LogicalNot => "!",
                .BitwiseNot => "~",
            };
            try out.appendSlice(allocator, op_str);
            try out.append(allocator, '(');
            try writeGlslConstExpr(allocator, out, inner_e, module, names);
            try out.append(allocator, ')');
        },
        .Binary { op, left, right } => {
            try out.append(allocator, '(');
            try writeGlslConstExpr(allocator, out, left, module, names);
            try glslAppendFmt(allocator, out, " {s} ", .{BinaryOperation.from(op).symbol()});
            try writeGlslConstExpr(allocator, out, right, module, names);
            try out.append(allocator, ')');
        },
        .As { expr: inner_e, target } => {
            const sc = try glslScalar(target);
            try out.appendSlice(allocator, sc.full);
            try out.append(allocator, '(');
            try writeGlslConstExpr(allocator, out, inner_e, module, names);
            try out.append(allocator, ')');
        },
        else => return error.UnsupportedConstExpression,
    }
}

/// Infers the scalar type of a global expression (fallback to `Scalar.F32`).
fn inferGlobalExprScalar(module: *const Module, handle: Handle(Expression)): Scalar {
    return switch (module.global_expressions.get(handle)) {
        .Literal => |lit| lit.scalar(),
        .Constant => |ch| {
            const ty = module.constants.get(ch).ty;
            return switch (module.types.get(ty).inner) {
                .Scalar => |s| s,
                .Vector { scalar } => scalar,
                else => Scalar.F32,
            };
        },
        .Override => |oh| {
            const ty = module.overrides.get(oh).ty;
            return switch (module.types.get(ty).inner) {
                .Scalar => |s| s,
                .Vector { scalar } => scalar,
                else => Scalar.F32,
            };
        },
        .ZeroValue => |ty| switch (module.types.get(ty).inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        },
        .As { target } => target,
        else => Scalar.F32,
    };
}

// ============================================================================
// GlslExprEmitter — Expression & Statement Emission Engine
// ============================================================================

/// Stateful expression & statement emitter for GLSL code generation.
/// Separated from `GlslWriter` to keep module boundaries clean and avoid cyclic imports.
pub struct GlslExprEmitter {
    module: *const Module,
    info: *const ModuleInfo,
    options: *const Options,
    policies: BoundsCheckPolicies,
    stage: ShaderStage,
    names: *const NameMap,
    features: *FeaturesManager,
    polyfills: *GlslPolyfillFlags,
    need_bake: *const NeedBakeExpressions,
    baked_names: *const std.ArrayListUnmanaged(GlslBakedName),
    combined_samplers: *const std.ArrayListUnmanaged(CombinedSamplerEntry),
    continue_ctx: *ContinueCtx,
    multiview_active: bool = false,
    first_instance_polyfill: bool = false,
    clamp_frag_depth: bool = false,

    /// Looks up the baked temporary variable name for `handle`, if any.
    fn lookupBakedName(handle: Handle(Expression)): string? {
        for (entry of _.baked_names.items) {
            if (entry.handle.eql(handle)) {
                return entry.name;
            }
        }
        return null;
    }

    /// Looks up the synthesized combined sampler name for `(texture, sampler)`.
    fn lookupCombinedSampler(texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?): string? {
        for (entry of _.combined_samplers.items) {
            if (entry.texture.eql(texture)) {
                const same_sampler = if (s1 := entry.sampler) (if (s2 := sampler) s1.eql(s2) else false) else (sampler == null);
                if (same_sampler) {
                    return entry.name;
                }
            }
        }
        return null;
    }

    /// Resolves a global variable handle behind an expression (stripping `Load` if needed).
    fn resolveGlobalHandle(expr_handle: Handle(Expression), ctx: *const FunctionCtx): Handle(GlobalVariable)? {
        return switch (ctx.expressions.get(expr_handle)) {
            .GlobalVariable => |gh| gh,
            .Load { pointer } => switch (ctx.expressions.get(pointer)) {
                .GlobalVariable => |gh| gh,
                else => null,
            },
            else => null,
        };
    }

    /// Writes the GLSL name of a global variable, function argument, or local variable.
    fn writeNameKey(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), key: NameKey): void! {
        if (nm := _.names.get(key)) {
            try out.appendSlice(allocator, nm);
        } else {
            switch (key) {
                .GlobalVariable => |h| try glslAppendFmt(allocator, out, "_global_{d}", .{h.index}),
                .Constant => |h| try glslAppendFmt(allocator, out, "_const_{d}", .{h.index}),
                .Override => |h| try glslAppendFmt(allocator, out, "_override_{d}", .{h.index}),
                .Type => |h| try glslAppendFmt(allocator, out, "_type_{d}", .{h.index}),
                .Function => |h| try glslAppendFmt(allocator, out, "_fn_{d}", .{h.index}),
                .FunctionArgument { arg } => try glslAppendFmt(allocator, out, "_arg_{d}", .{arg}),
                .EntryPointArgument { arg } => try glslAppendFmt(allocator, out, "_ep_arg_{d}", .{arg}),
                .FunctionLocal { local } => try glslAppendFmt(allocator, out, "_local_{d}", .{local.index}),
                .EntryPointLocal { local } => try glslAppendFmt(allocator, out, "_local_{d}", .{local.index}),
                .StructMember { member } => try glslAppendFmt(allocator, out, "_member_{d}", .{member}),
                else => try out.appendSlice(allocator, "_unnamed"),
            }
        }
    }

    // ------------------------------------------------------------------------
    // Expression Emission (`writeExpr`)
    // ------------------------------------------------------------------------

    /// Emits a GLSL expression for `expr_handle` in `ctx`.
    /// If `expr_handle` has been baked into a named temporary, writes that temporary's identifier.
    /// Mirrors `Writer::write_expr`.
    pub fn writeExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        if (baked := _.lookupBakedName(expr_handle)) {
            try out.appendSlice(allocator, baked);
            return;
        }
        try _.writeExprUncached(allocator, out, expr_handle, ctx);
    }

    /// Emits a GLSL expression without checking the baked-name table (used when emitting the bake initializer itself).
    pub fn writeExprUncached(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const expr = ctx.expressions.get(expr_handle);
        switch (expr) {
            .Literal => |lit| {
                try writeGlslLiteral(allocator, out, lit);
            },
            .Constant => |ch| {
                const c = _.module.constants.get(ch);
                if (nm := _.names.get(.Constant(ch))) {
                    try out.appendSlice(allocator, nm);
                } else {
                    try writeGlslConstExpr(allocator, out, c.init, _.module, _.names);
                }
            },
            .Override => |oh| {
                if (nm := _.names.get(.Override(oh))) {
                    try out.appendSlice(allocator, nm);
                } else {
                    const ov = _.module.overrides.get(oh);
                    if (init_h := ov.init) {
                        try writeGlslConstExpr(allocator, out, init_h, _.module, _.names);
                    } else {
                        try writeGlslZeroInitValue(allocator, out, ov.ty, _.module, _.names);
                    }
                }
            },
            .ZeroValue => |ty| {
                try writeGlslZeroInitValue(allocator, out, ty, _.module, _.names);
            },
            .Compose { ty, components } => {
                try writeGlslFullType(allocator, out, ty, _.module, _.names);
                try out.append(allocator, '(');
                let i: usize = 0;
                while (i < components.len) {
                    if (i != 0) {
                        try out.appendSlice(allocator, ", ");
                    }
                    try _.writeExpr(allocator, out, components[i], ctx);
                    i += 1;
                }
                try out.append(allocator, ')');
            },
            .Access { base, index } => try _.writeAccessExpr(allocator, out, base, index, ctx),
            .AccessIndex { base, index } => try _.writeAccessIndexExpr(allocator, out, base, index, ctx),
            .Splat { size, value } => {
                const val_inner = ctx.resolveType(value, &_.module.types);
                const scalar = switch (val_inner) {
                    .Scalar => |s| s,
                    else => Scalar.F32,
                };
                try writeGlslVectorType(allocator, out, size, scalar);
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, value, ctx);
                try out.append(allocator, ')');
            },
            .Swizzle { size, vector, pattern } => {
                try _.writeExpr(allocator, out, vector, ctx);
                try out.append(allocator, '.');
                const count = glslVectorSizeU32(size);
                let i: u32 = 0;
                while (i < count) {
                    try out.append(allocator, glslSwizzleChar(pattern[i]));
                    i += 1;
                }
            },
            .FunctionArgument => |arg_idx| {
                const key: NameKey = switch (ctx.ty) {
                    .Function => |fh| .FunctionArgument { func: fh, arg: arg_idx },
                    .EntryPoint => |ep| .EntryPointArgument { ep: ep, arg: arg_idx },
                };
                try _.writeNameKey(allocator, out, key);
            },
            .GlobalVariable => |gh| {
                try _.writeNameKey(allocator, out, .GlobalVariable(gh));
            },
            .LocalVariable => |lh| {
                const key: NameKey = switch (ctx.ty) {
                    .Function => |fh| .FunctionLocal { func: fh, local: lh },
                    .EntryPoint => |ep| .EntryPointLocal { ep: ep, local: lh },
                };
                try _.writeNameKey(allocator, out, key);
            },
            .Load { pointer } => {
                // GLSL has no explicit pointer dereference syntax; emit the underlying lvalue.
                try _.writeExpr(allocator, out, pointer, ctx);
            },
            .ImageSample { image, sampler, gather, coordinate, array_index, offset, level, depth_ref, clamp_to_edge } => {
                try _.writeImageSample(
                    allocator,
                    out,
                    image,
                    sampler,
                    gather,
                    coordinate,
                    array_index,
                    offset,
                    level,
                    depth_ref,
                    clamp_to_edge,
                    ctx,
                );
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                try _.writeImageLoad(allocator, out, image, coordinate, array_index, sample, level, ctx);
            },
            .ImageQuery { image, query } => try _.writeImageQuery(allocator, out, image, query, ctx),
            .Unary { op, expr: inner_e } => try _.writeUnaryExpr(allocator, out, op, inner_e, ctx),
            .Binary { op, left, right } => try _.writeBinaryExpr(allocator, out, op, left, right, ctx),
            .Select { condition, accept, reject } => {
                try _.writeSelectExpr(allocator, out, condition, accept, reject, ctx);
            },
            .Derivative { axis, ctrl, expr: inner_e } => {
                const fn_name = glslDerivativeFunction(axis, ctrl, _.options.version);
                if (ctrl != .None) {
                    _.features.request(Features.DERIVATIVE_CONTROL);
                }
                try out.appendSlice(allocator, fn_name);
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, inner_e, ctx);
                try out.append(allocator, ')');
            },
            .Relational { fun, argument } => try _.writeRelationalExpr(allocator, out, fun, argument, ctx),
            .Math { fun, arg, arg1, arg2, arg3 } => {
                try _.writeMathExpr(allocator, out, fun, arg, arg1, arg2, arg3, ctx);
            },
            .As { expr: inner_e, target } => try _.writeAsExpr(allocator, out, inner_e, target, ctx),
            .Bitcast { expr: inner_e, ty } => try _.writeBitcastExpr(allocator, out, inner_e, ty, ctx),
            .CallResult => try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, expr_handle.index }),
            .AtomicResult => {
                try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, expr_handle.index });
            },
            .WorkGroupUniformLoadResult => {
                try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, expr_handle.index });
            },
            .ArrayLength => |arr_expr| {
                try out.appendSlice(allocator, "uint(");
                try _.writeExpr(allocator, out, arr_expr, ctx);
                try out.appendSlice(allocator, ".length())");
            },
            .SubgroupBallotResult => {
                try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, expr_handle.index });
            },
            .SubgroupOperationResult => {
                try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, expr_handle.index });
            },
            .RayQueryProceedResult | .RayQueryGetIntersection | .RayQueryVertexPositions => {
                return error.UnsupportedRayQueryInGlsl;
            },
            .HitObjectQuery | .CooperativeLoad | .CooperativeMultiplyAdd => {
                return error.UnsupportedExpressionInGlsl;
            },
        }
    }

    /// Writes a dynamic indexing expression `base[index]` with optional bounds-check clamping.
    fn writeAccessExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), base: Handle(Expression),
        index: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const base_inner = ctx.resolveType(base, &_.module.types);
        const pointee = switch (base_inner) {
            .Pointer { base: p_base } => _.module.types.get(p_base).inner,
            .ValuePointer { size, scalar } => if (sz := size) TypeInner.Vector { size: sz, scalar: scalar } else TypeInner.Scalar(scalar),
            else => base_inner,
        };

        const policy = _.policies.index;
        try _.writeExpr(allocator, out, base, ctx);
        try out.append(allocator, '[');

        if (policy == .Restrict) {
            const maybe_len = switch (pointee) {
                .Vector { size } => IndexableLength.Known(glslVectorSizeU32(size)),
                .Matrix { columns } => IndexableLength.Known(glslVectorSizeU32(columns)),
                .Array { size } => switch (size) {
                    .Constant => |n| IndexableLength.Known(n),
                    .Dynamic => IndexableLength.Dynamic,
                    .Pending => IndexableLength.Dynamic,
                },
                else => null,
            };
            if (len_info := maybe_len) {
                switch (len_info) {
                    .Known => |n| {
                        if (n > 0) {
                            try out.appendSlice(allocator, "min(uint(");
                            try _.writeExpr(allocator, out, index, ctx);
                            try glslAppendFmt(allocator, out, "), {d}u)", .{n - 1});
                        } else {
                            try out.appendSlice(allocator, "0u");
                        }
                    },
                    .Dynamic => {
                        try out.appendSlice(allocator, "min(uint(");
                        try _.writeExpr(allocator, out, index, ctx);
                        try out.appendSlice(allocator, "), uint(");
                        try _.writeExpr(allocator, out, base, ctx);
                        try out.appendSlice(allocator, ".length()) - 1u)");
                    },
                }
            } else {
                try _.writeExpr(allocator, out, index, ctx);
            }
        } else {
            try _.writeExpr(allocator, out, index, ctx);
        }

        try out.append(allocator, ']');
    }

    /// Writes a static index access `base[index]` or `base.member` / `base.x`.
    fn writeAccessIndexExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), base: Handle(Expression),
        index: u32, ctx: *const FunctionCtx,
    ): void! {
        const base_res = ctx.resolveTypeResolution(base);
        const base_inner = base_res.innerWith(&_.module.types);
        const target_handle: Handle(Type)? = switch (base_inner) {
            .Pointer { base: p_base } => p_base,
            else => switch (base_res) {
                .Handle => |th| th,
                .Value => null,
            },
        };
        const pointee = switch (base_inner) {
            .Pointer { base: p_base } => _.module.types.get(p_base).inner,
            .ValuePointer { size, scalar } => if (sz := size) TypeInner.Vector { size: sz, scalar: scalar } else TypeInner.Scalar(scalar),
            else => base_inner,
        };

        try _.writeExpr(allocator, out, base, ctx);
        switch (pointee) {
            .Vector => {
                if (index < 4) {
                    try out.append(allocator, '.');
                    try out.append(allocator, COMPONENTS[index]);
                } else {
                    try glslAppendFmt(allocator, out, "[{d}]", .{index});
                }
            },
            .Matrix | .Array | .BindingArray => {
                try glslAppendFmt(allocator, out, "[{d}]", .{index});
            },
            .Struct => {
                try out.append(allocator, '.');
                if (th := target_handle) {
                    try _.writeNameKey(allocator, out, .StructMember { ty: th, member: index });
                } else {
                    try glslAppendFmt(allocator, out, "_member_{d}", .{index});
                }
            },
            else => {
                try glslAppendFmt(allocator, out, "[{d}]", .{index});
            },
        }
    }

    /// Writes a unary expression (`-x`, `!x`, `~x`).
    fn writeUnaryExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), op: UnaryOperator,
        inner_e: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const op_str: string = switch (op) {
            .Negate => "-",
            .LogicalNot => "!",
            .BitwiseNot => "~",
        };
        const inner_ty = ctx.resolveType(inner_e, &_.module.types);
        // GLSL `not(bvecN)` is required for component-wise logical negation on boolean vectors
        if (op == .LogicalNot) {
            switch (inner_ty) {
                .Vector => {
                    try out.appendSlice(allocator, "not(");
                    try _.writeExpr(allocator, out, inner_e, ctx);
                    try out.append(allocator, ')');
                    return;
                },
                else => {},
            }
        }
        try out.appendSlice(allocator, op_str);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, inner_e, ctx);
        try out.append(allocator, ')');
    }

    /// Writes a binary expression, handling GLSL vector comparisons (`lessThan`, `equal`, etc.)
    /// and floating-point modulo (`mod(a, b)`).
    fn writeBinaryExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), op: BinaryOperator,
        left: Handle(Expression), right: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const left_ty = ctx.resolveType(left, &_.module.types);
        const right_ty = ctx.resolveType(right, &_.module.types);

        const is_vector_cmp = switch (left_ty) {
            .Vector => true,
            else => switch (right_ty) {
                .Vector => true,
                else => false,
            },
        };

        // Vector relational operators use GLSL built-in functions
        if (is_vector_cmp) {
            const vec_fn: string? = switch (op) {
                .Equal => "equal",
                .NotEqual => "notEqual",
                .Less => "lessThan",
                .LessEqual => "lessThanEqual",
                .Greater => "greaterThan",
                .GreaterEqual => "greaterThanEqual",
                else => null,
            };
            if (fn_name := vec_fn) {
                try out.appendSlice(allocator, fn_name);
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, left, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, right, ctx);
                try out.append(allocator, ')');
                return;
            }
        }

        // Floating-point modulo in GLSL uses `mod` or `a - b * trunc(a / b)` (WGSL `%` is truncated remainder)
        if (op == .Modulo) {
            const is_float = switch (left_ty) {
                .Scalar => |s| s.kind == .Float,
                .Vector { scalar } => scalar.kind == .Float,
                else => false,
            };
            if (is_float) {
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, left, ctx);
                try out.appendSlice(allocator, " - ");
                try _.writeExpr(allocator, out, right, ctx);
                try out.appendSlice(allocator, " * trunc(");
                try _.writeExpr(allocator, out, left, ctx);
                try out.appendSlice(allocator, " / ");
                try _.writeExpr(allocator, out, right, ctx);
                try out.appendSlice(allocator, "))");
                return;
            }
        }

        // Standard infix binary operator
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, left, ctx);
        try glslAppendFmt(allocator, out, " {s} ", .{BinaryOperation.from(op).symbol()});
        try _.writeExpr(allocator, out, right, ctx);
        try out.append(allocator, ')');
    }

    /// Writes a `Select` expression (`cond ? accept : reject` for scalar condition,
    /// `mix(reject, accept, cond)` for `bvecN` condition).
    fn writeSelectExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), condition: Handle(Expression),
        accept: Handle(Expression), reject: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const cond_ty = ctx.resolveType(condition, &_.module.types);
        switch (cond_ty) {
            .Vector => {
                // GLSL `mix(x, y, a)` selects `y` when `a` is true (opposite of ternary order!)
                try out.appendSlice(allocator, "mix(");
                try _.writeExpr(allocator, out, reject, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, accept, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, condition, ctx);
                try out.append(allocator, ')');
            },
            else => {
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, condition, ctx);
                try out.appendSlice(allocator, " ? ");
                try _.writeExpr(allocator, out, accept, ctx);
                try out.appendSlice(allocator, " : ");
                try _.writeExpr(allocator, out, reject, ctx);
                try out.append(allocator, ')');
            },
        }
    }

    /// Writes a `Relational` expression (`all`, `any`, `isnan`, `isinf`).
    fn writeRelationalExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), fun: RelationalFunction,
        argument: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const fn_name: string = switch (fun) {
            .All => "all",
            .Any => "any",
            .IsNan => "isnan",
            .IsInf => "isinf",
        };
        try out.appendSlice(allocator, fn_name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, argument, ctx);
        try out.append(allocator, ')');
    }

    /// Writes a scalar/vector type cast (`Expression.As`).
    fn writeAsExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), inner_e: Handle(Expression),
        target: Scalar, ctx: *const FunctionCtx,
    ): void! {
        const inner_ty = ctx.resolveType(inner_e, &_.module.types);
        switch (inner_ty) {
            .Scalar => {
                const sc = try glslScalar(target);
                try out.appendSlice(allocator, sc.full);
            },
            .Vector { size } => try writeGlslVectorType(allocator, out, size, target),
            .Matrix { columns, rows } => try writeGlslMatrixType(allocator, out, columns, rows, target),
            else => {
                const sc = try glslScalar(target);
                try out.appendSlice(allocator, sc.full);
            },
        }
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, inner_e, ctx);
        try out.append(allocator, ')');
    }

    /// Writes a bitcast expression (`floatBitsToInt`, `floatBitsToUint`, `intBitsToFloat`, `uintBitsToFloat`, etc.).
    fn writeBitcastExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), inner_e: Handle(Expression),
        ty: Handle(Type), ctx: *const FunctionCtx,
    ): void! {
        const src_inner = ctx.resolveType(inner_e, &_.module.types);
        const dst_inner = _.module.types.get(ty).inner;

        const src_scalar = switch (src_inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        };
        const dst_scalar = switch (dst_inner) {
            .Scalar => |s| s,
            .Vector { scalar } => scalar,
            else => Scalar.F32,
        };

        if (src_scalar.kind == dst_scalar.kind && src_scalar.width == dst_scalar.width) {
            try _.writeExpr(allocator, out, inner_e, ctx);
            return;
        }

        const fn_name: string? = if (src_scalar.kind == .Float && dst_scalar.kind == .Sint)
            "floatBitsToInt"
        else if (src_scalar.kind == .Float && dst_scalar.kind == .Uint)
            "floatBitsToUint"
        else if (src_scalar.kind == .Sint && dst_scalar.kind == .Float)
            "intBitsToFloat"
        else if (src_scalar.kind == .Uint && dst_scalar.kind == .Float)
            "uintBitsToFloat"
        else
            null;

        if (name := fn_name) {
            try out.appendSlice(allocator, name);
            try out.append(allocator, '(');
            try _.writeExpr(allocator, out, inner_e, ctx);
            try out.append(allocator, ')');
        } else {
            // Same-width integer sign reinterpretation (i32 <-> u32)
            try writeGlslType(allocator, out, ty, _.module, _.names);
            try out.append(allocator, '(');
            try _.writeExpr(allocator, out, inner_e, ctx);
            try out.append(allocator, ')');
        }
    }

    // ------------------------------------------------------------------------
    // Math Functions (`writeMathExpr`)
    // ------------------------------------------------------------------------

    /// Writes a GLSL `dot` product, falling back to component-wise multiply-add for integer vectors.
    /// Mirrors `Writer::write_dot_product`.
    fn writeDotProduct(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), arg: Handle(Expression),
        arg1: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const inner = ctx.resolveType(arg, &_.module.types);
        switch (inner) {
            .Vector { size, scalar } => {
                if (scalar.kind == .Float) {
                    try out.appendSlice(allocator, "dot(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, arg1, ctx);
                    try out.append(allocator, ')');
                } else {
                    // GLSL `dot` only supports floating-point vectors; expand for integer vectors
                    const count = glslVectorSizeU32(size);
                    try out.append(allocator, '(');
                    let i: u32 = 0;
                    while (i < count) {
                        if (i != 0) {
                            try out.appendSlice(allocator, " + ");
                        }
                        try _.writeExpr(allocator, out, arg, ctx);
                        try out.append(allocator, '.');
                        try out.append(allocator, COMPONENTS[i]);
                        try out.appendSlice(allocator, " * ");
                        try _.writeExpr(allocator, out, arg1, ctx);
                        try out.append(allocator, '.');
                        try out.append(allocator, COMPONENTS[i]);
                        i += 1;
                    }
                    try out.append(allocator, ')');
                }
            },
            else => {
                try out.appendSlice(allocator, "dot(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, arg1, ctx);
                try out.append(allocator, ')');
            },
        }
    }

    /// Writes a GLSL `Expression.Math` invocation, covering all Naga `MathFunction` variants.
    fn writeMathExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), fun: MathFunction,
        arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?,
        arg3: Handle(Expression)?, ctx: *const FunctionCtx,
    ): void! {
        switch (fun) {
            // Direct 1-to-1 GLSL built-ins
            .Abs => try _.writeGlslCall1(allocator, out, "abs", arg, ctx),
            .Min => try _.writeGlslCall2(allocator, out, "min", arg, arg1, ctx),
            .Max => try _.writeGlslCall2(allocator, out, "max", arg, arg1, ctx),
            .Clamp => try _.writeGlslCall3(allocator, out, "clamp", arg, arg1, arg2, ctx),
            .Saturate => {
                const ty = ctx.resolveType(arg, &_.module.types);
                const zero_str: string = "0.0";
                const one_str: string = "1.0";
                try out.appendSlice(allocator, "clamp(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", ");
                switch (ty) {
                    .Vector { size, scalar } => {
                        try writeGlslVectorType(allocator, out, size, scalar);
                        try glslAppendFmt(allocator, out, "({s}), ", .{zero_str});
                        try writeGlslVectorType(allocator, out, size, scalar);
                        try glslAppendFmt(allocator, out, "({s})", .{one_str});
                    },
                    else => {
                        try glslAppendFmt(allocator, out, "{s}, {s}", .{ zero_str, one_str });
                    },
                }
                try out.append(allocator, ')');
            },
            .Cos => try _.writeGlslCall1(allocator, out, "cos", arg, ctx),
            .Cosh => try _.writeGlslCall1(allocator, out, "cosh", arg, ctx),
            .Sin => try _.writeGlslCall1(allocator, out, "sin", arg, ctx),
            .Sinh => try _.writeGlslCall1(allocator, out, "sinh", arg, ctx),
            .Tan => try _.writeGlslCall1(allocator, out, "tan", arg, ctx),
            .Tanh => try _.writeGlslCall1(allocator, out, "tanh", arg, ctx),
            .Acos => try _.writeGlslCall1(allocator, out, "acos", arg, ctx),
            .Asin => try _.writeGlslCall1(allocator, out, "asin", arg, ctx),
            .Atan => try _.writeGlslCall1(allocator, out, "atan", arg, ctx),
            .Atan2 => try _.writeGlslCall2(allocator, out, "atan", arg, arg1, ctx),
            .Asinh => try _.writeGlslCall1(allocator, out, "asinh", arg, ctx),
            .Acosh => try _.writeGlslCall1(allocator, out, "acosh", arg, ctx),
            .Atanh => try _.writeGlslCall1(allocator, out, "atanh", arg, ctx),
            .Radians => try _.writeGlslCall1(allocator, out, "radians", arg, ctx),
            .Degrees => try _.writeGlslCall1(allocator, out, "degrees", arg, ctx),
            .Ceil => try _.writeGlslCall1(allocator, out, "ceil", arg, ctx),
            .Floor => try _.writeGlslCall1(allocator, out, "floor", arg, ctx),
            .Round => try _.writeGlslCall1(allocator, out, "roundEven", arg, ctx),
            .Fract => try _.writeGlslCall1(allocator, out, "fract", arg, ctx),
            .Trunc => try _.writeGlslCall1(allocator, out, "trunc", arg, ctx),
            .Modf => {
                _.markModfPolyfill(ctx.resolveType(arg, &_.module.types));
                try _.writeGlslCall1(allocator, out, MODF_FUNCTION, arg, ctx);
            },
            .Frexp => {
                _.markFrexpPolyfill(ctx.resolveType(arg, &_.module.types));
                try _.writeGlslCall1(allocator, out, FREXP_FUNCTION, arg, ctx);
            },
            .Ldexp => try _.writeGlslCall2(allocator, out, "ldexp", arg, arg1, ctx),
            .Exp => try _.writeGlslCall1(allocator, out, "exp", arg, ctx),
            .Exp2 => try _.writeGlslCall1(allocator, out, "exp2", arg, ctx),
            .Log => try _.writeGlslCall1(allocator, out, "log", arg, ctx),
            .Log2 => try _.writeGlslCall1(allocator, out, "log2", arg, ctx),
            .Pow => try _.writeGlslCall2(allocator, out, "pow", arg, arg1, ctx),
            .Dot => {
                const a1 = arg1 ?? return error.MissingMathArgument;
                try _.writeDotProduct(allocator, out, arg, a1, ctx);
            },
            .Dot4I8Packed => {
                _.polyfills.dot4I8Packed = true;
                try _.writeGlslCall2(allocator, out, "naga_dot4I8Packed", arg, arg1, ctx);
            },
            .Dot4U8Packed => {
                _.polyfills.dot4U8Packed = true;
                try _.writeGlslCall2(allocator, out, "naga_dot4U8Packed", arg, arg1, ctx);
            },
            .Outer => try _.writeGlslCall2(allocator, out, "outerProduct", arg, arg1, ctx),
            .Cross => try _.writeGlslCall2(allocator, out, "cross", arg, arg1, ctx),
            .Distance => try _.writeGlslCall2(allocator, out, "distance", arg, arg1, ctx),
            .Length => try _.writeGlslCall1(allocator, out, "length", arg, ctx),
            .Normalize => try _.writeGlslCall1(allocator, out, "normalize", arg, ctx),
            .FaceForward => try _.writeGlslCall3(allocator, out, "faceforward", arg, arg1, arg2, ctx),
            .Reflect => try _.writeGlslCall2(allocator, out, "reflect", arg, arg1, ctx),
            .Refract => try _.writeGlslCall3(allocator, out, "refract", arg, arg1, arg2, ctx),
            .Sign => try _.writeGlslCall1(allocator, out, "sign", arg, ctx),
            .Fma => {
                if (_.options.version.supportsFma()) {
                    try _.writeGlslCall3(allocator, out, "fma", arg, arg1, arg2, ctx);
                } else {
                    const a1 = arg1 ?? return error.MissingMathArgument;
                    const a2 = arg2 ?? return error.MissingMathArgument;
                    try out.append(allocator, '(');
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, " * ");
                    try _.writeExpr(allocator, out, a1, ctx);
                    try out.appendSlice(allocator, " + ");
                    try _.writeExpr(allocator, out, a2, ctx);
                    try out.append(allocator, ')');
                }
            },
            .Mix => try _.writeGlslCall3(allocator, out, "mix", arg, arg1, arg2, ctx),
            .Step => try _.writeGlslCall2(allocator, out, "step", arg, arg1, ctx),
            .SmoothStep => try _.writeGlslCall3(allocator, out, "smoothstep", arg, arg1, arg2, ctx),
            .Sqrt => try _.writeGlslCall1(allocator, out, "sqrt", arg, ctx),
            .InverseSqrt => try _.writeGlslCall1(allocator, out, "inversesqrt", arg, ctx),
            .Inverse => try _.writeGlslCall1(allocator, out, "inverse", arg, ctx),
            .Transpose => try _.writeGlslCall1(allocator, out, "transpose", arg, ctx),
            .Determinant => try _.writeGlslCall1(allocator, out, "determinant", arg, ctx),
            .QuantizeToF16 => {
                try out.appendSlice(allocator, "unpackHalf2x16(packHalf2x16(vec2(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, "))).x");
            },
            .CountTrailingZeros => {
                const ty = ctx.resolveType(arg, &_.module.types);
                const is_uint = isUnsignedType(ty);
                try out.appendSlice(allocator, "min(");
                try out.appendSlice(allocator, if (is_uint) "uint(findLSB(" else "int(findLSB(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, if (is_uint) ")), 32u)" else ")), 32)");
            },
            .CountLeadingZeros => {
                const ty = ctx.resolveType(arg, &_.module.types);
                const is_uint = isUnsignedType(ty);
                if (is_uint) {
                    try out.appendSlice(allocator, "(31u - uint(findMSB(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, ")))");
                } else {
                    try out.appendSlice(allocator, "(31 - findMSB(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, "))");
                }
            },
            .CountOneBits => {
                const ty = ctx.resolveType(arg, &_.module.types);
                if (isUnsignedType(ty)) {
                    try out.appendSlice(allocator, "uint(bitCount(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, "))");
                } else {
                    try _.writeGlslCall1(allocator, out, "bitCount", arg, ctx);
                }
            },
            .ReverseBits => try _.writeGlslCall1(allocator, out, "bitfieldReverse", arg, ctx),
            .ExtractBits => {
                const a1 = arg1 ?? return error.MissingMathArgument;
                const a2 = arg2 ?? return error.MissingMathArgument;
                try out.appendSlice(allocator, "bitfieldExtract(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", int(");
                try _.writeExpr(allocator, out, a1, ctx);
                try out.appendSlice(allocator, "), int(");
                try _.writeExpr(allocator, out, a2, ctx);
                try out.appendSlice(allocator, "))");
            },
            .InsertBits => {
                const a1 = arg1 ?? return error.MissingMathArgument;
                const a2 = arg2 ?? return error.MissingMathArgument;
                const a3 = arg3 ?? return error.MissingMathArgument;
                try out.appendSlice(allocator, "bitfieldInsert(");
                try _.writeExpr(allocator, out, arg, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, a1, ctx);
                try out.appendSlice(allocator, ", int(");
                try _.writeExpr(allocator, out, a2, ctx);
                try out.appendSlice(allocator, "), int(");
                try _.writeExpr(allocator, out, a3, ctx);
                try out.appendSlice(allocator, "))");
            },
            .FirstTrailingBit => {
                const ty = ctx.resolveType(arg, &_.module.types);
                if (isUnsignedType(ty)) {
                    try out.appendSlice(allocator, "uint(findLSB(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, "))");
                } else {
                    try _.writeGlslCall1(allocator, out, "findLSB", arg, ctx);
                }
            },
            .FirstLeadingBit => {
                const ty = ctx.resolveType(arg, &_.module.types);
                if (isUnsignedType(ty)) {
                    try out.appendSlice(allocator, "uint(findMSB(");
                    try _.writeExpr(allocator, out, arg, ctx);
                    try out.appendSlice(allocator, "))");
                } else {
                    try _.writeGlslCall1(allocator, out, "findMSB", arg, ctx);
                }
            },
            .Pack4x8snorm => try _.writeGlslCall1(allocator, out, "packSnorm4x8", arg, ctx),
            .Pack4x8unorm => try _.writeGlslCall1(allocator, out, "packUnorm4x8", arg, ctx),
            .Pack2x16snorm => try _.writeGlslCall1(allocator, out, "packSnorm2x16", arg, ctx),
            .Pack2x16unorm => try _.writeGlslCall1(allocator, out, "packUnorm2x16", arg, ctx),
            .Pack2x16float => try _.writeGlslCall1(allocator, out, "packHalf2x16", arg, ctx),
            .Pack4xI8 => {
                _.polyfills.pack4xI8 = true;
                try _.writeGlslCall1(allocator, out, "naga_pack4xI8", arg, ctx);
            },
            .Pack4xU8 => {
                _.polyfills.pack4xU8 = true;
                try _.writeGlslCall1(allocator, out, "naga_pack4xU8", arg, ctx);
            },
            .Pack4xI8Clamp => {
                _.polyfills.pack4xI8Clamp = true;
                try _.writeGlslCall1(allocator, out, "naga_pack4xI8Clamp", arg, ctx);
            },
            .Pack4xU8Clamp => {
                _.polyfills.pack4xU8Clamp = true;
                try _.writeGlslCall1(allocator, out, "naga_pack4xU8Clamp", arg, ctx);
            },
            .Unpack4x8snorm => try _.writeGlslCall1(allocator, out, "unpackSnorm4x8", arg, ctx),
            .Unpack4x8unorm => try _.writeGlslCall1(allocator, out, "unpackUnorm4x8", arg, ctx),
            .Unpack2x16snorm => try _.writeGlslCall1(allocator, out, "unpackSnorm2x16", arg, ctx),
            .Unpack2x16unorm => try _.writeGlslCall1(allocator, out, "unpackUnorm2x16", arg, ctx),
            .Unpack2x16float => try _.writeGlslCall1(allocator, out, "unpackHalf2x16", arg, ctx),
            .Unpack4xI8 => {
                _.polyfills.unpack4xI8 = true;
                try _.writeGlslCall1(allocator, out, "naga_unpack4xI8", arg, ctx);
            },
            .Unpack4xU8 => {
                _.polyfills.unpack4xU8 = true;
                try _.writeGlslCall1(allocator, out, "naga_unpack4xU8", arg, ctx);
            },
        }
    }

    fn markModfPolyfill(*_, inner: TypeInner) {
        switch (inner) {
            .Vector { size } => switch (size) {
                .Bi => _.polyfills.modf_f32_vec2 = true,
                .Tri => _.polyfills.modf_f32_vec3 = true,
                .Quad => _.polyfills.modf_f32_vec4 = true,
            },
            else => _.polyfills.modf_f32 = true,
        }
    }

    fn markFrexpPolyfill(*_, inner: TypeInner) {
        switch (inner) {
            .Vector { size } => switch (size) {
                .Bi => _.polyfills.frexp_f32_vec2 = true,
                .Tri => _.polyfills.frexp_f32_vec3 = true,
                .Quad => _.polyfills.frexp_f32_vec4 = true,
            },
            else => _.polyfills.frexp_f32 = true,
        }
    }

    fn writeGlslCall1(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), name: string,
        arg: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        try out.appendSlice(allocator, name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, arg, ctx);
        try out.append(allocator, ')');
    }

    fn writeGlslCall2(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), name: string,
        arg: Handle(Expression), arg1: Handle(Expression)?, ctx: *const FunctionCtx,
    ): void! {
        const a1 = arg1 ?? return error.MissingMathArgument;
        try out.appendSlice(allocator, name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, arg, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, a1, ctx);
        try out.append(allocator, ')');
    }

    fn writeGlslCall3(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), name: string,
        arg: Handle(Expression), arg1: Handle(Expression)?, arg2: Handle(Expression)?,
        ctx: *const FunctionCtx,
    ): void! {
        const a1 = arg1 ?? return error.MissingMathArgument;
        const a2 = arg2 ?? return error.MissingMathArgument;
        try out.appendSlice(allocator, name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, arg, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, a1, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, a2, ctx);
        try out.append(allocator, ')');
    }

    // ------------------------------------------------------------------------
    // Image / Texture Helpers (`writeImageSample`, `writeImageLoad`, `writeImageQuery`, etc.)
    // ------------------------------------------------------------------------

    /// Writes an expression coerced to signed integer (`int(...)` / `ivecN(...)`) if needed.
    /// Mirrors `Writer::write_expr_as_int`.
    fn writeExprAsInt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        expr_handle: Handle(Expression), ctx: *const FunctionCtx,
    ): void! {
        const inner = ctx.resolveType(expr_handle, &_.module.types);
        switch (inner) {
            .Scalar => |s| {
                if (s.kind == .Sint) {
                    try _.writeExpr(allocator, out, expr_handle, ctx);
                } else {
                    try out.appendSlice(allocator, "int(");
                    try _.writeExpr(allocator, out, expr_handle, ctx);
                    try out.append(allocator, ')');
                }
            },
            .Vector { size, scalar } => {
                if (scalar.kind == .Sint) {
                    try _.writeExpr(allocator, out, expr_handle, ctx);
                } else {
                    try glslAppendFmt(allocator, out, "ivec{d}(", .{glslVectorSizeU32(size)});
                    try _.writeExpr(allocator, out, expr_handle, ctx);
                    try out.append(allocator, ')');
                }
            },
            else => {
                try out.appendSlice(allocator, "int(");
                try _.writeExpr(allocator, out, expr_handle, ctx);
                try out.append(allocator, ')');
            },
        }
    }

    /// Writes a texture coordinate combined with an optional array layer index and/or depth reference.
    /// Mirrors `Writer::write_texture_coord`.
    fn writeTextureCoord(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), dim: ImageDimension,
        coordinate: Handle(Expression), array_index: Handle(Expression)?, depth_ref: Handle(Expression)?,
        is_int: bool, ctx: *const FunctionCtx,
    ): void! {
        const base_size: u8 = switch (dim) {
            .D1 => 1,
            .D2 => 2,
            .D3 | .Cube => 3,
        };
        const extra_array: u8 = if (array_index != null) 1 else 0;
        const extra_depth: u8 = if (depth_ref != null) 1 else 0;
        const total = base_size + extra_array + extra_depth;

        if (total == 1) {
            if (is_int) {
                try _.writeExprAsInt(allocator, out, coordinate, ctx);
            } else {
                try _.writeExpr(allocator, out, coordinate, ctx);
            }
            return;
        }

        if (extra_array == 0 && extra_depth == 0) {
            if (is_int) {
                try _.writeExprAsInt(allocator, out, coordinate, ctx);
            } else {
                try _.writeExpr(allocator, out, coordinate, ctx);
            }
            return;
        }

        const vec_prefix: string = if (is_int) "ivec" else "vec";
        try glslAppendFmt(allocator, out, "{s}{d}(", .{ vec_prefix, total });
        if (is_int) {
            try _.writeExprAsInt(allocator, out, coordinate, ctx);
        } else {
            try _.writeExpr(allocator, out, coordinate, ctx);
        }
        if (arr := array_index) {
            try out.appendSlice(allocator, ", ");
            if (is_int) {
                try _.writeExprAsInt(allocator, out, arr, ctx);
            } else {
                try out.appendSlice(allocator, "float(");
                try _.writeExpr(allocator, out, arr, ctx);
                try out.append(allocator, ')');
            }
        }
        if (dref := depth_ref) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, dref, ctx);
        }
        try out.append(allocator, ')');
    }

    /// Writes a GLSL `texture*` sampling call (`ImageSample`).
    fn writeImageSample(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        sampler: Handle(Expression), gather: SwizzleComponent?, coordinate: Handle(Expression),
        array_index: Handle(Expression)?, offset: Handle(Expression)?, level: SampleLevel,
        depth_ref: Handle(Expression)?, clamp_to_edge: bool, ctx: *const FunctionCtx,
    ): void! {
        * = clamp_to_edge;
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const arrayed: bool = switch (img_inner) {
            .Image { arrayed: a } => a,
            else => false,
        };

        // Determine GLSL texture sampling function name
        const has_offset = offset != null;
        if (gather != null) {
            if (has_offset) {
                try out.appendSlice(allocator, "textureGatherOffset(");
            } else {
                try out.appendSlice(allocator, "textureGather(");
            }
        } else {
            switch (level) {
                .Auto | .Bias => {
                    try out.appendSlice(allocator, if (has_offset) "textureOffset(" else "texture(");
                },
                .Zero | .Exact => {
                    try out.appendSlice(allocator, if (has_offset) "textureLodOffset(" else "textureLod(");
                },
                .Gradient => {
                    try out.appendSlice(allocator, if (has_offset) "textureGradOffset(" else "textureGrad(");
                },
            }
        }

        // Write combined sampler name
        const img_gh = _.resolveGlobalHandle(image, ctx);
        const smp_gh = _.resolveGlobalHandle(sampler, ctx);
        if (igh := img_gh) {
            if (combined := _.lookupCombinedSampler(igh, smp_gh)) {
                try out.appendSlice(allocator, combined);
            } else {
                try _.writeExpr(allocator, out, image, ctx);
            }
        } else {
            try _.writeExpr(allocator, out, image, ctx);
        }

        try out.appendSlice(allocator, ", ");

        // For CubeArray + depth_ref, GLSL takes depth_ref as a separate argument rather than packing into vec5
        const separate_depth_ref = (dim == .Cube && arrayed && depth_ref != null) || (gather != null && depth_ref != null);
        const packed_dref: Handle(Expression)? = if (separate_depth_ref) null else depth_ref;

        try _.writeTextureCoord(allocator, out, dim, coordinate, array_index, packed_dref, false, ctx);

        if (separate_depth_ref) {
            if (dref := depth_ref) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, dref, ctx);
            }
        }

        // Emit level / gradient arguments
        if (gather == null) {
            switch (level) {
                .Auto => {},
                .Zero => try out.appendSlice(allocator, ", 0.0"),
                .Exact => |lod| {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, lod, ctx);
                },
                .Bias => |bias| {
                    // For `textureOffset` with bias, offset precedes bias; otherwise bias is last
                    if (off := offset) {
                        try out.appendSlice(allocator, ", ");
                        try _.writeExpr(allocator, out, off, ctx);
                    }
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, bias, ctx);
                    try out.append(allocator, ')');
                    return;
                },
                .Gradient { x, y } => {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, x, ctx);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, y, ctx);
                },
            }
        }

        // Emit optional texel offset
        if (off := offset) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, off, ctx);
        }

        // Emit gather component index when non-depth
        if (g_comp := gather) {
            if (depth_ref == null) {
                try glslAppendFmt(allocator, out, ", {d}", .{glslSwizzleIndex(g_comp)});
            }
        }

        try out.append(allocator, ')');
    }

    /// Writes a GLSL `texelFetch` or `imageLoad` call (`ImageLoad`).
    /// Mirrors `Writer::write_image_load`.
    fn writeImageLoad(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        coordinate: Handle(Expression), array_index: Handle(Expression)?, sample: Handle(Expression)?,
        level: Handle(Expression)?, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const is_storage: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage => true,
                else => false,
            },
            else => false,
        };
        const is_depth: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Depth => true,
                else => false,
            },
            else => false,
        };

        if (is_storage) {
            try out.appendSlice(allocator, "imageLoad(");
            try _.writeExpr(allocator, out, image, ctx);
            try out.appendSlice(allocator, ", ");
            try _.writeTextureCoord(allocator, out, dim, coordinate, array_index, null, true, ctx);
            try out.append(allocator, ')');
            return;
        }

        try out.appendSlice(allocator, "texelFetch(");
        const img_gh = _.resolveGlobalHandle(image, ctx);
        if (igh := img_gh) {
            if (combined := _.lookupCombinedSampler(igh, null)) {
                try out.appendSlice(allocator, combined);
            } else {
                try _.writeExpr(allocator, out, image, ctx);
            }
        } else {
            try _.writeExpr(allocator, out, image, ctx);
        }

        try out.appendSlice(allocator, ", ");
        try _.writeTextureCoord(allocator, out, dim, coordinate, array_index, null, true, ctx);

        if (smp := sample) {
            try out.appendSlice(allocator, ", ");
            try _.writeExprAsInt(allocator, out, smp, ctx);
        } else if (lvl := level) {
            try out.appendSlice(allocator, ", ");
            try _.writeExprAsInt(allocator, out, lvl, ctx);
        } else {
            try out.appendSlice(allocator, ", 0");
        }

        try out.append(allocator, ')');
        if (is_depth) {
            try out.appendSlice(allocator, ".x");
        }
    }

    /// Writes a GLSL `textureSize` / `imageSize` / `textureQueryLevels` / `textureSamples` call (`ImageQuery`).
    fn writeImageQuery(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        query: ImageQuery, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const arrayed: bool = switch (img_inner) {
            .Image { arrayed: a } => a,
            else => false,
        };
        const is_storage: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage => true,
                else => false,
            },
            else => false,
        };
        const is_multisampled: bool = switch (img_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Sampled { multi } => multi,
                .Depth { multi } => multi,
                else => false,
            },
            else => false,
        };

        switch (query) {
            .Size { level } => {
                const coord_count: u8 = switch (dim) {
                    .D1 => 1,
                    .D2 | .Cube => 2,
                    .D3 => 3,
                };
                if (coord_count == 1) {
                    try out.appendSlice(allocator, "uint(");
                } else {
                    try glslAppendFmt(allocator, out, "uvec{d}(", .{coord_count});
                }

                if (is_storage) {
                    try out.appendSlice(allocator, "imageSize(");
                    try _.writeExpr(allocator, out, image, ctx);
                    try out.append(allocator, ')');
                } else {
                    try out.appendSlice(allocator, "textureSize(");
                    try _.writeImageHandleExpr(allocator, out, image, ctx);
                    if (!is_multisampled) {
                        try out.appendSlice(allocator, ", ");
                        if (lvl := level) {
                            try _.writeExprAsInt(allocator, out, lvl, ctx);
                        } else {
                            try out.append(allocator, '0');
                        }
                    }
                    try out.append(allocator, ')');
                }

                if (arrayed) {
                    const swizzle: string = switch (coord_count) {
                        1 => ".x",
                        2 => ".xy",
                        else => ".xyz",
                    };
                    try out.appendSlice(allocator, swizzle);
                }
                try out.append(allocator, ')');
            },
            .NumLevels => {
                _.features.request(Features.TEXTURE_LEVELS);
                try out.appendSlice(allocator, "uint(textureQueryLevels(");
                try _.writeImageHandleExpr(allocator, out, image, ctx);
                try out.appendSlice(allocator, "))");
            },
            .NumLayers => {
                try out.appendSlice(allocator, "uint(");
                if (is_storage) {
                    try out.appendSlice(allocator, "imageSize(");
                    try _.writeExpr(allocator, out, image, ctx);
                    try out.append(allocator, ')');
                } else {
                    try out.appendSlice(allocator, "textureSize(");
                    try _.writeImageHandleExpr(allocator, out, image, ctx);
                    if (!is_multisampled) {
                        try out.appendSlice(allocator, ", 0");
                    }
                    try out.append(allocator, ')');
                }
                const layer_comp: string = switch (dim) {
                    .D1 => ".y",
                    .D2 | .Cube => ".z",
                    .D3 => ".z",
                };
                try out.appendSlice(allocator, layer_comp);
                try out.append(allocator, ')');
            },
            .NumSamples => {
                _.features.request(Features.TEXTURE_SAMPLES);
                try out.appendSlice(allocator, "uint(textureSamples(");
                try _.writeImageHandleExpr(allocator, out, image, ctx);
                try out.appendSlice(allocator, "))");
            },
        }
    }

    /// Writes either the synthesized combined sampler name or the raw image expression.
    fn writeImageHandleExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        ctx: *const FunctionCtx,
    ): void! {
        if (igh := _.resolveGlobalHandle(image, ctx)) {
            if (combined := _.lookupCombinedSampler(igh, null)) {
                try out.appendSlice(allocator, combined);
                return;
            }
        }
        try _.writeExpr(allocator, out, image, ctx);
    }

    /// Writes a clamped LOD temporary variable for bounds-checked `ImageLoad`.
    /// Mirrors `Writer::write_clamped_lod`.
    pub fn writeClampedLod(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        level: Handle(Expression), expr_handle: Handle(Expression), level_indent: Level,
        ctx: *const FunctionCtx,
    ): void! {
        try writeGlslIndent(allocator, out, level_indent);
        try glslAppendFmt(
            allocator,
            out,
            "int {s}{d}{s} = clamp(int(",
            .{ GLSL_BAKE_PREFIX, expr_handle.index, CLAMPED_LOD_SUFFIX },
        );
        try _.writeExpr(allocator, out, level, ctx);
        try out.appendSlice(allocator, "), 0, textureQueryLevels(");
        try _.writeImageHandleExpr(allocator, out, image, ctx);
        try out.appendSlice(allocator, ") - 1);\n");
    }

    // ------------------------------------------------------------------------
    /// Writes a baked/named expression declaration statement.
    /// Mirrors `Writer::write_named_expr`.
    pub fn writeNamedExpr(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), handle: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        const res = ctx.resolveTypeResolution(handle);
        const inner = res.innerWith(&_.module.types);

        try writeGlslIndent(allocator, out, level);
        switch (res) {
            .Handle => |th| {
                try writeGlslType(allocator, out, th, _.module, _.names);
            },
            .Value => try writeGlslValueType(allocator, out, inner, _.module, _.names),
        }
        try out.append(allocator, ' ');
        if (baked := _.lookupBakedName(handle)) {
            try out.appendSlice(allocator, baked);
        } else {
            try glslAppendFmt(allocator, out, "{s}{d}", .{ GLSL_BAKE_PREFIX, handle.index });
        }

        // Emit trailing array dimensions if the baked expression is an array
        switch (res) {
            .Handle => |th| {
                switch (_.module.types.get(th).inner) {
                    .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                    else => {},
                }
            },
            else => {},
        }

        try out.appendSlice(allocator, " = ");
        try _.writeExprUncached(allocator, out, handle, ctx);
        try out.appendSlice(allocator, ";\n");
    }

    /// Writes a GLSL `imageStore(...)` statement.
    /// Mirrors `Writer::write_image_store`.
    pub fn writeImageStore(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        coordinate: Handle(Expression), array_index: Handle(Expression)?, value: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "imageStore(");
        try _.writeExpr(allocator, out, image, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeTextureCoord(allocator, out, dim, coordinate, array_index, null, true, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, value, ctx);
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes a GLSL `atomic*` statement (`Statement.Atomic`).
    pub fn writeAtomicStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), pointer: Handle(Expression),
        fun: AtomicFunction, value: Handle(Expression), result: Handle(Expression)?, level: Level,
        ctx: *const FunctionCtx,
    ): void! {
        try writeGlslIndent(allocator, out, level);
        if (res := result) {
            const res_inner = ctx.resolveType(res, &_.module.types);
            try writeGlslValueType(allocator, out, res_inner, _.module, _.names);
            try glslAppendFmt(allocator, out, " {s}{d} = ", .{ GLSL_BAKE_PREFIX, res.index });
        }

        switch (fun) {
            .Exchange { compare } => {
                if (cmp := compare) {
                    try out.appendSlice(allocator, "atomicCompSwap(");
                    try _.writeExpr(allocator, out, pointer, ctx);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, cmp, ctx);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, value, ctx);
                    try out.appendSlice(allocator, ");\n");
                    return;
                }
            },
            .Subtract => {
                // GLSL has no `atomicSub`; negate value and call `atomicAdd`
                try out.appendSlice(allocator, "atomicAdd(");
                try _.writeExpr(allocator, out, pointer, ctx);
                try out.appendSlice(allocator, ", -(");
                try _.writeExpr(allocator, out, value, ctx);
                try out.appendSlice(allocator, "));\n");
                return;
            },
            else => {},
        }

        const fn_name = glslAtomicFunction(fun);
        try out.appendSlice(allocator, fn_name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, pointer, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, value, ctx);
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes a GLSL `imageAtomic*` statement (`Statement.ImageAtomic`).
    /// Mirrors `Writer::write_image_atomic`.
    pub fn writeImageAtomic(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), image: Handle(Expression),
        coordinate: Handle(Expression), array_index: Handle(Expression)?, fun: AtomicFunction,
        value: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        const img_inner = ctx.resolveType(image, &_.module.types);
        const dim: ImageDimension = switch (img_inner) {
            .Image { dim: d } => d,
            else => .D2,
        };
        const suffix: string = switch (fun) {
            .Add => "Add",
            .Subtract => "Add",
            .And => "And",
            .ExclusiveOr => "Xor",
            .InclusiveOr => "Or",
            .Min => "Min",
            .Max => "Max",
            .Exchange => "Exchange",
        };
        try writeGlslIndent(allocator, out, level);
        try glslAppendFmt(allocator, out, "imageAtomic{s}(", .{suffix});
        try _.writeExpr(allocator, out, image, ctx);
        try out.appendSlice(allocator, ", ");
        try _.writeTextureCoord(allocator, out, dim, coordinate, array_index, null, true, ctx);
        try out.appendSlice(allocator, ", ");
        if (fun == .Subtract) {
            try out.appendSlice(allocator, "-(");
            try _.writeExpr(allocator, out, value, ctx);
            try out.append(allocator, ')');
        } else {
            try _.writeExpr(allocator, out, value, ctx);
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes a GLSL function call statement (`Statement.Call`).
    pub fn writeCallStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), function: Handle(Function),
        arguments: []const Handle(Expression), result: Handle(Expression)?, level: Level,
        ctx: *const FunctionCtx,
    ): void! {
        try writeGlslIndent(allocator, out, level);
        if (res := result) {
            const res_res = ctx.resolveTypeResolution(res);
            switch (res_res) {
                .Handle => |th| {
                    try writeGlslType(allocator, out, th, _.module, _.names);
                },
                .Value => {
                    try writeGlslValueType(allocator, out, res_res.innerWith(&_.module.types), _.module, _.names);
                },
            }
            try glslAppendFmt(allocator, out, " {s}{d} = ", .{ GLSL_BAKE_PREFIX, res.index });
        }
        try _.writeNameKey(allocator, out, .Function(function));
        try out.append(allocator, '(');
        let i: usize = 0;
        while (i < arguments.len) {
            if (i != 0) {
                try out.appendSlice(allocator, ", ");
            }
            try _.writeExpr(allocator, out, arguments[i], ctx);
            i += 1;
        }
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes a GLSL subgroup gather/shuffle/broadcast statement (`Statement.SubgroupGather`).
    pub fn writeSubgroupGatherStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), mode: GatherMode,
        argument: Handle(Expression), result: Handle(Expression), level: Level, ctx: *const FunctionCtx,
    ): void! {
        _.features.request(Features.SUBGROUP_OPERATIONS);
        try writeGlslIndent(allocator, out, level);
        const res_inner = ctx.resolveType(result, &_.module.types);
        try writeGlslValueType(allocator, out, res_inner, _.module, _.names);
        try glslAppendFmt(allocator, out, " {s}{d} = ", .{ GLSL_BAKE_PREFIX, result.index });

        switch (mode) {
            .BroadcastFirst => {
                try out.appendSlice(allocator, "subgroupBroadcastFirst(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .Broadcast => |idx| {
                try out.appendSlice(allocator, "subgroupBroadcast(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .Shuffle => |idx| {
                try out.appendSlice(allocator, "subgroupShuffle(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .ShuffleDown => |delta| {
                try out.appendSlice(allocator, "subgroupShuffleDown(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, delta, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .ShuffleUp => |delta| {
                try out.appendSlice(allocator, "subgroupShuffleUp(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, delta, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .ShuffleXor => |mask| {
                try out.appendSlice(allocator, "subgroupShuffleXor(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, mask, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .QuadBroadcast => |idx| {
                try out.appendSlice(allocator, "subgroupQuadBroadcast(");
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, idx, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .QuadSwap => |dir| {
                const fn_name: string = switch (dir) {
                    .X => "subgroupQuadSwapHorizontal",
                    .Y => "subgroupQuadSwapVertical",
                    .Diagonal => "subgroupQuadSwapDiagonal",
                };
                try out.appendSlice(allocator, fn_name);
                try out.append(allocator, '(');
                try _.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ");\n");
            },
        }
    }

    /// Writes a GLSL subgroup collective reduction/scan statement (`Statement.SubgroupCollectiveOperation`).
    pub fn writeSubgroupCollectiveStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), op: SubgroupOperation,
        collective_op: CollectiveOperation, argument: Handle(Expression), result: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        _.features.request(Features.SUBGROUP_OPERATIONS);
        try writeGlslIndent(allocator, out, level);
        const res_inner = ctx.resolveType(result, &_.module.types);
        try writeGlslValueType(allocator, out, res_inner, _.module, _.names);
        try glslAppendFmt(allocator, out, " {s}{d} = ", .{ GLSL_BAKE_PREFIX, result.index });

        const fn_name: string = switch (collective_op) {
            .Reduce => switch (op) {
                .All => "subgroupAll",
                .Any => "subgroupAny",
                .Add => "subgroupAdd",
                .Mul => "subgroupMul",
                .Min => "subgroupMin",
                .Max => "subgroupMax",
                .And => "subgroupAnd",
                .Or => "subgroupOr",
                .Xor => "subgroupXor",
            },
            .InclusiveScan => switch (op) {
                .Add => "subgroupInclusiveAdd",
                .Mul => "subgroupInclusiveMul",
                .Min => "subgroupInclusiveMin",
                .Max => "subgroupInclusiveMax",
                .And => "subgroupInclusiveAnd",
                .Or => "subgroupInclusiveOr",
                .Xor => "subgroupInclusiveXor",
                else => "subgroupAdd",
            },
            .ExclusiveScan => switch (op) {
                .Add => "subgroupExclusiveAdd",
                .Mul => "subgroupExclusiveMul",
                .Min => "subgroupExclusiveMin",
                .Max => "subgroupExclusiveMax",
                .And => "subgroupExclusiveAnd",
                .Or => "subgroupExclusiveOr",
                .Xor => "subgroupExclusiveXor",
                else => "subgroupAdd",
            },
        };

        try out.appendSlice(allocator, fn_name);
        try out.append(allocator, '(');
        try _.writeExpr(allocator, out, argument, ctx);
        try out.appendSlice(allocator, ");\n");
    }

    /// Writes a GLSL control barrier (`barrier()` + memory barriers).
    /// Mirrors `Writer::write_control_barrier`.
    pub fn writeControlBarrier(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), flags: Barrier, level: Level,
    ): void! {
        try _.writeMemoryBarrier(allocator, out, flags, level);
        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "barrier();\n");
    }

    /// Writes GLSL memory barrier intrinsics for `flags`.
    /// Mirrors `Writer::write_memory_barrier`.
    pub fn writeMemoryBarrier(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), flags: Barrier, level: Level,
    ): void! {
        if (flags.contains(Barrier.STORAGE)) {
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "memoryBarrierBuffer();\n");
        }
        if (flags.contains(Barrier.WORK_GROUP)) {
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "memoryBarrierShared();\n");
        }
        if (flags.contains(Barrier.SUB_GROUP)) {
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "subgroupMemoryBarrier();\n");
        }
        if (flags.contains(Barrier.TEXTURE)) {
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "memoryBarrierImage();\n");
        }
    }
}

/// Returns true if `inner` is an unsigned integer scalar or vector.
fn isUnsignedType(inner: TypeInner): bool {
    return switch (inner) {
        .Scalar => |s| s.kind == .Uint,
        .Vector { scalar } => scalar.kind == .Uint,
        else => false,
    };
}

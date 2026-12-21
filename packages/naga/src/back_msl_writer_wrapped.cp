// MSL wrapped/polyfill helper functions and vertex pulling format unpackers.
// Ported from `naga-31.0.1/src/back/msl/writer.rs` lines 5341-7165.

const std = @import("std");
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ImageClass,
    CooperativeSize,
    CooperativeRole,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    ImageQuery,
} from "./ir_expr.cp";
import {
    Function,
    Module,
} from "./ir_stmt.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import { INDENT, Level } from "./back_common.cp";
import {
    MSL_NAMESPACE,
    ABS_FUNCTION,
    DIV_FUNCTION,
    DOT_FUNCTION_PREFIX,
    MOD_FUNCTION,
    NEG_FUNCTION,
    F2I32_FUNCTION,
    F2U32_FUNCTION,
    F2I64_FUNCTION,
    F2U64_FUNCTION,
    IMAGE_LOAD_EXTERNAL_FUNCTION,
    IMAGE_SIZE_EXTERNAL_FUNCTION,
    IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION,
    EXTERNAL_TEXTURE_WRAPPER_STRUCT,
    COOPERATIVE_LOAD_FUNCTION,
    COOPERATIVE_MULTIPLY_ADD_FUNCTION,
    Options,
    VertexFormat,
    WrappedFunction,
} from "./back_msl_types.cp";
import {
    MslWriterCore,
    scalarToMslName,
    putNumericType,
    writeLiteral,
} from "./back_msl_writer_types.cp";
import { writeRqGetIntersectionFunction } from "./back_msl_ray.cp";

struct VecAndScalar {
    size: VectorSize?,
    scalar: Scalar,
}

/// Extracts `(vector_size?, scalar)` from a scalar or vector `TypeInner`.
fn extractVecAndScalar(inner: TypeInner): VecAndScalar? {
    return switch (inner) {
        .Scalar(s) => VecAndScalar{ size: null, scalar: s },
        .Vector { size, scalar } => VecAndScalar{ size: size, scalar: scalar },
        else => null,
    };
}

/// Formats a scalar or vector Metal numeric type into an owned slice.
fn formatNumericType(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    scalar: Scalar,
    size: VectorSize?,
): ([]u8)! {
    const start_len = writer.out.items.len;
    if (vs := size) {
        const dims: [1]VectorSize = [vs];
        try putNumericType(writer, allocator, scalar, &dims);
    } else {
        try putNumericType(writer, allocator, scalar, []);
    }
    const result = try unsafe { allocator.dupe(u8, writer.out.items[start_len..]) };
    writer.out.shrinkRetainingCapacity(start_len);
    return result;
}

/// Returns the mangled integer dot-product helper function name (`naga_dot_int4`, `naga_dot_uint3`, etc.).
/// Mirrors `Writer::get_dot_wrapper_function_helper_name`.
pub fn getDotWrapperFunctionName(
    allocator: std.mem.Allocator,
    scalar: Scalar,
    size: VectorSize,
): ([]u8)! {
    return try std.fmt.allocPrint(allocator, "{s}_{s}{d}", [
        DOT_FUNCTION_PREFIX,
        scalarToMslName(scalar),
        size.asU32(),
    ]);
}

/// Emits `naga_neg` wrapper for signed integer negation avoiding two's-complement `MIN` UB.
/// Mirrors `Writer::write_wrapped_unary_op`.
pub fn writeWrappedUnaryOp(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    op: UnaryOperator,
    operand: Handle(Expression),
): void! {
    if (op != .Negate) {
        return;
    }
    const operand_ty = fun_info.getExpressionType(operand).innerWith(&module.types);
    if (operand_ty.scalarKind() != .Sint) {
        return;
    }
    const vs = extractVecAndScalar(operand_ty) ?? return;
    const inserted = try writer.wrapped_functions.insert(allocator, .UnaryOp {
        op: op,
        ty: operand_ty,
    });
    if (!inserted) {
        return;
    }

    const unsigned_scalar = Scalar{ kind: .Uint, width: vs.scalar.width };
    const type_name = try formatNumericType(writer, allocator, vs.scalar, vs.size);
    defer { unsafe { allocator.free(type_name); } }
    const unsigned_type_name = try formatNumericType(writer, allocator, unsigned_scalar, vs.size);
    defer { unsafe { allocator.free(unsigned_type_name); } }

    try writer.writeStr(allocator, type_name);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, NEG_FUNCTION);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, type_name);
    try writer.writeLine(allocator, " val) {");

    try writer.writeStr(allocator, INDENT);
    if (vs.scalar.width < 4) {
        try writer.writeStr(allocator, "return as_type<");
        try writer.writeStr(allocator, type_name);
        try writer.writeStr(allocator, ">(static_cast<");
        try writer.writeStr(allocator, unsigned_type_name);
        try writer.writeStr(allocator, ">(-as_type<");
        try writer.writeStr(allocator, unsigned_type_name);
        try writer.writeLine(allocator, ">(val)));");
    } else {
        try writer.writeStr(allocator, "return as_type<");
        try writer.writeStr(allocator, type_name);
        try writer.writeStr(allocator, ">(-as_type<");
        try writer.writeStr(allocator, unsigned_type_name);
        try writer.writeLine(allocator, ">(val));");
    }
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Emits `naga_div` / `naga_mod` safe integer division and modulo wrappers.
/// Mirrors `Writer::write_wrapped_binary_op`.
pub fn writeWrappedBinaryOp(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    expr: Handle(Expression),
    op: BinaryOperator,
    left: Handle(Expression),
    right: Handle(Expression),
    emit_int_div_checks: bool,
): void! {
    if (!emit_int_div_checks) {
        return;
    }
    if (op != .Divide && op != .Modulo) {
        return;
    }
    const expr_ty = fun_info.getExpressionType(expr).innerWith(&module.types);
    const left_ty = fun_info.getExpressionType(left).innerWith(&module.types);
    const right_ty = fun_info.getExpressionType(right).innerWith(&module.types);

    const sk = expr_ty.scalarKind() ?? return;
    if (sk != .Sint && sk != .Uint) {
        return;
    }

    const vs = extractVecAndScalar(expr_ty) ?? return;
    const rhs_vs = extractVecAndScalar(right_ty) ?? return;

    const inserted = try writer.wrapped_functions.insert(allocator, .BinaryOp {
        op: op,
        left_ty: left_ty,
        right_ty: right_ty,
    });
    if (!inserted) {
        return;
    }

    const type_name = try formatNumericType(writer, allocator, vs.scalar, vs.size);
    defer { unsafe { allocator.free(type_name); } }
    const rhs_type_name = try formatNumericType(writer, allocator, rhs_vs.scalar, rhs_vs.size);
    defer { unsafe { allocator.free(rhs_type_name); } }

    const fn_name: string = if (op == .Divide) DIV_FUNCTION else MOD_FUNCTION;
    try writer.writeStr(allocator, type_name);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, fn_name);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, type_name);
    try writer.writeStr(allocator, " lhs, ");
    try writer.writeStr(allocator, type_name);
    try writer.writeLine(allocator, " rhs) {");

    const need_wrap = vs.scalar.width < 4;
    if (op == .Divide) {
        try writer.writeStr(allocator, INDENT);
        try writer.writeStr(allocator, "return lhs / metal::select(rhs, ");
        try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 1, need_wrap);
        try writer.writeStr(allocator, ", ");
        if (vs.scalar.kind == .Sint) {
            try writer.writeStr(allocator, "(lhs == ");
            try writeSintMinLit(writer, allocator, vs.scalar.width);
            try writer.writeStr(allocator, " & rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, -1, need_wrap);
            try writer.writeStr(allocator, ") | (rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 0, need_wrap);
            try writer.writeLine(allocator, "));");
        } else {
            try writer.writeStr(allocator, "rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 0, need_wrap);
            try writer.writeLine(allocator, ");");
        }
    } else {
        // Modulo
        if (vs.scalar.kind == .Sint) {
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, rhs_type_name);
            try writer.writeStr(allocator, " divisor = metal::select(rhs, ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 1, need_wrap);
            try writer.writeStr(allocator, ", (lhs == ");
            try writeSintMinLit(writer, allocator, vs.scalar.width);
            try writer.writeStr(allocator, " & rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, -1, need_wrap);
            try writer.writeStr(allocator, ") | (rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 0, need_wrap);
            try writer.writeLine(allocator, "));");
            try writer.writeStr(allocator, INDENT);
            try writer.writeLine(allocator, "return lhs - (lhs / divisor) * divisor;");
        } else {
            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "return lhs % metal::select(rhs, ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 1, need_wrap);
            try writer.writeStr(allocator, ", rhs == ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 0, need_wrap);
            try writer.writeLine(allocator, ");");
        }
    }

    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

fn writeTypedIntLit(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    type_name: string,
    scalar: Scalar,
    val: i32,
    need_wrap: bool,
): void! {
    if (need_wrap) {
        try writer.writeStr(allocator, type_name);
        try writer.writeByte(allocator, '(');
    }
    try writer.writeI32(allocator, val);
    if (scalar.kind == .Sint) {
        if (scalar.width == 8) {
            try writer.writeByte(allocator, 'L');
        }
    } else {
        if (scalar.width == 8) {
            try writer.writeStr(allocator, "uL");
        } else if (scalar.width == 4) {
            try writer.writeByte(allocator, 'u');
        }
    }
    if (need_wrap) {
        try writer.writeByte(allocator, ')');
    }
}

fn writeSintMinLit(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    width: u8,
): void! {
    if (width == 2) {
        try writer.writeStr(allocator, "short(-32767 - 1)");
    } else if (width == 4) {
        try writer.writeStr(allocator, "(-2147483647 - 1)");
    } else if (width == 8) {
        try writer.writeStr(allocator, "(-9223372036854775807L - 1L)");
    } else {
        try writer.writeStr(allocator, "(-2147483647 - 1)");
    }
}

/// Emits `naga_abs` (for signed integer `abs`) and `naga_dot_*` (for integer vector `dot`).
/// Mirrors `Writer::write_wrapped_math_function`.
pub fn writeWrappedMathFunction(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    fun: MathFunction,
    arg: Handle(Expression),
): void! {
    const arg_ty = fun_info.getExpressionType(arg).innerWith(&module.types);
    switch (fun) {
        .Abs => {
            if (arg_ty.scalarKind() != .Sint) {
                return;
            }
            const vs = extractVecAndScalar(arg_ty) ?? return;
            const inserted = try writer.wrapped_functions.insert(allocator, .Math {
                fun: fun,
                arg_ty: arg_ty,
            });
            if (!inserted) {
                return;
            }
            const type_name = try formatNumericType(writer, allocator, vs.scalar, vs.size);
            defer { unsafe { allocator.free(type_name); } }

            try writer.writeStr(allocator, type_name);
            try writer.writeByte(allocator, ' ');
            try writer.writeStr(allocator, ABS_FUNCTION);
            try writer.writeByte(allocator, '(');
            try writer.writeStr(allocator, type_name);
            try writer.writeLine(allocator, " val) {");

            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "return metal::select(val, ");
            if (vs.scalar.width < 4) {
                const uns = Scalar{ kind: .Uint, width: vs.scalar.width };
                const uns_name = try formatNumericType(writer, allocator, uns, vs.size);
                defer { unsafe { allocator.free(uns_name); } }
                try writer.writeStr(allocator, "as_type<");
                try writer.writeStr(allocator, type_name);
                try writer.writeStr(allocator, ">(static_cast<");
                try writer.writeStr(allocator, uns_name);
                try writer.writeStr(allocator, ">(-as_type<");
                try writer.writeStr(allocator, uns_name);
                try writer.writeStr(allocator, ">(val)))");
            } else {
                const uns = Scalar{ kind: .Uint, width: vs.scalar.width };
                const uns_name = try formatNumericType(writer, allocator, uns, vs.size);
                defer { unsafe { allocator.free(uns_name); } }
                try writer.writeStr(allocator, "as_type<");
                try writer.writeStr(allocator, type_name);
                try writer.writeStr(allocator, ">(-as_type<");
                try writer.writeStr(allocator, uns_name);
                try writer.writeStr(allocator, ">(val))");
            }
            try writer.writeStr(allocator, ", val < ");
            try writeTypedIntLit(writer, allocator, type_name, vs.scalar, 0, vs.scalar.width < 4);
            try writer.writeLine(allocator, ");");
            try writer.writeLine(allocator, "}");
            try writer.writeNewline(allocator);
        },
        .Dot => {
            const sk = arg_ty.scalarKind() ?? return;
            if (sk != .Sint && sk != .Uint) {
                return;
            }
            const vs = extractVecAndScalar(arg_ty) ?? return;
            const vec_size = vs.size ?? return;
            const inserted = try writer.wrapped_functions.insert(allocator, .Math {
                fun: fun,
                arg_ty: arg_ty,
            });
            if (!inserted) {
                return;
            }
            const fn_name = try getDotWrapperFunctionName(allocator, vs.scalar, vec_size);
            defer { unsafe { allocator.free(fn_name); } }
            const scalar_name = scalarToMslName(vs.scalar);
            const vec_name = try formatNumericType(writer, allocator, vs.scalar, vec_size);
            defer { unsafe { allocator.free(vec_name); } }

            try writer.writeStr(allocator, scalar_name);
            try writer.writeByte(allocator, ' ');
            try writer.writeStr(allocator, fn_name);
            try writer.writeByte(allocator, '(');
            try writer.writeStr(allocator, vec_name);
            try writer.writeStr(allocator, " a, ");
            try writer.writeStr(allocator, vec_name);
            try writer.writeLine(allocator, " b) {");

            try writer.writeStr(allocator, INDENT);
            try writer.writeStr(allocator, "return ");
            const comps: [4]string = ["x", "y", "z", "w"];
            let i: usize = 0;
            while (i < vec_size.asUsize()) {
                if (i > 0) {
                    try writer.writeStr(allocator, " + ");
                }
                try writer.writeStr(allocator, "(+a.");
                try writer.writeStr(allocator, comps[i]);
                try writer.writeStr(allocator, " * +b.");
                try writer.writeStr(allocator, comps[i]);
                try writer.writeByte(allocator, ')');
                i += 1;
            }
            try writer.writeLine(allocator, ";");
            try writer.writeLine(allocator, "}");
            try writer.writeNewline(allocator);
        },
        else => {},
    }
}

/// Computes exact WGSL representable `[min, max]` float bounds for safe float-to-integer casting.
/// Mirrors `naga::proc::min_max_float_representable_by`.
fn minMaxFloatRepresentableBy(src_scalar: Scalar, dst_scalar: Scalar): struct { min: Literal, max: Literal } {
    if (src_scalar.width == 2) {
        // f16: max finite is 65504.0
        return switch (dst_scalar.kind) {
            .Sint => .{ min: .F16(f16(-65504.0)), max: .F16(f16(65504.0)) },
            else => .{ min: .F16(f16(0.0)), max: .F16(f16(65504.0)) },
        };
    }
    if (src_scalar.width == 4) {
        // f32
        return switch (dst_scalar.kind) {
            .Sint => switch (dst_scalar.width) {
                4 => .{ min: .F32(-2147483648.0), max: .F32(2147483520.0) },
                8 => .{ min: .F32(-9223372036854775808.0), max: .F32(9223371487098961920.0) },
                else => .{ min: .F32(-2147483648.0), max: .F32(2147483520.0) },
            },
            else => switch (dst_scalar.width) {
                4 => .{ min: .F32(0.0), max: .F32(4294967040.0) },
                8 => .{ min: .F32(0.0), max: .F32(18446742974197923840.0) },
                else => .{ min: .F32(0.0), max: .F32(4294967040.0) },
            },
        };
    }
    // f64
    return switch (dst_scalar.kind) {
        .Sint => switch (dst_scalar.width) {
            4 => .{ min: .F64(-2147483648.0), max: .F64(2147483647.0) },
            8 => .{ min: .F64(-9223372036854775808.0), max: .F64(9223372036854774784.0) },
            else => .{ min: .F64(-2147483648.0), max: .F64(2147483647.0) },
        },
        else => switch (dst_scalar.width) {
            4 => .{ min: .F64(0.0), max: .F64(4294967295.0) },
            8 => .{ min: .F64(0.0), max: .F64(18446744073709549568.0) },
            else => .{ min: .F64(0.0), max: .F64(4294967295.0) },
        },
    };
}

/// Emits clamped float-to-integer conversion wrappers (`naga_f2i32`, `naga_f2u32`, `naga_f2i64`, `naga_f2u64`).
/// Mirrors `Writer::write_wrapped_cast`.
pub fn writeWrappedCast(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    expr: Handle(Expression),
    dst_scalar: Scalar,
): void! {
    const src_ty = fun_info.getExpressionType(expr).innerWith(&module.types);
    const vs = extractVecAndScalar(src_ty) ?? return;
    if (vs.scalar.kind != .Float || (dst_scalar.kind != .Sint && dst_scalar.kind != .Uint)) {
        return;
    }
    const inserted = try writer.wrapped_functions.insert(allocator, .Cast {
        src_scalar: vs.scalar,
        dst_scalar: dst_scalar,
        size: vs.size,
    });
    if (!inserted) {
        return;
    }

    const bounds = minMaxFloatRepresentableBy(vs.scalar, dst_scalar);
    const src_name = try formatNumericType(writer, allocator, vs.scalar, vs.size);
    defer { unsafe { allocator.free(src_name); } }
    const dst_name = try formatNumericType(writer, allocator, dst_scalar, vs.size);
    defer { unsafe { allocator.free(dst_name); } }

    const fun_name: string = if (dst_scalar.kind == .Sint)
        (if (dst_scalar.width == 8) F2I64_FUNCTION else F2I32_FUNCTION)
    else
        (if (dst_scalar.width == 8) F2U64_FUNCTION else F2U32_FUNCTION);

    try writer.writeStr(allocator, dst_name);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, fun_name);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, src_name);
    try writer.writeLine(allocator, " value) {");

    try writer.writeStr(allocator, INDENT);
    try writer.writeStr(allocator, "return static_cast<");
    try writer.writeStr(allocator, dst_name);
    try writer.writeStr(allocator, ">(");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::clamp(value, ");
    try writeLiteral(writer, allocator, bounds.min);
    try writer.writeStr(allocator, ", ");
    try writeLiteral(writer, allocator, bounds.max);
    try writer.writeLine(allocator, "));");
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Shared YUV -> linear RGB -> destination transfer function -> RGB return block for external textures.
/// Mirrors `Writer::write_convert_yuv_to_rgb_and_return`.
pub fn writeConvertYuvToRgbAndReturn(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    level: Level,
    y: string,
    uv: string,
    params: string,
): void! {
    const l2 = level.next();

    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, "float3 srcGammaRgb = (");
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".yuv_conversion_matrix * float4(");
    try writer.writeStr(allocator, y);
    try writer.writeStr(allocator, ", ");
    try writer.writeStr(allocator, uv);
    try writer.writeLine(allocator, ", 1.0)).rgb;");

    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, "float3 srcLinearRgb = ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::select(");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::pow((srcGammaRgb + ");
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".src_tf.a - 1.0) / ");
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".src_tf.a, ");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".src_tf.g),");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, "srcGammaRgb / ");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".src_tf.k,");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, "srcGammaRgb < ");
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".src_tf.k * ");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".src_tf.b);");

    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, "float3 dstLinearRgb = ");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".gamut_conversion_matrix * srcLinearRgb;");

    try writer.writeLevel(allocator, level);
    try writer.writeStr(allocator, "float3 dstGammaRgb = ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::select(");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".dst_tf.a * ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::pow(dstLinearRgb, 1.0 / ");
    try writer.writeStr(allocator, params);
    try writer.writeStr(allocator, ".dst_tf.g) - (");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".dst_tf.a - 1),");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".dst_tf.k * dstLinearRgb,");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, "dstLinearRgb < ");
    try writer.writeStr(allocator, params);
    try writer.writeLine(allocator, ".dst_tf.b);");

    try writer.writeLevel(allocator, level);
    try writer.writeLine(allocator, "return float4(dstGammaRgb, 1.0);");
}

/// Emits `nagaTextureLoadExternal` helper for `ImageClass.External` loads.
/// Mirrors `Writer::write_wrapped_image_load`.
pub fn writeWrappedImageLoad(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    image: Handle(Expression),
): void! {
    const img_ty = fun_info.getExpressionType(image).innerWith(&module.types);
    const is_external = switch (img_ty) {
        .Image { class: img_class } => img_class == .External,
        else => false,
    };
    if (!is_external) {
        return;
    }
    const inserted = try writer.wrapped_functions.insert(allocator, .ImageLoadExternal);
    if (!inserted) {
        return;
    }

    const l1 = Level.init(1);
    const l2 = l1.next();
    const l3 = l2.next();

    try writer.writeStr(allocator, "float4 ");
    try writer.writeStr(allocator, IMAGE_LOAD_EXTERNAL_FUNCTION);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, EXTERNAL_TEXTURE_WRAPPER_STRUCT);
    try writer.writeLine(allocator, " tex, uint2 coords) {");

    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "uint2 plane0_size = uint2(tex.plane0.get_width(), tex.plane0.get_height());");
    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, "uint2 cropped_size = ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::any(tex.params.size != 0) ? tex.params.size : plane0_size;");
    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, "coords = ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::min(coords, cropped_size - 1);");
    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, "uint2 plane0_coords = uint2(");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::round(tex.params.load_transform * float3(float2(coords), 1.0)));");
    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "if (tex.params.num_planes == 1u) {");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "return tex.plane0.read(plane0_coords);");
    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "} else {");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "uint2 plane1_size = uint2(tex.plane1.get_width(), tex.plane1.get_height());");
    try writer.writeLevel(allocator, l2);
    try writer.writeStr(allocator, "uint2 plane1_coords = uint2(");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::floor(float2(plane0_coords) * float2(plane1_size) / float2(plane0_size)));");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "float y = tex.plane0.read(plane0_coords).x;");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "float2 uv;");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "if (tex.params.num_planes == 2u) {");
    try writer.writeLevel(allocator, l3);
    try writer.writeLine(allocator, "uv = tex.plane1.read(plane1_coords).xy;");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "} else {");
    try writer.writeLevel(allocator, l3);
    try writer.writeLine(allocator, "uint2 plane2_size = uint2(tex.plane2.get_width(), tex.plane2.get_height());");
    try writer.writeLevel(allocator, l3);
    try writer.writeStr(allocator, "uint2 plane2_coords = uint2(");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::floor(float2(plane0_coords) * float2(plane2_size) / float2(plane0_size)));");
    try writer.writeLevel(allocator, l3);
    try writer.writeLine(allocator, "uv = float2(tex.plane1.read(plane1_coords).x, tex.plane2.read(plane2_coords).x);");
    try writer.writeLevel(allocator, l2);
    try writer.writeLine(allocator, "}");
    try writeConvertYuvToRgbAndReturn(writer, allocator, l2, "y", "uv", "tex.params");
    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "}");
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Emits `nagaTextureSampleBaseClampToEdge` helper for `ImageClass.External` or `clamp_to_edge` sampling.
/// Mirrors `Writer::write_wrapped_image_sample`.
pub fn writeWrappedImageSample(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    image: Handle(Expression),
    clamp_to_edge: bool,
): void! {
    const img_ty = fun_info.getExpressionType(image).innerWith(&module.types);
    const is_external = switch (img_ty) {
        .Image { class: img_class } => img_class == .External,
        else => false,
    };
    if (!is_external && !clamp_to_edge) {
        return;
    }
    const inserted = try writer.wrapped_functions.insert(allocator, .ImageSampleBaseClampToEdge);
    if (!inserted) {
        return;
    }

    const l1 = Level.init(1);
    const l2 = l1.next();
    const l3 = l2.next();

    if (is_external) {
        try writer.writeStr(allocator, "float4 ");
        try writer.writeStr(allocator, IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION);
        try writer.writeByte(allocator, '(');
        try writer.writeStr(allocator, EXTERNAL_TEXTURE_WRAPPER_STRUCT);
        try writer.writeStr(allocator, " tex, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::sampler samp, float2 coords) {");

        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "float2 plane0_size = float2(tex.plane0.get_width(), tex.plane0.get_height());");
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "coords = tex.params.sample_transform * float3(coords, 1.0);");
        try writer.writeLevel(allocator, l1);
        try writer.writeStr(allocator, "float2 bounds_min = tex.params.sample_transform * float3(0.0, 0.0, 1.0);");
        try writer.writeNewline(allocator);
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "float2 bounds_max = tex.params.sample_transform * float3(1.0, 1.0, 1.0);");
        try writer.writeLevel(allocator, l1);
        try writer.writeStr(allocator, "float2 bounds_min_clamped = ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::min(bounds_min, bounds_max);");
        try writer.writeLevel(allocator, l1);
        try writer.writeStr(allocator, "float2 bounds_max_clamped = ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::max(bounds_min, bounds_max);");
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "float2 plane0_half_texel = float2(0.5, 0.5) / plane0_size;");
        try writer.writeLevel(allocator, l1);
        try writer.writeStr(allocator, "float2 plane0_coords = ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::clamp(coords, bounds_min_clamped + plane0_half_texel, bounds_max_clamped - plane0_half_texel);");

        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "if (tex.params.num_planes == 1u) {");
        try writer.writeLevel(allocator, l2);
        try writer.writeStr(allocator, "return tex.plane0.sample(samp, plane0_coords, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::level(0.0));");
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "} else {");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "float2 plane1_size = float2(tex.plane1.get_width(), tex.plane1.get_height());");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "float2 plane1_half_texel = float2(0.5, 0.5) / plane1_size;");
        try writer.writeLevel(allocator, l2);
        try writer.writeStr(allocator, "float2 plane1_coords = ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::clamp(coords, bounds_min_clamped + plane1_half_texel, bounds_max_clamped - plane1_half_texel);");
        try writer.writeLevel(allocator, l2);
        try writer.writeStr(allocator, "float y = tex.plane0.sample(samp, plane0_coords, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::level(0.0)).x;");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "float2 uv;");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "if (tex.params.num_planes == 2u) {");
        try writer.writeLevel(allocator, l3);
        try writer.writeStr(allocator, "uv = tex.plane1.sample(samp, plane1_coords, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::level(0.0)).xy;");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "} else {");
        try writer.writeLevel(allocator, l3);
        try writer.writeLine(allocator, "float2 plane2_size = float2(tex.plane2.get_width(), tex.plane2.get_height());");
        try writer.writeLevel(allocator, l3);
        try writer.writeLine(allocator, "float2 plane2_half_texel = float2(0.5, 0.5) / plane2_size;");
        try writer.writeLevel(allocator, l3);
        try writer.writeStr(allocator, "float2 plane2_coords = ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::clamp(coords, bounds_min_clamped + plane2_half_texel, bounds_max_clamped - plane2_half_texel);");
        try writer.writeLevel(allocator, l3);
        try writer.writeStr(allocator, "uv = float2(tex.plane1.sample(samp, plane1_coords, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::level(0.0)).x, tex.plane2.sample(samp, plane2_coords, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::level(0.0)).x);");
        try writer.writeLevel(allocator, l2);
        try writer.writeLine(allocator, "}");
        try writeConvertYuvToRgbAndReturn(writer, allocator, l2, "y", "uv", "tex.params");
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "}");
        try writer.writeLine(allocator, "}");
        try writer.writeNewline(allocator);
    } else {
        // Standard 2D textureSampleBaseClampToEdge
        try writer.writeStr(allocator, "float4 ");
        try writer.writeStr(allocator, IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION);
        try writer.writeStr(allocator, "(");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::texture2d<float, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::access::sample> tex, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::sampler samp, float2 coords) {");
        try writer.writeLevel(allocator, l1);
        try writer.writeLine(allocator, "float2 half_texel = float2(0.5, 0.5) / float2(tex.get_width(), tex.get_height());");
        try writer.writeLevel(allocator, l1);
        try writer.writeStr(allocator, "return tex.sample(samp, ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeStr(allocator, "::clamp(coords, half_texel, 1.0 - half_texel), ");
        try writer.writeStr(allocator, MSL_NAMESPACE);
        try writer.writeLine(allocator, "::level(0.0));");
        try writer.writeLine(allocator, "}");
        try writer.writeNewline(allocator);
    }
}

/// Emits `nagaTextureDimensionsExternal` helper for `ImageClass.External` size queries.
/// Mirrors `Writer::write_wrapped_image_query`.
pub fn writeWrappedImageQuery(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    fun_info: *const FunctionInfo,
    image: Handle(Expression),
    query: ImageQuery,
): void! {
    if (query != .Size) {
        return;
    }
    const img_ty = fun_info.getExpressionType(image).innerWith(&module.types);
    const is_external = switch (img_ty) {
        .Image { class: img_class } => img_class == .External,
        else => false,
    };
    if (!is_external) {
        return;
    }
    const inserted = try writer.wrapped_functions.insert(allocator, .ImageQueryExternal);
    if (!inserted) {
        return;
    }

    const l1 = Level.init(1);
    try writer.writeStr(allocator, "uint2 ");
    try writer.writeStr(allocator, IMAGE_SIZE_EXTERNAL_FUNCTION);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, EXTERNAL_TEXTURE_WRAPPER_STRUCT);
    try writer.writeLine(allocator, " tex) {");
    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, "if (");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::any(tex.params.size != uint2(0u))) {");
    try writer.writeLevel(allocator, l1.next());
    try writer.writeLine(allocator, "return tex.params.size;");
    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "} else {");
    try writer.writeLevel(allocator, l1.next());
    try writer.writeLine(allocator, "return uint2(tex.plane0.get_width(), tex.plane0.get_height());");
    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "}");
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Emits `NagaCooperativeLoad` helper for Metal simdgroup_matrix loads.
/// Mirrors `Writer::write_wrapped_cooperative_load`.
pub fn writeWrappedCooperativeLoad(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    columns: CooperativeSize,
    rows: CooperativeSize,
    scalar: Scalar,
    role: CooperativeRole,
): void! {
    const inserted = try writer.wrapped_functions.insert(allocator, .CooperativeLoad {
        columns: columns,
        rows: rows,
        scalar: scalar,
        role: role,
    });
    if (!inserted) {
        return;
    }

    const sc_name = scalarToMslName(scalar);
    const l1 = Level.init(1);

    try writer.writeLine(allocator, "template <typename Ptr>");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, COOPERATIVE_LOAD_FUNCTION);
    try writer.writeLine(allocator, "(Ptr src, uint elements_per_row, bool matrix_origin_transposed) {");

    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeLine(allocator, " res;");

    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::simdgroup_load(res, src, elements_per_row, ulong2(0), matrix_origin_transposed);");

    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "return res;");
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Emits `NagaCooperativeMultiplyAdd` helper for Metal simdgroup_multiply_accumulate.
/// Mirrors `Writer::write_wrapped_cooperative_multiply_add`.
pub fn writeWrappedCooperativeMultiplyAdd(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    columns: CooperativeSize,
    rows: CooperativeSize,
    scalar: Scalar,
    role: CooperativeRole,
): void! {
    const inserted = try writer.wrapped_functions.insert(allocator, .CooperativeMultiplyAdd {
        columns: columns,
        rows: rows,
        scalar: scalar,
        role: role,
    });
    if (!inserted) {
        return;
    }

    const sc_name = scalarToMslName(scalar);
    const l1 = Level.init(1);

    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, COOPERATIVE_MULTIPLY_ADD_FUNCTION);
    try writer.writeByte(allocator, '(');
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeStr(allocator, " a, ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeStr(allocator, " b, ");
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeLine(allocator, " c) {");

    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeStr(allocator, "::simdgroup_");
    try writer.writeStr(allocator, sc_name);
    try writer.writeU32(allocator, columns.asU32());
    try writer.writeByte(allocator, 'x');
    try writer.writeU32(allocator, rows.asU32());
    try writer.writeLine(allocator, " res;");

    try writer.writeLevel(allocator, l1);
    try writer.writeStr(allocator, MSL_NAMESPACE);
    try writer.writeLine(allocator, "::simdgroup_multiply_accumulate(res, a, b, c);");

    try writer.writeLevel(allocator, l1);
    try writer.writeLine(allocator, "return res;");
    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Returns the helper function name for unpacking a vertex pulling attribute of `format`.
pub fn vertexFormatUnpackFnName(format: VertexFormat): string {
    return switch (format) {
        .Uint8 => "naga_unpack_uint8",
        .Uint8x2 => "naga_unpack_uint8x2",
        .Uint8x4 => "naga_unpack_uint8x4",
        .Sint8 => "naga_unpack_sint8",
        .Sint8x2 => "naga_unpack_sint8x2",
        .Sint8x4 => "naga_unpack_sint8x4",
        .Unorm8 => "naga_unpack_unorm8",
        .Unorm8x2 => "naga_unpack_unorm8x2",
        .Unorm8x4 => "naga_unpack_unorm8x4",
        .Snorm8 => "naga_unpack_snorm8",
        .Snorm8x2 => "naga_unpack_snorm8x2",
        .Snorm8x4 => "naga_unpack_snorm8x4",
        .Uint16 => "naga_unpack_uint16",
        .Uint16x2 => "naga_unpack_uint16x2",
        .Uint16x4 => "naga_unpack_uint16x4",
        .Sint16 => "naga_unpack_sint16",
        .Sint16x2 => "naga_unpack_sint16x2",
        .Sint16x4 => "naga_unpack_sint16x4",
        .Unorm16 => "naga_unpack_unorm16",
        .Unorm16x2 => "naga_unpack_unorm16x2",
        .Unorm16x4 => "naga_unpack_unorm16x4",
        .Snorm16 => "naga_unpack_snorm16",
        .Snorm16x2 => "naga_unpack_snorm16x2",
        .Snorm16x4 => "naga_unpack_snorm16x4",
        .Float16 => "naga_unpack_float16",
        .Float16x2 => "naga_unpack_float16x2",
        .Float16x4 => "naga_unpack_float16x4",
        .Float32 => "naga_unpack_float32",
        .Float32x2 => "naga_unpack_float32x2",
        .Float32x3 => "naga_unpack_float32x3",
        .Float32x4 => "naga_unpack_float32x4",
        .Uint32 => "naga_unpack_uint32",
        .Uint32x2 => "naga_unpack_uint32x2",
        .Uint32x3 => "naga_unpack_uint32x3",
        .Uint32x4 => "naga_unpack_uint32x4",
        .Sint32 => "naga_unpack_sint32",
        .Sint32x2 => "naga_unpack_sint32x2",
        .Sint32x3 => "naga_unpack_sint32x3",
        .Sint32x4 => "naga_unpack_sint32x4",
        .Float64 => "naga_unpack_float64",
        .Float64x2 => "naga_unpack_float64x2",
        .Float64x3 => "naga_unpack_float64x3",
        .Float64x4 => "naga_unpack_float64x4",
        .Unorm10_10_10_2 => "naga_unpack_unorm10_10_10_2",
        .Unorm8x4Bgra => "naga_unpack_unorm8x4_bgra",
    };
}

/// Emits a vertex pulling attribute unpacking helper function for `format`.
/// Mirrors `Writer::write_unpacking_function`.
pub fn writeUnpackingFunction(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    format: VertexFormat,
    target_scalar: Scalar,
    target_components: u8,
): void! {
    const inserted = try writer.wrapped_functions.insert(allocator, .UnpackVertexFormat {
        format: format,
        target_scalar: target_scalar,
        target_components: target_components,
    });
    if (!inserted) {
        return;
    }

    const fn_name = vertexFormatUnpackFnName(format);
    const l1 = Level.init(1);
    const ret_ty: string = switch (format) {
        .Uint8 | .Uint16 | .Uint32 => "uint",
        .Uint8x2 | .Uint16x2 | .Uint32x2 => "metal::uint2",
        .Uint32x3 => "metal::uint3",
        .Uint8x4 | .Uint16x4 | .Uint32x4 => "metal::uint4",
        .Sint8 | .Sint16 | .Sint32 => "int",
        .Sint8x2 | .Sint16x2 | .Sint32x2 => "metal::int2",
        .Sint32x3 => "metal::int3",
        .Sint8x4 | .Sint16x4 | .Sint32x4 => "metal::int4",
        .Unorm8 | .Snorm8 | .Unorm16 | .Snorm16 | .Float16 | .Float32 | .Float64 => "float",
        .Unorm8x2 | .Snorm8x2 | .Unorm16x2 | .Snorm16x2 | .Float16x2 | .Float32x2 | .Float64x2 => "metal::float2",
        .Float32x3 | .Float64x3 => "metal::float3",
        .Unorm8x4 | .Snorm8x4 | .Unorm16x4 | .Snorm16x4 | .Float16x4 | .Float32x4 | .Float64x4 | .Unorm10_10_10_2 | .Unorm8x4Bgra => "metal::float4",
    };

    try writer.writeStr(allocator, ret_ty);
    try writer.writeByte(allocator, ' ');
    try writer.writeStr(allocator, fn_name);
    try writer.writeLine(allocator, "(const device uchar* buf) {");

    try writer.writeLevel(allocator, l1);
    switch (format) {
        .Uint8 => try writer.writeLine(allocator, "return uint(buf[0]);"),
        .Uint8x2 => try writer.writeLine(allocator, "return metal::uint2(buf[0], buf[1]);"),
        .Uint8x4 => try writer.writeLine(allocator, "return metal::uint4(buf[0], buf[1], buf[2], buf[3]);"),
        .Sint8 => try writer.writeLine(allocator, "return int(as_type<char>(buf[0]));"),
        .Sint8x2 => try writer.writeLine(allocator, "return metal::int2(as_type<char>(buf[0]), as_type<char>(buf[1]));"),
        .Sint8x4 => try writer.writeLine(allocator, "return metal::int4(as_type<char>(buf[0]), as_type<char>(buf[1]), as_type<char>(buf[2]), as_type<char>(buf[3]));"),
        .Unorm8 => try writer.writeLine(allocator, "return float(buf[0]) / 255.0;"),
        .Unorm8x2 => try writer.writeLine(allocator, "return metal::float2(buf[0], buf[1]) / 255.0;"),
        .Unorm8x4 => try writer.writeLine(allocator, "return metal::float4(buf[0], buf[1], buf[2], buf[3]) / 255.0;"),
        .Unorm8x4Bgra => try writer.writeLine(allocator, "return metal::float4(buf[2], buf[1], buf[0], buf[3]) / 255.0;"),
        .Snorm8 => try writer.writeLine(allocator, "return metal::max(float(as_type<char>(buf[0])) / 127.0, -1.0);"),
        .Snorm8x2 => try writer.writeLine(allocator, "return metal::max(metal::float2(as_type<char>(buf[0]), as_type<char>(buf[1])) / 127.0, -1.0);"),
        .Snorm8x4 => try writer.writeLine(allocator, "return metal::max(metal::float4(as_type<char>(buf[0]), as_type<char>(buf[1]), as_type<char>(buf[2]), as_type<char>(buf[3])) / 127.0, -1.0);"),
        .Uint16 => try writer.writeLine(allocator, "return uint(as_type<ushort>(*(const device metal::packed_uchar2*)(buf)));"),
        .Uint16x2 => try writer.writeLine(allocator, "return metal::uint2(as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf)));"),
        .Uint16x4 => try writer.writeLine(allocator, "return metal::uint4(as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf)), as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf + 4)));"),
        .Sint16 => try writer.writeLine(allocator, "return int(as_type<short>(*(const device metal::packed_uchar2*)(buf)));"),
        .Sint16x2 => try writer.writeLine(allocator, "return metal::int2(as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf)));"),
        .Sint16x4 => try writer.writeLine(allocator, "return metal::int4(as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf)), as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf + 4)));"),
        .Unorm16 => try writer.writeLine(allocator, "return float(as_type<ushort>(*(const device metal::packed_uchar2*)(buf))) / 65535.0;"),
        .Unorm16x2 => try writer.writeLine(allocator, "return metal::float2(as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf))) / 65535.0;"),
        .Unorm16x4 => try writer.writeLine(allocator, "return metal::float4(metal::float2(as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf))), metal::float2(as_type<metal::ushort2>(*(const device metal::packed_uchar4*)(buf + 4)))) / 65535.0;"),
        .Snorm16 => try writer.writeLine(allocator, "return metal::max(float(as_type<short>(*(const device metal::packed_uchar2*)(buf))) / 32767.0, -1.0);"),
        .Snorm16x2 => try writer.writeLine(allocator, "return metal::max(metal::float2(as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf))) / 32767.0, -1.0);"),
        .Snorm16x4 => try writer.writeLine(allocator, "return metal::max(metal::float4(metal::float2(as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf))), metal::float2(as_type<metal::short2>(*(const device metal::packed_uchar4*)(buf + 4)))) / 32767.0, -1.0);"),
        .Float16 => try writer.writeLine(allocator, "return float(as_type<half>(*(const device metal::packed_uchar2*)(buf)));"),
        .Float16x2 => try writer.writeLine(allocator, "return metal::float2(as_type<metal::half2>(*(const device metal::packed_uchar4*)(buf)));"),
        .Float16x4 => try writer.writeLine(allocator, "return metal::float4(metal::float2(as_type<metal::half2>(*(const device metal::packed_uchar4*)(buf))), metal::float2(as_type<metal::half2>(*(const device metal::packed_uchar4*)(buf + 4))));"),
        .Float32 => try writer.writeLine(allocator, "return as_type<float>(*(const device metal::packed_uchar4*)(buf));"),
        .Float32x2 => try writer.writeLine(allocator, "return metal::float2(as_type<float>(*(const device metal::packed_uchar4*)(buf)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 4)));"),
        .Float32x3 => try writer.writeLine(allocator, "return metal::float3(as_type<float>(*(const device metal::packed_uchar4*)(buf)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 8)));"),
        .Float32x4 => try writer.writeLine(allocator, "return metal::float4(as_type<float>(*(const device metal::packed_uchar4*)(buf)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 8)), as_type<float>(*(const device metal::packed_uchar4*)(buf + 12)));"),
        .Uint32 => try writer.writeLine(allocator, "return as_type<uint>(*(const device metal::packed_uchar4*)(buf));"),
        .Uint32x2 => try writer.writeLine(allocator, "return metal::uint2(as_type<uint>(*(const device metal::packed_uchar4*)(buf)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 4)));"),
        .Uint32x3 => try writer.writeLine(allocator, "return metal::uint3(as_type<uint>(*(const device metal::packed_uchar4*)(buf)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 8)));"),
        .Uint32x4 => try writer.writeLine(allocator, "return metal::uint4(as_type<uint>(*(const device metal::packed_uchar4*)(buf)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 8)), as_type<uint>(*(const device metal::packed_uchar4*)(buf + 12)));"),
        .Sint32 => try writer.writeLine(allocator, "return as_type<int>(*(const device metal::packed_uchar4*)(buf));"),
        .Sint32x2 => try writer.writeLine(allocator, "return metal::int2(as_type<int>(*(const device metal::packed_uchar4*)(buf)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 4)));"),
        .Sint32x3 => try writer.writeLine(allocator, "return metal::int3(as_type<int>(*(const device metal::packed_uchar4*)(buf)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 8)));"),
        .Sint32x4 => try writer.writeLine(allocator, "return metal::int4(as_type<int>(*(const device metal::packed_uchar4*)(buf)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 4)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 8)), as_type<int>(*(const device metal::packed_uchar4*)(buf + 12)));"),
        .Unorm10_10_10_2 => {
            try writer.writeLine(allocator, "uint raw = as_type<uint>(*(const device metal::packed_uchar4*)(buf));");
            try writer.writeLevel(allocator, l1);
            try writer.writeLine(allocator, "return metal::float4(float(raw & 0x3FFu) / 1023.0, float((raw >> 10u) & 0x3FFu) / 1023.0, float((raw >> 20u) & 0x3FFu) / 1023.0, float((raw >> 30u) & 0x3u) / 3.0);");
        },
        .Float64 | .Float64x2 | .Float64x3 | .Float64x4 => {
            try writer.writeLine(allocator, "return {};");
        },
    }

    try writer.writeLine(allocator, "}");
    try writer.writeNewline(allocator);
}

/// Scans all expressions in `func` and emits any needed polyfill/wrapper functions.
/// Mirrors `Writer::write_wrapped_functions`.
pub fn writeWrappedFunctions(
    writer: *MslWriterCore,
    allocator: std.mem.Allocator,
    module: *const Module,
    func: *const Function,
    fun_info: *const FunctionInfo,
    options: *const Options,
): void! {
    let idx: usize = 0;
    while (idx < func.expressions.len()) {
        const handle = Handle(Expression).fromUsize(idx);
        const expr = func.expressions.get(handle);
        switch (expr) {
            .Unary { op, expr: operand } => {
                try writeWrappedUnaryOp(writer, allocator, module, fun_info, op, operand);
            },
            .Binary { op, left, right } => {
                try writeWrappedBinaryOp(
                    writer,
                    allocator,
                    module,
                    fun_info,
                    handle,
                    op,
                    left,
                    right,
                    options.emit_int_div_checks,
                );
            },
            .Math { fun, arg } => {
                try writeWrappedMathFunction(writer, allocator, module, fun_info, fun, arg);
            },
            .As { expr: src_expr, target } => {
                try writeWrappedCast(writer, allocator, module, fun_info, src_expr, target);
            },
            .RayQueryGetIntersection { committed } => {
                try writeRqGetIntersectionFunction(writer, allocator, module, committed, options);
            },
            .ImageLoad { image } => {
                try writeWrappedImageLoad(writer, allocator, module, fun_info, image);
            },
            .ImageSample { image, clamp_to_edge } => {
                try writeWrappedImageSample(writer, allocator, module, fun_info, image, clamp_to_edge);
            },
            .ImageQuery { image, query } => {
                try writeWrappedImageQuery(writer, allocator, module, fun_info, image, query);
            },
            .CooperativeLoad { columns, rows, role } => {
                const res_ty = fun_info.getExpressionType(handle).innerWith(&module.types);
                const scalar = res_ty.scalar() ?? Scalar.F32;
                try writeWrappedCooperativeLoad(writer, allocator, columns, rows, scalar, role);
            },
            .CooperativeMultiplyAdd { a } => {
                const a_ty = fun_info.getExpressionType(a).innerWith(&module.types);
                switch (a_ty) {
                    .CooperativeMatrix { columns, rows, scalar, role } => {
                        try writeWrappedCooperativeMultiplyAdd(writer, allocator, columns, rows, scalar, role);
                    },
                    else => {},
                }
            },
            else => {},
        }
        idx += 1;
    }
}

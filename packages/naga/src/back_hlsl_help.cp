// HLSL Backend wrapped helper function generators:
// Construct, ZeroValue, ArrayLength, ImageLoad, ImageSample, ImageQuery,
// ExternalTexture YUV-to-RGB, Modf, Frexp, ExtractBits, InsertBits, IntDiv, IntMod,
// Abs, Neg, F2I/F2U, Bitcast, Pack/Unpack, Matrix Inverse, and Sampler Heaps.
// Ported from `naga-31.0.1/src/back/hlsl/help.rs`.

const std = @import("std");
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StorageAccess,
} from "./ir_types.cp";
import {
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    ImageQuery,
} from "./ir_expr.cp";
import {
    Module,
    PredeclaredType,
} from "./ir_stmt.cp";
import { NameMap, NameKey } from "./proc_namer.cp";
import { INDENT } from "./back_common.cp";
import {
    ShaderModel,
    BindTarget,
    Options,
    Wrapped,
    WrappedType,
    WrappedZeroValue,
    WrappedArrayLength,
    WrappedImageSample,
    WrappedImageQuery,
    WrappedImageQueryKind,
    WrappedImageLoad,
    WrappedConstructor,
    WrappedMathFunction,
    WrappedUnaryOp,
    WrappedBinaryOp,
    WrappedCast,
    WrappedBitcast,
    SamplerIndexBufferKey,
    SAMPLER_HEAP_VAR,
    COMPARISON_SAMPLER_HEAP_VAR,
    EXTERNAL_TEXTURE_PARAMS_TYPE,
} from "./back_hlsl_types.cp";
import {
    scalarToHlslStr,
    scalarToHlslZeroLiteral,
    scalarKindToHlslCast,
    vectorSizeToHlslStr,
    vectorSizeU32,
    imageDimensionToHlslStr,
    imageSampledKindToHlslStr,
    storageFormatToHlslStr,
    writeHlslImageType,
    writeHlslTypeId,
    writeHlslRegisterBinding,
    writeHlslScalarOrVector,
    writeHlslMatrixType,
    typeInnerIsMatCx2,
} from "./back_hlsl_conv.cp";

// ============================================================================
// Helper: Inline HLSL Type Name Writer (used inside helper signatures)
// ============================================================================

/// Writes the HLSL type name for `ty` (prefix part before variable name; array sizes go after).
pub fn writeHlslTypePrefix(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Scalar => |sc| {
            try out.appendSlice(allocator, try scalarToHlslStr(sc));
        },
        .Vector { size, scalar } => {
            try writeHlslScalarOrVector(allocator, out, scalar, size);
        },
        .Matrix { columns, rows, scalar } => {
            try writeHlslMatrixType(allocator, out, columns, rows, scalar, false);
        },
        .Atomic => |sc| {
            try out.appendSlice(allocator, try scalarToHlslStr(sc));
        },
        .Array { base } => {
            try writeHlslTypePrefix(allocator, out, base, module, names);
        },
        .Struct => {
            const sname = names.get(.Type(ty)) ?? "Struct";
            try out.appendSlice(allocator, sname);
        },
        .Image { dim, arrayed, class: img_class } => {
            try writeHlslImageType(allocator, out, dim, arrayed, img_class);
        },
        .Sampler { comparison } => {
            try out.appendSlice(allocator, if (comparison) "SamplerComparisonState" else "SamplerState");
        },
        .AccelerationStructure => {
            try out.appendSlice(allocator, "RaytracingAccelerationStructure");
        },
        .RayQuery => {
            try out.appendSlice(allocator, "RayQuery<RAY_FLAG_NONE>");
        },
        else => {
            try out.appendSlice(allocator, "uint");
        },
    }
}

/// Writes the trailing array dimensions (`[N][M]`) for `ty` after an identifier.
pub fn writeHlslTypeArraySuffix(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    module: *const Module,
): void! {
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Array { base, size } => {
            switch (size) {
                .Constant => |n| {
                    let buf: [32]u8 = [0; 32];
                    const s = std.fmt.bufPrint(&buf, "[{d}]", [n]) catch "[1]";
                    try out.appendSlice(allocator, s);
                },
                else => {
                    try out.appendSlice(allocator, "[1]");
                },
            }
            try writeHlslTypeArraySuffix(allocator, out, base, module);
        },
        else => {},
    }
}

/// Writes a typedef name for array types when needed as HLSL function return types:
/// `typedef <elem> ret_<type_id>[N];`
pub fn writeHlslArrayReturnTypedef(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    try out.appendSlice(allocator, "typedef ");
    try writeHlslTypePrefix(allocator, out, ty, module, names);
    try out.appendSlice(allocator, " ret_");
    try writeHlslTypeId(allocator, out, ty, module, names);
    try writeHlslTypeArraySuffix(allocator, out, ty, module);
    try out.appendSlice(allocator, ";\n");
}

// ============================================================================
// WrappedArrayLength
// ============================================================================

/// Writes the name of the `NagaBufferLength*` helper function.
pub fn writeWrappedArrayLengthFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedArrayLength,
): void! {
    try out.appendSlice(allocator, if (key.writable) "NagaBufferLengthRW" else "NagaBufferLength");
}

/// Emits the `NagaBufferLength` or `NagaBufferLengthRW` helper function if not already emitted.
pub fn writeWrappedArrayLengthFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedArrayLength,
): void! {
    if (!(try wrapped.insert(allocator, .ArrayLength(key)))) {
        return;
    }
    const buf_ty = if (key.writable) "RWByteAddressBuffer" else "ByteAddressBuffer";
    try out.appendSlice(allocator, "uint ");
    try writeWrappedArrayLengthFunctionName(allocator, out, key);
    try out.appendSlice(allocator, "(");
    try out.appendSlice(allocator, buf_ty);
    try out.appendSlice(allocator, " buffer)\n{\n");
    try out.appendSlice(allocator, INDENT);
    try out.appendSlice(allocator, "uint ret;\n");
    try out.appendSlice(allocator, INDENT);
    try out.appendSlice(allocator, "buffer.GetDimensions(ret);\n");
    try out.appendSlice(allocator, INDENT);
    try out.appendSlice(allocator, "return ret;\n");
    try out.appendSlice(allocator, "}\n\n");
}

// ============================================================================
// WrappedZeroValue
// ============================================================================

/// Writes the name of the `ZeroValue<type_id>` helper function.
pub fn writeWrappedZeroValueFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    try out.appendSlice(allocator, "ZeroValue");
    try writeHlslTypeId(allocator, out, ty, module, names);
}

/// Emits the `ZeroValue<type_id>()` helper function for composite/array/struct types.
pub fn writeWrappedZeroValueFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedZeroValue{ ty: ty };
    if (!(try wrapped.insert(allocator, .ZeroValue(key)))) {
        return;
    }
    const inner = module.types.get(ty).inner;
    const is_array = switch (inner) {
        .Array => true,
        else => false,
    };
    if (is_array) {
        try writeHlslArrayReturnTypedef(allocator, out, ty, module, names);
        try out.appendSlice(allocator, "ret_");
        try writeHlslTypeId(allocator, out, ty, module, names);
    } else {
        try writeHlslTypePrefix(allocator, out, ty, module, names);
    }
    try out.append(allocator, ' ');
    try writeWrappedZeroValueFunctionName(allocator, out, ty, module, names);
    try out.appendSlice(allocator, "()\n{\n");
    try out.appendSlice(allocator, INDENT);
    try out.appendSlice(allocator, "return (");
    if (is_array) {
        try out.appendSlice(allocator, "ret_");
        try writeHlslTypeId(allocator, out, ty, module, names);
    } else {
        try writeHlslTypePrefix(allocator, out, ty, module, names);
    }
    try out.appendSlice(allocator, ")0;\n}\n\n");
}

// ============================================================================
// WrappedConstructor
// ============================================================================

/// Writes the name of the `Construct<type_id>` helper function.
pub fn writeWrappedConstructorFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    try out.appendSlice(allocator, "Construct");
    try writeHlslTypeId(allocator, out, ty, module, names);
}

/// Emits a `Construct<type_id>(arg0, arg1, ...)` helper function for structs, arrays, or matrices.
pub fn writeWrappedConstructorFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    ty: Handle(Type),
    module: *const Module,
    names: *const NameMap,
): void! {
    const key = WrappedConstructor{ ty: ty };
    if (!(try wrapped.insert(allocator, .Constructor(key)))) {
        return;
    }
    const inner = module.types.get(ty).inner;
    switch (inner) {
        .Struct { members } => {
            const sname = names.get(.Type(ty)) ?? "Struct";
            try out.appendSlice(allocator, sname);
            try out.append(allocator, ' ');
            try writeWrappedConstructorFunctionName(allocator, out, ty, module, names);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < members.len) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                const m = members[i];
                try writeHlslTypePrefix(allocator, out, m.ty, module, names);
                let abuf: [32]u8 = [0; 32];
                const arg_s = std.fmt.bufPrint(&abuf, " arg{d}", [i]) catch " arg0";
                try out.appendSlice(allocator, arg_s);
                try writeHlslTypeArraySuffix(allocator, out, m.ty, module);
                i += 1;
            }
            try out.appendSlice(allocator, ")\n{\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, sname);
            try out.appendSlice(allocator, " ret = (");
            try out.appendSlice(allocator, sname);
            try out.appendSlice(allocator, ")0;\n");

            i = 0;
            while (i < members.len) {
                const m = members[i];
                const mname = names.get(.StructMember { ty: ty, member: u32(i) }) ?? "member";
                const m_inner = module.types.get(m.ty).inner;
                if (typeInnerIsMatCx2(m_inner)) {
                    const cols: u32 = switch (m_inner) {
                        .Matrix { columns } => vectorSizeU32(columns),
                        else => 2,
                    };
                    let c: u32 = 0;
                    while (c < cols) {
                        try out.appendSlice(allocator, INDENT);
                        let lbuf: [64]u8 = [0; 64];
                        const s = std.fmt.bufPrint(&lbuf, "ret.{s}_{d} = arg{d}[{d}];\n", [mname, c, i, c]) catch "";
                        try out.appendSlice(allocator, s);
                        c += 1;
                    }
                } else {
                    try out.appendSlice(allocator, INDENT);
                    let lbuf: [64]u8 = [0; 64];
                    const s = std.fmt.bufPrint(&lbuf, "ret.{s} = arg{d};\n", [mname, i]) catch "";
                    try out.appendSlice(allocator, s);
                }
                i += 1;
            }
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, "return ret;\n}\n\n");
        },
        .Array { base, size } => {
            const count: u32 = switch (size) {
                .Constant => |n| n,
                else => 1,
            };
            try writeHlslArrayReturnTypedef(allocator, out, ty, module, names);
            try out.appendSlice(allocator, "ret_");
            try writeHlslTypeId(allocator, out, ty, module, names);
            try out.append(allocator, ' ');
            try writeWrappedConstructorFunctionName(allocator, out, ty, module, names);
            try out.append(allocator, '(');
            let i: u32 = 0;
            while (i < count) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeHlslTypePrefix(allocator, out, base, module, names);
                let abuf: [32]u8 = [0; 32];
                const arg_s = std.fmt.bufPrint(&abuf, " arg{d}", [i]) catch " arg0";
                try out.appendSlice(allocator, arg_s);
                try writeHlslTypeArraySuffix(allocator, out, base, module);
                i += 1;
            }
            try out.appendSlice(allocator, ")\n{\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, "ret_");
            try writeHlslTypeId(allocator, out, ty, module, names);
            try out.appendSlice(allocator, " ret = { ");
            i = 0;
            while (i < count) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                let abuf: [32]u8 = [0; 32];
                const arg_s = std.fmt.bufPrint(&abuf, "arg{d}", [i]) catch "arg0";
                try out.appendSlice(allocator, arg_s);
                i += 1;
            }
            try out.appendSlice(allocator, " };\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, "return ret;\n}\n\n");
        },
        .Matrix { columns, rows, scalar } => {
            try writeHlslMatrixType(allocator, out, columns, rows, scalar, false);
            try out.append(allocator, ' ');
            try writeWrappedConstructorFunctionName(allocator, out, ty, module, names);
            try out.append(allocator, '(');
            const cols = vectorSizeU32(columns);
            let i: u32 = 0;
            while (i < cols) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeHlslScalarOrVector(allocator, out, scalar, rows);
                let abuf: [32]u8 = [0; 32];
                const arg_s = std.fmt.bufPrint(&abuf, " arg{d}", [i]) catch " arg0";
                try out.appendSlice(allocator, arg_s);
                i += 1;
            }
            try out.appendSlice(allocator, ")\n{\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, "return ");
            try writeHlslMatrixType(allocator, out, columns, rows, scalar, false);
            try out.append(allocator, '(');
            i = 0;
            while (i < cols) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                let abuf: [32]u8 = [0; 32];
                const arg_s = std.fmt.bufPrint(&abuf, "arg{d}", [i]) catch "arg0";
                try out.appendSlice(allocator, arg_s);
                i += 1;
            }
            try out.appendSlice(allocator, ");\n}\n\n");
        },
        else => {},
    }
}

// ============================================================================
// External Texture Parameters Struct & YUV-to-RGB Helper
// ============================================================================

/// Emits the `NagaExternalTextureParams` struct definition once per shader module.
pub fn writeExternalTextureParamsStruct(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
): void! {
    if (!(try wrapped.insert(allocator, .ExternalTextureParams))) {
        return;
    }
    try out.appendSlice(allocator, "struct ");
    try out.appendSlice(allocator, EXTERNAL_TEXTURE_PARAMS_TYPE);
    try out.appendSlice(allocator, " {\n");
    try out.appendSlice(allocator, "    row_major float4x4 yuv_conversion_matrix;\n");
    try out.appendSlice(allocator, "    row_major float3x3 gamut_conversion_matrix;\n");
    try out.appendSlice(allocator, "    float src_tf_g;\n");
    try out.appendSlice(allocator, "    float src_tf_a;\n");
    try out.appendSlice(allocator, "    float src_tf_b;\n");
    try out.appendSlice(allocator, "    float src_tf_c;\n");
    try out.appendSlice(allocator, "    float src_tf_d;\n");
    try out.appendSlice(allocator, "    float src_tf_e;\n");
    try out.appendSlice(allocator, "    float src_tf_f;\n");
    try out.appendSlice(allocator, "    float dst_tf_g;\n");
    try out.appendSlice(allocator, "    float dst_tf_a;\n");
    try out.appendSlice(allocator, "    float dst_tf_b;\n");
    try out.appendSlice(allocator, "    float dst_tf_c;\n");
    try out.appendSlice(allocator, "    float dst_tf_d;\n");
    try out.appendSlice(allocator, "    float dst_tf_e;\n");
    try out.appendSlice(allocator, "    float dst_tf_f;\n");
    try out.appendSlice(allocator, "    row_major float3x2 sample_transform;\n");
    try out.appendSlice(allocator, "    row_major float3x2 load_transform;\n");
    try out.appendSlice(allocator, "    uint2 size;\n");
    try out.appendSlice(allocator, "    uint num_planes;\n");
    try out.appendSlice(allocator, "};\n\n");
}

/// Emits the shared YUV-to-RGB conversion and transfer-function body for external textures.
fn writeConvertYuvToRgbAndReturn(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
): void! {
    try out.appendSlice(allocator, "    float3 rgb = mul(float4(y, cb, cr, 1.0), params.yuv_conversion_matrix).rgb;\n");
    try out.appendSlice(allocator, "    float3 abs_rgb = abs(rgb);\n");
    try out.appendSlice(allocator, "    float3 lin = select(abs_rgb < params.src_tf_d, params.src_tf_c * abs_rgb + params.src_tf_f, pow(params.src_tf_a * abs_rgb + params.src_tf_b, params.src_tf_g) + params.src_tf_e);\n");
    try out.appendSlice(allocator, "    lin = sign(rgb) * lin;\n");
    try out.appendSlice(allocator, "    float3 dst_lin = mul(lin, params.gamut_conversion_matrix);\n");
    try out.appendSlice(allocator, "    float3 abs_dst = abs(dst_lin);\n");
    try out.appendSlice(allocator, "    float3 out_rgb = select(abs_dst < params.dst_tf_d, params.dst_tf_c * abs_dst + params.dst_tf_f, pow(params.dst_tf_a * abs_dst + params.dst_tf_b, params.dst_tf_g) + params.dst_tf_e);\n");
    try out.appendSlice(allocator, "    return float4(sign(dst_lin) * out_rgb, alpha);\n");
}

// ============================================================================
// WrappedImageLoad / WrappedImageSample / WrappedImageQuery
// ============================================================================

/// Writes the name of a `NagaTextureLoad*` helper function.
pub fn writeWrappedImageLoadFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedImageLoad,
): void! {
    try out.appendSlice(allocator, "NagaTextureLoad");
    switch (key.class) {
        .External => {
            try out.appendSlice(allocator, "External");
        },
        else => {
            try out.appendSlice(allocator, imageDimensionToHlslStr(key.dim));
            if (key.multisampled) {
                try out.appendSlice(allocator, "MS");
            }
            if (key.arrayed) {
                try out.appendSlice(allocator, "Array");
            }
        },
    }
}

/// Emits a `NagaTextureLoad*` helper function (primarily for `ImageClass.External` and OOB-safe loads).
pub fn writeWrappedImageLoadFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedImageLoad,
): void! {
    if (!(try wrapped.insert(allocator, .ImageLoad(key)))) {
        return;
    }
    switch (key.class) {
        .External => {
            try writeExternalTextureParamsStruct(allocator, out, wrapped);
            try out.appendSlice(allocator, "float4 ");
            try writeWrappedImageLoadFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(Texture2D<float4> plane0, Texture2D<float4> plane1, Texture2D<float4> plane2, ");
            try out.appendSlice(allocator, EXTERNAL_TEXTURE_PARAMS_TYPE);
            try out.appendSlice(allocator, " params, int2 coords)\n{\n");
            try out.appendSlice(allocator, "    uint2 size = params.size;\n");
            try out.appendSlice(allocator, "    uint2 clamped = min(uint2(max(coords, int2(0, 0))), size - uint2(1u, 1u));\n");
            try out.appendSlice(allocator, "    float2 transformed = mul(float3(float2(clamped), 1.0), params.load_transform);\n");
            try out.appendSlice(allocator, "    int3 tc = int3(int2(round(transformed)), 0);\n");
            try out.appendSlice(allocator, "    float y = 0.0; float cb = 0.0; float cr = 0.0; float alpha = 1.0;\n");
            try out.appendSlice(allocator, "    if (params.num_planes == 1u) {\n");
            try out.appendSlice(allocator, "        float4 s = plane0.Load(tc);\n");
            try out.appendSlice(allocator, "        y = s.r; cb = s.g; cr = s.b; alpha = s.a;\n");
            try out.appendSlice(allocator, "    } else if (params.num_planes == 2u) {\n");
            try out.appendSlice(allocator, "        y = plane0.Load(tc).r;\n");
            try out.appendSlice(allocator, "        float2 uv = plane1.Load(int3(tc.xy / 2, 0)).rg;\n");
            try out.appendSlice(allocator, "        cb = uv.x; cr = uv.y;\n");
            try out.appendSlice(allocator, "    } else {\n");
            try out.appendSlice(allocator, "        y = plane0.Load(tc).r;\n");
            try out.appendSlice(allocator, "        cb = plane1.Load(int3(tc.xy / 2, 0)).r;\n");
            try out.appendSlice(allocator, "        cr = plane2.Load(int3(tc.xy / 2, 0)).r;\n");
            try out.appendSlice(allocator, "    }\n");
            try writeConvertYuvToRgbAndReturn(allocator, out);
            try out.appendSlice(allocator, "}\n\n");
        },
        else => {
            const ret_ty = switch (key.class) {
                .Sampled { kind } => imageSampledKindToHlslStr(kind),
                .Depth => "float",
                .Storage { format } => storageFormatToHlslStr(format),
                .External => "float4",
            };
            try out.appendSlice(allocator, ret_ty);
            try out.append(allocator, ' ');
            try writeWrappedImageLoadFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslImageType(allocator, out, key.dim, key.arrayed, key.class);
            try out.appendSlice(allocator, " tex, ");
            const coord_dim: u32 = switch (key.dim) {
                .D1 => 1,
                .D2 => 2,
                .D3 => 3,
                .Cube => 3,
            };
            const total_dim = coord_dim + (if (key.arrayed) u32(1) else u32(0)) + (if (key.multisampled) u32(0) else u32(1));
            let cbuf: [32]u8 = [0; 32];
            const coord_ty = if (total_dim == 1) "int" else (std.fmt.bufPrint(&cbuf, "int{d}", [total_dim]) catch "int3");
            try out.appendSlice(allocator, coord_ty);
            try out.appendSlice(allocator, " coord");
            if (key.multisampled) {
                try out.appendSlice(allocator, ", int sample_idx");
            }
            try out.appendSlice(allocator, ")\n{\n");
            try out.appendSlice(allocator, INDENT);
            if (key.multisampled) {
                try out.appendSlice(allocator, "return tex.Load(coord, sample_idx);\n");
            } else {
                try out.appendSlice(allocator, "return tex.Load(coord);\n");
            }
            try out.appendSlice(allocator, "}\n\n");
        },
    }
}

/// Writes the name of a `NagaTextureSample*` helper function.
pub fn writeWrappedImageSampleFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedImageSample,
): void! {
    try out.appendSlice(allocator, "NagaTextureSample");
    if (key.clamp_to_edge) {
        try out.appendSlice(allocator, "BaseClampToEdge");
    }
    switch (key.class) {
        .External => {
            try out.appendSlice(allocator, "External");
        },
        else => {
            try out.appendSlice(allocator, imageDimensionToHlslStr(key.dim));
            if (key.arrayed) {
                try out.appendSlice(allocator, "Array");
            }
        },
    }
}

/// Emits a `NagaTextureSampleBaseClampToEdge*` helper function.
pub fn writeWrappedImageSampleFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedImageSample,
): void! {
    if (!(try wrapped.insert(allocator, .ImageSample(key)))) {
        return;
    }
    switch (key.class) {
        .External => {
            try writeExternalTextureParamsStruct(allocator, out, wrapped);
            try out.appendSlice(allocator, "float4 ");
            try writeWrappedImageSampleFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(Texture2D<float4> plane0, Texture2D<float4> plane1, Texture2D<float4> plane2, ");
            try out.appendSlice(allocator, EXTERNAL_TEXTURE_PARAMS_TYPE);
            try out.appendSlice(allocator, " params, SamplerState samp, float2 coords)\n{\n");
            try out.appendSlice(allocator, "    float2 size = float2(params.size);\n");
            try out.appendSlice(allocator, "    float2 half_texel = float2(0.5, 0.5) / size;\n");
            try out.appendSlice(allocator, "    float2 transformed = mul(float3(coords, 1.0), params.sample_transform);\n");
            try out.appendSlice(allocator, "    float2 clamped = clamp(transformed, half_texel, float2(1.0, 1.0) - half_texel);\n");
            try out.appendSlice(allocator, "    float y = 0.0; float cb = 0.0; float cr = 0.0; float alpha = 1.0;\n");
            try out.appendSlice(allocator, "    if (params.num_planes == 1u) {\n");
            try out.appendSlice(allocator, "        float4 s = plane0.SampleLevel(samp, clamped, 0.0);\n");
            try out.appendSlice(allocator, "        y = s.r; cb = s.g; cr = s.b; alpha = s.a;\n");
            try out.appendSlice(allocator, "    } else if (params.num_planes == 2u) {\n");
            try out.appendSlice(allocator, "        y = plane0.SampleLevel(samp, clamped, 0.0).r;\n");
            try out.appendSlice(allocator, "        float2 uv = plane1.SampleLevel(samp, clamped, 0.0).rg;\n");
            try out.appendSlice(allocator, "        cb = uv.x; cr = uv.y;\n");
            try out.appendSlice(allocator, "    } else {\n");
            try out.appendSlice(allocator, "        y = plane0.SampleLevel(samp, clamped, 0.0).r;\n");
            try out.appendSlice(allocator, "        cb = plane1.SampleLevel(samp, clamped, 0.0).r;\n");
            try out.appendSlice(allocator, "        cr = plane2.SampleLevel(samp, clamped, 0.0).r;\n");
            try out.appendSlice(allocator, "    }\n");
            try writeConvertYuvToRgbAndReturn(allocator, out);
            try out.appendSlice(allocator, "}\n\n");
        },
        else => {
            try out.appendSlice(allocator, "float4 ");
            try writeWrappedImageSampleFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslImageType(allocator, out, key.dim, key.arrayed, key.class);
            try out.appendSlice(allocator, " tex, SamplerState samp, float2 coords)\n{\n");
            try out.appendSlice(allocator, "    uint2 size;\n");
            try out.appendSlice(allocator, "    tex.GetDimensions(size.x, size.y);\n");
            try out.appendSlice(allocator, "    float2 half_texel = float2(0.5, 0.5) / float2(size);\n");
            try out.appendSlice(allocator, "    float2 clamped = clamp(coords, half_texel, float2(1.0, 1.0) - half_texel);\n");
            try out.appendSlice(allocator, "    return tex.SampleLevel(samp, clamped, 0.0);\n");
            try out.appendSlice(allocator, "}\n\n");
        },
    }
}

/// Writes the name of a `NagaTextureDimensions*` / `NagaTextureNumLevels*` / `NagaTextureNumLayers*` / `NagaTextureNumSamples*` helper.
pub fn writeWrappedImageQueryFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedImageQuery,
): void! {
    const prefix = switch (key.query) {
        .Size => "NagaTextureDimensions",
        .SizeLevel => "NagaTextureDimensionsMip",
        .NumLevels => "NagaTextureNumLevels",
        .NumLayers => "NagaTextureNumLayers",
        .NumSamples => "NagaTextureNumSamples",
    };
    try out.appendSlice(allocator, prefix);
    switch (key.class) {
        .External => {
            try out.appendSlice(allocator, "External");
        },
        .Storage { access } => {
            if (access.contains(StorageAccess.STORE) || access.contains(StorageAccess.ATOMIC)) {
                try out.appendSlice(allocator, "RW");
            }
            try out.appendSlice(allocator, imageDimensionToHlslStr(key.dim));
            if (key.arrayed) {
                try out.appendSlice(allocator, "Array");
            }
        },
        .Sampled { kind, multi } => {
            try out.appendSlice(allocator, imageDimensionToHlslStr(key.dim));
            if (multi) {
                try out.appendSlice(allocator, "MS");
            }
            if (key.arrayed) {
                try out.appendSlice(allocator, "Array");
            }
            switch (kind) {
                .Sint => try out.appendSlice(allocator, "I"),
                .Uint => try out.appendSlice(allocator, "U"),
                else => {},
            }
        },
        .Depth { multi } => {
            try out.appendSlice(allocator, "Depth");
            try out.appendSlice(allocator, imageDimensionToHlslStr(key.dim));
            if (multi) {
                try out.appendSlice(allocator, "MS");
            }
            if (key.arrayed) {
                try out.appendSlice(allocator, "Array");
            }
        },
    }
}

/// Emits a `NagaTextureDimensions*` / `NagaTextureNum*` helper function wrapping `tex.GetDimensions(...)`.
pub fn writeWrappedImageQueryFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedImageQuery,
): void! {
    if (!(try wrapped.insert(allocator, .ImageQuery(key)))) {
        return;
    }
    switch (key.class) {
        .External => {
            try writeExternalTextureParamsStruct(allocator, out, wrapped);
            try out.appendSlice(allocator, "uint2 ");
            try writeWrappedImageQueryFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(Texture2D<float4> plane0, Texture2D<float4> plane1, Texture2D<float4> plane2, ");
            try out.appendSlice(allocator, EXTERNAL_TEXTURE_PARAMS_TYPE);
            try out.appendSlice(allocator, " params)\n{\n");
            try out.appendSlice(allocator, "    return params.size;\n");
            try out.appendSlice(allocator, "}\n\n");
            return;
        },
        else => {},
    }

    const is_ms = switch (key.class) {
        .Sampled { multi } => multi,
        .Depth { multi } => multi,
        else => false,
    };
    const is_storage = switch (key.class) {
        .Storage => true,
        else => false,
    };
    const dim_components: u32 = switch (key.dim) {
        .D1 => 1,
        .D2 | .Cube => 2,
        .D3 => 3,
    };
    const ret_ty: string = switch (key.query) {
        .Size | .SizeLevel => switch (dim_components) {
            1 => "uint",
            2 => "uint2",
            else => "uint3",
        },
        .NumLevels | .NumLayers | .NumSamples => "uint",
    };

    try out.appendSlice(allocator, ret_ty);
    try out.append(allocator, ' ');
    try writeWrappedImageQueryFunctionName(allocator, out, key);
    try out.append(allocator, '(');
    try writeHlslImageType(allocator, out, key.dim, key.arrayed, key.class);
    try out.appendSlice(allocator, " tex");
    if (key.query == .SizeLevel) {
        try out.appendSlice(allocator, ", uint mip_level");
    }
    try out.appendSlice(allocator, ")\n{\n");

    const total_outs = dim_components + (if (key.arrayed) u32(1) else u32(0)) + (if (!is_storage && (key.query == .SizeLevel || key.query == .NumLevels || key.query == .NumSamples || is_ms)) u32(1) else u32(0));
    let buf: [48]u8 = [0; 48];
    const ret_decl = std.fmt.bufPrint(&buf, "    uint ret[{d}];\n", [total_outs]) catch "    uint ret[4];\n";
    try out.appendSlice(allocator, ret_decl);

    try out.appendSlice(allocator, "    tex.GetDimensions(");
    if (key.query == .SizeLevel) {
        try out.appendSlice(allocator, "mip_level, ");
    } else if (!is_storage && !is_ms && (key.query == .NumLevels)) {
        try out.appendSlice(allocator, "0u, ");
    }
    let idx: u32 = 0;
    while (idx < total_outs) {
        if (idx > 0) {
            try out.appendSlice(allocator, ", ");
        }
        let ibuf: [24]u8 = [0; 24];
        const s = std.fmt.bufPrint(&ibuf, "ret[{d}]", [idx]) catch "ret[0]";
        try out.appendSlice(allocator, s);
        idx += 1;
    }
    try out.appendSlice(allocator, ");\n");

    try out.appendSlice(allocator, "    return ");
    switch (key.query) {
        .Size | .SizeLevel => {
            switch (dim_components) {
                1 => try out.appendSlice(allocator, "ret[0]"),
                2 => try out.appendSlice(allocator, "uint2(ret[0], ret[1])"),
                else => try out.appendSlice(allocator, "uint3(ret[0], ret[1], ret[2])"),
            }
        },
        .NumLayers => {
            let ibuf: [24]u8 = [0; 24];
            const s = std.fmt.bufPrint(&ibuf, "ret[{d}]", [dim_components]) catch "ret[2]";
            try out.appendSlice(allocator, s);
        },
        .NumLevels | .NumSamples => {
            let ibuf: [24]u8 = [0; 24];
            const s = std.fmt.bufPrint(&ibuf, "ret[{d}]", [total_outs - 1]) catch "ret[0]";
            try out.appendSlice(allocator, s);
        },
    }
    try out.appendSlice(allocator, ";\n}\n\n");
}

// ============================================================================
// WrappedMathFunction (Modf, Frexp, ExtractBits, InsertBits, Abs, Inverse, Pack/Unpack)
// ============================================================================

/// Writes the name of a wrapped math helper function.
pub fn writeWrappedMathFunctionName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedMathFunction,
): void! {
    const base: string = switch (key.fun) {
        .Modf => "naga_modf",
        .Frexp => "naga_frexp",
        .ExtractBits => "naga_extractBits",
        .InsertBits => "naga_insertBits",
        .Abs => "naga_abs",
        .Sign => "naga_sign",
        .CountTrailingZeros => "naga_ctz",
        .CountLeadingZeros => "naga_clz",
        .FirstTrailingBit => "naga_firstTrailingBit",
        .FirstLeadingBit => "naga_firstLeadingBit",
        .QuantizeToF16 => "naga_quantizeToF16",
        .Outer => "naga_outer",
        .Inverse => "naga_inverse",
        .Pack4x8snorm => "naga_pack4x8snorm",
        .Pack4x8unorm => "naga_pack4x8unorm",
        .Pack2x16snorm => "naga_pack2x16snorm",
        .Pack2x16unorm => "naga_pack2x16unorm",
        .Pack2x16float => "naga_pack2x16float",
        .Pack4xI8 => "naga_pack4xI8",
        .Pack4xU8 => "naga_pack4xU8",
        .Pack4xI8Clamp => "naga_pack4xI8Clamp",
        .Pack4xU8Clamp => "naga_pack4xU8Clamp",
        .Unpack4x8snorm => "naga_unpack4x8snorm",
        .Unpack4x8unorm => "naga_unpack4x8unorm",
        .Unpack2x16snorm => "naga_unpack2x16snorm",
        .Unpack2x16unorm => "naga_unpack2x16unorm",
        .Unpack2x16float => "naga_unpack2x16float",
        .Unpack4xI8 => "naga_unpack4xI8",
        .Unpack4xU8 => "naga_unpack4xU8",
        .Asinh => "naga_asinh",
        .Acosh => "naga_acosh",
        .Atanh => "naga_atanh",
        else => "naga_math",
    };
    try out.appendSlice(allocator, base);
    try out.append(allocator, '_');
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
}

/// Emits a wrapped math helper function if not already emitted.
pub fn writeWrappedMathFunction(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedMathFunction,
    ret_struct_name: string?,
): void! {
    if (!(try wrapped.insert(allocator, .Math(key)))) {
        return;
    }
    switch (key.fun) {
        .Modf => {
            const ret_ty = ret_struct_name ?? "__modf_result_f32";
            try out.appendSlice(allocator, ret_ty);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " arg)\n{\n");
            try out.appendSlice(allocator, INDENT);
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " other;\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, ret_ty);
            try out.appendSlice(allocator, " result;\n");
            try out.appendSlice(allocator, "    result.fract = modf(arg, other);\n");
            try out.appendSlice(allocator, "    result.whole = other;\n");
            try out.appendSlice(allocator, "    return result;\n}\n\n");
        },
        .Frexp => {
            const ret_ty = ret_struct_name ?? "__frexp_result_f32";
            try out.appendSlice(allocator, ret_ty);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " arg)\n{\n");
            try out.appendSlice(allocator, INDENT);
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " other;\n");
            try out.appendSlice(allocator, INDENT);
            try out.appendSlice(allocator, ret_ty);
            try out.appendSlice(allocator, " result;\n");
            try out.appendSlice(allocator, "    result.fract = sign(arg) * frexp(arg, other);\n");
            try out.appendSlice(allocator, "    result.exp = ");
            try writeHlslScalarOrVector(allocator, out, Scalar.I32, key.size);
            try out.appendSlice(allocator, "(other);\n");
            try out.appendSlice(allocator, "    return result;\n}\n\n");
        },
        .ExtractBits => {
            const width_bits: u32 = u32(key.scalar.width) * 8;
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " e, uint offset, uint count)\n{\n");
            let wbuf: [32]u8 = [0; 32];
            const w_s = std.fmt.bufPrint(&wbuf, "{d}u", [width_bits]) catch "32u";
            try out.appendSlice(allocator, "    uint w = ");
            try out.appendSlice(allocator, w_s);
            try out.appendSlice(allocator, ";\n");
            try out.appendSlice(allocator, "    uint o = min(offset, w);\n");
            try out.appendSlice(allocator, "    uint c = min(count, w - o);\n");
            try out.appendSlice(allocator, "    return (c == 0u ? ");
            try out.appendSlice(allocator, try scalarToHlslZeroLiteral(key.scalar));
            try out.appendSlice(allocator, " : (e << (w - c - o)) >> (w - c));\n}\n\n");
        },
        .InsertBits => {
            const width_bits: u32 = u32(key.scalar.width) * 8;
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " e, ");
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " newbits, uint offset, uint count)\n{\n");
            let wbuf: [32]u8 = [0; 32];
            const w_s = std.fmt.bufPrint(&wbuf, "{d}u", [width_bits]) catch "32u";
            try out.appendSlice(allocator, "    uint w = ");
            try out.appendSlice(allocator, w_s);
            try out.appendSlice(allocator, ";\n");
            try out.appendSlice(allocator, "    uint o = min(offset, w);\n");
            try out.appendSlice(allocator, "    uint c = min(count, w - o);\n");
            try out.appendSlice(allocator, "    uint mask = ((((1u << c) - 1u) << o));\n");
            try out.appendSlice(allocator, "    return (c == 0u ? e : ((e & ~mask) | ((newbits << o) & mask)));\n}\n\n");
        },
        .Abs => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " val)\n{\n");
            if (key.scalar.kind == .Sint) {
                try out.appendSlice(allocator, "    return val >= ");
                try out.appendSlice(allocator, try scalarToHlslZeroLiteral(key.scalar));
                try out.appendSlice(allocator, " ? val : ");
                try out.appendSlice(allocator, try scalarKindToHlslCast(.Sint));
                try out.appendSlice(allocator, "(-");
                try out.appendSlice(allocator, try scalarKindToHlslCast(.Uint));
                try out.appendSlice(allocator, "(val));\n}\n\n");
            } else {
                try out.appendSlice(allocator, "    return abs(val);\n}\n\n");
            }
        },
        .CountTrailingZeros => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " val)\n{\n");
            try out.appendSlice(allocator, "    return val == 0 ? 32 : firstbitlow(val);\n}\n\n");
        },
        .CountLeadingZeros => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " val)\n{\n");
            try out.appendSlice(allocator, "    return val == 0 ? 32 : (31 - firstbithigh(val));\n}\n\n");
        },
        .Asinh => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " x)\n{\n");
            try out.appendSlice(allocator, "    return log(x + sqrt(x * x + 1.0));\n}\n\n");
        },
        .Acosh => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " x)\n{\n");
            try out.appendSlice(allocator, "    return log(x + sqrt(x * x - 1.0));\n}\n\n");
        },
        .Atanh => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " x)\n{\n");
            try out.appendSlice(allocator, "    return 0.5 * log((1.0 + x) / (1.0 - x));\n}\n\n");
        },
        .QuantizeToF16 => {
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.append(allocator, ' ');
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.append(allocator, '(');
            try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
            try out.appendSlice(allocator, " v)\n{\n");
            try out.appendSlice(allocator, "    return f16tof32(f32tof16(v));\n}\n\n");
        },
        .Pack4x8snorm => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(float4 v)\n{\n");
            try out.appendSlice(allocator, "    int4 i = int4(round(clamp(v, -1.0, 1.0) * 127.0));\n");
            try out.appendSlice(allocator, "    return uint((i.x & 0xFF) | ((i.y & 0xFF) << 8) | ((i.z & 0xFF) << 16) | ((i.w & 0xFF) << 24));\n}\n\n");
        },
        .Pack4x8unorm => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(float4 v)\n{\n");
            try out.appendSlice(allocator, "    uint4 u = uint4(round(clamp(v, 0.0, 1.0) * 255.0));\n");
            try out.appendSlice(allocator, "    return u.x | (u.y << 8u) | (u.z << 16u) | (u.w << 24u);\n}\n\n");
        },
        .Pack2x16snorm => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(float2 v)\n{\n");
            try out.appendSlice(allocator, "    int2 i = int2(round(clamp(v, -1.0, 1.0) * 32767.0));\n");
            try out.appendSlice(allocator, "    return uint((i.x & 0xFFFF) | ((i.y & 0xFFFF) << 16));\n}\n\n");
        },
        .Pack2x16unorm => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(float2 v)\n{\n");
            try out.appendSlice(allocator, "    uint2 u = uint2(round(clamp(v, 0.0, 1.0) * 65535.0));\n");
            try out.appendSlice(allocator, "    return u.x | (u.y << 16u);\n}\n\n");
        },
        .Pack2x16float => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(float2 v)\n{\n");
            try out.appendSlice(allocator, "    uint2 u = f32tof16(v);\n");
            try out.appendSlice(allocator, "    return u.x | (u.y << 16u);\n}\n\n");
        },
        .Pack4xI8 => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(int4 v)\n{\n");
            try out.appendSlice(allocator, "    return uint((v.x & 0xFF) | ((v.y & 0xFF) << 8) | ((v.z & 0xFF) << 16) | ((v.w & 0xFF) << 24));\n}\n\n");
        },
        .Pack4xU8 => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint4 v)\n{\n");
            try out.appendSlice(allocator, "    return (v.x & 0xFFu) | ((v.y & 0xFFu) << 8u) | ((v.z & 0xFFu) << 16u) | ((v.w & 0xFFu) << 24u);\n}\n\n");
        },
        .Pack4xI8Clamp => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(int4 v)\n{\n");
            try out.appendSlice(allocator, "    int4 c = clamp(v, -128, 127);\n");
            try out.appendSlice(allocator, "    return uint((c.x & 0xFF) | ((c.y & 0xFF) << 8) | ((c.z & 0xFF) << 16) | ((c.w & 0xFF) << 24));\n}\n\n");
        },
        .Pack4xU8Clamp => {
            try out.appendSlice(allocator, "uint ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint4 v)\n{\n");
            try out.appendSlice(allocator, "    uint4 c = min(v, 255u);\n");
            try out.appendSlice(allocator, "    return c.x | (c.y << 8u) | (c.z << 16u) | (c.w << 24u);\n}\n\n");
        },
        .Unpack4x8snorm => {
            try out.appendSlice(allocator, "float4 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    int4 i = int4(int(v << 24u) >> 24, int(v << 16u) >> 24, int(v << 8u) >> 24, int(v) >> 24);\n");
            try out.appendSlice(allocator, "    return clamp(float4(i) / 127.0, -1.0, 1.0);\n}\n\n");
        },
        .Unpack4x8unorm => {
            try out.appendSlice(allocator, "float4 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    uint4 u = uint4(v & 0xFFu, (v >> 8u) & 0xFFu, (v >> 16u) & 0xFFu, (v >> 24u) & 0xFFu);\n");
            try out.appendSlice(allocator, "    return float4(u) / 255.0;\n}\n\n");
        },
        .Unpack2x16snorm => {
            try out.appendSlice(allocator, "float2 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    int2 i = int2(int(v << 16u) >> 16, int(v) >> 16);\n");
            try out.appendSlice(allocator, "    return clamp(float2(i) / 32767.0, -1.0, 1.0);\n}\n\n");
        },
        .Unpack2x16unorm => {
            try out.appendSlice(allocator, "float2 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    uint2 u = uint2(v & 0xFFFFu, v >> 16u);\n");
            try out.appendSlice(allocator, "    return float2(u) / 65535.0;\n}\n\n");
        },
        .Unpack2x16float => {
            try out.appendSlice(allocator, "float2 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    return float2(f16tof32(v & 0xFFFFu), f16tof32(v >> 16u));\n}\n\n");
        },
        .Unpack4xI8 => {
            try out.appendSlice(allocator, "int4 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    return int4(int(v << 24u) >> 24, int(v << 16u) >> 24, int(v << 8u) >> 24, int(v) >> 24);\n}\n\n");
        },
        .Unpack4xU8 => {
            try out.appendSlice(allocator, "uint4 ");
            try writeWrappedMathFunctionName(allocator, out, key);
            try out.appendSlice(allocator, "(uint v)\n{\n");
            try out.appendSlice(allocator, "    return uint4(v & 0xFFu, (v >> 8u) & 0xFFu, (v >> 16u) & 0xFFu, (v >> 24u) & 0xFFu);\n}\n\n");
        },
        else => {},
    }
}

// ============================================================================
// WrappedUnaryOp (Neg) & WrappedBinaryOp (IntDiv, IntMod)
// ============================================================================

/// Writes the name of a wrapped unary op helper (`naga_neg_<ty>`).
pub fn writeWrappedUnaryOpName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedUnaryOp,
): void! {
    try out.appendSlice(allocator, "naga_neg_");
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
}

/// Emits `naga_neg_<ty>` to avoid UB on negating `INT_MIN` in HLSL.
pub fn writeWrappedUnaryOp(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedUnaryOp,
): void! {
    if (!(try wrapped.insert(allocator, .UnaryOp(key)))) {
        return;
    }
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
    try out.append(allocator, ' ');
    try writeWrappedUnaryOpName(allocator, out, key);
    try out.append(allocator, '(');
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
    try out.appendSlice(allocator, " val)\n{\n");
    try out.appendSlice(allocator, "    return asint(-asuint(val));\n}\n\n");
}

/// Writes the name of a wrapped binary op helper (`naga_div_<ty>` or `naga_mod_<ty>`).
pub fn writeWrappedBinaryOpName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedBinaryOp,
): void! {
    const prefix = switch (key.op) {
        .Divide => "naga_div_",
        .Modulo => "naga_mod_",
        else => "naga_binop_",
    };
    try out.appendSlice(allocator, prefix);
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
}

/// Emits safe integer division (`naga_div_*`) or modulo (`naga_mod_*`) preventing divide-by-zero
/// and `INT_MIN / -1` traps in D3D/FXC/DXC.
pub fn writeWrappedBinaryOp(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedBinaryOp,
): void! {
    if (!(try wrapped.insert(allocator, .BinaryOp(key)))) {
        return;
    }
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
    try out.append(allocator, ' ');
    try writeWrappedBinaryOpName(allocator, out, key);
    try out.append(allocator, '(');
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
    try out.appendSlice(allocator, " lhs, ");
    try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
    try out.appendSlice(allocator, " rhs)\n{\n");
    const is_signed = key.scalar.kind == .Sint;
    const min_lit = if (key.scalar.width == 8) "(-9223372036854775807L - 1L)" else "(-2147483647 - 1)";
    const zero_lit = try scalarToHlslZeroLiteral(key.scalar);
    const one_lit = if (is_signed) (if (key.scalar.width == 8) "1L" else "1") else (if (key.scalar.width == 8) "1uL" else "1u");
    const neg_one_lit = if (key.scalar.width == 8) "-1L" else "-1";

    switch (key.op) {
        .Divide => {
            if (is_signed) {
                try out.appendSlice(allocator, "    return lhs / ((rhs == ");
                try out.appendSlice(allocator, zero_lit);
                try out.appendSlice(allocator, " | (lhs == ");
                try out.appendSlice(allocator, min_lit);
                try out.appendSlice(allocator, " & rhs == ");
                try out.appendSlice(allocator, neg_one_lit);
                try out.appendSlice(allocator, ")) ? ");
                try out.appendSlice(allocator, one_lit);
                try out.appendSlice(allocator, " : rhs);\n");
            } else {
                try out.appendSlice(allocator, "    return lhs / (rhs == ");
                try out.appendSlice(allocator, zero_lit);
                try out.appendSlice(allocator, " ? ");
                try out.appendSlice(allocator, one_lit);
                try out.appendSlice(allocator, " : rhs);\n");
            }
        },
        .Modulo => {
            if (is_signed) {
                try out.appendSlice(allocator, "    ");
                try writeHlslScalarOrVector(allocator, out, key.scalar, key.size);
                try out.appendSlice(allocator, " divisor = ((rhs == ");
                try out.appendSlice(allocator, zero_lit);
                try out.appendSlice(allocator, " | (lhs == ");
                try out.appendSlice(allocator, min_lit);
                try out.appendSlice(allocator, " & rhs == ");
                try out.appendSlice(allocator, neg_one_lit);
                try out.appendSlice(allocator, ")) ? ");
                try out.appendSlice(allocator, one_lit);
                try out.appendSlice(allocator, " : rhs);\n");
                try out.appendSlice(allocator, "    return lhs - (lhs / divisor) * divisor;\n");
            } else {
                try out.appendSlice(allocator, "    return lhs % (rhs == ");
                try out.appendSlice(allocator, zero_lit);
                try out.appendSlice(allocator, " ? ");
                try out.appendSlice(allocator, one_lit);
                try out.appendSlice(allocator, " : rhs);\n");
            }
        },
        else => {
            try out.appendSlice(allocator, "    return lhs;\n");
        },
    }
    try out.appendSlice(allocator, "}\n\n");
}

// ============================================================================
// WrappedCast (Float -> Int clamping) & WrappedBitcast
// ============================================================================

/// Writes the name of a wrapped float-to-integer conversion helper (`naga_f2i32`, `naga_f2u32`, etc.).
pub fn writeWrappedCastName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedCast,
): void! {
    const prefix = switch (key.dst_scalar.kind) {
        .Sint => switch (key.dst_scalar.width) {
            8 => "naga_f2i64_",
            else => "naga_f2i32_",
        },
        .Uint => switch (key.dst_scalar.width) {
            8 => "naga_f2u64_",
            else => "naga_f2u32_",
        },
        else => "naga_cast_",
    };
    try out.appendSlice(allocator, prefix);
    try writeHlslScalarOrVector(allocator, out, key.src_scalar, key.size);
}

/// Emits a clamped float-to-integer conversion helper (`naga_f2i32_*` / `naga_f2u32_*`).
pub fn writeWrappedCast(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedCast,
): void! {
    if (!(try wrapped.insert(allocator, .Cast(key)))) {
        return;
    }
    try writeHlslScalarOrVector(allocator, out, key.dst_scalar, key.size);
    try out.append(allocator, ' ');
    try writeWrappedCastName(allocator, out, key);
    try out.append(allocator, '(');
    try writeHlslScalarOrVector(allocator, out, key.src_scalar, key.size);
    try out.appendSlice(allocator, " value)\n{\n    return ");
    try writeHlslScalarOrVector(allocator, out, key.dst_scalar, key.size);
    try out.appendSlice(allocator, "(clamp(value, ");
    if (key.dst_scalar.kind == .Sint) {
        if (key.dst_scalar.width == 8) {
            try out.appendSlice(allocator, "-9223372036854775808.0, 9223372036854774784.0");
        } else {
            try out.appendSlice(allocator, "-2147483648.0, 2147483520.0");
        }
    } else {
        if (key.dst_scalar.width == 8) {
            try out.appendSlice(allocator, "0.0, 18446744073709549568.0");
        } else {
            try out.appendSlice(allocator, "0.0, 4294967040.0");
        }
    }
    try out.appendSlice(allocator, "));\n}\n\n");
}

/// Writes the name of a wrapped cross-width bitcast helper.
pub fn writeWrappedBitcastName(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: WrappedBitcast,
): void! {
    try out.appendSlice(allocator, "naga_bitcast_");
    try writeHlslScalarOrVector(allocator, out, key.src_scalar, key.src_size);
    try out.appendSlice(allocator, "_to_");
    try writeHlslScalarOrVector(allocator, out, key.dst_scalar, key.dst_size);
}

/// Emits a cross-width bitcast helper (e.g. `float2` <-> `uint64_t` or `half2` <-> `uint`).
pub fn writeWrappedBitcast(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    key: WrappedBitcast,
): void! {
    if (!(try wrapped.insert(allocator, .Bitcast(key)))) {
        return;
    }
    try writeHlslScalarOrVector(allocator, out, key.dst_scalar, key.dst_size);
    try out.append(allocator, ' ');
    try writeWrappedBitcastName(allocator, out, key);
    try out.append(allocator, '(');
    try writeHlslScalarOrVector(allocator, out, key.src_scalar, key.src_size);
    try out.appendSlice(allocator, " v)\n{\n");
    if (key.src_scalar.width == 2 && key.dst_scalar.width == 4) {
        // pack 2x16 -> 32
        try out.appendSlice(allocator, "    uint lo = uint(asuint16(v.x));\n");
        try out.appendSlice(allocator, "    uint hi = uint(asuint16(v.y));\n");
        try out.appendSlice(allocator, "    return ");
        try out.appendSlice(allocator, try scalarKindToHlslCast(key.dst_scalar.kind));
        try out.appendSlice(allocator, "(lo | (hi << 16u));\n");
    } else if (key.src_scalar.width == 4 && key.dst_scalar.width == 2) {
        // unpack 32 -> 2x16
        try out.appendSlice(allocator, "    uint bits = asuint(v);\n");
        try out.appendSlice(allocator, "    return ");
        try writeHlslScalarOrVector(allocator, out, key.dst_scalar, key.dst_size);
        try out.appendSlice(allocator, "(uint16_t(bits & 0xFFFFu), uint16_t(bits >> 16u));\n");
    } else {
        try out.appendSlice(allocator, "    return ");
        try out.appendSlice(allocator, try scalarKindToHlslCast(key.dst_scalar.kind));
        try out.appendSlice(allocator, "(v);\n");
    }
    try out.appendSlice(allocator, "}\n\n");
}

// ============================================================================
// Sampler Heaps & Sampler Index Buffers (D3D12 Indirect Sampler Access)
// ============================================================================

/// Emits the standard and comparison sampler heap global arrays once per shader module.
pub fn writeSamplerHeaps(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    options: *const Options,
): void! {
    if (wrapped.sampler_heaps) {
        return;
    }
    wrapped.sampler_heaps = true;

    try out.appendSlice(allocator, "SamplerState ");
    try out.appendSlice(allocator, SAMPLER_HEAP_VAR);
    try out.appendSlice(allocator, "[2048]");
    try writeHlslRegisterBinding(allocator, out, 's', options.sampler_heap_target.standard_samplers, options.shader_model);
    try out.appendSlice(allocator, ";\n");

    try out.appendSlice(allocator, "SamplerComparisonState ");
    try out.appendSlice(allocator, COMPARISON_SAMPLER_HEAP_VAR);
    try out.appendSlice(allocator, "[2048]");
    try writeHlslRegisterBinding(allocator, out, 's', options.sampler_heap_target.comparison_samplers, options.shader_model);
    try out.appendSlice(allocator, ";\n\n");
}

/// Emits a bind group's sampler index `StructuredBuffer<uint>` if not already emitted,
/// returning its HLSL variable name.
pub fn writeWrappedSamplerBuffer(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    wrapped: *Wrapped,
    options: *const Options,
    group: u32,
): string! {
    const key = SamplerIndexBufferKey{ group: group };
    if (existing := wrapped.getSamplerIndexBufferName(key)) {
        return existing;
    }
    let nbuf: [48]u8 = [0; 48];
    const name = std.fmt.bufPrint(&nbuf, "nagaGroup{d}SamplerIndexArray", [group]) catch "nagaGroup0SamplerIndexArray";
    try wrapped.putSamplerIndexBufferName(allocator, key, name);
    const stored = wrapped.getSamplerIndexBufferName(key) ?? name;

    const target = options.resolveSamplerIndexBufferBinding(group) ?? BindTarget.init(u8(group & 0xFF), 0);
    try out.appendSlice(allocator, "StructuredBuffer<uint> ");
    try out.appendSlice(allocator, stored);
    try writeHlslRegisterBinding(allocator, out, 't', target, options.shader_model);
    try out.appendSlice(allocator, ";\n");
    return stored;
}

// Shared WGSL type formatting, diagnostic display helpers, predeclared type names,
// and binary/unary/math operator display utilities.
// Ported from `naga-31.0.1/src/common/{mod,diagnostic_debug,diagnostic_display,predeclared,external_texture,wgsl/*}.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Handle, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    BuiltIn,
    Interpolation,
    Sampling,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ArraySize,
    CooperativeSize,
    CooperativeRole,
} from "./ir_types.cp";
import {
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    SwizzleComponent,
    Literal,
} from "./ir_expr.cp";
import { PredeclaredType, ShaderStage } from "./ir_stmt.cp";

/// Returns the WGSL spelling of a `Scalar`.
pub fn scalarToWgsl(scalar: Scalar): string {
    return switch (scalar.kind) {
        .Sint => switch (scalar.width) {
            4 => "i32",
            8 => "i64",
            2 => "i16",
            else => "i32",
        },
        .Uint => switch (scalar.width) {
            4 => "u32",
            8 => "u64",
            2 => "u16",
            else => "u32",
        },
        .Float => switch (scalar.width) {
            2 => "f16",
            4 => "f32",
            8 => "f64",
            else => "f32",
        },
        .Bool => "bool",
        .AbstractInt => "{abstract integer}",
        .AbstractFloat => "{abstract float}",
    };
}

/// Returns the WGSL prefix for a `VectorSize` (`"vec2"`, `"vec3"`, `"vec4"`).
pub fn vectorSizeToWgsl(size: VectorSize): string {
    return switch (size) {
        .Bi => "vec2",
        .Tri => "vec3",
        .Quad => "vec4",
    };
}

/// Returns the numeric string for a `VectorSize` (`"2"`, `"3"`, `"4"`).
pub fn vectorSizeStr(size: VectorSize): string {
    return switch (size) {
        .Bi => "2",
        .Tri => "3",
        .Quad => "4",
    };
}

/// Returns the WGSL spelling of an `AddressSpace`.
pub fn addressSpaceToWgsl(space: AddressSpace): string {
    return switch (space) {
        .Function => "function",
        .Private => "private",
        .WorkGroup => "workgroup",
        .Uniform => "uniform",
        .Storage => "storage",
        .Handle => "handle",
        .Immediate => "immediate",
        .TaskPayload => "task_payload",
        .RayPayload => "ray_payload",
        .IncomingRayPayload => "incoming_ray_payload",
    };
}

/// Returns the WGSL spelling of a `StorageAccess` mode.
pub fn storageAccessToWgsl(access: StorageAccess): string {
    if (access.contains(StorageAccess.LOAD) && access.contains(StorageAccess.STORE)) {
        return "read_write";
    }
    if (access.contains(StorageAccess.STORE)) {
        return "write";
    }
    if (access.contains(StorageAccess.ATOMIC)) {
        return "atomic";
    }
    return "read";
}

/// Returns the WGSL spelling of an `Interpolation`.
pub fn interpolationToWgsl(interp: Interpolation): string {
    return switch (interp) {
        .Perspective => "perspective",
        .Linear => "linear",
        .Flat => "flat",
        .PerVertex => "per_vertex",
    };
}

/// Returns the WGSL spelling of a `Sampling`.
pub fn samplingToWgsl(samp: Sampling): string {
    return switch (samp) {
        .Center => "center",
        .Centroid => "centroid",
        .Sample => "sample",
        .First => "first",
        .Either => "either",
    };
}

/// Returns the WGSL spelling of a `StorageFormat`.
pub fn storageFormatToWgsl(fmt: StorageFormat): string {
    return switch (fmt) {
        .R8Unorm => "r8unorm",
        .R8Snorm => "r8snorm",
        .R8Uint => "r8uint",
        .R8Sint => "r8sint",
        .R16Uint => "r16uint",
        .R16Sint => "r16sint",
        .R16Float => "r16float",
        .Rg8Unorm => "rg8unorm",
        .Rg8Snorm => "rg8snorm",
        .Rg8Uint => "rg8uint",
        .Rg8Sint => "rg8sint",
        .R32Uint => "r32uint",
        .R32Sint => "r32sint",
        .R32Float => "r32float",
        .Rg16Uint => "rg16uint",
        .Rg16Sint => "rg16sint",
        .Rg16Float => "rg16float",
        .Rgba8Unorm => "rgba8unorm",
        .Rgba8Snorm => "rgba8snorm",
        .Rgba8Uint => "rgba8uint",
        .Rgba8Sint => "rgba8sint",
        .Bgra8Unorm => "bgra8unorm",
        .Rgb10a2Uint => "rgb10a2uint",
        .Rgb10a2Unorm => "rgb10a2unorm",
        .Rg11b10Ufloat => "rg11b10ufloat",
        .R64Uint => "r64uint",
        .Rg32Uint => "rg32uint",
        .Rg32Sint => "rg32sint",
        .Rg32Float => "rg32float",
        .Rgba16Uint => "rgba16uint",
        .Rgba16Sint => "rgba16sint",
        .Rgba16Float => "rgba16float",
        .Rgba32Uint => "rgba32uint",
        .Rgba32Sint => "rgba32sint",
        .Rgba32Float => "rgba32float",
        .R16Unorm => "r16unorm",
        .R16Snorm => "r16snorm",
        .Rg16Unorm => "rg16unorm",
        .Rg16Snorm => "rg16snorm",
        .Rgba16Unorm => "rgba16unorm",
        .Rgba16Snorm => "rgba16snorm",
    };
}

/// Returns the WGSL spelling of a `BuiltIn`.
pub fn builtInToWgsl(b: BuiltIn): string {
    return switch (b) {
        .Position => "position",
        .ViewIndex => "view_index",
        .BaseInstance => "base_instance",
        .BaseVertex => "base_vertex",
        .ClipDistances => "clip_distances",
        .CullDistance => "cull_distance",
        .InstanceIndex => "instance_index",
        .PointSize => "point_size",
        .VertexIndex => "vertex_index",
        .DrawIndex => "draw_index",
        .FragDepth => "frag_depth",
        .PointCoord => "point_coord",
        .FrontFacing => "front_facing",
        .PrimitiveIndex => "primitive_index",
        .Barycentric => "barycentric",
        .SampleIndex => "sample_index",
        .SampleMask => "sample_mask",
        .GlobalInvocationId => "global_invocation_id",
        .LocalInvocationId => "local_invocation_id",
        .LocalInvocationIndex => "local_invocation_index",
        .WorkGroupId => "workgroup_id",
        .WorkGroupSize => "workgroup_size",
        .NumWorkGroups => "num_workgroups",
        .NumSubgroups => "num_subgroups",
        .SubgroupId => "subgroup_id",
        .SubgroupSize => "subgroup_size",
        .SubgroupInvocationId => "subgroup_invocation_id",
        .MeshTaskSize => "mesh_task_size",
        .CullPrimitive => "cull_primitive",
        .PointIndex => "point_index",
        .LineIndices => "line_indices",
        .TriangleIndices => "triangle_indices",
        .VertexCount => "vertex_count",
        .Vertices => "vertices",
        .PrimitiveCount => "primitive_count",
        .Primitives => "primitives",
        .RayInvocationId => "ray_invocation_id",
        .NumRayInvocations => "num_ray_invocations",
        .InstanceCustomData => "instance_custom_data",
        .GeometryIndex => "geometry_index",
        .WorldRayOrigin => "world_ray_origin",
        .WorldRayDirection => "world_ray_direction",
        .ObjectRayOrigin => "object_ray_origin",
        .ObjectRayDirection => "object_ray_direction",
        .RayTmin => "ray_tmin",
        .RayTCurrentMax => "ray_t_current_max",
        .ObjectToWorld => "object_to_world",
        .WorldToObject => "world_to_object",
        .HitKind => "hit_kind",
        .HitBarycentrics => "hit_barycentrics",
    };
}

/// Returns the WGSL spelling of a `MathFunction`.
pub fn mathFunctionToWgsl(fun: MathFunction): string {
    return switch (fun) {
        .Abs => "abs",
        .Min => "min",
        .Max => "max",
        .Clamp => "clamp",
        .Saturate => "saturate",
        .Cos => "cos",
        .Cosh => "cosh",
        .Sin => "sin",
        .Sinh => "sinh",
        .Tan => "tan",
        .Tanh => "tanh",
        .Acos => "acos",
        .Asin => "asin",
        .Atan => "atan",
        .Atan2 => "atan2",
        .Asinh => "asinh",
        .Acosh => "acosh",
        .Atanh => "atanh",
        .Radians => "radians",
        .Degrees => "degrees",
        .Ceil => "ceil",
        .Floor => "floor",
        .Round => "round",
        .Fract => "fract",
        .Trunc => "trunc",
        .Modf => "modf",
        .Frexp => "frexp",
        .Ldexp => "ldexp",
        .Exp => "exp",
        .Exp2 => "exp2",
        .Log => "log",
        .Log2 => "log2",
        .Pow => "pow",
        .Dot => "dot",
        .Dot4I8Packed => "dot4I8Packed",
        .Dot4U8Packed => "dot4U8Packed",
        .Outer => "outerProduct",
        .Cross => "cross",
        .Distance => "distance",
        .Length => "length",
        .Normalize => "normalize",
        .FaceForward => "faceForward",
        .Reflect => "reflect",
        .Refract => "refract",
        .Sign => "sign",
        .Fma => "fma",
        .Mix => "mix",
        .Step => "step",
        .SmoothStep => "smoothstep",
        .Sqrt => "sqrt",
        .InverseSqrt => "inverseSqrt",
        .Inverse => "inverse",
        .Transpose => "transpose",
        .Determinant => "determinant",
        .QuantizeToF16 => "quantizeToF16",
        .CountTrailingZeros => "countTrailingZeros",
        .CountLeadingZeros => "countLeadingZeros",
        .CountOneBits => "countOneBits",
        .ReverseBits => "reverseBits",
        .ExtractBits => "extractBits",
        .InsertBits => "insertBits",
        .FirstTrailingBit => "firstTrailingBit",
        .FirstLeadingBit => "firstLeadingBit",
        .Pack4x8snorm => "pack4x8snorm",
        .Pack4x8unorm => "pack4x8unorm",
        .Pack2x16snorm => "pack2x16snorm",
        .Pack2x16unorm => "pack2x16unorm",
        .Pack2x16float => "pack2x16float",
        .Pack4xI8 => "pack4xI8",
        .Pack4xU8 => "pack4xU8",
        .Pack4xI8Clamp => "pack4xI8Clamp",
        .Pack4xU8Clamp => "pack4xU8Clamp",
        .Unpack4x8snorm => "unpack4x8snorm",
        .Unpack4x8unorm => "unpack4x8unorm",
        .Unpack2x16snorm => "unpack2x16snorm",
        .Unpack2x16unorm => "unpack2x16unorm",
        .Unpack2x16float => "unpack2x16float",
        .Unpack4xI8 => "unpack4xI8",
        .Unpack4xU8 => "unpack4xU8",
    };
}

/// Returns the WGSL spelling of a `RelationalFunction`.
pub fn relationalFunctionToWgsl(fun: RelationalFunction): string {
    return switch (fun) {
        .All => "all",
        .Any => "any",
        .IsNan => "isNan",
        .IsInf => "isInf",
    };
}

/// Returns the WGSL spelling of a `UnaryOperator`.
pub fn unaryOpToWgsl(op: UnaryOperator): string {
    return op.toStr();
}

/// Returns the WGSL spelling of a `BinaryOperator`.
pub fn binaryOpToWgsl(op: BinaryOperator): string {
    return op.toStr();
}

/// Returns the WGSL spelling of an `ImageDimension`.
pub fn imageDimensionToWgsl(dim: ImageDimension): string {
    return switch (dim) {
        .D1 => "1d",
        .D2 => "2d",
        .D3 => "3d",
        .Cube => "cube",
    };
}

/// Returns the canonical name for a `PredeclaredType`.
/// Mirrors `naga::common::predeclared`.
pub fn predeclaredTypeName(ty: PredeclaredType): string {
    return switch (ty) {
        .AtomicCompareExchangeWeakResult(s) => switch (s.kind) {
            .Sint => "__atomic_compare_exchange_result_i32",
            .Uint => "__atomic_compare_exchange_result_u32",
            else => "__atomic_compare_exchange_result",
        },
        .ModfResult { size, scalar } => blk: {
            const is_f16 = scalar.width == 2;
            if (vs := size) {
                break :blk switch (vs) {
                    .Bi => if (is_f16) "__modf_result_vec2_f16" else "__modf_result_vec2_f32",
                    .Tri => if (is_f16) "__modf_result_vec3_f16" else "__modf_result_vec3_f32",
                    .Quad => if (is_f16) "__modf_result_vec4_f16" else "__modf_result_vec4_f32",
                };
            }
            break :blk if (is_f16) "__modf_result_f16" else "__modf_result_f32";
        },
        .FrexpResult { size, scalar } => blk: {
            const is_f16 = scalar.width == 2;
            if (vs := size) {
                break :blk switch (vs) {
                    .Bi => if (is_f16) "__frexp_result_vec2_f16" else "__frexp_result_vec2_f32",
                    .Tri => if (is_f16) "__frexp_result_vec3_f16" else "__frexp_result_vec3_f32",
                    .Quad => if (is_f16) "__frexp_result_vec4_f16" else "__frexp_result_vec4_f32",
                };
            }
            break :blk if (is_f16) "__frexp_result_f16" else "__frexp_result_f32";
        },
    };
}

/// Formats a `TypeInner` in WGSL syntax into an allocated string.
/// Mirrors `naga::common::wgsl::TypeContext::write_type_inner`.
pub fn formatTypeInnerWgsl(
    allocator: std.mem.Allocator,
    inner: TypeInner,
    types: *const UniqueArena(Type),
): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    try writeTypeInnerWgsl(allocator, &out, inner, types);
    return out.toOwnedSlice();
}

/// Appends the WGSL representation of `inner` to `out`.
pub fn writeTypeInnerWgsl(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    inner: TypeInner,
    types: *const UniqueArena(Type),
): void! {
    switch (inner) {
        .Scalar(s) => try out.appendSlice(scalarToWgsl(s)),
        .Vector { size, scalar } => {
            try out.appendFmt("{s}<{s}>", [vectorSizeToWgsl(size), scalarToWgsl(scalar)]);
        },
        .Matrix { columns, rows, scalar } => {
            try out.appendFmt("mat{s}x{s}<{s}>", [vectorSizeStr(columns), vectorSizeStr(rows), scalarToWgsl(scalar)]);
        },
        .CooperativeMatrix { columns, rows, scalar, role } => {
            const role_str = switch (role) {
                .A => "A",
                .B => "B",
                .C => "C",
            };
            try out.appendFmt("coop_mat{d}x{d}<{s}, {s}>", [columns.asU32(), rows.asU32(), scalarToWgsl(scalar), role_str]);
        },
        .Atomic(s) => {
            try out.appendFmt("atomic<{s}>", [scalarToWgsl(s)]);
        },
        .Pointer { base, space } => {
            try out.appendFmt("ptr<{s}, ", [addressSpaceToWgsl(space)]);
            try writeTypeHandleWgsl(allocator, out, base, types);
            switch (space) {
                .Storage { access } => try out.appendFmt(", {s}>", [storageAccessToWgsl(access)]),
                else => try out.appendByte('>'),
            }
        },
        .ValuePointer { size, scalar, space } => {
            try out.appendFmt("ptr<{s}, ", [addressSpaceToWgsl(space)]);
            if (vs := size) {
                try out.appendFmt("{s}<{s}>", [vectorSizeToWgsl(vs), scalarToWgsl(scalar)]);
            } else {
                try out.appendSlice(scalarToWgsl(scalar));
            }
            switch (space) {
                .Storage { access } => try out.appendFmt(", {s}>", [storageAccessToWgsl(access)]),
                else => try out.appendByte('>'),
            }
        },
        .Array { base, size } => {
            try out.appendSlice("array<");
            try writeTypeHandleWgsl(allocator, out, base, types);
            switch (size) {
                .Constant(n) => try out.appendFmt(", {d}>", [n]),
                .Pending(ov) => try out.appendFmt(", override_{d}>", [ov.raw()]),
                .Dynamic => try out.appendByte('>'),
            }
        },
        .Struct => try out.appendSlice("struct"),
        .Image { dim, arrayed, class: img_class } => {
            const dim_s = imageDimensionToWgsl(dim);
            const arr_s = if (arrayed) "_array" else "";
            switch (img_class) {
                .Sampled { kind, multi } => {
                    const ms = if (multi) "multisampled_" else "";
                    const sc = switch (kind) {
                        .Sint => "i32",
                        .Uint => "u32",
                        else => "f32",
                    };
                    try out.appendFmt("texture_{s}{s}{s}<{s}>", [ms, dim_s, arr_s, sc]);
                },
                .Depth { multi } => {
                    const ms = if (multi) "multisampled_" else "";
                    try out.appendFmt("texture_depth_{s}{s}{s}", [ms, dim_s, arr_s]);
                },
                .External => try out.appendSlice("texture_external"),
                .Storage { format, access } => {
                    try out.appendFmt(
                        "texture_storage_{s}{s}<{s}, {s}>",
                        [dim_s, arr_s, storageFormatToWgsl(format), storageAccessToWgsl(access)],
                    );
                },
            }
        },
        .Sampler { comparison } => {
            try out.appendSlice(if (comparison) "sampler_comparison" else "sampler");
        },
        .AccelerationStructure { vertex_return } => {
            try out.appendSlice(if (vertex_return) "acceleration_structure<vertex_return>" else "acceleration_structure");
        },
        .RayQuery { vertex_return } => {
            try out.appendSlice(if (vertex_return) "ray_query<vertex_return>" else "ray_query");
        },
        .HitObject => try out.appendSlice("hit_object"),
        .BindingArray { base, size } => {
            try out.appendSlice("binding_array<");
            try writeTypeHandleWgsl(allocator, out, base, types);
            switch (size) {
                .Constant(n) => try out.appendFmt(", {d}>", [n]),
                .Pending(ov) => try out.appendFmt(", override_{d}>", [ov.raw()]),
                .Dynamic => try out.appendByte('>'),
            }
        },
    }
}

/// Appends the WGSL representation of a `Handle(Type)` to `out`.
pub fn writeTypeHandleWgsl(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    handle: Handle(Type),
    types: *const UniqueArena(Type),
): void! {
    const ty = types.get(handle);
    if (name := ty.name) {
        try out.appendSlice(name);
        return;
    }
    try writeTypeInnerWgsl(allocator, out, ty.inner, types);
}

/// Formats a `Literal` into a WGSL-compatible string.
pub fn formatLiteralWgsl(allocator: std.mem.Allocator, lit: Literal): ([]u8)! {
    return switch (lit) {
        .F64(v) => std.fmt.allocPrint(allocator, "{d}", [v]),
        .F32(v) => std.fmt.allocPrint(allocator, "{d}f", [v]),
        .F16(v) => std.fmt.allocPrint(allocator, "{d}h", [f32(v)]),
        .U16(v) => std.fmt.allocPrint(allocator, "{d}u", [v]),
        .I16(v) => std.fmt.allocPrint(allocator, "{d}i", [v]),
        .U32(v) => std.fmt.allocPrint(allocator, "{d}u", [v]),
        .I32(v) => std.fmt.allocPrint(allocator, "{d}i", [v]),
        .U64(v) => std.fmt.allocPrint(allocator, "{d}lu", [v]),
        .I64(v) => std.fmt.allocPrint(allocator, "{d}li", [v]),
        .Bool(v) => unsafe { allocator.dupe(u8, if (v) "true" else "false") },
        .AbstractInt(v) => std.fmt.allocPrint(allocator, "{d}", [v]),
        .AbstractFloat(v) => std.fmt.allocPrint(allocator, "{d}", [v]),
    };
}

/// Returns the list of all concrete integer scalar types (`i32`, `u32`, `i64`, `u64`).
pub const CONCRETE_INT_SCALARS: [4]Scalar = [
    Scalar.I32,
    Scalar.U32,
    Scalar.I64,
    Scalar.U64,
];

/// Returns the list of all concrete float scalar types (`f16`, `f32`, `f64`).
pub const CONCRETE_FLOAT_SCALARS: [3]Scalar = [
    Scalar.F16,
    Scalar.F32,
    Scalar.F64,
];

/// Returns all three vector sizes (`Bi`, `Tri`, `Quad`).
pub const VECTOR_SIZES: [3]VectorSize = [.Bi, .Tri, .Quad];

/// Returns the string name of a `ShaderStage`.
pub fn shaderStageName(stage: ShaderStage): string {
    return stage.toWgslAttribute();
}

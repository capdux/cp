// WGSL string-to-IR conversion tables: scalars, predeclared types, type generators,
// built-ins, interpolation, sampling, storage formats, address spaces, access modes,
// relational/math/derivative/subgroup/atomic/texture/diagnostic functions.
// Ported from `naga-31.0.1/src/front/wgsl/parse/conv.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import {
    AddressSpace,
    StorageAccess,
    BuiltIn,
    VectorSize,
    CooperativeSize,
    CooperativeRole,
    Scalar,
    ScalarKind,
    Interpolation,
    Sampling,
    ImageDimension,
    StorageFormat,
    ImageClass,
    TypeInner,
} from "./ir_types.cp";
import {
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SwizzleComponent,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import {
    ShaderStage,
    ConservativeDepth,
    Severity,
    StandardFilterableTriggeringRule,
} from "./ir_stmt.cp";
import {
    EnableExtensions,
    ImplementedEnableExtension,
    EnableExtension,
} from "./front_wgsl_ast.cp";

// ============================================================================
// Result / Mapping Helper Structs
// ============================================================================

/// Result of a conversion that may fail with an unknown identifier or missing enable-extension.
pub fn ConvResult(comptime T: type): type {
    return union(enum) {
        Ok: T,
        Unknown,
        MissingExtension: ImplementedEnableExtension,
    };
}

/// Derivative axis + control pair.
pub struct DerivativePair {
    axis: DerivativeAxis,
    ctrl: DerivativeControl,
}

/// Subgroup operation + collective operation pair.
pub struct SubgroupOpPair {
    op: SubgroupOperation,
    collective: CollectiveOperation,
}

/// Parsed swizzle pattern (1..4 components).
pub struct SwizzlePattern {
    len: u8,
    components: [4]SwizzleComponent,

    fn vectorSize(): VectorSize? {
        return switch (_.len) {
            2 => .Bi,
            3 => .Tri,
            4 => .Quad,
            else => null,
        };
    }
}

/// Predeclared WGSL type generator (accepts `<...>` template arguments).
/// Mirrors `naga::front::wgsl::parse::conv::TypeGenerator`.
pub enum TypeGenerator {
    Vector: {
        size: VectorSize,
    },
    Matrix: {
        columns: VectorSize,
        rows: VectorSize,
    },
    Array,
    Atomic,
    Pointer,
    SampledTexture: {
        dim: ImageDimension,
        arrayed: bool,
        multi: bool,
    },
    StorageTexture: {
        dim: ImageDimension,
        arrayed: bool,
    },
    BindingArray,
    AccelerationStructure,
    RayQuery,
    HitObject,
    CooperativeMatrix: {
        columns: CooperativeSize,
        rows: CooperativeSize,
    },
}

/// A predeclared WGSL type or type generator.
/// Mirrors `naga::front::wgsl::parse::conv::PredeclaredType`.
pub enum PredeclaredType {
    TypeInner: TypeInner,
    RayDesc,
    RayIntersection,
    TypeGenerator: TypeGenerator,
}

/// Category of WGSL built-in function name for lowering dispatch.
pub enum BuiltinFuncKind: u8 {
    Math = 0,
    Relational = 1,
    Derivative = 2,
    SubgroupCollective = 3,
    SubgroupOther = 4,
    Atomic = 5,
    Texture = 6,
    Barrier = 7,
    Select = 8,
    ArrayLength = 9,
    WorkgroupUniformLoad = 10,
    RayQuery = 11,
    Cooperative = 12,
    Other = 13,
}

/// Texture built-in operation classification.
pub enum TextureBuiltinKind: u8 {
    Sample = 0,
    SampleBias = 1,
    SampleCompare = 2,
    SampleCompareLevel = 3,
    SampleGrad = 4,
    SampleLevel = 5,
    SampleBaseClampToEdge = 6,
    Gather = 7,
    GatherCompare = 8,
    Load = 9,
    Store = 10,
    Dimensions = 11,
    NumLayers = 12,
    NumLevels = 13,
    NumSamples = 14,
}

/// Barrier built-in classification.
pub enum BarrierBuiltinKind: u8 {
    StorageBarrier = 0,
    WorkgroupBarrier = 1,
    TextureBarrier = 2,
    SubgroupBarrier = 3,
}

/// Ray query built-in classification.
pub enum RayQueryBuiltinKind: u8 {
    Initialize = 0,
    Proceed = 1,
    Terminate = 2,
    GetCommittedIntersection = 3,
    GetCandidateIntersection = 4,
    GenerateIntersection = 5,
    ConfirmIntersection = 6,
    GetCommittedVertexPositions = 7,
    GetCandidateVertexPositions = 8,
}

/// Subgroup non-collective built-in classification.
pub enum SubgroupOtherBuiltinKind: u8 {
    Ballot = 0,
    Broadcast = 1,
    BroadcastFirst = 2,
    Shuffle = 3,
    ShuffleXor = 4,
    ShuffleUp = 5,
    ShuffleDown = 6,
    QuadBroadcast = 7,
    QuadSwapX = 8,
    QuadSwapY = 9,
    QuadSwapDiagonal = 10,
    Elect = 11,
}

// ============================================================================
// Address Space, Access Mode, Ray Flag, Cooperative Role
// ============================================================================

/// Maps a WGSL address space keyword to Naga IR `AddressSpace`.
/// Mirrors `map_address_space`.
pub fn mapAddressSpace(word: string, enable_extensions: EnableExtensions): ConvResult(AddressSpace) {
    if (std.mem.eql(u8, word, "private")) {
        return .Ok(.Private);
    }
    if (std.mem.eql(u8, word, "workgroup")) {
        return .Ok(.WorkGroup);
    }
    if (std.mem.eql(u8, word, "uniform")) {
        return .Ok(.Uniform);
    }
    if (std.mem.eql(u8, word, "storage")) {
        return .Ok(.Storage { access: StorageAccess.LOAD });
    }
    if (std.mem.eql(u8, word, "immediate") || std.mem.eql(u8, word, "push_constant")) {
        return .Ok(.Immediate);
    }
    if (std.mem.eql(u8, word, "function")) {
        return .Ok(.Function);
    }
    if (std.mem.eql(u8, word, "task_payload")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        return .Ok(.TaskPayload);
    }
    if (std.mem.eql(u8, word, "ray_payload")) {
        if (!enable_extensions.contains(.WgpuRayTracingPipeline)) {
            return .MissingExtension(.WgpuRayTracingPipeline);
        }
        return .Ok(.RayPayload);
    }
    if (std.mem.eql(u8, word, "incoming_ray_payload")) {
        if (!enable_extensions.contains(.WgpuRayTracingPipeline)) {
            return .MissingExtension(.WgpuRayTracingPipeline);
        }
        return .Ok(.IncomingRayPayload);
    }
    return .Unknown;
}

/// Maps a WGSL access mode keyword (`read`, `write`, `read_write`, `atomic`) to `StorageAccess`.
/// Mirrors `map_access_mode`.
pub fn mapAccessMode(word: string): StorageAccess? {
    if (std.mem.eql(u8, word, "read")) {
        return StorageAccess.LOAD;
    }
    if (std.mem.eql(u8, word, "write")) {
        return StorageAccess.STORE;
    }
    if (std.mem.eql(u8, word, "read_write")) {
        return StorageAccess.LOAD_STORE;
    }
    if (std.mem.eql(u8, word, "atomic")) {
        return StorageAccess{ bits: StorageAccess.LOAD.bits | StorageAccess.STORE.bits | StorageAccess.ATOMIC.bits };
    }
    return null;
}

/// Validates a WGSL ray query flag (`vertex_return`).
/// Mirrors `map_ray_flag`.
pub fn mapRayFlag(word: string, enable_extensions: EnableExtensions): ConvResult(bool) {
    if (std.mem.eql(u8, word, "vertex_return")) {
        if (!enable_extensions.contains(.WgpuRayQueryVertexReturn)) {
            return .MissingExtension(.WgpuRayQueryVertexReturn);
        }
        return .Ok(true);
    }
    return .Unknown;
}

/// Maps a cooperative matrix role (`A`, `B`, `C`).
/// Mirrors `map_cooperative_role`.
pub fn mapCooperativeRole(word: string): CooperativeRole? {
    if (std.mem.eql(u8, word, "A")) {
        return .A;
    }
    if (std.mem.eql(u8, word, "B")) {
        return .B;
    }
    if (std.mem.eql(u8, word, "C")) {
        return .C;
    }
    return null;
}

// ============================================================================
// BuiltIn, Interpolation, Sampling, StorageFormat, ConservativeDepth
// ============================================================================

/// Maps a WGSL `@builtin(...)` identifier to Naga IR `BuiltIn`.
/// Mirrors `map_built_in`.
pub fn mapBuiltIn(word: string, enable_extensions: EnableExtensions): ConvResult(BuiltIn) {
    let built_in: BuiltIn = undefined;
    if (std.mem.eql(u8, word, "position")) {
        built_in = .Position { invariant: false };
    } else if (std.mem.eql(u8, word, "vertex_index")) {
        built_in = .VertexIndex;
    } else if (std.mem.eql(u8, word, "instance_index")) {
        built_in = .InstanceIndex;
    } else if (std.mem.eql(u8, word, "view_index")) {
        built_in = .ViewIndex;
    } else if (std.mem.eql(u8, word, "clip_distances")) {
        if (!enable_extensions.contains(.ClipDistances)) {
            return .MissingExtension(.ClipDistances);
        }
        built_in = .ClipDistances;
    } else if (std.mem.eql(u8, word, "front_facing")) {
        built_in = .FrontFacing;
    } else if (std.mem.eql(u8, word, "frag_depth")) {
        built_in = .FragDepth;
    } else if (std.mem.eql(u8, word, "primitive_index")) {
        if (!enable_extensions.contains(.PrimitiveIndex)) {
            return .MissingExtension(.PrimitiveIndex);
        }
        built_in = .PrimitiveIndex;
    } else if (std.mem.eql(u8, word, "draw_index")) {
        if (!enable_extensions.contains(.DrawIndex)) {
            return .MissingExtension(.DrawIndex);
        }
        built_in = .DrawIndex;
    } else if (std.mem.eql(u8, word, "barycentric")) {
        built_in = .Barycentric { perspective: true };
    } else if (std.mem.eql(u8, word, "barycentric_no_perspective")) {
        built_in = .Barycentric { perspective: false };
    } else if (std.mem.eql(u8, word, "sample_index")) {
        built_in = .SampleIndex;
    } else if (std.mem.eql(u8, word, "sample_mask")) {
        built_in = .SampleMask;
    } else if (std.mem.eql(u8, word, "global_invocation_id")) {
        built_in = .GlobalInvocationId;
    } else if (std.mem.eql(u8, word, "local_invocation_id")) {
        built_in = .LocalInvocationId;
    } else if (std.mem.eql(u8, word, "local_invocation_index")) {
        built_in = .LocalInvocationIndex;
    } else if (std.mem.eql(u8, word, "workgroup_id")) {
        built_in = .WorkGroupId;
    } else if (std.mem.eql(u8, word, "num_workgroups")) {
        built_in = .NumWorkGroups;
    } else if (std.mem.eql(u8, word, "num_subgroups")) {
        built_in = .NumSubgroups;
    } else if (std.mem.eql(u8, word, "subgroup_id")) {
        built_in = .SubgroupId;
    } else if (std.mem.eql(u8, word, "subgroup_size")) {
        built_in = .SubgroupSize;
    } else if (std.mem.eql(u8, word, "subgroup_invocation_id")) {
        built_in = .SubgroupInvocationId;
    } else if (std.mem.eql(u8, word, "cull_primitive")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .CullPrimitive;
    } else if (std.mem.eql(u8, word, "point_index")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .PointIndex;
    } else if (std.mem.eql(u8, word, "line_indices")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .LineIndices;
    } else if (std.mem.eql(u8, word, "triangle_indices")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .TriangleIndices;
    } else if (std.mem.eql(u8, word, "mesh_task_size")) {
        built_in = .MeshTaskSize;
    } else if (std.mem.eql(u8, word, "vertex_count")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .VertexCount;
    } else if (std.mem.eql(u8, word, "vertices")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .Vertices;
    } else if (std.mem.eql(u8, word, "primitive_count")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .PrimitiveCount;
    } else if (std.mem.eql(u8, word, "primitives")) {
        if (!enable_extensions.contains(.WgpuMeshShader)) {
            return .MissingExtension(.WgpuMeshShader);
        }
        built_in = .Primitives;
    } else if (std.mem.eql(u8, word, "ray_invocation_id")) {
        built_in = .RayInvocationId;
    } else if (std.mem.eql(u8, word, "num_ray_invocations")) {
        built_in = .NumRayInvocations;
    } else if (std.mem.eql(u8, word, "instance_custom_data")) {
        built_in = .InstanceCustomData;
    } else if (std.mem.eql(u8, word, "geometry_index")) {
        built_in = .GeometryIndex;
    } else if (std.mem.eql(u8, word, "world_ray_origin")) {
        built_in = .WorldRayOrigin;
    } else if (std.mem.eql(u8, word, "world_ray_direction")) {
        built_in = .WorldRayDirection;
    } else if (std.mem.eql(u8, word, "object_ray_origin")) {
        built_in = .ObjectRayOrigin;
    } else if (std.mem.eql(u8, word, "object_ray_direction")) {
        built_in = .ObjectRayDirection;
    } else if (std.mem.eql(u8, word, "ray_t_min")) {
        built_in = .RayTmin;
    } else if (std.mem.eql(u8, word, "ray_t_current_max")) {
        built_in = .RayTCurrentMax;
    } else if (std.mem.eql(u8, word, "object_to_world")) {
        built_in = .ObjectToWorld;
    } else if (std.mem.eql(u8, word, "world_to_object")) {
        built_in = .WorldToObject;
    } else if (std.mem.eql(u8, word, "hit_kind")) {
        built_in = .HitKind;
    } else if (std.mem.eql(u8, word, "hit_barycentrics")) {
        built_in = .HitBarycentrics;
    } else {
        return .Unknown;
    }
    return .Ok(built_in);
}

/// Maps a WGSL interpolation type (`linear`, `flat`, `perspective`, `per_vertex`).
/// Mirrors `map_interpolation`.
pub fn mapInterpolation(word: string, enable_extensions: EnableExtensions): ConvResult(Interpolation) {
    if (std.mem.eql(u8, word, "linear")) {
        return .Ok(.Linear);
    }
    if (std.mem.eql(u8, word, "flat")) {
        return .Ok(.Flat);
    }
    if (std.mem.eql(u8, word, "perspective")) {
        return .Ok(.Perspective);
    }
    if (std.mem.eql(u8, word, "per_vertex")) {
        if (!enable_extensions.contains(.WgpuPerVertex)) {
            return .MissingExtension(.WgpuPerVertex);
        }
        return .Ok(.PerVertex);
    }
    return .Unknown;
}

/// Maps a WGSL interpolation sampling qualifier (`center`, `centroid`, `sample`, `first`, `either`).
/// Mirrors `map_sampling`.
pub fn mapSampling(word: string): Sampling? {
    if (std.mem.eql(u8, word, "center")) {
        return .Center;
    }
    if (std.mem.eql(u8, word, "centroid")) {
        return .Centroid;
    }
    if (std.mem.eql(u8, word, "sample")) {
        return .Sample;
    }
    if (std.mem.eql(u8, word, "first")) {
        return .First;
    }
    if (std.mem.eql(u8, word, "either")) {
        return .Either;
    }
    return null;
}

/// Maps a WGSL texel format name (`rgba8unorm`, `r32float`, etc.) to `StorageFormat`.
/// Mirrors `map_storage_format`.
pub fn mapStorageFormat(word: string): StorageFormat? {
    if (std.mem.eql(u8, word, "r8unorm")) return .R8Unorm;
    if (std.mem.eql(u8, word, "r8snorm")) return .R8Snorm;
    if (std.mem.eql(u8, word, "r8uint")) return .R8Uint;
    if (std.mem.eql(u8, word, "r8sint")) return .R8Sint;
    if (std.mem.eql(u8, word, "r16unorm")) return .R16Unorm;
    if (std.mem.eql(u8, word, "r16snorm")) return .R16Snorm;
    if (std.mem.eql(u8, word, "r16uint")) return .R16Uint;
    if (std.mem.eql(u8, word, "r16sint")) return .R16Sint;
    if (std.mem.eql(u8, word, "r16float")) return .R16Float;
    if (std.mem.eql(u8, word, "rg8unorm")) return .Rg8Unorm;
    if (std.mem.eql(u8, word, "rg8snorm")) return .Rg8Snorm;
    if (std.mem.eql(u8, word, "rg8uint")) return .Rg8Uint;
    if (std.mem.eql(u8, word, "rg8sint")) return .Rg8Sint;
    if (std.mem.eql(u8, word, "r32uint")) return .R32Uint;
    if (std.mem.eql(u8, word, "r32sint")) return .R32Sint;
    if (std.mem.eql(u8, word, "r32float")) return .R32Float;
    if (std.mem.eql(u8, word, "rg16unorm")) return .Rg16Unorm;
    if (std.mem.eql(u8, word, "rg16snorm")) return .Rg16Snorm;
    if (std.mem.eql(u8, word, "rg16uint")) return .Rg16Uint;
    if (std.mem.eql(u8, word, "rg16sint")) return .Rg16Sint;
    if (std.mem.eql(u8, word, "rg16float")) return .Rg16Float;
    if (std.mem.eql(u8, word, "rgba8unorm")) return .Rgba8Unorm;
    if (std.mem.eql(u8, word, "rgba8snorm")) return .Rgba8Snorm;
    if (std.mem.eql(u8, word, "rgba8uint")) return .Rgba8Uint;
    if (std.mem.eql(u8, word, "rgba8sint")) return .Rgba8Sint;
    if (std.mem.eql(u8, word, "rgb10a2uint")) return .Rgb10a2Uint;
    if (std.mem.eql(u8, word, "rgb10a2unorm")) return .Rgb10a2Unorm;
    if (std.mem.eql(u8, word, "rg11b10ufloat")) return .Rg11b10Ufloat;
    if (std.mem.eql(u8, word, "r64uint")) return .R64Uint;
    if (std.mem.eql(u8, word, "rg32uint")) return .Rg32Uint;
    if (std.mem.eql(u8, word, "rg32sint")) return .Rg32Sint;
    if (std.mem.eql(u8, word, "rg32float")) return .Rg32Float;
    if (std.mem.eql(u8, word, "rgba16unorm")) return .Rgba16Unorm;
    if (std.mem.eql(u8, word, "rgba16snorm")) return .Rgba16Snorm;
    if (std.mem.eql(u8, word, "rgba16uint")) return .Rgba16Uint;
    if (std.mem.eql(u8, word, "rgba16sint")) return .Rgba16Sint;
    if (std.mem.eql(u8, word, "rgba16float")) return .Rgba16Float;
    if (std.mem.eql(u8, word, "rgba32uint")) return .Rgba32Uint;
    if (std.mem.eql(u8, word, "rgba32sint")) return .Rgba32Sint;
    if (std.mem.eql(u8, word, "rgba32float")) return .Rgba32Float;
    if (std.mem.eql(u8, word, "bgra8unorm")) return .Bgra8Unorm;
    return null;
}

/// Maps a WGSL `@early_depth_test(...)` conservative depth mode.
/// Mirrors `map_conservative_depth`.
pub fn mapConservativeDepth(word: string): ConservativeDepth? {
    if (std.mem.eql(u8, word, "greater_equal")) return .GreaterEqual;
    if (std.mem.eql(u8, word, "less_equal")) return .LessEqual;
    if (std.mem.eql(u8, word, "unchanged")) return .Unchanged;
    return null;
}

/// Maps a WGSL diagnostic severity control (`error`, `warning`, `info`, `off`).
pub fn mapDiagnosticSeverity(word: string): Severity? {
    if (std.mem.eql(u8, word, "error")) return .Error;
    if (std.mem.eql(u8, word, "warning")) return .Warning;
    if (std.mem.eql(u8, word, "info")) return .Info;
    if (std.mem.eql(u8, word, "off")) return .Off;
    return null;
}

/// Maps a standard WGSL diagnostic triggering rule name (`derivative_uniformity`, etc.).
pub fn mapStandardTriggeringRule(word: string): StandardFilterableTriggeringRule? {
    if (std.mem.eql(u8, word, "derivative_uniformity")) {
        return .DerivativeUniformity;
    }
    return null;
}

/// Maps a WGSL shader stage attribute name (`vertex`, `fragment`, `compute`, etc.).
pub fn mapShaderStage(word: string): ShaderStage? {
    if (std.mem.eql(u8, word, "vertex")) return .Vertex;
    if (std.mem.eql(u8, word, "fragment")) return .Fragment;
    if (std.mem.eql(u8, word, "compute")) return .Compute;
    if (std.mem.eql(u8, word, "task")) return .Task;
    if (std.mem.eql(u8, word, "mesh")) return .Mesh;
    return null;
}

// ============================================================================
// Scalar & Predeclared Types / Type Generators
// ============================================================================

/// Maps a WGSL scalar type name (`bool`, `i32`, `u32`, `f32`, `f16`, `f64`, `i16`, `u16`, `i64`, `u64`).
pub fn mapScalar(word: string): Scalar? {
    if (std.mem.eql(u8, word, "bool")) return Scalar.BOOL;
    if (std.mem.eql(u8, word, "i32")) return Scalar.I32;
    if (std.mem.eql(u8, word, "u32")) return Scalar.U32;
    if (std.mem.eql(u8, word, "f32")) return Scalar.F32;
    if (std.mem.eql(u8, word, "i16")) return Scalar.I16;
    if (std.mem.eql(u8, word, "u16")) return Scalar.U16;
    if (std.mem.eql(u8, word, "f16")) return Scalar.F16;
    if (std.mem.eql(u8, word, "i64")) return Scalar.I64;
    if (std.mem.eql(u8, word, "u64")) return Scalar.U64;
    if (std.mem.eql(u8, word, "f64")) return Scalar.F64;
    return null;
}

/// Maps any predeclared WGSL type, alias, or type generator (`vec3`, `vec3f`, `mat4x4`, `texture_2d`, etc.).
/// Mirrors `map_predeclared_type`.
pub fn mapPredeclaredType(word: string, enable_extensions: EnableExtensions): ConvResult(PredeclaredType) {
    let result: PredeclaredType? = null;

    // Scalars
    if (sc := mapScalar(word)) {
        result = .TypeInner(.Scalar(sc));
    } else if (std.mem.eql(u8, word, "vec2i")) {
        result = .TypeInner(.Vector { size: .Bi, scalar: Scalar.I32 });
    } else if (std.mem.eql(u8, word, "vec3i")) {
        result = .TypeInner(.Vector { size: .Tri, scalar: Scalar.I32 });
    } else if (std.mem.eql(u8, word, "vec4i")) {
        result = .TypeInner(.Vector { size: .Quad, scalar: Scalar.I32 });
    } else if (std.mem.eql(u8, word, "vec2u")) {
        result = .TypeInner(.Vector { size: .Bi, scalar: Scalar.U32 });
    } else if (std.mem.eql(u8, word, "vec3u")) {
        result = .TypeInner(.Vector { size: .Tri, scalar: Scalar.U32 });
    } else if (std.mem.eql(u8, word, "vec4u")) {
        result = .TypeInner(.Vector { size: .Quad, scalar: Scalar.U32 });
    } else if (std.mem.eql(u8, word, "vec2f")) {
        result = .TypeInner(.Vector { size: .Bi, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "vec3f")) {
        result = .TypeInner(.Vector { size: .Tri, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "vec4f")) {
        result = .TypeInner(.Vector { size: .Quad, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "vec2h")) {
        result = .TypeInner(.Vector { size: .Bi, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "vec3h")) {
        result = .TypeInner(.Vector { size: .Tri, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "vec4h")) {
        result = .TypeInner(.Vector { size: .Quad, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat2x2f")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Bi, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat2x3f")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Tri, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat2x4f")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Quad, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat3x2f")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Bi, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat3x3f")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Tri, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat3x4f")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Quad, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat4x2f")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Bi, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat4x3f")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Tri, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat4x4f")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Quad, scalar: Scalar.F32 });
    } else if (std.mem.eql(u8, word, "mat2x2h")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Bi, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat2x3h")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Tri, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat2x4h")) {
        result = .TypeInner(.Matrix { columns: .Bi, rows: .Quad, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat3x2h")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Bi, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat3x3h")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Tri, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat3x4h")) {
        result = .TypeInner(.Matrix { columns: .Tri, rows: .Quad, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat4x2h")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Bi, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat4x3h")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Tri, scalar: Scalar.F16 });
    } else if (std.mem.eql(u8, word, "mat4x4h")) {
        result = .TypeInner(.Matrix { columns: .Quad, rows: .Quad, scalar: Scalar.F16 });
    }
    if (result == null) {
        if (std.mem.eql(u8, word, "sampler")) {
        result = .TypeInner(.Sampler { comparison: false });
    } else if (std.mem.eql(u8, word, "sampler_comparison")) {
        result = .TypeInner(.Sampler { comparison: true });
    } else if (std.mem.eql(u8, word, "texture_depth_2d")) {
        result = .TypeInner(.Image { dim: .D2, arrayed: false, class: .Depth { multi: false } });
    } else if (std.mem.eql(u8, word, "texture_depth_2d_array")) {
        result = .TypeInner(.Image { dim: .D2, arrayed: true, class: .Depth { multi: false } });
    } else if (std.mem.eql(u8, word, "texture_depth_cube")) {
        result = .TypeInner(.Image { dim: .Cube, arrayed: false, class: .Depth { multi: false } });
    } else if (std.mem.eql(u8, word, "texture_depth_cube_array")) {
        result = .TypeInner(.Image { dim: .Cube, arrayed: true, class: .Depth { multi: false } });
    } else if (std.mem.eql(u8, word, "texture_depth_multisampled_2d")) {
        result = .TypeInner(.Image { dim: .D2, arrayed: false, class: .Depth { multi: true } });
    } else if (std.mem.eql(u8, word, "texture_external")) {
        result = .TypeInner(.Image { dim: .D2, arrayed: false, class: .External });
    } else if (std.mem.eql(u8, word, "RayDesc")) {
        result = .RayDesc;
    } else if (std.mem.eql(u8, word, "RayIntersection")) {
        result = .RayIntersection;
    } else if (std.mem.eql(u8, word, "vec2")) {
        result = .TypeGenerator(.Vector { size: .Bi });
    } else if (std.mem.eql(u8, word, "vec3")) {
        result = .TypeGenerator(.Vector { size: .Tri });
    } else if (std.mem.eql(u8, word, "vec4")) {
        result = .TypeGenerator(.Vector { size: .Quad });
    } else if (std.mem.eql(u8, word, "mat2x2")) {
        result = .TypeGenerator(.Matrix { columns: .Bi, rows: .Bi });
    } else if (std.mem.eql(u8, word, "mat2x3")) {
        result = .TypeGenerator(.Matrix { columns: .Bi, rows: .Tri });
    } else if (std.mem.eql(u8, word, "mat2x4")) {
        result = .TypeGenerator(.Matrix { columns: .Bi, rows: .Quad });
    } else if (std.mem.eql(u8, word, "mat3x2")) {
        result = .TypeGenerator(.Matrix { columns: .Tri, rows: .Bi });
    } else if (std.mem.eql(u8, word, "mat3x3")) {
        result = .TypeGenerator(.Matrix { columns: .Tri, rows: .Tri });
    } else if (std.mem.eql(u8, word, "mat3x4")) {
        result = .TypeGenerator(.Matrix { columns: .Tri, rows: .Quad });
    } else if (std.mem.eql(u8, word, "mat4x2")) {
        result = .TypeGenerator(.Matrix { columns: .Quad, rows: .Bi });
    } else if (std.mem.eql(u8, word, "mat4x3")) {
        result = .TypeGenerator(.Matrix { columns: .Quad, rows: .Tri });
    } else if (std.mem.eql(u8, word, "mat4x4")) {
        result = .TypeGenerator(.Matrix { columns: .Quad, rows: .Quad });
    } else if (std.mem.eql(u8, word, "array")) {
        result = .TypeGenerator(.Array);
    } else if (std.mem.eql(u8, word, "atomic")) {
        result = .TypeGenerator(.Atomic);
    } else if (std.mem.eql(u8, word, "ptr")) {
        result = .TypeGenerator(.Pointer);
    }
    }
    if (result == null) {
        if (std.mem.eql(u8, word, "texture_1d")) {
        result = .TypeGenerator(.SampledTexture { dim: .D1, arrayed: false, multi: false });
    } else if (std.mem.eql(u8, word, "texture_2d")) {
        result = .TypeGenerator(.SampledTexture { dim: .D2, arrayed: false, multi: false });
    } else if (std.mem.eql(u8, word, "texture_2d_array")) {
        result = .TypeGenerator(.SampledTexture { dim: .D2, arrayed: true, multi: false });
    } else if (std.mem.eql(u8, word, "texture_3d")) {
        result = .TypeGenerator(.SampledTexture { dim: .D3, arrayed: false, multi: false });
    } else if (std.mem.eql(u8, word, "texture_cube")) {
        result = .TypeGenerator(.SampledTexture { dim: .Cube, arrayed: false, multi: false });
    } else if (std.mem.eql(u8, word, "texture_cube_array")) {
        result = .TypeGenerator(.SampledTexture { dim: .Cube, arrayed: true, multi: false });
    } else if (std.mem.eql(u8, word, "texture_multisampled_2d")) {
        result = .TypeGenerator(.SampledTexture { dim: .D2, arrayed: false, multi: true });
    } else if (std.mem.eql(u8, word, "texture_storage_1d")) {
        result = .TypeGenerator(.StorageTexture { dim: .D1, arrayed: false });
    } else if (std.mem.eql(u8, word, "texture_storage_2d")) {
        result = .TypeGenerator(.StorageTexture { dim: .D2, arrayed: false });
    } else if (std.mem.eql(u8, word, "texture_storage_2d_array")) {
        result = .TypeGenerator(.StorageTexture { dim: .D2, arrayed: true });
    } else if (std.mem.eql(u8, word, "texture_storage_3d")) {
        result = .TypeGenerator(.StorageTexture { dim: .D3, arrayed: false });
    } else if (std.mem.eql(u8, word, "binding_array")) {
        result = .TypeGenerator(.BindingArray);
    } else if (std.mem.eql(u8, word, "acceleration_structure")) {
        result = .TypeGenerator(.AccelerationStructure);
    } else if (std.mem.eql(u8, word, "ray_query")) {
        result = .TypeGenerator(.RayQuery);
    } else if (std.mem.eql(u8, word, "hit_object")) {
        result = .TypeGenerator(.HitObject);
    } else if (std.mem.eql(u8, word, "coop_mat8x8")) {
        result = .TypeGenerator(.CooperativeMatrix { columns: .Eight, rows: .Eight });
    } else if (std.mem.eql(u8, word, "coop_mat16x16")) {
        result = .TypeGenerator(.CooperativeMatrix { columns: .Sixteen, rows: .Sixteen });
    }
    }

    const ty = result orelse return .Unknown;

    // Extension gating checks matching upstream `map_predeclared_type`
    switch (ty) {
        .TypeInner(inner) => {
            if (sc := inner.scalar()) {
                if (sc.eql(Scalar.F16) && !enable_extensions.contains(.F16)) {
                    return .MissingExtension(.F16);
                }
                if (sc.eql(Scalar.F64) && !enable_extensions.contains(.F64)) {
                    return .MissingExtension(.F64);
                }
                if ((sc.eql(Scalar.I16) || sc.eql(Scalar.U16)) && !enable_extensions.contains(.WgpuInt16)) {
                    return .MissingExtension(.WgpuInt16);
                }
            }
        },
        .RayDesc | .RayIntersection => {
            if (!enable_extensions.contains(.WgpuRayQuery) && !enable_extensions.contains(.WgpuRayTracingPipeline)) {
                return .MissingExtension(.WgpuRayQuery);
            }
        },
        .TypeGenerator(gen) => {
            switch (gen) {
                .AccelerationStructure | .RayQuery => {
                    if (!enable_extensions.contains(.WgpuRayQuery) && !enable_extensions.contains(.WgpuRayTracingPipeline)) {
                        return .MissingExtension(.WgpuRayQuery);
                    }
                },
                .HitObject => {
                    if (!enable_extensions.contains(.WgpuRayTracingInvocationReorder)) {
                        return .MissingExtension(.WgpuRayTracingInvocationReorder);
                    }
                },
                .CooperativeMatrix => {
                    if (!enable_extensions.contains(.WgpuCooperativeMatrix)) {
                        return .MissingExtension(.WgpuCooperativeMatrix);
                    }
                },
                .BindingArray => {
                    if (!enable_extensions.contains(.WgpuBindingArray)) {
                        return .MissingExtension(.WgpuBindingArray);
                    }
                },
                else => {},
            }
        },
    }

    return .Ok(ty);
}

// ============================================================================
// Built-in Functions: Math, Relational, Derivative, Subgroup, Atomic, Texture
// ============================================================================

/// Maps a WGSL derivative built-in (`dpdx`, `dpdy`, `fwidth`, `*Coarse`, `*Fine`).
/// Mirrors `map_derivative`.
pub fn mapDerivative(word: string): DerivativePair? {
    if (std.mem.eql(u8, word, "dpdxCoarse")) return DerivativePair{ axis: .X, ctrl: .Coarse };
    if (std.mem.eql(u8, word, "dpdyCoarse")) return DerivativePair{ axis: .Y, ctrl: .Coarse };
    if (std.mem.eql(u8, word, "fwidthCoarse")) return DerivativePair{ axis: .Width, ctrl: .Coarse };
    if (std.mem.eql(u8, word, "dpdxFine")) return DerivativePair{ axis: .X, ctrl: .Fine };
    if (std.mem.eql(u8, word, "dpdyFine")) return DerivativePair{ axis: .Y, ctrl: .Fine };
    if (std.mem.eql(u8, word, "fwidthFine")) return DerivativePair{ axis: .Width, ctrl: .Fine };
    if (std.mem.eql(u8, word, "dpdx")) return DerivativePair{ axis: .X, ctrl: .None };
    if (std.mem.eql(u8, word, "dpdy")) return DerivativePair{ axis: .Y, ctrl: .None };
    if (std.mem.eql(u8, word, "fwidth")) return DerivativePair{ axis: .Width, ctrl: .None };
    return null;
}

/// Maps a WGSL relational built-in (`any`, `all`).
/// Mirrors `map_relational_fun`.
pub fn mapRelationalFun(word: string): RelationalFunction? {
    if (std.mem.eql(u8, word, "any")) return .Any;
    if (std.mem.eql(u8, word, "all")) return .All;
    return null;
}

/// Maps a WGSL standard math built-in function name to `MathFunction`.
/// Mirrors `map_standard_fun`.
pub fn mapMathFun(word: string): MathFunction? {
    // comparison
    if (std.mem.eql(u8, word, "abs")) return .Abs;
    if (std.mem.eql(u8, word, "min")) return .Min;
    if (std.mem.eql(u8, word, "max")) return .Max;
    if (std.mem.eql(u8, word, "clamp")) return .Clamp;
    if (std.mem.eql(u8, word, "saturate")) return .Saturate;
    // trigonometry
    if (std.mem.eql(u8, word, "cos")) return .Cos;
    if (std.mem.eql(u8, word, "cosh")) return .Cosh;
    if (std.mem.eql(u8, word, "sin")) return .Sin;
    if (std.mem.eql(u8, word, "sinh")) return .Sinh;
    if (std.mem.eql(u8, word, "tan")) return .Tan;
    if (std.mem.eql(u8, word, "tanh")) return .Tanh;
    if (std.mem.eql(u8, word, "acos")) return .Acos;
    if (std.mem.eql(u8, word, "acosh")) return .Acosh;
    if (std.mem.eql(u8, word, "asin")) return .Asin;
    if (std.mem.eql(u8, word, "asinh")) return .Asinh;
    if (std.mem.eql(u8, word, "atan")) return .Atan;
    if (std.mem.eql(u8, word, "atanh")) return .Atanh;
    if (std.mem.eql(u8, word, "atan2")) return .Atan2;
    if (std.mem.eql(u8, word, "radians")) return .Radians;
    if (std.mem.eql(u8, word, "degrees")) return .Degrees;
    // decomposition
    if (std.mem.eql(u8, word, "ceil")) return .Ceil;
    if (std.mem.eql(u8, word, "floor")) return .Floor;
    if (std.mem.eql(u8, word, "round")) return .Round;
    if (std.mem.eql(u8, word, "fract")) return .Fract;
    if (std.mem.eql(u8, word, "trunc")) return .Trunc;
    if (std.mem.eql(u8, word, "modf")) return .Modf;
    if (std.mem.eql(u8, word, "frexp")) return .Frexp;
    if (std.mem.eql(u8, word, "ldexp")) return .Ldexp;
    // exponent
    if (std.mem.eql(u8, word, "exp")) return .Exp;
    if (std.mem.eql(u8, word, "exp2")) return .Exp2;
    if (std.mem.eql(u8, word, "log")) return .Log;
    if (std.mem.eql(u8, word, "log2")) return .Log2;
    if (std.mem.eql(u8, word, "pow")) return .Pow;
    // geometry
    if (std.mem.eql(u8, word, "dot")) return .Dot;
    if (std.mem.eql(u8, word, "dot4I8Packed")) return .Dot4I8Packed;
    if (std.mem.eql(u8, word, "dot4U8Packed")) return .Dot4U8Packed;
    if (std.mem.eql(u8, word, "cross")) return .Cross;
    if (std.mem.eql(u8, word, "distance")) return .Distance;
    if (std.mem.eql(u8, word, "length")) return .Length;
    if (std.mem.eql(u8, word, "normalize")) return .Normalize;
    if (std.mem.eql(u8, word, "faceForward")) return .FaceForward;
    if (std.mem.eql(u8, word, "reflect")) return .Reflect;
    if (std.mem.eql(u8, word, "refract")) return .Refract;
    // computational
    if (std.mem.eql(u8, word, "sign")) return .Sign;
    if (std.mem.eql(u8, word, "fma")) return .Fma;
    if (std.mem.eql(u8, word, "mix")) return .Mix;
    if (std.mem.eql(u8, word, "step")) return .Step;
    if (std.mem.eql(u8, word, "smoothstep")) return .SmoothStep;
    if (std.mem.eql(u8, word, "sqrt")) return .Sqrt;
    if (std.mem.eql(u8, word, "inverseSqrt")) return .InverseSqrt;
    if (std.mem.eql(u8, word, "transpose")) return .Transpose;
    if (std.mem.eql(u8, word, "determinant")) return .Determinant;
    if (std.mem.eql(u8, word, "quantizeToF16")) return .QuantizeToF16;
    // bits
    if (std.mem.eql(u8, word, "countTrailingZeros")) return .CountTrailingZeros;
    if (std.mem.eql(u8, word, "countLeadingZeros")) return .CountLeadingZeros;
    if (std.mem.eql(u8, word, "countOneBits")) return .CountOneBits;
    if (std.mem.eql(u8, word, "reverseBits")) return .ReverseBits;
    if (std.mem.eql(u8, word, "extractBits")) return .ExtractBits;
    if (std.mem.eql(u8, word, "insertBits")) return .InsertBits;
    if (std.mem.eql(u8, word, "firstTrailingBit")) return .FirstTrailingBit;
    if (std.mem.eql(u8, word, "firstLeadingBit")) return .FirstLeadingBit;
    // data packing
    if (std.mem.eql(u8, word, "pack4x8snorm")) return .Pack4x8snorm;
    if (std.mem.eql(u8, word, "pack4x8unorm")) return .Pack4x8unorm;
    if (std.mem.eql(u8, word, "pack2x16snorm")) return .Pack2x16snorm;
    if (std.mem.eql(u8, word, "pack2x16unorm")) return .Pack2x16unorm;
    if (std.mem.eql(u8, word, "pack2x16float")) return .Pack2x16float;
    if (std.mem.eql(u8, word, "pack4xI8")) return .Pack4xI8;
    if (std.mem.eql(u8, word, "pack4xU8")) return .Pack4xU8;
    if (std.mem.eql(u8, word, "pack4xI8Clamp")) return .Pack4xI8Clamp;
    if (std.mem.eql(u8, word, "pack4xU8Clamp")) return .Pack4xU8Clamp;
    // data unpacking
    if (std.mem.eql(u8, word, "unpack4x8snorm")) return .Unpack4x8snorm;
    if (std.mem.eql(u8, word, "unpack4x8unorm")) return .Unpack4x8unorm;
    if (std.mem.eql(u8, word, "unpack2x16snorm")) return .Unpack2x16snorm;
    if (std.mem.eql(u8, word, "unpack2x16unorm")) return .Unpack2x16unorm;
    if (std.mem.eql(u8, word, "unpack2x16float")) return .Unpack2x16float;
    if (std.mem.eql(u8, word, "unpack4xI8")) return .Unpack4xI8;
    if (std.mem.eql(u8, word, "unpack4xU8")) return .Unpack4xU8;
    return null;
}

/// Maps a WGSL collective subgroup operation built-in name.
/// Mirrors `map_subgroup_operation`.
pub fn mapSubgroupOp(word: string): SubgroupOpPair? {
    if (std.mem.eql(u8, word, "subgroupAll")) return SubgroupOpPair{ op: .All, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupAny")) return SubgroupOpPair{ op: .Any, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupAdd")) return SubgroupOpPair{ op: .Add, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupMul")) return SubgroupOpPair{ op: .Mul, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupMin")) return SubgroupOpPair{ op: .Min, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupMax")) return SubgroupOpPair{ op: .Max, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupAnd")) return SubgroupOpPair{ op: .And, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupOr")) return SubgroupOpPair{ op: .Or, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupXor")) return SubgroupOpPair{ op: .Xor, collective: .Reduce };
    if (std.mem.eql(u8, word, "subgroupExclusiveAdd")) return SubgroupOpPair{ op: .Add, collective: .ExclusiveScan };
    if (std.mem.eql(u8, word, "subgroupExclusiveMul")) return SubgroupOpPair{ op: .Mul, collective: .ExclusiveScan };
    if (std.mem.eql(u8, word, "subgroupInclusiveAdd")) return SubgroupOpPair{ op: .Add, collective: .InclusiveScan };
    if (std.mem.eql(u8, word, "subgroupInclusiveMul")) return SubgroupOpPair{ op: .Mul, collective: .InclusiveScan };
    return null;
}

/// Maps a WGSL non-collective subgroup built-in name.
pub fn mapSubgroupOther(word: string): SubgroupOtherBuiltinKind? {
    if (std.mem.eql(u8, word, "subgroupBallot")) return .Ballot;
    if (std.mem.eql(u8, word, "subgroupBroadcast")) return .Broadcast;
    if (std.mem.eql(u8, word, "subgroupBroadcastFirst")) return .BroadcastFirst;
    if (std.mem.eql(u8, word, "subgroupShuffle")) return .Shuffle;
    if (std.mem.eql(u8, word, "subgroupShuffleXor")) return .ShuffleXor;
    if (std.mem.eql(u8, word, "subgroupShuffleUp")) return .ShuffleUp;
    if (std.mem.eql(u8, word, "subgroupShuffleDown")) return .ShuffleDown;
    if (std.mem.eql(u8, word, "quadBroadcast")) return .QuadBroadcast;
    if (std.mem.eql(u8, word, "quadSwapX")) return .QuadSwapX;
    if (std.mem.eql(u8, word, "quadSwapY")) return .QuadSwapY;
    if (std.mem.eql(u8, word, "quadSwapDiagonal")) return .QuadSwapDiagonal;
    if (std.mem.eql(u8, word, "subgroupElect")) return .Elect;
    return null;
}

/// Maps a WGSL atomic built-in function name to `AtomicFunction` (for RMW operations).
pub fn mapAtomicFun(word: string): AtomicFunction? {
    if (std.mem.eql(u8, word, "atomicAdd")) return .Add;
    if (std.mem.eql(u8, word, "atomicSub")) return .Subtract;
    if (std.mem.eql(u8, word, "atomicAnd")) return .And;
    if (std.mem.eql(u8, word, "atomicOr")) return .InclusiveOr;
    if (std.mem.eql(u8, word, "atomicXor")) return .ExclusiveOr;
    if (std.mem.eql(u8, word, "atomicMin")) return .Min;
    if (std.mem.eql(u8, word, "atomicMax")) return .Max;
    if (std.mem.eql(u8, word, "atomicExchange")) return .Exchange { compare: null };
    return null;
}

/// Returns true if `word` is any WGSL atomic built-in (`atomicLoad`, `atomicStore`, `atomicCompareExchangeWeak`, etc.).
pub fn isAtomicBuiltin(word: string): bool {
    if (mapAtomicFun(word) != null) return true;
    if (std.mem.eql(u8, word, "atomicLoad")) return true;
    if (std.mem.eql(u8, word, "atomicStore")) return true;
    if (std.mem.eql(u8, word, "atomicCompareExchangeWeak")) return true;
    return false;
}

/// Maps a WGSL texture built-in function name.
pub fn mapTextureBuiltin(word: string): TextureBuiltinKind? {
    if (std.mem.eql(u8, word, "textureSample")) return .Sample;
    if (std.mem.eql(u8, word, "textureSampleBias")) return .SampleBias;
    if (std.mem.eql(u8, word, "textureSampleCompare")) return .SampleCompare;
    if (std.mem.eql(u8, word, "textureSampleCompareLevel")) return .SampleCompareLevel;
    if (std.mem.eql(u8, word, "textureSampleGrad")) return .SampleGrad;
    if (std.mem.eql(u8, word, "textureSampleLevel")) return .SampleLevel;
    if (std.mem.eql(u8, word, "textureSampleBaseClampToEdge")) return .SampleBaseClampToEdge;
    if (std.mem.eql(u8, word, "textureGather")) return .Gather;
    if (std.mem.eql(u8, word, "textureGatherCompare")) return .GatherCompare;
    if (std.mem.eql(u8, word, "textureLoad")) return .Load;
    if (std.mem.eql(u8, word, "textureStore")) return .Store;
    if (std.mem.eql(u8, word, "textureDimensions")) return .Dimensions;
    if (std.mem.eql(u8, word, "textureNumLayers")) return .NumLayers;
    if (std.mem.eql(u8, word, "textureNumLevels")) return .NumLevels;
    if (std.mem.eql(u8, word, "textureNumSamples")) return .NumSamples;
    return null;
}

/// Maps a WGSL synchronization barrier built-in name.
pub fn mapBarrierBuiltin(word: string): BarrierBuiltinKind? {
    if (std.mem.eql(u8, word, "storageBarrier")) return .StorageBarrier;
    if (std.mem.eql(u8, word, "workgroupBarrier")) return .WorkgroupBarrier;
    if (std.mem.eql(u8, word, "textureBarrier")) return .TextureBarrier;
    if (std.mem.eql(u8, word, "subgroupBarrier")) return .SubgroupBarrier;
    return null;
}

/// Maps a WGSL ray query built-in name.
pub fn mapRayQueryBuiltin(word: string): RayQueryBuiltinKind? {
    if (std.mem.eql(u8, word, "rayQueryInitialize")) return .Initialize;
    if (std.mem.eql(u8, word, "rayQueryProceed")) return .Proceed;
    if (std.mem.eql(u8, word, "rayQueryTerminate")) return .Terminate;
    if (std.mem.eql(u8, word, "rayQueryGetCommittedIntersection")) return .GetCommittedIntersection;
    if (std.mem.eql(u8, word, "rayQueryGetCandidateIntersection")) return .GetCandidateIntersection;
    if (std.mem.eql(u8, word, "rayQueryGenerateIntersection")) return .GenerateIntersection;
    if (std.mem.eql(u8, word, "rayQueryConfirmIntersection")) return .ConfirmIntersection;
    if (std.mem.eql(u8, word, "rayQueryGetCommittedTriangleVertexPositions")) return .GetCommittedVertexPositions;
    if (std.mem.eql(u8, word, "rayQueryGetCandidateTriangleVertexPositions")) return .GetCandidateVertexPositions;
    return null;
}

/// Classifies any WGSL built-in function name for lowering dispatch.
pub fn classifyBuiltinFunc(word: string): BuiltinFuncKind? {
    if (mapMathFun(word) != null) return .Math;
    if (mapRelationalFun(word) != null) return .Relational;
    if (mapDerivative(word) != null) return .Derivative;
    if (mapSubgroupOp(word) != null) return .SubgroupCollective;
    if (mapSubgroupOther(word) != null) return .SubgroupOther;
    if (isAtomicBuiltin(word)) return .Atomic;
    if (mapTextureBuiltin(word) != null) return .Texture;
    if (mapBarrierBuiltin(word) != null) return .Barrier;
    if (std.mem.eql(u8, word, "select")) return .Select;
    if (std.mem.eql(u8, word, "arrayLength")) return .ArrayLength;
    if (std.mem.eql(u8, word, "workgroupUniformLoad")) return .WorkgroupUniformLoad;
    if (mapRayQueryBuiltin(word) != null) return .RayQuery;
    if (std.mem.eql(u8, word, "coopLoad") || std.mem.eql(u8, word, "coopStore") || std.mem.eql(u8, word, "coopMultiplyAdd")) {
        return .Cooperative;
    }
    return null;
}

/// Parses a WGSL vector swizzle field name (e.g., `"x"`, `"xy"`, `"rgba"`, `"zwx"`).
/// Ensures all characters come exclusively from `xyzw` or exclusively from `rgba`,
/// and that every referenced component index is `< vec_len`.
pub fn parseSwizzle(field: string, vec_len: u32): SwizzlePattern? {
    if (field.len == 0 || field.len > 4) {
        return null;
    }
    let use_xyzw: bool = false;
    let use_rgba: bool = false;
    let comps: [4]SwizzleComponent = [.X, .X, .X, .X];

    let i: usize = 0;
    while (i < field.len) {
        const ch = field[i];
        let comp: SwizzleComponent = .X;
        let idx: u32 = 0;
        switch (ch) {
            'x' => {
                use_xyzw = true;
                comp = .X;
                idx = 0;
            },
            'y' => {
                use_xyzw = true;
                comp = .Y;
                idx = 1;
            },
            'z' => {
                use_xyzw = true;
                comp = .Z;
                idx = 2;
            },
            'w' => {
                use_xyzw = true;
                comp = .W;
                idx = 3;
            },
            'r' => {
                use_rgba = true;
                comp = .X;
                idx = 0;
            },
            'g' => {
                use_rgba = true;
                comp = .Y;
                idx = 1;
            },
            'b' => {
                use_rgba = true;
                comp = .Z;
                idx = 2;
            },
            'a' => {
                use_rgba = true;
                comp = .W;
                idx = 3;
            },
            else => return null,
        }
        if (use_xyzw && use_rgba) {
            return null;
        }
        if (idx >= vec_len) {
            return null;
        }
        comps[i] = comp;
        i += 1;
    }
    return SwizzlePattern{
        len: u8(field.len),
        components: comps,
    };
}

/// Returns the expected argument count for a `MathFunction`.
pub fn mathFunArgCount(fun: MathFunction): u32 {
    return fun.argumentCount();
}

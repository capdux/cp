// SPIR-V backend helper types, ID generator, type/constant/capability caches,
// Naga-to-SPIR-V mapping functions, and f16 polyfill utilities.
// Ported from `naga-31.0.1/src/back/spv/{helpers,reclaimable,f16_polyfill,mod}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Handle, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    CooperativeSize,
    CooperativeRole,
    AddressSpace,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StorageAccess,
    ArraySize,
    ResourceBinding,
} from "./ir_types.cp";
import { Literal } from "./ir_expr.cp";
import { ShaderStage, Barrier, Module } from "./ir_stmt.cp";
import {
    Word,
    SpvVersion,
    ExecutionModel,
    StorageClass,
    Dim,
    ImageFormat,
    Decoration,
    BuiltIn as SpvBuiltIn,
    MemorySemantics,
    Scope,
    CooperativeMatrixUse,
    Capability,
    Op,
    GLSLstd450,
} from "./back_spv_defs.cp";
import {
    Instruction,
    SpvBlock,
    SpvBackError,
} from "./back_spv_instruction.cp";

/// Monotonic SPIR-V SSA ID allocator (IDs start at 1; 0 is reserved/invalid).
/// Mirrors `naga::back::spv::IdGenerator`.
pub struct IdGenerator {
    next_id: Word = 1,

    static fn init(): IdGenerator {
        return IdGenerator{ next_id: 1 };
    }

    fn next(*_): Word {
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }

    fn peek(): Word {
        return _.next_id;
    }

    fn reset(*_) {
        _.next_id = 1;
    }

    fn bound(): Word {
        return _.next_id;
    }
}

/// Numeric SPIR-V type descriptor (scalar, vector, or matrix).
/// Mirrors `naga::back::spv::NumericType`.
pub enum NumericType {
    Scalar: Scalar,
    Vector: {
        size: VectorSize,
        scalar: Scalar,
    },
    Matrix: {
        columns: VectorSize,
        rows: VectorSize,
        scalar: Scalar,
    },

    static fn fromTypeInner(inner: TypeInner): NumericType? {
        return switch (inner) {
            .Scalar(s) => .Scalar(s),
            .Vector { size, scalar: sc } => .Vector { size: size, scalar: sc },
            .Matrix { columns, rows, scalar: sc } => .Matrix { columns: columns, rows: rows, scalar: sc },
            else => null,
        };
    }

    fn scalar(): Scalar {
        return switch (_) {
            .Scalar(s) => s,
            .Vector { scalar: sc } => sc,
            .Matrix { scalar: sc } => sc,
        };
    }

    fn vectorSize(): VectorSize? {
        return switch (_) {
            .Vector { size } => size,
            else => null,
        };
    }

    fn componentCount(): u32 {
        return switch (_) {
            .Scalar => 1,
            .Vector { size } => size.asU32(),
            .Matrix { columns } => columns.asU32(),
        };
    }

    fn eql(other: NumericType): bool {
        return std.meta.eql(_, other);
    }
}

/// Local image type key for SPIR-V `OpTypeImage` deduplication.
/// Mirrors `naga::back::spv::LocalImageType`.
pub struct LocalImageType {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,

    fn eql(other: LocalImageType): bool {
        return _.dim == other.dim && _.arrayed == other.arrayed && _.class.eql(other.class);
    }
}

/// Local (synthetic or non-arena) SPIR-V type descriptor for deduplicated emission.
/// Mirrors `naga::back::spv::LocalType`.
pub enum LocalType {
    /// Void type (`OpTypeVoid`).
    Void,
    /// Numeric type (scalar, vector, matrix).
    Numeric: NumericType,
    /// Pointer to a local or handle type in a specific `StorageClass`.
    Pointer: {
        base_id: Word,
        class: StorageClass,
    },
    /// Image type (`OpTypeImage`).
    Image: LocalImageType,
    /// Sampler type (`OpTypeSampler`).
    Sampler,
    /// Sampled image type (`OpTypeSampledImage`) wrapping an image type ID.
    SampledImage: Word,
    /// Fixed-size array of an element type ID with constant length.
    Array: {
        base_id: Word,
        length: u32,
        stride: u32?,
    },
    /// Runtime-sized array of an element type ID.
    RuntimeArray: {
        base_id: Word,
        stride: u32?,
    },
    /// Acceleration structure (`OpTypeAccelerationStructureKHR`).
    AccelerationStructure,
    /// Ray query (`OpTypeRayQueryKHR`).
    RayQuery,
    /// Hit object (`OpTypeHitObjectNV`).
    HitObject,
    /// Cooperative matrix (`OpTypeCooperativeMatrixKHR`).
    CooperativeMatrix: {
        columns: CooperativeSize,
        rows: CooperativeSize,
        scalar: Scalar,
        role: CooperativeRole,
    },

    fn eql(other: LocalType): bool {
        return switch (_) {
            .Void => other == .Void,
            .Numeric(a) => switch (other) {
                .Numeric(b) => a.eql(b),
                else => false,
            },
            .Pointer { base_id: ba, class: ca } => switch (other) {
                .Pointer { base_id: bb, class: cb } => ba == bb && ca == cb,
                else => false,
            },
            .Image(a) => switch (other) {
                .Image(b) => a.eql(b),
                else => false,
            },
            .Sampler => other == .Sampler,
            .SampledImage(a) => switch (other) {
                .SampledImage(b) => a == b,
                else => false,
            },
            .Array { base_id: ba, length: la, stride: sa } => switch (other) {
                .Array { base_id: bb, length: lb, stride: sb } => ba == bb && la == lb && sa == sb,
                else => false,
            },
            .RuntimeArray { base_id: ba, stride: sa } => switch (other) {
                .RuntimeArray { base_id: bb, stride: sb } => ba == bb && sa == sb,
                else => false,
            },
            .AccelerationStructure => other == .AccelerationStructure,
            .RayQuery => other == .RayQuery,
            .HitObject => other == .HitObject,
            .CooperativeMatrix { columns: ca, rows: ra, scalar: sa, role: rla } => switch (other) {
                .CooperativeMatrix { columns: cb, rows: rb, scalar: sb, role: rlb } => ca == cb && ra == rb && sa.eql(sb) && rla == rlb,
                else => false,
            },
        };
    }
}

/// Key for looking up a SPIR-V type ID (either from a Naga `Handle(Type)` or a `LocalType`).
/// Mirrors `naga::back::spv::LookupType`.
pub enum LookupType {
    Handle: Handle(Type),
    Local: LocalType,

    fn eql(other: LookupType): bool {
        return switch (_) {
            .Handle(a) => switch (other) {
                .Handle(b) => a.eql(b),
                else => false,
            },
            .Local(a) => switch (other) {
                .Local(b) => a.eql(b),
                else => false,
            },
        };
    }
}

/// Entry in `SpvTypeCache`.
pub struct TypeCacheEntry {
    key: LookupType,
    id: Word,
}

/// Deduplicating cache mapping `LookupType` -> SPIR-V type ID.
pub struct SpvTypeCache {
    entries: ManagedVec<TypeCacheEntry> = ManagedVec<TypeCacheEntry>.init(std.heap.page_allocator),

    static fn init(): SpvTypeCache {
        return SpvTypeCache{
            entries: ManagedVec<TypeCacheEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    fn get(key: LookupType): Word? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.id;
            }
        }
        return null;
    }

    fn put(*_, allocator: std.mem.Allocator, key: LookupType, id: Word): void! {
        * = allocator;
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                e.id = id;
                return;
            }
        }
        try _.entries.push(TypeCacheEntry{ key: key, id: id });
    }
}

/// Key for `OpTypeFunction` deduplication.
/// Mirrors `naga::back::spv::LookupFunctionType`.
pub struct LookupFunctionType {
    parameter_type_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    return_type_id: Word,

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parameter_type_ids.deinit();
    }

    fn matches(return_type_id: Word, param_ids: []const Word): bool {
        if (_.return_type_id != return_type_id || _.parameter_type_ids.items.len != param_ids.len) {
            return false;
        }
        let i: usize = 0;
        while (i < param_ids.len) {
            if (_.parameter_type_ids.items[i] != param_ids[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Entry in `SpvFunctionTypeCache`.
pub struct FunctionTypeCacheEntry {
    key: LookupFunctionType,
    id: Word,
}

/// Deduplicating cache for `OpTypeFunction`.
pub struct SpvFunctionTypeCache {
    entries: ManagedVec<FunctionTypeCacheEntry> = ManagedVec<FunctionTypeCacheEntry>.init(std.heap.page_allocator),

    static fn init(): SpvFunctionTypeCache {
        return SpvFunctionTypeCache{
            entries: ManagedVec<FunctionTypeCacheEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.key.deinit(allocator);
        }
        _.entries.deinit();
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.key.deinit(allocator);
        }
        _.entries.clearRetainingCapacity();
    }

    fn get(return_type_id: Word, param_ids: []const Word): Word? {
        for (e of _.entries.items) {
            if (e.key.matches(return_type_id, param_ids)) {
                return e.id;
            }
        }
        return null;
    }

    fn put(*_, allocator: std.mem.Allocator, return_type_id: Word, param_ids: []const Word, id: Word): void! {
        let list = ManagedVec<Word>.init(allocator);
        try list.appendSlice(param_ids);
        try _.entries.push(FunctionTypeCacheEntry{
            key: LookupFunctionType{
                parameter_type_ids: list,
                return_type_id: return_type_id,
            },
            id: id,
        });
    }
}

/// Deduplicated SPIR-V scalar / null / composite constant key.
/// Mirrors `naga::back::spv::CachedConstant`.
pub enum CachedConstant {
    Bool: bool,
    I32: i32,
    U32: u32,
    I64: i64,
    U64: u64,
    F16: u16,
    F32: u32,
    F64: u64,
    Null: Word,

    fn eql(other: CachedConstant): bool {
        return std.meta.eql(_, other);
    }
}

/// Entry in `SpvConstCache`.
pub struct ConstCacheEntry {
    key: CachedConstant,
    id: Word,
}

/// Entry in composite constant cache.
pub struct CompositeConstEntry {
    type_id: Word,
    constituents: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    id: Word,

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.constituents.deinit();
    }

    fn matches(type_id: Word, items: []const Word): bool {
        if (_.type_id != type_id || _.constituents.items.len != items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < items.len) {
            if (_.constituents.items[i] != items[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Deduplicating cache for SPIR-V constants (`OpConstant*`, `OpConstantComposite`, `OpConstantNull`).
pub struct SpvConstCache {
    scalars: ManagedVec<ConstCacheEntry> = ManagedVec<ConstCacheEntry>.init(std.heap.page_allocator),
    composites: ManagedVec<CompositeConstEntry> = ManagedVec<CompositeConstEntry>.init(std.heap.page_allocator),

    static fn init(): SpvConstCache {
        return SpvConstCache{
            scalars: ManagedVec<ConstCacheEntry>.init(std.heap.page_allocator),
            composites: ManagedVec<CompositeConstEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.scalars.deinit();
        for (*c of _.composites.items) {
            c.deinit(allocator);
        }
        _.composites.deinit();
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        _.scalars.clearRetainingCapacity();
        for (*c of _.composites.items) {
            c.deinit(allocator);
        }
        _.composites.clearRetainingCapacity();
    }

    fn get(key: CachedConstant): Word? {
        for (e of _.scalars.items) {
            if (e.key.eql(key)) {
                return e.id;
            }
        }
        return null;
    }

    fn put(*_, allocator: std.mem.Allocator, key: CachedConstant, id: Word): void! {
        * = allocator;
        for (*e of _.scalars.items) {
            if (e.key.eql(key)) {
                e.id = id;
                return;
            }
        }
        try _.scalars.push(ConstCacheEntry{ key: key, id: id });
    }

    fn getComposite(type_id: Word, constituents: []const Word): Word? {
        for (c of _.composites.items) {
            if (c.matches(type_id, constituents)) {
                return c.id;
            }
        }
        return null;
    }

    fn putComposite(*_, allocator: std.mem.Allocator, type_id: Word, constituents: []const Word, id: Word): void! {
        let list = ManagedVec<Word>.init(allocator);
        try list.appendSlice(constituents);
        try _.composites.push(CompositeConstEntry{
            type_id: type_id,
            constituents: list,
            id: id,
        });
    }
}

/// Ordered deduplicated set of SPIR-V `Capability` declarations.
pub struct SpvCapabilitySet {
    items: ManagedVec<Capability> = ManagedVec<Capability>.init(std.heap.page_allocator),

    static fn init(): SpvCapabilitySet {
        return SpvCapabilitySet{
            items: ManagedVec<Capability>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.items.deinit();
    }

    fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    fn contains(cap: Capability): bool {
        for (c of _.items.items) {
            if (c.eql(cap)) {
                return true;
            }
        }
        return false;
    }

    fn insert(*_, allocator: std.mem.Allocator, cap: Capability): void! {
        * = allocator;
        if (!_.contains(cap)) {
            try _.items.push(cap);
        }
    }
}

/// Ordered deduplicated set of SPIR-V `OpExtension` string names.
pub struct SpvExtensionSet {
    items: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    static fn init(): SpvExtensionSet {
        return SpvExtensionSet{
            items: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.items.deinit();
    }

    fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    fn contains(name: string): bool {
        for (s of _.items.items) {
            if (std.mem.eql(u8, s, name)) {
                return true;
            }
        }
        return false;
    }

    fn insert(*_, allocator: std.mem.Allocator, name: string): void! {
        * = allocator;
        if (!_.contains(name)) {
            try _.items.push(name);
        }
    }
}

/// SPIR-V metadata for a single Naga `GlobalVariable`.
/// Mirrors `naga::back::spv::GlobalVariable`.
pub struct SpvGlobalVariable {
    /// Variable ID (`OpVariable`).
    id: Word = 0,
    /// Optional handle ID if loaded into a value (for `Handle` address space).
    handle_id: Word = 0,
    /// SPIR-V type ID of the variable's underlying pointee type (or wrapper struct type).
    var_type_id: Word = 0,
    /// SPIR-V pointer type ID of `id`.
    ptr_type_id: Word = 0,
    /// SPIR-V storage class of this global variable.
    storage_class: StorageClass = .Private,
    /// True if wrapped in a synthetic `Block`-decorated struct (Uniform/StorageBuffer/PushConstant).
    is_wrapped: bool = false,
    /// True if this variable needs workgroup zero-initialization at entry point start.
    needs_workgroup_init: bool = false,
    /// True if this variable is used by the current entry point.
    is_used: bool = false,
}

/// SPIR-V metadata for a single Naga `LocalVariable`.
/// Mirrors `naga::back::spv::LocalVariable`.
pub struct SpvLocalVariable {
    id: Word = 0,
    type_id: Word = 0,
    ptr_type_id: Word = 0,
    /// Optional tracker variable ID for ray query initialization tracking.
    tracker_id: Word? = null,
}

/// Entry-point varying variable descriptor (input or output).
pub struct VaryingVar {
    id: Word = 0,
    type_id: Word = 0,
    ptr_type_id: Word = 0,
    binding: Binding,
    storage_class: StorageClass,
    name: string? = null,
    /// Member index if this varying is part of an output struct return value.
    member_index: u32? = null,
}

/// Entry-point interface context collected when lowering an entry point.
/// Mirrors `naga::back::spv::EntryPointContext`.
pub struct EntryPointContext {
    argument_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    inputs: ManagedVec<VaryingVar> = ManagedVec<VaryingVar>.init(std.heap.page_allocator),
    outputs: ManagedVec<VaryingVar> = ManagedVec<VaryingVar>.init(std.heap.page_allocator),
    interface_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    position_output_id: Word? = null,
    point_size_output_id: Word? = null,
    frag_depth_output_id: Word? = null,
    task_payload_id: Word? = null,
    mesh_output_var_id: Word? = null,

    static fn init(): EntryPointContext {
        return EntryPointContext{
            argument_ids: ManagedVec<Word>.init(std.heap.page_allocator),
            inputs: ManagedVec<VaryingVar>.init(std.heap.page_allocator),
            outputs: ManagedVec<VaryingVar>.init(std.heap.page_allocator),
            interface_ids: ManagedVec<Word>.init(std.heap.page_allocator),
            position_output_id: null,
            point_size_output_id: null,
            frag_depth_output_id: null,
            task_payload_id: null,
            mesh_output_var_id: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.argument_ids.deinit();
        _.inputs.deinit();
        _.outputs.deinit();
        _.interface_ids.deinit();
    }

    fn addInterfaceId(*_, allocator: std.mem.Allocator, id: Word): void! {
        * = allocator;
        for (existing of _.interface_ids.items) {
            if (existing == id) {
                return;
            }
        }
        try _.interface_ids.push(id);
    }
}

// ── Naga IR -> SPIR-V Mapping Helpers ────────────────────────────────────────

/// Maps Naga `AddressSpace` to SPIR-V `StorageClass`.
pub fn mapStorageClass(space: AddressSpace, version: SpvVersion): StorageClass {
    return switch (space) {
        .Function => .Function,
        .Private => .Private,
        .WorkGroup => .Workgroup,
        .Uniform => .Uniform,
        .Storage => if (version.atLeast(1, 3)) .StorageBuffer else .Uniform,
        .Handle => .UniformConstant,
        .Immediate => .PushConstant,
        .TaskPayload => .TaskPayloadWorkgroupEXT,
        .RayPayload => .RayPayloadKHR,
        .IncomingRayPayload => .IncomingRayPayloadKHR,
    };
}

/// Maps Naga `ShaderStage` to SPIR-V `ExecutionModel`.
pub fn mapExecutionModel(stage: ShaderStage): ExecutionModel {
    return switch (stage) {
        .Vertex => .Vertex,
        .Fragment => .Fragment,
        .Compute => .GLCompute,
        .Task => .TaskEXT,
        .Mesh => .MeshEXT,
        .RayGeneration => .RayGenerationKHR,
        .AnyHit => .AnyHitKHR,
        .ClosestHit => .ClosestHitKHR,
        .Miss => .MissKHR,
    };
}

/// Maps Naga `ImageDimension` to SPIR-V `Dim`.
pub fn mapDim(dim: ImageDimension): Dim {
    return switch (dim) {
        .D1 => .Dim1D,
        .D2 => .Dim2D,
        .D3 => .Dim3D,
        .Cube => .DimCube,
    };
}

/// Maps Naga `StorageFormat` to SPIR-V `ImageFormat`.
pub fn mapImageFormat(format: StorageFormat): ImageFormat {
    return switch (format) {
        .R8Unorm => .R8,
        .R8Snorm => .R8Snorm,
        .R8Uint => .R8ui,
        .R8Sint => .R8i,
        .R16Uint => .R16ui,
        .R16Sint => .R16i,
        .R16Float => .R16f,
        .Rg8Unorm => .Rg8,
        .Rg8Snorm => .Rg8Snorm,
        .Rg8Uint => .Rg8ui,
        .Rg8Sint => .Rg8i,
        .R32Uint => .R32ui,
        .R32Sint => .R32i,
        .R32Float => .R32f,
        .Rg16Uint => .Rg16ui,
        .Rg16Sint => .Rg16i,
        .Rg16Float => .Rg16f,
        .Rgba8Unorm => .Rgba8,
        .Rgba8Snorm => .Rgba8Snorm,
        .Rgba8Uint => .Rgba8ui,
        .Rgba8Sint => .Rgba8i,
        .Bgra8Unorm => .Rgba8,
        .Rgb10a2Uint => .Rgb10a2ui,
        .Rgb10a2Unorm => .Rgb10A2,
        .Rg11b10Ufloat => .R11fG11fB10f,
        .R64Uint => .R64ui,
        .Rg32Uint => .Rg32ui,
        .Rg32Sint => .Rg32i,
        .Rg32Float => .Rg32f,
        .Rgba16Uint => .Rgba16ui,
        .Rgba16Sint => .Rgba16i,
        .Rgba16Float => .Rgba16f,
        .Rgba32Uint => .Rgba32ui,
        .Rgba32Sint => .Rgba32i,
        .Rgba32Float => .Rgba32f,
        .R16Unorm => .R16,
        .R16Snorm => .R16Snorm,
        .Rg16Unorm => .Rg16,
        .Rg16Snorm => .Rg16Snorm,
        .Rgba16Unorm => .Rgba16,
        .Rgba16Snorm => .Rgba16Snorm,
    };
}

/// Maps Naga `BuiltIn` to SPIR-V `BuiltIn` given stage and direction.
pub fn mapBuiltIn(bi: BuiltIn, stage: ShaderStage, is_output: bool): SpvBuiltIn? {
    return switch (bi) {
        .Position => if (stage == .Fragment && !is_output) .FragCoord else .Position,
        .ViewIndex => .ViewIndex,
        .BaseInstance => .BaseInstance,
        .BaseVertex => .BaseVertex,
        .ClipDistances => .ClipDistance,
        .CullDistance => .CullDistance,
        .InstanceIndex => .InstanceIndex,
        .PointSize => .PointSize,
        .VertexIndex => .VertexIndex,
        .DrawIndex => .DrawIndex,
        .FragDepth => .FragDepth,
        .PointCoord => .PointCoord,
        .FrontFacing => .FrontFacing,
        .PrimitiveIndex => .PrimitiveId,
        .Barycentric { perspective } => if (perspective) .BaryCoordKHR else .BaryCoordNoPerspKHR,
        .SampleIndex => .SampleId,
        .SampleMask => .SampleMask,
        .GlobalInvocationId => .GlobalInvocationId,
        .LocalInvocationId => .LocalInvocationId,
        .LocalInvocationIndex => .LocalInvocationIndex,
        .WorkGroupId => .WorkgroupId,
        .WorkGroupSize => .WorkgroupSize,
        .NumWorkGroups => .NumWorkgroups,
        .NumSubgroups => .NumSubgroups,
        .SubgroupId => .SubgroupId,
        .SubgroupSize => .SubgroupSize,
        .SubgroupInvocationId => .SubgroupLocalInvocationId,
        .CullPrimitive => .CullPrimitiveEXT,
        .PointIndex => .PrimitivePointIndicesEXT,
        .LineIndices => .PrimitiveLineIndicesEXT,
        .TriangleIndices => .PrimitiveTriangleIndicesEXT,
        .RayInvocationId => .LaunchIdKHR,
        .NumRayInvocations => .LaunchSizeKHR,
        .InstanceCustomData => .InstanceCustomIndexKHR,
        .GeometryIndex => .RayGeometryIndexKHR,
        .WorldRayOrigin => .WorldRayOriginKHR,
        .WorldRayDirection => .WorldRayDirectionKHR,
        .ObjectRayOrigin => .ObjectRayOriginKHR,
        .ObjectRayDirection => .ObjectRayDirectionKHR,
        .RayTmin => .RayTminKHR,
        .RayTCurrentMax => .RayTmaxKHR,
        .ObjectToWorld => .ObjectToWorldKHR,
        .WorldToObject => .WorldToObjectKHR,
        .HitKind => .HitKindKHR,
        else => null,
    };
}

/// Maps Naga `Interpolation` to SPIR-V `Decoration` (returns null for default perspective).
pub fn mapInterpolation(interp: Interpolation): Decoration? {
    return switch (interp) {
        .Perspective => null,
        .Linear => .NoPerspective,
        .Flat => .Flat,
        .PerVertex => .PerVertexKHR,
    };
}

/// Maps Naga `Sampling` to SPIR-V `Decoration` (returns null for default center).
pub fn mapSampling(sampling: Sampling): Decoration? {
    return switch (sampling) {
        .Center | .First | .Either => null,
        .Centroid => .Centroid,
        .Sample => .Sample,
    };
}

/// Maps Naga `Barrier` bitflags to SPIR-V `MemorySemantics`.
pub fn mapBarrierToMemorySemantics(barrier: Barrier): MemorySemantics {
    let sem = MemorySemantics.NONE;
    if (barrier.contains(Barrier.STORAGE)) {
        sem = sem.unionWith(MemorySemantics.UNIFORM_MEMORY);
    }
    if (barrier.contains(Barrier.WORK_GROUP)) {
        sem = sem.unionWith(MemorySemantics.WORKGROUP_MEMORY);
    }
    if (barrier.contains(Barrier.SUB_GROUP)) {
        sem = sem.unionWith(MemorySemantics.SUBGROUP_MEMORY);
    }
    if (barrier.contains(Barrier.TEXTURE)) {
        sem = sem.unionWith(MemorySemantics.IMAGE_MEMORY);
    }
    if (!sem.isEmpty()) {
        sem = sem.unionWith(MemorySemantics.ACQUIRE_RELEASE);
    }
    return sem;
}

/// Maps Naga `Barrier` bitflags to SPIR-V execution/memory `Scope`.
pub fn mapBarrierToScope(barrier: Barrier): Scope {
    if (barrier.contains(Barrier.WORK_GROUP) || barrier.contains(Barrier.STORAGE) || barrier.contains(Barrier.TEXTURE)) {
        return .Workgroup;
    }
    if (barrier.contains(Barrier.SUB_GROUP)) {
        return .Subgroup;
    }
    return .Workgroup;
}

/// Maps Naga `AddressSpace` to SPIR-V atomic memory `Scope`.
pub fn mapAtomicScope(space: AddressSpace): Scope {
    return switch (space) {
        .WorkGroup => .Workgroup,
        else => .Device,
    };
}

/// Maps Naga `AddressSpace` to SPIR-V atomic `MemorySemantics`.
pub fn mapAtomicSemantics(space: AddressSpace): MemorySemantics {
    return switch (space) {
        .WorkGroup => MemorySemantics.WORKGROUP_MEMORY,
        .Storage => MemorySemantics.UNIFORM_MEMORY,
        else => MemorySemantics.NONE,
    };
}

/// Maps Naga `CooperativeRole` to SPIR-V `CooperativeMatrixUse`.
pub fn mapCooperativeRole(role: CooperativeRole): CooperativeMatrixUse {
    return switch (role) {
        .A => .MatrixAKHR,
        .B => .MatrixBKHR,
        .C => .MatrixAccumulatorKHR,
    };
}

/// Returns true if a global variable of type `ty` in `space` must be wrapped in a
/// synthetic `OpTypeStruct` with `Block` decoration in SPIR-V.
/// Mirrors `naga::back::spv::helpers::global_needs_wrapper`.
pub fn globalNeedsWrapper(types: *const UniqueArena(Type), ty: Handle(Type), space: AddressSpace): bool {
    const needs_block = switch (space) {
        .Uniform | .Storage | .Immediate => true,
        else => false,
    };
    if (!needs_block) {
        return false;
    }
    return switch (types.get(ty).inner) {
        .Struct => false,
        else => true,
    };
}

/// Returns true if `ty` (or any member of a struct `ty`) contains the given `BuiltIn`.
pub fn containsBuiltin(types: *const UniqueArena(Type), ty: Handle(Type), target: BuiltIn): bool {
    return switch (types.get(ty).inner) {
        .Struct { members } => blk: {
            for (m of members) {
                if (b := m.binding) {
                    switch (b) {
                        .BuiltIn(bi) => {
                            if (bi.eql(target)) {
                                break :blk true;
                            }
                        },
                        else => {},
                    }
                }
            }
            break :blk false;
        },
        else => false,
    };
}

/// Returns true if `inner` is a scalar type.
pub fn isScalar(inner: TypeInner): bool {
    return switch (inner) {
        .Scalar => true,
        else => false,
    };
}

/// Returns true if `inner` is a vector type.
pub fn isVector(inner: TypeInner): bool {
    return switch (inner) {
        .Vector => true,
        else => false,
    };
}

/// Returns true if `inner` is a matrix type.
pub fn isMatrix(inner: TypeInner): bool {
    return switch (inner) {
        .Matrix => true,
        else => false,
    };
}

/// Returns true if `inner` is a floating-point scalar, vector, or matrix.
pub fn isFloatType(inner: TypeInner): bool {
    if (sc := inner.scalar()) {
        return sc.kind == .Float;
    }
    return false;
}

/// Returns true if `inner` is a signed integer scalar or vector.
pub fn isSignedIntType(inner: TypeInner): bool {
    if (sc := inner.scalar()) {
        return sc.kind == .Sint;
    }
    return false;
}

/// Returns true if `inner` is an unsigned integer scalar or vector.
pub fn isUnsignedIntType(inner: TypeInner): bool {
    if (sc := inner.scalar()) {
        return sc.kind == .Uint;
    }
    return false;
}

/// Returns true if `inner` is a boolean scalar or vector.
pub fn isBoolType(inner: TypeInner): bool {
    if (sc := inner.scalar()) {
        return sc.kind == .Bool;
    }
    return false;
}

/// Computes the natural matrix stride in bytes for a matrix with `rows` rows and scalar `sc`.
pub fn matrixStrideBytes(rows: VectorSize, sc: Scalar): u32 {
    const row_count: u32 = if (rows == .Tri) 4 else rows.asU32();
    return row_count * u32(sc.width);
}

// ── IEEE 754 f16 <-> f32 Polyfill Helpers (from f16_polyfill.rs) ─────────────

/// Converts an IEEE 754 binary16 bit pattern (`u16`) to IEEE 754 binary32 bits (`u32`).
pub fn f16BitsToF32Bits(h: u16): u32 {
    const sign: u32 = u32(h & 0x8000) << 16;
    const exp: u32 = u32((h >> 10) & 0x1F);
    const mant: u32 = u32(h & 0x03FF);

    if (exp == 0) {
        if (mant == 0) {
            return sign;
        }
        // Subnormal binary16 -> normalized binary32
        let m = mant;
        let e: u32 = 127 - 14;
        while ((m & 0x0400) == 0) {
            m <<= 1;
            e -= 1;
        }
        m &= 0x03FF;
        return sign | (e << 23) | (m << 13);
    }
    if (exp == 31) {
        // Inf or NaN
        return sign | 0x7F80_0000 | (mant << 13);
    }
    return sign | ((exp + (127 - 15)) << 23) | (mant << 13);
}

/// Converts an IEEE 754 binary32 bit pattern (`u32`) to IEEE 754 binary16 bits (`u16`, round-to-nearest-even).
pub fn f32BitsToF16Bits(f: u32): u16 {
    const sign: u16 = u16((f >> 16) & 0x8000);
    const exp: i32 = i32((f >> 23) & 0xFF) - 127;
    const mant: u32 = f & 0x007F_FFFF;

    if (exp == 128) {
        // Inf or NaN
        const nan_bits: u16 = if (mant != 0) u16(0x0200 | ((mant >> 13) & 0x03FF)) else 0;
        return sign | 0x7C00 | nan_bits;
    }
    if (exp > 15) {
        // Overflow -> Inf
        return sign | 0x7C00;
    }
    if (exp < -14) {
        if (exp < -24) {
            return sign;
        }
        // Subnormal binary16
        const shift: u5 = @intCast(-14 - exp);
        const full_mant: u32 = mant | 0x0080_0000;
        const shifted: u32 = full_mant >> (shift + 13);
        return sign | u16(shifted & 0x03FF);
    }
    const biased: u16 = u16(@as(u32, @intCast(exp + 15)));
    const rounded: u32 = (mant + 0x0000_1000) >> 13;
    return sign | (biased << 10) | u16(rounded & 0x03FF);
}

/// Polyfill helper for `f16` I/O when `StorageInputOutput16` is unavailable.
/// Mirrors `naga::back::spv::f16_polyfill`.
pub struct F16Polyfill {
    /// Whether `StorageInputOutput16` capability is enabled.
    use_native_io_16: bool = true,
    /// Map of polyfilled `f32` I/O variable ID -> original `f16` target type.
    polyfilled_vars: ManagedVec<F16PolyfillEntry> = ManagedVec<F16PolyfillEntry>.init(std.heap.page_allocator),

    static fn init(use_native_io_16: bool): F16Polyfill {
        return F16Polyfill{
            use_native_io_16: use_native_io_16,
            polyfilled_vars: ManagedVec<F16PolyfillEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.polyfilled_vars.deinit();
    }

    fn clear(*_) {
        _.polyfilled_vars.clearRetainingCapacity();
    }

    fn needsPolyfill(sc: Scalar): bool {
        return !_.use_native_io_16 && sc.kind == .Float && sc.width == 2;
    }

    fn registerVar(*_, allocator: std.mem.Allocator, var_id: Word, f32_type_id: Word, f16_type_id: Word): void! {
        * = allocator;
        try _.polyfilled_vars.push(F16PolyfillEntry{
            var_id: var_id,
            f32_type_id: f32_type_id,
            f16_type_id: f16_type_id,
        });
    }

    /// Emits `OpFConvert` from f32 to f16 inside `block`.
    static fn emitF32ToF16(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        block: *SpvBlock,
        f16_type_id: Word,
        val_id: Word,
    ): Word! {
        const res_id = id_gen.next();
        try block.push(allocator, try Instruction.unary(allocator, .FConvert, f16_type_id, res_id, val_id));
        return res_id;
    }

    /// Emits `OpFConvert` from f16 to f32 inside `block`.
    static fn emitF16ToF32(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        block: *SpvBlock,
        f32_type_id: Word,
        val_id: Word,
    ): Word! {
        const res_id = id_gen.next();
        try block.push(allocator, try Instruction.unary(allocator, .FConvert, f32_type_id, res_id, val_id));
        return res_id;
    }
}

/// Entry recording a polyfilled f16 varying variable.
pub struct F16PolyfillEntry {
    var_id: Word,
    f32_type_id: Word,
    f16_type_id: Word,
}

/// Helper for encoding a Naga `Literal` into 1 or 2 SPIR-V 32-bit words.
pub struct LiteralWords {
    words: [2]Word = [0, 0],
    count: u8 = 1,

    static fn fromLiteral(lit: Literal): LiteralWords {
        return switch (lit) {
            .F64(v) => blk: {
                const bits: u64 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits & 0xFFFF_FFFF), Word(bits >> 32)],
                    count: 2,
                };
            },
            .F32(v) => blk: {
                const bits: u32 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits), 0],
                    count: 1,
                };
            },
            .F16(v) => blk: {
                const bits: u16 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits), 0],
                    count: 1,
                };
            },
            .U32(v) => LiteralWords{ words: [Word(v), 0], count: 1 },
            .I32(v) => LiteralWords{ words: [Word(@as(u32, @bitCast(v))), 0], count: 1 },
            .U16(v) => LiteralWords{ words: [Word(v), 0], count: 1 },
            .I16(v) => LiteralWords{ words: [Word(@as(u16, @bitCast(v))), 0], count: 1 },
            .U64(v) => LiteralWords{
                words: [Word(v & 0xFFFF_FFFF), Word(v >> 32)],
                count: 2,
            },
            .I64(v) => blk: {
                const bits: u64 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits & 0xFFFF_FFFF), Word(bits >> 32)],
                    count: 2,
                };
            },
            .Bool(v) => LiteralWords{ words: [if (v) Word(1) else Word(0), 0], count: 1 },
            .AbstractInt(v) => blk: {
                const bits: u64 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits & 0xFFFF_FFFF), Word(bits >> 32)],
                    count: 2,
                };
            },
            .AbstractFloat(v) => blk: {
                const bits: u64 = @bitCast(v);
                break :blk LiteralWords{
                    words: [Word(bits & 0xFFFF_FFFF), Word(bits >> 32)],
                    count: 2,
                };
            },
        };
    }

    fn slice(): []const Word {
        return _.words[0..usize(_.count)];
    }
}

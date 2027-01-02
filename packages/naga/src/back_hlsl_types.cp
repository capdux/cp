// HLSL Backend core types, options, binding maps, wrapped function keys,
// reflection info, errors, and HLSL keyword/constant definitions.
// Ported from `naga-31.0.1/src/back/hlsl/{mod,keywords}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ResourceBinding,
    Binding,
    ImageDimension,
    ImageClass,
    StorageFormat,
    AddressSpace,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    SwizzleComponent,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    ShaderStage,
    EarlyDepthTest,
    Module,
} from "./ir_stmt.cp";
import {
    KeywordSet,
    CaseInsensitiveKeywordSet,
    HLSL_RESERVED,
    HLSL_RESERVED_CASE_INSENSITIVE,
} from "./keywords.cp";
import { Capabilities } from "./valid_types.cp";

// ============================================================================
// Constants & Reserved Names
// ============================================================================

/// HLSL identifier prefixes reserved by the Naga HLSL backend for synthetic helpers.
pub const RESERVED_PREFIXES: []const string = [
    "naga_",
    "Naga",
    "_group_",
    "Construct",
    "ZeroValue",
    "GetMat",
    "SetMat",
    "GetMatVec",
    "SetMatVec",
    "SetMatScalar",
    "Mat",
];

/// Special constant buffer type name for `first_vertex` / `first_instance` / `other`.
pub const SPECIAL_CBUF_TYPE: string = "NagaConstants";
/// Special constant buffer global variable name.
pub const SPECIAL_CBUF_VAR: string = "_NagaConstants";
pub const SPECIAL_FIRST_VERTEX: string = "first_vertex";
pub const SPECIAL_FIRST_INSTANCE: string = "first_instance";
pub const SPECIAL_OTHER: string = "other";

/// Location semantic prefix used for inter-stage I/O members (`LOC0`, `LOC1`, ...).
pub const LOCATION_SEMANTIC: string = "LOC";

/// Sampler heap variable names in D3D12 indirect sampler mode.
pub const SAMPLER_HEAP_VAR: string = "nagaSamplerHeap";
pub const COMPARISON_SAMPLER_HEAP_VAR: string = "nagaComparisonSamplerHeap";

/// External texture parameters struct type name.
pub const EXTERNAL_TEXTURE_PARAMS_TYPE: string = "NagaExternalTextureParams";

/// Dynamic storage buffer offsets buffer name prefix.
pub const DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX: string = "__dynamic_buffer_offsets";

/// Special HLSL built-in type names that cannot be used as user type identifiers.
pub const HLSL_TYPE_KEYWORDS: []const string = [
    "bool",
    "bool1",
    "bool2",
    "bool3",
    "bool4",
    "int",
    "int1",
    "int2",
    "int3",
    "int4",
    "uint",
    "uint1",
    "uint2",
    "uint3",
    "uint4",
    "dword",
    "half",
    "half1",
    "half2",
    "half3",
    "half4",
    "float",
    "float1",
    "float2",
    "float3",
    "float4",
    "double",
    "double1",
    "double2",
    "double3",
    "double4",
    "min16float",
    "min10float",
    "min16int",
    "min12int",
    "min16uint",
    "int16_t",
    "uint16_t",
    "int64_t",
    "uint64_t",
    "float16_t",
    "string",
    "matrix",
    "vector",
    "Texture1D",
    "Texture1DArray",
    "Texture2D",
    "Texture2DArray",
    "Texture2DMS",
    "Texture2DMSArray",
    "Texture3D",
    "TextureCube",
    "TextureCubeArray",
    "RWTexture1D",
    "RWTexture1DArray",
    "RWTexture2D",
    "RWTexture2DArray",
    "RWTexture3D",
    "Buffer",
    "RWBuffer",
    "ByteAddressBuffer",
    "RWByteAddressBuffer",
    "StructuredBuffer",
    "RWStructuredBuffer",
    "AppendStructuredBuffer",
    "ConsumeStructuredBuffer",
    "ConstantBuffer",
    "SamplerState",
    "SamplerComparisonState",
    "RaytracingAccelerationStructure",
    "RayQuery",
    "RayDesc",
];

/// Builds a `KeywordSet` containing HLSL reserved keywords.
pub fn hlslReservedKeywordSet(allocator: std.mem.Allocator): KeywordSet! {
    let ks = KeywordSet.empty();
    try ks.insertSlice(allocator, HLSL_RESERVED);
    try ks.insertSlice(allocator, HLSL_TYPE_KEYWORDS);
    return ks;
}

/// Builds a `CaseInsensitiveKeywordSet` containing HLSL case-insensitive reserved keywords.
pub fn hlslCaseInsensitiveKeywordSet(allocator: std.mem.Allocator): CaseInsensitiveKeywordSet! {
    let ks = CaseInsensitiveKeywordSet.empty();
    try ks.insertSlice(allocator, HLSL_RESERVED_CASE_INSENSITIVE);
    return ks;
}

// ============================================================================
// ShaderModel & Stage Helpers
// ============================================================================

/// An HLSL shader model version.
/// Mirrors `naga::back::hlsl::ShaderModel`.
pub enum ShaderModel: u8 {
    V5_0 = 50,
    V5_1 = 51,
    V6_0 = 60,
    V6_1 = 61,
    V6_2 = 62,
    V6_3 = 63,
    V6_4 = 64,
    V6_5 = 65,
    V6_6 = 66,
    V6_7 = 67,
    V6_8 = 68,
    V6_9 = 69,

    fn toStr(): string {
        return switch (_) {
            .V5_0 => "5_0",
            .V5_1 => "5_1",
            .V6_0 => "6_0",
            .V6_1 => "6_1",
            .V6_2 => "6_2",
            .V6_3 => "6_3",
            .V6_4 => "6_4",
            .V6_5 => "6_5",
            .V6_6 => "6_6",
            .V6_7 => "6_7",
            .V6_8 => "6_8",
            .V6_9 => "6_9",
        };
    }

    fn major(): u8 {
        return (_ as u8) / 10;
    }

    fn minor(): u8 {
        return (_ as u8) % 10;
    }

    fn isAtLeast(other: ShaderModel): bool {
        return (_ as u8) >= (other as u8);
    }

    fn isLessThan(other: ShaderModel): bool {
        return (_ as u8) < (other as u8);
    }

    fn eql(other: ShaderModel): bool {
        return (_ as u8) == (other as u8);
    }

    /// Returns true if shader model supports register space syntax (`register(t0, space1)`).
    fn supportsRegisterSpace(): bool {
        return (_ as u8) >= (ShaderModel.V5_1 as u8);
    }

    /// Returns true if shader model supports native 16-bit types (`half`, `int16_t`, `uint16_t`).
    fn supportsNative16Bit(): bool {
        return (_ as u8) >= (ShaderModel.V6_2 as u8);
    }

    /// Returns true if shader model supports Wave intrinsics (subgroups).
    fn supportsWaveOps(): bool {
        return (_ as u8) >= (ShaderModel.V6_0 as u8);
    }

    /// Returns true if shader model supports RayQuery (`RayQuery<...>`).
    fn supportsRayQuery(): bool {
        return (_ as u8) >= (ShaderModel.V6_5 as u8);
    }

    /// Returns true if shader model supports Mesh / Amplification shaders.
    fn supportsMeshShaders(): bool {
        return (_ as u8) >= (ShaderModel.V6_5 as u8);
    }

    /// Returns true if shader model supports 64-bit integer atomics.
    fn supportsInt64Atomics(): bool {
        return (_ as u8) >= (ShaderModel.V6_6 as u8);
    }

    /// Returns true if shader model supports `dot4add_i8packed` / `dot4add_u8packed`.
    fn supportsDot4Packed(): bool {
        return (_ as u8) >= (ShaderModel.V6_4 as u8);
    }
}

/// Converts a Naga `ShaderStage` to its HLSL target profile prefix (`vs`, `ps`, `cs`, `as`, `ms`, `lib`).
pub fn shaderStageToHlslStr(stage: ShaderStage): string {
    return switch (stage) {
        .Vertex => "vs",
        .Fragment => "ps",
        .Compute => "cs",
        .Task => "as",
        .Mesh => "ms",
        .RayGeneration | .AnyHit | .ClosestHit | .Miss => "lib",
    };
}

/// Formats a full HLSL target profile string such as `"ps_6_0"` or `"cs_5_1"`.
pub fn formatShaderProfile(allocator: std.mem.Allocator, stage: ShaderStage, sm: ShaderModel): ([]u8)! {
    return std.fmt.allocPrint(allocator, "{s}_{s}", [shaderStageToHlslStr(stage), sm.toStr()]);
}

// ============================================================================
// Binding Targets & Maps
// ============================================================================

/// Direct3D 12 binding information for a global variable.
/// Mirrors `naga::back::hlsl::BindTarget`.
pub struct BindTarget {
    space: u8 = 0,
    register: u32 = 0,
    binding_array_size: u32? = null,
    dynamic_storage_buffer_offsets_index: u32? = null,
    restrict_indexing: bool = false,

    static fn default(): BindTarget {
        return BindTarget{
            space: 0,
            register: 0,
            binding_array_size: null,
            dynamic_storage_buffer_offsets_index: null,
            restrict_indexing: false,
        };
    }

    static fn init(space: u8, register: u32): BindTarget {
        return BindTarget{
            space: space,
            register: register,
            binding_array_size: null,
            dynamic_storage_buffer_offsets_index: null,
            restrict_indexing: false,
        };
    }

    fn eql(other: BindTarget): bool {
        return _.space == other.space &&
            _.register == other.register &&
            std.meta.eql(_.binding_array_size, other.binding_array_size) &&
            std.meta.eql(_.dynamic_storage_buffer_offsets_index, other.dynamic_storage_buffer_offsets_index) &&
            _.restrict_indexing == other.restrict_indexing;
    }
}

/// BindTarget for dynamic storage buffer offsets.
/// Mirrors `naga::back::hlsl::OffsetsBindTarget`.
pub struct OffsetsBindTarget {
    space: u8 = 0,
    register: u32 = 0,
    size: u32 = 0,

    static fn default(): OffsetsBindTarget {
        return OffsetsBindTarget{ space: 0, register: 0, size: 0 };
    }

    fn eql(other: OffsetsBindTarget): bool {
        return _.space == other.space && _.register == other.register && _.size == other.size;
    }
}

/// Entry in `BindingMap`.
pub struct BindingMapEntry {
    key: ResourceBinding,
    target: BindTarget,
}

/// Mapping from Naga `ResourceBinding` to HLSL `BindTarget`.
/// Mirrors `naga::back::hlsl::BindingMap`.
pub struct BindingMap {
    entries: ManagedVec<BindingMapEntry> = ManagedVec<BindingMapEntry>.init(std.heap.page_allocator),

    static fn init(): BindingMap {
        return BindingMap{ entries: ManagedVec<BindingMapEntry>.init(std.heap.page_allocator) };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    fn put(*_, allocator: std.mem.Allocator, key: ResourceBinding, target: BindTarget): void! {
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                e.target = target;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(BindingMapEntry{ key: key, target: target });
    }

    fn get(key: ResourceBinding): BindTarget? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.target;
            }
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

/// Key identifying a bind group's sampler index buffer.
/// Mirrors `naga::back::hlsl::SamplerIndexBufferKey`.
pub struct SamplerIndexBufferKey {
    group: u32 = 0,

    fn eql(other: SamplerIndexBufferKey): bool {
        return _.group == other.group;
    }
}

/// HLSL binding information for the standard and comparison sampler heaps.
/// Mirrors `naga::back::hlsl::SamplerHeapBindTargets`.
pub struct SamplerHeapBindTargets {
    standard_samplers: BindTarget = BindTarget{ space: 0, register: 0 },
    comparison_samplers: BindTarget = BindTarget{ space: 1, register: 0 },

    static fn default(): SamplerHeapBindTargets {
        return SamplerHeapBindTargets{
            standard_samplers: BindTarget.init(0, 0),
            comparison_samplers: BindTarget.init(1, 0),
        };
    }

    fn eql(other: SamplerHeapBindTargets): bool {
        return _.standard_samplers.eql(other.standard_samplers) &&
            _.comparison_samplers.eql(other.comparison_samplers);
    }
}

/// Entry in `SamplerIndexBufferBindingMap`.
pub struct SamplerIndexBufferBindingEntry {
    key: SamplerIndexBufferKey,
    target: BindTarget,
}

/// Mapping of each bind group's sampler index buffer to a `BindTarget`.
/// Mirrors `naga::back::hlsl::SamplerIndexBufferBindingMap`.
pub struct SamplerIndexBufferBindingMap {
    entries: ManagedVec<SamplerIndexBufferBindingEntry> = ManagedVec<SamplerIndexBufferBindingEntry>.init(std.heap.page_allocator),

    static fn init(): SamplerIndexBufferBindingMap {
        return SamplerIndexBufferBindingMap{
            entries: ManagedVec<SamplerIndexBufferBindingEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn put(*_, allocator: std.mem.Allocator, key: SamplerIndexBufferKey, target: BindTarget): void! {
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                e.target = target;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(SamplerIndexBufferBindingEntry{ key: key, target: target });
    }

    fn get(key: SamplerIndexBufferKey): BindTarget? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.target;
            }
        }
        return null;
    }
}

/// Entry in `DynamicStorageBufferOffsetsTargets`.
pub struct DynamicStorageBufferOffsetEntry {
    group: u32,
    target: OffsetsBindTarget,
}

/// Mapping from bind group index to dynamic storage buffer offsets cbuffer target.
/// Mirrors `naga::back::hlsl::DynamicStorageBufferOffsetsTargets`.
pub struct DynamicStorageBufferOffsetsTargets {
    entries: ManagedVec<DynamicStorageBufferOffsetEntry> = ManagedVec<DynamicStorageBufferOffsetEntry>.init(std.heap.page_allocator),

    static fn init(): DynamicStorageBufferOffsetsTargets {
        return DynamicStorageBufferOffsetsTargets{
            entries: ManagedVec<DynamicStorageBufferOffsetEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn put(*_, allocator: std.mem.Allocator, group: u32, target: OffsetsBindTarget): void! {
        for (*e of _.entries.items) {
            if (e.group == group) {
                e.target = target;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(DynamicStorageBufferOffsetEntry{ group: group, target: target });
    }

    fn get(group: u32): OffsetsBindTarget? {
        for (e of _.entries.items) {
            if (e.group == group) {
                return e.target;
            }
        }
        return null;
    }
}

/// HLSL binding information for an `ImageClass.External` global variable.
/// Mirrors `naga::back::hlsl::ExternalTextureBindTarget`.
pub struct ExternalTextureBindTarget {
    planes: [3]BindTarget = [BindTarget.default(), BindTarget.default(), BindTarget.default()],
    params: BindTarget = BindTarget.default(),

    static fn default(): ExternalTextureBindTarget {
        return ExternalTextureBindTarget{
            planes: [BindTarget.default(), BindTarget.default(), BindTarget.default()],
            params: BindTarget.default(),
        };
    }
}

/// Entry in `ExternalTextureBindingMap`.
pub struct ExternalTextureBindingEntry {
    key: ResourceBinding,
    target: ExternalTextureBindTarget,
}

/// Mapping from `ResourceBinding` to `ExternalTextureBindTarget`.
/// Mirrors `naga::back::hlsl::ExternalTextureBindingMap`.
pub struct ExternalTextureBindingMap {
    entries: ManagedVec<ExternalTextureBindingEntry> = ManagedVec<ExternalTextureBindingEntry>.init(std.heap.page_allocator),

    static fn init(): ExternalTextureBindingMap {
        return ExternalTextureBindingMap{
            entries: ManagedVec<ExternalTextureBindingEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn put(*_, allocator: std.mem.Allocator, key: ResourceBinding, target: ExternalTextureBindTarget): void! {
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                e.target = target;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(ExternalTextureBindingEntry{ key: key, target: target });
    }

    fn get(key: ResourceBinding): ExternalTextureBindTarget? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.target;
            }
        }
        return null;
    }
}

/// Limits on mesh shader dispatch workgroups emitted by a task shader.
/// Mirrors `naga::back::TaskDispatchLimits`.
pub struct TaskDispatchLimits {
    max_mesh_workgroups_per_dim: u32 = 65535,
    max_mesh_workgroups_total: u32 = 65535,
}

// ============================================================================
// Options & PipelineOptions
// ============================================================================

/// Configuration used in the HLSL `Writer`.
/// Mirrors `naga::back::hlsl::Options`.
pub struct Options {
    shader_model: ShaderModel = .V5_1,
    binding_map: BindingMap = BindingMap.init(),
    fake_missing_bindings: bool = true,
    special_constants_binding: BindTarget? = null,
    immediates_target: BindTarget? = null,
    sampler_heap_target: SamplerHeapBindTargets = SamplerHeapBindTargets.default(),
    sampler_buffer_binding_map: SamplerIndexBufferBindingMap = SamplerIndexBufferBindingMap.init(),
    dynamic_storage_buffer_offsets_targets: DynamicStorageBufferOffsetsTargets = DynamicStorageBufferOffsetsTargets.init(),
    external_texture_binding_map: ExternalTextureBindingMap = ExternalTextureBindingMap.init(),
    zero_initialize_workgroup_memory: bool = true,
    restrict_indexing: bool = true,
    force_loop_bounding: bool = true,
    task_dispatch_limits: TaskDispatchLimits? = null,
    mesh_shader_primitive_indices_clamp: bool = true,
    ray_query_initialization_tracking: bool = true,

    static fn default(): Options {
        return Options{
            shader_model: .V5_1,
            binding_map: BindingMap.init(),
            fake_missing_bindings: true,
            special_constants_binding: null,
            immediates_target: null,
            sampler_heap_target: SamplerHeapBindTargets.default(),
            sampler_buffer_binding_map: SamplerIndexBufferBindingMap.init(),
            dynamic_storage_buffer_offsets_targets: DynamicStorageBufferOffsetsTargets.init(),
            external_texture_binding_map: ExternalTextureBindingMap.init(),
            zero_initialize_workgroup_memory: true,
            restrict_indexing: true,
            force_loop_bounding: true,
            task_dispatch_limits: null,
            mesh_shader_primitive_indices_clamp: true,
            ray_query_initialization_tracking: true,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.binding_map.deinit(allocator);
        _.sampler_buffer_binding_map.deinit(allocator);
        _.dynamic_storage_buffer_offsets_targets.deinit(allocator);
        _.external_texture_binding_map.deinit(allocator);
    }

    /// Resolves a Naga `ResourceBinding` to an HLSL `BindTarget`.
    /// Returns `null` when missing and `fake_missing_bindings == false`.
    fn resolveResourceBinding(res_binding: ResourceBinding): BindTarget? {
        if (target := _.binding_map.get(res_binding)) {
            return target;
        }
        if (_.fake_missing_bindings) {
            return BindTarget{
                space: u8(res_binding.group & 0xFF),
                register: res_binding.binding,
                binding_array_size: null,
                dynamic_storage_buffer_offsets_index: null,
                restrict_indexing: false,
            };
        }
        return null;
    }

    /// Resolves a Naga `ResourceBinding` for an external texture.
    fn resolveExternalTextureResourceBinding(res_binding: ResourceBinding): ExternalTextureBindTarget? {
        if (target := _.external_texture_binding_map.get(res_binding)) {
            return target;
        }
        if (_.fake_missing_bindings) {
            const fake = BindTarget{
                space: u8(res_binding.group & 0xFF),
                register: res_binding.binding,
                binding_array_size: null,
                dynamic_storage_buffer_offsets_index: null,
                restrict_indexing: false,
            };
            return ExternalTextureBindTarget{
                planes: [fake, fake, fake],
                params: fake,
            };
        }
        return null;
    }

    /// Resolves the sampler index buffer target for a given bind group.
    fn resolveSamplerIndexBufferBinding(group: u32): BindTarget? {
        const key = SamplerIndexBufferKey{ group: group };
        if (target := _.sampler_buffer_binding_map.get(key)) {
            return target;
        }
        if (_.fake_missing_bindings) {
            return BindTarget{
                space: u8(group & 0xFF),
                register: 0,
                binding_array_size: null,
                dynamic_storage_buffer_offsets_index: null,
                restrict_indexing: false,
            };
        }
        return null;
    }
}

/// Identifies a single entry point by stage and name for `PipelineOptions`.
pub struct EntryPointSelector {
    stage: ShaderStage,
    name: string,
}

/// Per-pipeline HLSL backend options.
/// Mirrors `naga::back::hlsl::PipelineOptions`.
pub struct PipelineOptions {
    entry_point: EntryPointSelector? = null,
    multisampled: bool = false,

    static fn default(): PipelineOptions {
        return PipelineOptions{
            entry_point: null,
            multisampled: false,
        };
    }
}

// ============================================================================
// Errors & ReflectionInfo
// ============================================================================

/// Error reported for a specific entry point during HLSL reflection.
/// Mirrors `naga::back::hlsl::EntryPointError`.
pub enum EntryPointError {
    MissingBinding: ResourceBinding,
}

/// Entry point binding reflection metadata.
pub struct EntryPointBinding {
    stage: ShaderStage,
    original_name: string,
    hlsl_name: string?,
    missing_binding: ResourceBinding? = null,
}

/// Result entry for a single entry point in `ReflectionInfo`.
pub enum EntryPointNameResult {
    Ok: string,
    Err: EntryPointError,
}

/// Reflection info for entry point names emitted by the HLSL backend.
/// Mirrors `naga::back::hlsl::ReflectionInfo`.
pub struct ReflectionInfo {
    entry_point_names: ManagedVec<EntryPointNameResult> = ManagedVec<EntryPointNameResult>.init(std.heap.page_allocator),
    entry_point_bindings: ManagedVec<EntryPointBinding> = ManagedVec<EntryPointBinding>.init(std.heap.page_allocator),

    static fn init(): ReflectionInfo {
        return ReflectionInfo{
            entry_point_names: ManagedVec<EntryPointNameResult>.init(std.heap.page_allocator),
            entry_point_bindings: ManagedVec<EntryPointBinding>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (item of _.entry_point_names.items) {
            switch (item) {
                .Ok => |s| unsafe { allocator.free(s) },
                .Err => {},
            }
        }
        _.entry_point_names.deinit();
        _.entry_point_bindings.deinit();
    }

    fn pushOk(*_, allocator: std.mem.Allocator, stage: ShaderStage, original_name: string, hlsl_name: string): void! {
        const dup = try unsafe { allocator.dupe(u8, hlsl_name) };
        if (_.entry_point_names.buf.len == 0) _.entry_point_names.alloc = allocator;
        try _.entry_point_names.push(.Ok(dup));
        if (_.entry_point_bindings.buf.len == 0) _.entry_point_bindings.alloc = allocator;
        try _.entry_point_bindings.push(EntryPointBinding{
            stage: stage,
            original_name: original_name,
            hlsl_name: dup,
            missing_binding: null,
        });
    }

    fn pushMissingBinding(*_, allocator: std.mem.Allocator, stage: ShaderStage, original_name: string, binding: ResourceBinding): void! {
        if (_.entry_point_names.buf.len == 0) _.entry_point_names.alloc = allocator;
        try _.entry_point_names.push(.Err(.MissingBinding(binding)));
        if (_.entry_point_bindings.buf.len == 0) _.entry_point_bindings.alloc = allocator;
        try _.entry_point_bindings.push(EntryPointBinding{
            stage: stage,
            original_name: original_name,
            hlsl_name: null,
            missing_binding: binding,
        });
    }
}

/// Detailed HLSL backend error payload.
/// Mirrors `naga::back::hlsl::Error`.
pub enum HlslError {
    IoError,
    UnsupportedScalar: Scalar,
    Unimplemented: string,
    Custom: string,
    Override,
    ResolveArraySizeError,
    EntryPointNotFound: EntryPointSelector,
    ShaderModelTooLow: {
        reason: string,
        required: ShaderModel,
    },
}

/// Zig/CP error set returned by HLSL writer routines.
pub err HlslErr {
    OutOfMemory,
    IoError,
    UnsupportedScalar,
    Unimplemented,
    Custom,
    Override,
    ResolveArraySizeError,
    EntryPointNotFound,
    ShaderModelTooLow,
    MissingBinding,
    InvalidType,
    InvalidExpression,
}

// ============================================================================
// FragmentEntryPoint
// ============================================================================

/// A fragment entry point considered when pruning unused vertex outputs.
/// Mirrors `naga::back::hlsl::FragmentEntryPoint`.
pub struct FragmentEntryPoint {
    module: *const Module,
    func: *const Function,

    static fn find(module: *const Module, ep_name: string): FragmentEntryPoint? {
        let i: usize = 0;
        while (i < module.entry_points.items.len) {
            const ep = &module.entry_points.items[i];
            if (ep.stage == .Fragment && std.mem.eql(u8, ep.name, ep_name)) {
                return FragmentEntryPoint{
                    module: module,
                    func: &ep.function,
                };
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// Wrapped Helper Keys & Deduplication Table
// ============================================================================

/// Key for a `ZeroValue<T>()` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedZeroValue`.
pub struct WrappedZeroValue {
    ty: Handle(Type),

    fn eql(other: WrappedZeroValue): bool {
        return _.ty.eql(other.ty);
    }
}

/// Key for a `NagaBufferLength*` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedArrayLength`.
pub struct WrappedArrayLength {
    writable: bool,

    fn eql(other: WrappedArrayLength): bool {
        return _.writable == other.writable;
    }
}

/// Key for a `NagaTextureSample*` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedImageSample`.
pub struct WrappedImageSample {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    clamp_to_edge: bool,

    fn eql(other: WrappedImageSample): bool {
        return _.dim == other.dim &&
            _.arrayed == other.arrayed &&
            std.meta.eql(_.class, other.class) &&
            _.clamp_to_edge == other.clamp_to_edge;
    }
}

/// Key for a `NagaTextureDimensions*` / `NagaTextureNumLevels*` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedImageQuery`.
pub struct WrappedImageQuery {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    query: WrappedImageQueryKind,

    fn eql(other: WrappedImageQuery): bool {
        return _.dim == other.dim &&
            _.arrayed == other.arrayed &&
            std.meta.eql(_.class, other.class) &&
            _.query == other.query;
    }
}

/// Query kind discriminant for `WrappedImageQuery`.
pub enum WrappedImageQueryKind: u8 {
    Size = 0,
    SizeLevel = 1,
    NumLevels = 2,
    NumLayers = 3,
    NumSamples = 4,
}

/// Key for a `NagaTextureLoad*` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedImageLoad`.
pub struct WrappedImageLoad {
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    multisampled: bool,

    fn eql(other: WrappedImageLoad): bool {
        return _.dim == other.dim &&
            _.arrayed == other.arrayed &&
            std.meta.eql(_.class, other.class) &&
            _.multisampled == other.multisampled;
    }
}

/// Key for a `Construct<T>(...)` helper function.
/// Mirrors `naga::back::hlsl::help::WrappedConstructor`.
pub struct WrappedConstructor {
    ty: Handle(Type),

    fn eql(other: WrappedConstructor): bool {
        return _.ty.eql(other.ty);
    }
}

/// Access mode for a struct member of type `matCx2` stored as `C` separate `vec2` fields.
/// Mirrors `naga::back::hlsl::help::WrappedStructMatrixAccess`.
pub enum StructMatrixAccessKind: u8 {
    Get = 0,
    Set = 1,
    SetVec = 2,
    SetScalar = 3,
}

/// Key for a `GetMat*` / `SetMat*` struct matrix helper function.
pub struct WrappedStructMatrixAccess {
    ty: Handle(Type),
    index: u32,
    kind: StructMatrixAccessKind,

    fn eql(other: WrappedStructMatrixAccess): bool {
        return _.ty.eql(other.ty) && _.index == other.index && _.kind == other.kind;
    }
}

/// Key for a standalone `MatCx2` helper (column extraction / insertion).
pub struct WrappedMatCx2 {
    columns: VectorSize,

    fn eql(other: WrappedMatCx2): bool {
        return _.columns == other.columns;
    }
}

/// Key for a wrapped math helper function (`Modf`, `Frexp`, `ExtractBits`, `InsertBits`, `Abs`, etc.).
/// Mirrors `naga::back::hlsl::help::WrappedMath`.
pub struct WrappedMathFunction {
    fun: MathFunction,
    scalar: Scalar,
    size: VectorSize?,

    fn eql(other: WrappedMathFunction): bool {
        return _.fun == other.fun &&
            _.scalar.eql(other.scalar) &&
            std.meta.eql(_.size, other.size);
    }
}

/// Key for a wrapped unary operator helper (e.g. `naga_neg` for `i32::MIN` safety).
pub struct WrappedUnaryOp {
    op: UnaryOperator,
    scalar: Scalar,
    size: VectorSize?,

    fn eql(other: WrappedUnaryOp): bool {
        return _.op == other.op &&
            _.scalar.eql(other.scalar) &&
            std.meta.eql(_.size, other.size);
    }
}

/// Key for a wrapped binary operator helper (`naga_div`, `naga_mod`).
pub struct WrappedBinaryOp {
    op: BinaryOperator,
    scalar: Scalar,
    size: VectorSize?,

    fn eql(other: WrappedBinaryOp): bool {
        return _.op == other.op &&
            _.scalar.eql(other.scalar) &&
            std.meta.eql(_.size, other.size);
    }
}

/// Key for a wrapped cast helper (`naga_f2i32`, `naga_f2u32`, `naga_f2i64`, `naga_f2u64`).
pub struct WrappedCast {
    src_scalar: Scalar,
    dst_scalar: Scalar,
    size: VectorSize?,

    fn eql(other: WrappedCast): bool {
        return _.src_scalar.eql(other.src_scalar) &&
            _.dst_scalar.eql(other.dst_scalar) &&
            std.meta.eql(_.size, other.size);
    }
}

/// Key for a wrapped bitcast helper.
pub struct WrappedBitcast {
    src_scalar: Scalar,
    src_size: VectorSize?,
    dst_scalar: Scalar,
    dst_size: VectorSize?,

    fn eql(other: WrappedBitcast): bool {
        return _.src_scalar.eql(other.src_scalar) &&
            std.meta.eql(_.src_size, other.src_size) &&
            _.dst_scalar.eql(other.dst_scalar) &&
            std.meta.eql(_.dst_size, other.dst_size);
    }
}

/// Union of all deduplicated HLSL helper function keys.
/// Mirrors `naga::back::hlsl::WrappedType`.
pub enum WrappedType {
    ZeroValue: WrappedZeroValue,
    ArrayLength: WrappedArrayLength,
    ImageSample: WrappedImageSample,
    ImageQuery: WrappedImageQuery,
    ImageLoad: WrappedImageLoad,
    ImageLoadScalar: Scalar,
    Constructor: WrappedConstructor,
    StructMatrixAccess: WrappedStructMatrixAccess,
    MatCx2: WrappedMatCx2,
    Math: WrappedMathFunction,
    UnaryOp: WrappedUnaryOp,
    BinaryOp: WrappedBinaryOp,
    Cast: WrappedCast,
    Bitcast: WrappedBitcast,
    ExternalTextureParams,

    fn eql(other: WrappedType): bool {
        return std.meta.eql(_, other);
    }
}

/// Entry mapping a `SamplerIndexBufferKey` to its generated HLSL variable name.
pub struct SamplerIndexBufferNameEntry {
    key: SamplerIndexBufferKey,
    name: string,
}

/// Deduplication tracker for emitted HLSL helper functions and sampler heap state.
/// Mirrors `naga::back::hlsl::Wrapped`.
pub struct Wrapped {
    types: ManagedVec<WrappedType> = ManagedVec<WrappedType>.init(std.heap.page_allocator),
    sampler_heaps: bool = false,
    sampler_index_buffers: ManagedVec<SamplerIndexBufferNameEntry> = ManagedVec<SamplerIndexBufferNameEntry>.init(std.heap.page_allocator),

    static fn init(): Wrapped {
        return Wrapped{
            types: ManagedVec<WrappedType>.init(std.heap.page_allocator),
            sampler_heaps: false,
            sampler_index_buffers: ManagedVec<SamplerIndexBufferNameEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.types.deinit();
        for (e of _.sampler_index_buffers.items) {
            unsafe { allocator.free(e.name); }
        }
        _.sampler_index_buffers.deinit();
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        _.types.clearRetainingCapacity();
        _.sampler_heaps = false;
        for (e of _.sampler_index_buffers.items) {
            unsafe { allocator.free(e.name); }
        }
        _.sampler_index_buffers.clearRetainingCapacity();
    }

    /// Inserts `wt` if not already present. Returns `true` if newly inserted (caller should emit it).
    fn insert(*_, allocator: std.mem.Allocator, wt: WrappedType): bool! {
        for (existing of _.types.items) {
            if (existing.eql(wt)) {
                return false;
            }
        }
        if (_.types.buf.len == 0) _.types.alloc = allocator;
        try _.types.push(wt);
        return true;
    }

    fn contains(wt: WrappedType): bool {
        for (existing of _.types.items) {
            if (existing.eql(wt)) {
                return true;
            }
        }
        return false;
    }

    fn getSamplerIndexBufferName(key: SamplerIndexBufferKey): string? {
        for (e of _.sampler_index_buffers.items) {
            if (e.key.eql(key)) {
                return e.name;
            }
        }
        return null;
    }

    fn putSamplerIndexBufferName(*_, allocator: std.mem.Allocator, key: SamplerIndexBufferKey, name: string): void! {
        for (*e of _.sampler_index_buffers.items) {
            if (e.key.eql(key)) {
                unsafe { allocator.free(e.name); }
                e.name = try unsafe { allocator.dupe(u8, name) };
                return;
            }
        }
        const dup = try unsafe { allocator.dupe(u8, name) };
        if (_.sampler_index_buffers.buf.len == 0) _.sampler_index_buffers.alloc = allocator;
        try _.sampler_index_buffers.push(SamplerIndexBufferNameEntry{
            key: key,
            name: dup,
        });
    }
}

// ============================================================================
// Entry Point Interface & Storage Access Auxiliary Types
// ============================================================================

/// Single member of a synthesized HLSL entry-point input or output struct.
/// Mirrors `naga::back::hlsl::writer::EpStructMember`.
pub struct EpStructMember {
    name: string,
    ty: Handle(Type),
    binding: Binding,
    index: u32,
}

/// Synthesized input/output struct metadata for an entry point.
/// Mirrors `naga::back::hlsl::writer::EntryPointInterface`.
pub struct EntryPointInterface {
    stage: ShaderStage,
    arg_struct_name: string? = null,
    ret_struct_name: string? = null,
    input_members: ManagedVec<EpStructMember> = ManagedVec<EpStructMember>.init(std.heap.page_allocator),
    output_members: ManagedVec<EpStructMember> = ManagedVec<EpStructMember>.init(std.heap.page_allocator),

    static fn init(stage: ShaderStage): EntryPointInterface {
        return EntryPointInterface{
            stage: stage,
            arg_struct_name: null,
            ret_struct_name: null,
            input_members: ManagedVec<EpStructMember>.init(std.heap.page_allocator),
            output_members: ManagedVec<EpStructMember>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.arg_struct_name) {
            unsafe { allocator.free(s); }
        }
        if (s := _.ret_struct_name) {
            unsafe { allocator.free(s); }
        }
        _.input_members.deinit();
        _.output_members.deinit();
    }
}

/// Entry mapping an entry point index to its `EntryPointInterface`.
pub struct EntryPointIoEntry {
    ep_index: usize,
    iface: EntryPointInterface,
}

/// One step in a lowered byte-address-buffer access chain.
/// Mirrors `naga::back::hlsl::storage::SubAccess`.
pub enum SubAccess {
    /// Constant byte offset (e.g. struct member offset or constant array index * stride).
    Offset: u32,
    /// Dynamic index expression multiplied by a constant byte stride.
    Index: {
        value: Handle(Expression),
        stride: u32,
    },
    /// Buffer offset expression (used for dynamic storage buffer offsets).
    BufferOffset: {
        group: u32,
        offset_index: u32,
    },
}

/// Value being written to a `RWByteAddressBuffer` during storage store codegen.
/// Mirrors `naga::back::hlsl::storage::StoreValue`.
pub enum StoreValue {
    /// Direct IR expression handle.
    Expression: Handle(Expression),
    /// Temporary HLSL variable name (when decomposing composite stores).
    TempIndex: {
        depth: usize,
        index: u32,
        ty: TypeInner,
    },
    /// Temporary HLSL variable name with a dynamic index.
    TempAccess: {
        depth: usize,
        base: Handle(Type),
        member_index: u32,
    },
}

/// Tracks a `matCx2` member inside a struct that must be decomposed into `C` `vec2` fields.
pub struct MatCx2InStruct {
    columns: VectorSize,
    scalar: Scalar,
}

/// Mapping from a function handle to its task payload global variable handle.
pub struct FunctionTaskPayloadEntry {
    func: Handle(Function),
    global: Handle(GlobalVariable),
}

/// Mapping from an immediate global variable handle to its raw `uint4` backing buffer name.
pub struct ImmediateRawNameEntry {
    global: Handle(GlobalVariable),
    name: string,
}

// ============================================================================
// Capabilities
// ============================================================================

/// Returns the set of Naga validation capabilities supported by the HLSL backend.
/// Mirrors `naga::back::hlsl::supported_capabilities`.
pub fn supportedCapabilities(): Capabilities {
    let caps = Capabilities.IMMEDIATES;
    caps = caps.unionWith(Capabilities.FLOAT64);
    caps = caps.unionWith(Capabilities.PRIMITIVE_INDEX);
    caps = caps.unionWith(Capabilities.TEXTURE_AND_SAMPLER_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.ACCELERATION_STRUCTURE_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_16BIT_NORM_FORMATS);
    caps = caps.unionWith(Capabilities.MULTIVIEW);
    caps = caps.unionWith(Capabilities.EARLY_DEPTH_TEST);
    caps = caps.unionWith(Capabilities.MULTISAMPLED_SHADING);
    caps = caps.unionWith(Capabilities.RAY_QUERY);
    caps = caps.unionWith(Capabilities.DUAL_SOURCE_BLENDING);
    caps = caps.unionWith(Capabilities.CUBE_ARRAY_TEXTURES);
    caps = caps.unionWith(Capabilities.SHADER_INT64);
    caps = caps.unionWith(Capabilities.SUBGROUP);
    caps = caps.unionWith(Capabilities.SHADER_INT64_ATOMIC_MIN_MAX);
    caps = caps.unionWith(Capabilities.SHADER_INT64_ATOMIC_ALL_OPS);
    caps = caps.unionWith(Capabilities.TEXTURE_ATOMIC);
    caps = caps.unionWith(Capabilities.TEXTURE_INT64_ATOMIC);
    caps = caps.unionWith(Capabilities.SHADER_FLOAT16);
    caps = caps.unionWith(Capabilities.TEXTURE_EXTERNAL);
    caps = caps.unionWith(Capabilities.SHADER_BARYCENTRICS);
    caps = caps.unionWith(Capabilities.MESH_SHADER);
    caps = caps.unionWith(Capabilities.TEXTURE_AND_SAMPLER_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.STORAGE_BUFFER_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.PER_VERTEX);
    caps = caps.unionWith(Capabilities.MEMORY_DECORATION_COHERENT);
    return caps;
}

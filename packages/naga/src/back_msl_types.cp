// MSL backend configuration types, binding maps, resolved bindings, errors,
// vertex pulling formats, bounds check policies, and wrapped function keys.
// Ported from `naga-31.0.1/src/back/msl/mod.rs` and `writer.rs`.

const std = @import("std");
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    VectorSize,
    ResourceBinding,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    CooperativeSize,
    CooperativeRole,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    ShaderStage,
    ConservativeDepth,
} from "./ir_stmt.cp";
import { NameKey, EntryPointIndex } from "./proc_namer.cp";
import { Capabilities } from "./valid_types.cp";
import {
    Coord as SamplerCoord,
    Address as SamplerAddress,
    BorderColor as SamplerBorderColor,
    Filter as SamplerFilter,
    CompareFunc as SamplerCompareFunc,
    LodRange as SamplerLodRange,
    InlineSampler as SamplerInlineSampler,
} from "./back_msl_sampler.cp";

// Re-export sampler types for callers importing from `back_msl_types.cp`.
pub type Coord = SamplerCoord;
pub type Address = SamplerAddress;
pub type BorderColor = SamplerBorderColor;
pub type Filter = SamplerFilter;
pub type CompareFunc = SamplerCompareFunc;
pub type LodRange = SamplerLodRange;
pub type InlineSampler = SamplerInlineSampler;

/// Metal resource binding slot index (0..255).
/// Mirrors `naga::back::msl::Slot`.
pub type Slot = u8;

/// Index into `Options.inline_samplers`.
/// Mirrors `naga::back::msl::InlineSamplerIndex`.
pub type InlineSamplerIndex = u8;

/// Metal standard library namespace (`metal`).
pub const MSL_NAMESPACE: string = "metal";

/// Wrapped array struct field name (`inner`).
pub const WRAPPED_ARRAY_FIELD: string = "inner";

/// Helper constants for generated MSL wrapper functions and structs.
pub const ATOMIC_REFERENCE: string = "&";
pub const ATOMIC_COMP_EXCH_FUNCTION: string = "naga_atomic_compare_exchange_weak_explicit";
pub const MODF_FUNCTION: string = "naga_modf";
pub const FREXP_FUNCTION: string = "naga_frexp";
pub const ABS_FUNCTION: string = "naga_abs";
pub const DIV_FUNCTION: string = "naga_div";
pub const DOT_FUNCTION_PREFIX: string = "naga_dot";
pub const MOD_FUNCTION: string = "naga_mod";
pub const NEG_FUNCTION: string = "naga_neg";
pub const F2I32_FUNCTION: string = "naga_f2i32";
pub const F2U32_FUNCTION: string = "naga_f2u32";
pub const F2I64_FUNCTION: string = "naga_f2i64";
pub const F2U64_FUNCTION: string = "naga_f2u64";
pub const IMAGE_LOAD_EXTERNAL_FUNCTION: string = "nagaTextureLoadExternal";
pub const IMAGE_SIZE_EXTERNAL_FUNCTION: string = "nagaTextureDimensionsExternal";
pub const IMAGE_SAMPLE_BASE_CLAMP_TO_EDGE_FUNCTION: string = "nagaTextureSampleBaseClampToEdge";
pub const ARGUMENT_BUFFER_WRAPPER_STRUCT: string = "NagaArgumentBufferWrapper";
pub const EXTERNAL_TEXTURE_WRAPPER_STRUCT: string = "NagaExternalTextureWrapper";
pub const COOPERATIVE_LOAD_FUNCTION: string = "NagaCooperativeLoad";
pub const COOPERATIVE_MULTIPLY_ADD_FUNCTION: string = "NagaCooperativeMultiplyAdd";
pub const CLAMPED_LOD_LOAD_PREFIX: string = "clamped_lod_e";
pub const REINTERPRET_PREFIX: string = "reinterpreted_";

/// Target for a sampler binding: either a hardware sampler slot or an inline sampler index.
/// Mirrors `naga::back::msl::BindSamplerTarget`.
pub enum BindSamplerTarget {
    Resource: Slot,
    Inline: InlineSamplerIndex,

    pub fn eql(other: BindSamplerTarget): bool {
        return std.meta.eql(_, other);
    }
}

/// Binding information for a Naga `ImageClass.External` global variable.
/// Mirrors `naga::back::msl::BindExternalTextureTarget`.
pub struct BindExternalTextureTarget {
    planes: [3]Slot = [0, 0, 0],
    params: Slot = 0,

    pub fn eql(other: BindExternalTextureTarget): bool {
        return _.planes[0] == other.planes[0] &&
            _.planes[1] == other.planes[1] &&
            _.planes[2] == other.planes[2] &&
            _.params == other.params;
    }
}

/// Target Metal resource slot(s) for a WGSL/SPIR-V `(group, binding)` resource.
/// Mirrors `naga::back::msl::BindTarget`.
pub struct BindTarget {
    buffer: Slot? = null,
    texture: Slot? = null,
    sampler: BindSamplerTarget? = null,
    external_texture: BindExternalTextureTarget? = null,
    mutable: bool = false,

    pub static fn default(): BindTarget {
        return BindTarget{
            buffer: null,
            texture: null,
            sampler: null,
            external_texture: null,
            mutable: false,
        };
    }

    pub static fn forBuffer(slot: Slot, mutable: bool): BindTarget {
        return BindTarget{
            buffer: slot,
            texture: null,
            sampler: null,
            external_texture: null,
            mutable: mutable,
        };
    }

    pub static fn forTexture(slot: Slot, mutable: bool): BindTarget {
        return BindTarget{
            buffer: null,
            texture: slot,
            sampler: null,
            external_texture: null,
            mutable: mutable,
        };
    }

    pub static fn forSampler(target: BindSamplerTarget): BindTarget {
        return BindTarget{
            buffer: null,
            texture: null,
            sampler: target,
            external_texture: null,
            mutable: false,
        };
    }

    pub fn eql(other: BindTarget): bool {
        return std.meta.eql(_, other);
    }
}

/// Single entry in a `BindingMap`.
pub struct BindingMapEntry {
    key: ResourceBinding,
    target: BindTarget,
}

/// Deterministic ordered map from `ResourceBinding` to `BindTarget`.
/// Mirrors `naga::back::msl::BindingMap`.
pub struct BindingMap {
    entries: std.ArrayListUnmanaged(BindingMapEntry) = std.ArrayListUnmanaged(BindingMapEntry).empty,

    pub static fn init(): BindingMap {
        return BindingMap{
            entries: std.ArrayListUnmanaged(BindingMapEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn put(*_, allocator: std.mem.Allocator, key: ResourceBinding, target: BindTarget): void! {
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                e.target = target;
                return;
            }
        }
        try _.entries.append(allocator, BindingMapEntry{ key: key, target: target });
    }

    pub fn get(key: ResourceBinding): BindTarget? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.target;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

/// Per-entry-point resource binding configuration.
/// Mirrors `naga::back::msl::EntryPointResources`.
pub struct EntryPointResources {
    resources: BindingMap = BindingMap.init(),
    immediates_buffer: Slot? = null,
    sizes_buffer: Slot? = null,

    pub static fn init(): EntryPointResources {
        return EntryPointResources{
            resources: BindingMap.init(),
            immediates_buffer: null,
            sizes_buffer: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.resources.deinit(allocator);
    }
}

/// Legacy/per-stage alias for `EntryPointResources`.
pub type PerStageResources = EntryPointResources;

/// Entry in `EntryPointResourceMap`.
pub struct EntryPointResourceEntry {
    name: string,
    resources: EntryPointResources,
}

/// Map from entry point name to its `EntryPointResources`.
/// Mirrors `naga::back::msl::EntryPointResourceMap`.
pub struct EntryPointResourceMap {
    entries: std.ArrayListUnmanaged(EntryPointResourceEntry) = std.ArrayListUnmanaged(EntryPointResourceEntry).empty,

    pub static fn init(): EntryPointResourceMap {
        return EntryPointResourceMap{
            entries: std.ArrayListUnmanaged(EntryPointResourceEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.resources.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    pub fn put(*_, allocator: std.mem.Allocator, name: string, resources: EntryPointResources): void! {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) {
                e.resources.deinit(allocator);
                e.resources = resources;
                return;
            }
        }
        try _.entries.append(allocator, EntryPointResourceEntry{ name: name, resources: resources });
    }

    pub fn get(*_, name: string): *const EntryPointResources? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                return &_.entries.items[i].resources;
            }
            i += 1;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

/// Per-stage resource map for vertex / fragment / compute / task / mesh stages.
/// Mirrors `naga::back::msl::PerStageMap`.
pub struct PerStageMap {
    vs: EntryPointResources? = null,
    fs: EntryPointResources? = null,
    cs: EntryPointResources? = null,
    ts: EntryPointResources? = null,
    ms: EntryPointResources? = null,

    pub static fn init(): PerStageMap {
        return PerStageMap{
            vs: null,
            fs: null,
            cs: null,
            ts: null,
            ms: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := &_.vs) {
            v.deinit(allocator);
        }
        if (f := &_.fs) {
            f.deinit(allocator);
        }
        if (c := &_.cs) {
            c.deinit(allocator);
        }
        if (t := &_.ts) {
            t.deinit(allocator);
        }
        if (m := &_.ms) {
            m.deinit(allocator);
        }
    }

    pub fn getForStage(*_, stage: ShaderStage): *const EntryPointResources? {
        return switch (stage) {
            .Vertex => if (_.vs != null) &_.vs.? else null,
            .Fragment => if (_.fs != null) &_.fs.? else null,
            .Compute => if (_.cs != null) &_.cs.? else null,
            .Task => if (_.ts != null) &_.ts.? else null,
            .Mesh => if (_.ms != null) &_.ms.? else null,
            else => null,
        };
    }
}

/// Bounds check policy for array/buffer/image/binding-array indexing.
/// Mirrors `naga::proc::BoundsCheckPolicy`.
pub enum BoundsCheckPolicy: u8 {
    Restrict = 0,
    ReadZeroSkipWrite = 1,
    Unchecked = 2,
}

/// Bounds check policies for each category of indexable resource.
/// Mirrors `naga::proc::BoundsCheckPolicies`.
pub struct BoundsCheckPolicies {
    index: BoundsCheckPolicy = .Unchecked,
    buffer: BoundsCheckPolicy = .Unchecked,
    image_load: BoundsCheckPolicy = .Unchecked,
    binding_array: BoundsCheckPolicy = .Unchecked,

    pub static fn default(): BoundsCheckPolicies {
        return BoundsCheckPolicies{
            index: .Unchecked,
            buffer: .Unchecked,
            image_load: .Unchecked,
            binding_array: .Unchecked,
        };
    }

    pub static fn restrictAll(): BoundsCheckPolicies {
        return BoundsCheckPolicies{
            index: .Restrict,
            buffer: .Restrict,
            image_load: .Restrict,
            binding_array: .Restrict,
        };
    }

    pub static fn readZeroSkipWriteAll(): BoundsCheckPolicies {
        return BoundsCheckPolicies{
            index: .ReadZeroSkipWrite,
            buffer: .ReadZeroSkipWrite,
            image_load: .ReadZeroSkipWrite,
            binding_array: .ReadZeroSkipWrite,
        };
    }

    pub fn contains(policy: BoundsCheckPolicy): bool {
        return _.index == policy ||
            _.buffer == policy ||
            _.image_load == policy ||
            _.binding_array == policy;
    }
}

/// Limits enforced on task shader mesh workgroup dispatches.
/// Mirrors `naga::back::TaskDispatchLimits`.
pub struct TaskDispatchLimits {
    max_mesh_workgroups_per_dim: u32,
    max_mesh_workgroups_total: u32,
}

/// Metal Shading Language version `(major, minor)`.
pub struct MslVersion {
    major: u8 = 1,
    minor: u8 = 0,

    pub static fn init(major: u8, minor: u8): MslVersion {
        return MslVersion{ major: major, minor: minor };
    }

    pub fn lt(major: u8, minor: u8): bool {
        return _.major < major || (_.major == major && _.minor < minor);
    }

    pub fn ge(major: u8, minor: u8): bool {
        return !_.lt(major, minor);
    }

    pub fn eql(other: MslVersion): bool {
        return _.major == other.major && _.minor == other.minor;
    }
}

/// WebGPU vertex attribute format for MSL vertex pulling unpacking.
/// Mirrors `wgpu_types::VertexFormat` / `naga::back::msl::AttributeMapping::format`.
pub enum VertexFormat: u8 {
    Uint8 = 0,
    Uint8x2 = 1,
    Uint8x4 = 2,
    Sint8 = 3,
    Sint8x2 = 4,
    Sint8x4 = 5,
    Unorm8 = 6,
    Unorm8x2 = 7,
    Unorm8x4 = 8,
    Snorm8 = 9,
    Snorm8x2 = 10,
    Snorm8x4 = 11,
    Uint16 = 12,
    Uint16x2 = 13,
    Uint16x4 = 14,
    Sint16 = 15,
    Sint16x2 = 16,
    Sint16x4 = 17,
    Unorm16 = 18,
    Unorm16x2 = 19,
    Unorm16x4 = 20,
    Snorm16 = 21,
    Snorm16x2 = 22,
    Snorm16x4 = 23,
    Float16 = 24,
    Float16x2 = 25,
    Float16x4 = 26,
    Float32 = 27,
    Float32x2 = 28,
    Float32x3 = 29,
    Float32x4 = 30,
    Uint32 = 31,
    Uint32x2 = 32,
    Uint32x3 = 33,
    Uint32x4 = 34,
    Sint32 = 35,
    Sint32x2 = 36,
    Sint32x3 = 37,
    Sint32x4 = 38,
    Float64 = 39,
    Float64x2 = 40,
    Float64x3 = 41,
    Float64x4 = 42,
    Unorm10_10_10_2 = 43,
    Unorm8x4Bgra = 44,

    pub fn byteSize(): u32 {
        return switch (_) {
            .Uint8 | .Sint8 | .Unorm8 | .Snorm8 => 1,
            .Uint8x2 | .Sint8x2 | .Unorm8x2 | .Snorm8x2 | .Uint16 | .Sint16 | .Unorm16 | .Snorm16 | .Float16 => 2,
            .Uint8x4 | .Sint8x4 | .Unorm8x4 | .Snorm8x4 | .Uint16x2 | .Sint16x2 | .Unorm16x2 | .Snorm16x2 | .Float16x2 | .Float32 | .Uint32 | .Sint32 | .Unorm10_10_10_2 | .Unorm8x4Bgra => 4,
            .Uint16x4 | .Sint16x4 | .Unorm16x4 | .Snorm16x4 | .Float16x4 | .Float32x2 | .Uint32x2 | .Sint32x2 | .Float64 => 8,
            .Float32x3 | .Uint32x3 | .Sint32x3 => 12,
            .Float32x4 | .Uint32x4 | .Sint32x4 | .Float64x2 => 16,
            .Float64x3 => 24,
            .Float64x4 => 32,
        };
    }

    pub fn components(): u8 {
        return switch (_) {
            .Uint8 | .Sint8 | .Unorm8 | .Snorm8 | .Uint16 | .Sint16 | .Unorm16 | .Snorm16 | .Float16 | .Float32 | .Uint32 | .Sint32 | .Float64 => 1,
            .Uint8x2 | .Sint8x2 | .Unorm8x2 | .Snorm8x2 | .Uint16x2 | .Sint16x2 | .Unorm16x2 | .Snorm16x2 | .Float16x2 | .Float32x2 | .Uint32x2 | .Sint32x2 | .Float64x2 => 2,
            .Float32x3 | .Uint32x3 | .Sint32x3 | .Float64x3 => 3,
            .Uint8x4 | .Sint8x4 | .Unorm8x4 | .Snorm8x4 | .Uint16x4 | .Sint16x4 | .Unorm16x4 | .Snorm16x4 | .Float16x4 | .Float32x4 | .Uint32x4 | .Sint32x4 | .Float64x4 | .Unorm10_10_10_2 | .Unorm8x4Bgra => 4,
        };
    }
}

/// Defines how to advance the data in vertex buffers for vertex pulling.
/// Mirrors `naga::back::msl::VertexBufferStepMode`.
pub enum VertexBufferStepMode: u8 {
    Constant = 0,
    ByVertex = 1,
    ByInstance = 2,
}

/// Mapping of a vertex buffer attribute to a shader location.
/// Mirrors `naga::back::msl::AttributeMapping`.
pub struct AttributeMapping {
    shader_location: u32,
    offset: u32,
    format: VertexFormat,
}

/// Description of a vertex buffer for MSL vertex pulling transform.
/// Mirrors `naga::back::msl::VertexBufferMapping`.
pub struct VertexBufferMapping {
    id: u32 = 0,
    stride: u32 = 0,
    step_mode: VertexBufferStepMode = .ByVertex,
    attributes: std.ArrayListUnmanaged(AttributeMapping) = std.ArrayListUnmanaged(AttributeMapping).empty,

    pub static fn init(id: u32, stride: u32, step_mode: VertexBufferStepMode): VertexBufferMapping {
        return VertexBufferMapping{
            id: id,
            stride: stride,
            step_mode: step_mode,
            attributes: std.ArrayListUnmanaged(AttributeMapping).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }
}

/// Entry mapping a `ResourceBinding` to its pipeline layout binding array length.
pub struct BindingArrayLengthEntry {
    binding: ResourceBinding,
    count: u32,
}

/// Selected entry point filter `(stage, name)` for `PipelineOptions`.
pub struct EntryPointFilter {
    stage: ShaderStage,
    name: string,
}

/// Per-pipeline MSL backend options.
/// Mirrors `naga::back::msl::PipelineOptions`.
pub struct PipelineOptions {
    entry_point: EntryPointFilter? = null,
    allow_and_force_point_size: bool = false,
    vertex_pulling_transform: bool = false,
    vertex_buffer_mappings: std.ArrayListUnmanaged(VertexBufferMapping) = std.ArrayListUnmanaged(VertexBufferMapping).empty,
    binding_array_length_map: std.ArrayListUnmanaged(BindingArrayLengthEntry) = std.ArrayListUnmanaged(BindingArrayLengthEntry).empty,

    pub static fn default(): PipelineOptions {
        return PipelineOptions{
            entry_point: null,
            allow_and_force_point_size: false,
            vertex_pulling_transform: false,
            vertex_buffer_mappings: std.ArrayListUnmanaged(VertexBufferMapping).empty,
            binding_array_length_map: std.ArrayListUnmanaged(BindingArrayLengthEntry).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*m of _.vertex_buffer_mappings.items) {
            m.deinit(allocator);
        }
        _.vertex_buffer_mappings.deinit(allocator);
        _.binding_array_length_map.deinit(allocator);
    }

    pub fn getBindingArrayLength(binding: ResourceBinding): u32? {
        for (entry of _.binding_array_length_map.items) {
            if (entry.binding.eql(binding)) {
                return entry.count;
            }
        }
        return null;
    }
}

/// Global MSL translation options.
/// Mirrors `naga::back::msl::Options`.
pub struct Options {
    lang_version: MslVersion = MslVersion.init(1, 0),
    per_entry_point_map: EntryPointResourceMap = EntryPointResourceMap.init(),
    inline_samplers: std.ArrayListUnmanaged(InlineSampler) = std.ArrayListUnmanaged(InlineSampler).empty,
    spirv_cross_compatibility: bool = false,
    fake_missing_bindings: bool = true,
    bounds_check_policies: BoundsCheckPolicies = BoundsCheckPolicies.default(),
    zero_initialize_workgroup_memory: bool = true,
    force_loop_bounding: bool = true,
    task_dispatch_limits: TaskDispatchLimits? = null,
    mesh_shader_primitive_indices_clamp: bool = true,
    emit_int_div_checks: bool = true,
    ray_query_initialization_tracking: bool = true,

    pub static fn default(): Options {
        return Options{
            lang_version: MslVersion.init(1, 0),
            per_entry_point_map: EntryPointResourceMap.init(),
            inline_samplers: std.ArrayListUnmanaged(InlineSampler).empty,
            spirv_cross_compatibility: false,
            fake_missing_bindings: true,
            bounds_check_policies: BoundsCheckPolicies.default(),
            zero_initialize_workgroup_memory: true,
            force_loop_bounding: true,
            task_dispatch_limits: null,
            mesh_shader_primitive_indices_clamp: true,
            emit_int_div_checks: true,
            ray_query_initialization_tracking: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.per_entry_point_map.deinit(allocator);
        _.inline_samplers.deinit(allocator);
    }

    pub fn getEntryPointResourcesIndex(ep: *const EntryPoint): usize? {
        let i: usize = 0;
        while (i < _.per_entry_point_map.entries.items.len) {
            if (std.mem.eql(u8, _.per_entry_point_map.entries.items[i].name, ep.name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getEntryPointResources(*_, ep: *const EntryPoint): *const EntryPointResources? {
        if (idx := _.getEntryPointResourcesIndex(ep)) {
            return &_.per_entry_point_map.entries.items[idx].resources;
        }
        return null;
    }

    pub fn getResourceBindingTarget(ep: *const EntryPoint, res_binding: ResourceBinding): BindTarget? {
        if (idx := _.getEntryPointResourcesIndex(ep)) {
            return _.per_entry_point_map.entries.items[idx].resources.resources.get(res_binding);
        }
        return null;
    }

    pub fn resolveLocalBinding(binding: Binding, mode: LocationMode): ResolvedBinding! {
        let resolved: ResolvedBinding = .Payload;
        switch (binding) {
            .BuiltIn(bi_val) => {
                let built_in = bi_val;
                switch (built_in) {
                    .Position { invariant } => {
                        if (invariant && _.lang_version.lt(2, 1)) {
                            return error.UnsupportedAttribute;
                        }
                        if (mode != .VertexOutput) {
                            built_in = .Position { invariant: false };
                        }
                    },
                    .BaseInstance => {
                        if (_.lang_version.lt(1, 2)) {
                            return error.UnsupportedAttribute;
                        }
                    },
                    .InstanceIndex => {
                        if (_.lang_version.lt(1, 2)) {
                            return error.UnsupportedAttribute;
                        }
                    },
                    .PrimitiveIndex => {
                        if (_.lang_version.lt(2, 3)) {
                            return error.UnsupportedAttribute;
                        }
                    },
                    .ViewIndex => {
                        if (_.lang_version.lt(2, 2)) {
                            return error.UnsupportedAttribute;
                        }
                    },
                    .Barycentric => {
                        if (_.lang_version.lt(2, 3)) {
                            return error.UnsupportedAttribute;
                        }
                    },
                    else => {},
                }
                resolved = .BuiltIn(built_in);
            },
            .Location { location, interpolation, sampling, blend_src, per_primitive } => {
                resolved = switch (mode) {
                    .VertexInput => .Attribute(location),
                    .FragmentOutput => blk: {
                        if (blend_src != null && _.lang_version.lt(1, 2)) {
                            return error.UnsupportedAttribute;
                        }
                        break :blk .Color {
                            location: location,
                            blend_src: blend_src,
                        };
                    },
                    .VertexOutput | .FragmentInput | .MeshOutput => blk: {
                        const interp = interpolation ?? .Perspective;
                        const samp = sampling ?? .Center;
                        const resolved_interp = ResolvedInterpolation.fromBinding(interp, samp, per_primitive);
                        if (resolved_interp == .PerVertex && _.lang_version.lt(4, 0)) {
                            return error.PerVertexNotSupported;
                        }
                        break :blk .User {
                            prefix: if (_.spirv_cross_compatibility) "locn" else "loc",
                            index: location,
                            interpolation: resolved_interp,
                        };
                    },
                    .Uniform => return error.GenericValidation,
                };
            },
        }
        return resolved;
    }

    pub fn resolveResourceBinding(ep: *const EntryPoint, res_binding: ResourceBinding): ResolvedBindingOrEpError {
        if (target := _.getResourceBindingTarget(ep, res_binding)) {
            return .Ok(.Resource(target));
        }
        if (_.fake_missing_bindings) {
            return .Ok(.User {
                prefix: "fake",
                index: 0,
                interpolation: null,
            });
        }
        return .Err(.MissingBindTarget(res_binding));
    }

    pub fn resolveImmediates(ep: *const EntryPoint): ResolvedBindingOrEpError {
        if (idx := _.getEntryPointResourcesIndex(ep)) {
            if (slot := _.per_entry_point_map.entries.items[idx].resources.immediates_buffer) {
                return .Ok(.Resource(BindTarget.forBuffer(slot, false)));
            }
        }
        if (_.fake_missing_bindings) {
            return .Ok(.User {
                prefix: "fake",
                index: 0,
                interpolation: null,
            });
        }
        return .Err(.MissingImmediateData);
    }

    pub fn resolveSizesBuffer(ep: *const EntryPoint): ResolvedBindingOrEpError {
        if (idx := _.getEntryPointResourcesIndex(ep)) {
            if (slot := _.per_entry_point_map.entries.items[idx].resources.sizes_buffer) {
                return .Ok(.Resource(BindTarget.forBuffer(slot, false)));
            }
        }
        if (_.fake_missing_bindings) {
            return .Ok(.User {
                prefix: "fake",
                index: 0,
                interpolation: null,
            });
        }
        return .Err(.MissingSizesBuffer);
    }
}

/// Points in MSL code where a pipeline input or output binding is emitted.
/// Mirrors `naga::back::msl::LocationMode`.
pub enum LocationMode: u8 {
    VertexInput = 0,
    VertexOutput = 1,
    FragmentInput = 2,
    FragmentOutput = 3,
    MeshOutput = 4,
    Uniform = 5,
}

/// Resolved Metal interpolation qualifier.
/// Mirrors `naga::back::msl::ResolvedInterpolation`.
pub enum ResolvedInterpolation: u8 {
    CenterPerspective = 0,
    CenterNoPerspective = 1,
    CentroidPerspective = 2,
    CentroidNoPerspective = 3,
    SamplePerspective = 4,
    SampleNoPerspective = 5,
    Flat = 6,
    PerVertex = 7,

    pub static fn fromBinding(
        interpolation: Interpolation,
        sampling: Sampling,
        per_primitive: bool,
    ): ResolvedInterpolation {
        if (per_primitive) {
            return .Flat;
        }
        return switch (interpolation) {
            .Perspective => switch (sampling) {
                .Center => .CenterPerspective,
                .Centroid => .CentroidPerspective,
                .Sample => .SamplePerspective,
                else => .CenterPerspective,
            },
            .Linear => switch (sampling) {
                .Center => .CenterNoPerspective,
                .Centroid => .CentroidNoPerspective,
                .Sample => .SampleNoPerspective,
                else => .CenterNoPerspective,
            },
            .Flat => .Flat,
            .PerVertex => .PerVertex,
        };
    }

    pub fn asStr(): string {
        return switch (_) {
            .CenterPerspective => "center_perspective",
            .CenterNoPerspective => "center_no_perspective",
            .CentroidPerspective => "centroid_perspective",
            .CentroidNoPerspective => "centroid_no_perspective",
            .SamplePerspective => "sample_perspective",
            .SampleNoPerspective => "sample_no_perspective",
            .Flat => "flat",
            .PerVertex => "flat",
        };
    }
}

/// Resolved Metal attribute binding (`[[...]]`).
/// Mirrors `naga::back::msl::ResolvedBinding`.
pub enum ResolvedBinding {
    BuiltIn: BuiltIn,
    Attribute: u32,
    Color: {
        location: u32,
        blend_src: u32?,
    },
    User: {
        prefix: string,
        index: u32,
        interpolation: ResolvedInterpolation?,
    },
    Resource: BindTarget,
    Payload,
    ConservativeDepth: ConservativeDepth,

    pub fn asInlineSampler(options: *const Options): *const InlineSampler? {
        switch (_) {
            .Resource(target) => {
                if (samp := target.sampler) {
                    switch (samp) {
                        .Inline(idx) => {
                            if (usize(idx) < options.inline_samplers.items.len) {
                                return &options.inline_samplers.items[usize(idx)];
                            }
                        },
                        .Resource => {},
                    }
                }
            },
            else => {},
        }
        return null;
    }

    pub fn writeFmt(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        try out.appendSlice(allocator, " [[");
        switch (_) {
            .BuiltIn(bi) => {
                const bi_name: string = switch (bi) {
                    .Position { invariant } => if (invariant) "position, invariant" else "position",
                    .ViewIndex => "amplification_id",
                    .BaseInstance => "base_instance",
                    .BaseVertex => "base_vertex",
                    .ClipDistances => "clip_distance",
                    .InstanceIndex => "instance_id",
                    .PointSize => "point_size",
                    .VertexIndex => "vertex_id",
                    .FragDepth => "depth(any)",
                    .PointCoord => "point_coord",
                    .FrontFacing => "front_facing",
                    .PrimitiveIndex => "primitive_id",
                    .Barycentric { perspective } => if (perspective) "barycentric_coord" else "barycentric_coord, center_no_perspective",
                    .SampleIndex => "sample_id",
                    .SampleMask => "sample_mask",
                    .GlobalInvocationId => "thread_position_in_grid",
                    .LocalInvocationId => "thread_position_in_threadgroup",
                    .LocalInvocationIndex => "thread_index_in_threadgroup",
                    .WorkGroupId => "threadgroup_position_in_grid",
                    .WorkGroupSize => "dispatch_threads_per_threadgroup",
                    .NumWorkGroups => "threadgroups_per_grid",
                    .NumSubgroups => "simdgroups_per_threadgroup",
                    .SubgroupId => "simdgroup_index_in_threadgroup",
                    .SubgroupSize => "threads_per_simdgroup",
                    .SubgroupInvocationId => "thread_index_in_simdgroup",
                    .CullPrimitive => "primitive_culled",
                    else => return error.UnsupportedBuiltIn,
                };
                try out.appendSlice(allocator, bi_name);
            },
            .Attribute(index) => {
                try out.appendSlice(allocator, "attribute(");
                let buf: [24]u8 = [0; 24];
                const s = std.fmt.bufPrint(&buf, "{d}", [index]) catch "0";
                try out.appendSlice(allocator, s);
                try out.appendSlice(allocator, ")");
            },
            .ConservativeDepth(cd) => {
                const qual: string = switch (cd) {
                    .GreaterEqual => "greater",
                    .LessEqual => "less",
                    .Unchanged => "any",
                };
                try out.appendSlice(allocator, "depth(");
                try out.appendSlice(allocator, qual);
                try out.appendSlice(allocator, ")");
            },
            .Color { location, blend_src } => {
                try out.appendSlice(allocator, "color(");
                let buf: [24]u8 = [0; 24];
                const s = std.fmt.bufPrint(&buf, "{d}", [location]) catch "0";
                try out.appendSlice(allocator, s);
                try out.appendSlice(allocator, ")");
                if (bs := blend_src) {
                    try out.appendSlice(allocator, " index(");
                    let bbuf: [24]u8 = [0; 24];
                    const bs_s = std.fmt.bufPrint(&bbuf, "{d}", [bs]) catch "0";
                    try out.appendSlice(allocator, bs_s);
                    try out.appendSlice(allocator, ")");
                }
            },
            .User { prefix, index, interpolation } => {
                try out.appendSlice(allocator, "user(");
                try out.appendSlice(allocator, prefix);
                let buf: [24]u8 = [0; 24];
                const s = std.fmt.bufPrint(&buf, "{d}", [index]) catch "0";
                try out.appendSlice(allocator, s);
                try out.appendSlice(allocator, ")");
                if (interp := interpolation) {
                    if (interp != .PerVertex) {
                        try out.appendSlice(allocator, ", ");
                        try out.appendSlice(allocator, interp.asStr());
                    }
                }
            },
            .Resource(target) => {
                if (id := target.buffer) {
                    try out.appendSlice(allocator, "buffer(");
                    let buf: [16]u8 = [0; 16];
                    const s = std.fmt.bufPrint(&buf, "{d}", [id]) catch "0";
                    try out.appendSlice(allocator, s);
                    try out.appendSlice(allocator, ")");
                } else if (id := target.texture) {
                    try out.appendSlice(allocator, "texture(");
                    let buf: [16]u8 = [0; 16];
                    const s = std.fmt.bufPrint(&buf, "{d}", [id]) catch "0";
                    try out.appendSlice(allocator, s);
                    try out.appendSlice(allocator, ")");
                } else if (samp := target.sampler) {
                    switch (samp) {
                        .Resource(id) => {
                            try out.appendSlice(allocator, "sampler(");
                            let buf: [16]u8 = [0; 16];
                            const s = std.fmt.bufPrint(&buf, "{d}", [id]) catch "0";
                            try out.appendSlice(allocator, s);
                            try out.appendSlice(allocator, ")");
                        },
                        .Inline => return error.UnimplementedBindTarget,
                    }
                } else {
                    return error.UnimplementedBindTarget;
                }
            },
            .Payload => {
                try out.appendSlice(allocator, "payload");
            },
        }
        try out.appendSlice(allocator, "]]");
    }
}

/// Error returned when an individual entry point cannot be translated due to missing bindings.
/// Mirrors `naga::back::msl::EntryPointError`.
pub enum EntryPointError {
    MissingBinding: string,
    MissingBindTarget: ResourceBinding,
    MissingImmediateData,
    MissingSizesBuffer,

    pub fn eql(other: EntryPointError): bool {
        return switch (_) {
            .MissingBinding(a) => switch (other) {
                .MissingBinding(b) => std.mem.eql(u8, a, b),
                else => false,
            },
            .MissingBindTarget(a) => switch (other) {
                .MissingBindTarget(b) => a.eql(b),
                else => false,
            },
            .MissingImmediateData => other == .MissingImmediateData,
            .MissingSizesBuffer => other == .MissingSizesBuffer,
        };
    }
}

/// Helper result enum for `Options.resolveResourceBinding` / `resolveImmediates` / `resolveSizesBuffer`.
pub enum ResolvedBindingOrEpError {
    Ok: ResolvedBinding,
    Err: EntryPointError,
}

/// Error set for MSL translation failures.
/// Mirrors `naga::back::msl::Error`.
pub err MslError {
    Format,
    UnimplementedBindTarget,
    UnsupportedCompose,
    UnsupportedBinaryOp,
    UnsupportedCall,
    FeatureNotImplemented,
    GenericValidation,
    UnsupportedBuiltIn,
    CapabilityNotSupported,
    UnsupportedAttribute,
    UnsupportedFunction,
    UnsupportedWritableStorageBuffer,
    UnsupportedWritableStorageTexture,
    UnsupportedRWStorageTexture,
    UnsupportedArrayOf,
    UnsupportedArrayOfType,
    UnsupportedRayTracing,
    UnsupportedCooperativeMatrix,
    UnsupportedDebugPrintf,
    Override,
    UnsupportedBitCast,
    ResolveArraySizeError,
    EntryPointNotFound,
    UnsupportedMeshShader,
    PerVertexNotSupported,
    OutOfMemory,
}

/// Result of translating a single entry point in `TranslationInfo`.
pub enum EntryPointTranslationResult {
    Ok: []u8,
    Err: EntryPointError,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Ok(ep_name) => unsafe { allocator.free(ep_name) },
            .Err => {},
        }
    }
}

/// Information about a translated MSL module returned by `writeMslString`.
/// Mirrors `naga::back::msl::TranslationInfo`.
pub struct TranslationInfo {
    entry_point_names: std.ArrayListUnmanaged(EntryPointTranslationResult) = std.ArrayListUnmanaged(EntryPointTranslationResult).empty,

    pub static fn init(): TranslationInfo {
        return TranslationInfo{
            entry_point_names: std.ArrayListUnmanaged(EntryPointTranslationResult).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*item of _.entry_point_names.items) {
            item.deinit(allocator);
        }
        _.entry_point_names.deinit(allocator);
    }
}

/// Entry point parameter description used for mesh/task wrapper functions and entry point headers.
/// Mirrors `naga::back::msl::EntryPointArgument`.
pub struct EntryPointArgument {
    ty_name: []u8,
    name: []u8,
    binding: []u8,
    init: Handle(Expression)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.ty_name); }
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.binding); }
    }
}

/// Origin of a function being emitted (regular function vs. entry point).
/// Mirrors `naga::back::msl::writer::FunctionOrigin`.
pub enum FunctionOrigin {
    Handle: Handle(Function),
    EntryPoint: EntryPointIndex,

    pub fn localKey(local_handle: Handle(LocalVariable)): NameKey {
        return switch (_) {
            .Handle(h) => .FunctionLocal { func: h, local: local_handle },
            .EntryPoint(ep) => .EntryPointLocal { ep: ep, local: local_handle },
        };
    }

    pub fn oobLocalKey(ty: Handle(Type)): NameKey {
        return switch (_) {
            .Handle(h) => .FunctionOobLocal { func: h, ty: ty },
            .EntryPoint(ep) => .EntryPointOobLocal { ep: ep, ty: ty },
        };
    }

    pub fn argKey(arg_index: u32): NameKey {
        return switch (_) {
            .Handle(h) => .FunctionArgument { func: h, arg: arg_index },
            .EntryPoint(ep) => .EntryPointArgument { ep: ep, arg: arg_index },
        };
    }
}

/// Ray query lifecycle state bitflags used for initialization tracking in MSL.
/// Mirrors `naga::back::RayQueryPoint`.
pub struct RayQueryPoint {
    bits: u32 = 0,

    pub const NONE: RayQueryPoint = RayQueryPoint{ bits: 0 };
    pub const INITIALIZED: RayQueryPoint = RayQueryPoint{ bits: 1 << 0 };
    pub const PROCEED: RayQueryPoint = RayQueryPoint{ bits: 1 << 1 };
    pub const FINISHED_TRAVERSAL: RayQueryPoint = RayQueryPoint{ bits: 1 << 2 };

    pub fn unionWith(other: RayQueryPoint): RayQueryPoint {
        return RayQueryPoint{ bits: _.bits | other.bits };
    }
}

/// Polyfill / helper functions that may be emitted on-demand before user functions.
/// Mirrors `naga::back::msl::writer::WrappedFunction`.
pub enum WrappedFunction {
    UnaryOp: {
        op: UnaryOperator,
        ty: TypeInner,
    },
    BinaryOp: {
        op: BinaryOperator,
        left_ty: TypeInner,
        right_ty: TypeInner,
    },
    Cast: {
        src_scalar: Scalar,
        dst_scalar: Scalar,
        size: VectorSize?,
    },
    Math: {
        fun: MathFunction,
        arg_ty: TypeInner,
    },
    RayQueryGetIntersection: {
        committed: bool,
    },
    ImageLoadExternal,
    ImageSampleBaseClampToEdge,
    ImageQueryExternal,
    CooperativeLoad: {
        columns: CooperativeSize,
        rows: CooperativeSize,
        scalar: Scalar,
        role: CooperativeRole,
    },
    CooperativeMultiplyAdd: {
        columns: CooperativeSize,
        rows: CooperativeSize,
        scalar: Scalar,
        role: CooperativeRole,
    },
    UnpackVertexFormat: {
        format: VertexFormat,
        target_scalar: Scalar,
        target_components: u8,
    },

    pub fn eql(other: WrappedFunction): bool {
        return switch (_) {
            .UnaryOp { op: oa, ty: ta } => switch (other) {
                .UnaryOp { op: ob, ty: tb } => oa == ob && ta.eql(tb),
                else => false,
            },
            .BinaryOp { op: oa, left_ty: la, right_ty: ra } => switch (other) {
                .BinaryOp { op: ob, left_ty: lb, right_ty: rb } => oa == ob && la.eql(lb) && ra.eql(rb),
                else => false,
            },
            .Cast { src_scalar: sa, dst_scalar: da, size: sza } => switch (other) {
                .Cast { src_scalar: sb, dst_scalar: db, size: szb } => sa.eql(sb) && da.eql(db) && sza == szb,
                else => false,
            },
            .Math { fun: fa, arg_ty: ta } => switch (other) {
                .Math { fun: fb, arg_ty: tb } => fa == fb && ta.eql(tb),
                else => false,
            },
            .RayQueryGetIntersection { committed: ca } => switch (other) {
                .RayQueryGetIntersection { committed: cb } => ca == cb,
                else => false,
            },
            .ImageLoadExternal => other == .ImageLoadExternal,
            .ImageSampleBaseClampToEdge => other == .ImageSampleBaseClampToEdge,
            .ImageQueryExternal => other == .ImageQueryExternal,
            .CooperativeLoad { columns: ca, rows: ra, scalar: sa, role: rla } => switch (other) {
                .CooperativeLoad { columns: cb, rows: rb, scalar: sb, role: rlb } => ca == cb && ra == rb && sa.eql(sb) && rla == rlb,
                else => false,
            },
            .CooperativeMultiplyAdd { columns: ca, rows: ra, scalar: sa, role: rla } => switch (other) {
                .CooperativeMultiplyAdd { columns: cb, rows: rb, scalar: sb, role: rlb } => ca == cb && ra == rb && sa.eql(sb) && rla == rlb,
                else => false,
            },
            .UnpackVertexFormat { format: fa, target_scalar: sa, target_components: ca } => switch (other) {
                .UnpackVertexFormat { format: fb, target_scalar: sb, target_components: cb } => fa == fb && sa.eql(sb) && ca == cb,
                else => false,
            },
        };
    }
}

/// Ordered deduplicated set of `WrappedFunction` keys.
pub struct WrappedFunctionSet {
    items: std.ArrayListUnmanaged(WrappedFunction) = std.ArrayListUnmanaged(WrappedFunction).empty,

    pub static fn init(): WrappedFunctionSet {
        return WrappedFunctionSet{
            items: std.ArrayListUnmanaged(WrappedFunction).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    pub fn contains(wf: WrappedFunction): bool {
        for (existing of _.items.items) {
            if (existing.eql(wf)) {
                return true;
            }
        }
        return false;
    }

    /// Inserts `wf` if not already present; returns true if newly inserted.
    pub fn insert(*_, allocator: std.mem.Allocator, wf: WrappedFunction): bool! {
        if (_.contains(wf)) {
            return false;
        }
        try _.items.append(allocator, wf);
        return true;
    }
}

/// Returns the set of Naga validation `Capabilities` supported by the MSL backend.
/// Mirrors `naga::back::msl::supported_capabilities`.
pub fn supportedCapabilities(): Capabilities {
    let caps = Capabilities.EMPTY;
    caps = caps.unionWith(Capabilities.IMMEDIATES);
    caps = caps.unionWith(Capabilities.PRIMITIVE_INDEX);
    caps = caps.unionWith(Capabilities.TEXTURE_AND_SAMPLER_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.STORAGE_BUFFER_BINDING_ARRAY);
    caps = caps.unionWith(Capabilities.CLIP_DISTANCES);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_16BIT_NORM_FORMATS);
    caps = caps.unionWith(Capabilities.MULTIVIEW);
    caps = caps.unionWith(Capabilities.EARLY_DEPTH_TEST);
    caps = caps.unionWith(Capabilities.MULTISAMPLED_SHADING);
    caps = caps.unionWith(Capabilities.RAY_QUERY);
    caps = caps.unionWith(Capabilities.DUAL_SOURCE_BLENDING);
    caps = caps.unionWith(Capabilities.CUBE_ARRAY_TEXTURES);
    caps = caps.unionWith(Capabilities.SHADER_INT64);
    caps = caps.unionWith(Capabilities.SUBGROUP);
    caps = caps.unionWith(Capabilities.SUBGROUP_BARRIER);
    caps = caps.unionWith(Capabilities.SHADER_INT64_ATOMIC_MIN_MAX);
    caps = caps.unionWith(Capabilities.SHADER_FLOAT32_ATOMIC);
    caps = caps.unionWith(Capabilities.TEXTURE_ATOMIC);
    caps = caps.unionWith(Capabilities.TEXTURE_INT64_ATOMIC);
    caps = caps.unionWith(Capabilities.SHADER_FLOAT16);
    caps = caps.unionWith(Capabilities.SHADER_INT16);
    caps = caps.unionWith(Capabilities.TEXTURE_EXTERNAL);
    caps = caps.unionWith(Capabilities.SHADER_BARYCENTRICS);
    caps = caps.unionWith(Capabilities.MESH_SHADER);
    caps = caps.unionWith(Capabilities.MESH_SHADER_POINT_TOPOLOGY);
    caps = caps.unionWith(Capabilities.TEXTURE_AND_SAMPLER_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.STORAGE_TEXTURE_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.STORAGE_BUFFER_BINDING_ARRAY_NON_UNIFORM_INDEXING);
    caps = caps.unionWith(Capabilities.COOPERATIVE_MATRIX);
    caps = caps.unionWith(Capabilities.PER_VERTEX);
    caps = caps.unionWith(Capabilities.MEMORY_DECORATION_COHERENT);
    caps = caps.unionWith(Capabilities.LINEAR_INTERPOLATION);
    caps = caps.unionWith(Capabilities.DEBUG_PRINTF);
    return caps;
}

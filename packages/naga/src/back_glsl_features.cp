// GLSL backend options, version profiles, feature detection & extension emission,
// reflection metadata, and 1:1 IR-to-GLSL conversion helpers.
// Ported from `naga-31.0.1/src/back/glsl/{mod,features,conv}.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ResourceBinding,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    AtomicFunction,
    SampleLevel,
    ImageQuery,
    DerivativeAxis,
    DerivativeControl,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
    ConservativeDepth,
} from "./ir_stmt.cp";
import { BoundsCheckPolicies } from "./proc_emitter.cp";

/// Suffix for clamped LOD variables in bounds-checked `ImageLoad`.
pub const CLAMPED_LOD_SUFFIX: string = "_clamped_lod";
/// Polyfill function name for `modf`.
pub const MODF_FUNCTION: string = "naga_modf";
/// Polyfill function name for `frexp`.
pub const FREXP_FUNCTION: string = "naga_frexp";
/// Uniform name for `first_instance` polyfill when `DRAW_PARAMETERS` is unavailable.
pub const FIRST_INSTANCE_UNIFORM: string = "naga_vs_first_instance";
/// Uniform name for `clamp_frag_depth` polyfill.
pub const CLAMP_FRAG_DEPTH_UNIFORM: string = "naga_frag_depth_clamp";

/// Target GLSL version and profile (`core` vs `es` / WebGL).
/// Mirrors `naga::back::glsl::Version`.
pub enum Version {
    /// Desktop OpenGL Core profile (e.g. 330, 400, 410, 420, 430, 450, 460).
    Desktop: u16,
    /// OpenGL ES / WebGL profile (e.g. 300, 310, 320).
    Embedded: {
        version: u16,
        is_webgl: bool,
    },

    static fn newDesktop(ver: u16): Version {
        return .Desktop(ver);
    }

    static fn newGles(ver: u16): Version {
        return .Embedded { version: ver, is_webgl: false };
    }

    static fn newWebgl(ver: u16): Version {
        return .Embedded { version: ver, is_webgl: true };
    }

    fn isEs(): bool {
        return switch (_) {
            .Desktop => false,
            .Embedded => true,
        };
    }

    fn isWebgl(): bool {
        return switch (_) {
            .Desktop => false,
            .Embedded { is_webgl } => is_webgl,
        };
    }

    fn number(): u16 {
        return switch (_) {
            .Desktop(v) => v,
            .Embedded { version } => version,
        };
    }

    fn profileStr(): string {
        return switch (_) {
            .Desktop => "core",
            .Embedded => "es",
        };
    }

    /// Returns true if this version is at least `core_ver` (Desktop) or `es_ver` (ES).
    fn supports(core_ver: u16, es_ver: u16): bool {
        return switch (_) {
            .Desktop(v) => v >= core_ver,
            .Embedded { version } => version >= es_ver,
        };
    }

    /// Returns true if this version is Desktop and at least `core_ver`.
    fn supportsCoreOnly(core_ver: u16): bool {
        return switch (_) {
            .Desktop(v) => v >= core_ver,
            .Embedded => false,
        };
    }

    fn supportsExplicitLocations(): bool {
        return _.supports(330, 300);
    }

    fn supportsIoLocations(): bool {
        return _.supports(410, 310);
    }

    fn supportsBindingQualifier(): bool {
        return _.supports(420, 310);
    }

    fn supportsStd430Layout(): bool {
        return _.supports(430, 310);
    }

    fn supportsComputeShaders(): bool {
        return _.supports(430, 310);
    }

    fn supportsStorageBuffers(): bool {
        return _.supports(430, 310);
    }

    fn supportsImageLoadStore(): bool {
        return _.supports(420, 310);
    }

    fn supportsEarlyDepthTest(): bool {
        return _.supports(420, 310);
    }

    fn supportsDerivativeControl(): bool {
        return _.supportsCoreOnly(450);
    }

    fn supportsArrayOfArrays(): bool {
        return _.supports(430, 310);
    }

    fn supportsDoubleType(): bool {
        return _.supportsCoreOnly(400);
    }

    fn supportsDualSourceBlending(): bool {
        return _.supportsCoreOnly(330);
    }

    fn supportsTextureLevels(): bool {
        return _.supportsCoreOnly(430);
    }

    fn supportsTextureSamples(): bool {
        return _.supportsCoreOnly(450);
    }

    fn supportsImageSize(): bool {
        return _.supports(430, 310);
    }

    fn supportsCubeArray(): bool {
        return _.supports(400, 320);
    }

    fn supportsMultisampledTextureArrays(): bool {
        return _.supports(330, 320);
    }

    fn supportsSampleVariables(): bool {
        return _.supports(400, 320);
    }

    fn supportsPrimitiveIndex(): bool {
        return _.supports(330, 320);
    }

    fn supportsSubgroups(): bool {
        return _.supports(430, 310);
    }

    fn writeDirective(allocator: std.mem.Allocator, out: *OwnedBytes): void! {
        const line = try std.fmt.allocPrint(allocator, "#version {d} {s}\n", [_.number(), _.profileStr()]);
        defer { unsafe { allocator.free(line); } }
        try out.appendSlice(line);
    }
}

/// Configuration flags for the GLSL backend `Writer`.
/// Mirrors `naga::back::glsl::WriterFlags`.
pub struct WriterFlags {
    bits: u32 = 0,

    pub const EMPTY: WriterFlags = WriterFlags{ bits: 0 };
    /// Flip output Y and extend Z from `[0, 1]` to `[-1, 1]` in vertex shaders.
    pub const ADJUST_COORDINATE_SPACE: WriterFlags = WriterFlags{ bits: 1 << 0 };
    /// Host supports `GL_EXT_texture_shadow_lod`.
    pub const TEXTURE_SHADOW_LOD: WriterFlags = WriterFlags{ bits: 1 << 1 };
    /// Host supports `GL_ARB_shader_draw_parameters`.
    pub const DRAW_PARAMETERS: WriterFlags = WriterFlags{ bits: 1 << 2 };
    /// Include unused items (e.g. globals not statically referenced by the entry point).
    pub const INCLUDE_UNUSED_ITEMS: WriterFlags = WriterFlags{ bits: 1 << 3 };
    /// Force emitting `gl_PointSize = 1.0;` in vertex shaders if not written by user.
    pub const FORCE_POINT_SIZE: WriterFlags = WriterFlags{ bits: 1 << 4 };

    static fn empty(): WriterFlags {
        return WriterFlags.EMPTY;
    }

    fn contains(other: WriterFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: WriterFlags): WriterFlags {
        return WriterFlags{ bits: _.bits | other.bits };
    }
}

/// Single entry in a GLSL `BindingMap` mapping a `(group, binding)` pair to a flat GLSL binding slot.
pub struct BindingMapEntry {
    resource_binding: ResourceBinding,
    bind_target: u8,
}

/// Map from Naga `ResourceBinding` (`group`, `binding`) to OpenGL flat binding indices.
/// Mirrors `naga::back::glsl::BindingMap`.
pub struct BindingMap {
    entries: ManagedVec<BindingMapEntry> = ManagedVec<BindingMapEntry>.init(std.heap.page_allocator),

    static fn init(): BindingMap {
        return BindingMap{
            entries: ManagedVec<BindingMapEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn insert(*_, allocator: std.mem.Allocator, rb: ResourceBinding, target: u8): void! {
        for (*e of _.entries.items) {
            if (e.resource_binding.eql(rb)) {
                e.bind_target = target;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(BindingMapEntry{
            resource_binding: rb,
            bind_target: target,
        });
    }

    fn get(rb: ResourceBinding): u8? {
        for (e of _.entries.items) {
            if (e.resource_binding.eql(rb)) {
                return e.bind_target;
            }
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

/// Module-wide configuration options for the GLSL backend.
/// Mirrors `naga::back::glsl::Options`.
pub struct Options {
    /// Target GLSL version and profile.
    version: Version = .Embedded { version: 300, is_webgl: false },
    /// Code generation flags.
    writer_flags: WriterFlags = WriterFlags.EMPTY,
    /// Mapping from Naga resource bindings to GLSL binding slots.
    binding_map: BindingMap = BindingMap.init(),
    /// Whether to zero-initialize `workgroup` variables at compute entry point start.
    zero_initialize_workgroup_memory: bool = true,
    /// Bounds check policies.
    bounds_check_policies: BoundsCheckPolicies = BoundsCheckPolicies.UNCHECKED,

    static fn init(version: Version): Options {
        return Options{
            version: version,
            writer_flags: WriterFlags.EMPTY,
            binding_map: BindingMap.init(),
            zero_initialize_workgroup_memory: true,
            bounds_check_policies: BoundsCheckPolicies.UNCHECKED,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.binding_map.deinit(allocator);
    }
}

/// Per-pipeline configuration options for selecting which entry point to emit in GLSL.
/// Mirrors `naga::back::glsl::PipelineOptions`.
pub struct PipelineOptions {
    /// Target shader stage.
    shader_stage: ShaderStage,
    /// Name of the entry point function in the `Module`.
    entry_point: string,
    /// Multiview view count (if multiview rendering is enabled).
    multiview: u32? = null,
}

/// Bitset of GLSL extensions / version-gated features required by a shader.
/// Mirrors `naga::back::glsl::Features`.
pub struct Features {
    bits: u32 = 0,

    pub const EMPTY: Features = Features{ bits: 0 };
    pub const BUFFER_STORAGE: Features = Features{ bits: 1 << 0 };
    pub const ARRAY_OF_ARRAYS: Features = Features{ bits: 1 << 1 };
    pub const DOUBLE_TYPE: Features = Features{ bits: 1 << 2 };
    pub const FULL_IMAGE_FORMATS: Features = Features{ bits: 1 << 3 };
    pub const MULTISAMPLED_TEXTURES: Features = Features{ bits: 1 << 4 };
    pub const MULTISAMPLED_TEXTURE_ARRAYS: Features = Features{ bits: 1 << 5 };
    pub const CUBE_TEXTURES_ARRAY: Features = Features{ bits: 1 << 6 };
    pub const COMPUTE_SHADER: Features = Features{ bits: 1 << 7 };
    pub const IMAGE_LOAD_STORE: Features = Features{ bits: 1 << 8 };
    pub const CONSERVATIVE_DEPTH: Features = Features{ bits: 1 << 9 };
    pub const NOPERSPECTIVE_QUALIFIER: Features = Features{ bits: 1 << 11 };
    pub const SAMPLE_QUALIFIER: Features = Features{ bits: 1 << 12 };
    pub const CLIP_DISTANCE: Features = Features{ bits: 1 << 13 };
    pub const CULL_DISTANCE: Features = Features{ bits: 1 << 14 };
    pub const SAMPLE_VARIABLES: Features = Features{ bits: 1 << 15 };
    pub const DYNAMIC_ARRAY_SIZE: Features = Features{ bits: 1 << 16 };
    pub const MULTI_VIEW: Features = Features{ bits: 1 << 17 };
    pub const TEXTURE_SAMPLES: Features = Features{ bits: 1 << 18 };
    pub const TEXTURE_LEVELS: Features = Features{ bits: 1 << 19 };
    pub const IMAGE_SIZE: Features = Features{ bits: 1 << 20 };
    pub const DUAL_SOURCE_BLENDING: Features = Features{ bits: 1 << 21 };
    pub const INSTANCE_INDEX: Features = Features{ bits: 1 << 22 };
    pub const TEXTURE_SHADOW_LOD: Features = Features{ bits: 1 << 23 };
    pub const SUBGROUP_OPERATIONS: Features = Features{ bits: 1 << 24 };
    pub const TEXTURE_ATOMICS: Features = Features{ bits: 1 << 25 };
    pub const SHADER_BARYCENTRICS: Features = Features{ bits: 1 << 26 };
    pub const PRIMITIVE_INDEX: Features = Features{ bits: 1 << 27 };

    static fn empty(): Features {
        return Features.EMPTY;
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: Features): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: Features): Features {
        return Features{ bits: _.bits | other.bits };
    }

    fn insert(*_, other: Features) {
        _.bits |= other.bits;
    }
}

/// Error set returned by the GLSL backend.
/// Mirrors `naga::back::glsl::Error`.
pub err GlslBackError {
    FmtError,
    OutOfMemory,
    EntryPointNotFound,
    MissingFeatures,
    UnsupportedScalar,
    UnsupportedBuiltIn,
    UnsupportedImageFormat,
    UnsupportedExpression,
    UnsupportedStatement,
    OverrideExpressionsNotResolved,
    Custom,
}

/// Tracks required GLSL `Features`, validates them against a target `Version`,
/// and emits `#extension ... : require` directives.
/// Mirrors `naga::back::glsl::FeaturesManager`.
pub struct FeaturesManager {
    features: Features = Features.EMPTY,

    static fn init(): FeaturesManager {
        return FeaturesManager{ features: Features.EMPTY };
    }

    fn request(*_, f: Features) {
        _.features.insert(f);
    }

    fn contains(f: Features): bool {
        return _.features.contains(f);
    }

    fn clear(*_) {
        _.features = Features.EMPTY;
    }

    /// Validates that every requested feature is available in `version`.
    /// Returns the bitmask of missing features (empty if all are supported).
    fn findMissing(version: Version): Features {
        let missing = Features.EMPTY;
        if (_.features.contains(Features.COMPUTE_SHADER) && !version.supportsComputeShaders()) {
            missing.insert(Features.COMPUTE_SHADER);
        }
        if (_.features.contains(Features.BUFFER_STORAGE) && !version.supportsStorageBuffers()) {
            missing.insert(Features.BUFFER_STORAGE);
        }
        if (_.features.contains(Features.DOUBLE_TYPE) && !version.supportsDoubleType()) {
            missing.insert(Features.DOUBLE_TYPE);
        }
        if (_.features.contains(Features.IMAGE_LOAD_STORE) && !version.supportsImageLoadStore()) {
            missing.insert(Features.IMAGE_LOAD_STORE);
        }
        if (_.features.contains(Features.DUAL_SOURCE_BLENDING) && !version.supportsDualSourceBlending()) {
            missing.insert(Features.DUAL_SOURCE_BLENDING);
        }
        if (_.features.contains(Features.ARRAY_OF_ARRAYS) && !version.supportsArrayOfArrays()) {
            missing.insert(Features.ARRAY_OF_ARRAYS);
        }
        if (_.features.contains(Features.DYNAMIC_ARRAY_SIZE) && !version.supportsStorageBuffers()) {
            missing.insert(Features.DYNAMIC_ARRAY_SIZE);
        }
        return missing;
    }

    /// Checks availability and returns `error.MissingFeatures` if any required feature is unavailable.
    fn checkAvailability(version: Version): void! {
        const missing = _.findMissing(version);
        if (!missing.isEmpty()) {
            return error.MissingFeatures;
        }
    }

    /// Emits `#extension ... : require` directives needed for `version` and `flags`.
    fn writeExtensions(
        allocator: std.mem.Allocator,
        out: *OwnedBytes,
        version: Version,
        flags: WriterFlags,
    ): void! {
        * = allocator;
        if (_.features.contains(Features.COMPUTE_SHADER) && !version.isEs() && version.number() < 430) {
            try out.appendSlice("#extension GL_ARB_compute_shader : require\n");
        }
        if (_.features.contains(Features.BUFFER_STORAGE) && !version.isEs() && version.number() < 430) {
            try out.appendSlice("#extension GL_ARB_shader_storage_buffer_object : require\n");
        }
        if (_.features.contains(Features.DOUBLE_TYPE) && !version.isEs() && version.number() < 400) {
            try out.appendSlice("#extension GL_ARB_gpu_shader_fp64 : require\n");
        }
        if (_.features.contains(Features.CUBE_TEXTURES_ARRAY)) {
            if (version.isEs() && version.number() < 320) {
                try out.appendSlice("#extension GL_EXT_texture_cube_map_array : require\n");
            } else if (!version.isEs() && version.number() < 400) {
                try out.appendSlice("#extension GL_ARB_texture_cube_map_array : require\n");
            }
        }
        if (_.features.contains(Features.MULTISAMPLED_TEXTURE_ARRAYS) && version.isEs() && version.number() < 320) {
            try out.appendSlice("#extension GL_OES_texture_storage_multisample_2d_array : require\n");
        }
        if (_.features.contains(Features.SAMPLE_VARIABLES) && version.isEs() && version.number() < 320) {
            try out.appendSlice("#extension GL_OES_sample_variables : require\n");
        }
        if (_.features.contains(Features.MULTI_VIEW)) {
            if (version.isWebgl()) {
                try out.appendSlice("#extension GL_OVR_multiview2 : require\n");
            } else {
                try out.appendSlice("#extension GL_EXT_multiview : require\n");
            }
        }
        if (_.features.contains(Features.CLIP_DISTANCE) && version.isEs()) {
            try out.appendSlice("#extension GL_EXT_clip_cull_distance : require\n");
        }
        if (_.features.contains(Features.CULL_DISTANCE) && version.isEs()) {
            try out.appendSlice("#extension GL_EXT_clip_cull_distance : require\n");
        }
        if (_.features.contains(Features.INSTANCE_INDEX) && flags.contains(WriterFlags.DRAW_PARAMETERS)) {
            if (!version.isEs() && version.number() < 460) {
                try out.appendSlice("#extension GL_ARB_shader_draw_parameters : require\n");
            }
        }
        if (_.features.contains(Features.TEXTURE_SHADOW_LOD) && flags.contains(WriterFlags.TEXTURE_SHADOW_LOD)) {
            try out.appendSlice("#extension GL_EXT_texture_shadow_lod : require\n");
        }
        if (_.features.contains(Features.SUBGROUP_OPERATIONS)) {
            try out.appendSlice("#extension GL_KHR_shader_subgroup_basic : require\n");
            try out.appendSlice("#extension GL_KHR_shader_subgroup_vote : require\n");
            try out.appendSlice("#extension GL_KHR_shader_subgroup_arithmetic : require\n");
            try out.appendSlice("#extension GL_KHR_shader_subgroup_ballot : require\n");
            try out.appendSlice("#extension GL_KHR_shader_subgroup_shuffle : require\n");
            try out.appendSlice("#extension GL_KHR_shader_subgroup_quad : require\n");
        }
        if (_.features.contains(Features.SHADER_BARYCENTRICS)) {
            try out.appendSlice("#extension GL_EXT_fragment_shader_barycentric : require\n");
        }
        if (_.features.contains(Features.PRIMITIVE_INDEX) && version.isEs() && version.number() < 320) {
            try out.appendSlice("#extension GL_EXT_geometry_shader : require\n");
        }
        if (_.features.contains(Features.CONSERVATIVE_DEPTH) && !version.isEs() && version.number() < 420) {
            try out.appendSlice("#extension GL_ARB_conservative_depth : require\n");
        }
        if (_.features.contains(Features.TEXTURE_ATOMICS)) {
            try out.appendSlice("#extension GL_OES_shader_image_atomic : require\n");
        }
    }

    /// Scans a `Module` and target `EntryPoint` to populate required GLSL `Features`.
    fn collectFromModule(
        *_,
        module: *const Module,
        ep: *const EntryPoint,
        pipeline_options: *const PipelineOptions,
    ) {
        if (ep.stage == .Compute) {
            _.request(Features.COMPUTE_SHADER);
        }
        if (pipeline_options.multiview != null) {
            _.request(Features.MULTI_VIEW);
        }
        if (edt := ep.early_depth_test) {
            if (edt.conservative != null) {
                _.request(Features.CONSERVATIVE_DEPTH);
            }
        }

        // Scan types
        let ti: usize = 0;
        while (ti < module.types.len()) {
            const ty = module.types.get(Handle(Type).fromUsize(ti));
            _.collectFromType(ty.inner, module);
            ti += 1;
        }

        // Scan global variables
        let gi: usize = 0;
        while (gi < module.global_variables.len()) {
            const gv = module.global_variables.get(Handle(GlobalVariable).fromUsize(gi));
            switch (gv.space) {
                .Storage => _.request(Features.BUFFER_STORAGE),
                else => {},
            }
            gi += 1;
        }

        // Scan entry point & all functions
        _.collectFromFunction(&ep.function);
        let fi: usize = 0;
        while (fi < module.functions.len()) {
            _.collectFromFunction(module.functions.getConstPtr(Handle(Function).fromUsize(fi)));
            fi += 1;
        }
    }

    fn collectFromType(*_, inner: TypeInner, module: *const Module) {
        switch (inner) {
            .Scalar(s) => {
                if (s.kind == .Float && s.width == 8) {
                    _.request(Features.DOUBLE_TYPE);
                }
            },
            .Vector { scalar } => {
                if (scalar.kind == .Float && scalar.width == 8) {
                    _.request(Features.DOUBLE_TYPE);
                }
            },
            .Matrix { scalar } => {
                if (scalar.kind == .Float && scalar.width == 8) {
                    _.request(Features.DOUBLE_TYPE);
                }
            },
            .Array { base, size } => {
                switch (size) {
                    .Dynamic => _.request(Features.DYNAMIC_ARRAY_SIZE),
                    else => {},
                }
                switch (module.types.get(base).inner) {
                    .Array => _.request(Features.ARRAY_OF_ARRAYS),
                    else => {},
                }
            },
            .Image { dim, arrayed, class: img_class } => {
                if (dim == .Cube && arrayed) {
                    _.request(Features.CUBE_TEXTURES_ARRAY);
                }
                switch (img_class) {
                    .Sampled { multi } => {
                        if (multi) {
                            _.request(Features.MULTISAMPLED_TEXTURES);
                            if (arrayed) {
                                _.request(Features.MULTISAMPLED_TEXTURE_ARRAYS);
                            }
                        }
                    },
                    .Depth { multi } => {
                        if (multi) {
                            _.request(Features.MULTISAMPLED_TEXTURES);
                            if (arrayed) {
                                _.request(Features.MULTISAMPLED_TEXTURE_ARRAYS);
                            }
                        }
                    },
                    .Storage => {
                        _.request(Features.IMAGE_LOAD_STORE);
                    },
                    .External => {},
                }
            },
            .Struct { members } => {
                for (m of members) {
                    if (b := m.binding) {
                        _.collectFromBinding(b);
                    }
                }
            },
            else => {},
        }
    }

    fn collectFromBinding(*_, binding: Binding) {
        switch (binding) {
            .BuiltIn(bi) => switch (bi) {
                .ViewIndex => _.request(Features.MULTI_VIEW),
                .ClipDistances => _.request(Features.CLIP_DISTANCE),
                .CullDistance => _.request(Features.CULL_DISTANCE),
                .InstanceIndex => _.request(Features.INSTANCE_INDEX),
                .SampleIndex | .SampleMask => _.request(Features.SAMPLE_VARIABLES),
                .PrimitiveIndex => _.request(Features.PRIMITIVE_INDEX),
                .Barycentric => _.request(Features.SHADER_BARYCENTRICS),
                .SubgroupSize | .SubgroupInvocationId | .NumSubgroups | .SubgroupId => _.request(Features.SUBGROUP_OPERATIONS),
                else => {},
            },
            .Location { interpolation, sampling, blend_src } => {
                if (interp := interpolation) {
                    if (interp == .Linear) {
                        _.request(Features.NOPERSPECTIVE_QUALIFIER);
                    }
                }
                if (samp := sampling) {
                    if (samp == .Sample) {
                        _.request(Features.SAMPLE_QUALIFIER);
                    }
                }
                if (blend_src != null) {
                    _.request(Features.DUAL_SOURCE_BLENDING);
                }
            },
        }
    }

    fn collectFromFunction(*_, func: *const Function) {
        for (arg of func.arguments.items) {
            if (b := arg.binding) {
                _.collectFromBinding(b);
            }
        }
        if (res := func.result) {
            if (b := res.binding) {
                _.collectFromBinding(b);
            }
        }
        let ei: usize = 0;
        while (ei < func.expressions.len()) {
            const expr = func.expressions.get(Handle(Expression).fromUsize(ei));
            switch (expr) {
                .ImageQuery { query } => switch (query) {
                    .NumLevels => _.request(Features.TEXTURE_LEVELS),
                    .NumSamples => _.request(Features.TEXTURE_SAMPLES),
                    else => {},
                },
                .ImageSample { depth_ref, level } => {
                    if (depth_ref != null) {
                        switch (level) {
                            .Exact | .Zero | .Gradient => _.request(Features.TEXTURE_SHADOW_LOD),
                            else => {},
                        }
                    }
                },
                else => {},
            }
            ei += 1;
        }
        _.collectFromBlock(&func.body);
    }

    fn collectFromBlock(*_, block: *const Block) {
        let si: usize = 0;
        while (si < block.body.items.len) {
            switch (block.body.items[si]) {
                .Block => |*b| _.collectFromBlock(b),
                .If => |*i| {
                    _.collectFromBlock(&i.accept);
                    _.collectFromBlock(&i.reject);
                },
                .Switch => |*sw| {
                    let ci: usize = 0;
                    while (ci < sw.cases.items.len) {
                        _.collectFromBlock(&sw.cases.items[ci].body);
                        ci += 1;
                    }
                },
                .Loop => |*lp| {
                    _.collectFromBlock(&lp.body);
                    _.collectFromBlock(&lp.continuing);
                },
                .ImageStore => _.request(Features.IMAGE_LOAD_STORE),
                .ImageAtomic => _.request(Features.TEXTURE_ATOMICS),
                .SubgroupBallot | .SubgroupGather | .SubgroupCollectiveOperation | .SubgroupBallotFindBit => {
                    _.request(Features.SUBGROUP_OPERATIONS);
                },
                else => {},
            }
            si += 1;
        }
    }
}

/// Mapping from a synthesized GLSL combined texture-sampler uniform name back to its Naga handles.
/// Mirrors `naga::back::glsl::TextureMapping`.
pub struct TextureMapping {
    /// GLSL uniform name (owned by `ReflectionInfo`).
    glsl_name: []u8,
    /// Handle to the texture `GlobalVariable`.
    texture: Handle(GlobalVariable),
    /// Handle to the sampler `GlobalVariable`, if paired with a sampler.
    sampler: Handle(GlobalVariable)? = null,
}

/// Entry mapping a GLSL uniform / storage block name to its `GlobalVariable` handle.
pub struct UniformReflectionEntry {
    handle: Handle(GlobalVariable),
    glsl_name: []u8,
}

/// Entry recording a varying location emitted by the GLSL writer.
pub struct VaryingReflectionEntry {
    location: u32,
    glsl_name: []u8,
    is_output: bool,
}

/// Reflection metadata returned alongside generated GLSL source code.
/// Mirrors `naga::back::glsl::ReflectionInfo`.
pub struct ReflectionInfo {
    /// Map of combined texture-sampler uniform names to their original Naga texture/sampler handles.
    texture_mapping: ManagedVec<TextureMapping> = ManagedVec<TextureMapping>.init(std.heap.page_allocator),
    /// Map of uniform/storage global variables to their GLSL names.
    uniforms: ManagedVec<UniformReflectionEntry> = ManagedVec<UniformReflectionEntry>.init(std.heap.page_allocator),
    /// List of varying I/O variables emitted by this entry point.
    varyings: ManagedVec<VaryingReflectionEntry> = ManagedVec<VaryingReflectionEntry>.init(std.heap.page_allocator),
    /// Whether `naga_vs_first_instance` uniform was emitted.
    uses_first_instance_uniform: bool = false,
    /// Whether `naga_frag_depth_clamp` uniform was emitted.
    uses_frag_depth_clamp: bool = false,

    static fn init(): ReflectionInfo {
        return ReflectionInfo{
            texture_mapping: ManagedVec<TextureMapping>.init(std.heap.page_allocator),
            uniforms: ManagedVec<UniformReflectionEntry>.init(std.heap.page_allocator),
            varyings: ManagedVec<VaryingReflectionEntry>.init(std.heap.page_allocator),
            uses_first_instance_uniform: false,
            uses_frag_depth_clamp: false,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (tm of _.texture_mapping.items) {
            unsafe { allocator.free(tm.glsl_name); }
        }
        for (u of _.uniforms.items) {
            unsafe { allocator.free(u.glsl_name); }
        }
        for (v of _.varyings.items) {
            unsafe { allocator.free(v.glsl_name); }
        }
        _.texture_mapping.deinit();
        _.uniforms.deinit();
        _.varyings.deinit();
    }

    fn addTextureMapping(
        *_,
        allocator: std.mem.Allocator,
        name: string,
        texture: Handle(GlobalVariable),
        sampler: Handle(GlobalVariable)?,
    ): void! {
        const owned = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(owned); } }
        if (_.texture_mapping.buf.len == 0) _.texture_mapping.alloc = allocator;
        try _.texture_mapping.push(TextureMapping{
            glsl_name: owned,
            texture: texture,
            sampler: sampler,
        });
    }

    fn findCombinedSamplerName(
        texture: Handle(GlobalVariable),
        sampler: Handle(GlobalVariable)?,
    ): string? {
        for (tm of _.texture_mapping.items) {
            if (!tm.texture.eql(texture)) {
                continue;
            }
            const samp_match = if (a := tm.sampler) (if (b := sampler) a.eql(b) else false) else (sampler == null);
            if (samp_match) {
                return tm.glsl_name;
            }
        }
        return null;
    }

    fn addUniform(*_, allocator: std.mem.Allocator, handle: Handle(GlobalVariable), name: string): void! {
        const owned = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(owned); } }
        if (_.uniforms.buf.len == 0) _.uniforms.alloc = allocator;
        try _.uniforms.push(UniformReflectionEntry{
            handle: handle,
            glsl_name: owned,
        });
    }

    fn addVarying(*_, allocator: std.mem.Allocator, location: u32, name: string, is_output: bool): void! {
        const owned = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(owned); } }
        if (_.varyings.buf.len == 0) _.varyings.alloc = allocator;
        try _.varyings.push(VaryingReflectionEntry{
            location: location,
            glsl_name: owned,
            is_output: is_output,
        });
    }
}

/// Options controlling how a varying or built-in variable is formatted in GLSL.
/// Mirrors `naga::back::glsl::VaryingOptions`.
pub struct VaryingOptions {
    output: bool = false,
    targeting_webgl: bool = false,
    draw_parameters: bool = false,
}

/// GLSL scalar type spelling: prefix (for `ivec`/`uvec`/`bvec`/`dvec`) and full scalar name.
/// Mirrors `naga::back::glsl::conv::ScalarString`.
pub struct ScalarString {
    prefix: string,
    full: string,
}

/// Converts a Naga `Scalar` into its GLSL prefix and full type name.
/// Mirrors `naga::back::glsl::conv::glsl_scalar`.
pub fn glslScalar(scalar: Scalar): ScalarString! {
    return switch (scalar.kind) {
        .Sint => switch (scalar.width) {
            2 => ScalarString{ prefix: "i16", full: "int16_t" },
            4 => ScalarString{ prefix: "i", full: "int" },
            8 => ScalarString{ prefix: "i64", full: "int64_t" },
            else => error.UnsupportedScalar,
        },
        .Uint => switch (scalar.width) {
            2 => ScalarString{ prefix: "u16", full: "uint16_t" },
            4 => ScalarString{ prefix: "u", full: "uint" },
            8 => ScalarString{ prefix: "u64", full: "uint64_t" },
            else => error.UnsupportedScalar,
        },
        .Float => switch (scalar.width) {
            2 => ScalarString{ prefix: "f16", full: "float16_t" },
            4 => ScalarString{ prefix: "", full: "float" },
            8 => ScalarString{ prefix: "d", full: "double" },
            else => error.UnsupportedScalar,
        },
        .Bool => ScalarString{ prefix: "b", full: "bool" },
        .AbstractInt | .AbstractFloat => error.UnsupportedScalar,
    };
}

/// Converts a Naga `BuiltIn` into its GLSL built-in variable expression.
/// Mirrors `naga::back::glsl::conv::glsl_built_in`.
pub fn glslBuiltIn(built_in: BuiltIn, options: VaryingOptions): string {
    return switch (built_in) {
        .Position => if (options.output) "gl_Position" else "gl_FragCoord",
        .ViewIndex => if (options.targeting_webgl) "gl_ViewID_OVR" else "uint(gl_ViewIndex)",
        .BaseInstance => "uint(gl_BaseInstance)",
        .BaseVertex => "uint(gl_BaseVertex)",
        .ClipDistances => "gl_ClipDistance",
        .CullDistance => "gl_CullDistance",
        .InstanceIndex => if (options.draw_parameters) "(uint(gl_InstanceID) + uint(gl_BaseInstanceARB))" else "(uint(gl_InstanceID) + naga_vs_first_instance)",
        .PointSize => "gl_PointSize",
        .VertexIndex => "uint(gl_VertexID)",
        .DrawIndex => "gl_DrawID",
        .FragDepth => "gl_FragDepth",
        .PointCoord => "gl_PointCoord",
        .FrontFacing => "gl_FrontFacing",
        .PrimitiveIndex => "uint(gl_PrimitiveID)",
        .Barycentric { perspective } => if (perspective) "gl_BaryCoordEXT" else "gl_BaryCoordNoPerspEXT",
        .SampleIndex => "gl_SampleID",
        .SampleMask => if (options.output) "gl_SampleMask" else "gl_SampleMaskIn",
        .GlobalInvocationId => "gl_GlobalInvocationID",
        .LocalInvocationId => "gl_LocalInvocationID",
        .LocalInvocationIndex => "gl_LocalInvocationIndex",
        .WorkGroupId => "gl_WorkGroupID",
        .WorkGroupSize => "gl_WorkGroupSize",
        .NumWorkGroups => "gl_NumWorkGroups",
        .NumSubgroups => "gl_NumSubgroups",
        .SubgroupId => "gl_SubgroupID",
        .SubgroupSize => "gl_SubgroupSize",
        .SubgroupInvocationId => "gl_SubgroupInvocationID",
        else => "gl_UnsupportedBuiltIn",
    };
}

/// Converts a `StorageFormat` to its GLSL `layout(...)` image format qualifier.
/// Mirrors `naga::back::glsl::conv::glsl_storage_format`.
pub fn glslStorageFormat(fmt: StorageFormat): string! {
    return switch (fmt) {
        .R8Unorm => "r8",
        .R8Snorm => "r8_snorm",
        .R8Uint => "r8ui",
        .R8Sint => "r8i",
        .R16Uint => "r16ui",
        .R16Sint => "r16i",
        .R16Float => "r16f",
        .Rg8Unorm => "rg8",
        .Rg8Snorm => "rg8_snorm",
        .Rg8Uint => "rg8ui",
        .Rg8Sint => "rg8i",
        .R32Uint => "r32ui",
        .R32Sint => "r32i",
        .R32Float => "r32f",
        .Rg16Uint => "rg16ui",
        .Rg16Sint => "rg16i",
        .Rg16Float => "rg16f",
        .Rgba8Unorm => "rgba8",
        .Rgba8Snorm => "rgba8_snorm",
        .Rgba8Uint => "rgba8ui",
        .Rgba8Sint => "rgba8i",
        .Rgb10a2Uint => "rgb10_a2ui",
        .Rgb10a2Unorm => "rgb10_a2",
        .Rg11b10Ufloat => "r11f_g11f_b10f",
        .R64Uint => "r64ui",
        .Rg32Uint => "rg32ui",
        .Rg32Sint => "rg32i",
        .Rg32Float => "rg32f",
        .Rgba16Uint => "rgba16ui",
        .Rgba16Sint => "rgba16i",
        .Rgba16Float => "rgba16f",
        .Rgba32Uint => "rgba32ui",
        .Rgba32Sint => "rgba32i",
        .Rgba32Float => "rgba32f",
        .R16Unorm => "r16",
        .R16Snorm => "r16_snorm",
        .Rg16Unorm => "rg16",
        .Rg16Snorm => "rg16_snorm",
        .Rgba16Unorm => "rgba16",
        .Rgba16Snorm => "rgba16_snorm",
        .Bgra8Unorm => error.UnsupportedImageFormat,
    };
}

/// Converts a Naga `Interpolation` qualifier to its GLSL spelling.
pub fn glslInterpolation(interp: Interpolation): string {
    return switch (interp) {
        .Perspective => "smooth",
        .Linear => "noperspective",
        .Flat => "flat",
        .PerVertex => "pervertexEXT",
    };
}

/// Converts a Naga `Sampling` qualifier to its GLSL auxiliary storage qualifier (or `null`).
pub fn glslSampling(samp: Sampling): string? {
    return switch (samp) {
        .Center | .First | .Either => null,
        .Centroid => "centroid",
        .Sample => "sample",
    };
}

/// Converts a Naga `ImageDimension` to its GLSL sampler/image suffix (`"1D"`, `"2D"`, `"3D"`, `"Cube"`).
pub fn glslDimension(dim: ImageDimension): string {
    return switch (dim) {
        .D1 => "1D",
        .D2 => "2D",
        .D3 => "3D",
        .Cube => "Cube",
    };
}

/// Returns the GLSL atomic function suffix (`"Add"`, `"And"`, `"Or"`, `"Xor"`, `"Min"`, `"Max"`, `"Exchange"`, `"CompSwap"`).
pub fn glslAtomicFunction(fun: AtomicFunction): string {
    return switch (fun) {
        .Add | .Subtract => "Add",
        .And => "And",
        .InclusiveOr => "Or",
        .ExclusiveOr => "Xor",
        .Min => "Min",
        .Max => "Max",
        .Exchange { compare } => if (compare == null) "Exchange" else "CompSwap",
    };
}

/// Returns true if a variable in `space` can have an inline initializer in GLSL.
pub fn glslAddressSpaceInitializable(space: AddressSpace): bool {
    return switch (space) {
        .Function | .Private => true,
        else => false,
    };
}

/// Returns the GLSL memory access qualifier (`"readonly"`, `"writeonly"`, or `null` for read_write).
pub fn glslStorageAccessQualifier(access: StorageAccess): string? {
    const can_load = access.contains(StorageAccess.LOAD);
    const can_store = access.contains(StorageAccess.STORE);
    if (can_load && !can_store) {
        return "readonly";
    }
    if (!can_load && can_store) {
        return "writeonly";
    }
    return null;
}

/// Returns the GLSL derivative built-in function name for `(axis, ctrl, version)`.
pub fn glslDerivativeFunction(axis: DerivativeAxis, ctrl: DerivativeControl, version: Version): string {
    const use_ctrl = version.supportsDerivativeControl();
    return switch (axis) {
        .X => if (!use_ctrl) "dFdx" else switch (ctrl) {
            .Coarse => "dFdxCoarse",
            .Fine => "dFdxFine",
            .None => "dFdx",
        },
        .Y => if (!use_ctrl) "dFdy" else switch (ctrl) {
            .Coarse => "dFdyCoarse",
            .Fine => "dFdyFine",
            .None => "dFdy",
        },
        .Width => if (!use_ctrl) "fwidth" else switch (ctrl) {
            .Coarse => "fwidthCoarse",
            .Fine => "fwidthFine",
            .None => "fwidth",
        },
    };
}

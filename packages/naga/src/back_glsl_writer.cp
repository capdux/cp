// GLSL backend top-level writer: module header, extensions, types, globals,
// interface blocks, combined texture-sampler mappings, varyings, functions,
// entry points, statements, polyfills, reflection info, and `writeGlslString`.
// Ported from `naga-31.0.1/src/back/glsl/{mod,conv,writer}.rs`.

const std = @import("std");
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import { KeywordSet, CaseInsensitiveKeywordSet, GLSL_RESERVED } from "./keywords.cp";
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
    Interpolation,
    Sampling,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ResourceBinding,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    AtomicFunction,
    SampleLevel,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    FunctionResult,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
    ConservativeDepth,
    EarlyDepthTest,
} from "./ir_stmt.cp";
import { Namer, NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { Layouter } from "./proc_layouter.cp";
import { BoundsCheckPolicies } from "./proc_emitter.cp";
import {
    Level,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
    ContinueCtx,
} from "./back_common.cp";
import { Capabilities, FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    MODF_FUNCTION,
    FREXP_FUNCTION,
    FIRST_INSTANCE_UNIFORM,
    CLAMP_FRAG_DEPTH_UNIFORM,
    Version,
    WriterFlags,
    Options,
    PipelineOptions,
    Features,
    FeaturesManager,
    TextureMapping,
    UniformReflectionEntry,
    VaryingReflectionEntry,
    ReflectionInfo,
    VaryingOptions,
    glslScalar,
    glslBuiltIn,
    glslStorageFormat,
    glslInterpolation,
    glslSampling,
    glslDimension,
    glslAddressSpaceInitializable,
    glslStorageAccessQualifier,
} from "./back_glsl_features.cp";
import {
    GLSL_BAKE_PREFIX,
    GlslBakedName,
    CombinedSamplerEntry,
    GlslPolyfillFlags,
    glslAppendFmt,
    writeGlslIndent,
    glslVectorSizeU32,
    writeGlslVectorType,
    writeGlslMatrixType,
    writeGlslArraySize,
    writeGlslValueType,
    writeGlslType,
    writeGlslFullType,
    writeGlslImageType,
    writeGlslZeroInitValue,
    writeGlslLiteral,
    writeGlslConstExpr,
    GlslExprEmitter,
} from "./back_glsl_writer_expr.cp";

// ============================================================================
// Reserved Prefixes, Error Types, and Helper Metadata (from `back/glsl/mod.rs`)
// ============================================================================

/// Reserved identifier prefixes for the GLSL backend.
pub const GLSL_RESERVED_PREFIXES: []const string = [
    "gl_",
    "naga_",
    "_e",
    "_vs2fs_",
    "_fs2p_",
    "_group_",
];

/// Error returned by the GLSL backend during code generation.
/// Mirrors `naga::back::glsl::Error`.
pub enum GlslError {
    FmtError,
    MissingFeatures: Features,
    MultipleFilesNotSupported,
    VersionNotSupported,
    EntryPointNotFound,
    UnsupportedExternal: string,
    UnsupportedScalar: Scalar,
    ImageMultipleSamplers,
    Custom: string,
    Override,
    FirstInstanceNotSupported,
    UnsupportedType,
    UnsupportedExpression,
    UnsupportedStatement,
}

/// Monotonic unique ID generator for anonymous GLSL interface blocks and helpers.
/// Mirrors `naga::back::glsl::IdGenerator`.
pub struct IdGenerator {
    next_id: u32 = 0,

    static fn init(): IdGenerator {
        return IdGenerator{ next_id: 0 };
    }

    fn generate(*_): u32 {
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }
}

/// Describes a single leaf uniform item inside an emulated push-constant / immediate block.
/// Mirrors `naga::back::glsl::ImmediateItem`.
pub struct ImmediateItem {
    name: []u8,
    ty: Handle(Type),
    offset: u32,
}

/// Helper for formatting GLSL varying variable names (`_vs2fs_locationN`, `_fs2p_locationN`, etc.).
/// Mirrors `naga::back::glsl::VaryingName`.
pub struct VaryingName {
    location: u32,
    stage: ShaderStage,
    is_output: bool,

    fn format(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        const prefix: string = switch (_.stage) {
            .Vertex => if (_.is_output) "_vs2fs_location" else "_p2vs_location",
            .Fragment => if (_.is_output) "_fs2p_location" else "_vs2fs_location",
            else => if (_.is_output) "_out_location" else "_in_location",
        };
        try glslAppendFmt(allocator, out, "{s}{d}", .{ prefix, _.location });
    }
}

/// Returns whether a Naga type supports GLSL value initialization (`T(0)`).
/// Mirrors `naga::back::glsl::is_value_init_supported`.
pub fn isValueInitSupported(module: *const Module, ty: Handle(Type)): bool {
    return switch (module.types.get(ty).inner) {
        .Scalar | .Vector | .Matrix => true,
        .Array { base, size } => switch (size) {
            .Constant => isValueInitSupported(module, base),
            else => false,
        },
        .Struct { members } => {
            for (m of members) {
                if (!isValueInitSupported(module, m.ty)) {
                    return false;
                }
            }
            return true;
        },
        else => false,
    };
}

/// Returns the Naga validation `Capabilities` supported by the GLSL backend.
/// Mirrors `naga::back::glsl::supported_capabilities`.
pub fn glslSupportedCapabilities(): Capabilities {
    return Capabilities.PUSH_CONSTANT
        .unionWith(Capabilities.FLOAT64)
        .unionWith(Capabilities.PRIMITIVE_INDEX)
        .unionWith(Capabilities.SAMPLED_TEXTURE_AND_STORAGE_BUFFER_ARRAY_NON_UNIFORM_INDEXING)
        .unionWith(Capabilities.UNIFORM_BUFFER_AND_STORAGE_TEXTURE_ARRAY_NON_UNIFORM_INDEXING)
        .unionWith(Capabilities.SAMPLER_NON_UNIFORM_INDEXING)
        .unionWith(Capabilities.CLIP_DISTANCE)
        .unionWith(Capabilities.CULL_DISTANCE)
        .unionWith(Capabilities.STORAGE_TEXTURE_16BIT_NORM_FORMATS)
        .unionWith(Capabilities.MULTIVIEW)
        .unionWith(Capabilities.EARLY_DEPTH_TEST)
        .unionWith(Capabilities.MULTISAMPLED_SHADING)
        .unionWith(Capabilities.DUAL_SOURCE_BLENDING)
        .unionWith(Capabilities.CUBE_ARRAY_TEXTURES)
        .unionWith(Capabilities.SHADER_INT64)
        .unionWith(Capabilities.SUBGROUP)
        .unionWith(Capabilities.SUBGROUP_BARRIER)
        .unionWith(Capabilities.TEXTURE_INT64_ATOMIC)
        .unionWith(Capabilities.TEXTURE_ATOMIC);
}

/// Builds the GLSL reserved keyword set for `Namer`.
pub fn glslReservedKeywordSet(allocator: std.mem.Allocator): KeywordSet! {
    return try KeywordSet.fromSlice(allocator, GLSL_RESERVED);
}

/// Writes a GLSL image sampler type with explicit comparison/depth override.
pub fn writeGlslSamplerTypeWithComparison(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), dim: ImageDimension, arrayed: bool,
    img_class: ImageClass, is_comparison: bool,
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
    const dim_str = glslDimension(dim);
    const ms_str: string = switch (img_class) {
        .Sampled { multi } => if (multi) "MS" else "",
        .Depth { multi } => if (multi) "MS" else "",
        else => "",
    };
    const array_str: string = if (arrayed) "Array" else "";
    const shadow_str: string = if (is_comparison) "Shadow" else "";
    try glslAppendFmt(
        allocator, out, "{s}sampler{s}{s}{s}{s}",
        .{ base_prefix, dim_str, ms_str, array_str, shadow_str },
    );
}

/// Writes a GLSL storage access qualifier (`readonly `, `writeonly `, or empty).
pub fn writeGlslStorageAccess(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), storage_access: StorageAccess,
): void! {
    if (qual := glslStorageAccessQualifier(storage_access)) {
        try out.appendSlice(allocator, qual);
        try out.append(allocator, ' ');
    }
}

/// Writes the GLSL assignment target name for an entry-point output `Binding`.
pub fn writeGlslOutputBindingTarget(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), stage: ShaderStage, binding: Binding,
): void! {
    switch (binding) {
        .BuiltIn => |bi| {
            switch (bi) {
                .Position => try out.appendSlice(allocator, "gl_Position"),
                .PointSize => try out.appendSlice(allocator, "gl_PointSize"),
                .FragDepth => try out.appendSlice(allocator, "gl_FragDepth"),
                .SampleMask => try out.appendSlice(allocator, "gl_SampleMask[0]"),
                .ClipDistances => try out.appendSlice(allocator, "gl_ClipDistance"),
                .CullDistance => try out.appendSlice(allocator, "gl_CullDistance"),
                .PrimitiveIndex => try out.appendSlice(allocator, "gl_PrimitiveID"),
                else => try out.appendSlice(allocator, "gl_Position"),
            }
        },
        .Location { location } => {
            const vname = VaryingName{ location: location, stage: stage, is_output: true };
            try vname.format(allocator, out);
        },
    }
}

// ============================================================================
// GLSL Polyfill Function Emitters
// ============================================================================

/// Emits all requested GLSL polyfill helper functions into `out`.
pub fn writeGlslPolyfills(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), flags: *const GlslPolyfillFlags,
): void! {
    if (!flags.anyUsed()) {
        return;
    }

    if (flags.modf_f32) {
        try out.appendSlice(allocator,
            \\struct _modf_result_f32_ {
            \\    float fract;
            \\    float whole;
            \\};
            \\_modf_result_f32_ naga_modf(float arg) {
            \\    float other;
            \\    float fract = modf(arg, other);
            \\    return _modf_result_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.modf_f32_vec2) {
        try out.appendSlice(allocator,
            \\struct _modf_result_vec2_f32_ {
            \\    vec2 fract;
            \\    vec2 whole;
            \\};
            \\_modf_result_vec2_f32_ naga_modf(vec2 arg) {
            \\    vec2 other;
            \\    vec2 fract = modf(arg, other);
            \\    return _modf_result_vec2_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.modf_f32_vec3) {
        try out.appendSlice(allocator,
            \\struct _modf_result_vec3_f32_ {
            \\    vec3 fract;
            \\    vec3 whole;
            \\};
            \\_modf_result_vec3_f32_ naga_modf(vec3 arg) {
            \\    vec3 other;
            \\    vec3 fract = modf(arg, other);
            \\    return _modf_result_vec3_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.modf_f32_vec4) {
        try out.appendSlice(allocator,
            \\struct _modf_result_vec4_f32_ {
            \\    vec4 fract;
            \\    vec4 whole;
            \\};
            \\_modf_result_vec4_f32_ naga_modf(vec4 arg) {
            \\    vec4 other;
            \\    vec4 fract = modf(arg, other);
            \\    return _modf_result_vec4_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.frexp_f32) {
        try out.appendSlice(allocator,
            \\struct _frexp_result_f32_ {
            \\    float fract;
            \\    int exp_;
            \\};
            \\_frexp_result_f32_ naga_frexp(float arg) {
            \\    int other;
            \\    float fract = frexp(arg, other);
            \\    return _frexp_result_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.frexp_f32_vec2) {
        try out.appendSlice(allocator,
            \\struct _frexp_result_vec2_f32_ {
            \\    vec2 fract;
            \\    ivec2 exp_;
            \\};
            \\_frexp_result_vec2_f32_ naga_frexp(vec2 arg) {
            \\    ivec2 other;
            \\    vec2 fract = frexp(arg, other);
            \\    return _frexp_result_vec2_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.frexp_f32_vec3) {
        try out.appendSlice(allocator,
            \\struct _frexp_result_vec3_f32_ {
            \\    vec3 fract;
            \\    ivec3 exp_;
            \\};
            \\_frexp_result_vec3_f32_ naga_frexp(vec3 arg) {
            \\    ivec3 other;
            \\    vec3 fract = frexp(arg, other);
            \\    return _frexp_result_vec3_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.frexp_f32_vec4) {
        try out.appendSlice(allocator,
            \\struct _frexp_result_vec4_f32_ {
            \\    vec4 fract;
            \\    ivec4 exp_;
            \\};
            \\_frexp_result_vec4_f32_ naga_frexp(vec4 arg) {
            \\    ivec4 other;
            \\    vec4 fract = frexp(arg, other);
            \\    return _frexp_result_vec4_f32_(fract, other);
            \\}
            \\
            \\
        );
    }
    if (flags.pack4xI8) {
        try out.appendSlice(allocator,
            \\uint naga_pack4xI8(ivec4 v) {
            \\    return (uint(v.x) & 0xFFu)
            \\        | ((uint(v.y) & 0xFFu) << 8u)
            \\        | ((uint(v.z) & 0xFFu) << 16u)
            \\        | ((uint(v.w) & 0xFFu) << 24u);
            \\}
            \\
            \\
        );
    }
    if (flags.pack4xU8) {
        try out.appendSlice(allocator,
            \\uint naga_pack4xU8(uvec4 v) {
            \\    return (v.x & 0xFFu)
            \\        | ((v.y & 0xFFu) << 8u)
            \\        | ((v.z & 0xFFu) << 16u)
            \\        | ((v.w & 0xFFu) << 24u);
            \\}
            \\
            \\
        );
    }
    if (flags.pack4xI8Clamp) {
        try out.appendSlice(allocator,
            \\uint naga_pack4xI8Clamp(ivec4 v) {
            \\    ivec4 c = clamp(v, ivec4(-128), ivec4(127));
            \\    return (uint(c.x) & 0xFFu)
            \\        | ((uint(c.y) & 0xFFu) << 8u)
            \\        | ((uint(c.z) & 0xFFu) << 16u)
            \\        | ((uint(c.w) & 0xFFu) << 24u);
            \\}
            \\
            \\
        );
    }
    if (flags.pack4xU8Clamp) {
        try out.appendSlice(allocator,
            \\uint naga_pack4xU8Clamp(uvec4 v) {
            \\    uvec4 c = min(v, uvec4(255u));
            \\    return (c.x & 0xFFu)
            \\        | ((c.y & 0xFFu) << 8u)
            \\        | ((c.z & 0xFFu) << 16u)
            \\        | ((c.w & 0xFFu) << 24u);
            \\}
            \\
            \\
        );
    }
    if (flags.unpack4xI8) {
        try out.appendSlice(allocator,
            \\ivec4 naga_unpack4xI8(uint v) {
            \\    ivec4 s = ivec4(int(v << 24u), int(v << 16u), int(v << 8u), int(v));
            \\    return s >> 24;
            \\}
            \\
            \\
        );
    }
    if (flags.unpack4xU8) {
        try out.appendSlice(allocator,
            \\uvec4 naga_unpack4xU8(uint v) {
            \\    return uvec4(v & 0xFFu, (v >> 8u) & 0xFFu, (v >> 16u) & 0xFFu, (v >> 24u) & 0xFFu);
            \\}
            \\
            \\
        );
    }
    if (flags.dot4I8Packed) {
        try out.appendSlice(allocator,
            \\int naga_dot4I8Packed(uint a, uint b) {
            \\    ivec4 va = ivec4(int(a << 24u), int(a << 16u), int(a << 8u), int(a)) >> 24;
            \\    ivec4 vb = ivec4(int(b << 24u), int(b << 16u), int(b << 8u), int(b)) >> 24;
            \\    return va.x * vb.x + va.y * vb.y + va.z * vb.z + va.w * vb.w;
            \\}
            \\
            \\
        );
    }
    if (flags.dot4U8Packed) {
        try out.appendSlice(allocator,
            \\uint naga_dot4U8Packed(uint a, uint b) {
            \\    uvec4 va = uvec4(a & 0xFFu, (a >> 8u) & 0xFFu, (a >> 16u) & 0xFFu, (a >> 24u) & 0xFFu);
            \\    uvec4 vb = uvec4(b & 0xFFu, (b >> 8u) & 0xFFu, (b >> 16u) & 0xFFu, (b >> 24u) & 0xFFu);
            \\    return va.x * vb.x + va.y * vb.y + va.z * vb.z + va.w * vb.w;
            \\}
            \\
            \\
        );
    }
}

// ============================================================================
// GlslWriter — Top-Level Module & Entry Point Writer
// ============================================================================

/// GLSL source code generator that translates a validated Naga `Module` + `ModuleInfo`
/// into GLSL (Desktop Core 330–460 or OpenGL ES 300–320) for a selected entry point.
/// Mirrors `naga::back::glsl::Writer`.
pub struct GlslWriter {
    out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    body_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    module: *const Module,
    info: *const ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
    entry_point_idx: EntryPointIndex = 0,
    namer: Namer = Namer.init(),
    names: NameMap = NameMap.init(),
    layouter: Layouter = Layouter.init(),
    features: FeaturesManager = FeaturesManager.init(),
    polyfills: GlslPolyfillFlags = GlslPolyfillFlags.empty(),
    need_bake_expressions: NeedBakeExpressions = NeedBakeExpressions.init(),
    baked_names: std.ArrayListUnmanaged(GlslBakedName) = std.ArrayListUnmanaged(GlslBakedName).empty,
    combined_samplers: std.ArrayListUnmanaged(CombinedSamplerEntry) = std.ArrayListUnmanaged(CombinedSamplerEntry).empty,
    continue_ctx: ContinueCtx = ContinueCtx.init(),
    block_id_gen: IdGenerator = IdGenerator.init(),
    multiview_active: bool = false,
    first_instance_polyfill: bool = false,
    clamp_frag_depth: bool = false,

    /// Initializes a new `GlslWriter` targeting the entry point described by `pipeline_options`.
    /// Mirrors `Writer::new`.
    pub static fn init(
        allocator: std.mem.Allocator,
        module: *const Module,
        info: *const ModuleInfo,
        options: Options,
        pipeline_options: PipelineOptions,
        policies: BoundsCheckPolicies,
    ): GlslWriter! {
        // Locate requested entry point
        let found_ep: EntryPointIndex? = null;
        let idx: usize = 0;
        while (idx < module.entry_points.items.len) {
            const ep = &module.entry_points.items[idx];
            if (ep.stage == pipeline_options.shader_stage &&
                std.mem.eql(u8, ep.name, pipeline_options.entry_point))
            {
                found_ep = EntryPointIndex(idx);
            }
            idx += 1;
        }
        const ep_idx = found_ep ?? return error.EntryPointNotFound;

        let writer = GlslWriter{
            out: std.ArrayListUnmanaged(u8).empty,
            body_buf: std.ArrayListUnmanaged(u8).empty,
            module: module,
            info: info,
            options: options,
            pipeline_options: pipeline_options,
            policies: policies,
            entry_point_idx: ep_idx,
            namer: Namer.init(),
            names: NameMap.init(),
            layouter: Layouter.init(),
            features: FeaturesManager.init(),
            polyfills: GlslPolyfillFlags.empty(),
            need_bake_expressions: NeedBakeExpressions.init(),
            baked_names: std.ArrayListUnmanaged(GlslBakedName).empty,
            combined_samplers: std.ArrayListUnmanaged(CombinedSamplerEntry).empty,
            continue_ctx: ContinueCtx.init(),
            block_id_gen: IdGenerator.init(),
            multiview_active: pipeline_options.multiview != null,
            first_instance_polyfill: false,
            clamp_frag_depth: options.writer_flags.contains(WriterFlags.CLAMP_FRAG_DEPTH),
        };

        // Reset namer with GLSL reserved keywords
        const kw = try glslReservedKeywordSet(allocator);
        let empty_ci = CaseInsensitiveKeywordSet.empty();
        * = &empty_ci;
        try writer.namer.reset(
            allocator,
            module,
            kw,
            KeywordSet.empty(),
            CaseInsensitiveKeywordSet.empty(),
            GLSL_RESERVED_PREFIXES,
            &writer.names,
        );

        // Compute type layouts for struct alignment/offset queries
        try writer.layouter.update(allocator, &module.types);

        // Collect all GLSL features required by the module and target entry point
        try writer.features.collect(module, info, ep_idx, options);

        return writer;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clearBakedNames(allocator);
        _.baked_names.deinit(allocator);
        for (cs of _.combined_samplers.items) {
            unsafe { allocator.free(cs.name); }
        }
        _.combined_samplers.deinit(allocator);
        _.need_bake_expressions.deinit(allocator);
        _.continue_ctx.deinit(allocator);
        _.layouter.deinit(allocator);
        _.names.deinit(allocator);
        _.namer.deinit(allocator);
        _.body_buf.deinit(allocator);
        _.out.deinit(allocator);
    }

    fn clearBakedNames(*_, allocator: std.mem.Allocator) {
        for (e of _.baked_names.items) {
            unsafe { allocator.free(e.name); }
        }
        _.baked_names.clearRetainingCapacity();
    }

    fn registerBakedName(*_, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): void! {
        for (*e of _.baked_names.items) {
            if (e.handle.eql(handle)) {
                unsafe { allocator.free(e.name); }
                e.name = name;
                return;
            }
        }
        try _.baked_names.append(allocator, GlslBakedName{ handle: handle, name: name });
    }

    /// Consumes the final generated GLSL source buffer and returns an owned slice.
    pub fn finish(*_, allocator: std.mem.Allocator): ([]u8)! {
        return _.out.toOwnedSlice(allocator);
    }

    fn makeExprEmitter(*_): GlslExprEmitter {
        const ep = &_.module.entry_points.items[_.entry_point_idx];
        return GlslExprEmitter{
            module: _.module,
            info: _.info,
            options: &_.options,
            policies: _.policies,
            stage: ep.stage,
            names: &_.names,
            features: &_.features,
            polyfills: &_.polyfills,
            need_bake: &_.need_bake_expressions,
            baked_names: &_.baked_names,
            combined_samplers: &_.combined_samplers,
            continue_ctx: &_.continue_ctx,
            multiview_active: _.multiview_active,
            first_instance_polyfill: _.first_instance_polyfill,
            clamp_frag_depth: _.clamp_frag_depth,
        };
    }

    // ------------------------------------------------------------------------
    // Main Entry Point (`write`)
    // ------------------------------------------------------------------------

    /// Translates the module and selected entry point into GLSL and returns `ReflectionInfo`.
    /// Mirrors `Writer::write`.
    pub fn write(*_, allocator: std.mem.Allocator): ReflectionInfo! {
        const ep = &_.module.entry_points.items[_.entry_point_idx];

        // 1. Discover combined (texture, sampler) pairs used in this entry point
        try _.buildCombinedSamplers(allocator);

        // 2. Emit body into temporary buffer first so late-requested features & polyfills
        //    (discovered while emitting expressions/statements) appear cleanly in the header.
        _.body_buf.clearRetainingCapacity();

        // 2a. Compute workgroup size layout qualifier if compute stage
        if (ep.stage == .Compute) {
            try glslAppendFmt(
                allocator,
                &_.body_buf,
                "layout(local_size_x = {d}, local_size_y = {d}, local_size_z = {d}) in;\n\n",
                .{ ep.workgroup_size[0], ep.workgroup_size[1], ep.workgroup_size[2] },
            );
        }

        // 2b. Early depth test / conservative depth layout qualifier for fragment shaders
        if (ep.stage == .Fragment) {
            if (edt := ep.early_depth_test) {
                switch (edt) {
                    .Force => {
                        _.features.request(Features.IMAGE_LOAD_STORE);
                        try _.body_buf.appendSlice(allocator, "layout(early_fragment_tests) in;\n\n");
                    },
                    .Allow { conservative } => {
                        const depth_qual: string? = switch (conservative) {
                            .GreaterEqual => "depth_greater",
                            .LessEqual => "depth_less",
                            .Unchanged => "depth_unchanged",
                        };
                        if (dq := depth_qual) {
                            _.features.request(Features.CONSERVATIVE_DEPTH);
                            try glslAppendFmt(allocator, &_.body_buf, "layout({s}) out float gl_FragDepth;\n\n", .{dq});
                        }
                    },
                }
            }
        }

        // 2c. Emit struct type definitions
        let ty_idx: usize = 0;
        while (ty_idx < _.module.types.len()) {
            const th = Handle(Type).fromU32(u32(ty_idx));
            const ty = _.module.types.get(th);
            switch (ty.inner) {
                .Struct { members } => {
                    try _.writeStructDecl(allocator, &_.body_buf, th, members);
                },
                else => {},
            }
            ty_idx += 1;
        }

        // 2d. Emit global constants
        let const_idx: usize = 0;
        while (const_idx < _.module.constants.len()) {
            const ch = Handle(Constant).fromU32(u32(const_idx));
            try _.writeGlobalConstant(allocator, &_.body_buf, ch);
            const_idx += 1;
        }

        // 2e. Emit pipeline overrides (as `const` declarations)
        let ov_idx: usize = 0;
        while (ov_idx < _.module.overrides.len()) {
            const oh = Handle(Override).fromU32(u32(ov_idx));
            try _.writeOverrideDecl(allocator, &_.body_buf, oh);
            ov_idx += 1;
        }

        // 2f. Emit synthetic uniforms for first_instance / clamp_frag_depth polyfills if needed
        if (_.first_instance_polyfill) {
            try glslAppendFmt(allocator, &_.body_buf, "uniform uint {s};\n", .{FIRST_INSTANCE_UNIFORM});
        }
        if (ep.stage == .Fragment && _.clamp_frag_depth) {
            try glslAppendFmt(
                allocator,
                &_.body_buf,
                "struct NagaFragDepthClamp {{\n    float min;\n    float max;\n}};\nuniform NagaFragDepthClamp {s};\n\n",
                .{CLAMP_FRAG_DEPTH_UNIFORM},
            );
        }

        // 2g. Emit global variables (uniforms, storage buffers, workgroup, private, immediates, images)
        let gv_idx: usize = 0;
        while (gv_idx < _.module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            try _.writeGlobal(allocator, &_.body_buf, gh);
            gv_idx += 1;
        }

        // 2h. Emit synthesized combined texture-sampler uniforms
        for (cs of _.combined_samplers.items) {
            try _.writeCombinedSamplerDecl(allocator, &_.body_buf, cs);
        }
        if (_.combined_samplers.items.len > 0) {
            try _.body_buf.append(allocator, '\n');
        }

        // 2i. Emit entry-point input & output varyings
        try _.writeEntryPointVaryings(allocator, &_.body_buf, ep);

        // 2j. Emit regular helper functions
        let fn_idx: usize = 0;
        while (fn_idx < _.module.functions.len()) {
            const fh = Handle(Function).fromU32(u32(fn_idx));
            const func = _.module.functions.get(fh);
            const finfo = _.info.getFunction(fh);
            try _.writeFunction(allocator, &_.body_buf, FunctionType.Function(fh), func, finfo);
            fn_idx += 1;
        }

        // 2k. Emit the selected entry point as `void main()`
        const ep_info = _.info.getEntryPoint(_.entry_point_idx);
        try _.writeFunction(allocator, &_.body_buf, FunctionType.EntryPoint(_.entry_point_idx), &ep.function, ep_info);

        // 3. Assemble final output: header + extensions + precision + polyfills + body
        try _.writeHeader(allocator, &_.out);
        try writeGlslPolyfills(allocator, &_.out, &_.polyfills);
        try _.out.appendSlice(allocator, _.body_buf.items);

        // 4. Collect and return reflection metadata
        return try _.collectReflectionInfo(allocator);
    }

    // ------------------------------------------------------------------------
    // Header, Version, Extensions & Precision Qualifiers
    // ------------------------------------------------------------------------

    /// Writes `#version`, `#extension` directives, and ES default precision qualifiers.
    fn writeHeader(*_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        switch (_.options.version) {
            .Desktop => |ver| {
                try glslAppendFmt(allocator, out, "#version {d} core\n", .{ver});
            },
            .Embedded { version: ver } => {
                try glslAppendFmt(allocator, out, "#version {d} es\n", .{ver});
            },
        }

        // Emit all requested GLSL `#extension` directives
        try _.features.write(allocator, _.options.version, out);

        // Emit ES precision qualifiers when targeting OpenGL ES / WebGL
        if (_.options.version.isEs()) {
            try out.appendSlice(allocator, "precision highp float;\n");
            try out.appendSlice(allocator, "precision highp int;\n");
            if (_.features.contains(Features.IMAGE_LOAD_STORE)) {
                try out.appendSlice(allocator, "precision highp image2D;\n");
                try out.appendSlice(allocator, "precision highp iimage2D;\n");
                try out.appendSlice(allocator, "precision highp uimage2D;\n");
            }
        }
        try out.append(allocator, '\n');
    }

    // ------------------------------------------------------------------------
    // Types, Structs, Constants & Overrides
    // ------------------------------------------------------------------------

    /// Emits a GLSL `struct Name { ... };` definition.
    fn writeStructDecl(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        ty: Handle(Type), members: []const StructMember,
    ): void! {
        const name = _.names.get(.Type(ty)) ?? "_Struct";
        try glslAppendFmt(allocator, out, "struct {s} {{\n", .{name});
        try _.writeStructBody(allocator, out, ty, members, Level.ZERO.next());
        try out.appendSlice(allocator, "};\n\n");
    }

    /// Emits the member declarations inside a GLSL struct or interface block.
    /// Mirrors `Writer::write_struct_body`.
    fn writeStructBody(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        ty: Handle(Type), members: []const StructMember, level: Level,
    ): void! {
        let m_idx: u32 = 0;
        while (m_idx < members.len) {
            const m = members[m_idx];
            try writeGlslIndent(allocator, out, level);
            try writeGlslType(allocator, out, m.ty, _.module, &_.names);
            try out.append(allocator, ' ');
            if (m_name := _.names.get(.StructMember { ty: ty, member: m_idx })) {
                try out.appendSlice(allocator, m_name);
            } else {
                try glslAppendFmt(allocator, out, "_member_{d}", .{m_idx});
            }
            switch (_.module.types.get(m.ty).inner) {
                .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                else => {},
            }
            try out.appendSlice(allocator, ";\n");
            m_idx += 1;
        }
    }

    /// Emits a global `const` declaration for a Naga `Constant`.
    /// Mirrors `Writer::write_global_constant`.
    fn writeGlobalConstant(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), handle: Handle(Constant),
    ): void! {
        const c = _.module.constants.get(handle);
        const name = _.names.get(.Constant(handle)) ?? return;
        try out.appendSlice(allocator, "const ");
        try writeGlslType(allocator, out, c.ty, _.module, &_.names);
        try glslAppendFmt(allocator, out, " {s}", .{name});
        switch (_.module.types.get(c.ty).inner) {
            .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
            else => {},
        }
        try out.appendSlice(allocator, " = ");
        try writeGlslConstExpr(allocator, out, c.init, _.module, &_.names);
        try out.appendSlice(allocator, ";\n");
    }

    /// Emits a global `const` declaration for a Naga pipeline `Override`.
    fn writeOverrideDecl(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), handle: Handle(Override),
    ): void! {
        const ov = _.module.overrides.get(handle);
        const name = _.names.get(.Override(handle)) ?? return;
        try out.appendSlice(allocator, "const ");
        try writeGlslType(allocator, out, ov.ty, _.module, &_.names);
        try glslAppendFmt(allocator, out, " {s} = ", .{name});
        if (init_h := ov.init) {
            try writeGlslConstExpr(allocator, out, init_h, _.module, &_.names);
        } else {
            try writeGlslZeroInitValue(allocator, out, ov.ty, _.module, &_.names);
        }
        try out.appendSlice(allocator, ";\n");
    }

    // ------------------------------------------------------------------------
    // Global Variables, Interface Blocks & Combined Samplers
    // ------------------------------------------------------------------------

    /// Writes `layout(...)` qualifiers for a global resource variable.
    /// Mirrors `Writer::write_global_layout`.
    fn writeGlobalLayout(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), global: *const GlobalVariable,
    ): void! {
        const ty_inner = _.module.types.get(global.ty).inner;
        let has_layout = false;

        // Determine std140 / std430 / image format qualifier
        const std_qual: string? = switch (global.space) {
            .Uniform => "std140",
            .Storage => "std430",
            else => null,
        };
        const img_fmt: string? = switch (ty_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Storage { format } => try glslStorageFormat(format),
                else => null,
            },
            else => null,
        };

        const binding_slot: u8? = if (rb := global.binding) _.options.binding_map.get(rb) else null;
        const explicit_bindings = _.options.version.supportsExplicitLocations() && binding_slot != null;

        if (std_qual != null || img_fmt != null || explicit_bindings) {
            try out.appendSlice(allocator, "layout(");
            if (sq := std_qual) {
                try out.appendSlice(allocator, sq);
                has_layout = true;
            }
            if (fmt := img_fmt) {
                if (has_layout) try out.appendSlice(allocator, ", ");
                try out.appendSlice(allocator, fmt);
                has_layout = true;
            }
            if (explicit_bindings) {
                if (slot := binding_slot) {
                    if (has_layout) try out.appendSlice(allocator, ", ");
                    try glslAppendFmt(allocator, out, "binding = {d}", .{slot});
                }
            }
            try out.appendSlice(allocator, ") ");
        }
    }

    /// Writes a global variable declaration (`uniform`, `buffer`, `shared`, `private`, `immediate`, `image`).
    /// Mirrors `Writer::write_global`.
    fn writeGlobal(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), handle: Handle(GlobalVariable),
    ): void! {
        const global = _.module.global_variables.get(handle);
        const ty_inner = _.module.types.get(global.ty).inner;

        // Skip standalone samplers and sampled images — emitted via `combined_samplers`
        const skip_global: bool = switch (ty_inner) {
            .Sampler => true,
            .Image { class: img_class } => switch (img_class) {
                .Sampled | .Depth => true,
                else => false,
            },
            else => false,
        };
        if (skip_global) {
            return;
        }

        switch (global.space) {
            .Uniform => try _.writeInterfaceBlock(allocator, out, handle, global, "uniform", StorageAccess.EMPTY),
            .Storage { access } => try _.writeInterfaceBlock(allocator, out, handle, global, "buffer", access),
            .Immediate => try _.writeSimpleGlobal(allocator, out, handle, global, "uniform "),
            .WorkGroup => try _.writeSimpleGlobal(allocator, out, handle, global, "shared "),
            .Private => try _.writeSimpleGlobal(allocator, out, handle, global, ""),
            .Handle => {
                // Storage images
                try _.writeGlobalLayout(allocator, out, global);
                switch (ty_inner) {
                    .Image { class: img_class } => switch (img_class) {
                        .Storage { access } => try writeGlslStorageAccess(allocator, out, access),
                        else => {},
                    },
                    else => {},
                }
                try _.writeSimpleGlobal(allocator, out, handle, global, "uniform ");
            },
            else => {},
        }
    }

    /// Emits a non-interface-block global variable declaration.
    /// Mirrors `Writer::write_simple_global`.
    fn writeSimpleGlobal(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        handle: Handle(GlobalVariable), global: *const GlobalVariable, qualifier: string,
    ): void! {
        const name = _.names.get(.GlobalVariable(handle)) ?? "_global";
        try out.appendSlice(allocator, qualifier);
        try writeGlslType(allocator, out, global.ty, _.module, &_.names);
        try glslAppendFmt(allocator, out, " {s}", .{name});
        switch (_.module.types.get(global.ty).inner) {
            .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
            else => {},
        }
        if (glslAddressSpaceInitializable(global.space)) {
            if (init_h := global.init) {
                try out.appendSlice(allocator, " = ");
                try writeGlslConstExpr(allocator, out, init_h, _.module, &_.names);
            } else if (_.options.writer_flags.contains(WriterFlags.ZERO_INITIALIZE_WORKGROUP_MEMORY) == false &&
                global.space == .Private && isValueInitSupported(_.module, global.ty))
            {
                try out.appendSlice(allocator, " = ");
                try writeGlslZeroInitValue(allocator, out, global.ty, _.module, &_.names);
            }
        }
        try out.appendSlice(allocator, ";\n");
    }

    /// Emits a GLSL `uniform` or `buffer` interface block for a `GlobalVariable`.
    /// Mirrors `Writer::write_interface_block`.
    fn writeInterfaceBlock(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        handle: Handle(GlobalVariable), global: *const GlobalVariable,
        block_qual: string, access: StorageAccess,
    ): void! {
        const block_id = _.block_id_gen.generate();
        const var_name = _.names.get(.GlobalVariable(handle)) ?? "_block";
        try _.writeGlobalLayout(allocator, out, global);
        try writeGlslStorageAccess(allocator, out, access);
        try glslAppendFmt(allocator, out, "{s} _group_block_{d} {{\n", .{ block_qual, block_id });

        const ty_inner = _.module.types.get(global.ty).inner;
        switch (ty_inner) {
            .Struct { members } => {
                try _.writeStructBody(allocator, out, global.ty, members, Level.ZERO.next());
            },
            else => {
                try writeGlslIndent(allocator, out, Level.ZERO.next());
                try writeGlslType(allocator, out, global.ty, _.module, &_.names);
                try glslAppendFmt(allocator, out, " _value", .{});
                switch (ty_inner) {
                    .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                    else => {},
                }
                try out.appendSlice(allocator, ";\n");
            },
        }
        try glslAppendFmt(allocator, out, "}} {s};\n\n", .{var_name});
    }

    /// Scans the entry point and helper functions for `(texture, sampler)` sampling pairs
    /// and registers synthesized GLSL combined sampler uniforms.
    fn buildCombinedSamplers(*_, allocator: std.mem.Allocator): void! {
        // 1. Scan all ImageSample / ImageLoad / ImageQuery expressions across functions and entry point
        let fn_idx: usize = 0;
        while (fn_idx < _.module.functions.len()) {
            const fh = Handle(Function).fromU32(u32(fn_idx));
            try _.scanFunctionCombinedSamplers(allocator, _.module.functions.get(fh));
            fn_idx += 1;
        }
        const ep = &_.module.entry_points.items[_.entry_point_idx];
        try _.scanFunctionCombinedSamplers(allocator, &ep.function);

        // 2. Ensure every sampled/depth texture global without an explicit sampler pair gets a standalone entry
        let gv_idx: usize = 0;
        while (gv_idx < _.module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            const gv = _.module.global_variables.get(gh);
            switch (_.module.types.get(gv.ty).inner) {
                .Image { class: img_class } => switch (img_class) {
                    .Sampled | .Depth => {
                        if (!_.hasCombinedSamplerForTexture(gh)) {
                            try _.registerCombinedSampler(allocator, gh, null);
                        }
                    },
                    else => {},
                },
                else => {},
            }
            gv_idx += 1;
        }
    }

    fn scanFunctionCombinedSamplers(*_, allocator: std.mem.Allocator, func: *const Function): void! {
        let e_idx: usize = 0;
        while (e_idx < func.expressions.len()) {
            const eh = Handle(Expression).fromU32(u32(e_idx));
            const expr = func.expressions.get(eh);
            switch (expr) {
                .ImageSample { image, sampler } => {
                    const img_gh = resolveExprGlobal(func, image);
                    const smp_gh = resolveExprGlobal(func, sampler);
                    if (igh := img_gh) {
                        try _.registerCombinedSampler(allocator, igh, smp_gh);
                    }
                },
                .ImageLoad { image } => {
                    if (igh := resolveExprGlobal(func, image)) {
                        try _.registerCombinedSampler(allocator, igh, null);
                    }
                },
                .ImageQuery { image } => {
                    if (igh := resolveExprGlobal(func, image)) {
                        try _.registerCombinedSampler(allocator, igh, null);
                    }
                },
                else => {},
            }
            e_idx += 1;
        }
    }

    fn hasCombinedSamplerForTexture(texture: Handle(GlobalVariable)): bool {
        for (cs of _.combined_samplers.items) {
            if (cs.texture.eql(texture)) {
                return true;
            }
        }
        return false;
    }

    fn registerCombinedSampler(
        *_, allocator: std.mem.Allocator,
        texture: Handle(GlobalVariable), sampler: Handle(GlobalVariable)?,
    ): void! {
        for (cs of _.combined_samplers.items) {
            if (cs.texture.eql(texture)) {
                const same = if (s1 := cs.sampler) (if (s2 := sampler) s1.eql(s2) else false) else (sampler == null);
                if (same) {
                    return;
                }
            }
        }
        const tex_name = _.names.get(.GlobalVariable(texture)) ?? "_tex";
        const combined_name = if (sh := sampler)
            try std.fmt.allocPrint(allocator, "{s}_{s}", .{ tex_name, _.names.get(.GlobalVariable(sh)) ?? "_smp" })
        else
            try unsafe { allocator.dupe(u8, tex_name) };
        try _.combined_samplers.append(allocator, CombinedSamplerEntry{
            texture: texture,
            sampler: sampler,
            name: combined_name,
        });
    }

    /// Emits a GLSL `uniform sampler*` declaration for a synthesized combined sampler entry.
    fn writeCombinedSamplerDecl(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cs: CombinedSamplerEntry,
    ): void! {
        const gv = _.module.global_variables.get(cs.texture);
        const ty_inner = _.module.types.get(gv.ty).inner;
        const is_comparison: bool = if (sh := cs.sampler) switch (_.module.types.get(_.module.global_variables.get(sh).ty).inner) {
            .Sampler { comparison } => comparison,
            else => false,
        } else switch (ty_inner) {
            .Image { class: img_class } => switch (img_class) {
                .Depth => true,
                else => false,
            },
            else => false,
        };

        try _.writeGlobalLayout(allocator, out, gv);
        try out.appendSlice(allocator, "uniform ");
        switch (ty_inner) {
            .Image { dim, arrayed, class: img_class } => {
                try writeGlslSamplerTypeWithComparison(allocator, out, dim, arrayed, img_class, is_comparison);
            },
            else => try out.appendSlice(allocator, "sampler2D"),
        }
        try glslAppendFmt(allocator, out, " {s};\n", .{cs.name});
    }

    // ------------------------------------------------------------------------
    // Entry Point Varyings (Inputs & Outputs)
    // ------------------------------------------------------------------------

    /// Emits all `in` and `out` varying declarations for the selected entry point.
    fn writeEntryPointVaryings(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ep: *const EntryPoint,
    ): void! {
        let emitted_any = false;

        // 1. Entry point input arguments
        for (arg of ep.function.arguments.items) {
            const arg_ty = _.module.types.get(arg.ty).inner;
            switch (arg_ty) {
                .Struct { members } => {
                    for (m of members) {
                        if (binding := m.binding) {
                            const wrote = try _.writeVarying(allocator, out, ep.stage, m.ty, binding, false);
                            if (wrote) emitted_any = true;
                        }
                    }
                },
                else => {
                    if (binding := arg.binding) {
                        const wrote = try _.writeVarying(allocator, out, ep.stage, arg.ty, binding, false);
                        if (wrote) emitted_any = true;
                    }
                },
            }
        }

        // 2. Entry point return outputs
        if (res := ep.function.result) {
            const res_ty = _.module.types.get(res.ty).inner;
            switch (res_ty) {
                .Struct { members } => {
                    for (m of members) {
                        if (binding := m.binding) {
                            const wrote = try _.writeVarying(allocator, out, ep.stage, m.ty, binding, true);
                            if (wrote) emitted_any = true;
                        }
                    }
                },
                else => {
                    if (binding := res.binding) {
                        const wrote = try _.writeVarying(allocator, out, ep.stage, res.ty, binding, true);
                        if (wrote) emitted_any = true;
                    }
                },
            }
        }

        if (emitted_any) {
            try out.append(allocator, '\n');
        }
    }

    /// Emits a single GLSL `in` or `out` varying variable declaration for a location binding.
    /// Returns true if a declaration was emitted (builtins use GLSL predeclared `gl_*` variables).
    /// Mirrors `Writer::write_varying`.
    fn writeVarying(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        stage: ShaderStage, ty: Handle(Type), binding: Binding, is_output: bool,
    ): bool! {
        let emitted = false;
        switch (binding) {
            .BuiltIn => {},
            .Location { location, interpolation, sampling, blend_src } => {
                // Layout qualifier
                const use_loc = _.options.version.supportsExplicitLocations() ||
                    (stage == .Vertex && !is_output) ||
                    (stage == .Fragment && is_output);
                if (use_loc) {
                    if (bsrc := blend_src) {
                        _.features.request(Features.DUAL_SOURCE_BLENDING);
                        try glslAppendFmt(allocator, out, "layout(location = {d}, index = {d}) ", .{ location, bsrc });
                    } else {
                        try glslAppendFmt(allocator, out, "layout(location = {d}) ", .{location});
                    }
                }

                // Interpolation & sampling qualifiers (not applicable to VS inputs or FS outputs)
                const is_inter_stage = (stage == .Vertex && is_output) || (stage == .Fragment && !is_output);
                if (is_inter_stage) {
                    if (interp := interpolation) {
                        try out.appendSlice(allocator, glslInterpolation(interp));
                        try out.append(allocator, ' ');
                    } else {
                        // Integer varyings require `flat` in GLSL
                        const is_int = switch (_.module.types.get(ty).inner) {
                            .Scalar => |s| s.kind == .Sint || s.kind == .Uint,
                            .Vector { scalar } => scalar.kind == .Sint || scalar.kind == .Uint,
                            else => false,
                        };
                        if (is_int) {
                            try out.appendSlice(allocator, "flat ");
                        }
                    }
                    if (samp := sampling) {
                        if (samp_str := glslSampling(samp)) {
                            try out.appendSlice(allocator, samp_str);
                            try out.append(allocator, ' ');
                        }
                    }
                }

                try out.appendSlice(allocator, if (is_output) "out " else "in ");
                try writeGlslType(allocator, out, ty, _.module, &_.names);
                try out.append(allocator, ' ');
                const vname = VaryingName{ location: location, stage: stage, is_output: is_output };
                try vname.format(allocator, out);
                switch (_.module.types.get(ty).inner) {
                    .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                    else => {},
                }
                try out.appendSlice(allocator, ";\n");
                emitted = true;
            },
        }
        return emitted;
    }

    // ------------------------------------------------------------------------
    // Expressions-to-Bake Analysis (`updateExpressionsToBake`)
    // ------------------------------------------------------------------------

    /// Analyzes `func` to populate `need_bake_expressions` for multi-use or non-inlineable expressions.
    /// Mirrors `Writer::update_expressions_to_bake`.
    fn updateExpressionsToBake(
        *_, allocator: std.mem.Allocator, func: *const Function, finfo: *const FunctionInfo,
    ): void! {
        _.need_bake_expressions.clear();
        _.clearBakedNames(allocator);

        let e_idx: usize = 0;
        while (e_idx < func.expressions.len()) {
            const eh = Handle(Expression).fromU32(u32(e_idx));
            const expr = func.expressions.get(eh);
            const ref_count = finfo.expressions.items[e_idx].ref_count;

            const min_ref_count: usize = switch (expr) {
                .Literal | .Constant | .Override | .FunctionArgument | .GlobalVariable | .LocalVariable => 999999,
                .Load => 2,
                .Access | .AccessIndex => 2,
                .ImageSample | .ImageLoad | .ImageQuery => 1,
                .Math { fun } => switch (fun) {
                    .Modf | .Frexp => 1,
                    else => 2,
                },
                .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .SubgroupBallotResult | .SubgroupOperationResult => 999999,
                else => 2,
            };

            if (ref_count >= min_ref_count || func.named_expressions.get(eh) != null) {
                if (!expr.needsPreEmit()) {
                    try _.need_bake_expressions.insert(allocator, eh);
                    const baked_name = if (user_nm := func.named_expressions.get(eh))
                        try std.fmt.allocPrint(allocator, "{s}{d}_{s}", .{ GLSL_BAKE_PREFIX, eh.index, user_nm })
                    else
                        try std.fmt.allocPrint(allocator, "{s}{d}", .{ GLSL_BAKE_PREFIX, eh.index });
                    try _.registerBakedName(allocator, eh, baked_name);
                }
            }
            e_idx += 1;
        }
    }

    // ------------------------------------------------------------------------
    // Functions & Entry Point Body Emission
    // ------------------------------------------------------------------------

    /// Emits a regular helper function or the `void main()` entry point.
    /// Mirrors `Writer::write_function`.
    fn writeFunction(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        func_ty: FunctionType, func: *const Function, finfo: *const FunctionInfo,
    ): void! {
        try _.updateExpressionsToBake(allocator, func, finfo);

        const is_ep = switch (func_ty) {
            .EntryPoint => true,
            .Function => false,
        };

        // Signature
        if (is_ep) {
            try out.appendSlice(allocator, "void main() {\n");
        } else {
            const fh = switch (func_ty) {
                .Function => |h| h,
                .EntryPoint => unreachable,
            };
            if (res := func.result) {
                try writeGlslFullType(allocator, out, res.ty, _.module, &_.names);
            } else {
                try out.appendSlice(allocator, "void");
            }
            try out.append(allocator, ' ');
            const fn_name = _.names.get(.Function(fh)) ?? "_fn";
            try out.appendSlice(allocator, fn_name);
            try out.append(allocator, '(');
            let a_idx: u32 = 0;
            while (a_idx < func.arguments.items.len) {
                if (a_idx != 0) {
                    try out.appendSlice(allocator, ", ");
                }
                const arg = func.arguments.items[a_idx];
                const arg_ty_inner = _.module.types.get(arg.ty).inner;
                // Pointer arguments map to `inout` in GLSL
                switch (arg_ty_inner) {
                    .Pointer => try out.appendSlice(allocator, "inout "),
                    else => {},
                }
                try writeGlslType(allocator, out, arg.ty, _.module, &_.names);
                try out.append(allocator, ' ');
                const arg_name = _.names.get(.FunctionArgument { func: fh, arg: a_idx }) ?? "_arg";
                try out.appendSlice(allocator, arg_name);
                switch (arg_ty_inner) {
                    .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                    else => {},
                }
                a_idx += 1;
            }
            try out.appendSlice(allocator, ") {\n");
        }

        const body_level = Level.ZERO.next();

        // Entry point prologue: unpack input varyings / builtins into entry-point argument locals
        if (is_ep) {
            const ep_idx = switch (func_ty) {
                .EntryPoint => |i| i,
                .Function => unreachable,
            };
            const ep = &_.module.entry_points.items[ep_idx];
            if (ep.stage == .Compute && _.options.writer_flags.contains(WriterFlags.ZERO_INITIALIZE_WORKGROUP_MEMORY)) {
                try _.writeWorkgroupVariablesInitialization(allocator, out, body_level);
            }
            try _.writeEntryPointInputUnpacking(allocator, out, ep_idx, ep, body_level);
        }

        // Local variable declarations
        let l_idx: usize = 0;
        while (l_idx < func.local_variables.len()) {
            const lh = Handle(LocalVariable).fromU32(u32(l_idx));
            const lv = func.local_variables.get(lh);
            const local_key: NameKey = switch (func_ty) {
                .Function => |fh| .FunctionLocal { func: fh, local: lh },
                .EntryPoint => |ep_i| .EntryPointLocal { ep: ep_i, local: lh },
            };
            const l_name = _.names.get(local_key) ?? "_local";
            try writeGlslIndent(allocator, out, body_level);
            try writeGlslType(allocator, out, lv.ty, _.module, &_.names);
            try glslAppendFmt(allocator, out, " {s}", .{l_name});
            switch (_.module.types.get(lv.ty).inner) {
                .Array { base, size } => try writeGlslArraySize(allocator, out, base, size, _.module),
                else => {},
            }
            if (init_h := lv.init) {
                try out.appendSlice(allocator, " = ");
                const ctx = FunctionCtx{
                    ty: func_ty,
                    info: finfo,
                    expressions: &func.expressions,
                    named_expressions: &func.named_expressions,
                };
                let emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, out, init_h, &ctx);
            } else if (isValueInitSupported(_.module, lv.ty)) {
                try out.appendSlice(allocator, " = ");
                try writeGlslZeroInitValue(allocator, out, lv.ty, _.module, &_.names);
            }
            try out.appendSlice(allocator, ";\n");
            l_idx += 1;
        }

        // Function body statements
        const ctx = FunctionCtx{
            ty: func_ty,
            info: finfo,
            expressions: &func.expressions,
            named_expressions: &func.named_expressions,
        };
        try _.writeBlock(allocator, out, &func.body, body_level, &ctx);

        // Vertex coordinate adjustment / frag depth clamp if function falls through without explicit return
        if (is_ep) {
            const ep_idx = switch (func_ty) {
                .EntryPoint => |i| i,
                .Function => unreachable,
            };
            const ep = &_.module.entry_points.items[ep_idx];
            const ends_with_return = !func.body.isEmpty() && func.body.statements.items[func.body.statements.items.len - 1].isTerminator();
            if (!ends_with_return) {
                if (ep.stage == .Vertex && _.options.writer_flags.contains(WriterFlags.ADJUST_COORDINATE_SPACE)) {
                    try writeGlslIndent(allocator, out, body_level);
                    try out.appendSlice(allocator, "gl_Position.yz = vec2(-gl_Position.y, gl_Position.z * 2.0 - gl_Position.w);\n");
                }
                if (ep.stage == .Fragment && _.clamp_frag_depth) {
                    try writeGlslIndent(allocator, out, body_level);
                    try out.appendSlice(allocator, "gl_FragDepth = clamp(gl_FragDepth, naga_frag_depth_clamp.min, naga_frag_depth_clamp.max);\n");
                }
            }
        }

        try out.appendSlice(allocator, "}\n\n");
    }

    /// Emits prologue statements in `main()` that bind GLSL `in` varyings and `gl_*` builtins
    /// into the entry point's local argument variables.
    fn writeEntryPointInputUnpacking(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        ep_idx: EntryPointIndex, ep: *const EntryPoint, level: Level,
    ): void! {
        let a_idx: u32 = 0;
        while (a_idx < ep.function.arguments.items.len) {
            const arg = ep.function.arguments.items[a_idx];
            const arg_name = _.names.get(.EntryPointArgument { ep: ep_idx, arg: a_idx }) ?? "_arg";
            const arg_ty_inner = _.module.types.get(arg.ty).inner;

            try writeGlslIndent(allocator, out, level);
            try writeGlslType(allocator, out, arg.ty, _.module, &_.names);
            try glslAppendFmt(allocator, out, " {s}", .{arg_name});

            switch (arg_ty_inner) {
                .Struct { members } => {
                    try out.appendSlice(allocator, ";\n");
                    let m_idx: u32 = 0;
                    while (m_idx < members.len) {
                        const m = members[m_idx];
                        if (binding := m.binding) {
                            try writeGlslIndent(allocator, out, level);
                            const m_name = _.names.get(.StructMember { ty: arg.ty, member: m_idx }) ?? "_m";
                            try glslAppendFmt(allocator, out, "{s}.{s} = ", .{ arg_name, m_name });
                            try _.writeInputBindingSource(allocator, out, ep.stage, m.ty, binding);
                            try out.appendSlice(allocator, ";\n");
                        }
                        m_idx += 1;
                    }
                },
                else => {
                    if (binding := arg.binding) {
                        try out.appendSlice(allocator, " = ");
                        try _.writeInputBindingSource(allocator, out, ep.stage, arg.ty, binding);
                    }
                    try out.appendSlice(allocator, ";\n");
                },
            }
            a_idx += 1;
        }
    }

    /// Writes the GLSL source expression for an entry-point input `Binding`.
    fn writeInputBindingSource(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        stage: ShaderStage, ty: Handle(Type), binding: Binding,
    ): void! {
        switch (binding) {
            .BuiltIn => |bi| {
                const vopts = VaryingOptions.fromStage(stage, false);
                const bi_str = glslBuiltIn(bi, vopts);
                // Cast signed GLSL builtins (e.g. `gl_VertexID`, `gl_InstanceID`) to `uint` when IR expects `u32`
                const wants_uint = switch (_.module.types.get(ty).inner) {
                    .Scalar => |s| s.kind == .Uint,
                    else => false,
                };
                if (wants_uint && (bi == .VertexIndex || bi == .InstanceIndex || bi == .SampleIndex || bi == .PrimitiveIndex || bi == .ViewIndex)) {
                    try glslAppendFmt(allocator, out, "uint({s})", .{bi_str});
                } else {
                    try out.appendSlice(allocator, bi_str);
                }
            },
            .Location { location } => {
                const vname = VaryingName{ location: location, stage: stage, is_output: false };
                try vname.format(allocator, out);
            },
        }
    }

    /// Emits zero-initialization of `shared` workgroup variables at the start of a compute entry point.
    /// Mirrors `Writer::write_workgroup_variables_initialization`.
    fn writeWorkgroupVariablesInitialization(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), level: Level,
    ): void! {
        let has_workgroup = false;
        let gv_idx: usize = 0;
        while (gv_idx < _.module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            if (_.module.global_variables.get(gh).space == .WorkGroup) {
                has_workgroup = true;
            }
            gv_idx += 1;
        }
        if (!has_workgroup) {
            return;
        }

        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "if (gl_LocalInvocationIndex == 0u) {\n");
        const inner = level.next();
        gv_idx = 0;
        while (gv_idx < _.module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            const gv = _.module.global_variables.get(gh);
            if (gv.space == .WorkGroup && isValueInitSupported(_.module, gv.ty)) {
                const name = _.names.get(.GlobalVariable(gh)) ?? "_wg";
                try writeGlslIndent(allocator, out, inner);
                try glslAppendFmt(allocator, out, "{s} = ", .{name});
                try writeGlslZeroInitValue(allocator, out, gv.ty, _.module, &_.names);
                try out.appendSlice(allocator, ";\n");
            }
            gv_idx += 1;
        }
        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "memoryBarrierShared();\n");
        try writeGlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "barrier();\n");
    }

    // ------------------------------------------------------------------------
    // Statement Emission (`writeBlock`, `writeStmt`, `writeLoopStmt`, `writeReturnStmt`)
    // ------------------------------------------------------------------------

    fn writeBlock(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        block: *const Block, level: Level, ctx: *const FunctionCtx,
    ): void! {
        for (stmt of block.statements.items) {
            try _.writeStmt(allocator, out, stmt, level, ctx);
        }
    }

    fn writeStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        stmt: Statement, level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter();
        switch (stmt) {
            .Emit => |range| {
                let idx = range.start;
                while (idx < range.end) {
                    const h = Handle(Expression).fromU32(idx);
                    if (_.need_bake_expressions.contains(h) || ctx.isNamed(h)) {
                        try emitter.writeNamedExpr(allocator, out, h, level, ctx);
                    }
                    idx += 1;
                }
            },
            .Block => |sub_block| {
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "{\n");
                try _.writeBlock(allocator, out, &sub_block, level.next(), ctx);
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "}\n");
            },
            .If { condition, accept, reject } => {
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "if (");
                try emitter.writeExpr(allocator, out, condition, ctx);
                try out.appendSlice(allocator, ") {\n");
                try _.writeBlock(allocator, out, &accept, level.next(), ctx);
                if (!reject.isEmpty()) {
                    try writeGlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "} else {\n");
                    try _.writeBlock(allocator, out, &reject, level.next(), ctx);
                }
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "}\n");
            },
            .Switch { selector, cases } => {
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "switch (");
                try emitter.writeExpr(allocator, out, selector, ctx);
                try out.appendSlice(allocator, ") {\n");
                const case_level = level.next();
                const body_level = case_level.next();
                for (c of cases.items) {
                    try writeGlslIndent(allocator, out, case_level);
                    switch (c.value) {
                        .I32 => |v| try glslAppendFmt(allocator, out, "case {d}:", .{v}),
                        .U32 => |v| try glslAppendFmt(allocator, out, "case {d}u:", .{v}),
                        .Default => try out.appendSlice(allocator, "default:"),
                    }
                    if (c.fall_through && c.body.isEmpty()) {
                        try out.append(allocator, '\n');
                    } else {
                        try out.appendSlice(allocator, " {\n");
                        try _.writeBlock(allocator, out, &c.body, body_level, ctx);
                        if (!c.fall_through) {
                            try writeGlslIndent(allocator, out, body_level);
                            try out.appendSlice(allocator, "break;\n");
                        }
                        try writeGlslIndent(allocator, out, case_level);
                        try out.appendSlice(allocator, "}\n");
                    }
                }
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "}\n");
            },
            .Loop { body, continuing, break_if } => {
                try _.writeLoopStmt(allocator, out, &body, &continuing, break_if, level, ctx);
            },
            .Break => {
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "break;\n");
            },
            .Continue => {
                if (flag_var := _.continue_ctx.continueEncountered()) {
                    try writeGlslIndent(allocator, out, level);
                    try glslAppendFmt(allocator, out, "{s} = true;\n", .{flag_var});
                }
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "continue;\n");
            },
            .Return { value } => try _.writeReturnStmt(allocator, out, value, level, ctx),
            .Kill => {
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "discard;\n");
            },
            .ControlBarrier => |flags| try emitter.writeControlBarrier(allocator, out, flags, level),
            .MemoryBarrier => |flags| try emitter.writeMemoryBarrier(allocator, out, flags, level),
            .Store { pointer, value } => {
                try writeGlslIndent(allocator, out, level);
                try emitter.writeExpr(allocator, out, pointer, ctx);
                try out.appendSlice(allocator, " = ");
                try emitter.writeExpr(allocator, out, value, ctx);
                try out.appendSlice(allocator, ";\n");
            },
            .ImageStore { image, coordinate, array_index, value } => {
                try emitter.writeImageStore(allocator, out, image, coordinate, array_index, value, level, ctx);
            },
            .Atomic { pointer, fun, value, result } => {
                try emitter.writeAtomicStmt(allocator, out, pointer, fun, value, result, level, ctx);
            },
            .ImageAtomic { image, coordinate, array_index, fun, value } => {
                try emitter.writeImageAtomic(allocator, out, image, coordinate, array_index, fun, value, level, ctx);
            },
            .WorkGroupUniformLoad { pointer, result } => {
                try emitter.writeControlBarrier(allocator, out, Barrier.WORK_GROUP, level);
                try writeGlslIndent(allocator, out, level);
                const res_inner = ctx.resolveType(result, &_.module.types);
                try writeGlslValueType(allocator, out, res_inner, _.module, &_.names);
                try glslAppendFmt(allocator, out, " {s}{d} = ", .{ GLSL_BAKE_PREFIX, result.index });
                try emitter.writeExpr(allocator, out, pointer, ctx);
                try out.appendSlice(allocator, ";\n");
                try emitter.writeControlBarrier(allocator, out, Barrier.WORK_GROUP, level);
            },
            .Call { function, arguments, result } => {
                try emitter.writeCallStmt(allocator, out, function, arguments.items, result, level, ctx);
            },
            .SubgroupBallot { result, predicate } => {
                _.features.request(Features.SUBGROUP_OPERATIONS);
                try writeGlslIndent(allocator, out, level);
                try glslAppendFmt(allocator, out, "uvec4 {s}{d} = subgroupBallot(", .{ GLSL_BAKE_PREFIX, result.index });
                if (pred := predicate) {
                    try emitter.writeExpr(allocator, out, pred, ctx);
                } else {
                    try out.appendSlice(allocator, "true");
                }
                try out.appendSlice(allocator, ");\n");
            },
            .SubgroupGather { mode, argument, result } => {
                try emitter.writeSubgroupGatherStmt(allocator, out, mode, argument, result, level, ctx);
            },
            .SubgroupCollectiveOperation { op, collective_op, argument, result } => {
                try emitter.writeSubgroupCollectiveStmt(allocator, out, op, collective_op, argument, result, level, ctx);
            },
            .SubgroupBallotFindBit { order, argument, result } => {
                _.features.request(Features.SUBGROUP_OPERATIONS);
                try writeGlslIndent(allocator, out, level);
                const fn_name: string = switch (order) {
                    .Lsb => "subgroupBallotFindLSB",
                    .Msb => "subgroupBallotFindMSB",
                };
                try glslAppendFmt(allocator, out, "uint {s}{d} = {s}(", .{ GLSL_BAKE_PREFIX, result.index, fn_name });
                try emitter.writeExpr(allocator, out, argument, ctx);
                try out.appendSlice(allocator, ");\n");
            },
            .RayQuery | .RayPipelineFunction | .HitObject | .CooperativeStore => {
                return error.UnsupportedStatementInGlsl;
            },
            .DebugPrintf => {},
        }
    }

    fn writeLoopStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        body: *const Block, continuing: *const Block, break_if: Handle(Expression)?,
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        const has_continuing = !continuing.isEmpty() || break_if != null;
        if (has_continuing) {
            const loop_init = try _.continue_ctx.enterLoop(allocator);
            defer _.continue_ctx.exitLoop();

            try writeGlslIndent(allocator, out, level);
            try glslAppendFmt(allocator, out, "bool {s} = true;\n", .{loop_init});
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "while (true) {\n");
            const inner_lvl = level.next();
            try writeGlslIndent(allocator, out, inner_lvl);
            try glslAppendFmt(allocator, out, "if (!{s}) {{\n", .{loop_init});
            try _.writeBlock(allocator, out, continuing, inner_lvl.next(), ctx);
            if (brk := break_if) {
                let emitter = _.makeExprEmitter();
                try writeGlslIndent(allocator, out, inner_lvl.next());
                try out.appendSlice(allocator, "if (");
                try emitter.writeExpr(allocator, out, brk, ctx);
                try out.appendSlice(allocator, ") {\n");
                try writeGlslIndent(allocator, out, inner_lvl.next().next());
                try out.appendSlice(allocator, "break;\n");
                try writeGlslIndent(allocator, out, inner_lvl.next());
                try out.appendSlice(allocator, "}\n");
            }
            try writeGlslIndent(allocator, out, inner_lvl);
            try out.appendSlice(allocator, "}\n");
            try writeGlslIndent(allocator, out, inner_lvl);
            try glslAppendFmt(allocator, out, "{s} = false;\n", .{loop_init});
            try _.writeBlock(allocator, out, body, inner_lvl, ctx);
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "}\n");
        } else {
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "while (true) {\n");
            try _.writeBlock(allocator, out, body, level.next(), ctx);
            try writeGlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "}\n");
        }
    }

    fn writeReturnStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        value: Handle(Expression)?, level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter();
        switch (ctx.ty) {
            .Function => {
                try writeGlslIndent(allocator, out, level);
                if (val := value) {
                    try out.appendSlice(allocator, "return ");
                    try emitter.writeExpr(allocator, out, val, ctx);
                    try out.appendSlice(allocator, ";\n");
                } else {
                    try out.appendSlice(allocator, "return;\n");
                }
            },
            .EntryPoint => |ep_idx| {
                const ep = &_.module.entry_points.items[ep_idx];
                if (val := value) {
                    if (res := ep.function.result) {
                        try _.writeEntryPointReturnOutput(allocator, out, ep, res, val, level, ctx);
                    }
                }
                if (ep.stage == .Vertex && _.options.writer_flags.contains(WriterFlags.ADJUST_COORDINATE_SPACE)) {
                    try writeGlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "gl_Position.yz = vec2(-gl_Position.y, gl_Position.z * 2.0 - gl_Position.w);\n");
                }
                if (ep.stage == .Fragment && _.clamp_frag_depth) {
                    try writeGlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "gl_FragDepth = clamp(gl_FragDepth, naga_frag_depth_clamp.min, naga_frag_depth_clamp.max);\n");
                }
                try writeGlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "return;\n");
            },
        }
    }

    fn writeEntryPointReturnOutput(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        ep: *const EntryPoint, res: FunctionResult, val: Handle(Expression),
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter();
        const res_ty = _.module.types.get(res.ty).inner;
        switch (res_ty) {
            .Struct { members } => {
                try writeGlslIndent(allocator, out, level);
                try writeGlslType(allocator, out, res.ty, _.module, &_.names);
                try out.appendSlice(allocator, " _ep_ret = ");
                try emitter.writeExpr(allocator, out, val, ctx);
                try out.appendSlice(allocator, ";\n");

                let m_idx: u32 = 0;
                while (m_idx < members.len) {
                    const m = members[m_idx];
                    if (binding := m.binding) {
                        try writeGlslIndent(allocator, out, level);
                        try writeGlslOutputBindingTarget(allocator, out, ep.stage, binding);
                        try out.appendSlice(allocator, " = _ep_ret.");
                        const m_name = _.names.get(.StructMember { ty: res.ty, member: m_idx }) ?? "_m";
                        try out.appendSlice(allocator, m_name);
                        try out.appendSlice(allocator, ";\n");
                    }
                    m_idx += 1;
                }
            },
            else => {
                if (binding := res.binding) {
                    try writeGlslIndent(allocator, out, level);
                    try writeGlslOutputBindingTarget(allocator, out, ep.stage, binding);
                    try out.appendSlice(allocator, " = ");
                    try emitter.writeExpr(allocator, out, val, ctx);
                    try out.appendSlice(allocator, ";\n");
                }
            },
        }
    }

    // ------------------------------------------------------------------------
    // Reflection Metadata Collection (`collectReflectionInfo`)
    // ------------------------------------------------------------------------

    /// Builds `ReflectionInfo` describing all synthesized texture-sampler mappings,
    /// uniforms, varyings, and immediates emitted by this writer.
    /// Mirrors `Writer::collect_reflection_info`.
    fn collectReflectionInfo(*_, allocator: std.mem.Allocator): ReflectionInfo! {
        let refl = ReflectionInfo.init();

        // Combined texture-sampler mappings
        for (cs of _.combined_samplers.items) {
            const name_copy = try unsafe { allocator.dupe(u8, cs.name) };
            try refl.texture_mapping.append(allocator, TextureMapping{
                name: name_copy,
                texture: cs.texture,
                sampler: cs.sampler,
            });
        }

        // Uniform globals
        let gv_idx: usize = 0;
        while (gv_idx < _.module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            const gv = _.module.global_variables.get(gh);
            if (gv.space == .Uniform || gv.space == .Immediate) {
                if (nm := _.names.get(.GlobalVariable(gh))) {
                    const nm_copy = try unsafe { allocator.dupe(u8, nm) };
                    try refl.uniforms.append(allocator, UniformReflectionEntry{
                        handle: gh,
                        name: nm_copy,
                    });
                }
            }
            gv_idx += 1;
        }

        // Varyings (location bindings)
        const ep = &_.module.entry_points.items[_.entry_point_idx];
        for (arg of ep.function.arguments.items) {
            try _.collectVaryingReflection(allocator, &refl, ep.stage, arg.ty, arg.binding, false);
        }
        if (res := ep.function.result) {
            try _.collectVaryingReflection(allocator, &refl, ep.stage, res.ty, res.binding, true);
        }

        return refl;
    }

    fn collectVaryingReflection(
        *_, allocator: std.mem.Allocator, refl: *ReflectionInfo,
        stage: ShaderStage, ty: Handle(Type), binding: Binding?, is_output: bool,
    ): void! {
        switch (_.module.types.get(ty).inner) {
            .Struct { members } => {
                for (m of members) {
                    if (b := m.binding) {
                        try _.appendVaryingEntry(allocator, refl, stage, b, is_output);
                    }
                }
            },
            else => {
                if (b := binding) {
                    try _.appendVaryingEntry(allocator, refl, stage, b, is_output);
                }
            },
        }
    }

    fn appendVaryingEntry(
        *_, allocator: std.mem.Allocator, refl: *ReflectionInfo,
        stage: ShaderStage, binding: Binding, is_output: bool,
    ): void! {
        * = _;
        switch (binding) {
            .Location { location } => {
                let buf = std.ArrayListUnmanaged(u8).empty;
                defer buf.deinit(allocator);
                const vname = VaryingName{ location: location, stage: stage, is_output: is_output };
                try vname.format(allocator, &buf);
                const owned = try buf.toOwnedSlice(allocator);
                try refl.varyings.append(allocator, VaryingReflectionEntry{
                    location: location,
                    is_output: is_output,
                    name: owned,
                });
            },
            .BuiltIn => {},
        }
    }

    /// Recursively collects flattened immediate/push-constant leaf items with byte offsets.
    /// Mirrors `Writer::collect_immediates_items`.
    pub fn collectImmediatesItems(
        *_, allocator: std.mem.Allocator,
        ty: Handle(Type), prefix: string, base_offset: u32,
        out_items: *std.ArrayListUnmanaged(ImmediateItem),
    ): void! {
        switch (_.module.types.get(ty).inner) {
            .Struct { members } => {
                let m_idx: u32 = 0;
                while (m_idx < members.len) {
                    const m = members[m_idx];
                    const m_name = _.names.get(.StructMember { ty: ty, member: m_idx }) ?? "_m";
                    const next_prefix = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ prefix, m_name });
                    defer { unsafe { allocator.free(next_prefix); } }
                    try _.collectImmediatesItems(allocator, m.ty, next_prefix, base_offset + m.offset, out_items);
                    m_idx += 1;
                }
            },
            .Array { base, size, stride } => {
                switch (size) {
                    .Constant => |count| {
                        let i: u32 = 0;
                        while (i < count) {
                            const next_prefix = try std.fmt.allocPrint(allocator, "{s}[{d}]", .{ prefix, i });
                            defer { unsafe { allocator.free(next_prefix); } }
                            try _.collectImmediatesItems(allocator, base, next_prefix, base_offset + i * stride, out_items);
                            i += 1;
                        }
                    },
                    else => {},
                }
            },
            else => {
                const owned = try unsafe { allocator.dupe(u8, prefix) };
                try out_items.append(allocator, ImmediateItem{
                    name: owned,
                    ty: ty,
                    offset: base_offset,
                });
            },
        }
    }
}

/// Resolves a global variable handle directly referenced by an expression in `func`.
fn resolveExprGlobal(func: *const Function, expr_handle: Handle(Expression)): Handle(GlobalVariable)? {
    return switch (func.expressions.get(expr_handle)) {
        .GlobalVariable => |gh| gh,
        .Load { pointer } => switch (func.expressions.get(pointer)) {
            .GlobalVariable => |gh| gh,
            else => null,
        },
        else => null,
    };
}

// ============================================================================
// Top-Level Public Convenience Functions
// ============================================================================

/// Result returned by `writeGlslWithReflection`: owned GLSL source code + reflection metadata.
pub struct GlslOutput {
    source: []u8,
    reflection: ReflectionInfo,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.source); }
        _.reflection.deinit(allocator);
    }
}

/// Compiles a validated Naga `Module` into GLSL source code + `ReflectionInfo`
/// for the entry point specified in `pipeline_options`.
pub fn writeGlslWithReflection(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: *const ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
): GlslOutput! {
    let writer = try GlslWriter.init(allocator, module, info, options, pipeline_options, policies);
    defer writer.deinit(allocator);
    const reflection = try writer.write(allocator);
    const source = try writer.finish(allocator);
    return GlslOutput{
        source: source,
        reflection: reflection,
    };
}

/// Convenience helper that compiles a validated Naga `Module` into an owned GLSL source string.
pub fn writeGlslString(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: *const ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
): ([]u8)! {
    let output = try writeGlslWithReflection(allocator, module, info, options, pipeline_options, policies);
    output.reflection.deinit(allocator);
    return output.source;
}

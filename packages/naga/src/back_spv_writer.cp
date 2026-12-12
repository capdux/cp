// SPIR-V module writer: types, constants, globals, decorations, capabilities,
// extensions, debug metadata, entry point interfaces/wrappers, and binary assembly.
// Ported from `naga-31.0.1/src/back/spv/writer.rs`.

const std = @import("std");
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, CooperativeSize, CooperativeRole,
    AddressSpace, BuiltIn, Binding, Interpolation, Sampling, StructMember,
    ImageDimension, ImageClass, StorageFormat, StorageAccess, MemoryDecorations,
    ArraySize, ResourceBinding,
} from "./ir_types.cp";
import { Literal, Constant, Override, GlobalVariable, Expression } from "./ir_expr.cp";
import {
    ShaderStage, ConservativeDepth, EarlyDepthTest, Barrier, GlobalUse,
    Function, FunctionArgument, FunctionResult, MeshOutputTopology, MeshStageInfo,
    EntryPoint, Module,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    Word, SpvVersion, SourceLanguage, ExecutionModel, AddressingModel, MemoryModel,
    ExecutionMode, StorageClass, Dim, ImageFormat, Decoration, BuiltIn as SpvBuiltIn,
    FunctionControl, MemorySemantics, Scope, CooperativeMatrixUse, Capability, Op, GLSLstd450,
    EXT_GLSL_STD_450, EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS, EXT_SPV_KHR_SHADER_DRAW_PARAMETERS,
    EXT_SPV_KHR_MULTIVIEW, EXT_SPV_KHR_16BIT_STORAGE, EXT_SPV_KHR_8BIT_STORAGE,
    EXT_SPV_KHR_RAY_QUERY, EXT_SPV_KHR_RAY_TRACING, EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH,
    EXT_SPV_KHR_INTEGER_DOT_PRODUCT, EXT_SPV_KHR_VULKAN_MEMORY_MODEL, EXT_SPV_KHR_COOPERATIVE_MATRIX,
    EXT_SPV_KHR_FRAGMENT_SHADER_BARYCENTRIC, EXT_SPV_KHR_NON_SEMANTIC_INFO,
    EXT_SPV_EXT_DEMOTE_TO_HELPER_INVOCATION, EXT_SPV_EXT_DESCRIPTOR_INDEXING,
    EXT_SPV_EXT_SHADER_VIEWPORT_INDEX_LAYER, EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_ADD,
    EXT_SPV_EXT_MESH_SHADER, EXT_SPV_NV_SHADER_INVOCATION_REORDER, EXT_NON_SEMANTIC_DEBUG_PRINTF,
} from "./back_spv_defs.cp";
import {
    SpvBackError, WriterFlags, ZeroInitializeWorkgroupMemoryMode, BoundsCheckPolicies,
    BindingInfo, DebugInfo, Options, PipelineOptions, Instruction, SpvBlock, SpvFunction,
    PhysicalLayout, LogicalLayout,
} from "./back_spv_instruction.cp";
import {
    IdGenerator, NumericType, LocalImageType, LocalType, LookupType,
    SpvTypeCache, SpvFunctionTypeCache, CachedConstant, SpvConstCache,
    SpvCapabilitySet, SpvExtensionSet, SpvGlobalVariable, VaryingVar,
    EntryPointContext, F16Polyfill, LiteralWords,
    mapStorageClass, mapExecutionModel, mapDim, mapImageFormat, mapBuiltIn,
    mapInterpolation, mapSampling, mapBarrierToMemorySemantics, mapBarrierToScope,
    mapCooperativeRole, globalNeedsWrapper, containsBuiltin, matrixStrideBytes,
} from "./back_spv_helpers.cp";
import { BoundsCheckConsts } from "./back_spv_index.cp";
import { ImageTypeContext } from "./back_spv_image.cp";

// ── Supporting Types & Lookup Tables ─────────────────────────────────────────

/// Maximum number of auxiliary decorations attached to a single binding.
const MAX_EXTRA_DECORATIONS: usize = 4;

/// Maximum UTF-8 bytes per `OpSource` / `OpSourceContinued` chunk (safely under 16-bit word limit).
const MAX_SOURCE_CHUNK_BYTES: usize = 16000;

/// Mapped SPIR-V decoration bundle for a Naga `Binding` (varying input/output or struct member).
/// Mirrors `naga::back::spv::BindingDecorations`.
import {
    BindingDecorations,
    Std140TypeInfo,
    Std140TypeCache,
    FunctionLookupEntry,
    GlobalVarLookupEntry,
    Int16ConstEntry,
    DebugStringEntry,
    DebugInfoInner,
    FunctionInterface,
    EntryPointEmitResult,
    bindingContainsBuiltIn,
    moduleHasStorageBuffers,
    moduleHasViewIndex,
    moduleUsesRayQuery,
    moduleUsesRayTracingPipeline,
    moduleUsesMeshShaders,
    moduleUsesInvocationReorder,
} from "./back_spv_writer_types.cp";

pub struct SpvWriter {
    allocator: std.mem.Allocator,
    options: Options,
    physical_layout: PhysicalLayout,
    logical_layout: LogicalLayout,
    id_gen: IdGenerator,
    capabilities_used: SpvCapabilitySet,
    extensions_used: SpvExtensionSet,
    type_cache: SpvTypeCache,
    function_type_cache: SpvFunctionTypeCache,
    const_cache: SpvConstCache,
    int16_consts: std.ArrayListUnmanaged(Int16ConstEntry),
    std140_cache: Std140TypeCache,
    block_decorated_types: std.ArrayListUnmanaged(Word),
    debugs: std.ArrayListUnmanaged(Instruction),
    debug_strings: std.ArrayListUnmanaged(Instruction),
    debug_string_map: std.ArrayListUnmanaged(DebugStringEntry),
    annotations: std.ArrayListUnmanaged(Instruction),
    void_type: Word,
    glsl_ext_id: Word,
    debug_printf_ext_id: Word?,
    global_variables: std.ArrayListUnmanaged(GlobalVarLookupEntry),
    constant_ids: std.ArrayListUnmanaged(Word),
    lookup_function: std.ArrayListUnmanaged(FunctionLookupEntry),
    f16_polyfill: F16Polyfill,
    has_ray_tracing_pipeline: bool,
    hit_object_attribute_var: Word?,
    source_file_id: Word?,
    void_type_emitted: bool,
    glsl_import_emitted: bool,

    // ── Lifecycle ────────────────────────────────────────────────────────────

    /// Creates a new `SpvWriter` configured with `opts`.
    static fn init(allocator: std.mem.Allocator, opts: Options): SpvWriter! {
        let id_gen = IdGenerator.init();
        const void_id = id_gen.next();
        const glsl_id = id_gen.next();

        let writer = SpvWriter{
            allocator: allocator,
            options: opts,
            physical_layout: PhysicalLayout.init(opts.lang_version),
            logical_layout: LogicalLayout.init(),
            id_gen: id_gen,
            capabilities_used: SpvCapabilitySet.init(),
            extensions_used: SpvExtensionSet.init(),
            type_cache: SpvTypeCache.init(),
            function_type_cache: SpvFunctionTypeCache.init(),
            const_cache: SpvConstCache.init(),
            int16_consts: std.ArrayListUnmanaged(Int16ConstEntry).empty,
            std140_cache: Std140TypeCache.init(),
            block_decorated_types: std.ArrayListUnmanaged(Word).empty,
            debugs: std.ArrayListUnmanaged(Instruction).empty,
            debug_strings: std.ArrayListUnmanaged(Instruction).empty,
            debug_string_map: std.ArrayListUnmanaged(DebugStringEntry).empty,
            annotations: std.ArrayListUnmanaged(Instruction).empty,
            void_type: void_id,
            glsl_ext_id: glsl_id,
            debug_printf_ext_id: null,
            global_variables: std.ArrayListUnmanaged(GlobalVarLookupEntry).empty,
            constant_ids: std.ArrayListUnmanaged(Word).empty,
            lookup_function: std.ArrayListUnmanaged(FunctionLookupEntry).empty,
            f16_polyfill: F16Polyfill.init(opts.use_storage_input_output_16),
            has_ray_tracing_pipeline: false,
            hit_object_attribute_var: null,
            source_file_id: null,
            void_type_emitted: false,
            glsl_import_emitted: false,
        };

        try writer.capabilities_used.insert(allocator, .Shader);
        try writer.type_cache.put(allocator, .Local(.Void), void_id);
        return writer;
    }

    /// Releases all heap memory owned by the writer (does not deinit caller-owned `options`).
    fn deinit(*_) {
        _.logical_layout.deinit(_.allocator);
        _.capabilities_used.deinit(_.allocator);
        _.extensions_used.deinit(_.allocator);
        _.type_cache.deinit(_.allocator);
        _.function_type_cache.deinit(_.allocator);
        _.const_cache.deinit(_.allocator);
        _.int16_consts.deinit(_.allocator);
        _.std140_cache.deinit(_.allocator);
        _.block_decorated_types.deinit(_.allocator);
        for (*d of _.debugs.items) { d.deinit(_.allocator); }
        _.debugs.deinit(_.allocator);
        for (*ds of _.debug_strings.items) { ds.deinit(_.allocator); }
        _.debug_strings.deinit(_.allocator);
        _.debug_string_map.deinit(_.allocator);
        for (*a of _.annotations.items) { a.deinit(_.allocator); }
        _.annotations.deinit(_.allocator);
        _.global_variables.deinit(_.allocator);
        _.constant_ids.deinit(_.allocator);
        _.lookup_function.deinit(_.allocator);
        _.f16_polyfill.deinit(_.allocator);
    }

    /// Resets all module-specific buffers and caches so the writer can be reused for another module.
    fn reset(*_): void! {
        _.physical_layout.reset(_.options.lang_version);
        _.logical_layout.clear();
        _.id_gen.reset();
        _.capabilities_used.clear();
        _.extensions_used.clear();
        _.type_cache.clear();
        _.function_type_cache.clear(_.allocator);
        _.const_cache.clear(_.allocator);
        _.int16_consts.clearRetainingCapacity();
        _.std140_cache.clear(_.allocator);
        _.block_decorated_types.clearRetainingCapacity();

        for (*d of _.debugs.items) { d.deinit(_.allocator); }
        _.debugs.clearRetainingCapacity();
        for (*ds of _.debug_strings.items) { ds.deinit(_.allocator); }
        _.debug_strings.clearRetainingCapacity();
        _.debug_string_map.clearRetainingCapacity();
        for (*a of _.annotations.items) { a.deinit(_.allocator); }
        _.annotations.clearRetainingCapacity();

        _.global_variables.clearRetainingCapacity();
        _.constant_ids.clearRetainingCapacity();
        _.lookup_function.clearRetainingCapacity();
        _.f16_polyfill.clear();
        _.f16_polyfill.use_native_io_16 = _.options.use_storage_input_output_16;

        _.void_type = _.id_gen.next();
        _.glsl_ext_id = _.id_gen.next();
        _.debug_printf_ext_id = null;
        _.has_ray_tracing_pipeline = false;
        _.hit_object_attribute_var = null;
        _.source_file_id = null;
        _.void_type_emitted = false;
        _.glsl_import_emitted = false;

        try _.capabilities_used.insert(_.allocator, .Shader);
        try _.type_cache.put(_.allocator, .Local(.Void), _.void_type);
    }

    /// Updates writer options and refreshes version/polyfill configuration.
    fn setOptions(*_, opts: Options) {
        _.options = opts;
        _.physical_layout.version = opts.lang_version.toWord();
        _.f16_polyfill.use_native_io_16 = opts.use_storage_input_output_16;
    }

    /// Allocates and returns the next unique SPIR-V SSA ID.
    fn nextId(*_): Word { return _.id_gen.next(); }

    /// Returns the target SPIR-V version.
    fn langVersion(): SpvVersion { return _.options.lang_version; }

    /// Returns the active `WriterFlags`.
    fn flags(): WriterFlags { return _.options.flags; }

    /// Returns the slice of capabilities used by the last emitted module.
    fn getCapabilitiesUsed(): []const Capability { return _.capabilities_used.items.items; }

    /// Returns the slice of extension names used by the last emitted module.
    fn getExtensionsUsed(): []const string { return _.extensions_used.items.items; }

    /// Serializes an owned `Instruction` into `logical_layout.declarations` and frees it.
    fn emitDecl(*_, inst_val: Instruction): void! {
        let inst = Instruction{
            op: inst_val.op,
            wc: inst_val.wc,
            type_id: inst_val.type_id,
            result_id: inst_val.result_id,
            operands: inst_val.operands,
        };
        defer inst.deinit(_.allocator);
        try inst.toWords(_.allocator, &_.logical_layout.declarations);
    }

    /// Ensures the pre-allocated `OpTypeVoid` declaration has been emitted into `declarations`.
    fn ensureVoidTypeEmitted(*_): void! {
        if (!_.void_type_emitted) {
            try _.emitDecl(Instruction.typeVoid(_.void_type));
            _.void_type_emitted = true;
        }
    }

    /// Ensures the `OpExtInstImport "GLSL.std.450"` instruction has been emitted.
    fn ensureGlslExtEmitted(*_): void! {
        if (!_.glsl_import_emitted) {
            let inst = try Instruction.extInstImport(_.allocator, _.glsl_ext_id, EXT_GLSL_STD_450);
            defer inst.deinit(_.allocator);
            try inst.toWords(_.allocator, &_.logical_layout.ext_inst_imports);
            _.glsl_import_emitted = true;
        }
    }

    // ── Capabilities & Extensions ────────────────────────────────────────────

    /// Checks whether `cap` is allowed by `options.capabilities` (always true if allow-list is empty).
    fn checkCapability(cap: Capability): bool {
        return _.options.hasCapabilityAllowed(cap);
    }

    /// Requires a single SPIR-V `Capability`, checking against `options.capabilities` and
    /// registering any implied extensions for older SPIR-V versions.
    fn requireCapability(*_, cap: Capability): void! {
        if (!_.checkCapability(cap)) {
            return error.FeatureNotImplemented;
        }
        try _.capabilities_used.insert(_.allocator, cap);

        switch (cap) {
            .DrawParameters => {
                if (!_.options.lang_version.atLeast(1, 3)) { try _.requireExtension(EXT_SPV_KHR_SHADER_DRAW_PARAMETERS); }
            },
            .MultiView => { try _.requireExtension(EXT_SPV_KHR_MULTIVIEW); },
            .StorageBuffer16BitAccess | .UniformAndStorageBuffer16BitAccess | .StoragePushConstant16 | .StorageInputOutput16 => {
                if (!_.options.lang_version.atLeast(1, 3)) { try _.requireExtension(EXT_SPV_KHR_16BIT_STORAGE); }
            },
            .StorageBuffer8BitAccess | .UniformAndStorageBuffer8BitAccess | .StoragePushConstant8 => {
                if (!_.options.lang_version.atLeast(1, 5)) { try _.requireExtension(EXT_SPV_KHR_8BIT_STORAGE); }
            },
            .RayQueryKHR | .RayQueryProvisionalKHR => { try _.requireExtension(EXT_SPV_KHR_RAY_QUERY); },
            .RayTracingKHR => { try _.requireExtension(EXT_SPV_KHR_RAY_TRACING); },
            .RayQueryPositionFetchKHR | .RayTracingPositionFetchKHR => {
                try _.requireExtension(EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH);
            },
            .DemoteToHelperInvocation => {
                if (!_.options.lang_version.atLeast(1, 6)) { try _.requireExtension(EXT_SPV_EXT_DEMOTE_TO_HELPER_INVOCATION); }
            },
            .ShaderNonUniform | .RuntimeDescriptorArray | .UniformBufferArrayNonUniformIndexing | .SampledImageArrayNonUniformIndexing | .StorageBufferArrayNonUniformIndexing | .StorageImageArrayNonUniformIndexing => {
                if (!_.options.lang_version.atLeast(1, 5)) { try _.requireExtension(EXT_SPV_EXT_DESCRIPTOR_INDEXING); }
            },
            .ShaderLayer | .ShaderViewportIndex => {
                if (!_.options.lang_version.atLeast(1, 5)) { try _.requireExtension(EXT_SPV_EXT_SHADER_VIEWPORT_INDEX_LAYER); }
            },
            .FragmentBarycentricKHR => { try _.requireExtension(EXT_SPV_KHR_FRAGMENT_SHADER_BARYCENTRIC); },
            .MeshShadingEXT => { try _.requireExtension(EXT_SPV_EXT_MESH_SHADER); },
            .ShaderInvocationReorderNV => { try _.requireExtension(EXT_SPV_NV_SHADER_INVOCATION_REORDER); },
            .VulkanMemoryModel | .VulkanMemoryModelDeviceScope => {
                if (!_.options.lang_version.atLeast(1, 5)) { try _.requireExtension(EXT_SPV_KHR_VULKAN_MEMORY_MODEL); }
            },
            .CooperativeMatrixKHR => { try _.requireExtension(EXT_SPV_KHR_COOPERATIVE_MATRIX); },
            .AtomicFloat32AddEXT | .AtomicFloat64AddEXT | .AtomicFloat16AddEXT => {
                try _.requireExtension(EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_ADD);
            },
            .DotProduct | .DotProductInputAll | .DotProductInput4x8Bit | .DotProductInput4x8BitPacked => {
                if (!_.options.lang_version.atLeast(1, 6)) { try _.requireExtension(EXT_SPV_KHR_INTEGER_DOT_PRODUCT); }
            },
            else => {},
        }
    }

    /// Requires at least one capability from `caps` (picks the first allowed capability).
    /// Mirrors `naga::back::spv::Writer::require_any`.
    fn requireAnyCapability(*_, caps: []const Capability): void! {
        if (caps.len == 0) { return; }
        for (c of caps) {
            if (_.capabilities_used.contains(c)) { return; }
        }
        for (c of caps) {
            if (_.checkCapability(c)) {
                try _.requireCapability(c);
                return;
            }
        }
        return error.FeatureNotImplemented;
    }

    /// Requires every capability listed in `caps`.
    fn requireAllCapabilities(*_, caps: []const Capability): void! {
        for (c of caps) { try _.requireCapability(c); }
    }

    /// Registers a SPIR-V extension name (`OpExtension`) deduplicated in insertion order.
    fn requireExtension(*_, ext_name: string): void! {
        try _.extensions_used.insert(_.allocator, ext_name);
    }

    /// Enables hit object support (`ShaderInvocationReorderNV` + `SPV_NV_shader_invocation_reorder`).
    fn requireHitObjects(*_): void! {
        try _.requireCapability(.ShaderInvocationReorderNV);
        try _.requireExtension(EXT_SPV_NV_SHADER_INVOCATION_REORDER);
    }

    /// Ensures `NonSemantic.DebugPrintf` extended instruction set is imported and returns its ID.
    fn requireDebugPrintf(*_): Word! {
        if (existing := _.debug_printf_ext_id) { return existing; }
        try _.requireExtension(EXT_SPV_KHR_NON_SEMANTIC_INFO);
        const ext_id = _.id_gen.next();
        let inst = try Instruction.extInstImport(_.allocator, ext_id, EXT_NON_SEMANTIC_DEBUG_PRINTF);
        defer inst.deinit(_.allocator);
        try inst.toWords(_.allocator, &_.logical_layout.ext_inst_imports);
        _.debug_printf_ext_id = ext_id;
        return ext_id;
    }

    /// Requests capabilities implied by an `ImageFormat`.
    fn requestImageFormatCapabilities(*_, format: ImageFormat): void! {
        if (cap := format.requiredCapability()) {
            try _.requireCapability(cap);
        }
    }

    /// Requests SPIR-V capabilities and extensions required by a Naga `TypeInner`.
    /// Mirrors `naga::back::spv::Writer::request_type_capabilities`.
    fn requestTypeCapabilities(*_, inner: TypeInner): void! {
        switch (inner) {
            .Image { dim, arrayed, class: img_class } => {
                let sampled = true;
                switch (img_class) {
                    .Sampled { multi } => {
                        if (multi && arrayed) { try _.requireCapability(.ImageMSArray); }
                    },
                    .Depth { multi } => {
                        if (multi && arrayed) { try _.requireCapability(.ImageMSArray); }
                    },
                    .Storage { format } => {
                        sampled = false;
                        try _.requestImageFormatCapabilities(mapImageFormat(format));
                    },
                    .External => { return error.FeatureNotImplemented; },
                }
                if (dim == .D1) {
                    try _.requireCapability(if (sampled) .Sampled1D else .Image1D);
                } else if (dim == .Cube && arrayed) {
                    try _.requireCapability(if (sampled) .SampledCubeArray else .ImageCubeArray);
                }
            },
            .AccelerationStructure { vertex_return } => {
                if (_.has_ray_tracing_pipeline) {
                    try _.requireCapability(.RayTracingKHR);
                    if (vertex_return) { try _.requireCapability(.RayTracingPositionFetchKHR); }
                } else {
                    try _.requireCapability(.RayQueryKHR);
                    if (vertex_return) { try _.requireCapability(.RayQueryPositionFetchKHR); }
                }
            },
            .RayQuery { vertex_return } => {
                try _.requireCapability(.RayQueryKHR);
                if (vertex_return) { try _.requireCapability(.RayQueryPositionFetchKHR); }
            },
            .HitObject => { try _.requireHitObjects(); },
            .Atomic(sc) => {
                if (sc.width == 8) {
                    try _.requireCapability(.Int64);
                    try _.requireCapability(.Int64Atomics);
                } else if (sc.kind == .Float && sc.width == 4) {
                    try _.requireCapability(.AtomicFloat32AddEXT);
                } else if (sc.kind == .Float && sc.width == 8) {
                    try _.requireCapability(.Float64);
                    try _.requireCapability(.AtomicFloat64AddEXT);
                }
            },
            .Scalar(sc) => { try _.requestScalarCapabilities(sc); },
            .Vector { scalar: sc } => { try _.requestScalarCapabilities(sc); },
            .Matrix { scalar: sc } => { try _.requestScalarCapabilities(sc); },
            .CooperativeMatrix { scalar: sc } => {
                try _.requestScalarCapabilities(sc);
                try _.requireCapability(.CooperativeMatrixKHR);
                try _.requireCapability(.VulkanMemoryModel);
            },
            .BindingArray { size } => {
                if (size.isDynamic()) { try _.requireCapability(.RuntimeDescriptorArray); }
            },
            else => {},
        }
    }

    /// Requests capabilities for non-32-bit scalar types (`f16`, `f64`, `i16`/`u16`, `i64`/`u64`, `i8`/`u8`).
    fn requestScalarCapabilities(*_, sc: Scalar): void! {
        switch (sc.kind) {
            .Float => {
                if (sc.width == 2) {
                    try _.requireCapability(.Float16);
                    try _.requireCapability(.StorageBuffer16BitAccess);
                    try _.requireCapability(.UniformAndStorageBuffer16BitAccess);
                    if (_.options.use_storage_input_output_16) { try _.requireCapability(.StorageInputOutput16); }
                } else if (sc.width == 8) {
                    try _.requireCapability(.Float64);
                }
            },
            .Sint | .Uint => {
                if (sc.width == 1) {
                    try _.requireCapability(.Int8);
                } else if (sc.width == 2) {
                    try _.requireCapability(.Int16);
                    try _.requireCapability(.StorageBuffer16BitAccess);
                    try _.requireCapability(.UniformAndStorageBuffer16BitAccess);
                    if (_.options.use_storage_input_output_16) { try _.requireCapability(.StorageInputOutput16); }
                } else if (sc.width == 8) {
                    try _.requireCapability(.Int64);
                }
            },
            else => {},
        }
    }

    /// Requests capabilities implied by a SPIR-V `BuiltIn` decoration.
    fn requestBuiltInCapabilities(*_, bi: SpvBuiltIn): void! {
        switch (bi) {
            .ClipDistance => try _.requireCapability(.ClipDistance),
            .CullDistance => try _.requireCapability(.CullDistance),
            .ViewIndex => try _.requireCapability(.MultiView),
            .BaseVertex | .BaseInstance | .DrawIndex => try _.requireCapability(.DrawParameters),
            .PrimitiveId => try _.requireCapability(.Geometry),
            .SampleId | .SamplePosition => try _.requireCapability(.SampleRateShading),
            .Layer => try _.requireCapability(.ShaderLayer),
            .ViewportIndex => try _.requireCapability(.ShaderViewportIndex),
            .SubgroupSize | .NumSubgroups | .SubgroupId | .SubgroupLocalInvocationId => try _.requireCapability(.GroupNonUniform),
            .BaryCoordKHR | .BaryCoordNoPerspKHR => try _.requireCapability(.FragmentBarycentricKHR),
            .PrimitivePointIndicesEXT | .PrimitiveLineIndicesEXT | .PrimitiveTriangleIndicesEXT | .CullPrimitiveEXT => try _.requireCapability(.MeshShadingEXT),
            .LaunchIdKHR | .LaunchSizeKHR | .WorldRayOriginKHR | .WorldRayDirectionKHR | .ObjectRayOriginKHR | .ObjectRayDirectionKHR | .RayTminKHR | .RayTmaxKHR | .InstanceCustomIndexKHR | .ObjectToWorldKHR | .WorldToObjectKHR | .HitKindKHR | .IncomingRayFlagsKHR | .RayGeometryIndexKHR => try _.requireCapability(.RayTracingKHR),
            else => {},
        }
    }

    /// Requests capabilities/extensions implied by a `StorageClass`.
    fn requestStorageClassCapabilities(*_, sc: StorageClass): void! {
        switch (sc) {
            .StorageBuffer => {
                if (!_.options.lang_version.atLeast(1, 3)) { try _.requireExtension(EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS); }
            },
            .RayPayloadKHR | .IncomingRayPayloadKHR | .HitAttributeKHR | .CallableDataKHR | .IncomingCallableDataKHR | .ShaderRecordBufferKHR => try _.requireCapability(.RayTracingKHR),
            .TaskPayloadWorkgroupEXT => try _.requireCapability(.MeshShadingEXT),
            .PhysicalStorageBuffer => try _.requireCapability(.PhysicalStorageBufferAddresses),
            else => {},
        }
    }

    // ── Type Lookup & Emission ───────────────────────────────────────────────

    /// Returns the SPIR-V ID for `OpTypeVoid`.
    fn getVoidTypeId(*_): Word! {
        try _.ensureVoidTypeEmitted();
        return _.void_type;
    }

    /// Returns the SPIR-V type ID for `LookupType`, emitting the declaration if not cached.
    /// Mirrors `naga::back::spv::Writer::get_type_id`.
    pub fn getTypeId(*_, lookup_ty: LookupType): Word! {
        if (existing := _.type_cache.get(lookup_ty)) { return existing; }
        let out_id: Word = Word(0);
        let invalid = false;
        switch (lookup_ty) {
            .Local(local_ty) => {
                if (local_ty == .Void) {
                    out_id = try _.getVoidTypeId();
                } else {
                    const id = _.id_gen.next();
                    try _.type_cache.put(_.allocator, lookup_ty, id);
                    try _.writeTypeDeclarationLocal(id, local_ty);
                    out_id = id;
                }
            },
            .Handle => { invalid = true; },
        }
        if (invalid) { return error.InvalidType; }
        return out_id;
    }

    /// Returns the SPIR-V type ID for a previously declared `Handle(Type)`.
    fn getHandleTypeId(*_, handle: Handle(Type)): Word! {
        if (existing := _.type_cache.get(.Handle(handle))) { return existing; }
        return error.InvalidType;
    }

    /// Looks up or emits a `Handle(Type)` directly using `ir_module`.
    fn getOrWriteHandleTypeId(*_, ir_module: *const Module, handle: Handle(Type)): Word! {
        if (existing := _.type_cache.get(.Handle(handle))) { return existing; }
        return try _.writeTypeDeclarationArena(ir_module, handle);
    }

    /// Returns the SPIR-V type ID for a `LocalType`, emitting it if not yet cached.
    fn getLocalTypeId(*_, local_ty: LocalType): Word! { return try _.getTypeId(.Local(local_ty)); }

    /// Returns the SPIR-V type ID for a `NumericType` (scalar, vector, or matrix).
    fn getNumericTypeId(*_, numeric: NumericType): Word! { return try _.getLocalTypeId(.Numeric(numeric)); }

    /// Returns the SPIR-V type ID for a `Scalar`.
    fn getScalarTypeId(*_, sc: Scalar): Word! { return try _.getNumericTypeId(.Scalar(sc)); }

    /// Returns the SPIR-V type ID for `OpTypeBool`.
    fn getBoolTypeId(*_): Word! { return try _.getScalarTypeId(Scalar.BOOL); }

    /// Returns common scalar/vector type IDs (`u32`, `i32`, `f32`, `vecN`).
    fn getU32TypeId(*_): Word! { return try _.getScalarTypeId(Scalar.U32); }
    fn getI32TypeId(*_): Word! { return try _.getScalarTypeId(Scalar.I32); }
    fn getF32TypeId(*_): Word! { return try _.getScalarTypeId(Scalar.F32); }
    fn getVecTypeId(*_, size: VectorSize, sc: Scalar): Word! { return try _.getNumericTypeId(.Vector { size: size, scalar: sc }); }
    fn getVec2uTypeId(*_): Word! { return try _.getVecTypeId(.Bi, Scalar.U32); }
    fn getVec2fTypeId(*_): Word! { return try _.getVecTypeId(.Bi, Scalar.F32); }
    fn getVec3uTypeId(*_): Word! { return try _.getVecTypeId(.Tri, Scalar.U32); }
    fn getVec4fTypeId(*_): Word! { return try _.getVecTypeId(.Quad, Scalar.F32); }
    fn getVec2BoolTypeId(*_): Word! { return try _.getVecTypeId(.Bi, Scalar.BOOL); }
    fn getVec3BoolTypeId(*_): Word! { return try _.getVecTypeId(.Tri, Scalar.BOOL); }

    /// Returns the SPIR-V type ID for `OpTypePointer <sc> <base_id>`.
    fn getPointerTypeId(*_, base_id: Word, sc: StorageClass): Word! {
        return try _.getLocalTypeId(.Pointer { base_id: base_id, class: sc });
    }

    /// Returns the SPIR-V pointer type ID for a Naga `Handle(Type)` in `sc`.
    fn getHandlePointerTypeId(*_, handle: Handle(Type), sc: StorageClass): Word! {
        const base_id = try _.getHandleTypeId(handle);
        return try _.getPointerTypeId(base_id, sc);
    }

    /// Returns the SPIR-V type ID for `OpTypeFunction <return_type_id> <param_ids...>`.
    fn getFunctionTypeId(*_, return_type_id: Word, param_ids: []const Word): Word! {
        if (existing := _.function_type_cache.get(return_type_id, param_ids)) { return existing; }
        const id = _.id_gen.next();
        try _.emitDecl(try Instruction.typeFunction(_.allocator, id, return_type_id, param_ids));
        try _.function_type_cache.put(_.allocator, return_type_id, param_ids, id);
        return id;
    }

    /// Returns the SPIR-V type ID for `OpTypeImage` described by `(dim, arrayed, img_class)`.
    fn getImageTypeId(*_, dim: ImageDimension, arrayed: bool, img_class: ImageClass): Word! {
        return try _.getLocalTypeId(.Image(LocalImageType{ dim: dim, arrayed: arrayed, class: img_class }));
    }

    /// Returns the SPIR-V type ID for `OpTypeSampler`.
    fn getSamplerTypeId(*_): Word! { return try _.getLocalTypeId(.Sampler); }

    /// Returns the SPIR-V type ID for `OpTypeSampledImage <image_type_id>`.
    fn getSampledImageTypeId(*_, image_type_id: Word): Word! { return try _.getLocalTypeId(.SampledImage(image_type_id)); }

    /// Returns the SPIR-V type ID for a fixed-size `OpTypeArray` with optional `ArrayStride`.
    fn getArrayTypeId(*_, elem_type_id: Word, length: u32, stride: u32?): Word! {
        return try _.getLocalTypeId(.Array { base_id: elem_type_id, length: length, stride: stride });
    }

    /// Returns the SPIR-V type ID for an `OpTypeRuntimeArray` with optional `ArrayStride`.
    fn getRuntimeArrayTypeId(*_, elem_type_id: Word, stride: u32?): Word! {
        return try _.getLocalTypeId(.RuntimeArray { base_id: elem_type_id, stride: stride });
    }

    /// Emits a new `OpTypeStruct` with `member_ids` and optional `Block` decoration.
    fn getStructTypeId(*_, member_ids: []const Word, is_block: bool): Word! {
        const id = _.id_gen.next();
        try _.emitDecl(try Instruction.typeStruct(_.allocator, id, member_ids));
        if (is_block) { try _.decorateBlockOnce(id); }
        return id;
    }

    /// Returns the SPIR-V pointer type ID for a `Function`-class `OpTypeRayQueryKHR`.
    fn getRayQueryPointerId(*_): Word! {
        const rq_id = try _.getLocalTypeId(.RayQuery);
        return try _.getPointerTypeId(rq_id, .Function);
    }

    /// Returns the SPIR-V pointer type ID for a `Function`-class `OpTypeHitObjectNV`.
    fn getHitObjectPointerId(*_): Word! {
        const ho_id = try _.getLocalTypeId(.HitObject);
        return try _.getPointerTypeId(ho_id, .Function);
    }

    /// Returns (or creates) the module-scope `HitAttributeKHR` variable used by `HitObject` ops.
    fn getHitObjectAttributeVar(*_): Word! {
        if (existing := _.hit_object_attribute_var) { return existing; }
        const vec2f_id = try _.getVec2fTypeId();
        const ptr_id = try _.getPointerTypeId(vec2f_id, .HitAttributeKHR);
        const var_id = _.id_gen.next();
        try _.emitDecl(try Instruction.variable(_.allocator, ptr_id, var_id, .HitAttributeKHR, null));
        if (_.options.flags.contains(WriterFlags.DEBUG)) { try _.writeDebugName(var_id, "_hit_object_attr"); }
        _.hit_object_attribute_var = var_id;
        return var_id;
    }

    /// Converts a `TypeResolution` into a `LookupType` (using `Handle` or `Local`).
    fn getExpressionLookupType(*_, tr: TypeResolution): LookupType! {
        let out: LookupType? = null;
        switch (tr) {
            .Handle(h) => { out = .Handle(h); },
            .Value(inner) => {
                if (local := try _.localTypeFromInner(inner)) {
                    out = .Local(local);
                }
            },
        }
        return out ?? error.InvalidType;
    }

    /// Resolves a `TypeResolution` to its SPIR-V type ID.
    fn getExpressionTypeId(*_, tr: TypeResolution): Word! {
        const lookup = try _.getExpressionLookupType(tr);
        return try _.getTypeId(lookup);
    }

    /// Maps a Naga `TypeInner` to a deduplicable `LocalType` if possible; returns `null`
    /// for nominal or arena-only types (`Struct`, `Array`, `BindingArray`).
    fn localTypeFromInner(*_, inner: TypeInner): LocalType?! {
        let result: LocalType? = null;
        switch (inner) {
            .Scalar(sc) => { result = .Numeric(.Scalar(sc)); },
            .Atomic(sc) => { result = .Numeric(.Scalar(sc)); },
            .Vector { size, scalar: sc } => { result = .Numeric(.Vector { size: size, scalar: sc }); },
            .Matrix { columns, rows, scalar: sc } => {
                result = .Numeric(.Matrix { columns: columns, rows: rows, scalar: sc });
            },
            .CooperativeMatrix { columns, rows, scalar: sc, role } => {
                result = .CooperativeMatrix { columns: columns, rows: rows, scalar: sc, role: role };
            },
            .Pointer { base, space } => {
                const base_id = try _.getHandleTypeId(base);
                const sc = mapStorageClass(space, _.options.lang_version);
                result = .Pointer { base_id: base_id, class: sc };
            },
            .ValuePointer { size, scalar: sc, space } => {
                const base_id = if (vs := size) try _.getVecTypeId(vs, sc) else try _.getScalarTypeId(sc);
                const storage_cls = mapStorageClass(space, _.options.lang_version);
                result = .Pointer { base_id: base_id, class: storage_cls };
            },
            .Image { dim, arrayed, class: img_class } => {
                result = .Image(LocalImageType{ dim: dim, arrayed: arrayed, class: img_class });
            },
            .Sampler => { result = .Sampler; },
            .AccelerationStructure => { result = .AccelerationStructure; },
            .RayQuery => { result = .RayQuery; },
            .HitObject => { result = .HitObject; },
            .Array | .Struct | .BindingArray => { result = null; },
        }
        return result;
    }

    /// Builds an `OpTypeInt`, `OpTypeFloat`, or `OpTypeBool` instruction for `sc`.
    fn makeScalar(*_, id: Word, sc: Scalar): Instruction! {
        try _.requestScalarCapabilities(sc);
        const bits: Word = sc.bitWidth();
        let inst = Instruction.typeBool(id);
        let invalid = false;
        switch (sc.kind) {
            .Sint => { inst = try Instruction.typeInt(_.allocator, id, bits, Word(1)); },
            .Uint => { inst = try Instruction.typeInt(_.allocator, id, bits, Word(0)); },
            .Float => { inst = try Instruction.typeFloat(_.allocator, id, bits); },
            .Bool => { inst = Instruction.typeBool(id); },
            .AbstractInt | .AbstractFloat => { invalid = true; },
        }
        if (invalid) { return error.InvalidType; }
        return inst;
    }

    /// Emits a numeric type declaration (`Scalar`, `Vector`, or `Matrix`) with `id`.
    fn writeNumericTypeDeclaration(*_, id: Word, numeric: NumericType): void! {
        switch (numeric) {
            .Scalar(sc) => { try _.emitDecl(try _.makeScalar(id, sc)); },
            .Vector { size, scalar: sc } => {
                const scalar_id = try _.getScalarTypeId(sc);
                try _.emitDecl(try Instruction.typeVector(_.allocator, id, scalar_id, Word(size.asU32())));
            },
            .Matrix { columns, rows, scalar: sc } => {
                try _.requireCapability(.Matrix);
                const col_type_id = try _.getVecTypeId(rows, sc);
                try _.emitDecl(try Instruction.typeMatrix(_.allocator, id, col_type_id, Word(columns.asU32())));
            },
        }
    }

    /// Emits `OpTypeCooperativeMatrixKHR` for a cooperative matrix descriptor.
    fn writeCooperativeTypeDeclaration(
        *_,
        id: Word,
        columns: CooperativeSize,
        rows: CooperativeSize,
        sc: Scalar,
        role: CooperativeRole,
    ): void! {
        const scalar_id = try _.getScalarTypeId(sc);
        const scope_id = try _.getIndexConstant(Scope.Subgroup.toWord());
        const rows_id = try _.getIndexConstant(Word(rows.asU32()));
        const cols_id = try _.getIndexConstant(Word(columns.asU32()));
        const use_id = try _.getIndexConstant(mapCooperativeRole(role).toWord());
        try _.emitDecl(try Instruction.typeCooperativeMatrix(_.allocator, id, scalar_id, scope_id, rows_id, cols_id, use_id));
    }

    /// Emits a `LocalType` declaration into `logical_layout.declarations`.
    fn writeTypeDeclarationLocal(*_, id: Word, local_ty: LocalType): void! {
        switch (local_ty) {
            .Void => { try _.emitDecl(Instruction.typeVoid(id)); },
            .Numeric(numeric) => { try _.writeNumericTypeDeclaration(id, numeric); },
            .Pointer { base_id, class: sc } => {
                try _.requestStorageClassCapabilities(sc);
                try _.emitDecl(try Instruction.typePointer(_.allocator, id, sc, base_id));
            },
            .Image(img) => {
                const sampled_scalar = switch (img.class) {
                    .Sampled { kind } => Scalar.new(kind, 4),
                    .Depth | .External => Scalar.F32,
                    .Storage { format } => format.scalar(),
                };
                const sampled_type_id = try _.getScalarTypeId(sampled_scalar);
                const depth: Word = if (img.class.isDepth()) Word(1) else Word(0);
                const arrayed: Word = if (img.arrayed) Word(1) else Word(0);
                const ms: Word = if (img.class.isMultisampled()) Word(1) else Word(0);
                let sampled_word: Word = Word(1);
                let fmt: ImageFormat = .Unknown;
                switch (img.class) {
                    .Storage { format } => {
                        sampled_word = Word(2);
                        fmt = mapImageFormat(format);
                    },
                    else => {},
                }
                try _.emitDecl(try Instruction.typeImage(
                    _.allocator, id, sampled_type_id, mapDim(img.dim), depth, arrayed, ms, sampled_word, fmt,
                ));
            },
            .Sampler => { try _.emitDecl(Instruction.typeSampler(id)); },
            .SampledImage(image_type_id) => { try _.emitDecl(try Instruction.typeSampledImage(_.allocator, id, image_type_id)); },
            .Array { base_id, length, stride } => {
                if (st := stride) {
                    const st_ops: [1]Word = [Word(st)];
                    try _.decorate(id, .ArrayStride, &st_ops);
                }
                const len_id = try _.getIndexConstant(Word(length));
                try _.emitDecl(try Instruction.typeArray(_.allocator, id, base_id, len_id));
            },
            .RuntimeArray { base_id, stride } => {
                if (st := stride) {
                    const st_ops: [1]Word = [Word(st)];
                    try _.decorate(id, .ArrayStride, &st_ops);
                }
                try _.emitDecl(try Instruction.typeRuntimeArray(_.allocator, id, base_id));
            },
            .AccelerationStructure => { try _.emitDecl(Instruction.typeAccelerationStructure(id)); },
            .RayQuery => { try _.emitDecl(Instruction.typeRayQuery(id)); },
            .HitObject => { try _.emitDecl(Instruction.typeHitObject(id)); },
            .CooperativeMatrix { columns, rows, scalar: sc, role } => {
                try _.writeCooperativeTypeDeclaration(id, columns, rows, sc, role);
            },
        }
    }

    /// Declares a Naga arena `Type` (if not already cached) and returns its SPIR-V type ID.
    /// Mirrors `naga::back::spv::Writer::write_type_declaration_arena`.
    fn writeTypeDeclarationArena(*_, ir_module: *const Module, handle: Handle(Type)): Word! {
        if (existing := _.type_cache.get(.Handle(handle))) { return existing; }

        const ty = ir_module.types.get(handle);
        try _.requestTypeCapabilities(ty.inner);

        // Ensure referenced child handles are declared before parent
        switch (ty.inner) {
            .Pointer { base } => { * = try _.writeTypeDeclarationArena(ir_module, base); },
            .Array { base } => { * = try _.writeTypeDeclarationArena(ir_module, base); },
            .BindingArray { base } => { * = try _.writeTypeDeclarationArena(ir_module, base); },
            .Struct { members } => {
                for (m of members) { * = try _.writeTypeDeclarationArena(ir_module, m.ty); }
            },
            else => {},
        }

        let id: Word = Word(0);
        if (local := try _.localTypeFromInner(ty.inner)) {
            id = try _.getLocalTypeId(local);
        } else {
            id = _.id_gen.next();
            let err_kind: u8 = 0; // 1 = OverrideNotResolved, 2 = InvalidType
            switch (ty.inner) {
                .Array { base, size, stride } => {
                    const stride_ops: [1]Word = [Word(stride)];
                    try _.decorate(id, .ArrayStride, &stride_ops);
                    const elem_id = try _.getHandleTypeId(base);
                    switch (size) {
                        .Constant(length) => {
                            const len_id = try _.getIndexConstant(Word(length));
                            try _.emitDecl(try Instruction.typeArray(_.allocator, id, elem_id, len_id));
                        },
                        .Dynamic => { try _.emitDecl(try Instruction.typeRuntimeArray(_.allocator, id, elem_id)); },
                        .Pending => { err_kind = 1; },
                    }
                },
                .BindingArray { base, size } => {
                    const elem_id = try _.getHandleTypeId(base);
                    switch (size) {
                        .Constant(length) => {
                            const len_id = try _.getIndexConstant(Word(length));
                            try _.emitDecl(try Instruction.typeArray(_.allocator, id, elem_id, len_id));
                        },
                        .Dynamic => { try _.emitDecl(try Instruction.typeRuntimeArray(_.allocator, id, elem_id)); },
                        .Pending => { err_kind = 1; },
                    }
                },
                .Struct { members } => {
                    let has_runtime_array = false;
                    let member_ids = std.ArrayListUnmanaged(Word).empty;
                    defer member_ids.deinit(_.allocator);

                    let idx: u32 = 0;
                    for (m of members) {
                        switch (ir_module.types.get(m.ty).inner) {
                            .Array { size } => { if (size.isDynamic()) { has_runtime_array = true; } },
                            else => {},
                        }
                        try _.writeStructMemberDecorations(id, idx, m, &ir_module.types);
                        try member_ids.append(_.allocator, try _.getHandleTypeId(m.ty));
                        idx += 1;
                    }
                    if (has_runtime_array) { try _.decorateBlockOnce(id); }
                    try _.emitDecl(try Instruction.typeStruct(_.allocator, id, member_ids.items));
                },
                else => { err_kind = 2; },
            }
            if (err_kind == 1) { return error.OverrideNotResolved; }
            if (err_kind == 2) { return error.InvalidType; }
        }

        try _.type_cache.put(_.allocator, .Handle(handle), id);
        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (ty_name := ty.name) { try _.writeDebugName(id, ty_name); }
        }
        return id;
    }

    /// Returns true if `handle` (or any nested member/element) contains a 2-row matrix
    /// that requires a std140-compatible uniform struct layout.
    fn needsStd140Compat(ir_module: *const Module, handle: Handle(Type)): bool {
        return switch (ir_module.types.get(handle).inner) {
            .Matrix { rows } => rows == .Bi,
            .Array { base } => _.needsStd140Compat(ir_module, base),
            .Struct { members } => blk: {
                for (m of members) {
                    if (_.needsStd140Compat(ir_module, m.ty)) { break :blk true; }
                }
                break :blk false;
            },
            else => false,
        };
    }

    /// Writes a std140 layout compatible type declaration for a `Uniform` buffer type when
    /// it contains 2-row matrices (`matCx2`). Returns the compat type ID or `null` if not needed.
    /// Mirrors `naga::back::spv::Writer::write_std140_compat_type_declaration`.
    fn writeStd140CompatTypeDeclaration(*_, ir_module: *const Module, handle: Handle(Type)): Word?! {
        if (existing := _.std140_cache.getTypeId(handle)) { return existing; }
        if (!_.needsStd140Compat(ir_module, handle)) { return null; }

        const ty = ir_module.types.get(handle);
        let result_id: Word? = null;
        let pending_err = false;

        switch (ty.inner) {
            .Matrix { columns, rows, scalar: sc } => {
                if (rows == .Bi) {
                    const col_vec_id = try _.getVecTypeId(.Bi, sc);
                    const col_count = columns.asU32();
                    const col_stride: u32 = u32(sc.width) * 2;
                    let member_ids = std.ArrayListUnmanaged(Word).empty;
                    defer member_ids.deinit(_.allocator);
                    let member_indices = std.ArrayListUnmanaged(u32).empty;

                    const struct_id = _.id_gen.next();
                    let c: u32 = 0;
                    while (c < col_count) {
                        const off_ops: [1]Word = [Word(c * col_stride)];
                        try _.memberDecorate(struct_id, Word(c), .Offset, &off_ops);
                        try member_ids.append(_.allocator, col_vec_id);
                        try member_indices.append(_.allocator, c);
                        c += 1;
                    }
                    try _.emitDecl(try Instruction.typeStruct(_.allocator, struct_id, member_ids.items));
                    try _.std140_cache.put(_.allocator, Std140TypeInfo{
                        orig_handle: handle, type_id: struct_id, member_indices: member_indices,
                    });
                    result_id = struct_id;
                }
            },
            .Array { base, size, stride } => {
                if (elem_compat_id := try _.writeStd140CompatTypeDeclaration(ir_module, base)) {
                    const arr_id = _.id_gen.next();
                    const stride_ops: [1]Word = [Word(stride)];
                    try _.decorate(arr_id, .ArrayStride, &stride_ops);
                    switch (size) {
                        .Constant(length) => {
                            const len_id = try _.getIndexConstant(Word(length));
                            try _.emitDecl(try Instruction.typeArray(_.allocator, arr_id, elem_compat_id, len_id));
                        },
                        .Dynamic => { try _.emitDecl(try Instruction.typeRuntimeArray(_.allocator, arr_id, elem_compat_id)); },
                        .Pending => { pending_err = true; },
                    }
                    if (!pending_err) {
                        try _.std140_cache.put(_.allocator, Std140TypeInfo{
                            orig_handle: handle, type_id: arr_id, member_indices: std.ArrayListUnmanaged(u32).empty,
                        });
                        result_id = arr_id;
                    }
                }
            },
            .Struct { members } => {
                const struct_id = _.id_gen.next();
                let member_ids = std.ArrayListUnmanaged(Word).empty;
                defer member_ids.deinit(_.allocator);
                let member_indices = std.ArrayListUnmanaged(u32).empty;

                let spv_idx: u32 = 0;
                for (m of members) {
                    try member_indices.append(_.allocator, spv_idx);
                    switch (ir_module.types.get(m.ty).inner) {
                        .Matrix { columns, rows, scalar: sc } => {
                            if (rows == .Bi) {
                                const col_vec_id = try _.getVecTypeId(.Bi, sc);
                                const col_count = columns.asU32();
                                const col_stride: u32 = u32(sc.width) * 2;
                                let c: u32 = 0;
                                while (c < col_count) {
                                    const off_ops: [1]Word = [Word(m.offset + c * col_stride)];
                                    try _.memberDecorate(struct_id, Word(spv_idx), .Offset, &off_ops);
                                    try member_ids.append(_.allocator, col_vec_id);
                                    spv_idx += 1;
                                    c += 1;
                                }
                            } else {
                                try _.writeStructMemberDecorations(struct_id, spv_idx, m, &ir_module.types);
                                try member_ids.append(_.allocator, try _.getHandleTypeId(m.ty));
                                spv_idx += 1;
                            }
                        },
                        else => {
                            if (compat_id := try _.writeStd140CompatTypeDeclaration(ir_module, m.ty)) {
                                const off_ops: [1]Word = [Word(m.offset)];
                                try _.memberDecorate(struct_id, Word(spv_idx), .Offset, &off_ops);
                                try member_ids.append(_.allocator, compat_id);
                            } else {
                                try _.writeStructMemberDecorations(struct_id, spv_idx, m, &ir_module.types);
                                try member_ids.append(_.allocator, try _.getHandleTypeId(m.ty));
                            }
                            spv_idx += 1;
                        },
                    }
                }
                try _.emitDecl(try Instruction.typeStruct(_.allocator, struct_id, member_ids.items));
                try _.std140_cache.put(_.allocator, Std140TypeInfo{
                    orig_handle: handle, type_id: struct_id, member_indices: member_indices,
                });
                result_id = struct_id;
            },
            else => {},
        }
        if (pending_err) { return error.OverrideNotResolved; }
        return result_id;
    }

    // ── Constant Lookup & Emission ───────────────────────────────────────────

    /// Deduplicated scalar constant convenience helpers.
    fn getIndexConstant(*_, index: Word): Word! { return try _.getConstantU32(index); }
    fn getConstantBool(*_, val: bool): Word! { return try _.getConstantScalar(.Bool(val)); }
    fn getConstantU32(*_, val: u32): Word! { return try _.getConstantScalar(.U32(val)); }
    fn getConstantI32(*_, val: i32): Word! { return try _.getConstantScalar(.I32(val)); }
    fn getConstantF32(*_, val: f32): Word! { return try _.getConstantScalar(.F32(val)); }
    fn getConstantF64(*_, val: f64): Word! { return try _.getConstantScalar(.F64(val)); }
    fn getConstantF16(*_, val: f16): Word! { return try _.getConstantScalar(.F16(val)); }
    fn getConstantU64(*_, val: u64): Word! { return try _.getConstantScalar(.U64(val)); }
    fn getConstantI64(*_, val: i64): Word! { return try _.getConstantScalar(.I64(val)); }

    /// Returns a deduplicated scalar constant for small integer `value` converted to `sc`.
    fn getConstantScalarWith(*_, value: u8, sc: Scalar): Word! {
        let lit: Literal? = null;
        switch (sc.kind) {
            .Bool => { lit = .Bool(value != 0); },
            .Uint => {
                if (sc.width == 2) { lit = .U16(u16(value)); }
                else if (sc.width == 4) { lit = .U32(u32(value)); }
                else if (sc.width == 8) { lit = .U64(u64(value)); }
            },
            .Sint => {
                if (sc.width == 2) { lit = .I16(i16(value)); }
                else if (sc.width == 4) { lit = .I32(i32(value)); }
                else if (sc.width == 8) { lit = .I64(i64(value)); }
            },
            .Float => {
                if (sc.width == 2) { lit = .F16(@floatFromInt(value)); }
                else if (sc.width == 4) { lit = .F32(@floatFromInt(value)); }
                else if (sc.width == 8) { lit = .F64(@floatFromInt(value)); }
            },
            .AbstractInt | .AbstractFloat => {},
        }
        const resolved = lit ?? return error.InvalidConstant;
        return try _.getConstantScalar(resolved);
    }

    /// Looks up or emits a deduplicated scalar constant (`OpConstant*`) for `lit`.
    /// Mirrors `naga::back::spv::Writer::get_constant_scalar`.
    fn getConstantScalar(*_, lit: Literal): Word! {
        // Dedicated cache for 16-bit integers (not in CachedConstant)
        let int16_match: Word? = null;
        switch (lit) {
            .U16(v) => {
                for (e of _.int16_consts.items) {
                    if (!e.is_signed && e.bits == v) { int16_match = e.id; break; }
                }
                if (int16_match == null) {
                    const id = _.id_gen.next();
                    try _.writeConstantScalar(id, lit, null);
                    try _.int16_consts.append(_.allocator, Int16ConstEntry{ is_signed: false, bits: v, id: id });
                    int16_match = id;
                }
            },
            .I16(v) => {
                const raw_bits: u16 = @bitCast(v);
                for (e of _.int16_consts.items) {
                    if (e.is_signed && e.bits == raw_bits) { int16_match = e.id; break; }
                }
                if (int16_match == null) {
                    const id = _.id_gen.next();
                    try _.writeConstantScalar(id, lit, null);
                    try _.int16_consts.append(_.allocator, Int16ConstEntry{ is_signed: true, bits: raw_bits, id: id });
                    int16_match = id;
                }
            },
            else => {},
        }
        if (found16 := int16_match) { return found16; }

        let cache_key: CachedConstant? = null;
        switch (lit) {
            .Bool(v) => { cache_key = .Bool(v); },
            .I32(v) => { cache_key = .I32(v); },
            .U32(v) => { cache_key = .U32(v); },
            .I64(v) => { cache_key = .I64(v); },
            .U64(v) => { cache_key = .U64(v); },
            .F16(v) => { const b: u16 = @bitCast(v); cache_key = .F16(b); },
            .F32(v) => { const b: u32 = @bitCast(v); cache_key = .F32(b); },
            .F64(v) => { const b: u64 = @bitCast(v); cache_key = .F64(b); },
            .U16 | .I16 | .AbstractInt | .AbstractFloat => {},
        }
        const key = cache_key ?? return error.InvalidConstant;
        if (existing := _.const_cache.get(key)) { return existing; }

        const id = _.id_gen.next();
        try _.writeConstantScalar(id, lit, null);
        try _.const_cache.put(_.allocator, key, id);
        return id;
    }

    /// Emits `OpConstantTrue`, `OpConstantFalse`, or `OpConstant` for `lit` with result `id`.
    fn writeConstantScalar(*_, id: Word, lit: Literal, debug_name: string?): void! {
        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (dname := debug_name) { try _.writeDebugName(id, dname); }
        }
        const type_id = try _.getScalarTypeId(lit.scalar());
        let invalid = false;
        switch (lit) {
            .Bool(v) => {
                try _.emitDecl(if (v) Instruction.constantTrue(type_id, id) else Instruction.constantFalse(type_id, id));
            },
            .U16(v) => { try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(v))); },
            .I16(v) => {
                const ext: i32 = i32(v);
                const bits: u32 = @bitCast(ext);
                try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(bits)));
            },
            .F16(v) => {
                const bits: u16 = @bitCast(v);
                try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(bits)));
            },
            .F32(v) => {
                const bits: u32 = @bitCast(v);
                try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(bits)));
            },
            .U32(v) => { try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(v))); },
            .I32(v) => {
                const bits: u32 = @bitCast(v);
                try _.emitDecl(try Instruction.constant32Bit(_.allocator, type_id, id, Word(bits)));
            },
            .F64(v) => {
                const bits: u64 = @bitCast(v);
                try _.emitDecl(try Instruction.constant64Bit(_.allocator, type_id, id, Word(bits & 0xFFFF_FFFF), Word(bits >> 32)));
            },
            .U64(v) => {
                try _.emitDecl(try Instruction.constant64Bit(_.allocator, type_id, id, Word(v & 0xFFFF_FFFF), Word(v >> 32)));
            },
            .I64(v) => {
                const bits: u64 = @bitCast(v);
                try _.emitDecl(try Instruction.constant64Bit(_.allocator, type_id, id, Word(bits & 0xFFFF_FFFF), Word(bits >> 32)));
            },
            .AbstractInt | .AbstractFloat => { invalid = true; },
        }
        if (invalid) { return error.InvalidConstant; }
    }

    /// Returns a deduplicated `OpConstantNull` ID for `type_id`.
    fn getConstantNull(*_, type_id: Word): Word! {
        if (existing := _.const_cache.get(.Null(type_id))) { return existing; }
        const id = try _.writeConstantNull(type_id);
        try _.const_cache.put(_.allocator, .Null(type_id), id);
        return id;
    }

    /// Emits `OpConstantNull` for `type_id` and returns its new SSA ID.
    fn writeConstantNull(*_, type_id: Word): Word! {
        const null_id = _.id_gen.next();
        try _.emitDecl(Instruction.constantNull(type_id, null_id));
        return null_id;
    }

    /// Returns a deduplicated `OpConstantComposite` ID for `(type_id, constituents)`.
    fn getConstantComposite(*_, type_id: Word, constituents: []const Word): Word! {
        if (existing := _.const_cache.getComposite(type_id, constituents)) { return existing; }
        const id = _.id_gen.next();
        try _.writeConstantComposite(id, type_id, constituents, null);
        try _.const_cache.putComposite(_.allocator, type_id, constituents, id);
        return id;
    }

    /// Emits `OpConstantComposite` with result `id` into `logical_layout.declarations`.
    fn writeConstantComposite(*_, id: Word, type_id: Word, constituents: []const Word, debug_name: string?): void! {
        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (dname := debug_name) { try _.writeDebugName(id, dname); }
        }
        try _.emitDecl(try Instruction.constantComposite(_.allocator, type_id, id, constituents));
    }

    /// Emits a deduplicated vector splat composite constant (`vec<size, T>(scalar_id, ...)`).
    fn getConstantSplat(*_, vec_type_id: Word, size: VectorSize, scalar_const_id: Word): Word! {
        const count = size.asUsize();
        const items: [4]Word = [scalar_const_id, scalar_const_id, scalar_const_id, scalar_const_id];
        return try _.getConstantComposite(vec_type_id, items[0..count]);
    }

    /// Returns the SPIR-V constant ID for a module `Handle(Constant)`.
    fn getConstantHandle(*_, ir_module: *const Module, handle: Handle(Constant)): Word! {
        const constant = ir_module.constants.get(handle);
        return try _.getExpressionConstant(ir_module, constant.init);
    }

    /// Returns the SPIR-V constant ID for a `Module.global_expressions` handle,
    /// evaluating and caching it if not yet emitted.
    fn getExpressionConstant(*_, ir_module: *const Module, expr_handle: Handle(Expression)): Word! {
        const idx = expr_handle.index();
        if (idx < _.constant_ids.items.len && _.constant_ids.items[idx] != 0) {
            return _.constant_ids.items[idx];
        }
        return try _.writeConstantExpr(expr_handle, ir_module, null);
    }

    /// Evaluates and emits a constant expression in `ir_module.global_expressions`,
    /// recording its SPIR-V ID in `constant_ids`.
    fn writeConstantExpr(
        *_,
        handle: Handle(Expression),
        ir_module: *const Module,
        mod_info: *const ModuleInfo?,
    ): Word! {
        const idx = handle.index();
        while (_.constant_ids.items.len <= idx) {
            try _.constant_ids.append(_.allocator, Word(0));
        }
        if (_.constant_ids.items[idx] != 0) { return _.constant_ids.items[idx]; }

        const expr = ir_module.global_expressions.get(handle);
        let id: Word = Word(0);
        let unresolved = false;
        switch (expr) {
            .Literal(lit) => { id = try _.getConstantScalar(lit); },
            .Constant(c_handle) => {
                const c = ir_module.constants.get(c_handle);
                id = try _.writeConstantExpr(c.init, ir_module, mod_info);
            },
            .ZeroValue(ty_handle) => {
                const type_id = try _.getOrWriteHandleTypeId(ir_module, ty_handle);
                id = try _.getConstantNull(type_id);
            },
            .Compose { ty: ty_handle, components } => {
                const type_id = try _.getOrWriteHandleTypeId(ir_module, ty_handle);
                let comp_ids = std.ArrayListUnmanaged(Word).empty;
                defer comp_ids.deinit(_.allocator);
                for (comp_h of components) {
                    try comp_ids.append(_.allocator, try _.writeConstantExpr(comp_h, ir_module, mod_info));
                }
                id = try _.getConstantComposite(type_id, comp_ids.items);
            },
            .Splat { size, value } => {
                const val_id = try _.writeConstantExpr(value, ir_module, mod_info);
                let vec_type_id: Word = Word(0);
                if (mi := mod_info) {
                    vec_type_id = try _.getExpressionTypeId(mi.getConstExpressionType(handle));
                } else {
                    const val_expr = ir_module.global_expressions.get(value);
                    const sc = switch (val_expr) {
                        .Literal(lit) => lit.scalar(),
                        .Constant(ch) => ir_module.types.get(ir_module.constants.get(ch).ty).inner.scalar() ?? Scalar.F32,
                        .ZeroValue(th) => ir_module.types.get(th).inner.scalar() ?? Scalar.F32,
                        else => Scalar.F32,
                    };
                    vec_type_id = try _.getVecTypeId(size, sc);
                }
                id = try _.getConstantSplat(vec_type_id, size, val_id);
            },
            .Override(ov_handle) => { id = try _.writeSpecConstant(ir_module, ov_handle); },
            else => { unresolved = true; },
        }
        if (unresolved) { return error.OverrideNotResolved; }

        _.constant_ids.items[idx] = id;
        return id;
    }

    /// Emits a specialization constant (`OpSpecConstant*`) for a Naga `Override`.
    fn writeSpecConstant(*_, ir_module: *const Module, ov_handle: Handle(Override)): Word! {
        const ov = ir_module.overrides.get(ov_handle);
        const type_id = try _.getOrWriteHandleTypeId(ir_module, ov.ty);
        const id = _.id_gen.next();

        if (spec_id := ov.id) {
            const ops: [1]Word = [Word(spec_id)];
            try _.decorate(id, .SpecId, &ops);
        }
        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (ov_name := ov.name) { try _.writeDebugName(id, ov_name); }
        }

        let default_lit: Literal? = null;
        if (init_h := ov.init) {
            switch (ir_module.global_expressions.get(init_h)) {
                .Literal(lit) => { default_lit = lit; },
                else => {},
            }
        }

        if (lit := default_lit) {
            switch (lit) {
                .Bool(v) => {
                    try _.emitDecl(if (v) Instruction.specConstantTrue(type_id, id) else Instruction.specConstantFalse(type_id, id));
                },
                else => {
                    const lw = LiteralWords.fromLiteral(lit);
                    try _.emitDecl(try Instruction.specConstant(_.allocator, type_id, id, lw.slice()));
                },
            }
        } else {
            const sc = ir_module.types.get(ov.ty).inner.scalar() ?? Scalar.U32;
            if (sc.kind == .Bool) {
                try _.emitDecl(Instruction.specConstantFalse(type_id, id));
            } else if (sc.width == 8) {
                const zeros: [2]Word = [Word(0), Word(0)];
                try _.emitDecl(try Instruction.specConstant(_.allocator, type_id, id, &zeros));
            } else {
                const zero: [1]Word = [Word(0)];
                try _.emitDecl(try Instruction.specConstant(_.allocator, type_id, id, &zero));
            }
        }
        return id;
    }

    // ── Decorations & Annotations ────────────────────────────────────────────

    /// Appends an `OpDecorate` instruction to `annotations`.
    fn decorate(*_, id: Word, decoration: Decoration, operands: []const Word): void! {
        try _.annotations.append(_.allocator, try Instruction.decorate(_.allocator, id, decoration, operands));
    }

    /// Appends an `OpMemberDecorate` instruction to `annotations`.
    fn memberDecorate(*_, struct_id: Word, member_idx: Word, decoration: Decoration, operands: []const Word): void! {
        try _.annotations.append(_.allocator, try Instruction.memberDecorate(_.allocator, struct_id, member_idx, decoration, operands));
    }

    /// Appends an `OpDecorateString` instruction to `annotations`.
    fn decorateString(*_, id: Word, decoration: Decoration, text: string): void! {
        try _.annotations.append(_.allocator, try Instruction.decorateString(_.allocator, id, decoration, text));
    }

    /// Emits `OpDecorate <id> Block` at most once per struct type ID.
    fn decorateBlockOnce(*_, struct_id: Word): void! {
        for (existing of _.block_decorated_types.items) {
            if (existing == struct_id) { return; }
        }
        try _.block_decorated_types.append(_.allocator, struct_id);
        const empty: [0]Word = [];
        try _.decorate(struct_id, .Block, &empty);
    }

    /// Decorates a non-uniform binding array access with `Decoration.NonUniform` and requests
    /// `Capability.ShaderNonUniform`.
    fn decorateNonUniformBindingArrayAccess(*_, id: Word): void! {
        try _.requireCapability(.ShaderNonUniform);
        const empty: [0]Word = [];
        try _.decorate(id, .NonUniform, &empty);
    }

    /// Resolves a Naga `ResourceBinding` through `options.binding_map` (or uses identity / fallback).
    fn resolveResourceBinding(*_, res_binding: ResourceBinding): BindingInfo! {
        if (mapped := _.options.binding_map.get(res_binding)) { return mapped; }
        if (_.options.binding_map.isEmpty() || _.options.fake_missing_bindings) {
            return BindingInfo{ descriptor_set: res_binding.group, binding: res_binding.binding, binding_array_size: null };
        }
        return error.MissingBinding;
    }

    /// Emits `DescriptorSet` and `Binding` decorations for a resource variable.
    fn writeResourceBindingDecorations(*_, id: Word, res_binding: ResourceBinding): BindingInfo! {
        const info = try _.resolveResourceBinding(res_binding);
        const ds_ops: [1]Word = [Word(info.descriptor_set)];
        const bind_ops: [1]Word = [Word(info.binding)];
        try _.decorate(id, .DescriptorSet, &ds_ops);
        try _.decorate(id, .Binding, &bind_ops);
        return info;
    }

    /// Emits `Coherent` and `Volatile` memory decorations for a global variable.
    fn writeMemoryDecorations(*_, id: Word, mem_decs: MemoryDecorations): void! {
        const empty: [0]Word = [];
        if (mem_decs.contains(MemoryDecorations.COHERENT)) { try _.decorate(id, .Coherent, &empty); }
        if (mem_decs.contains(MemoryDecorations.VOLATILE)) { try _.decorate(id, .Volatile, &empty); }
    }

    /// Emits `NonReadable` / `NonWritable` decorations from a `StorageAccess` mask.
    fn writeStorageAccessDecorations(*_, id: Word, access: StorageAccess): void! {
        const empty: [0]Word = [];
        if (!access.contains(StorageAccess.LOAD)) { try _.decorate(id, .NonReadable, &empty); }
        if (!access.contains(StorageAccess.STORE)) { try _.decorate(id, .NonWritable, &empty); }
    }

    /// Emits `OpDecorate <id> BuiltIn <bi>` and requests any required capabilities.
    fn writeBuiltInDecoration(*_, id: Word, bi: SpvBuiltIn, invariant: bool): void! {
        try _.requestBuiltInCapabilities(bi);
        const bi_ops: [1]Word = [bi.toWord()];
        try _.decorate(id, .BuiltIn, &bi_ops);
        if (invariant) {
            const empty: [0]Word = [];
            try _.decorate(id, .Invariant, &empty);
        }
    }

    /// Emits `OpDecorate <id> Location <loc>` and optional `Index <blend_src>`.
    fn writeLocationDecoration(*_, id: Word, location: u32, blend_src: u32?): void! {
        const loc_ops: [1]Word = [Word(location)];
        try _.decorate(id, .Location, &loc_ops);
        if (bs := blend_src) {
            const bs_ops: [1]Word = [Word(bs)];
            try _.decorate(id, .Index, &bs_ops);
        }
    }

    /// Emits interpolation (`Flat`, `NoPerspective`, `PerVertexKHR`) and sampling
    /// (`Centroid`, `Sample`) decorations respecting Vulkan VUID rules.
    fn writeInterpolationDecorations(
        *_,
        id: Word,
        stage: ShaderStage,
        sc: StorageClass,
        interp: Interpolation?,
        sampling: Sampling?,
        per_primitive: bool,
    ): void! {
        const empty: [0]Word = [];
        const skip_interp = (sc == .Input && stage == .Vertex) || (sc == .Output && stage == .Fragment);
        if (!skip_interp) {
            if (ip := interp) {
                if (dec_val := mapInterpolation(ip)) {
                    if (dec_val == .PerVertexKHR) { try _.requireCapability(.FragmentBarycentricKHR); }
                    try _.decorate(id, dec_val, &empty);
                }
            }
            if (samp := sampling) {
                if (dec_val := mapSampling(samp)) {
                    if (dec_val == .Sample) { try _.requireCapability(.SampleRateShading); }
                    try _.decorate(id, dec_val, &empty);
                }
            }
        }
        if (per_primitive && stage == .Fragment) {
            try _.decorate(id, .PerPrimitiveEXT, &empty);
        }
    }

    /// Maps a Naga `Binding` to a `BindingDecorations` bundle and requests capabilities.
    /// Mirrors `naga::back::spv::Writer::map_binding`.
    fn mapBinding(*_, stage: ShaderStage, sc: StorageClass, binding: Binding): BindingDecorations! {
        let result: BindingDecorations = .None;
        switch (binding) {
            .Location { location, interpolation, sampling, blend_src, per_primitive } => {
                let extras: [MAX_EXTRA_DECORATIONS]Decoration = [.RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision];
                let count: usize = 0;

                const no_interp = (sc == .Input && stage == .Vertex) || (sc == .Output && stage == .Fragment);
                if (!no_interp) {
                    if (ip := interpolation) {
                        if (dec_val := mapInterpolation(ip)) {
                            if (dec_val == .PerVertexKHR) { try _.requireCapability(.FragmentBarycentricKHR); }
                            if (count < MAX_EXTRA_DECORATIONS) { extras[count] = dec_val; count += 1; }
                        }
                    }
                    if (samp := sampling) {
                        if (dec_val := mapSampling(samp)) {
                            if (dec_val == .Sample) { try _.requireCapability(.SampleRateShading); }
                            if (count < MAX_EXTRA_DECORATIONS) { extras[count] = dec_val; count += 1; }
                        }
                    }
                }
                if (per_primitive && stage == .Fragment && count < MAX_EXTRA_DECORATIONS) {
                    extras[count] = .PerPrimitiveEXT;
                    count += 1;
                }
                result = BindingDecorations.makeLocation(location, extras[0..count], blend_src);
            },
            .BuiltIn(bi) => {
                if (bi != .HitBarycentrics) {
                    if (spv_bi := mapBuiltIn(bi, stage, sc == .Output)) {
                        try _.requestBuiltInCapabilities(spv_bi);
                        let extras: [MAX_EXTRA_DECORATIONS]Decoration = [.RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision];
                        let count: usize = 0;
                        switch (bi) {
                            .Position { invariant } => {
                                if (invariant) { extras[count] = .Invariant; count += 1; }
                            },
                            else => {},
                        }
                        result = BindingDecorations.makeBuiltIn(spv_bi, extras[0..count]);
                    }
                }
            },
        }
        return result;
    }

    /// Emits all `OpDecorate` instructions for a variable's `Binding` (built-in or location).
    fn writeBindingDecorations(*_, id: Word, stage: ShaderStage, sc: StorageClass, binding: Binding): void! {
        const mapped = try _.mapBinding(stage, sc, binding);
        try _.emitBindingDecorations(id, mapped);
    }

    /// Emits `OpDecorate` instructions from an already-mapped `BindingDecorations`.
    fn emitBindingDecorations(*_, id: Word, decs: BindingDecorations): void! {
        const empty: [0]Word = [];
        switch (decs) {
            .None => {},
            .BuiltIn { builtin, extras, extra_count } => {
                const bi_ops: [1]Word = [builtin.toWord()];
                try _.decorate(id, .BuiltIn, &bi_ops);
                let i: usize = 0;
                while (i < usize(extra_count)) { try _.decorate(id, extras[i], &empty); i += 1; }
            },
            .Location { location, extras, extra_count, blend_src } => {
                const loc_ops: [1]Word = [Word(location)];
                try _.decorate(id, .Location, &loc_ops);
                let i: usize = 0;
                while (i < usize(extra_count)) { try _.decorate(id, extras[i], &empty); i += 1; }
                if (bs := blend_src) {
                    const bs_ops: [1]Word = [Word(bs)];
                    try _.decorate(id, .Index, &bs_ops);
                }
            },
        }
    }

    /// Emits `OpMemberDecorate` instructions from a `BindingDecorations` on a struct member.
    fn writeBindingStructMember(*_, struct_id: Word, member_idx: Word, decs: BindingDecorations): void! {
        const empty: [0]Word = [];
        switch (decs) {
            .None => {},
            .BuiltIn { builtin, extras, extra_count } => {
                const bi_ops: [1]Word = [builtin.toWord()];
                try _.memberDecorate(struct_id, member_idx, .BuiltIn, &bi_ops);
                let i: usize = 0;
                while (i < usize(extra_count)) { try _.memberDecorate(struct_id, member_idx, extras[i], &empty); i += 1; }
            },
            .Location { location, extras, extra_count, blend_src } => {
                const loc_ops: [1]Word = [Word(location)];
                try _.memberDecorate(struct_id, member_idx, .Location, &loc_ops);
                let i: usize = 0;
                while (i < usize(extra_count)) { try _.memberDecorate(struct_id, member_idx, extras[i], &empty); i += 1; }
                if (bs := blend_src) {
                    const bs_ops: [1]Word = [Word(bs)];
                    try _.memberDecorate(struct_id, member_idx, .Index, &bs_ops);
                }
            },
        }
    }

    /// Emits `Offset`, optional `OpMemberName`, and matrix layout (`ColMajor`, `MatrixStride`)
    /// decorations for a struct member.
    /// Mirrors `naga::back::spv::Writer::decorate_struct_member`.
    fn writeStructMemberDecorations(
        *_,
        struct_id: Word,
        member_idx: u32,
        member: StructMember,
        types: *const UniqueArena(Type),
    ): void! {
        const off_ops: [1]Word = [Word(member.offset)];
        try _.memberDecorate(struct_id, Word(member_idx), .Offset, &off_ops);

        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (mname := member.name) { try _.writeDebugMemberName(struct_id, Word(member_idx), mname); }
        }

        let sub_inner = types.get(member.ty).inner;
        let scanning = true;
        while (scanning) {
            switch (sub_inner) {
                .Array { base } => { sub_inner = types.get(base).inner; },
                else => { scanning = false; },
            }
        }

        switch (sub_inner) {
            .Matrix { rows, scalar: sc } => {
                const empty: [0]Word = [];
                const stride_ops: [1]Word = [Word(matrixStrideBytes(rows, sc))];
                try _.memberDecorate(struct_id, Word(member_idx), .ColMajor, &empty);
                try _.memberDecorate(struct_id, Word(member_idx), .MatrixStride, &stride_ops);
            },
            else => {},
        }
    }

    // ── Debug Info ───────────────────────────────────────────────────────────

    /// Records an `OpName` debug instruction for `target_id`.
    fn writeDebugName(*_, target_id: Word, label: string): void! {
        try _.debugs.append(_.allocator, try Instruction.name(_.allocator, target_id, label));
    }

    /// Records an `OpMemberName` debug instruction for member `member_idx` of `struct_id`.
    fn writeDebugMemberName(*_, struct_id: Word, member_idx: Word, label: string): void! {
        try _.debugs.append(_.allocator, try Instruction.memberName(_.allocator, struct_id, member_idx, label));
    }

    /// Records a deduplicated `OpString` instruction in `debug_strings` and returns its ID.
    fn writeDebugString(*_, text: string): Word! {
        for (entry of _.debug_string_map.items) {
            if (std.mem.eql(u8, entry.text, text)) { return entry.id; }
        }
        const id = _.id_gen.next();
        try _.debug_strings.append(_.allocator, try Instruction.stringInst(_.allocator, id, text));
        try _.debug_string_map.append(_.allocator, DebugStringEntry{ text: text, id: id });
        return id;
    }

    /// Emits `OpLine` into a basic block when `source_file_id` is active.
    fn writeDebugLine(*_, block: *SpvBlock, line_num: u32, col_num: u32): void! {
        if (!_.options.flags.contains(WriterFlags.DEBUG)) { return; }
        if (fid := _.source_file_id) {
            try block.push(_.allocator, try Instruction.line(_.allocator, fid, Word(line_num), Word(col_num)));
        }
    }

    /// Emits `OpNoLine` into a basic block.
    fn writeDebugNoLine(*_, block: *SpvBlock): void! {
        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            try block.push(_.allocator, Instruction.noLine());
        }
    }

    /// Appends an `OpModuleProcessed` debug instruction.
    fn writeModuleProcessed(*_, process: string): void! {
        try _.debugs.append(_.allocator, try Instruction.moduleProcessed(_.allocator, process));
    }

    /// Emits `OpString`, `OpSource`, and chunked `OpSourceContinued` instructions for `info`.
    /// Returns the `OpString` ID for the source filename.
    fn writeSourceDebugInfo(*_, info: DebugInfo): Word! {
        const file_id = try _.writeDebugString(info.file_name);
        _.source_file_id = file_id;

        if (info.source_code.len <= MAX_SOURCE_CHUNK_BYTES) {
            try _.debugs.append(_.allocator, try Instruction.source(_.allocator, info.language, Word(0), file_id, info.source_code));
            return file_id;
        }

        const first_chunk = info.source_code[0..MAX_SOURCE_CHUNK_BYTES];
        try _.debugs.append(_.allocator, try Instruction.source(_.allocator, info.language, Word(0), file_id, first_chunk));

        let offset: usize = MAX_SOURCE_CHUNK_BYTES;
        while (offset < info.source_code.len) {
            const end = if (offset + MAX_SOURCE_CHUNK_BYTES < info.source_code.len) offset + MAX_SOURCE_CHUNK_BYTES else info.source_code.len;
            try _.debugs.append(_.allocator, try Instruction.sourceContinued(_.allocator, info.source_code[offset..end]));
            offset = end;
        }
        return file_id;
    }

    // ── Global Variables & Lookup Tables ─────────────────────────────────────

    /// Emits a module-scope `OpVariable` for `global_var`, including wrapper `Block` struct
    /// generation, resource binding/access/memory decorations, and private/workgroup null init.
    /// Mirrors `naga::back::spv::Writer::write_global_variable`.
    pub fn writeGlobalVariable(
        *_,
        ir_module: *const Module,
        handle: Handle(GlobalVariable),
        global_var: *const GlobalVariable,
    ): SpvGlobalVariable! {
        const id = _.id_gen.next();
        const sc = mapStorageClass(global_var.space, _.options.lang_version);
        try _.requestStorageClassCapabilities(sc);

        try _.writeMemoryDecorations(id, global_var.memory_decorations);

        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            if (gname := global_var.name) { try _.writeDebugName(id, gname); }
        }

        // Storage access decorations (NonReadable / NonWritable)
        let storage_access: StorageAccess? = null;
        switch (global_var.space) {
            .Storage { access } => { storage_access = access; },
            else => {
                switch (ir_module.types.get(global_var.ty).inner) {
                    .Image { class: img_class } => {
                        switch (img_class) {
                            .Storage { access } => { storage_access = access; },
                            else => {},
                        }
                    },
                    else => {},
                }
            },
        }
        if (sa := storage_access) { try _.writeStorageAccessDecorations(id, sa); }

        // Resource binding & optional remapped binding array size
        let substitute_array_type_id: Word? = null;
        if (res_binding := global_var.binding) {
            const bind_info = try _.writeResourceBindingDecorations(id, res_binding);
            if (remapped_size := bind_info.binding_array_size) {
                switch (ir_module.types.get(global_var.ty).inner) {
                    .BindingArray { base } => {
                        const base_id = try _.getOrWriteHandleTypeId(ir_module, base);
                        substitute_array_type_id = try _.getArrayTypeId(base_id, remapped_size, null);
                    },
                    else => {},
                }
            }
        }

        const inner_type_id = substitute_array_type_id ?? try _.getOrWriteHandleTypeId(ir_module, global_var.ty);
        const needs_wrap = globalNeedsWrapper(&ir_module.types, global_var.ty, global_var.space);

        let var_type_id = inner_type_id;
        let pointer_type_id: Word = Word(0);

        if (needs_wrap) {
            const wrapper_type_id = _.id_gen.next();
            try _.decorateBlockOnce(wrapper_type_id);

            const std140_id = if (global_var.space == .Uniform) _.std140_cache.getTypeId(global_var.ty) else null;
            if (compat_id := std140_id) {
                const off0: [1]Word = [Word(0)];
                try _.memberDecorate(wrapper_type_id, Word(0), .Offset, &off0);
                const member_arr: [1]Word = [compat_id];
                try _.emitDecl(try Instruction.typeStruct(_.allocator, wrapper_type_id, &member_arr));
            } else {
                const synth = StructMember{ name: null, ty: global_var.ty, binding: null, offset: 0 };
                try _.writeStructMemberDecorations(wrapper_type_id, 0, synth, &ir_module.types);
                const member_arr: [1]Word = [inner_type_id];
                try _.emitDecl(try Instruction.typeStruct(_.allocator, wrapper_type_id, &member_arr));
            }
            var_type_id = wrapper_type_id;
            pointer_type_id = try _.getPointerTypeId(wrapper_type_id, sc);
        } else {
            switch (global_var.space) {
                .Uniform | .Storage | .Immediate => {
                    switch (ir_module.types.get(global_var.ty).inner) {
                        .Struct => { try _.decorateBlockOnce(inner_type_id); },
                        .BindingArray { base } => {
                            const base_id = try _.getOrWriteHandleTypeId(ir_module, base);
                            switch (ir_module.types.get(base).inner) {
                                .Struct => { try _.decorateBlockOnce(base_id); },
                                else => {},
                            }
                        },
                        else => {},
                    }
                },
                else => {},
            }
            if (global_var.space == .Uniform) {
                if (compat_id := _.std140_cache.getTypeId(global_var.ty)) {
                    try _.decorateBlockOnce(compat_id);
                    var_type_id = compat_id;
                }
            }
            pointer_type_id = try _.getPointerTypeId(var_type_id, sc);
        }

        let init_word: Word? = null;
        if (init_h := global_var.init) {
            init_word = try _.getExpressionConstant(ir_module, init_h);
        }

        let needs_wg_init = false;
        switch (global_var.space) {
            .Private => {
                if (init_word == null) { init_word = try _.getConstantNull(inner_type_id); }
            },
            .WorkGroup => {
                switch (_.options.zero_initialize_workgroup_memory) {
                    .Native => { if (init_word == null) { init_word = try _.getConstantNull(inner_type_id); } },
                    .Polyfill => { needs_wg_init = true; },
                    .None => {},
                }
            },
            else => {},
        }

        try _.emitDecl(try Instruction.variable(_.allocator, pointer_type_id, id, sc, init_word));

        const gvar_info = SpvGlobalVariable{
            id: id,
            handle_id: Word(0),
            var_type_id: var_type_id,
            ptr_type_id: pointer_type_id,
            storage_class: sc,
            is_wrapped: needs_wrap,
            needs_workgroup_init: needs_wg_init,
            is_used: true,
        };
        try _.putGlobalVariable(handle, gvar_info);
        return gvar_info;
    }

    /// Inserts or updates a `SpvGlobalVariable` entry in the writer's lookup table.
    fn putGlobalVariable(*_, handle: Handle(GlobalVariable), info: SpvGlobalVariable): void! {
        for (*e of _.global_variables.items) {
            if (e.handle.eql(handle)) { e.info = info; return; }
        }
        try _.global_variables.append(_.allocator, GlobalVarLookupEntry{ handle: handle, info: info });
    }

    /// Looks up `SpvGlobalVariable` metadata by Naga `Handle(GlobalVariable)`.
    fn getGlobalVariable(handle: Handle(GlobalVariable)): SpvGlobalVariable? {
        for (e of _.global_variables.items) {
            if (e.handle.eql(handle)) { return e.info; }
        }
        return null;
    }

    /// Looks up the SPIR-V variable ID for a Naga `Handle(GlobalVariable)`.
    fn getGlobalVariableId(handle: Handle(GlobalVariable)): Word? {
        if (gv := _.getGlobalVariable(handle)) {
            if (gv.id != 0) { return gv.id; }
        }
        return null;
    }

    /// Looks up a previously emitted constant expression ID in `constant_ids`.
    fn getConstantExprId(handle: Handle(Expression)): Word? {
        const idx = handle.index();
        if (idx < _.constant_ids.items.len && _.constant_ids.items[idx] != 0) {
            return _.constant_ids.items[idx];
        }
        return null;
    }

    /// Registers a Naga `Handle(Function)` -> SPIR-V function ID mapping.
    fn registerFunctionId(*_, handle: Handle(Function), id: Word): void! {
        for (*e of _.lookup_function.items) {
            if (e.handle.eql(handle)) { e.id = id; return; }
        }
        try _.lookup_function.append(_.allocator, FunctionLookupEntry{ handle: handle, id: id });
    }

    /// Looks up the SPIR-V function ID for a Naga `Handle(Function)`.
    fn getFunctionId(handle: Handle(Function)): Word? {
        for (e of _.lookup_function.items) {
            if (e.handle.eql(handle)) { return e.id; }
        }
        return null;
    }

    /// Serializes a completed `SpvFunction` into `logical_layout.function_definitions`.
    fn pushFunction(*_, func: *const SpvFunction): void! {
        try func.toWords(_.allocator, &_.logical_layout.function_definitions);
    }

    /// Serializes a function declaration into `logical_layout.function_declarations`.
    fn pushFunctionDeclaration(*_, func: *const SpvFunction): void! {
        try func.toWords(_.allocator, &_.logical_layout.function_declarations);
    }

    // ── F16 I/O Polyfill Helpers ─────────────────────────────────────────────

    /// Returns true if `ty_inner` is an `f16` scalar or vector that needs f32 I/O polyfill.
    fn needsF16Polyfill(ty_inner: TypeInner): bool {
        if (_.f16_polyfill.use_native_io_16) { return false; }
        return switch (ty_inner) {
            .Scalar(sc) => _.f16_polyfill.needsPolyfill(sc),
            .Vector { scalar: sc } => _.f16_polyfill.needsPolyfill(sc),
            else => false,
        };
    }

    /// Returns the f32 counterpart type ID for an f16 scalar or vector `TypeInner`.
    fn getF16PolyfillF32TypeId(*_, ty_inner: TypeInner): Word! {
        return switch (ty_inner) {
            .Scalar => try _.getF32TypeId(),
            .Vector { size } => try _.getVecTypeId(size, Scalar.F32),
            else => error.InvalidType,
        };
    }

    /// Loads an I/O varying variable, inserting `OpFConvert` from f32 to f16 if polyfilled.
    fn loadIoWithF16Polyfill(*_, block: *SpvBlock, var_id: Word, target_type_id: Word, ty_inner: TypeInner): Word! {
        if (_.needsF16Polyfill(ty_inner)) {
            const f32_ty = try _.getF16PolyfillF32TypeId(ty_inner);
            const raw_id = _.id_gen.next();
            try block.push(_.allocator, try Instruction.load(_.allocator, f32_ty, raw_id, var_id, null));
            return try F16Polyfill.emitF32ToF16(_.allocator, &_.id_gen, block, target_type_id, raw_id);
        }
        const loaded_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.load(_.allocator, target_type_id, loaded_id, var_id, null));
        return loaded_id;
    }

    /// Stores a value into an I/O varying variable, inserting `OpFConvert` from f16 to f32 if polyfilled.
    fn storeIoWithF16Polyfill(*_, block: *SpvBlock, var_id: Word, value_id: Word, ty_inner: TypeInner): void! {
        let store_val = value_id;
        if (_.needsF16Polyfill(ty_inner)) {
            const f32_ty = try _.getF16PolyfillF32TypeId(ty_inner);
            store_val = try F16Polyfill.emitF16ToF32(_.allocator, &_.id_gen, block, f32_ty, value_id);
        }
        try block.push(_.allocator, try Instruction.store(_.allocator, var_id, store_val, null));
    }

    // ── Entry Points, Varyings, Execution Modes & Wrappers ───────────────────

    /// Declares a single varying `OpVariable` (`Input`, `Output`, or `HitAttributeKHR`)
    /// with its binding decorations and optional debug name.
    fn writeVarying(
        *_,
        ir_module: *const Module,
        stage: ShaderStage,
        base_sc: StorageClass,
        debug_name: string?,
        ty_handle: Handle(Type),
        binding: Binding,
    ): VaryingVar! {
        const sc: StorageClass = switch (binding) {
            .BuiltIn(bi) => if (bi == .HitBarycentrics) .HitAttributeKHR else base_sc,
            else => base_sc,
        };
        try _.requestStorageClassCapabilities(sc);

        const id = _.id_gen.next();
        const ty_inner = ir_module.types.get(ty_handle).inner;
        const orig_type_id = try _.getOrWriteHandleTypeId(ir_module, ty_handle);

        let ptr_type_id: Word = Word(0);
        if (_.needsF16Polyfill(ty_inner)) {
            const f32_type_id = try _.getF16PolyfillF32TypeId(ty_inner);
            ptr_type_id = try _.getPointerTypeId(f32_type_id, sc);
            try _.f16_polyfill.registerVar(_.allocator, id, f32_type_id, orig_type_id);
        } else {
            ptr_type_id = try _.getPointerTypeId(orig_type_id, sc);
        }

        try _.emitDecl(try Instruction.variable(_.allocator, ptr_type_id, id, sc, null));

        if (_.options.flags.contains(WriterFlags.DEBUG) || _.options.flags.contains(WriterFlags.LABEL_VARYINGS)) {
            if (dname := debug_name) { try _.writeDebugName(id, dname); }
        }
        try _.writeBindingDecorations(id, stage, sc, binding);

        return VaryingVar{
            id: id,
            type_id: orig_type_id,
            ptr_type_id: ptr_type_id,
            binding: binding,
            storage_class: sc,
            name: debug_name,
            member_index: null,
        };
    }

    /// Records special built-in output variable IDs (`Position`, `PointSize`, `FragDepth`) in `ctx`.
    static fn trackOutputBuiltIn(ctx: *EntryPointContext, binding: Binding, var_id: Word) {
        switch (binding) {
            .BuiltIn(bi) => {
                switch (bi) {
                    .Position => { ctx.position_output_id = var_id; },
                    .PointSize => { ctx.point_size_output_id = var_id; },
                    .FragDepth => { ctx.frag_depth_output_id = var_id; },
                    else => {},
                }
            },
            else => {},
        }
    }

    /// Declares all input and output varying variables for `entry_point`, populates
    /// `EntryPointContext` (including SPIR-V 1.4+ global variable interface IDs, forced
    /// `PointSize` output, and ray-tracing `HitObjectAttribute` if active).
    pub fn writeEntryPointInterface(
        *_,
        ir_module: *const Module,
        entry_point: *const EntryPoint,
        ep_info: *const FunctionInfo?,
    ): EntryPointContext! {
        let ctx = EntryPointContext.init();
        const stage = entry_point.stage;

        // 1. Input arguments
        for (arg of entry_point.function.arguments.items) {
            if (binding := arg.binding) {
                const vvar = try _.writeVarying(ir_module, stage, .Input, arg.name, arg.ty, binding);
                try ctx.inputs.append(_.allocator, vvar);
                try ctx.addInterfaceId(_.allocator, vvar.id);
            } else {
                switch (ir_module.types.get(arg.ty).inner) {
                    .Struct { members } => {
                        let midx: u32 = 0;
                        for (m of members) {
                            if (mb := m.binding) {
                                let vvar = try _.writeVarying(ir_module, stage, .Input, m.name, m.ty, mb);
                                vvar.member_index = midx;
                                try ctx.inputs.append(_.allocator, vvar);
                                try ctx.addInterfaceId(_.allocator, vvar.id);
                            }
                            midx += 1;
                        }
                    },
                    else => {},
                }
            }
        }

        // 2. Output result
        if (res := entry_point.function.result) {
            if (binding := res.binding) {
                const vvar = try _.writeVarying(ir_module, stage, .Output, "ep_output", res.ty, binding);
                try ctx.outputs.append(_.allocator, vvar);
                try ctx.addInterfaceId(_.allocator, vvar.id);
                SpvWriter.trackOutputBuiltIn(&ctx, binding, vvar.id);
            } else {
                switch (ir_module.types.get(res.ty).inner) {
                    .Struct { members } => {
                        let midx: u32 = 0;
                        for (m of members) {
                            if (mb := m.binding) {
                                let vvar = try _.writeVarying(ir_module, stage, .Output, m.name, m.ty, mb);
                                vvar.member_index = midx;
                                try ctx.outputs.append(_.allocator, vvar);
                                try ctx.addInterfaceId(_.allocator, vvar.id);
                                SpvWriter.trackOutputBuiltIn(&ctx, mb, vvar.id);
                            }
                            midx += 1;
                        }
                    },
                    else => {},
                }
            }
        }

        // 3. Synthesize PointSize output in Vertex shader when requested and absent
        if (stage == .Vertex && _.options.flags.contains(WriterFlags.FORCE_POINT_SIZE) && ctx.point_size_output_id == null) {
            const f32_id = try _.getF32TypeId();
            const ptr_id = try _.getPointerTypeId(f32_id, .Output);
            const ps_id = _.id_gen.next();
            try _.emitDecl(try Instruction.variable(_.allocator, ptr_id, ps_id, .Output, null));
            try _.writeBuiltInDecoration(ps_id, .PointSize, false);
            if (_.options.flags.contains(WriterFlags.DEBUG) || _.options.flags.contains(WriterFlags.LABEL_VARYINGS)) {
                try _.writeDebugName(ps_id, "_point_size");
            }
            ctx.point_size_output_id = ps_id;
            try ctx.addInterfaceId(_.allocator, ps_id);
        }

        // 4. Task payload / Mesh output variable references
        if (tp_h := entry_point.task_payload) {
            if (tp_id := _.getGlobalVariableId(tp_h)) {
                ctx.task_payload_id = tp_id;
                try ctx.addInterfaceId(_.allocator, tp_id);
            }
        }
        if (minfo := entry_point.mesh_info) {
            if (mv_id := _.getGlobalVariableId(minfo.output_variable)) {
                ctx.mesh_output_var_id = mv_id;
                try ctx.addInterfaceId(_.allocator, mv_id);
            }
        }

        // 5. SPIR-V 1.4+ requires all statically referenced module-scope variables in OpEntryPoint interface
        if (_.options.lang_version.atLeast(1, 4)) {
            for (g_entry of _.global_variables.items) {
                if (g_entry.info.id == 0) { continue; }
                let include_global = g_entry.info.is_used;
                if (fi := ep_info) { include_global = !fi.getGlobalUse(g_entry.handle).isEmpty(); }
                if (include_global && g_entry.info.storage_class.isInterfaceClass(_.options.lang_version)) {
                    try ctx.addInterfaceId(_.allocator, g_entry.info.id);
                }
            }
        }

        // 6. Ray-tracing HitObjectAttribute variable (allowed in RayGen / ClosestHit / Miss)
        if (stage == .RayGeneration || stage == .ClosestHit || stage == .Miss) {
            if (ho_attr := _.hit_object_attribute_var) {
                try ctx.addInterfaceId(_.allocator, ho_attr);
            }
        }

        return ctx;
    }

    /// Emits `OpEntryPoint` into `logical_layout.entry_points`.
    pub fn writeEntryPointHeader(
        *_,
        exec_model: ExecutionModel,
        function_id: Word,
        ep_name: string,
        interface_ids: []const Word,
    ): void! {
        let inst = try Instruction.entryPoint(_.allocator, exec_model, function_id, ep_name, interface_ids);
        defer inst.deinit(_.allocator);
        try inst.toWords(_.allocator, &_.logical_layout.entry_points);
    }

    /// Emits a single `OpExecutionMode` instruction into `logical_layout.execution_modes`.
    fn writeSingleExecutionMode(*_, function_id: Word, mode: ExecutionMode, args: []const Word): void! {
        let inst = try Instruction.executionMode(_.allocator, function_id, mode, args);
        defer inst.deinit(_.allocator);
        try inst.toWords(_.allocator, &_.logical_layout.execution_modes);
    }

    /// Emits all `OpExecutionMode` instructions for `entry_point` into `logical_layout.execution_modes`.
    pub fn writeExecutionModes(
        *_,
        ir_module: *const Module,
        entry_point: *const EntryPoint,
        function_id: Word,
    ): ExecutionModel! {
        const empty: [0]Word = [];
        let exec_model: ExecutionModel = .Vertex;
        let mesh_err = false;

        switch (entry_point.stage) {
            .Vertex => { exec_model = .Vertex; },
            .Fragment => {
                exec_model = .Fragment;
                try _.writeSingleExecutionMode(function_id, .OriginUpperLeft, &empty);
                if (edt := entry_point.early_depth_test) {
                    switch (edt) {
                        .Force => { try _.writeSingleExecutionMode(function_id, .EarlyFragmentTests, &empty); },
                        .Allow { conservative } => {
                            const depth_mode: ExecutionMode = switch (conservative) {
                                .GreaterEqual => .DepthGreater,
                                .LessEqual => .DepthLess,
                                .Unchanged => .DepthUnchanged,
                            };
                            try _.writeSingleExecutionMode(function_id, depth_mode, &empty);
                        },
                    }
                }
                if (res := entry_point.function.result) {
                    if (bindingContainsBuiltIn(&ir_module.types, res.binding, res.ty, .FragDepth)) {
                        try _.writeSingleExecutionMode(function_id, .DepthReplacing, &empty);
                    }
                }
            },
            .Compute => {
                exec_model = .GLCompute;
                const wg: [3]Word = [Word(entry_point.workgroup_size[0]), Word(entry_point.workgroup_size[1]), Word(entry_point.workgroup_size[2])];
                try _.writeSingleExecutionMode(function_id, .LocalSize, &wg);
            },
            .Task => {
                exec_model = .TaskEXT;
                try _.requireCapability(.MeshShadingEXT);
                const wg: [3]Word = [Word(entry_point.workgroup_size[0]), Word(entry_point.workgroup_size[1]), Word(entry_point.workgroup_size[2])];
                try _.writeSingleExecutionMode(function_id, .LocalSize, &wg);
            },
            .Mesh => {
                exec_model = .MeshEXT;
                try _.requireCapability(.MeshShadingEXT);
                const wg: [3]Word = [Word(entry_point.workgroup_size[0]), Word(entry_point.workgroup_size[1]), Word(entry_point.workgroup_size[2])];
                try _.writeSingleExecutionMode(function_id, .LocalSize, &wg);
                if (minfo := entry_point.mesh_info) {
                    const topo_mode: ExecutionMode = switch (minfo.topology) {
                        .Points => .OutputPoints,
                        .Lines => .OutputLinesEXT,
                        .Triangles => .OutputTrianglesEXT,
                    };
                    try _.writeSingleExecutionMode(function_id, topo_mode, &empty);
                    const max_v: [1]Word = [Word(minfo.max_vertices)];
                    try _.writeSingleExecutionMode(function_id, .OutputVertices, &max_v);
                    const max_p: [1]Word = [Word(minfo.max_primitives)];
                    try _.writeSingleExecutionMode(function_id, .OutputPrimitivesEXT, &max_p);
                } else {
                    mesh_err = true;
                }
            },
            .RayGeneration => { exec_model = .RayGenerationKHR; try _.requireCapability(.RayTracingKHR); },
            .AnyHit => { exec_model = .AnyHitKHR; try _.requireCapability(.RayTracingKHR); },
            .ClosestHit => { exec_model = .ClosestHitKHR; try _.requireCapability(.RayTracingKHR); },
            .Miss => { exec_model = .MissKHR; try _.requireCapability(.RayTracingKHR); },
        }
        if (mesh_err) { return error.InvalidMeshShader; }
        return exec_model;
    }

    /// Emits a complete SPIR-V entry point wrapper function that handles workgroup zero-init,
    /// loads input varyings, calls `inner_func_id` (if provided), stores output varyings
    /// (with coordinate space adjustment, forced `PointSize`, and `FragDepth` clamping),
    /// and emits `OpExecutionMode` + `OpEntryPoint`.
    pub fn writeEntryPointWrapper(
        *_,
        ir_module: *const Module,
        entry_point: *const EntryPoint,
        ep_info: *const FunctionInfo?,
        inner_func_id: Word?,
    ): EntryPointEmitResult! {
        let ctx = try _.writeEntryPointInterface(ir_module, entry_point, ep_info);
        defer ctx.deinit(_.allocator);

        const void_id = try _.getVoidTypeId();
        const empty_params: [0]Word = [];
        const fn_type_id = try _.getFunctionTypeId(void_id, &empty_params);
        const wrapper_fn_id = _.id_gen.next();

        if (_.options.flags.contains(WriterFlags.DEBUG)) {
            try _.writeDebugName(wrapper_fn_id, entry_point.name);
        }

        let spv_fn = SpvFunction.init();
        defer spv_fn.deinit(_.allocator);
        spv_fn.signature = try Instruction.function(_.allocator, void_id, wrapper_fn_id, FunctionControl.NONE, fn_type_id);

        let entry_block = SpvBlock.init(_.id_gen.next());

        // 1. Optional workgroup zero-initialization polyfill for Compute / Task / Mesh
        if ((entry_point.stage == .Compute || entry_point.stage == .Task || entry_point.stage == .Mesh) &&
            _.options.zero_initialize_workgroup_memory == .Polyfill)
        {
            try _.emitWorkgroupZeroInit(&entry_block, ep_info);
        }

        // 2. Load input varyings and assemble inner call arguments
        let call_args = std.ArrayListUnmanaged(Word).empty;
        defer call_args.deinit(_.allocator);

        let input_cursor: usize = 0;
        for (arg of entry_point.function.arguments.items) {
            if (arg.binding != null) {
                if (input_cursor < ctx.inputs.items.len) {
                    const vvar = ctx.inputs.items[input_cursor];
                    input_cursor += 1;
                    const val_id = try _.loadIoWithF16Polyfill(&entry_block, vvar.id, vvar.type_id, ir_module.types.get(arg.ty).inner);
                    try call_args.append(_.allocator, val_id);
                }
            } else {
                switch (ir_module.types.get(arg.ty).inner) {
                    .Struct { members } => {
                        let member_vals = std.ArrayListUnmanaged(Word).empty;
                        defer member_vals.deinit(_.allocator);
                        for (m of members) {
                            if (m.binding != null && input_cursor < ctx.inputs.items.len) {
                                const vvar = ctx.inputs.items[input_cursor];
                                input_cursor += 1;
                                const m_val = try _.loadIoWithF16Polyfill(&entry_block, vvar.id, vvar.type_id, ir_module.types.get(m.ty).inner);
                                try member_vals.append(_.allocator, m_val);
                            } else {
                                const m_ty_id = try _.getOrWriteHandleTypeId(ir_module, m.ty);
                                try member_vals.append(_.allocator, try _.getConstantNull(m_ty_id));
                            }
                        }
                        const struct_ty_id = try _.getOrWriteHandleTypeId(ir_module, arg.ty);
                        const composed_id = _.id_gen.next();
                        try entry_block.push(_.allocator, try Instruction.compositeConstruct(_.allocator, struct_ty_id, composed_id, member_vals.items));
                        try call_args.append(_.allocator, composed_id);
                    },
                    else => {},
                }
            }
        }

        // 3. Call inner function (if provided) and store outputs
        let call_result_id: Word? = null;
        if (target_id := inner_func_id) {
            if (res := entry_point.function.result) {
                const res_ty_id = try _.getOrWriteHandleTypeId(ir_module, res.ty);
                const ret_id = _.id_gen.next();
                try entry_block.push(_.allocator, try Instruction.functionCall(_.allocator, res_ty_id, ret_id, target_id, call_args.items));
                call_result_id = ret_id;
            } else {
                const call_id = _.id_gen.next();
                try entry_block.push(_.allocator, try Instruction.functionCall(_.allocator, void_id, call_id, target_id, call_args.items));
            }
        }

        // 4. Store outputs into output varyings
        if (res := entry_point.function.result) {
            if (ret_val := call_result_id) {
                if (res.binding != null) {
                    if (ctx.outputs.items.len > 0) {
                        const out_v = ctx.outputs.items[0];
                        try _.storeEntryPointOutput(&entry_block, entry_point.stage, out_v, ret_val, ir_module.types.get(res.ty).inner);
                    }
                } else {
                    switch (ir_module.types.get(res.ty).inner) {
                        .Struct { members } => {
                            for (out_v of ctx.outputs.items) {
                                if (midx := out_v.member_index) {
                                    const extract_id = _.id_gen.next();
                                    const idx_arr: [1]Word = [Word(midx)];
                                    try entry_block.push(_.allocator, try Instruction.compositeExtract(_.allocator, out_v.type_id, extract_id, ret_val, &idx_arr));
                                    try _.storeEntryPointOutput(&entry_block, entry_point.stage, out_v, extract_id, ir_module.types.get(members[usize(midx)].ty).inner);
                                }
                            }
                        },
                        else => {},
                    }
                }
            }
        }

        // 5. Force PointSize = 1.0 when synthesized
        if (entry_point.stage == .Vertex && _.options.flags.contains(WriterFlags.FORCE_POINT_SIZE)) {
            if (ps_id := ctx.point_size_output_id) {
                let has_explicit_ps = false;
                for (out_v of ctx.outputs.items) {
                    if (out_v.id == ps_id) { has_explicit_ps = true; }
                }
                if (!has_explicit_ps) { try _.emitForcePointSize(&entry_block, ps_id); }
            }
        }

        try spv_fn.consume(_.allocator, &entry_block, Instruction.returnVoid());
        try _.pushFunction(&spv_fn);

        const exec_model = try _.writeExecutionModes(ir_module, entry_point, wrapper_fn_id);
        try _.writeEntryPointHeader(exec_model, wrapper_fn_id, entry_point.name, ctx.interface_ids.items);

        return EntryPointEmitResult{ function_id: wrapper_fn_id, exec_model: exec_model };
    }

    /// Stores a single entry-point output varying, applying `ADJUST_COORDINATE_SPACE`
    /// on vertex `Position` and `CLAMP_FRAG_DEPTH` on fragment `FragDepth`.
    fn storeEntryPointOutput(
        *_,
        block: *SpvBlock,
        stage: ShaderStage,
        out_var: VaryingVar,
        val_id: Word,
        ty_inner: TypeInner,
    ): void! {
        let final_val = val_id;
        switch (out_var.binding) {
            .BuiltIn(bi) => {
                switch (bi) {
                    .Position => {
                        if (stage == .Vertex && _.options.flags.contains(WriterFlags.ADJUST_COORDINATE_SPACE)) {
                            final_val = try _.emitCoordinateSpaceAdjustment(block, val_id);
                        }
                    },
                    .FragDepth => {
                        if (stage == .Fragment && _.options.flags.contains(WriterFlags.CLAMP_FRAG_DEPTH)) {
                            final_val = try _.emitClampFragDepth(block, val_id);
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        try _.storeIoWithF16Polyfill(block, out_var.id, final_val, ty_inner);
    }

    /// Adjusts vertex output `Position` from Naga's Y-up, Z in `[-w, w]` space to
    /// Vulkan's Y-down, Z in `[0, w]` space: `(x, -y, (z + w) * 0.5, w)`.
    fn emitCoordinateSpaceAdjustment(*_, block: *SpvBlock, pos_id: Word): Word! {
        const f32_id = try _.getF32TypeId();
        const vec4f_id = try _.getVec4fTypeId();
        const half_id = try _.getConstantF32(0.5);

        const idx0: [1]Word = [Word(0)];
        const idx1: [1]Word = [Word(1)];
        const idx2: [1]Word = [Word(2)];
        const idx3: [1]Word = [Word(3)];

        const x_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.compositeExtract(_.allocator, f32_id, x_id, pos_id, &idx0));
        const y_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.compositeExtract(_.allocator, f32_id, y_id, pos_id, &idx1));
        const z_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.compositeExtract(_.allocator, f32_id, z_id, pos_id, &idx2));
        const w_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.compositeExtract(_.allocator, f32_id, w_id, pos_id, &idx3));

        const neg_y_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.unary(_.allocator, .FNegate, f32_id, neg_y_id, y_id));
        const z_plus_w = _.id_gen.next();
        try block.push(_.allocator, try Instruction.binary(_.allocator, .FAdd, f32_id, z_plus_w, z_id, w_id));
        const adj_z = _.id_gen.next();
        try block.push(_.allocator, try Instruction.binary(_.allocator, .FMul, f32_id, adj_z, z_plus_w, half_id));

        const parts: [4]Word = [x_id, neg_y_id, adj_z, w_id];
        const out_id = _.id_gen.next();
        try block.push(_.allocator, try Instruction.compositeConstruct(_.allocator, vec4f_id, out_id, &parts));
        return out_id;
    }

    /// Writes constant `1.0f` to the synthesized `PointSize` output variable.
    fn emitForcePointSize(*_, block: *SpvBlock, point_size_var_id: Word): void! {
        const one_id = try _.getConstantF32(1.0);
        try block.push(_.allocator, try Instruction.store(_.allocator, point_size_var_id, one_id, null));
    }

    /// Clamps fragment depth output to `[0.0, 1.0]` using `GLSL.std.450 FClamp`.
    fn emitClampFragDepth(*_, block: *SpvBlock, depth_id: Word): Word! {
        const f32_id = try _.getF32TypeId();
        const zero_id = try _.getConstantF32(0.0);
        const one_id = try _.getConstantF32(1.0);
        const clamped_id = _.id_gen.next();
        const args: [3]Word = [depth_id, zero_id, one_id];
        try block.push(_.allocator, try Instruction.extInstGlsl(_.allocator, _.glsl_ext_id, .FClamp, f32_id, clamped_id, &args));
        return clamped_id;
    }

    /// Emits `OpStore` with `OpConstantNull` for all workgroup variables needing polyfill
    /// zero-initialization, followed by a workgroup `OpControlBarrier`.
    fn emitWorkgroupZeroInit(*_, block: *SpvBlock, ep_info: *const FunctionInfo?): void! {
        let emitted_any = false;
        for (g_entry of _.global_variables.items) {
            if (!g_entry.info.needs_workgroup_init || g_entry.info.id == 0) { continue; }
            if (fi := ep_info) {
                if (fi.getGlobalUse(g_entry.handle).isEmpty()) { continue; }
            }
            const null_id = try _.getConstantNull(g_entry.info.var_type_id);
            try block.push(_.allocator, try Instruction.store(_.allocator, g_entry.info.id, null_id, null));
            emitted_any = true;
        }
        if (emitted_any) { try _.writeControlBarrier(Barrier.WORK_GROUP, block); }
    }

    /// Emits `OpControlBarrier` for the given Naga `Barrier` flags.
    fn writeControlBarrier(*_, barrier: Barrier, block: *SpvBlock): void! {
        const scope = mapBarrierToScope(barrier);
        const mem_sem = mapBarrierToMemorySemantics(barrier);
        const exec_scope_id = try _.getIndexConstant(scope.toWord());
        const mem_scope_id = try _.getIndexConstant(scope.toWord());
        const sem_id = try _.getIndexConstant(mem_sem.toWord());
        try block.push(_.allocator, try Instruction.controlBarrier(_.allocator, exec_scope_id, mem_scope_id, sem_id));
    }

    /// Emits `OpMemoryBarrier` for the given Naga `Barrier` flags.
    fn writeMemoryBarrier(*_, barrier: Barrier, block: *SpvBlock): void! {
        const scope = mapBarrierToScope(barrier);
        const mem_sem = mapBarrierToMemorySemantics(barrier);
        const mem_scope_id = try _.getIndexConstant(scope.toWord());
        const sem_id = try _.getIndexConstant(mem_sem.toWord());
        try block.push(_.allocator, try Instruction.memoryBarrier(_.allocator, mem_scope_id, sem_id));
    }

    // ── Module Layout & Binary Serialization ─────────────────────────────────

    /// Finalizes the 5-word SPIR-V physical header (`bound = id_gen.bound()`).
}

// SPIR-V Instruction builder, basic blocks, functions, logical/physical binary layout,
// and backend configuration options (`Options`, `PipelineOptions`, `WriterFlags`, `BindingMap`, `SpvBackError`).
// Ported from `naga-31.0.1/src/back/spv/{instructions,layout,mod}.rs`.

const std = @import("std");
import { ResourceBinding } from "./ir_types.cp";
import { ShaderStage } from "./ir_stmt.cp";
import {
    Word,
    MAGIC_NUMBER,
    GENERATOR,
    SpvVersion,
    SourceLanguage,
    ExecutionModel,
    AddressingModel,
    MemoryModel,
    ExecutionMode,
    StorageClass,
    Dim,
    ImageFormat,
    ImageOperands,
    Decoration,
    BuiltIn,
    SelectionControl,
    LoopControl,
    FunctionControl,
    MemorySemantics,
    MemoryAccess,
    Scope,
    GroupOperation,
    RayQueryIntersectionType,
    CooperativeMatrixLayout,
    CooperativeMatrixUse,
    CooperativeMatrixOperands,
    Capability,
    Op,
    GLSLstd450,
    PackedVectorFormat,
} from "./back_spv_defs.cp";

/// Error set returned by the SPIR-V backend.
/// Mirrors `naga::back::spv::Error`.
pub err SpvBackError {
    EntryPointNotFound,
    UnsupportedVersion,
    FeatureNotImplemented,
    GlobalVariableError,
    MissingBinding,
    InvalidType,
    InvalidExpression,
    InvalidStatement,
    InvalidConstant,
    InvalidImage,
    InvalidRayQuery,
    InvalidMeshShader,
    InvalidCooperativeMatrix,
    OverrideNotResolved,
    OutOfMemory,
}

/// Bitflags controlling optional SPIR-V emission behavior.
/// Mirrors `naga::back::spv::WriterFlags`.
pub struct WriterFlags {
    bits: u32 = 0,

    pub const NONE: WriterFlags = WriterFlags{ bits: 0 };
    /// Include debug labels (`OpName`, `OpMemberName`, `OpSource`, `OpLine`).
    pub const DEBUG: WriterFlags = WriterFlags{ bits: 0x1 };
    /// Flip Y coordinate and adjust Z range `[0, 1]` in vertex/mesh shaders.
    pub const ADJUST_COORDINATE_SPACE: WriterFlags = WriterFlags{ bits: 0x2 };
    /// Emit `OpName` labels even without full source debug info.
    pub const LABEL_VARYINGS: WriterFlags = WriterFlags{ bits: 0x4 };
    /// Force `PointSize` built-in output to `1.0` in vertex/mesh shaders when absent.
    pub const FORCE_POINT_SIZE: WriterFlags = WriterFlags{ bits: 0x8 };
    /// Clamp `FragDepth` output to `[0.0, 1.0]`.
    pub const CLAMP_FRAG_DEPTH: WriterFlags = WriterFlags{ bits: 0x10 };
    /// Emit `OpExtension "SPV_KHR_non_semantic_info"` / DebugPrintf when used.
    pub const PRINTF_SUPPORT: WriterFlags = WriterFlags{ bits: 0x20 };

    pub const DEFAULT: WriterFlags = WriterFlags{ bits: 0x2 | 0x4 };

    fn contains(other: WriterFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: WriterFlags): WriterFlags {
        return WriterFlags{ bits: _.bits | other.bits };
    }

    fn without(other: WriterFlags): WriterFlags {
        return WriterFlags{ bits: _.bits & ~other.bits };
    }
}

/// Strategy for zero-initializing `WorkGroup` address space variables at entry point start.
/// Mirrors `naga::back::spv::ZeroInitializeWorkgroupMemoryMode`.
pub enum ZeroInitializeWorkgroupMemoryMode: u8 {
    /// Emit explicit zero-initialization code with workgroup control barriers.
    Polyfill = 0,
    /// Rely on native driver/SPIR-V `OpConstantNull` initializers on `Workgroup` variables.
    Native = 1,
    /// Do not zero-initialize workgroup memory.
    None = 2,
}

/// Bounds checking policy for a single class of memory/index operations.
/// Mirrors `naga::proc::BoundsCheckPolicy`.
pub enum BoundsCheckPolicy: u8 {
    /// Clamp out-of-bounds indices to the valid range `[0, len - 1]`.
    Restrict = 0,
    /// Return zero on out-of-bounds read and skip out-of-bounds write.
    ReadZeroSkipWrite = 1,
    /// Emit no bounds checks (rely on hardware robustness or trusted input).
    Unchecked = 2,
}

/// Per-category bounds check policies used by the SPIR-V backend.
/// Mirrors `naga::proc::BoundsCheckPolicies`.
pub struct BoundsCheckPolicies {
    index: BoundsCheckPolicy = .Unchecked,
    buffer: BoundsCheckPolicy = .Unchecked,
    image_load: BoundsCheckPolicy = .Unchecked,
    binding_array: BoundsCheckPolicy = .Unchecked,

    pub const UNCHECKED: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .Unchecked,
        buffer: .Unchecked,
        image_load: .Unchecked,
        binding_array: .Unchecked,
    };

    pub const RESTRICT: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .Restrict,
        buffer: .Restrict,
        image_load: .Restrict,
        binding_array: .Restrict,
    };

    pub const READ_ZERO_SKIP_WRITE: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .ReadZeroSkipWrite,
        buffer: .ReadZeroSkipWrite,
        image_load: .ReadZeroSkipWrite,
        binding_array: .ReadZeroSkipWrite,
    };

    fn contains(policy: BoundsCheckPolicy): bool {
        return _.index == policy || _.buffer == policy || _.image_load == policy || _.binding_array == policy;
    }
}

/// Remapped descriptor set / binding info for a single resource.
/// Mirrors `naga::back::spv::BindingInfo`.
pub struct BindingInfo {
    descriptor_set: u32 = 0,
    binding: u32 = 0,
    binding_array_size: u32? = null,
}

/// Entry in `BindingMap`.
pub struct BindingMapEntry {
    source: ResourceBinding,
    target: BindingInfo,
}

/// Map from Naga `ResourceBinding` to SPIR-V descriptor set & binding index.
/// Mirrors `naga::back::spv::BindingMap`.
pub struct BindingMap {
    entries: std.ArrayListUnmanaged(BindingMapEntry) = std.ArrayListUnmanaged(BindingMapEntry).empty,

    static fn init(): BindingMap {
        return BindingMap{
            entries: std.ArrayListUnmanaged(BindingMapEntry).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    fn put(*_, allocator: std.mem.Allocator, source: ResourceBinding, target: BindingInfo): void! {
        for (*e of _.entries.items) {
            if (e.source.eql(source)) {
                e.target = target;
                return;
            }
        }
        try _.entries.append(allocator, BindingMapEntry{ source: source, target: target });
    }

    fn get(source: ResourceBinding): BindingInfo? {
        for (e of _.entries.items) {
            if (e.source.eql(source)) {
                return e.target;
            }
        }
        return null;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }
}

/// Optional source debug metadata embedded into SPIR-V via `OpSource` / `OpLine`.
/// Mirrors `naga::back::spv::DebugInfo`.
pub struct DebugInfo {
    source_code: string,
    file_name: string,
    language: SourceLanguage = .WGSL,
}

/// Module-wide SPIR-V writer options.
/// Mirrors `naga::back::spv::Options`.
pub struct Options {
    /// Target SPIR-V version (default 1.3).
    lang_version: SpvVersion = SpvVersion.V1_3,
    /// Writer behavior flags.
    flags: WriterFlags = WriterFlags.DEFAULT,
    /// Optional explicit capability allow-list (empty means allow all).
    capabilities: std.ArrayListUnmanaged(Capability) = std.ArrayListUnmanaged(Capability).empty,
    /// Bounds check policies.
    bounds_check_policies: BoundsCheckPolicies = BoundsCheckPolicies.UNCHECKED,
    /// Strategy for zero-initializing workgroup memory.
    zero_initialize_workgroup_memory: ZeroInitializeWorkgroupMemoryMode = .Polyfill,
    /// Force loop bounding to prevent infinite loops.
    force_loop_bounding: bool = true,
    /// Enable ray query initialization tracking.
    ray_query_initialization_tracking: bool = true,
    /// Remap resource bindings if non-empty.
    binding_map: BindingMap = BindingMap.init(),
    /// Optional fake missing bindings fallback.
    fake_missing_bindings: bool = true,
    /// Optional debug info for source-level annotations.
    debug_info: DebugInfo? = null,
    /// Optional clamp max vertex/primitive count in mesh shaders.
    use_storage_input_output_16: bool = true,

    static fn defaultOptions(): Options {
        return Options{
            lang_version: SpvVersion.V1_3,
            flags: WriterFlags.DEFAULT,
            capabilities: std.ArrayListUnmanaged(Capability).empty,
            bounds_check_policies: BoundsCheckPolicies.UNCHECKED,
            zero_initialize_workgroup_memory: .Polyfill,
            force_loop_bounding: true,
            ray_query_initialization_tracking: true,
            binding_map: BindingMap.init(),
            fake_missing_bindings: true,
            debug_info: null,
            use_storage_input_output_16: true,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.capabilities.deinit(allocator);
        _.binding_map.deinit(allocator);
    }

    fn hasCapabilityAllowed(cap: Capability): bool {
        if (_.capabilities.items.len == 0) {
            return true;
        }
        for (c of _.capabilities.items) {
            if (c.eql(cap)) {
                return true;
            }
        }
        return false;
    }
}

/// Per-pipeline SPIR-V compilation options selecting a specific entry point.
/// Mirrors `naga::back::spv::PipelineOptions`.
pub struct PipelineOptions {
    shader_stage: ShaderStage,
    entry_point: string,
}

/// Encodes a UTF-8 string into null-terminated 32-bit little-endian SPIR-V words.
pub fn appendStringWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word), text: string): void! {
    let i: usize = 0;
    while (i + 4 <= text.len) {
        const w: Word = Word(text[i]) |
            (Word(text[i + 1]) << 8) |
            (Word(text[i + 2]) << 16) |
            (Word(text[i + 3]) << 24);
        try out.append(allocator, w);
        i += 4;
    }
    let last: Word = Word(0);
    let shift: u5 = 0;
    while (i < text.len) {
        last |= Word(text[i]) << shift;
        shift += 8;
        i += 1;
    }
    // Always includes at least one trailing null byte (either in `last` or as a separate 0 word).
    try out.append(allocator, last);
}

/// Returns the number of 32-bit SPIR-V words required to encode `text` with null termination.
pub fn stringWordCount(text: string): usize {
    return (text.len / 4) + 1;
}

/// A single SPIR-V binary instruction.
/// Mirrors `naga::back::spv::Instruction`.
pub struct Instruction {
    op: Op,
    wc: u32 = 1,
    type_id: Word? = null,
    result_id: Word? = null,
    operands: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,

    static fn new(op: Op): Instruction {
        return Instruction{
            op: op,
            wc: 1,
            type_id: null,
            result_id: null,
            operands: std.ArrayListUnmanaged(Word).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.operands.deinit(allocator);
    }

    fn setType(*_, id: Word) {
        if (_.type_id == null) {
            _.wc += 1;
        }
        _.type_id = id;
    }

    fn setResult(*_, id: Word) {
        if (_.result_id == null) {
            _.wc += 1;
        }
        _.result_id = id;
    }

    fn addOperand(*_, allocator: std.mem.Allocator, val: Word): void! {
        try _.operands.append(allocator, val);
        _.wc += 1;
    }

    fn addOperands(*_, allocator: std.mem.Allocator, vals: []const Word): void! {
        try _.operands.appendSlice(allocator, vals);
        _.wc += u32(vals.len);
    }

    fn addString(*_, allocator: std.mem.Allocator, text: string): void! {
        const before = _.operands.items.len;
        try appendStringWords(allocator, &_.operands, text);
        _.wc += u32(_.operands.items.len - before);
    }

    fn wordCount(): u32 {
        return _.wc;
    }

    /// Serializes this instruction into SPIR-V binary words.
    fn toWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word)): void! {
        const header: Word = Word((_.wc << 16) | _.op.toWord());
        try out.append(allocator, header);
        if (tid := _.type_id) {
            try out.append(allocator, tid);
        }
        if (rid := _.result_id) {
            try out.append(allocator, rid);
        }
        try out.appendSlice(allocator, _.operands.items);
    }

    // ── Header / Module / Debug Instructions ─────────────────────────────────

    static fn nop(): Instruction {
        return Instruction.new(.Nop);
    }

    static fn capability(allocator: std.mem.Allocator, cap: Capability): Instruction! {
        let inst = Instruction.new(.Capability);
        try inst.addOperand(allocator, cap.toWord());
        return inst;
    }

    static fn extension(allocator: std.mem.Allocator, ext_name: string): Instruction! {
        let inst = Instruction.new(.Extension);
        try inst.addString(allocator, ext_name);
        return inst;
    }

    static fn extInstImport(allocator: std.mem.Allocator, id: Word, import_name: string): Instruction! {
        let inst = Instruction.new(.ExtInstImport);
        inst.setResult(id);
        try inst.addString(allocator, import_name);
        return inst;
    }

    static fn memoryModel(allocator: std.mem.Allocator, addressing: AddressingModel, memory: MemoryModel): Instruction! {
        let inst = Instruction.new(.MemoryModel);
        try inst.addOperand(allocator, addressing.toWord());
        try inst.addOperand(allocator, memory.toWord());
        return inst;
    }

    static fn entryPoint(
        allocator: std.mem.Allocator,
        exec_model: ExecutionModel,
        id: Word,
        ep_name: string,
        iface_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.EntryPoint);
        try inst.addOperand(allocator, exec_model.toWord());
        try inst.addOperand(allocator, id);
        try inst.addString(allocator, ep_name);
        try inst.addOperands(allocator, iface_ids);
        return inst;
    }

    static fn executionMode(
        allocator: std.mem.Allocator,
        function_id: Word,
        mode: ExecutionMode,
        args: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ExecutionMode);
        try inst.addOperand(allocator, function_id);
        try inst.addOperand(allocator, mode.toWord());
        try inst.addOperands(allocator, args);
        return inst;
    }

    static fn executionModeId(
        allocator: std.mem.Allocator,
        function_id: Word,
        mode: ExecutionMode,
        args: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ExecutionModeId);
        try inst.addOperand(allocator, function_id);
        try inst.addOperand(allocator, mode.toWord());
        try inst.addOperands(allocator, args);
        return inst;
    }

    static fn source(
        allocator: std.mem.Allocator,
        lang: SourceLanguage,
        version: Word,
        file_id: Word?,
        source_text: string?,
    ): Instruction! {
        let inst = Instruction.new(.Source);
        try inst.addOperand(allocator, lang.toWord());
        try inst.addOperand(allocator, version);
        if (fid := file_id) {
            try inst.addOperand(allocator, fid);
            if (src := source_text) {
                try inst.addString(allocator, src);
            }
        }
        return inst;
    }

    static fn sourceContinued(allocator: std.mem.Allocator, text: string): Instruction! {
        let inst = Instruction.new(.SourceContinued);
        try inst.addString(allocator, text);
        return inst;
    }

    static fn sourceExtension(allocator: std.mem.Allocator, ext: string): Instruction! {
        let inst = Instruction.new(.SourceExtension);
        try inst.addString(allocator, ext);
        return inst;
    }

    static fn stringInst(allocator: std.mem.Allocator, id: Word, text: string): Instruction! {
        let inst = Instruction.new(.String);
        inst.setResult(id);
        try inst.addString(allocator, text);
        return inst;
    }

    static fn name(allocator: std.mem.Allocator, target_id: Word, sym_label: string): Instruction! {
        let inst = Instruction.new(.Name);
        try inst.addOperand(allocator, target_id);
        try inst.addString(allocator, sym_label);
        return inst;
    }

    static fn memberName(allocator: std.mem.Allocator, target_id: Word, member: Word, sym_label: string): Instruction! {
        let inst = Instruction.new(.MemberName);
        try inst.addOperand(allocator, target_id);
        try inst.addOperand(allocator, member);
        try inst.addString(allocator, sym_label);
        return inst;
    }

    static fn line(allocator: std.mem.Allocator, file_id: Word, line_num: Word, col_num: Word): Instruction! {
        let inst = Instruction.new(.Line);
        try inst.addOperand(allocator, file_id);
        try inst.addOperand(allocator, line_num);
        try inst.addOperand(allocator, col_num);
        return inst;
    }

    static fn noLine(): Instruction {
        return Instruction.new(.NoLine);
    }

    static fn moduleProcessed(allocator: std.mem.Allocator, process: string): Instruction! {
        let inst = Instruction.new(.ModuleProcessed);
        try inst.addString(allocator, process);
        return inst;
    }

    // ── Annotation Instructions ──────────────────────────────────────────────

    static fn decorate(
        allocator: std.mem.Allocator,
        id: Word,
        decoration: Decoration,
        operands: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.Decorate);
        try inst.addOperand(allocator, id);
        try inst.addOperand(allocator, decoration.toWord());
        try inst.addOperands(allocator, operands);
        return inst;
    }

    static fn memberDecorate(
        allocator: std.mem.Allocator,
        id: Word,
        member_index: Word,
        decoration: Decoration,
        operands: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.MemberDecorate);
        try inst.addOperand(allocator, id);
        try inst.addOperand(allocator, member_index);
        try inst.addOperand(allocator, decoration.toWord());
        try inst.addOperands(allocator, operands);
        return inst;
    }

    static fn decorateString(
        allocator: std.mem.Allocator,
        id: Word,
        decoration: Decoration,
        text: string,
    ): Instruction! {
        let inst = Instruction.new(.DecorateString);
        try inst.addOperand(allocator, id);
        try inst.addOperand(allocator, decoration.toWord());
        try inst.addString(allocator, text);
        return inst;
    }

    // ── Type Declaration Instructions ────────────────────────────────────────

    static fn typeVoid(id: Word): Instruction {
        let inst = Instruction.new(.TypeVoid);
        inst.setResult(id);
        return inst;
    }

    static fn typeBool(id: Word): Instruction {
        let inst = Instruction.new(.TypeBool);
        inst.setResult(id);
        return inst;
    }

    static fn typeInt(allocator: std.mem.Allocator, id: Word, width: Word, signedness: Word): Instruction! {
        let inst = Instruction.new(.TypeInt);
        inst.setResult(id);
        try inst.addOperand(allocator, width);
        try inst.addOperand(allocator, signedness);
        return inst;
    }

    static fn typeFloat(allocator: std.mem.Allocator, id: Word, width: Word): Instruction! {
        let inst = Instruction.new(.TypeFloat);
        inst.setResult(id);
        try inst.addOperand(allocator, width);
        return inst;
    }

    static fn typeVector(allocator: std.mem.Allocator, id: Word, component_type_id: Word, count: Word): Instruction! {
        let inst = Instruction.new(.TypeVector);
        inst.setResult(id);
        try inst.addOperand(allocator, component_type_id);
        try inst.addOperand(allocator, count);
        return inst;
    }

    static fn typeMatrix(allocator: std.mem.Allocator, id: Word, column_type_id: Word, count: Word): Instruction! {
        let inst = Instruction.new(.TypeMatrix);
        inst.setResult(id);
        try inst.addOperand(allocator, column_type_id);
        try inst.addOperand(allocator, count);
        return inst;
    }

    static fn typeImage(
        allocator: std.mem.Allocator,
        id: Word,
        sampled_type_id: Word,
        dim: Dim,
        depth: Word,
        arrayed: Word,
        multisampled: Word,
        sampled: Word,
        format: ImageFormat,
    ): Instruction! {
        let inst = Instruction.new(.TypeImage);
        inst.setResult(id);
        try inst.addOperand(allocator, sampled_type_id);
        try inst.addOperand(allocator, dim.toWord());
        try inst.addOperand(allocator, depth);
        try inst.addOperand(allocator, arrayed);
        try inst.addOperand(allocator, multisampled);
        try inst.addOperand(allocator, sampled);
        try inst.addOperand(allocator, format.toWord());
        return inst;
    }

    static fn typeSampler(id: Word): Instruction {
        let inst = Instruction.new(.TypeSampler);
        inst.setResult(id);
        return inst;
    }

    static fn typeSampledImage(allocator: std.mem.Allocator, id: Word, image_type_id: Word): Instruction! {
        let inst = Instruction.new(.TypeSampledImage);
        inst.setResult(id);
        try inst.addOperand(allocator, image_type_id);
        return inst;
    }

    static fn typeArray(allocator: std.mem.Allocator, id: Word, element_type_id: Word, length_id: Word): Instruction! {
        let inst = Instruction.new(.TypeArray);
        inst.setResult(id);
        try inst.addOperand(allocator, element_type_id);
        try inst.addOperand(allocator, length_id);
        return inst;
    }

    static fn typeRuntimeArray(allocator: std.mem.Allocator, id: Word, element_type_id: Word): Instruction! {
        let inst = Instruction.new(.TypeRuntimeArray);
        inst.setResult(id);
        try inst.addOperand(allocator, element_type_id);
        return inst;
    }

    static fn typeStruct(allocator: std.mem.Allocator, id: Word, member_ids: []const Word): Instruction! {
        let inst = Instruction.new(.TypeStruct);
        inst.setResult(id);
        try inst.addOperands(allocator, member_ids);
        return inst;
    }

    static fn typePointer(
        allocator: std.mem.Allocator,
        id: Word,
        storage_class: StorageClass,
        type_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.TypePointer);
        inst.setResult(id);
        try inst.addOperand(allocator, storage_class.toWord());
        try inst.addOperand(allocator, type_id);
        return inst;
    }

    static fn typeFunction(
        allocator: std.mem.Allocator,
        id: Word,
        return_type_id: Word,
        parameter_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.TypeFunction);
        inst.setResult(id);
        try inst.addOperand(allocator, return_type_id);
        try inst.addOperands(allocator, parameter_ids);
        return inst;
    }

    static fn typeAccelerationStructure(id: Word): Instruction {
        let inst = Instruction.new(.TypeAccelerationStructureKHR);
        inst.setResult(id);
        return inst;
    }

    static fn typeRayQuery(id: Word): Instruction {
        let inst = Instruction.new(.TypeRayQueryKHR);
        inst.setResult(id);
        return inst;
    }

    static fn typeHitObject(id: Word): Instruction {
        let inst = Instruction.new(.TypeHitObjectNV);
        inst.setResult(id);
        return inst;
    }

    static fn typeCooperativeMatrix(
        allocator: std.mem.Allocator,
        id: Word,
        component_type_id: Word,
        scope_id: Word,
        rows_id: Word,
        columns_id: Word,
        use_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.TypeCooperativeMatrixKHR);
        inst.setResult(id);
        try inst.addOperand(allocator, component_type_id);
        try inst.addOperand(allocator, scope_id);
        try inst.addOperand(allocator, rows_id);
        try inst.addOperand(allocator, columns_id);
        try inst.addOperand(allocator, use_id);
        return inst;
    }

    // ── Constant & Specialization Constant Instructions ──────────────────────

    static fn constantTrue(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.ConstantTrue);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn constantFalse(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.ConstantFalse);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn constant(allocator: std.mem.Allocator, type_id: Word, id: Word, values: []const Word): Instruction! {
        let inst = Instruction.new(.Constant);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperands(allocator, values);
        return inst;
    }

    static fn constant32Bit(allocator: std.mem.Allocator, type_id: Word, id: Word, value: Word): Instruction! {
        let inst = Instruction.new(.Constant);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, value);
        return inst;
    }

    static fn constant64Bit(allocator: std.mem.Allocator, type_id: Word, id: Word, low: Word, high: Word): Instruction! {
        let inst = Instruction.new(.Constant);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, low);
        try inst.addOperand(allocator, high);
        return inst;
    }

    static fn constantComposite(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        constituents: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ConstantComposite);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperands(allocator, constituents);
        return inst;
    }

    static fn constantNull(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.ConstantNull);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn specConstantTrue(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.SpecConstantTrue);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn specConstantFalse(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.SpecConstantFalse);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn specConstant(allocator: std.mem.Allocator, type_id: Word, id: Word, values: []const Word): Instruction! {
        let inst = Instruction.new(.SpecConstant);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperands(allocator, values);
        return inst;
    }

    static fn specConstantComposite(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        constituents: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.SpecConstantComposite);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperands(allocator, constituents);
        return inst;
    }

    static fn specConstantOp(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        op: Op,
        operands: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.SpecConstantOp);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, op.toWord());
        try inst.addOperands(allocator, operands);
        return inst;
    }

    static fn undef(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.Undef);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    // ── Function Instructions ────────────────────────────────────────────────

    static fn function(
        allocator: std.mem.Allocator,
        return_type_id: Word,
        id: Word,
        control: FunctionControl,
        function_type_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.Function);
        inst.setType(return_type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, control.toWord());
        try inst.addOperand(allocator, function_type_id);
        return inst;
    }

    static fn functionParameter(type_id: Word, id: Word): Instruction {
        let inst = Instruction.new(.FunctionParameter);
        inst.setType(type_id);
        inst.setResult(id);
        return inst;
    }

    static fn functionEnd(): Instruction {
        return Instruction.new(.FunctionEnd);
    }

    static fn functionCall(
        allocator: std.mem.Allocator,
        return_type_id: Word,
        id: Word,
        function_id: Word,
        arguments: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.FunctionCall);
        inst.setType(return_type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, function_id);
        try inst.addOperands(allocator, arguments);
        return inst;
    }

    // ── Memory Instructions ──────────────────────────────────────────────────

    static fn variable(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        storage_class: StorageClass,
        initializer_id: Word?,
    ): Instruction! {
        let inst = Instruction.new(.Variable);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, storage_class.toWord());
        if (init_id := initializer_id) {
            try inst.addOperand(allocator, init_id);
        }
        return inst;
    }

    static fn load(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        pointer_id: Word,
        memory_access: MemoryAccess?,
    ): Instruction! {
        let inst = Instruction.new(.Load);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, pointer_id);
        if (ma := memory_access) {
            if (!ma.isEmpty()) {
                try inst.addOperand(allocator, ma.toWord());
            }
        }
        return inst;
    }

    static fn store(
        allocator: std.mem.Allocator,
        pointer_id: Word,
        value_id: Word,
        memory_access: MemoryAccess?,
    ): Instruction! {
        let inst = Instruction.new(.Store);
        try inst.addOperand(allocator, pointer_id);
        try inst.addOperand(allocator, value_id);
        if (ma := memory_access) {
            if (!ma.isEmpty()) {
                try inst.addOperand(allocator, ma.toWord());
            }
        }
        return inst;
    }

    static fn accessChain(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        base_id: Word,
        indices: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.AccessChain);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, base_id);
        try inst.addOperands(allocator, indices);
        return inst;
    }

    static fn arrayLength(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        structure_id: Word,
        member_index: Word,
    ): Instruction! {
        let inst = Instruction.new(.ArrayLength);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, structure_id);
        try inst.addOperand(allocator, member_index);
        return inst;
    }

    static fn copyMemory(
        allocator: std.mem.Allocator,
        target_id: Word,
        source_id: Word,
        memory_access: MemoryAccess?,
    ): Instruction! {
        let inst = Instruction.new(.CopyMemory);
        try inst.addOperand(allocator, target_id);
        try inst.addOperand(allocator, source_id);
        if (ma := memory_access) {
            if (!ma.isEmpty()) {
                try inst.addOperand(allocator, ma.toWord());
            }
        }
        return inst;
    }

    static fn copyObject(allocator: std.mem.Allocator, type_id: Word, id: Word, operand_id: Word): Instruction! {
        let inst = Instruction.new(.CopyObject);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, operand_id);
        return inst;
    }

    // ── Composite & Vector Instructions ──────────────────────────────────────

    static fn vectorExtractDynamic(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        vector_id: Word,
        index_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.VectorExtractDynamic);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, vector_id);
        try inst.addOperand(allocator, index_id);
        return inst;
    }

    static fn vectorInsertDynamic(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        vector_id: Word,
        component_id: Word,
        index_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.VectorInsertDynamic);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, vector_id);
        try inst.addOperand(allocator, component_id);
        try inst.addOperand(allocator, index_id);
        return inst;
    }

    static fn vectorShuffle(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        v1_id: Word,
        v2_id: Word,
        components: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.VectorShuffle);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, v1_id);
        try inst.addOperand(allocator, v2_id);
        try inst.addOperands(allocator, components);
        return inst;
    }

    static fn compositeConstruct(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        constituents: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.CompositeConstruct);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperands(allocator, constituents);
        return inst;
    }

    static fn compositeExtract(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        composite_id: Word,
        indices: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.CompositeExtract);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, composite_id);
        try inst.addOperands(allocator, indices);
        return inst;
    }

    static fn compositeInsert(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        object_id: Word,
        composite_id: Word,
        indices: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.CompositeInsert);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, object_id);
        try inst.addOperand(allocator, composite_id);
        try inst.addOperands(allocator, indices);
        return inst;
    }

    static fn transpose(allocator: std.mem.Allocator, type_id: Word, id: Word, matrix_id: Word): Instruction! {
        let inst = Instruction.new(.Transpose);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, matrix_id);
        return inst;
    }

    // ── Image Instructions ───────────────────────────────────────────────────

    static fn sampledImage(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        image_id: Word,
        sampler_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.SampledImage);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, image_id);
        try inst.addOperand(allocator, sampler_id);
        return inst;
    }

    static fn imageTexelPointer(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        image_id: Word,
        coordinate_id: Word,
        sample_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.ImageTexelPointer);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, image_id);
        try inst.addOperand(allocator, coordinate_id);
        try inst.addOperand(allocator, sample_id);
        return inst;
    }

    static fn imageSample(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        sampled_image_id: Word,
        coordinate_id: Word,
        dref_id: Word?,
        operands: ImageOperands,
        extra_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, sampled_image_id);
        try inst.addOperand(allocator, coordinate_id);
        if (dref := dref_id) {
            try inst.addOperand(allocator, dref);
        }
        if (!operands.isEmpty()) {
            try inst.addOperand(allocator, operands.toWord());
            try inst.addOperands(allocator, extra_ids);
        }
        return inst;
    }

    static fn imageGather(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        sampled_image_id: Word,
        coordinate_id: Word,
        component_id: Word,
        operands: ImageOperands,
        extra_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ImageGather);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, sampled_image_id);
        try inst.addOperand(allocator, coordinate_id);
        try inst.addOperand(allocator, component_id);
        if (!operands.isEmpty()) {
            try inst.addOperand(allocator, operands.toWord());
            try inst.addOperands(allocator, extra_ids);
        }
        return inst;
    }

    static fn imageDrefGather(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        sampled_image_id: Word,
        coordinate_id: Word,
        dref_id: Word,
        operands: ImageOperands,
        extra_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ImageDrefGather);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, sampled_image_id);
        try inst.addOperand(allocator, coordinate_id);
        try inst.addOperand(allocator, dref_id);
        if (!operands.isEmpty()) {
            try inst.addOperand(allocator, operands.toWord());
            try inst.addOperands(allocator, extra_ids);
        }
        return inst;
    }

    static fn imageFetchOrRead(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        image_id: Word,
        coordinate_id: Word,
        operands: ImageOperands,
        extra_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, image_id);
        try inst.addOperand(allocator, coordinate_id);
        if (!operands.isEmpty()) {
            try inst.addOperand(allocator, operands.toWord());
            try inst.addOperands(allocator, extra_ids);
        }
        return inst;
    }

    static fn imageWrite(
        allocator: std.mem.Allocator,
        image_id: Word,
        coordinate_id: Word,
        texel_id: Word,
        operands: ImageOperands,
        extra_ids: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ImageWrite);
        try inst.addOperand(allocator, image_id);
        try inst.addOperand(allocator, coordinate_id);
        try inst.addOperand(allocator, texel_id);
        if (!operands.isEmpty()) {
            try inst.addOperand(allocator, operands.toWord());
            try inst.addOperands(allocator, extra_ids);
        }
        return inst;
    }

    static fn imageQuery(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        image_id: Word,
        lod_id: Word?,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, image_id);
        if (lod := lod_id) {
            try inst.addOperand(allocator, lod);
        }
        return inst;
    }

    // ── Arithmetic, Relational, Bitwise, Conversion & Extended Instructions ──

    static fn unary(allocator: std.mem.Allocator, op: Op, type_id: Word, id: Word, operand_id: Word): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, operand_id);
        return inst;
    }

    static fn binary(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        left_id: Word,
        right_id: Word,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, left_id);
        try inst.addOperand(allocator, right_id);
        return inst;
    }

    static fn ternary(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        a: Word,
        b: Word,
        c: Word,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, a);
        try inst.addOperand(allocator, b);
        try inst.addOperand(allocator, c);
        return inst;
    }

    static fn quaternary(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        a: Word,
        b: Word,
        c: Word,
        d: Word,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, a);
        try inst.addOperand(allocator, b);
        try inst.addOperand(allocator, c);
        try inst.addOperand(allocator, d);
        return inst;
    }

    static fn select(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        condition_id: Word,
        accept_id: Word,
        reject_id: Word,
    ): Instruction! {
        return Instruction.ternary(allocator, .Select, type_id, id, condition_id, accept_id, reject_id);
    }

    static fn extInst(
        allocator: std.mem.Allocator,
        set_id: Word,
        op: Word,
        type_id: Word,
        id: Word,
        operands: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.ExtInst);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, set_id);
        try inst.addOperand(allocator, op);
        try inst.addOperands(allocator, operands);
        return inst;
    }

    static fn extInstGlsl(
        allocator: std.mem.Allocator,
        set_id: Word,
        op: GLSLstd450,
        type_id: Word,
        id: Word,
        operands: []const Word,
    ): Instruction! {
        return Instruction.extInst(allocator, set_id, op.toWord(), type_id, id, operands);
    }

    static fn integerDot(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        v1: Word,
        v2: Word,
        packed_format: PackedVectorFormat?,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, v1);
        try inst.addOperand(allocator, v2);
        if (pf := packed_format) {
            try inst.addOperand(allocator, pf.toWord());
        }
        return inst;
    }

    static fn bitFieldInsert(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        base_id: Word,
        insert_id: Word,
        offset_id: Word,
        count_id: Word,
    ): Instruction! {
        return Instruction.quaternary(allocator, .BitFieldInsert, type_id, id, base_id, insert_id, offset_id, count_id);
    }

    static fn bitFieldExtract(
        allocator: std.mem.Allocator,
        signed: bool,
        type_id: Word,
        id: Word,
        base_id: Word,
        offset_id: Word,
        count_id: Word,
    ): Instruction! {
        const op: Op = if (signed) .BitFieldSExtract else .BitFieldUExtract;
        return Instruction.ternary(allocator, op, type_id, id, base_id, offset_id, count_id);
    }

    // ── Control Flow Instructions ────────────────────────────────────────────

    static fn label(id: Word): Instruction {
        let inst = Instruction.new(.Label);
        inst.setResult(id);
        return inst;
    }

    static fn branch(allocator: std.mem.Allocator, target_label: Word): Instruction! {
        let inst = Instruction.new(.Branch);
        try inst.addOperand(allocator, target_label);
        return inst;
    }

    static fn branchConditional(
        allocator: std.mem.Allocator,
        condition_id: Word,
        true_label: Word,
        false_label: Word,
    ): Instruction! {
        let inst = Instruction.new(.BranchConditional);
        try inst.addOperand(allocator, condition_id);
        try inst.addOperand(allocator, true_label);
        try inst.addOperand(allocator, false_label);
        return inst;
    }

    static fn switchInst(
        allocator: std.mem.Allocator,
        selector_id: Word,
        default_label: Word,
        targets: []const Word,
    ): Instruction! {
        let inst = Instruction.new(.Switch);
        try inst.addOperand(allocator, selector_id);
        try inst.addOperand(allocator, default_label);
        try inst.addOperands(allocator, targets);
        return inst;
    }

    static fn selectionMerge(
        allocator: std.mem.Allocator,
        merge_block: Word,
        control: SelectionControl,
    ): Instruction! {
        let inst = Instruction.new(.SelectionMerge);
        try inst.addOperand(allocator, merge_block);
        try inst.addOperand(allocator, control.toWord());
        return inst;
    }

    static fn loopMerge(
        allocator: std.mem.Allocator,
        merge_block: Word,
        continue_target: Word,
        control: LoopControl,
    ): Instruction! {
        let inst = Instruction.new(.LoopMerge);
        try inst.addOperand(allocator, merge_block);
        try inst.addOperand(allocator, continue_target);
        try inst.addOperand(allocator, control.toWord());
        return inst;
    }

    static fn phi(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        pairs: []const [2]Word,
    ): Instruction! {
        let inst = Instruction.new(.Phi);
        inst.setType(type_id);
        inst.setResult(id);
        for (p of pairs) {
            try inst.addOperand(allocator, p[0]);
            try inst.addOperand(allocator, p[1]);
        }
        return inst;
    }

    static fn returnVoid(): Instruction {
        return Instruction.new(.Return);
    }

    static fn returnValue(allocator: std.mem.Allocator, value_id: Word): Instruction! {
        let inst = Instruction.new(.ReturnValue);
        try inst.addOperand(allocator, value_id);
        return inst;
    }

    static fn kill(): Instruction {
        return Instruction.new(.Kill);
    }

    static fn demoteToHelperInvocation(): Instruction {
        return Instruction.new(.DemoteToHelperInvocation);
    }

    static fn terminateInvocation(): Instruction {
        return Instruction.new(.TerminateInvocation);
    }

    static fn unreachableInst(): Instruction {
        return Instruction.new(.Unreachable);
    }

    // ── Barrier & Atomic Instructions ────────────────────────────────────────

    static fn controlBarrier(
        allocator: std.mem.Allocator,
        exec_scope_id: Word,
        mem_scope_id: Word,
        semantics_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.ControlBarrier);
        try inst.addOperand(allocator, exec_scope_id);
        try inst.addOperand(allocator, mem_scope_id);
        try inst.addOperand(allocator, semantics_id);
        return inst;
    }

    static fn memoryBarrier(
        allocator: std.mem.Allocator,
        mem_scope_id: Word,
        semantics_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.MemoryBarrier);
        try inst.addOperand(allocator, mem_scope_id);
        try inst.addOperand(allocator, semantics_id);
        return inst;
    }

    static fn atomicLoad(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        pointer_id: Word,
        scope_id: Word,
        semantics_id: Word,
    ): Instruction! {
        return Instruction.ternary(allocator, .AtomicLoad, type_id, id, pointer_id, scope_id, semantics_id);
    }

    static fn atomicStore(
        allocator: std.mem.Allocator,
        pointer_id: Word,
        scope_id: Word,
        semantics_id: Word,
        value_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.AtomicStore);
        try inst.addOperand(allocator, pointer_id);
        try inst.addOperand(allocator, scope_id);
        try inst.addOperand(allocator, semantics_id);
        try inst.addOperand(allocator, value_id);
        return inst;
    }

    static fn atomicBinary(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        pointer_id: Word,
        scope_id: Word,
        semantics_id: Word,
        value_id: Word,
    ): Instruction! {
        return Instruction.quaternary(allocator, op, type_id, id, pointer_id, scope_id, semantics_id, value_id);
    }

    static fn atomicCompareExchange(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        pointer_id: Word,
        scope_id: Word,
        equal_semantics_id: Word,
        unequal_semantics_id: Word,
        value_id: Word,
        comparator_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.AtomicCompareExchange);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, pointer_id);
        try inst.addOperand(allocator, scope_id);
        try inst.addOperand(allocator, equal_semantics_id);
        try inst.addOperand(allocator, unequal_semantics_id);
        try inst.addOperand(allocator, value_id);
        try inst.addOperand(allocator, comparator_id);
        return inst;
    }

    // ── Subgroup (GroupNonUniform) Instructions ──────────────────────────────

    static fn groupNonUniformElect(allocator: std.mem.Allocator, type_id: Word, id: Word, scope_id: Word): Instruction! {
        return Instruction.unary(allocator, .GroupNonUniformElect, type_id, id, scope_id);
    }

    static fn groupNonUniformBallot(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        scope_id: Word,
        predicate_id: Word,
    ): Instruction! {
        return Instruction.binary(allocator, .GroupNonUniformBallot, type_id, id, scope_id, predicate_id);
    }

    static fn groupNonUniformOp(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        scope_id: Word,
        group_op: GroupOperation?,
        value_id: Word,
        extra_id: Word?,
    ): Instruction! {
        let inst = Instruction.new(op);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, scope_id);
        if (gop := group_op) {
            try inst.addOperand(allocator, gop.toWord());
        }
        try inst.addOperand(allocator, value_id);
        if (ex := extra_id) {
            try inst.addOperand(allocator, ex);
        }
        return inst;
    }

    // ── Mesh Shader Instructions ─────────────────────────────────────────────

    static fn setMeshOutputsEXT(allocator: std.mem.Allocator, vertex_count_id: Word, primitive_count_id: Word): Instruction! {
        let inst = Instruction.new(.SetMeshOutputsEXT);
        try inst.addOperand(allocator, vertex_count_id);
        try inst.addOperand(allocator, primitive_count_id);
        return inst;
    }

    static fn emitMeshTasksEXT(
        allocator: std.mem.Allocator,
        group_x_id: Word,
        group_y_id: Word,
        group_z_id: Word,
        payload_id: Word?,
    ): Instruction! {
        let inst = Instruction.new(.EmitMeshTasksEXT);
        try inst.addOperand(allocator, group_x_id);
        try inst.addOperand(allocator, group_y_id);
        try inst.addOperand(allocator, group_z_id);
        if (pid := payload_id) {
            try inst.addOperand(allocator, pid);
        }
        return inst;
    }

    // ── Ray Query & Ray Tracing Instructions ─────────────────────────────────

    static fn rayQueryInitialize(
        allocator: std.mem.Allocator,
        query_id: Word,
        accel_id: Word,
        flags_id: Word,
        cull_mask_id: Word,
        origin_id: Word,
        tmin_id: Word,
        dir_id: Word,
        tmax_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.RayQueryInitializeKHR);
        try inst.addOperand(allocator, query_id);
        try inst.addOperand(allocator, accel_id);
        try inst.addOperand(allocator, flags_id);
        try inst.addOperand(allocator, cull_mask_id);
        try inst.addOperand(allocator, origin_id);
        try inst.addOperand(allocator, tmin_id);
        try inst.addOperand(allocator, dir_id);
        try inst.addOperand(allocator, tmax_id);
        return inst;
    }

    static fn rayQueryTerminate(allocator: std.mem.Allocator, query_id: Word): Instruction! {
        let inst = Instruction.new(.RayQueryTerminateKHR);
        try inst.addOperand(allocator, query_id);
        return inst;
    }

    static fn rayQueryGenerateIntersection(allocator: std.mem.Allocator, query_id: Word, t_hit_id: Word): Instruction! {
        let inst = Instruction.new(.RayQueryGenerateIntersectionKHR);
        try inst.addOperand(allocator, query_id);
        try inst.addOperand(allocator, t_hit_id);
        return inst;
    }

    static fn rayQueryConfirmIntersection(allocator: std.mem.Allocator, query_id: Word): Instruction! {
        let inst = Instruction.new(.RayQueryConfirmIntersectionKHR);
        try inst.addOperand(allocator, query_id);
        return inst;
    }

    static fn rayQueryProceed(allocator: std.mem.Allocator, bool_type_id: Word, id: Word, query_id: Word): Instruction! {
        return Instruction.unary(allocator, .RayQueryProceedKHR, bool_type_id, id, query_id);
    }

    static fn rayQueryGetIntersection(
        allocator: std.mem.Allocator,
        op: Op,
        type_id: Word,
        id: Word,
        query_id: Word,
        intersection_id: Word,
    ): Instruction! {
        return Instruction.binary(allocator, op, type_id, id, query_id, intersection_id);
    }

    static fn traceRayKHR(
        allocator: std.mem.Allocator,
        accel_id: Word,
        flags_id: Word,
        cull_mask_id: Word,
        sbt_offset_id: Word,
        sbt_stride_id: Word,
        miss_index_id: Word,
        origin_id: Word,
        tmin_id: Word,
        dir_id: Word,
        tmax_id: Word,
        payload_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.TraceRayKHR);
        try inst.addOperand(allocator, accel_id);
        try inst.addOperand(allocator, flags_id);
        try inst.addOperand(allocator, cull_mask_id);
        try inst.addOperand(allocator, sbt_offset_id);
        try inst.addOperand(allocator, sbt_stride_id);
        try inst.addOperand(allocator, miss_index_id);
        try inst.addOperand(allocator, origin_id);
        try inst.addOperand(allocator, tmin_id);
        try inst.addOperand(allocator, dir_id);
        try inst.addOperand(allocator, tmax_id);
        try inst.addOperand(allocator, payload_id);
        return inst;
    }

    static fn ignoreIntersectionKHR(): Instruction {
        return Instruction.new(.IgnoreIntersectionKHR);
    }

    static fn terminateRayKHR(): Instruction {
        return Instruction.new(.TerminateRayKHR);
    }

    static fn reportIntersectionKHR(
        allocator: std.mem.Allocator,
        bool_type_id: Word,
        id: Word,
        hit_t_id: Word,
        hit_kind_id: Word,
    ): Instruction! {
        return Instruction.binary(allocator, .ReportIntersectionKHR, bool_type_id, id, hit_t_id, hit_kind_id);
    }

    // ── Hit Object & Reorder NV Instructions ─────────────────────────────────

    static fn hitObjectRecordEmptyNV(allocator: std.mem.Allocator, hit_object_id: Word): Instruction! {
        let inst = Instruction.new(.HitObjectRecordEmptyNV);
        try inst.addOperand(allocator, hit_object_id);
        return inst;
    }

    static fn hitObjectRecordMissNV(
        allocator: std.mem.Allocator,
        hit_object_id: Word,
        sbt_index_id: Word,
        origin_id: Word,
        tmin_id: Word,
        dir_id: Word,
        tmax_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.HitObjectRecordMissNV);
        try inst.addOperand(allocator, hit_object_id);
        try inst.addOperand(allocator, sbt_index_id);
        try inst.addOperand(allocator, origin_id);
        try inst.addOperand(allocator, tmin_id);
        try inst.addOperand(allocator, dir_id);
        try inst.addOperand(allocator, tmax_id);
        return inst;
    }

    static fn hitObjectTraceRayNV(
        allocator: std.mem.Allocator,
        hit_object_id: Word,
        accel_id: Word,
        flags_id: Word,
        cull_mask_id: Word,
        sbt_offset_id: Word,
        sbt_stride_id: Word,
        miss_index_id: Word,
        origin_id: Word,
        tmin_id: Word,
        dir_id: Word,
        tmax_id: Word,
        payload_id: Word,
    ): Instruction! {
        let inst = Instruction.new(.HitObjectTraceRayNV);
        try inst.addOperand(allocator, hit_object_id);
        try inst.addOperand(allocator, accel_id);
        try inst.addOperand(allocator, flags_id);
        try inst.addOperand(allocator, cull_mask_id);
        try inst.addOperand(allocator, sbt_offset_id);
        try inst.addOperand(allocator, sbt_stride_id);
        try inst.addOperand(allocator, miss_index_id);
        try inst.addOperand(allocator, origin_id);
        try inst.addOperand(allocator, tmin_id);
        try inst.addOperand(allocator, dir_id);
        try inst.addOperand(allocator, tmax_id);
        try inst.addOperand(allocator, payload_id);
        return inst;
    }

    static fn hitObjectExecuteShaderNV(allocator: std.mem.Allocator, hit_object_id: Word, payload_id: Word): Instruction! {
        let inst = Instruction.new(.HitObjectExecuteShaderNV);
        try inst.addOperand(allocator, hit_object_id);
        try inst.addOperand(allocator, payload_id);
        return inst;
    }

    static fn reorderThreadWithHitObjectNV(
        allocator: std.mem.Allocator,
        hit_object_id: Word,
        hint_id: Word?,
        bits_id: Word?,
    ): Instruction! {
        let inst = Instruction.new(.ReorderThreadWithHitObjectNV);
        try inst.addOperand(allocator, hit_object_id);
        if (h := hint_id) {
            try inst.addOperand(allocator, h);
            if (b := bits_id) {
                try inst.addOperand(allocator, b);
            }
        }
        return inst;
    }

    static fn reorderThreadWithHintNV(allocator: std.mem.Allocator, hint_id: Word, bits_id: Word): Instruction! {
        let inst = Instruction.new(.ReorderThreadWithHintNV);
        try inst.addOperand(allocator, hint_id);
        try inst.addOperand(allocator, bits_id);
        return inst;
    }

    // ── Cooperative Matrix Instructions ──────────────────────────────────────

    static fn cooperativeMatrixLoadKHR(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        pointer_id: Word,
        layout_id: Word,
        stride_id: Word?,
        memory_access: MemoryAccess?,
    ): Instruction! {
        let inst = Instruction.new(.CooperativeMatrixLoadKHR);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, pointer_id);
        try inst.addOperand(allocator, layout_id);
        if (st := stride_id) {
            try inst.addOperand(allocator, st);
        }
        if (ma := memory_access) {
            if (!ma.isEmpty()) {
                try inst.addOperand(allocator, ma.toWord());
            }
        }
        return inst;
    }

    static fn cooperativeMatrixStoreKHR(
        allocator: std.mem.Allocator,
        pointer_id: Word,
        object_id: Word,
        layout_id: Word,
        stride_id: Word?,
        memory_access: MemoryAccess?,
    ): Instruction! {
        let inst = Instruction.new(.CooperativeMatrixStoreKHR);
        try inst.addOperand(allocator, pointer_id);
        try inst.addOperand(allocator, object_id);
        try inst.addOperand(allocator, layout_id);
        if (st := stride_id) {
            try inst.addOperand(allocator, st);
        }
        if (ma := memory_access) {
            if (!ma.isEmpty()) {
                try inst.addOperand(allocator, ma.toWord());
            }
        }
        return inst;
    }

    static fn cooperativeMatrixMulAddKHR(
        allocator: std.mem.Allocator,
        type_id: Word,
        id: Word,
        a_id: Word,
        b_id: Word,
        c_id: Word,
        operands: CooperativeMatrixOperands?,
    ): Instruction! {
        let inst = Instruction.new(.CooperativeMatrixMulAddKHR);
        inst.setType(type_id);
        inst.setResult(id);
        try inst.addOperand(allocator, a_id);
        try inst.addOperand(allocator, b_id);
        try inst.addOperand(allocator, c_id);
        if (ops := operands) {
            try inst.addOperand(allocator, ops.toWord());
        }
        return inst;
    }
}

/// A SPIR-V basic block inside a function.
/// Mirrors `naga::back::spv::Block`.
pub struct SpvBlock {
    label_id: Word,
    body: std.ArrayListUnmanaged(Instruction) = std.ArrayListUnmanaged(Instruction).empty,
    termination: Instruction? = null,

    static fn init(label_id: Word): SpvBlock {
        return SpvBlock{
            label_id: label_id,
            body: std.ArrayListUnmanaged(Instruction).empty,
            termination: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*inst of _.body.items) {
            inst.deinit(allocator);
        }
        _.body.deinit(allocator);
        if (_.termination != null) {
            _.termination.?.deinit(allocator);
            _.termination = null;
        }
    }

    fn push(*_, allocator: std.mem.Allocator, inst: Instruction): void! {
        try _.body.append(allocator, inst);
    }

    fn isTerminated(): bool {
        return _.termination != null;
    }

    fn terminate(*_, inst: Instruction) {
        if (_.termination == null) {
            _.termination = inst;
        }
    }

    fn toWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word)): void! {
        const lbl = Instruction.label(_.label_id);
        try lbl.toWords(allocator, out);
        for (inst of _.body.items) {
            try inst.toWords(allocator, out);
        }
        if (term := _.termination) {
            try term.toWords(allocator, out);
        }
    }
}

/// A SPIR-V function body (signature, parameters, local variables, basic blocks).
/// Mirrors `naga::back::spv::Function`.
pub struct SpvFunction {
    signature: Instruction? = null,
    parameters: std.ArrayListUnmanaged(Instruction) = std.ArrayListUnmanaged(Instruction).empty,
    variables: std.ArrayListUnmanaged(Instruction) = std.ArrayListUnmanaged(Instruction).empty,
    blocks: std.ArrayListUnmanaged(SpvBlock) = std.ArrayListUnmanaged(SpvBlock).empty,

    static fn init(): SpvFunction {
        return SpvFunction{
            signature: null,
            parameters: std.ArrayListUnmanaged(Instruction).empty,
            variables: std.ArrayListUnmanaged(Instruction).empty,
            blocks: std.ArrayListUnmanaged(SpvBlock).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.signature != null) {
            _.signature.?.deinit(allocator);
            _.signature = null;
        }
        for (*p of _.parameters.items) {
            p.deinit(allocator);
        }
        _.parameters.deinit(allocator);
        for (*v of _.variables.items) {
            v.deinit(allocator);
        }
        _.variables.deinit(allocator);
        for (*b of _.blocks.items) {
            b.deinit(allocator);
        }
        _.blocks.deinit(allocator);
    }

    fn consume(*_, allocator: std.mem.Allocator, block: *SpvBlock, termination: Instruction): void! {
        if (!block.isTerminated()) {
            block.terminate(termination);
        } else {
            let t = termination;
            * = t;
        }
        try _.blocks.append(allocator, block.*);
    }

    fn toWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word)): void! {
        if (sig := _.signature) {
            try sig.toWords(allocator, out);
        }
        for (p of _.parameters.items) {
            try p.toWords(allocator, out);
        }
        let first_block = true;
        for (b of _.blocks.items) {
            const lbl = Instruction.label(b.label_id);
            try lbl.toWords(allocator, out);
            if (first_block) {
                first_block = false;
                for (v of _.variables.items) {
                    try v.toWords(allocator, out);
                }
            }
            for (inst of b.body.items) {
                try inst.toWords(allocator, out);
            }
            if (term := b.termination) {
                try term.toWords(allocator, out);
            }
        }
        const end_inst = Instruction.functionEnd();
        try end_inst.toWords(allocator, out);
    }
}

/// Physical 5-word SPIR-V module header.
/// Mirrors `naga::back::spv::PhysicalLayout`.
pub struct PhysicalLayout {
    magic_number: Word = MAGIC_NUMBER,
    version: Word = SpvVersion.V1_3.toWord(),
    generator: Word = GENERATOR,
    bound: Word = 1,
    instruction_schema: Word = 0,

    static fn init(version: SpvVersion): PhysicalLayout {
        return PhysicalLayout{
            magic_number: MAGIC_NUMBER,
            version: version.toWord(),
            generator: GENERATOR,
            bound: 1,
            instruction_schema: 0,
        };
    }

    fn reset(*_, version: SpvVersion) {
        _.magic_number = MAGIC_NUMBER;
        _.version = version.toWord();
        _.generator = GENERATOR;
        _.bound = 1;
        _.instruction_schema = 0;
    }

    fn inWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word)): void! {
        try out.append(allocator, _.magic_number);
        try out.append(allocator, _.version);
        try out.append(allocator, _.generator);
        try out.append(allocator, _.bound);
        try out.append(allocator, _.instruction_schema);
    }
}

/// Logical SPIR-V module sections in strict SPIR-V specification order.
/// Mirrors `naga::back::spv::LogicalLayout`.
pub struct LogicalLayout {
    capabilities: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    extensions: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    ext_inst_imports: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    memory_model: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    entry_points: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    execution_modes: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    debugs: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    annotations: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    declarations: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    function_declarations: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,
    function_definitions: std.ArrayListUnmanaged(Word) = std.ArrayListUnmanaged(Word).empty,

    static fn init(): LogicalLayout {
        return LogicalLayout{
            capabilities: std.ArrayListUnmanaged(Word).empty,
            extensions: std.ArrayListUnmanaged(Word).empty,
            ext_inst_imports: std.ArrayListUnmanaged(Word).empty,
            memory_model: std.ArrayListUnmanaged(Word).empty,
            entry_points: std.ArrayListUnmanaged(Word).empty,
            execution_modes: std.ArrayListUnmanaged(Word).empty,
            debugs: std.ArrayListUnmanaged(Word).empty,
            annotations: std.ArrayListUnmanaged(Word).empty,
            declarations: std.ArrayListUnmanaged(Word).empty,
            function_declarations: std.ArrayListUnmanaged(Word).empty,
            function_definitions: std.ArrayListUnmanaged(Word).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.capabilities.deinit(allocator);
        _.extensions.deinit(allocator);
        _.ext_inst_imports.deinit(allocator);
        _.memory_model.deinit(allocator);
        _.entry_points.deinit(allocator);
        _.execution_modes.deinit(allocator);
        _.debugs.deinit(allocator);
        _.annotations.deinit(allocator);
        _.declarations.deinit(allocator);
        _.function_declarations.deinit(allocator);
        _.function_definitions.deinit(allocator);
    }

    fn clear(*_) {
        _.capabilities.clearRetainingCapacity();
        _.extensions.clearRetainingCapacity();
        _.ext_inst_imports.clearRetainingCapacity();
        _.memory_model.clearRetainingCapacity();
        _.entry_points.clearRetainingCapacity();
        _.execution_modes.clearRetainingCapacity();
        _.debugs.clearRetainingCapacity();
        _.annotations.clearRetainingCapacity();
        _.declarations.clearRetainingCapacity();
        _.function_declarations.clearRetainingCapacity();
        _.function_definitions.clearRetainingCapacity();
    }

    fn totalWords(): usize {
        return _.capabilities.items.len +
            _.extensions.items.len +
            _.ext_inst_imports.items.len +
            _.memory_model.items.len +
            _.entry_points.items.len +
            _.execution_modes.items.len +
            _.debugs.items.len +
            _.annotations.items.len +
            _.declarations.items.len +
            _.function_declarations.items.len +
            _.function_definitions.items.len;
    }

    fn inWords(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Word)): void! {
        try out.appendSlice(allocator, _.capabilities.items);
        try out.appendSlice(allocator, _.extensions.items);
        try out.appendSlice(allocator, _.ext_inst_imports.items);
        try out.appendSlice(allocator, _.memory_model.items);
        try out.appendSlice(allocator, _.entry_points.items);
        try out.appendSlice(allocator, _.execution_modes.items);
        try out.appendSlice(allocator, _.debugs.items);
        try out.appendSlice(allocator, _.annotations.items);
        try out.appendSlice(allocator, _.declarations.items);
        try out.appendSlice(allocator, _.function_declarations.items);
        try out.appendSlice(allocator, _.function_definitions.items);
    }
}

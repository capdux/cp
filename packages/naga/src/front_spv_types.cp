// SPIR-V Frontend types, error definitions, binary word decoders, IR conversion
// helpers, default/null constant generation, and frontend lookup state.
// Ported from `naga-31.0.1/src/front/spv/{error,convert,null,mod}.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes, ManagedAutoMap } from "cap:col";

import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Bytes,
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    StorageAccess,
    MemoryDecorations,
    ResourceBinding,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    ImageDimension,
    StorageFormat,
    ImageClass,
    StructMember,
} from "./ir_types.cp";
import {
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    SubgroupOperation,
    CollectiveOperation,
    Expression,
} from "./ir_expr.cp";
import {
    ShaderStage,
    ConservativeDepth,
    EarlyDepthTest,
    Barrier,
    SwitchValue,
    SwitchCase,
    Block,
    Statement,
    FunctionArgument,
    FunctionResult,
    Function,
    EntryPoint,
    Module,
} from "./ir_stmt.cp";
import { UpgradedGlobals } from "./front_common.cp";
import { Layouter, Alignment } from "./proc_layouter.cp";
const spv = @import("./back_spv_defs.cp");

pub type Word = u32;
pub type MemberIndex = u32;
pub type BlockId = Word;
pub type BodyIndex = usize;

/// Zig error set propagated by all SPIR-V frontend operations.
pub const SpvParseError = error{
    InvalidHeader,
    InvalidWordCount,
    UnknownInstruction,
    UnknownCapability,
    UnsupportedInstruction,
    UnsupportedCapability,
    UnsupportedExtension,
    UnsupportedExtSet,
    UnsupportedExtInstSet,
    UnsupportedExtInst,
    UnsupportedType,
    UnsupportedExecutionModel,
    UnsupportedExecutionMode,
    UnsupportedStorageClass,
    UnsupportedImageDim,
    UnsupportedImageFormat,
    UnsupportedBuiltIn,
    UnsupportedControlFlow,
    UnsupportedBinaryOperator,
    UnsupportedRuntimeArrayStorageClass,
    UnsupportedMatrixStride,
    UnknownBinaryOperator,
    UnknownRelationalFunction,
    UnsupportedGroupOperation,
    InvalidParameter,
    InvalidOperandCount,
    InvalidOperand,
    InvalidId,
    InvalidDecoration,
    InvalidTypeWidth,
    InvalidSign,
    InvalidInnerType,
    InvalidVectorSize,
    InvalidAccessType,
    InvalidAccess,
    InvalidAccessIndex,
    InvalidIndexType,
    InvalidBinding,
    InvalidGlobalVar,
    InvalidImageExpression,
    InvalidImageDepthStorage,
    InvalidStorageImageWithoutFormat,
    InvalidImageBaseType,
    InvalidImage,
    InvalidAsType,
    InvalidVectorType,
    InconsistentComparisonSampling,
    WrongFunctionResultType,
    WrongFunctionArgumentType,
    MissingDecoration,
    BadString,
    IncompleteData,
    InvalidTerminator,
    InvalidEdgeClassification,
    ControlFlowGraphCycle,
    FunctionCallCycle,
    InvalidArraySize,
    InvalidBarrierScope,
    InvalidBarrierMemorySemantics,
    NonBindingArrayOfImageOrSamplers,
    SpecIdTooHigh,
    AtomicUpgradeError,
    HandleOverflow,
    OutOfMemory,
};

/// Logical layout phase of a SPIR-V module as defined by SPIR-V §2.4.
/// Mirrors `naga::front::spv::ModuleState`.
pub enum ModuleState: u8 {
    Empty = 0,
    Capability = 1,
    Extension = 2,
    ExtInstImport = 3,
    MemoryModel = 4,
    EntryPoint = 5,
    ExecutionMode = 6,
    Source = 7,
    Name = 8,
    ModuleProcessed = 9,
    Annotation = 10,
    Type = 11,
    Function = 12,

    fn order(): u8 {
        return _ as u8;
    }

    fn canAdvanceTo(next_state: ModuleState): bool {
        return _.order() <= next_state.order();
    }

    fn label(): string {
        return switch (_) {
            .Empty => "Empty",
            .Capability => "Capability",
            .Extension => "Extension",
            .ExtInstImport => "ExtInstImport",
            .MemoryModel => "MemoryModel",
            .EntryPoint => "EntryPoint",
            .ExecutionMode => "ExecutionMode",
            .Source => "Source",
            .Name => "Name",
            .ModuleProcessed => "ModuleProcessed",
            .Annotation => "Annotation",
            .Type => "Type",
            .Function => "Function",
        };
    }
}

/// Detailed SPIR-V frontend error payload.
/// Mirrors `naga::front::spv::Error`.
pub enum Error {
    InvalidHeader,
    InvalidWordCount,
    UnknownInstruction: u16,
    UnknownCapability: Word,
    UnsupportedInstruction: {
        state: ModuleState,
        op: spv.Op,
    },
    UnsupportedCapability: spv.Capability,
    UnsupportedExtension: string,
    UnsupportedExtSet: string,
    UnsupportedExtInstSet: Word,
    UnsupportedExtInst: Word,
    UnsupportedType: Handle(Type),
    UnsupportedExecutionModel: Word,
    UnsupportedExecutionMode: Word,
    UnsupportedStorageClass: Word,
    UnsupportedImageDim: Word,
    UnsupportedImageFormat: Word,
    UnsupportedBuiltIn: Word,
    UnsupportedControlFlow: Word,
    UnsupportedBinaryOperator: Word,
    UnsupportedRuntimeArrayStorageClass,
    UnsupportedMatrixStride: {
        stride: u32,
        columns: u8,
        rows: u8,
        width: u8,
    },
    UnknownBinaryOperator: spv.Op,
    UnknownRelationalFunction: spv.Op,
    UnsupportedGroupOperation: Word,
    InvalidParameter: spv.Op,
    InvalidOperandCount: {
        op: spv.Op,
        wc: u16,
    },
    InvalidOperand,
    InvalidId: Word,
    InvalidDecoration: Word,
    InvalidTypeWidth: Word,
    InvalidSign: Word,
    InvalidInnerType: Word,
    InvalidVectorSize: Word,
    InvalidAccessType: Word,
    InvalidAccess: Expression,
    InvalidAccessIndex: Word,
    InvalidIndexType: Word,
    InvalidBinding: Word,
    InvalidGlobalVar: Expression,
    InvalidImageExpression: Expression,
    InvalidImageDepthStorage,
    InvalidStorageImageWithoutFormat,
    InvalidImageBaseType: Handle(Type),
    InvalidImage: Handle(Type),
    InvalidAsType: Handle(Type),
    InvalidVectorType: Handle(Type),
    InconsistentComparisonSampling: Handle(GlobalVariable),
    WrongFunctionResultType: Word,
    WrongFunctionArgumentType: Word,
    MissingDecoration: spv.Decoration,
    BadString,
    IncompleteData,
    InvalidTerminator,
    InvalidEdgeClassification,
    ControlFlowGraphCycle: BlockId,
    FunctionCallCycle: Word,
    InvalidArraySize: Word,
    InvalidBarrierScope: Word,
    InvalidBarrierMemorySemantics: Word,
    NonBindingArrayOfImageOrSamplers,
    SpecIdTooHigh: u32,
    AtomicUpgradeError: string,

    /// Maps a detailed `Error` variant to its corresponding `SpvParseError` code.
    fn toParseError(): SpvParseError {
        return switch (_) {
            .InvalidHeader => error.InvalidHeader,
            .InvalidWordCount => error.InvalidWordCount,
            .UnknownInstruction => error.UnknownInstruction,
            .UnknownCapability => error.UnknownCapability,
            .UnsupportedInstruction => error.UnsupportedInstruction,
            .UnsupportedCapability => error.UnsupportedCapability,
            .UnsupportedExtension => error.UnsupportedExtension,
            .UnsupportedExtSet => error.UnsupportedExtSet,
            .UnsupportedExtInstSet => error.UnsupportedExtInstSet,
            .UnsupportedExtInst => error.UnsupportedExtInst,
            .UnsupportedType => error.UnsupportedType,
            .UnsupportedExecutionModel => error.UnsupportedExecutionModel,
            .UnsupportedExecutionMode => error.UnsupportedExecutionMode,
            .UnsupportedStorageClass => error.UnsupportedStorageClass,
            .UnsupportedImageDim => error.UnsupportedImageDim,
            .UnsupportedImageFormat => error.UnsupportedImageFormat,
            .UnsupportedBuiltIn => error.UnsupportedBuiltIn,
            .UnsupportedControlFlow => error.UnsupportedControlFlow,
            .UnsupportedBinaryOperator => error.UnsupportedBinaryOperator,
            .UnsupportedRuntimeArrayStorageClass => error.UnsupportedRuntimeArrayStorageClass,
            .UnsupportedMatrixStride => error.UnsupportedMatrixStride,
            .UnknownBinaryOperator => error.UnknownBinaryOperator,
            .UnknownRelationalFunction => error.UnknownRelationalFunction,
            .UnsupportedGroupOperation => error.UnsupportedGroupOperation,
            .InvalidParameter => error.InvalidParameter,
            .InvalidOperandCount => error.InvalidOperandCount,
            .InvalidOperand => error.InvalidOperand,
            .InvalidId => error.InvalidId,
            .InvalidDecoration => error.InvalidDecoration,
            .InvalidTypeWidth => error.InvalidTypeWidth,
            .InvalidSign => error.InvalidSign,
            .InvalidInnerType => error.InvalidInnerType,
            .InvalidVectorSize => error.InvalidVectorSize,
            .InvalidAccessType => error.InvalidAccessType,
            .InvalidAccess => error.InvalidAccess,
            .InvalidAccessIndex => error.InvalidAccessIndex,
            .InvalidIndexType => error.InvalidIndexType,
            .InvalidBinding => error.InvalidBinding,
            .InvalidGlobalVar => error.InvalidGlobalVar,
            .InvalidImageExpression => error.InvalidImageExpression,
            .InvalidImageDepthStorage => error.InvalidImageDepthStorage,
            .InvalidStorageImageWithoutFormat => error.InvalidStorageImageWithoutFormat,
            .InvalidImageBaseType => error.InvalidImageBaseType,
            .InvalidImage => error.InvalidImage,
            .InvalidAsType => error.InvalidAsType,
            .InvalidVectorType => error.InvalidVectorType,
            .InconsistentComparisonSampling => error.InconsistentComparisonSampling,
            .WrongFunctionResultType => error.WrongFunctionResultType,
            .WrongFunctionArgumentType => error.WrongFunctionArgumentType,
            .MissingDecoration => error.MissingDecoration,
            .BadString => error.BadString,
            .IncompleteData => error.IncompleteData,
            .InvalidTerminator => error.InvalidTerminator,
            .InvalidEdgeClassification => error.InvalidEdgeClassification,
            .ControlFlowGraphCycle => error.ControlFlowGraphCycle,
            .FunctionCallCycle => error.FunctionCallCycle,
            .InvalidArraySize => error.InvalidArraySize,
            .InvalidBarrierScope => error.InvalidBarrierScope,
            .InvalidBarrierMemorySemantics => error.InvalidBarrierMemorySemantics,
            .NonBindingArrayOfImageOrSamplers => error.NonBindingArrayOfImageOrSamplers,
            .SpecIdTooHigh => error.SpecIdTooHigh,
            .AtomicUpgradeError => error.AtomicUpgradeError,
        };
    }

    /// Formats a human-readable diagnostic message into an allocated string.
    fn emitToString(allocator: std.mem.Allocator): string! {
        return switch (_) {
            .InvalidHeader => try std.fmt.allocPrint(allocator, "spv: invalid header", .{}),
            .InvalidWordCount => try std.fmt.allocPrint(allocator, "spv: invalid word count", .{}),
            .UnknownInstruction(op) => try std.fmt.allocPrint(allocator, "spv: unknown instruction {d}", .{op}),
            .UnknownCapability(cap) => try std.fmt.allocPrint(allocator, "spv: unknown capability %{d}", .{cap}),
            .UnsupportedInstruction { state, op } => try std.fmt.allocPrint(allocator, "spv: unsupported instruction op={d} at {s}", .{ op.toWord(), state.label() }),
            .UnsupportedCapability(cap) => try std.fmt.allocPrint(allocator, "spv: unsupported capability {d}", .{cap.toWord()}),
            .UnsupportedExtension(ext) => try std.fmt.allocPrint(allocator, "spv: unsupported extension {s}", .{ext}),
            .UnsupportedExtSet(ext) => try std.fmt.allocPrint(allocator, "spv: unsupported extension set {s}", .{ext}),
            .UnsupportedExtInstSet(id) => try std.fmt.allocPrint(allocator, "spv: unsupported extension instantiation set %{d}", .{id}),
            .UnsupportedExtInst(id) => try std.fmt.allocPrint(allocator, "spv: unsupported extension instantiation %{d}", .{id}),
            .UnsupportedType(h) => try std.fmt.allocPrint(allocator, "spv: unsupported type #{d}", .{h.index()}),
            .UnsupportedExecutionModel(w) => try std.fmt.allocPrint(allocator, "spv: unsupported execution model %{d}", .{w}),
            .UnsupportedExecutionMode(w) => try std.fmt.allocPrint(allocator, "spv: unsupported execution mode %{d}", .{w}),
            .UnsupportedStorageClass(w) => try std.fmt.allocPrint(allocator, "spv: unsupported storage class %{d}", .{w}),
            .UnsupportedImageDim(w) => try std.fmt.allocPrint(allocator, "spv: unsupported image dimension %{d}", .{w}),
            .UnsupportedImageFormat(w) => try std.fmt.allocPrint(allocator, "spv: unsupported image format %{d}", .{w}),
            .UnsupportedBuiltIn(w) => try std.fmt.allocPrint(allocator, "spv: unsupported builtin %{d}", .{w}),
            .UnsupportedControlFlow(w) => try std.fmt.allocPrint(allocator, "spv: unsupported control flow %{d}", .{w}),
            .UnsupportedBinaryOperator(w) => try std.fmt.allocPrint(allocator, "spv: unsupported binary operator %{d}", .{w}),
            .UnsupportedRuntimeArrayStorageClass => try std.fmt.allocPrint(allocator, "spv: OpTypeRuntimeArray is supported in StorageBuffer storage class only", .{}),
            .UnsupportedMatrixStride { stride, columns, rows, width } => try std.fmt.allocPrint(allocator, "spv: unsupported matrix stride {d} for {d}x{d} matrix with width={d}", .{ stride, columns, rows, width }),
            .UnknownBinaryOperator(op) => try std.fmt.allocPrint(allocator, "spv: unknown binary operator {d}", .{op.toWord()}),
            .UnknownRelationalFunction(op) => try std.fmt.allocPrint(allocator, "spv: unknown relational function {d}", .{op.toWord()}),
            .UnsupportedGroupOperation(w) => try std.fmt.allocPrint(allocator, "spv: unsupported group operation %{d}", .{w}),
            .InvalidParameter(op) => try std.fmt.allocPrint(allocator, "spv: invalid parameter for op {d}", .{op.toWord()}),
            .InvalidOperandCount { op, wc } => try std.fmt.allocPrint(allocator, "spv: invalid operand count {d} for op {d}", .{ wc, op.toWord() }),
            .InvalidOperand => try std.fmt.allocPrint(allocator, "spv: invalid operand", .{}),
            .InvalidId(id) => try std.fmt.allocPrint(allocator, "spv: invalid id %{d}", .{id}),
            .InvalidDecoration(w) => try std.fmt.allocPrint(allocator, "spv: invalid decoration %{d}", .{w}),
            .InvalidTypeWidth(w) => try std.fmt.allocPrint(allocator, "spv: invalid type width %{d}", .{w}),
            .InvalidSign(w) => try std.fmt.allocPrint(allocator, "spv: invalid sign %{d}", .{w}),
            .InvalidInnerType(w) => try std.fmt.allocPrint(allocator, "spv: invalid inner type %{d}", .{w}),
            .InvalidVectorSize(w) => try std.fmt.allocPrint(allocator, "spv: invalid vector size %{d}", .{w}),
            .InvalidAccessType(w) => try std.fmt.allocPrint(allocator, "spv: invalid access type %{d}", .{w}),
            .InvalidAccess => try std.fmt.allocPrint(allocator, "spv: invalid access expression", .{}),
            .InvalidAccessIndex(w) => try std.fmt.allocPrint(allocator, "spv: invalid access index %{d}", .{w}),
            .InvalidIndexType(w) => try std.fmt.allocPrint(allocator, "spv: invalid index type %{d}", .{w}),
            .InvalidBinding(w) => try std.fmt.allocPrint(allocator, "spv: invalid binding %{d}", .{w}),
            .InvalidGlobalVar => try std.fmt.allocPrint(allocator, "spv: invalid global variable", .{}),
            .InvalidImageExpression => try std.fmt.allocPrint(allocator, "spv: invalid image/sampler expression", .{}),
            .InvalidImageDepthStorage => try std.fmt.allocPrint(allocator, "spv: image cannot be both depth and storage", .{}),
            .InvalidStorageImageWithoutFormat => try std.fmt.allocPrint(allocator, "spv: storage image without format is unsupported", .{}),
            .InvalidImageBaseType(h) => try std.fmt.allocPrint(allocator, "spv: invalid image base type #{d}", .{h.index()}),
            .InvalidImage(h) => try std.fmt.allocPrint(allocator, "spv: invalid image type #{d}", .{h.index()}),
            .InvalidAsType(h) => try std.fmt.allocPrint(allocator, "spv: invalid cast target type #{d}", .{h.index()}),
            .InvalidVectorType(h) => try std.fmt.allocPrint(allocator, "spv: invalid vector type #{d}", .{h.index()}),
            .InconsistentComparisonSampling(h) => try std.fmt.allocPrint(allocator, "spv: inconsistent comparison sampling on global #{d}", .{h.index()}),
            .WrongFunctionResultType(id) => try std.fmt.allocPrint(allocator, "spv: wrong function result type %{d}", .{id}),
            .WrongFunctionArgumentType(id) => try std.fmt.allocPrint(allocator, "spv: wrong function argument type %{d}", .{id}),
            .MissingDecoration(d) => try std.fmt.allocPrint(allocator, "spv: missing decoration {d}", .{d.toWord()}),
            .BadString => try std.fmt.allocPrint(allocator, "spv: bad literal string", .{}),
            .IncompleteData => try std.fmt.allocPrint(allocator, "spv: incomplete binary data", .{}),
            .InvalidTerminator => try std.fmt.allocPrint(allocator, "spv: invalid block terminator", .{}),
            .InvalidEdgeClassification => try std.fmt.allocPrint(allocator, "spv: invalid CFG edge classification", .{}),
            .ControlFlowGraphCycle(id) => try std.fmt.allocPrint(allocator, "spv: cycle detected in CFG at block %{d}", .{id}),
            .FunctionCallCycle(id) => try std.fmt.allocPrint(allocator, "spv: recursive function call %{d}", .{id}),
            .InvalidArraySize(id) => try std.fmt.allocPrint(allocator, "spv: invalid array size %{d}", .{id}),
            .InvalidBarrierScope(w) => try std.fmt.allocPrint(allocator, "spv: invalid barrier scope %{d}", .{w}),
            .InvalidBarrierMemorySemantics(w) => try std.fmt.allocPrint(allocator, "spv: invalid barrier memory semantics %{d}", .{w}),
            .NonBindingArrayOfImageOrSamplers => try std.fmt.allocPrint(allocator, "spv: non-binding array of images/samplers is unsupported", .{}),
            .SpecIdTooHigh(id) => try std.fmt.allocPrint(allocator, "spv: specialization constant ID {d} exceeds 65535", .{id}),
            .AtomicUpgradeError(msg) => try std.fmt.allocPrint(allocator, "spv: atomic upgrade error: {s}", .{msg}),
        };
    }
}

/// Configuration options for the SPIR-V frontend.
/// Mirrors `naga::front::spv::Options`.
pub struct Options {
    /// Flip Y coordinate of `BuiltIn.Position` to match Naga IR coordinate space.
    adjust_coordinate_space: bool = true,
    /// Only allow shaders using capabilities in `SUPPORTED_CAPABILITIES`.
    strict_capabilities: bool = true,
    /// Optional debug prefix for dumping block context state.
    block_ctx_dump_prefix: string? = null,

    static fn default(): Options {
        return Options{
            adjust_coordinate_space: true,
            strict_capabilities: true,
            block_ctx_dump_prefix: null,
        };
    }
}

/// Decoded SPIR-V instruction header (opcode + total word count including header word).
/// Mirrors `naga::front::spv::Instruction`.
pub struct Instruction {
    op: spv.Op,
    wc: u16,

    fn expect(count: u16): SpvParseError!void {
        if (_.wc == count) {
            return;
        }
        return error.InvalidOperandCount;
    }

    fn expectAtLeast(count: u16): SpvParseError!u16 {
        if (_.wc >= count) {
            return _.wc - count;
        }
        return error.InvalidOperandCount;
    }
}

/// Supported SPIR-V capabilities accepted under strict capability checking.
pub const SUPPORTED_CAPABILITIES: []const spv.Capability = &[
    .Shader,
    .VulkanMemoryModel,
    .ClipDistance,
    .CullDistance,
    .SampleRateShading,
    .DerivativeControl,
    .Matrix,
    .ImageQuery,
    .Sampled1D,
    .Image1D,
    .SampledCubeArray,
    .ImageCubeArray,
    .StorageImageExtendedFormats,
    .Int8,
    .Int16,
    .Int64,
    .Int64Atomics,
    .Float16,
    .AtomicFloat32AddEXT,
    .Float64,
    .Geometry,
    .MultiView,
    .StorageBuffer16BitAccess,
    .UniformAndStorageBuffer16BitAccess,
    .GroupNonUniform,
    .GroupNonUniformVote,
    .GroupNonUniformArithmetic,
    .GroupNonUniformBallot,
    .GroupNonUniformShuffle,
    .GroupNonUniformShuffleRelative,
    .RuntimeDescriptorArray,
    .StorageImageMultisample,
    .FragmentBarycentricKHR,
    .UniformBufferArrayDynamicIndexing,
    .StorageBufferArrayDynamicIndexing,
];

/// Supported SPIR-V extensions accepted by the frontend.
pub const SUPPORTED_EXTENSIONS: []const string = &[
    spv.EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS,
    spv.EXT_SPV_KHR_VULKAN_MEMORY_MODEL,
    spv.EXT_SPV_KHR_MULTIVIEW,
    spv.EXT_SPV_EXT_DESCRIPTOR_INDEXING,
    spv.EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_ADD,
    spv.EXT_SPV_KHR_16BIT_STORAGE,
    spv.EXT_SPV_KHR_NON_SEMANTIC_INFO,
    spv.EXT_SPV_KHR_FRAGMENT_SHADER_BARYCENTRIC,
];

pub fn isSupportedCapability(cap: spv.Capability): bool {
    for (c of SUPPORTED_CAPABILITIES) {
        if (c == cap) {
            return true;
        }
    }
    return false;
}

pub fn isSupportedExtension(ext: string): bool {
    for (e of SUPPORTED_EXTENSIONS) {
        if (std.mem.eql(u8, e, ext)) {
            return true;
        }
    }
    return false;
}

/// Bitflags extracted from SPIR-V memory/access decorations.
/// Mirrors `naga::front::spv::DecorationFlags`.
pub struct DecorationFlags {
    bits: u32 = 0,

    pub const EMPTY: DecorationFlags = DecorationFlags{ bits: 0 };
    pub const NON_READABLE: DecorationFlags = DecorationFlags{ bits: 0x1 };
    pub const NON_WRITABLE: DecorationFlags = DecorationFlags{ bits: 0x2 };
    pub const COHERENT: DecorationFlags = DecorationFlags{ bits: 0x4 };
    pub const VOLATILE: DecorationFlags = DecorationFlags{ bits: 0x8 };

    fn contains(other: DecorationFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: DecorationFlags): DecorationFlags {
        return DecorationFlags{ bits: _.bits | other.bits };
    }

    fn insert(*_, other: DecorationFlags) {
        _.bits |= other.bits;
    }

    fn toStorageAccess(): StorageAccess {
        let bits = StorageAccess.LOAD_STORE.bits;
        if (_.contains(DecorationFlags.NON_READABLE)) {
            bits &= ~StorageAccess.LOAD.bits;
        }
        if (_.contains(DecorationFlags.NON_WRITABLE)) {
            bits &= ~StorageAccess.STORE.bits;
        }
        return StorageAccess{ bits: bits };
    }

    fn toMemoryDecorations(): MemoryDecorations {
        let bits: u32 = 0;
        if (_.contains(DecorationFlags.COHERENT)) {
            bits |= MemoryDecorations.COHERENT.bits;
        }
        if (_.contains(DecorationFlags.VOLATILE)) {
            bits |= MemoryDecorations.VOLATILE.bits;
        }
        return MemoryDecorations{ bits: bits };
    }
}

/// Matrix memory layout order from `RowMajor` / `ColMajor` decorations.
pub enum Majority: u8 {
    Column = 0,
    Row = 1,
}

/// Accumulated SPIR-V annotations (`OpName`, `OpDecorate`, `OpMemberDecorate`) for an ID or member.
/// Mirrors `naga::front::spv::Decoration`.
pub struct Decoration {
    name: string? = null,
    built_in: Word? = null,
    location: Word? = null,
    index: Word? = null,
    desc_set: Word? = null,
    desc_index: Word? = null,
    specialization_constant_id: Word? = null,
    storage_buffer: bool = false,
    offset: Word? = null,
    array_stride: u32? = null,
    matrix_stride: u32? = null,
    matrix_major: Majority? = null,
    invariant: bool = false,
    interpolation: Interpolation? = null,
    sampling: Sampling? = null,
    flags: DecorationFlags = DecorationFlags.EMPTY,

    static fn empty(): Decoration {
        return Decoration{};
    }

    fn debugName(): string {
        return _.name ?? "?";
    }

    fn resourceBinding(): ResourceBinding? {
        if (group := _.desc_set) {
            if (binding := _.desc_index) {
                return ResourceBinding{ group: group, binding: binding };
            }
        }
        return null;
    }

    fn ioBinding(): SpvParseError!Binding {
        if (bi := _.built_in) {
            if (_.location == null) {
                const mapped = try mapBuiltIn(bi, _.invariant);
                return .BuiltIn(mapped);
            }
        }
        if (loc := _.location) {
            if (_.built_in == null) {
                if (idx := _.index) {
                    return .Location {
                        location: loc,
                        interpolation: null,
                        sampling: null,
                        blend_src: idx,
                        per_primitive: false,
                    };
                }
                return .Location {
                    location: loc,
                    interpolation: _.interpolation,
                    sampling: _.sampling,
                    blend_src: null,
                    per_primitive: false,
                };
            }
        }
        return error.MissingDecoration;
    }
}

/// Tracks whether an image/sampler handle is used for regular vs comparison sampling.
/// Mirrors `naga::front::spv::image::SamplingFlags`.
pub struct SamplingFlags {
    bits: u32 = 0,

    pub const EMPTY: SamplingFlags = SamplingFlags{ bits: 0 };
    pub const REGULAR: SamplingFlags = SamplingFlags{ bits: 0x1 };
    pub const COMPARISON: SamplingFlags = SamplingFlags{ bits: 0x2 };

    fn contains(other: SamplingFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn insert(*_, other: SamplingFlags) {
        _.bits |= other.bits;
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn isBoth(): bool {
        return _.contains(SamplingFlags.REGULAR) && _.contains(SamplingFlags.COMPARISON);
    }
}

/// Pair of image + sampler handles produced by `OpSampledImage`.
/// Mirrors `naga::front::spv::image::LookupSampledImage`.
pub struct LookupSampledImage {
    image: Handle(Expression),
    sampler: Handle(Expression),
}

/// Options controlling `parseImageSample` lowering.
/// Mirrors `naga::front::spv::image::SamplingOptions`.
pub struct SamplingOptions {
    project: bool = false,
    compare: bool = false,
    gather: bool = false,
}

/// Extra coordinate component carried alongside image coordinates.
/// Mirrors `naga::front::spv::image::ExtraCoordinate`.
pub enum ExtraCoordinate: u8 {
    ArrayLayer = 0,
    Projection = 1,
    Garbage = 2,
}

/// Result of extracting image coordinates and optional array index / projection.
pub struct ExtractedCoordinates {
    coordinate: Handle(Expression),
    array_index: Handle(Expression)? = null,
    projection: Handle(Expression)? = null,
}

/// Cached mapping from a SPIR-V type ID to a Naga `Handle(Type)` and optional base type ID.
/// Mirrors `naga::front::spv::LookupType`.
pub struct LookupType {
    handle: Handle(Type),
    base_id: Word? = null,
}

/// Distinguishes compile-time constants from specialization constants (`Override`).
pub enum SpvConstant {
    Constant: Handle(Constant),
    Override: Handle(Override),

    fn toExpr(): Expression {
        return switch (_) {
            .Constant(c) => .Constant(c),
            .Override(o) => .Override(o),
        };
    }
}

/// Cached mapping from a SPIR-V constant ID to its IR handle and SPIR-V type ID.
/// Mirrors `naga::front::spv::LookupConstant`.
pub struct LookupConstant {
    inner: SpvConstant,
    type_id: Word,
}

/// Classification of a module-scope SPIR-V variable.
pub enum SpvVariable {
    Global,
    Input: FunctionArgument,
    Output: FunctionResult,
}

/// Cached mapping from a SPIR-V variable ID to its IR global handle and type ID.
/// Mirrors `naga::front::spv::LookupVariable`.
pub struct LookupVariable {
    inner: SpvVariable,
    handle: Handle(GlobalVariable),
    type_id: Word,
}

/// Cached mapping from a SPIR-V SSA result ID to its Naga `Handle(Expression)`.
/// Mirrors `naga::front::spv::LookupExpression`.
pub struct LookupExpression {
    handle: Handle(Expression),
    type_id: Word,
    /// Block label ID that defines this expression (0 for globals/constants/params).
    block_id: BlockId,
}

/// Metadata for a struct member (type ID + row-major flag for matrices).
/// Mirrors `naga::front::spv::LookupMember`.
pub struct LookupMember {
    type_id: Word,
    row_major: bool = false,
}

/// Override state for loading row-major matrix chains.
/// Mirrors `naga::front::spv::LookupLoadOverride`.
pub enum LookupLoadOverride {
    Pending,
    Loaded: Handle(Expression),
}

/// Extended storage class separating Naga `AddressSpace` from entry-point `Input`/`Output`.
/// Mirrors `naga::front::spv::ExtendedClass`.
pub enum ExtendedClass {
    Global: AddressSpace,
    Input,
    Output,
}

/// Function type signature recorded from `OpTypeFunction`.
/// Mirrors `naga::front::spv::LookupFunctionType`.
pub struct LookupFunctionType {
    parameter_type_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    return_type_id: Word,

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parameter_type_ids.deinit();
    }
}

/// Parsed function record stored in `lookup_function`.
/// Mirrors `naga::front::spv::LookupFunction`.
pub struct LookupFunction {
    handle: Handle(Function),
    parameters_sampling: ManagedVec<SamplingFlags> = ManagedVec<SamplingFlags>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parameters_sampling.deinit();
    }
}

/// Entry point metadata accumulated from `OpEntryPoint` and `OpExecutionMode`.
/// Mirrors `naga::front::spv::EntryPoint`.
pub struct LookupEntryPoint {
    stage: ShaderStage,
    name: string,
    early_depth_test: EarlyDepthTest? = null,
    workgroup_size: [3]u32 = [0, 0, 0],
    variable_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.variable_ids.deinit();
    }
}

/// Deferred entry point paired with its SPIR-V function ID.
pub struct DeferredEntryPoint {
    entry_point: LookupEntryPoint,
    function_id: Word,
}

/// Key for `(struct_or_type_id, member_index)` decoration lookups.
pub struct MemberKey {
    id: Word,
    index: MemberIndex,
}

/// Key for `(Handle(Type), member_index)` member metadata lookups.
pub struct TypeMemberKey {
    ty_raw: u32,
    index: MemberIndex,

    static fn from(ty: Handle(Type), index: MemberIndex): TypeMemberKey {
        return TypeMemberKey{ ty_raw: ty.raw(), index: index };
    }
}

/// Directed edge in the module function call graph `(caller -> callee)`.
pub struct CallGraphEdge {
    caller: Word,
    callee: Word,
}

/// Switch case literal paired with its target body index.
pub struct SwitchCaseBody {
    value: i32,
    body_idx: BodyIndex,
}

/// Accumulated switch target group during `OpSwitch` decoding.
pub struct SwitchTargetGroup {
    target_id: Word,
    body_idx: BodyIndex,
    literals: ManagedVec<i32> = ManagedVec<i32>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.literals.deinit();
    }
}

/// Structured merge instruction parsed immediately prior to a block terminator.
pub enum MergeInstruction {
    SelectionMerge: {
        merge_block_id: BlockId,
        control: Word,
    },
    LoopMerge: {
        merge_block_id: BlockId,
        continuing_block_id: BlockId,
        control: Word,
    },
}

/// Classification of a SPIR-V block as a control-flow merge/continue target.
/// Mirrors `naga::front::spv::MergeBlockInformation`.
pub enum MergeBlockInformation: u8 {
    LoopMerge = 0,
    LoopContinue = 1,
    SelectionMerge = 2,
    SwitchMerge = 3,
}

/// Intermediate representation of a Naga `Statement` during CFG reconstruction.
/// Mirrors `naga::front::spv::BodyFragment`.
pub enum BodyFragment {
    BlockId: BlockId,
    If: {
        condition: Handle(Expression),
        accept: BodyIndex,
        reject: BodyIndex,
    },
    Loop: {
        body: BodyIndex,
        continuing: BodyIndex,
        break_if: Handle(Expression)?,
    },
    Switch: {
        selector: Handle(Expression),
        cases: ManagedVec<SwitchCaseBody>,
        default: BodyIndex,
    },
    Break,
    Continue,

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        switch (_.*) {
            .Switch => |*sw| sw.cases.deinit(),
            else => {},
        }
    }
}

/// Intermediate representation of a Naga `Block` with parent pointer in `BlockContext.bodies`.
/// Mirrors `naga::front::spv::Body`.
pub struct Body {
    parent: BodyIndex,
    data: ManagedVec<BodyFragment> = ManagedVec<BodyFragment>.init(std.heap.page_allocator),

    static fn withParent(parent: BodyIndex): Body {
        return Body{
            parent: parent,
            data: ManagedVec<BodyFragment>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*frag of _.data.items) {
            frag.deinit(allocator);
        }
        _.data.deinit();
    }
}

/// Single `(value_id, predecessor_block_id)` pair for an `OpPhi`.
pub struct PhiIncoming {
    expr_id: Word,
    block_id: BlockId,
}

/// Lowering record for an `OpPhi` node mapped to a synthetic `LocalVariable`.
/// Mirrors `naga::front::spv::PhiExpression`.
pub struct PhiExpression {
    local: Handle(LocalVariable),
    expressions: ManagedVec<PhiIncoming> = ManagedVec<PhiIncoming>.init(std.heap.page_allocator),

    static fn init(local: Handle(LocalVariable)): PhiExpression {
        return PhiExpression{
            local: local,
            expressions: ManagedVec<PhiIncoming>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.expressions.deinit();
    }
}

/// Anchor determining whether signedness is inferred from the result or operand type.
pub enum SignAnchor: u8 {
    Result = 0,
    Operand = 1,
}

/// Per-function block assembly context during SPIR-V function body parsing.
/// Mirrors `naga::front::spv::BlockContext`.
pub struct BlockContext {
    phis: ManagedVec<PhiExpression> = ManagedVec<PhiExpression>.init(std.heap.page_allocator),
    blocks: ManagedAutoMap<BlockId, Block> = ManagedAutoMap<BlockId, Block>.init(std.heap.page_allocator),
    body_for_label: ManagedAutoMap<BlockId, BodyIndex> = ManagedAutoMap<BlockId, BodyIndex>.init(std.heap.page_allocator),
    mergers: ManagedAutoMap<BlockId, MergeBlockInformation> = ManagedAutoMap<BlockId, MergeBlockInformation>.init(std.heap.page_allocator),
    bodies: ManagedVec<Body> = ManagedVec<Body>.init(std.heap.page_allocator),
    module: *Module,
    function_id: Word,
    expressions: *Arena(Expression),
    local_arena: *Arena(LocalVariable),
    arguments: []const FunctionArgument,
    parameter_sampling: []SamplingFlags,

    static fn init(
        allocator: std.mem.Allocator,
        module: *Module,
        function_id: Word,
        expressions: *Arena(Expression),
        local_arena: *Arena(LocalVariable),
        arguments: []const FunctionArgument,
        parameter_sampling: []SamplingFlags,
    ): SpvParseError!BlockContext {
        let bodies = ManagedVec<Body>.init(allocator);
        try bodies.push(Body.withParent(0));
        return BlockContext{
            phis: ManagedVec<PhiExpression>.init(allocator),
            blocks: ManagedAutoMap<BlockId, Block>.init(allocator),
            body_for_label: ManagedAutoMap<BlockId, BodyIndex>.init(allocator),
            mergers: ManagedAutoMap<BlockId, MergeBlockInformation>.init(allocator),
            bodies: bodies,
            module: module,
            function_id: function_id,
            expressions: expressions,
            local_arena: local_arena,
            arguments: arguments,
            parameter_sampling: parameter_sampling,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*phi of _.phis.items) {
            phi.deinit(allocator);
        }
        _.phis.deinit();
        let blk_slot: usize = 0;
        while (blk_slot < _.blocks.slotCount()) : (blk_slot += 1) {
            if (_.blocks.isOccupied(blk_slot)) {
                _.blocks.valuePtrAt(blk_slot).deinit(allocator);
            }
        }
        _.blocks.deinit();
        _.body_for_label.deinit();
        _.mergers.deinit();
        for (*body of _.bodies.items) {
            body.deinit(allocator);
        }
        _.bodies.deinit();
    }

    fn gctx(*_): *const UniqueArena(Type) {
        return &_.module.types;
    }
}

/// Generic lookup helper mirroring `naga::front::spv::LookupHelper`.
pub fn LookupHelper(comptime V: type): type {
    return struct {
        map: ManagedAutoMap<Word, V> = ManagedAutoMap<Word, V>.init(std.heap.page_allocator),

        const Self = @This();

        pub fn init(): Self {
            return Self{ map: ManagedAutoMap<Word, V>.init(std.heap.page_allocator) };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.map.deinit();
        }

        pub fn clear(*_) {
            _.map.clearRetainingCapacity();
        }

        pub fn put(*_, allocator: std.mem.Allocator, key: Word, val: V): SpvParseError!void {
            if (_.map.capacity() == 0) {
                _.map.alloc = allocator;
            }
            try _.map.put(key, val);
        }

        pub fn get(key: Word): V? {
            return _.map.get(key);
        }

        pub fn getPtr(*_, key: Word): (*V)? {
            return _.map.getPtr(key);
        }

        pub fn contains(key: Word): bool {
            return _.map.contains(key);
        }

        pub fn remove(*_, key: Word): V? {
            return _.map.fetchRemove(key);
        }

        pub fn lookup(key: Word): SpvParseError!V {
            if (v := _.map.get(key)) {
                return v;
            }
            return error.InvalidId;
        }

        pub fn lookupPtr(*_, key: Word): SpvParseError!*V {
            if (v := _.map.getPtr(key)) {
                return v;
            }
            return error.InvalidId;
        }
    };
}

/// Shared state for the SPIR-V frontend parser, containing the word stream,
/// layout tracker, lookup tables, and diagnostic error slot.
pub struct SpvFrontendState {
    allocator: std.mem.Allocator,
    words: []const Word,
    cursor: usize = 0,
    data_offset: usize = 0,
    state: ModuleState = .Empty,
    layouter: Layouter = Layouter.init(),
    temp_bytes: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    ext_glsl_id: Word? = null,
    ext_non_semantic_id: Word? = null,
    ext_debug_printf_id: Word? = null,
    future_decor: ManagedAutoMap<Word, Decoration> = ManagedAutoMap<Word, Decoration>.init(std.heap.page_allocator),
    future_member_decor: ManagedAutoMap<MemberKey, Decoration> = ManagedAutoMap<MemberKey, Decoration>.init(std.heap.page_allocator),
    lookup_member: ManagedAutoMap<TypeMemberKey, LookupMember> = ManagedAutoMap<TypeMemberKey, LookupMember>.init(std.heap.page_allocator),
    handle_sampling: ManagedAutoMap<u32, SamplingFlags> = ManagedAutoMap<u32, SamplingFlags>.init(std.heap.page_allocator),
    upgrade_atomics: UpgradedGlobals = UpgradedGlobals.init(),
    lookup_string: LookupHelper(string) = LookupHelper(string).init(),
    lookup_type: LookupHelper(LookupType) = LookupHelper(LookupType).init(),
    lookup_void_type: Word? = null,
    lookup_storage_buffer_types: ManagedAutoMap<u32, StorageAccess> = ManagedAutoMap<u32, StorageAccess>.init(std.heap.page_allocator),
    lookup_constant: LookupHelper(LookupConstant) = LookupHelper(LookupConstant).init(),
    lookup_variable: LookupHelper(LookupVariable) = LookupHelper(LookupVariable).init(),
    lookup_expression: LookupHelper(LookupExpression) = LookupHelper(LookupExpression).init(),
    lookup_load_override: LookupHelper(LookupLoadOverride) = LookupHelper(LookupLoadOverride).init(),
    lookup_sampled_image: LookupHelper(LookupSampledImage) = LookupHelper(LookupSampledImage).init(),
    lookup_function_type: LookupHelper(LookupFunctionType) = LookupHelper(LookupFunctionType).init(),
    lookup_function: LookupHelper(LookupFunction) = LookupHelper(LookupFunction).init(),
    lookup_entry_point: LookupHelper(LookupEntryPoint) = LookupHelper(LookupEntryPoint).init(),
    deferred_entry_points: ManagedVec<DeferredEntryPoint> = ManagedVec<DeferredEntryPoint>.init(std.heap.page_allocator),
    deferred_function_calls: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    dummy_functions: Arena(Function) = Arena(Function).init(),
    function_call_edges: ManagedVec<CallGraphEdge> = ManagedVec<CallGraphEdge>.init(std.heap.page_allocator),
    function_order: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    options: Options = Options.default(),
    switch_cases: ManagedVec<SwitchTargetGroup> = ManagedVec<SwitchTargetGroup>.init(std.heap.page_allocator),
    gl_per_vertex_builtin_access: ManagedVec<BuiltIn> = ManagedVec<BuiltIn>.init(std.heap.page_allocator),
    last_error: Error? = null,
    version_major: u8 = 1,
    version_minor: u8 = 0,
    bound: Word = 0,

    static fn init(allocator: std.mem.Allocator, words: []const Word, options: Options): SpvFrontendState {
        return SpvFrontendState{
            allocator: allocator,
            words: words,
            options: options,
            temp_bytes: OwnedBytes.init(allocator),
            future_decor: ManagedAutoMap<Word, Decoration>.init(allocator),
            future_member_decor: ManagedAutoMap<MemberKey, Decoration>.init(allocator),
            lookup_member: ManagedAutoMap<TypeMemberKey, LookupMember>.init(allocator),
            handle_sampling: ManagedAutoMap<u32, SamplingFlags>.init(allocator),
            lookup_storage_buffer_types: ManagedAutoMap<u32, StorageAccess>.init(allocator),
            deferred_entry_points: ManagedVec<DeferredEntryPoint>.init(allocator),
            deferred_function_calls: ManagedVec<Word>.init(allocator),
            function_call_edges: ManagedVec<CallGraphEdge>.init(allocator),
            function_order: ManagedVec<Word>.init(allocator),
            switch_cases: ManagedVec<SwitchTargetGroup>.init(allocator),
            gl_per_vertex_builtin_access: ManagedVec<BuiltIn>.init(allocator),
        };
    }

    fn deinit(*_) {
        const a = _.allocator;
        _.layouter.deinit(a);
        _.temp_bytes.deinit();
        _.future_decor.deinit();
        _.future_member_decor.deinit();
        _.lookup_member.deinit();
        _.handle_sampling.deinit();
        _.upgrade_atomics.deinit(a);
        _.lookup_string.deinit(a);
        _.lookup_type.deinit(a);
        _.lookup_storage_buffer_types.deinit();
        _.lookup_constant.deinit(a);
        _.lookup_variable.deinit(a);
        _.lookup_expression.deinit(a);
        _.lookup_load_override.deinit(a);
        _.lookup_sampled_image.deinit(a);
        let ft_slot: usize = 0;
        while (ft_slot < _.lookup_function_type.map.slotCount()) : (ft_slot += 1) {
            if (_.lookup_function_type.map.isOccupied(ft_slot)) {
                _.lookup_function_type.map.valuePtrAt(ft_slot).deinit(a);
            }
        }
        _.lookup_function_type.deinit(a);
        let fn_slot: usize = 0;
        while (fn_slot < _.lookup_function.map.slotCount()) : (fn_slot += 1) {
            if (_.lookup_function.map.isOccupied(fn_slot)) {
                _.lookup_function.map.valuePtrAt(fn_slot).deinit(a);
            }
        }
        _.lookup_function.deinit(a);
        let ep_slot: usize = 0;
        while (ep_slot < _.lookup_entry_point.map.slotCount()) : (ep_slot += 1) {
            if (_.lookup_entry_point.map.isOccupied(ep_slot)) {
                _.lookup_entry_point.map.valuePtrAt(ep_slot).deinit(a);
            }
        }
        _.lookup_entry_point.deinit(a);
        for (*dep of _.deferred_entry_points.items) {
            dep.entry_point.deinit(a);
        }
        _.deferred_entry_points.deinit();
        _.deferred_function_calls.deinit();
        for (*df of _.dummy_functions.sliceMut()) {
            df.deinit(a);
        }
        _.dummy_functions.deinit(a);
        _.function_call_edges.deinit();
        _.function_order.deinit();
        for (*sc of _.switch_cases.items) {
            sc.deinit(a);
        }
        _.switch_cases.deinit();
        _.gl_per_vertex_builtin_access.deinit();
    }

    fn fail(*_, err: Error): SpvParseError {
        _.last_error = err;
        return err.toParseError();
    }

    fn spanFrom(start_offset: usize): Span {
        return Span.fromRange(start_offset, _.data_offset);
    }

    fn spanFromWithOp(start_offset: usize): Span {
        const start: usize = if (start_offset >= 4) start_offset - 4 else 0;
        return Span.fromRange(start, _.data_offset);
    }

    fn hasMore(): bool {
        return _.cursor < _.words.len;
    }

    fn remainingWords(): usize {
        if (_.cursor >= _.words.len) {
            return 0;
        }
        return _.words.len - _.cursor;
    }

    fn next(*_): SpvParseError!Word {
        if (_.cursor >= _.words.len) {
            return _.fail(.IncompleteData);
        }
        const w = _.words[_.cursor];
        _.cursor += 1;
        _.data_offset += 4;
        return w;
    }

    fn nextInst(*_): SpvParseError!Instruction {
        const word = try _.next();
        const wc: u16 = u16(word >> 16);
        const opcode: u16 = u16(word & 0xFFFF);
        if (wc == 0) {
            return _.fail(.InvalidWordCount);
        }
        const op = opFromWord(Word(opcode));
        if (op == null) {
            return _.fail(.UnknownInstruction(opcode));
        }
        return Instruction{ op: op.?, wc: wc };
    }

    fn nextInstExpect(*_, inst: Instruction, expected: u16): SpvParseError!void {
        if (inst.wc != expected) {
            return _.fail(.InvalidOperandCount { op: inst.op, wc: inst.wc });
        }
    }

    fn nextInstExpectAtLeast(*_, inst: Instruction, min_wc: u16): SpvParseError!u16 {
        if (inst.wc < min_wc) {
            return _.fail(.InvalidOperandCount { op: inst.op, wc: inst.wc });
        }
        return inst.wc - min_wc;
    }

    fn skipWords(*_, count: u16): SpvParseError!void {
        let i: u16 = 0;
        while (i < count) {
            * = try _.next();
            i += 1;
        }
    }

    /// Reads a NUL-terminated UTF-8 literal string packed into little-endian SPIR-V words.
    /// Returns the owned string and the remaining word count in the instruction.
    fn nextString(*_, count: u16): SpvParseError!struct { text: string, remaining: u16 } {
        _.temp_bytes.clearRetainingCapacity();
        let rem = count;
        while (true) {
            if (rem == 0) {
                return _.fail(.BadString);
            }
            const word = try _.next();
            rem -= 1;
            const b0: u8 = u8(word & 0xFF);
            const b1: u8 = u8((word >> 8) & 0xFF);
            const b2: u8 = u8((word >> 16) & 0xFF);
            const b3: u8 = u8((word >> 24) & 0xFF);
            const bytes: [4]u8 = [b0, b1, b2, b3];
            let found_nul = false;
            for (b of bytes) {
                if (b == 0) {
                    found_nul = true;
                    break;
                }
                try _.temp_bytes.appendByte(b);
            }
            if (found_nul) {
                break;
            }
        }
        const owned = try unsafe { _.allocator.dupe(u8, _.temp_bytes.items) };
        return .{ text: owned, remaining: rem };
    }

    /// Advances the module state machine, failing if `next_state` violates SPIR-V section order.
    fn switchState(*_, next_state: ModuleState, op: spv.Op): SpvParseError!void {
        if (!_.state.canAdvanceTo(next_state)) {
            return _.fail(.UnsupportedInstruction { state: _.state, op: op });
        }
        _.state = next_state;
    }

    fn getOrCreateDecor(*_, id: Word): SpvParseError!*Decoration {
        if (existing := _.future_decor.getPtr(id)) {
            return existing;
        }
        try _.future_decor.put(id, Decoration.empty());
        return _.future_decor.getPtr(id).?;
    }

    fn getOrCreateMemberDecor(*_, id: Word, member_index: MemberIndex): SpvParseError!*Decoration {
        const key = MemberKey{ id: id, index: member_index };
        if (existing := _.future_member_decor.getPtr(key)) {
            return existing;
        }
        try _.future_member_decor.put(key, Decoration.empty());
        return _.future_member_decor.getPtr(key).?;
    }

    fn takeDecor(*_, id: Word): Decoration {
        if (val := _.future_decor.fetchRemove(id)) {
            return val;
        }
        return Decoration.empty();
    }

    fn takeMemberDecor(*_, id: Word, member_index: MemberIndex): Decoration {
        const key = MemberKey{ id: id, index: member_index };
        if (val := _.future_member_decor.fetchRemove(key)) {
            return val;
        }
        return Decoration.empty();
    }

    fn recordGlPerVertexAccess(*_, bi: BuiltIn): SpvParseError!void {
        for (existing of _.gl_per_vertex_builtin_access.items) {
            if (existing.eql(bi)) {
                return;
            }
        }
        try _.gl_per_vertex_builtin_access.push(bi);
    }

    fn hasGlPerVertexAccess(bi: BuiltIn): bool {
        for (existing of _.gl_per_vertex_builtin_access.items) {
            if (existing.eql(bi)) {
                return true;
            }
        }
        return false;
    }

    fn recordCallEdge(*_, caller: Word, callee: Word): SpvParseError!void {
        for (e of _.function_call_edges.items) {
            if (e.caller == caller && e.callee == callee) {
                return;
            }
        }
        try _.function_call_edges.push(CallGraphEdge{
            caller: caller,
            callee: callee,
        });
    }

    fn clearSwitchCases(*_) {
        for (*sc of _.switch_cases.items) {
            sc.deinit(_.allocator);
        }
        _.switch_cases.clearRetainingCapacity();
    }
}

// ============================================================================
// SPIR-V Word -> Enum Decoders (reusing `back_spv_defs.cp`)
// ============================================================================

/// Generic helper to decode a SPIR-V word into any `enum: Word` from `back_spv_defs.cp`.
pub fn enumFromWord(comptime E: type, word: Word): E? {
    return std.meta.intToEnum(E, word) catch null;
}

/// Decodes a SPIR-V opcode word into `spv.Op`.
pub fn opFromWord(word: Word): spv.Op? {
    return enumFromWord(spv.Op, word);
}

/// Decodes a SPIR-V capability word into `spv.Capability`.
pub fn capabilityFromWord(word: Word): spv.Capability? {
    return enumFromWord(spv.Capability, word);
}

/// Decodes a SPIR-V decoration word into `spv.Decoration`.
pub fn decorationFromWord(word: Word): spv.Decoration? {
    return enumFromWord(spv.Decoration, word);
}

/// Decodes a SPIR-V `BuiltIn` word into `spv.BuiltIn`.
pub fn builtInFromWord(word: Word): spv.BuiltIn? {
    return enumFromWord(spv.BuiltIn, word);
}

/// Decodes a SPIR-V `StorageClass` word.
pub fn storageClassFromWord(word: Word): spv.StorageClass? {
    return switch (word) {
        0 => .UniformConstant,
        1 => .Input,
        2 => .Uniform,
        3 => .Output,
        4 => .Workgroup,
        5 => .CrossWorkgroup,
        6 => .Private,
        7 => .Function,
        8 => .Generic,
        9 => .PushConstant,
        10 => .AtomicCounter,
        11 => .Image,
        12 => .StorageBuffer,
        5328 => .CallableDataKHR,
        5329 => .IncomingCallableDataKHR,
        5338 => .RayPayloadKHR,
        5339 => .HitAttributeKHR,
        5342 => .IncomingRayPayloadKHR,
        5343 => .ShaderRecordBufferKHR,
        5349 => .PhysicalStorageBuffer,
        5402 => .TaskPayloadWorkgroupEXT,
        else => null,
    };
}

/// Decodes a SPIR-V `Dim` word.
pub fn dimFromWord(word: Word): spv.Dim? {
    return switch (word) {
        0 => .Dim1D,
        1 => .Dim2D,
        2 => .Dim3D,
        3 => .DimCube,
        4 => .DimRect,
        5 => .DimBuffer,
        6 => .DimSubpassData,
        else => null,
    };
}

/// Decodes a SPIR-V `ImageFormat` word.
pub fn imageFormatFromWord(word: Word): spv.ImageFormat? {
    return switch (word) {
        0 => .Unknown,
        1 => .Rgba32f,
        2 => .Rgba16f,
        3 => .R32f,
        4 => .Rgba8,
        5 => .Rgba8Snorm,
        6 => .Rg32f,
        7 => .Rg16f,
        8 => .R11fG11fB10f,
        9 => .R16f,
        10 => .Rgba16,
        11 => .Rgb10A2,
        12 => .Rg16,
        13 => .Rg8,
        14 => .R16,
        15 => .R8,
        16 => .Rgba16Snorm,
        17 => .Rg16Snorm,
        18 => .Rg8Snorm,
        19 => .R16Snorm,
        20 => .R8Snorm,
        21 => .Rgba32i,
        22 => .Rgba16i,
        23 => .Rgba8i,
        24 => .R32i,
        25 => .Rg32i,
        26 => .Rg16i,
        27 => .Rg8i,
        28 => .R16i,
        29 => .R8i,
        30 => .Rgba32ui,
        31 => .Rgba16ui,
        32 => .Rgba8ui,
        33 => .R32ui,
        34 => .Rgb10a2ui,
        35 => .Rg32ui,
        36 => .Rg16ui,
        37 => .Rg8ui,
        38 => .R16ui,
        39 => .R8ui,
        40 => .R64ui,
        41 => .R64i,
        else => null,
    };
}

/// Decodes a SPIR-V `ExecutionModel` word.
pub fn executionModelFromWord(word: Word): spv.ExecutionModel? {
    return switch (word) {
        0 => .Vertex,
        1 => .TessellationControl,
        2 => .TessellationEvaluation,
        3 => .Geometry,
        4 => .Fragment,
        5 => .GLCompute,
        6 => .Kernel,
        5267 => .TaskNV,
        5268 => .MeshNV,
        5313 => .RayGenerationKHR,
        5314 => .IntersectionKHR,
        5315 => .AnyHitKHR,
        5316 => .ClosestHitKHR,
        5317 => .MissKHR,
        5318 => .CallableKHR,
        5364 => .TaskEXT,
        5365 => .MeshEXT,
        else => null,
    };
}

/// Decodes a SPIR-V `ExecutionMode` word.
pub fn executionModeFromWord(word: Word): spv.ExecutionMode? {
    return enumFromWord(spv.ExecutionMode, word);
}

/// Decodes a SPIR-V `AddressingModel` word.
pub fn addressingModelFromWord(word: Word): spv.AddressingModel? {
    return switch (word) {
        0 => .Logical,
        1 => .Physical32,
        2 => .Physical64,
        5348 => .PhysicalStorageBuffer64,
        else => null,
    };
}

/// Decodes a SPIR-V `MemoryModel` word.
pub fn memoryModelFromWord(word: Word): spv.MemoryModel? {
    return switch (word) {
        0 => .Simple,
        1 => .GLSL450,
        2 => .OpenCL,
        3 => .Vulkan,
        else => null,
    };
}

/// Decodes a SPIR-V `Scope` word.
pub fn scopeFromWord(word: Word): spv.Scope? {
    return switch (word) {
        0 => .CrossDevice,
        1 => .Device,
        2 => .Workgroup,
        3 => .Subgroup,
        4 => .Invocation,
        5 => .QueueFamily,
        6 => .ShaderCallKHR,
        else => null,
    };
}

/// Decodes a SPIR-V `GroupOperation` word.
pub fn groupOperationFromWord(word: Word): spv.GroupOperation? {
    return switch (word) {
        0 => .Reduce,
        1 => .InclusiveScan,
        2 => .ExclusiveScan,
        3 => .ClusteredReduce,
        4 => .PartitionedReduceNV,
        5 => .PartitionedInclusiveScanNV,
        6 => .PartitionedExclusiveScanNV,
        else => null,
    };
}

/// Decodes a GLSL.std.450 extended instruction opcode word.
pub fn glslStd450FromWord(word: Word): spv.GLSLstd450? {
    return enumFromWord(spv.GLSLstd450, word);
}

// ============================================================================
// SPIR-V -> Naga IR Conversion Helpers (`convert.rs`)
// ============================================================================

/// Maps a SPIR-V binary arithmetic/comparison/bitwise opcode to `BinaryOperator`.
pub fn mapBinaryOperator(op: spv.Op): SpvParseError!BinaryOperator {
    const res: BinaryOperator? = switch (op) {
        .IAdd | .FAdd => .Add,
        .ISub | .FSub => .Subtract,
        .IMul | .FMul => .Multiply,
        .UDiv | .SDiv | .FDiv => .Divide,
        .SRem | .UMod | .FRem | .FMod => .Modulo,
        .IEqual | .FOrdEqual | .FUnordEqual | .LogicalEqual => .Equal,
        .INotEqual | .FOrdNotEqual | .FUnordNotEqual | .LogicalNotEqual => .NotEqual,
        .ULessThan | .SLessThan | .FOrdLessThan | .FUnordLessThan => .Less,
        .ULessThanEqual | .SLessThanEqual | .FOrdLessThanEqual | .FUnordLessThanEqual => .LessEqual,
        .UGreaterThan | .SGreaterThan | .FOrdGreaterThan | .FUnordGreaterThan => .Greater,
        .UGreaterThanEqual | .SGreaterThanEqual | .FOrdGreaterThanEqual | .FUnordGreaterThanEqual => .GreaterEqual,
        .BitwiseOr => .InclusiveOr,
        .BitwiseXor => .ExclusiveOr,
        .BitwiseAnd => .And,
        .LogicalAnd => .LogicalAnd,
        .LogicalOr => .LogicalOr,
        .ShiftLeftLogical => .ShiftLeft,
        .ShiftRightLogical | .ShiftRightArithmetic => .ShiftRight,
        else => null,
    };
    if (res == null) {
        return error.UnknownBinaryOperator;
    }
    return res.?;
}

/// Maps a SPIR-V unary opcode to `UnaryOperator`.
pub fn mapUnaryOperator(op: spv.Op): UnaryOperator? {
    return switch (op) {
        .SNegate | .FNegate => .Negate,
        .LogicalNot => .LogicalNot,
        .Not => .BitwiseNot,
        else => null,
    };
}

/// Maps a SPIR-V relational opcode to `RelationalFunction`.
pub fn mapRelationalFun(op: spv.Op): SpvParseError!RelationalFunction {
    const res: RelationalFunction? = switch (op) {
        .All => .All,
        .Any => .Any,
        .IsNan => .IsNan,
        .IsInf => .IsInf,
        else => null,
    };
    if (res == null) {
        return error.UnknownRelationalFunction;
    }
    return res.?;
}

/// Maps a SPIR-V component count word (2, 3, or 4) to `VectorSize`.
pub fn mapVectorSize(word: Word): SpvParseError!VectorSize {
    if (vs := VectorSize.fromU32(word)) {
        return vs;
    }
    return error.InvalidVectorSize;
}

/// Maps a SPIR-V `Dim` word to Naga `ImageDimension`.
pub fn mapImageDim(word: Word): SpvParseError!ImageDimension {
    const dim = dimFromWord(word);
    if (dim == null) {
        return error.UnsupportedImageDim;
    }
    const res: ImageDimension? = switch (dim.?) {
        .Dim1D => .D1,
        .Dim2D => .D2,
        .Dim3D => .D3,
        .DimCube => .Cube,
        else => null,
    };
    if (res == null) {
        return error.UnsupportedImageDim;
    }
    return res.?;
}

/// Maps a SPIR-V `ImageFormat` word to Naga `StorageFormat`.
pub fn mapImageFormat(word: Word): SpvParseError!StorageFormat {
    const fmt = imageFormatFromWord(word);
    if (fmt == null) {
        return error.UnsupportedImageFormat;
    }
    const res: StorageFormat? = switch (fmt.?) {
        .R8 => .R8Unorm,
        .R8Snorm => .R8Snorm,
        .R8ui => .R8Uint,
        .R8i => .R8Sint,
        .R16 => .R16Unorm,
        .R16Snorm => .R16Snorm,
        .R16ui => .R16Uint,
        .R16i => .R16Sint,
        .R16f => .R16Float,
        .Rg8 => .Rg8Unorm,
        .Rg8Snorm => .Rg8Snorm,
        .Rg8ui => .Rg8Uint,
        .Rg8i => .Rg8Sint,
        .R32ui => .R32Uint,
        .R32i => .R32Sint,
        .R32f => .R32Float,
        .Rg16 => .Rg16Unorm,
        .Rg16Snorm => .Rg16Snorm,
        .Rg16ui => .Rg16Uint,
        .Rg16i => .Rg16Sint,
        .Rg16f => .Rg16Float,
        .Rgba8 => .Rgba8Unorm,
        .Rgba8Snorm => .Rgba8Snorm,
        .Rgba8ui => .Rgba8Uint,
        .Rgba8i => .Rgba8Sint,
        .Rgb10a2ui => .Rgb10a2Uint,
        .Rgb10A2 => .Rgb10a2Unorm,
        .R11fG11fB10f => .Rg11b10Ufloat,
        .R64ui => .R64Uint,
        .Rg32ui => .Rg32Uint,
        .Rg32i => .Rg32Sint,
        .Rg32f => .Rg32Float,
        .Rgba16 => .Rgba16Unorm,
        .Rgba16Snorm => .Rgba16Snorm,
        .Rgba16ui => .Rgba16Uint,
        .Rgba16i => .Rgba16Sint,
        .Rgba16f => .Rgba16Float,
        .Rgba32ui => .Rgba32Uint,
        .Rgba32i => .Rgba32Sint,
        .Rgba32f => .Rgba32Float,
        else => null,
    };
    if (res == null) {
        return error.UnsupportedImageFormat;
    }
    return res.?;
}

/// Converts a SPIR-V scalar bit-width word to Naga `Bytes` (bytes = bits >> 3).
pub fn mapWidth(word: Word): SpvParseError!Bytes {
    const raw: u32 = word;
    const bytes_u32: u32 = raw >> 3;
    if (bytes_u32 == 0 || bytes_u32 > 255 || (raw & 7) != 0) {
        return error.InvalidTypeWidth;
    }
    return Bytes(bytes_u32);
}

/// Maps a SPIR-V `BuiltIn` word and `invariant` flag to Naga `BuiltIn`.
pub fn mapBuiltIn(word: Word, invariant: bool): SpvParseError!BuiltIn {
    const bi = builtInFromWord(word);
    if (bi == null) {
        return error.UnsupportedBuiltIn;
    }
    const res: BuiltIn? = switch (bi.?) {
        .Position | .FragCoord => .Position { invariant: invariant },
        .ViewIndex => .ViewIndex,
        .BaseInstance => .BaseInstance,
        .BaseVertex => .BaseVertex,
        .ClipDistance => .ClipDistances,
        .CullDistance => .CullDistance,
        .InstanceIndex => .InstanceIndex,
        .PointSize => .PointSize,
        .VertexIndex => .VertexIndex,
        .DrawIndex => .DrawIndex,
        .FragDepth => .FragDepth,
        .PointCoord => .PointCoord,
        .FrontFacing => .FrontFacing,
        .PrimitiveId => .PrimitiveIndex,
        .BaryCoordKHR => .Barycentric { perspective: true },
        .BaryCoordNoPerspKHR => .Barycentric { perspective: false },
        .SampleId => .SampleIndex,
        .SampleMask => .SampleMask,
        .GlobalInvocationId => .GlobalInvocationId,
        .LocalInvocationId => .LocalInvocationId,
        .LocalInvocationIndex => .LocalInvocationIndex,
        .WorkgroupId => .WorkGroupId,
        .WorkgroupSize => .WorkGroupSize,
        .NumWorkgroups => .NumWorkGroups,
        .NumSubgroups => .NumSubgroups,
        .SubgroupId => .SubgroupId,
        .SubgroupSize => .SubgroupSize,
        .SubgroupLocalInvocationId => .SubgroupInvocationId,
        else => null,
    };
    if (res == null) {
        return error.UnsupportedBuiltIn;
    }
    return res.?;
}

/// Maps a SPIR-V `StorageClass` word to `ExtendedClass`.
pub fn mapStorageClass(word: Word): SpvParseError!ExtendedClass {
    const sc = storageClassFromWord(word);
    if (sc == null) {
        return error.UnsupportedStorageClass;
    }
    const res: ExtendedClass? = switch (sc.?) {
        .Function => .Global(.Function),
        .Input => .Input,
        .Output => .Output,
        .Private => .Global(.Private),
        .UniformConstant => .Global(.Handle),
        .StorageBuffer => .Global(.Storage { access: StorageAccess.LOAD_STORE }),
        .Uniform => .Global(.Uniform),
        .Workgroup => .Global(.WorkGroup),
        .PushConstant => .Global(.Immediate),
        else => null,
    };
    if (res == null) {
        return error.UnsupportedStorageClass;
    }
    return res.?;
}

/// Maps a SPIR-V `ExecutionModel` word to Naga `ShaderStage`.
pub fn mapExecutionModel(word: Word): SpvParseError!ShaderStage {
    const em = executionModelFromWord(word);
    if (em == null) {
        return error.UnsupportedExecutionModel;
    }
    const res: ShaderStage? = switch (em.?) {
        .Vertex => .Vertex,
        .Fragment => .Fragment,
        .GLCompute => .Compute,
        .TaskEXT | .TaskNV => .Task,
        .MeshEXT | .MeshNV => .Mesh,
        else => null,
    };
    if (res == null) {
        return error.UnsupportedExecutionModel;
    }
    return res.?;
}

/// Maps a SPIR-V `MemorySemantics` bitmask to Naga `Barrier` flags.
pub fn mapBarrierSemantics(semantics_word: Word): Barrier {
    const sem = spv.MemorySemantics{ bits: semantics_word };
    let bits: u32 = 0;
    if (sem.contains(spv.MemorySemantics.UNIFORM_MEMORY)) {
        bits |= Barrier.STORAGE.bits;
    }
    if (sem.contains(spv.MemorySemantics.SUBGROUP_MEMORY)) {
        bits |= Barrier.SUB_GROUP.bits;
    }
    if (sem.contains(spv.MemorySemantics.WORKGROUP_MEMORY)) {
        bits |= Barrier.WORK_GROUP.bits;
    }
    if (sem.contains(spv.MemorySemantics.IMAGE_MEMORY)) {
        bits |= Barrier.TEXTURE.bits;
    }
    return Barrier{ bits: bits };
}

/// Maps a SPIR-V `GroupOperation` word to Naga `CollectiveOperation`.
pub fn mapGroupOperation(word: Word): SpvParseError!CollectiveOperation {
    const gop = groupOperationFromWord(word);
    if (gop == null) {
        return error.UnsupportedGroupOperation;
    }
    const res: CollectiveOperation? = switch (gop.?) {
        .Reduce => .Reduce,
        .InclusiveScan => .InclusiveScan,
        .ExclusiveScan => .ExclusiveScan,
        else => null,
    };
    if (res == null) {
        return error.UnsupportedGroupOperation;
    }
    return res.?;
}

/// Maps a GLSL.std.450 extended opcode to a Naga `MathFunction` when directly representable.
pub fn mapGlslStd450Math(op: spv.GLSLstd450): MathFunction? {
    return switch (op) {
        .Round | .RoundEven => .Round,
        .Trunc => .Trunc,
        .FAbs | .SAbs => .Abs,
        .FSign | .SSign => .Sign,
        .Floor => .Floor,
        .Ceil => .Ceil,
        .Fract => .Fract,
        .Radians => .Radians,
        .Degrees => .Degrees,
        .Sin => .Sin,
        .Cos => .Cos,
        .Tan => .Tan,
        .Asin => .Asin,
        .Acos => .Acos,
        .Atan => .Atan,
        .Sinh => .Sinh,
        .Cosh => .Cosh,
        .Tanh => .Tanh,
        .Asinh => .Asinh,
        .Acosh => .Acosh,
        .Atanh => .Atanh,
        .Atan2 => .Atan2,
        .Pow => .Pow,
        .Exp => .Exp,
        .Log => .Log,
        .Exp2 => .Exp2,
        .Log2 => .Log2,
        .Sqrt => .Sqrt,
        .InverseSqrt => .InverseSqrt,
        .Determinant => .Determinant,
        .MatrixInverse => .Inverse,
        .ModfStruct => .Modf,
        .FMin | .UMin | .SMin | .NMin => .Min,
        .FMax | .UMax | .SMax | .NMax => .Max,
        .FClamp | .UClamp | .SClamp | .NClamp => .Clamp,
        .FMix => .Mix,
        .Step => .Step,
        .SmoothStep => .SmoothStep,
        .Fma => .Fma,
        .FrexpStruct => .Frexp,
        .Ldexp => .Ldexp,
        .PackSnorm4x8 => .Pack4x8snorm,
        .PackUnorm4x8 => .Pack4x8unorm,
        .PackSnorm2x16 => .Pack2x16snorm,
        .PackUnorm2x16 => .Pack2x16unorm,
        .PackHalf2x16 => .Pack2x16float,
        .UnpackSnorm2x16 => .Unpack2x16snorm,
        .UnpackUnorm2x16 => .Unpack2x16unorm,
        .UnpackHalf2x16 => .Unpack2x16float,
        .UnpackSnorm4x8 => .Unpack4x8snorm,
        .UnpackUnorm4x8 => .Unpack4x8unorm,
        .Length => .Length,
        .Distance => .Distance,
        .Cross => .Cross,
        .Normalize => .Normalize,
        .FaceForward => .FaceForward,
        .Reflect => .Reflect,
        .Refract => .Refract,
        .FindILsb => .FirstTrailingBit,
        .FindSMsb | .FindUMsb => .FirstLeadingBit,
        else => null,
    };
}

/// Maps a SPIR-V derivative opcode to `(DerivativeAxis, DerivativeControl)`.
pub fn mapDerivativeOp(op: spv.Op): struct { axis: DerivativeAxis, ctrl: DerivativeControl }? {
    return switch (op) {
        .DPdx => .{ axis: .X, ctrl: .None },
        .DPdy => .{ axis: .Y, ctrl: .None },
        .Fwidth => .{ axis: .Width, ctrl: .None },
        .DPdxFine => .{ axis: .X, ctrl: .Fine },
        .DPdyFine => .{ axis: .Y, ctrl: .Fine },
        .FwidthFine => .{ axis: .Width, ctrl: .Fine },
        .DPdxCoarse => .{ axis: .X, ctrl: .Coarse },
        .DPdyCoarse => .{ axis: .Y, ctrl: .Coarse },
        .FwidthCoarse => .{ axis: .Width, ctrl: .Coarse },
        else => null,
    };
}

/// Maps a SPIR-V non-compare atomic opcode to Naga `AtomicFunction`.
pub fn mapAtomicOp(op: spv.Op): AtomicFunction? {
    return switch (op) {
        .AtomicIAdd | .AtomicIIncrement | .AtomicFAddEXT => .Add,
        .AtomicISub | .AtomicIDecrement => .Subtract,
        .AtomicAnd => .And,
        .AtomicOr => .InclusiveOr,
        .AtomicXor => .ExclusiveOr,
        .AtomicSMin | .AtomicUMin => .Min,
        .AtomicSMax | .AtomicUMax => .Max,
        .AtomicExchange => .Exchange { compare: null },
        else => null,
    };
}

// ============================================================================
// Null / Default Built-In Constant Generation (`null.rs`) & Helpers
// ============================================================================

/// Creates a default value expression for an output built-in variable.
/// Mirrors `naga::front::spv::null::generate_default_built_in`.
pub fn generateDefaultBuiltIn(
    allocator: std.mem.Allocator,
    built_in: BuiltIn?,
    ty: Handle(Type),
    global_expressions: *Arena(Expression),
    span: Span,
): SpvParseError!Handle(Expression) {
    let expr: Expression = .ZeroValue(ty);
    if (bi := built_in) {
        switch (bi) {
            .Position => {
                const zero = try global_expressions.append(allocator, .Literal(.F32(0.0)), span);
                const one = try global_expressions.append(allocator, .Literal(.F32(1.0)), span);
                let comps = try unsafe { allocator.alloc(Handle(Expression), 4) };
                comps[0] = zero;
                comps[1] = zero;
                comps[2] = zero;
                comps[3] = one;
                expr = .Compose { ty: ty, components: comps };
            },
            .PointSize => {
                expr = .Literal(.F32(1.0));
            },
            .FragDepth => {
                expr = .Literal(.F32(0.0));
            },
            .SampleMask => {
                expr = .Literal(.U32(std.math.maxInt(u32)));
            },
            else => {
                expr = .ZeroValue(ty);
            },
        }
    }
    return try global_expressions.append(allocator, expr, span);
}

/// Creates a zero-valued constant expression for any Naga type.
pub fn generateZeroConstant(
    allocator: std.mem.Allocator,
    ty: Handle(Type),
    global_expressions: *Arena(Expression),
    span: Span,
): SpvParseError!Handle(Expression) {
    return try global_expressions.append(allocator, .ZeroValue(ty), span);
}

/// Returns true if `inner` (an image, sampler, or binding array thereof) can be
/// patched to support comparison sampling.
/// Mirrors `TypeInner::can_comparison_sample`.
pub fn canComparisonSample(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    return switch (inner) {
        .Image { class: img_class } => switch (img_class) {
            .Sampled { kind, multi } => kind == .Float && !multi,
            .Depth => true,
            else => false,
        },
        .Sampler => true,
        .BindingArray { base } => canComparisonSample(types.get(base).inner, types),
        else => false,
    };
}

/// Constructs an integer index literal matching `scalar` (I32 or U32).
/// Mirrors `naga::front::spv::next_block::make_index_literal`.
pub fn makeIndexLiteral(
    allocator: std.mem.Allocator,
    expressions: *Arena(Expression),
    index: u32,
    scalar: Scalar,
    span: Span,
): SpvParseError!Handle(Expression) {
    const lit: Literal = switch (scalar.kind) {
        .Sint => .I32(@bitCast(index)),
        .Uint => .U32(index),
        else => .U32(index),
    };
    return try expressions.append(allocator, .Literal(lit), span);
}

/// Evaluates a constant integer expression (literal or module constant) to `u32` if possible.
pub fn evalConstU32(
    expr_handle: Handle(Expression),
    expressions: *const Arena(Expression),
    module: *const Module,
): u32? {
    return switch (expressions.get(expr_handle)) {
        .Literal(lit) => switch (lit) {
            .U32(v) => v,
            .I32(v) => if (v >= 0) u32(v) else null,
            .U64(v) => if (v <= u64(std.math.maxInt(u32))) u32(v) else null,
            .I64(v) => if (v >= 0 && v <= i64(std.math.maxInt(u32))) u32(v) else null,
            else => null,
        },
        .Constant(ch) => blk: {
            const c = module.constants.get(ch);
            break :blk evalConstU32(c.init, &module.global_expressions, module);
        },
        .ZeroValue => 0,
        else => null,
    };
}

/// Evaluates a constant integer expression (literal or module constant) to `i32` if possible.
pub fn evalConstI32(
    expr_handle: Handle(Expression),
    expressions: *const Arena(Expression),
    module: *const Module,
): i32? {
    return switch (expressions.get(expr_handle)) {
        .Literal(lit) => switch (lit) {
            .I32(v) => v,
            .U32(v) => @bitCast(v),
            .I64(v) => i32(@truncate(v)),
            .U64(v) => i32(@bitCast(u32(@truncate(v)))),
            else => null,
        },
        .Constant(ch) => blk: {
            const c = module.constants.get(ch);
            break :blk evalConstI32(c.init, &module.global_expressions, module);
        },
        .ZeroValue => 0,
        else => null,
    };
}

/// Extracts the scalar component of a `TypeInner` (`Scalar`, `Vector`, `Matrix`, `Atomic`).
pub fn extractScalar(inner: TypeInner): Scalar? {
    return switch (inner) {
        .Scalar(s) => s,
        .Vector { scalar } => scalar,
        .Matrix { scalar } => scalar,
        .Atomic(s) => s,
        else => null,
    };
}

/// Converts a SPIR-V unsigned/signed 32-bit word pair into `f64` or `i64`/`u64`.
pub fn combineWordsToU64(lo: Word, hi: Word): u64 {
    return u64(lo) | (u64(hi) << 32);
}

/// Reinterprets a 32-bit SPIR-V word as IEEE 754 `f32`.
pub fn wordToF32(w: Word): f32 {
    return @bitCast(w);
}

/// Reinterprets a 64-bit word pair as IEEE 754 `f64`.
pub fn wordsToF64(lo: Word, hi: Word): f64 {
    const bits: u64 = combineWordsToU64(lo, hi);
    return @bitCast(bits);
}

/// Decodes IEEE 754 binary16 (low 16 bits of SPIR-V word) to `f32`.
pub fn wordToF16AsF32(w: Word): f32 {
    const bits: u16 = u16(w & 0xFFFF);
    const h: f16 = @bitCast(bits);
    return f32(h);
}

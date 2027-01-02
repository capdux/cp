// Validator flags, capabilities, type flags, analysis info structures, and error types.
// Ported from `naga-31.0.1/src/valid/{mod,type,analyzer,expression,function,interface}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span, WithSpan } from "./span.cp";
import { Handle, Arena, UniqueArena, HandleVec, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    AddressSpace,
    BuiltIn,
    Binding,
    StorageFormat,
    ResourceBinding,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
} from "./ir_expr.cp";
import { Function, ShaderStage, GlobalUse } from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { Alignment, LayoutError } from "./proc_layouter.cp";

/// Re-export `GlobalUse` for consumers importing from `valid_types.cp`.
pub type ValidGlobalUse = GlobalUse;

/// Validation pass control flags.
/// Mirrors `naga::valid::ValidationFlags`.
pub struct ValidationFlags {
    bits: u8 = 0x3F,

    pub const EMPTY: ValidationFlags = ValidationFlags{ bits: 0 };
    pub const EXPRESSIONS: ValidationFlags = ValidationFlags{ bits: 0x1 };
    pub const BLOCKS: ValidationFlags = ValidationFlags{ bits: 0x2 };
    pub const CONTROL_FLOW_UNIFORMITY: ValidationFlags = ValidationFlags{ bits: 0x4 };
    pub const STRUCT_LAYOUTS: ValidationFlags = ValidationFlags{ bits: 0x8 };
    pub const CONSTANTS: ValidationFlags = ValidationFlags{ bits: 0x10 };
    pub const BINDINGS: ValidationFlags = ValidationFlags{ bits: 0x20 };
    pub const ALL: ValidationFlags = ValidationFlags{ bits: 0x3F };

    static fn all(): ValidationFlags {
        return ValidationFlags.ALL;
    }

    static fn empty(): ValidationFlags {
        return ValidationFlags.EMPTY;
    }

    fn contains(other: ValidationFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: ValidationFlags): ValidationFlags {
        return ValidationFlags{ bits: _.bits | other.bits };
    }

    fn difference(other: ValidationFlags): ValidationFlags {
        return ValidationFlags{ bits: _.bits & ~other.bits };
    }

    fn eql(other: ValidationFlags): bool {
        return _.bits == other.bits;
    }
}

/// Allowed optional shader IR capabilities.
/// Mirrors `naga::valid::Capabilities`.
pub struct Capabilities {
    bits: u64 = 0,

    pub const EMPTY: Capabilities = Capabilities{ bits: 0 };
    pub const IMMEDIATES: Capabilities = Capabilities{ bits: 1 << 0 };
    pub const FLOAT64: Capabilities = Capabilities{ bits: 1 << 1 };
    pub const PRIMITIVE_INDEX: Capabilities = Capabilities{ bits: 1 << 2 };
    pub const TEXTURE_AND_SAMPLER_BINDING_ARRAY: Capabilities = Capabilities{ bits: 1 << 3 };
    pub const BUFFER_BINDING_ARRAY: Capabilities = Capabilities{ bits: 1 << 4 };
    pub const STORAGE_TEXTURE_BINDING_ARRAY: Capabilities = Capabilities{ bits: 1 << 5 };
    pub const STORAGE_BUFFER_BINDING_ARRAY: Capabilities = Capabilities{ bits: 1 << 6 };
    pub const CLIP_DISTANCES: Capabilities = Capabilities{ bits: 1 << 7 };
    pub const CULL_DISTANCE: Capabilities = Capabilities{ bits: 1 << 8 };
    pub const STORAGE_TEXTURE_16BIT_NORM_FORMATS: Capabilities = Capabilities{ bits: 1 << 9 };
    pub const MULTIVIEW: Capabilities = Capabilities{ bits: 1 << 10 };
    pub const EARLY_DEPTH_TEST: Capabilities = Capabilities{ bits: 1 << 11 };
    pub const MULTISAMPLED_SHADING: Capabilities = Capabilities{ bits: 1 << 12 };
    pub const RAY_QUERY: Capabilities = Capabilities{ bits: 1 << 13 };
    pub const DUAL_SOURCE_BLENDING: Capabilities = Capabilities{ bits: 1 << 14 };
    pub const CUBE_ARRAY_TEXTURES: Capabilities = Capabilities{ bits: 1 << 15 };
    pub const SHADER_INT64: Capabilities = Capabilities{ bits: 1 << 16 };
    pub const SUBGROUP: Capabilities = Capabilities{ bits: 1 << 17 };
    pub const SUBGROUP_BARRIER: Capabilities = Capabilities{ bits: 1 << 18 };
    pub const SUBGROUP_VERTEX_STAGE: Capabilities = Capabilities{ bits: 1 << 19 };
    pub const SHADER_INT64_ATOMIC_MIN_MAX: Capabilities = Capabilities{ bits: 1 << 20 };
    pub const SHADER_INT64_ATOMIC_ALL_OPS: Capabilities = Capabilities{ bits: 1 << 21 };
    pub const SHADER_FLOAT32_ATOMIC: Capabilities = Capabilities{ bits: 1 << 22 };
    pub const TEXTURE_ATOMIC: Capabilities = Capabilities{ bits: 1 << 23 };
    pub const TEXTURE_INT64_ATOMIC: Capabilities = Capabilities{ bits: 1 << 24 };
    pub const RAY_HIT_VERTEX_POSITION: Capabilities = Capabilities{ bits: 1 << 25 };
    pub const SHADER_FLOAT16: Capabilities = Capabilities{ bits: 1 << 26 };
    pub const TEXTURE_EXTERNAL: Capabilities = Capabilities{ bits: 1 << 27 };
    pub const SHADER_FLOAT16_IN_FLOAT32: Capabilities = Capabilities{ bits: 1 << 28 };
    pub const SHADER_BARYCENTRICS: Capabilities = Capabilities{ bits: 1 << 29 };
    pub const MESH_SHADER: Capabilities = Capabilities{ bits: 1 << 30 };
    pub const MESH_SHADER_POINT_TOPOLOGY: Capabilities = Capabilities{ bits: 1 << 31 };
    pub const TEXTURE_AND_SAMPLER_BINDING_ARRAY_NON_UNIFORM_INDEXING: Capabilities = Capabilities{ bits: 1 << 32 };
    pub const BUFFER_BINDING_ARRAY_NON_UNIFORM_INDEXING: Capabilities = Capabilities{ bits: 1 << 33 };
    pub const STORAGE_TEXTURE_BINDING_ARRAY_NON_UNIFORM_INDEXING: Capabilities = Capabilities{ bits: 1 << 34 };
    pub const STORAGE_BUFFER_BINDING_ARRAY_NON_UNIFORM_INDEXING: Capabilities = Capabilities{ bits: 1 << 35 };
    pub const COOPERATIVE_MATRIX: Capabilities = Capabilities{ bits: 1 << 36 };
    pub const PER_VERTEX: Capabilities = Capabilities{ bits: 1 << 37 };
    pub const RAY_TRACING_PIPELINE: Capabilities = Capabilities{ bits: 1 << 38 };
    pub const DRAW_INDEX: Capabilities = Capabilities{ bits: 1 << 39 };
    pub const MEMORY_DECORATION_COHERENT: Capabilities = Capabilities{ bits: 1 << 40 };
    pub const MEMORY_DECORATION_VOLATILE: Capabilities = Capabilities{ bits: 1 << 41 };
    pub const ALL: Capabilities = Capabilities{ bits: 0x0000_03FF_FFFF_FFFF };

    static fn all(): Capabilities {
        return Capabilities.ALL;
    }

    static fn empty(): Capabilities {
        return Capabilities.EMPTY;
    }

    fn contains(other: Capabilities): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: Capabilities): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: Capabilities): Capabilities {
        return Capabilities{ bits: _.bits | other.bits };
    }

    fn eql(other: Capabilities): bool {
        return _.bits == other.bits;
    }
}

/// Classification flags computed for each `Type` in a `Module`.
/// Mirrors `naga::valid::TypeFlags`.
pub struct TypeFlags {
    bits: u16 = 0,

    pub const EMPTY: TypeFlags = TypeFlags{ bits: 0 };
    pub const DATA: TypeFlags = TypeFlags{ bits: 1 << 0 };
    pub const SIZED: TypeFlags = TypeFlags{ bits: 1 << 1 };
    pub const COPY: TypeFlags = TypeFlags{ bits: 1 << 2 };
    pub const IO_SHAREABLE: TypeFlags = TypeFlags{ bits: 1 << 3 };
    pub const HOST_SHAREABLE: TypeFlags = TypeFlags{ bits: 1 << 4 };
    pub const ARGUMENT: TypeFlags = TypeFlags{ bits: 1 << 5 };
    pub const CONSTRUCTIBLE: TypeFlags = TypeFlags{ bits: 1 << 6 };
    pub const CREATION_RESOLVED: TypeFlags = TypeFlags{ bits: 1 << 7 };
    pub const CONTAINS_ATOMIC: TypeFlags = TypeFlags{ bits: 1 << 8 };
    pub const CONTAINS_OVERRIDE: TypeFlags = TypeFlags{ bits: 1 << 9 };

    fn contains(other: TypeFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: TypeFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: TypeFlags): TypeFlags {
        return TypeFlags{ bits: _.bits | other.bits };
    }

    fn intersection(other: TypeFlags): TypeFlags {
        return TypeFlags{ bits: _.bits & other.bits };
    }

    fn difference(other: TypeFlags): TypeFlags {
        return TypeFlags{ bits: _.bits & ~other.bits };
    }

    fn insert(*_, other: TypeFlags) {
        _.bits |= other.bits;
    }

    fn remove(*_, other: TypeFlags) {
        _.bits &= ~other.bits;
    }
}

/// Bitset of shader stages compatible with a function or operation.
/// Mirrors `naga::valid::ShaderStages`.
pub struct ShaderStages {
    bits: u16 = 0x1FF,

    pub const EMPTY: ShaderStages = ShaderStages{ bits: 0 };
    pub const VERTEX: ShaderStages = ShaderStages{ bits: 1 << 0 };
    pub const FRAGMENT: ShaderStages = ShaderStages{ bits: 1 << 1 };
    pub const COMPUTE: ShaderStages = ShaderStages{ bits: 1 << 2 };
    pub const TASK: ShaderStages = ShaderStages{ bits: 1 << 3 };
    pub const MESH: ShaderStages = ShaderStages{ bits: 1 << 4 };
    pub const RAY_GENERATION: ShaderStages = ShaderStages{ bits: 1 << 5 };
    pub const ANY_HIT: ShaderStages = ShaderStages{ bits: 1 << 6 };
    pub const CLOSEST_HIT: ShaderStages = ShaderStages{ bits: 1 << 7 };
    pub const MISS: ShaderStages = ShaderStages{ bits: 1 << 8 };
    pub const COMPUTE_LIKE: ShaderStages = ShaderStages{ bits: (1 << 2) | (1 << 3) | (1 << 4) };
    pub const ALL: ShaderStages = ShaderStages{ bits: 0x1FF };

    static fn fromStage(stage: ShaderStage): ShaderStages {
        return ShaderStages{ bits: u16(1) << u4(stage as u8) };
    }

    fn contains(other: ShaderStages): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersection(other: ShaderStages): ShaderStages {
        return ShaderStages{ bits: _.bits & other.bits };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }
}

/// Operations that require uniform control flow.
/// Mirrors `naga::valid::UniformityRequirements`.
pub struct UniformityRequirements {
    bits: u8 = 0,

    pub const EMPTY: UniformityRequirements = UniformityRequirements{ bits: 0 };
    pub const WORK_GROUP_BARRIER: UniformityRequirements = UniformityRequirements{ bits: 1 << 0 };
    pub const DERIVATIVE: UniformityRequirements = UniformityRequirements{ bits: 1 << 1 };
    pub const IMPLICIT_LEVEL: UniformityRequirements = UniformityRequirements{ bits: 1 << 2 };
    pub const SUBGROUP_OPERATION: UniformityRequirements = UniformityRequirements{ bits: 1 << 3 };
    pub const SUBGROUP_BARRIER: UniformityRequirements = UniformityRequirements{ bits: 1 << 4 };

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn intersects(other: UniformityRequirements): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: UniformityRequirements): UniformityRequirements {
        return UniformityRequirements{ bits: _.bits | other.bits };
    }

    fn insert(*_, other: UniformityRequirements) {
        _.bits |= other.bits;
    }
}

/// Uniformity analysis state for a function or block.
/// Mirrors `naga::valid::Uniformity`.
pub struct Uniformity {
    /// Non-uniform result expression, if any.
    non_uniform_result: Handle(Expression)? = null,
    /// Control-flow uniformity requirements accumulated in this scope.
    requirements: UniformityRequirements = UniformityRequirements.EMPTY,

    static fn uniform(): Uniformity {
        return Uniformity{
            non_uniform_result: null,
            requirements: UniformityRequirements.EMPTY,
        };
    }

    fn isUniform(): bool {
        return _.non_uniform_result == null;
    }
}

/// Per-expression analysis metadata stored in `FunctionInfo`.
/// Mirrors `naga::valid::ExpressionInfo`.
pub struct ExpressionInfo {
    /// Resolved type of the expression.
    ty: TypeResolution,
    /// Number of references to this expression (used for baking decisions in backends).
    ref_count: usize = 0,
    /// First non-uniform subexpression affecting this expression, if any.
    non_uniform_result: Handle(Expression)? = null,
    /// Whether this expression has been explicitly emitted via `Statement.Emit`.
    emitted: bool = false,
}

/// A sampled image + sampler pair observed during function analysis.
pub struct SamplingKey {
    image: Handle(GlobalVariable),
    sampler: Handle(GlobalVariable),

    fn eql(other: SamplingKey): bool {
        return _.image.eql(other.image) && _.sampler.eql(other.sampler);
    }
}

/// Analysis results for a single `Function` or `EntryPoint`.
/// Mirrors `naga::valid::FunctionInfo`.
pub struct FunctionInfo {
    available_stages: ShaderStages = ShaderStages.ALL,
    uniformity: Uniformity = Uniformity.uniform(),
    may_kill: bool = false,
    sampling_set: ManagedVec<SamplingKey> = ManagedVec<SamplingKey>.init(std.heap.page_allocator),
    global_uses: ManagedVec<GlobalUse> = ManagedVec<GlobalUse>.init(std.heap.page_allocator),
    expressions: ManagedVec<ExpressionInfo> = ManagedVec<ExpressionInfo>.init(std.heap.page_allocator),
    dual_source_blending: bool = false,

    static fn init(): FunctionInfo {
        return FunctionInfo{
            available_stages: ShaderStages.ALL,
            uniformity: Uniformity.uniform(),
            may_kill: false,
            sampling_set: ManagedVec<SamplingKey>.init(std.heap.page_allocator),
            global_uses: ManagedVec<GlobalUse>.init(std.heap.page_allocator),
            expressions: ManagedVec<ExpressionInfo>.init(std.heap.page_allocator),
            dual_source_blending: false,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.sampling_set.deinit();
        _.global_uses.deinit();
        _.expressions.deinit();
    }

    fn getExpressionType(handle: Handle(Expression)): TypeResolution {
        return _.expressions.items[handle.index()].ty;
    }

    fn getExpressionRefCount(handle: Handle(Expression)): usize {
        return _.expressions.items[handle.index()].ref_count;
    }

    fn getGlobalUse(handle: Handle(GlobalVariable)): GlobalUse {
        const idx = handle.index();
        if (idx < _.global_uses.items.len) {
            return _.global_uses.items[idx];
        }
        return GlobalUse.EMPTY;
    }

    fn addSamplingPair(*_, allocator: std.mem.Allocator, key: SamplingKey): void! {
        * = allocator;
        for (existing of _.sampling_set.items) {
            if (existing.eql(key)) {
                return;
            }
        }
        try _.sampling_set.push(key);
    }
}

/// Complete validated metadata for a `Module`, returned by `Validator.validate`.
/// Mirrors `naga::valid::ModuleInfo`.
pub struct ModuleInfo {
    type_flags: HandleVec(Type, TypeFlags) = HandleVec(Type, TypeFlags).init(),
    functions: HandleVec(Function, FunctionInfo) = HandleVec(Function, FunctionInfo).init(),
    entry_points: ManagedVec<FunctionInfo> = ManagedVec<FunctionInfo>.init(std.heap.page_allocator),
    const_expression_types: HandleVec(Expression, TypeResolution) = HandleVec(Expression, TypeResolution).init(),

    static fn init(): ModuleInfo {
        return ModuleInfo{
            type_flags: HandleVec(Type, TypeFlags).init(),
            functions: HandleVec(Function, FunctionInfo).init(),
            entry_points: ManagedVec<FunctionInfo>.init(std.heap.page_allocator),
            const_expression_types: HandleVec(Expression, TypeResolution).init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*fi of _.functions.sliceMut()) {
            fi.deinit(allocator);
        }
        for (*ep of _.entry_points.items) {
            ep.deinit(allocator);
        }
        _.type_flags.deinit(allocator);
        _.functions.deinit(allocator);
        _.entry_points.deinit();
        _.const_expression_types.deinit(allocator);
    }

    fn getTypeFlags(handle: Handle(Type)): TypeFlags {
        return _.type_flags.get(handle);
    }

    fn getFunctionInfo(*_, handle: Handle(Function)): *const FunctionInfo {
        return _.functions.getConstPtr(handle);
    }

    fn getEntryPointInfo(*_, index: usize): *const FunctionInfo {
        return &_.entry_points.items[index];
    }

    fn getConstExpressionType(handle: Handle(Expression)): TypeResolution {
        return _.const_expression_types.get(handle);
    }
}

/// Type validation error details.
/// Mirrors `naga::valid::TypeError`.
pub enum TypeError {
    InvalidWidth: Scalar,
    InvalidPointerBase: Handle(Type),
    InvalidArrayBaseType: Handle(Type),
    InvalidArraySize,
    InvalidArrayStride: {
        stride: u32,
        min_stride: u32,
    },
    EmptyStruct,
    InvalidStructMemberType: {
        member: u32,
        ty: Handle(Type),
    },
    InvalidStructMemberOffset: {
        member: u32,
        offset: u32,
        expected_min: u32,
    },
    UnalignedStructMember: {
        member: u32,
        alignment: Alignment,
    },
    UnsizedStructMember: u32,
    MissingCapability: Capabilities,
    InvalidMatrixScalar: Scalar,
    InvalidAtomicScalar: Scalar,
    InvalidStorageTextureFormat: StorageFormat,
    LayoutError: LayoutError,
}

/// Expression validation error details.
/// Mirrors `naga::valid::ExpressionError`.
pub enum ExpressionError {
    DoesntExist,
    NotInScope,
    InvalidBaseType: Handle(Expression),
    InvalidIndexType: Handle(Expression),
    NegativeIndex: i64,
    IndexOutOfBounds: {
        index: u32,
        len: u32,
    },
    InvalidUnaryOperandType: {
        op: UnaryOperator,
        expr: Handle(Expression),
    },
    InvalidBinaryOperandTypes: {
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
    },
    InvalidSelectTypes,
    InvalidSwizzleSize,
    InvalidSwizzleComponent,
    InvalidCastArgument,
    InvalidBitcastArgument,
    InvalidLoadPointer: Handle(Expression),
    InvalidImageOperand: Handle(Expression),
    InvalidMathArgument: {
        fun: MathFunction,
        arg: Handle(Expression),
    },
    InvalidRelationalArgument: Handle(Expression),
    InvalidComposeLength: {
        expected: usize,
        actual: usize,
    },
    InvalidComposeComponent: usize,
    NonFiniteLiteral,
    UnsupportedAbstractType,
    MissingCapability: Capabilities,
}

/// Function validation error details.
/// Mirrors `naga::valid::FunctionError`.
pub enum FunctionError {
    Expression: {
        handle: Handle(Expression),
        err: ExpressionError,
    },
    ExpressionAlreadyInScope: Handle(Expression),
    LocalVariable: {
        handle: Handle(LocalVariable),
        reason: string,
    },
    NonUniformControlFlow: UniformityRequirements,
    InvalidReturnType,
    MissingReturn,
    InvalidIfType: Handle(Expression),
    InvalidSwitchType: Handle(Expression),
    ConflictingSwitchCase,
    MissingDefaultSwitchCase,
    InvalidStorePointer: Handle(Expression),
    InvalidStoreValue: Handle(Expression),
    InvalidStoreAddressSpace: AddressSpace,
    InvalidCallTarget: Handle(Function),
    InvalidCallArgumentCount: {
        expected: usize,
        actual: usize,
    },
    InvalidCallArgumentType: usize,
    InvalidBarrier,
    BreakOutsideLoopOrSwitch,
    ContinueOutsideLoop,
    ReturnInContinuing,
    KillInContinuing,
    MissingCapability: Capabilities,
}

/// Global variable validation error details.
/// Mirrors `naga::valid::GlobalVariableError`.
pub enum GlobalVariableError {
    InvalidType: Handle(Type),
    InvalidAddressSpace: AddressSpace,
    MissingBinding,
    InvalidBinding: ResourceBinding,
    DuplicateBinding: ResourceBinding,
    InitializerNotAllowed,
    InitializerTypeMismatch,
    MultipleImmediateVariables,
    MissingCapability: Capabilities,
}

/// Entry point interface validation error details.
/// Mirrors `naga::valid::EntryPointError`.
pub enum EntryPointError {
    DuplicateName: string,
    InvalidWorkgroupSize: [3]u32,
    MissingBinding,
    DuplicateBuiltIn: BuiltIn,
    DuplicateLocation: u32,
    InvalidBuiltInForStage: {
        builtin: BuiltIn,
        stage: ShaderStage,
    },
    InvalidInterpolation,
    StageNotSupported,
    Function: FunctionError,
    MissingCapability: Capabilities,
}

/// Top-level validation error returned by `Validator.validate`.
/// Mirrors `naga::valid::ValidationError`.
pub enum ValidationError {
    Type: {
        handle: Handle(Type),
        err: TypeError,
    },
    Constant: {
        handle: Handle(Constant),
        reason: string,
    },
    Override: {
        handle: Handle(Override),
        reason: string,
    },
    GlobalVariable: {
        handle: Handle(GlobalVariable),
        err: GlobalVariableError,
    },
    Function: {
        handle: Handle(Function),
        err: FunctionError,
    },
    EntryPoint: {
        stage: ShaderStage,
        name: string,
        err: EntryPointError,
    },
    InvalidHandle: string,
}

/// Error set for `Validator.validate`.
pub err ValidationErr {
    InvalidType,
    InvalidConstant,
    InvalidOverride,
    InvalidGlobalVariable,
    InvalidFunction,
    InvalidEntryPoint,
    InvalidHandle,
    MissingCapability,
    OutOfMemory,
}

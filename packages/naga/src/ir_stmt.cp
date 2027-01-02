// Naga IR statements, blocks, functions, entry points, diagnostic filters, special types, and Module.
// Ported from `naga-31.0.1/src/ir/mod.rs`, `src/ir/block.rs`, and `src/diagnostic_filter.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    VectorSize,
    Binding,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    AtomicFunction,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
    CooperativeData,
    FunctionRef,
} from "./ir_expr.cp";

/// Shader pipeline stage.
/// Mirrors `naga::ShaderStage`.
pub enum ShaderStage: u8 {
    Vertex = 0,
    Fragment = 1,
    Compute = 2,
    Task = 3,
    Mesh = 4,
    RayGeneration = 5,
    AnyHit = 6,
    ClosestHit = 7,
    Miss = 8,

    fn isRayTracing(): bool {
        return switch (_) {
            .RayGeneration | .AnyHit | .ClosestHit | .Miss => true,
            else => false,
        };
    }

    fn computeLike(): bool {
        return _ == .Compute || _ == .Task || _ == .Mesh;
    }

    fn toWgslAttribute(): string {
        return switch (_) {
            .Vertex => "vertex",
            .Fragment => "fragment",
            .Compute => "compute",
            .Task => "task",
            .Mesh => "mesh",
            .RayGeneration => "ray_generation",
            .AnyHit => "any_hit",
            .ClosestHit => "closest_hit",
            .Miss => "miss",
        };
    }
}

/// Conservative depth modifier for fragment shaders.
/// Mirrors `naga::ConservativeDepth`.
pub enum ConservativeDepth: u8 {
    GreaterEqual = 0,
    LessEqual = 1,
    Unchanged = 2,
}

/// Early depth/stencil test policy for fragment shaders.
/// Mirrors `naga::EarlyDepthTest`.
pub enum EarlyDepthTest {
    Force,
    Allow: { conservative: ConservativeDepth },
}

/// Memory/execution barrier flags.
/// Mirrors `naga::Barrier`.
pub struct Barrier {
    bits: u32 = 0,

    pub const EMPTY: Barrier = Barrier{ bits: 0 };
    pub const STORAGE: Barrier = Barrier{ bits: 1 << 0 };
    pub const WORK_GROUP: Barrier = Barrier{ bits: 1 << 1 };
    pub const SUB_GROUP: Barrier = Barrier{ bits: 1 << 2 };
    pub const TEXTURE: Barrier = Barrier{ bits: 1 << 3 };
    pub const ALL: Barrier = Barrier{ bits: 0xF };

    static fn fromBits(bits: u32): Barrier {
        return Barrier{ bits: bits & 0xF };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: Barrier): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: Barrier): Barrier {
        return Barrier{ bits: _.bits | other.bits };
    }

    fn eql(other: Barrier): bool {
        return _.bits == other.bits;
    }
}

/// Global variable usage flags (read/write/query/atomic).
/// Mirrors `naga::valid::GlobalUse`.
pub struct GlobalUse {
    bits: u8 = 0,

    pub const EMPTY: GlobalUse = GlobalUse{ bits: 0 };
    pub const READ: GlobalUse = GlobalUse{ bits: 0x1 };
    pub const WRITE: GlobalUse = GlobalUse{ bits: 0x2 };
    pub const QUERY: GlobalUse = GlobalUse{ bits: 0x4 };
    pub const ATOMIC: GlobalUse = GlobalUse{ bits: 0x8 };
    pub const ALL: GlobalUse = GlobalUse{ bits: 0xF };

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: GlobalUse): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: GlobalUse): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: GlobalUse): GlobalUse {
        return GlobalUse{ bits: _.bits | other.bits };
    }

    fn insert(*_, other: GlobalUse) {
        _.bits |= other.bits;
    }

    fn eql(other: GlobalUse): bool {
        return _.bits == other.bits;
    }
}

/// Diagnostic filter severity.
/// Mirrors `naga::diagnostic_filter::Severity`.
pub enum Severity: u8 {
    Off = 0,
    Info = 1,
    Warning = 2,
    Error = 3,

    static fn fromWgslIdent(ident: string): Severity? {
        if (std.mem.eql(u8, ident, "off")) return .Off;
        if (std.mem.eql(u8, ident, "info")) return .Info;
        if (std.mem.eql(u8, ident, "warning")) return .Warning;
        if (std.mem.eql(u8, ident, "error")) return .Error;
        return null;
    }
}

/// Standard WGSL filterable diagnostic rules.
/// Mirrors `naga::diagnostic_filter::StandardFilterableTriggeringRule`.
pub enum StandardFilterableTriggeringRule: u8 {
    DerivativeUniformity = 0,
    SubgroupUniformity = 1,

    static fn fromWgslIdent(ident: string): StandardFilterableTriggeringRule? {
        if (std.mem.eql(u8, ident, "derivative_uniformity")) return .DerivativeUniformity;
        if (std.mem.eql(u8, ident, "subgroup_uniformity")) return .SubgroupUniformity;
        return null;
    }
}

/// A diagnostic filter triggering rule.
/// Mirrors `naga::diagnostic_filter::FilterableTriggeringRule`.
pub enum FilterableTriggeringRule {
    Standard: StandardFilterableTriggeringRule,
    Unknown: string,
    User: [2]string,

    fn eql(other: FilterableTriggeringRule): bool {
        return switch (_) {
            .Standard(a) => switch (other) {
                .Standard(b) => a == b,
                else => false,
            },
            .Unknown(a) => switch (other) {
                .Unknown(b) => std.mem.eql(u8, a, b),
                else => false,
            },
            .User(a) => switch (other) {
                .User(b) => std.mem.eql(u8, a[0], b[0]) && std.mem.eql(u8, a[1], b[1]),
                else => false,
            },
        };
    }
}

/// A diagnostic filter pairing a severity with a triggering rule.
/// Mirrors `naga::diagnostic_filter::DiagnosticFilter`.
pub struct DiagnosticFilter {
    new_severity: Severity,
    triggering_rule: FilterableTriggeringRule,
}

/// A node in the module's diagnostic filter scope tree.
/// Mirrors `naga::diagnostic_filter::DiagnosticFilterNode`.
pub struct DiagnosticFilterNode {
    inner: DiagnosticFilter,
    parent: Handle(DiagnosticFilterNode)? = null,

    /// Walks up the diagnostic filter tree starting from `leaf` to find the effective severity
    /// for `rule`, defaulting to `.Error`.
    static fn search(
        leaf: Handle(DiagnosticFilterNode)?,
        arena: *const Arena(DiagnosticFilterNode),
        rule: FilterableTriggeringRule,
    ): Severity {
        let cur = leaf;
        while (h := cur) {
            const node = arena.get(h);
            if (node.inner.triggering_rule.eql(rule)) {
                return node.inner.new_severity;
            }
            cur = node.parent;
        }
        return .Error;
    }
}

/// Switch case discriminant value.
/// Mirrors `naga::SwitchValue`.
pub enum SwitchValue {
    I32: i32,
    U32: u32,
    Default,

    fn eql(other: SwitchValue): bool {
        return std.meta.eql(_, other);
    }
}

/// A single case arm of a `Statement.Switch`.
/// Mirrors `naga::SwitchCase`.
pub struct SwitchCase {
    value: SwitchValue,
    body: Block,
    fall_through: bool = false,
}

/// Operation applied to a `RayQuery` local variable.
/// Mirrors `naga::RayQueryFunction`.
pub enum RayQueryFunction {
    Initialize: {
        acceleration_structure: Handle(Expression),
        descriptor: Handle(Expression),
    },
    Proceed: {
        result: Handle(Expression),
    },
    GenerateIntersection: {
        hit_t: Handle(Expression),
    },
    ConfirmIntersection,
    Terminate,
    Begin,
}

/// Ray tracing pipeline intrinsic statement.
/// Mirrors `naga::RayPipelineFunction`.
pub enum RayPipelineFunction {
    TraceRay: {
        acceleration_structure: Handle(Expression),
        descriptor: Handle(Expression),
        payload: Handle(Expression),
    },
}

/// Reorder hint for `HitObjectFunction.ReorderThread`.
/// Mirrors `naga::ReorderHint`.
pub struct ReorderHint {
    hint: Handle(Expression),
    bits: Handle(Expression),
}

/// Operation on a `HitObject` local variable.
/// Mirrors `naga::HitObjectFunction`.
pub enum HitObjectFunction {
    RecordEmpty,
    TraceRay: {
        acceleration_structure: Handle(Expression),
        descriptor: Handle(Expression),
        payload: Handle(Expression),
    },
    ExecuteShader: {
        payload: Handle(Expression),
    },
    ReorderThread: {
        hint: ReorderHint?,
    },
}

/// A sequence of statements with parallel source spans.
/// Mirrors `naga::Block`.
pub struct Block {
    body: ManagedVec<Statement> = ManagedVec<Statement>.init(std.heap.page_allocator),
    span_info: ManagedVec<Span> = ManagedVec<Span>.init(std.heap.page_allocator),

    static fn init(): Block {
        return Block{
            body: ManagedVec<Statement>.init(std.heap.page_allocator),
            span_info: ManagedVec<Span>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*stmt of _.body.items) {
            stmt.deinit(allocator);
        }
        _.body.deinit();
        _.span_info.deinit();
    }

    fn len(): usize {
        return _.body.items.len;
    }

    fn isEmpty(): bool {
        return _.body.items.len == 0;
    }

    fn push(*_, allocator: std.mem.Allocator, stmt: Statement, span: Span): void! {
        * = allocator;
        try _.body.push(stmt);
        errdefer * = _.body.pop();
        try _.span_info.push(span);
    }

    fn slice(): []const Statement {
        return _.body.items;
    }

    fn sliceMut(*_): []Statement {
        return _.body.items;
    }

    fn getSpan(idx: usize): Span {
        if (idx < _.span_info.items.len) {
            return _.span_info.items[idx];
        }
        return Span.UNDEFINED;
    }

    fn clear(*_) {
        _.body.clearRetainingCapacity();
        _.span_info.clearRetainingCapacity();
    }
}

/// An executable IR statement.
/// Mirrors `naga::Statement`.
pub enum Statement {
    Emit: Range(Expression),
    Block: Block,
    If: {
        condition: Handle(Expression),
        accept: Block,
        reject: Block,
    },
    Switch: {
        selector: Handle(Expression),
        cases: ManagedVec<SwitchCase>,
    },
    Loop: {
        body: Block,
        continuing: Block,
        break_if: Handle(Expression)?,
    },
    Break,
    Continue,
    Return: {
        value: Handle(Expression)?,
    },
    Kill,
    ControlBarrier: Barrier,
    MemoryBarrier: Barrier,
    Store: {
        pointer: Handle(Expression),
        value: Handle(Expression),
    },
    ImageStore: {
        image: Handle(Expression),
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        value: Handle(Expression),
    },
    Atomic: {
        pointer: Handle(Expression),
        fun: AtomicFunction,
        value: Handle(Expression),
        result: Handle(Expression)?,
    },
    ImageAtomic: {
        image: Handle(Expression),
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        fun: AtomicFunction,
        value: Handle(Expression),
    },
    WorkGroupUniformLoad: {
        pointer: Handle(Expression),
        result: Handle(Expression),
    },
    Call: {
        function: Handle(Function),
        arguments: ManagedVec<Handle(Expression)>,
        result: Handle(Expression)?,
    },
    RayQuery: {
        query: Handle(Expression),
        fun: RayQueryFunction,
    },
    RayPipelineFunction: RayPipelineFunction,
    HitObject: {
        hit_object: Handle(Expression),
        fun: HitObjectFunction,
    },
    SubgroupBallot: {
        result: Handle(Expression),
        predicate: Handle(Expression)?,
    },
    SubgroupGather: {
        mode: GatherMode,
        argument: Handle(Expression),
        result: Handle(Expression),
    },
    SubgroupCollectiveOperation: {
        op: SubgroupOperation,
        collective_op: CollectiveOperation,
        argument: Handle(Expression),
        result: Handle(Expression),
    },
    SubgroupBallotFindBit: {
        order: BallotFindBitOrder,
        argument: Handle(Expression),
        result: Handle(Expression),
    },
    CooperativeStore: {
        target: Handle(Expression),
        data: CooperativeData,
    },
    DebugPrintf: {
        format: string,
        arguments: ManagedVec<Handle(Expression)>,
    },

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Block => |*b| b.deinit(allocator),
            .If => |*i| {
                i.accept.deinit(allocator);
                i.reject.deinit(allocator);
            },
            .Switch => |*sw| {
                for (*c of sw.cases.items) {
                    c.body.deinit(allocator);
                }
                sw.cases.deinit();
            },
            .Loop => |*lp| {
                lp.body.deinit(allocator);
                lp.continuing.deinit(allocator);
            },
            .Call => |*c| c.arguments.deinit(),
            .DebugPrintf => |*dp| dp.arguments.deinit(),
            else => {},
        }
    }

    /// Returns true if this statement unconditionally terminates control flow.
    fn isTerminator(): bool {
        return switch (_) {
            .Break | .Continue | .Return | .Kill => true,
            else => false,
        };
    }
}

/// Entry mapping an expression handle to its user-defined name.
pub struct NamedExpressionEntry {
    handle: Handle(Expression),
    name: string,
}

/// Ordered map of named expressions inside a `Function`.
/// Mirrors `naga::NamedExpressions`.
pub struct NamedExpressions {
    entries: ManagedVec<NamedExpressionEntry> = ManagedVec<NamedExpressionEntry>.init(std.heap.page_allocator),

    static fn init(): NamedExpressions {
        return NamedExpressions{
            entries: ManagedVec<NamedExpressionEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn insert(*_, allocator: std.mem.Allocator, handle: Handle(Expression), name: string): void! {
        * = allocator;
        for (*e of _.entries.items) {
            if (e.handle.eql(handle)) {
                e.name = name;
                return;
            }
        }
        try _.entries.push(NamedExpressionEntry{ handle: handle, name: name });
    }

    fn get(handle: Handle(Expression)): string? {
        for (e of _.entries.items) {
            if (e.handle.eql(handle)) {
                return e.name;
            }
        }
        return null;
    }

    fn remove(*_, handle: Handle(Expression)): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].handle.eql(handle)) {
                const name = _.entries.items[i].name;
                * = _.entries.orderedRemove(i);
                return name;
            }
            i += 1;
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

/// A function parameter.
/// Mirrors `naga::FunctionArgument`.
pub struct FunctionArgument {
    name: string? = null,
    ty: Handle(Type),
    binding: Binding? = null,
}

/// A function return value descriptor.
/// Mirrors `naga::FunctionResult`.
pub struct FunctionResult {
    ty: Handle(Type),
    binding: Binding? = null,
}

/// A function defined in a `Module` or `EntryPoint`.
/// Mirrors `naga::Function`.
pub struct Function {
    name: string? = null,
    arguments: ManagedVec<FunctionArgument> = ManagedVec<FunctionArgument>.init(std.heap.page_allocator),
    result: FunctionResult? = null,
    local_variables: Arena(LocalVariable) = Arena(LocalVariable).init(),
    expressions: Arena(Expression) = Arena(Expression).init(),
    named_expressions: NamedExpressions = NamedExpressions.init(),
    body: Block = Block.init(),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)? = null,

    static fn init(): Function {
        return Function{
            name: null,
            arguments: ManagedVec<FunctionArgument>.init(std.heap.page_allocator),
            result: null,
            local_variables: Arena(LocalVariable).init(),
            expressions: Arena(Expression).init(),
            named_expressions: NamedExpressions.init(),
            body: Block.init(),
            diagnostic_filter_leaf: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.arguments.deinit();
        _.local_variables.deinit(allocator);
        _.expressions.deinit(allocator);
        _.named_expressions.deinit(allocator);
        _.body.deinit(allocator);
    }

    static fn toRef(handle: Handle(Function)): FunctionRef {
        return FunctionRef.fromU32(handle.raw());
    }

    static fn fromRef(fref: FunctionRef): Handle(Function) {
        return Handle(Function).fromU32(fref.raw());
    }
}

/// Mesh shader output primitive topology.
/// Mirrors `naga::MeshOutputTopology`.
pub enum MeshOutputTopology: u8 {
    Points = 0,
    Lines = 1,
    Triangles = 2,
}

/// Metadata for a mesh shader entry point.
/// Mirrors `naga::MeshStageInfo`.
pub struct MeshStageInfo {
    topology: MeshOutputTopology,
    max_vertices: u32,
    max_vertices_override: Handle(Expression)? = null,
    max_primitives: u32,
    max_primitives_override: Handle(Expression)? = null,
    vertex_output_type: Handle(Type),
    primitive_output_type: Handle(Type),
    output_variable: Handle(GlobalVariable),
}

/// An entry point function for a specific pipeline stage.
/// Mirrors `naga::EntryPoint`.
pub struct EntryPoint {
    name: string,
    stage: ShaderStage,
    early_depth_test: EarlyDepthTest? = null,
    workgroup_size: [3]u32 = [0, 0, 0],
    workgroup_size_overrides: ([3](Handle(Expression)?))? = null,
    function: Function = Function.init(),
    mesh_info: MeshStageInfo? = null,
    task_payload: Handle(GlobalVariable)? = null,
    incoming_ray_payload: Handle(GlobalVariable)? = null,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.function.deinit(allocator);
    }
}

/// Predeclared built-in return struct types (`frexp`, `modf`, `atomicCompareExchangeWeak`).
/// Mirrors `naga::PredeclaredType`.
pub enum PredeclaredType {
    AtomicCompareExchangeWeakResult: Scalar,
    ModfResult: {
        size: VectorSize?,
        scalar: Scalar,
    },
    FrexpResult: {
        size: VectorSize?,
        scalar: Scalar,
    },

    fn eql(other: PredeclaredType): bool {
        return std.meta.eql(_, other);
    }
}

/// Entry in `SpecialTypes.predeclared_types`.
pub struct PredeclaredTypeEntry {
    key: PredeclaredType,
    handle: Handle(Type),
}

/// Ray query intersection kind constants.
/// Mirrors `naga::RayQueryIntersection`.
pub enum RayQueryIntersection: u32 {
    None = 0,
    Triangle = 1,
    Generated = 2,
    Aabb = 3,
}

/// Dictionary of special compiler-synthesized type handles in a `Module`.
/// Mirrors `naga::SpecialTypes`.
pub struct SpecialTypes {
    ray_desc: Handle(Type)? = null,
    ray_intersection: Handle(Type)? = null,
    ray_vertex_return: Handle(Type)? = null,
    external_texture_params: Handle(Type)? = null,
    external_texture_transfer_function: Handle(Type)? = null,
    predeclared_types: ManagedVec<PredeclaredTypeEntry> = ManagedVec<PredeclaredTypeEntry>.init(std.heap.page_allocator),

    static fn init(): SpecialTypes {
        return SpecialTypes{
            predeclared_types: ManagedVec<PredeclaredTypeEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.predeclared_types.deinit();
    }

    fn getPredeclared(key: PredeclaredType): Handle(Type)? {
        for (e of _.predeclared_types.items) {
            if (e.key.eql(key)) {
                return e.handle;
            }
        }
        return null;
    }

    fn putPredeclared(*_, allocator: std.mem.Allocator, key: PredeclaredType, handle: Handle(Type)): void! {
        * = allocator;
        for (*e of _.predeclared_types.items) {
            if (e.key.eql(key)) {
                e.handle = handle;
                return;
            }
        }
        try _.predeclared_types.push(PredeclaredTypeEntry{ key: key, handle: handle });
    }
}

/// Top-level shader module IR.
/// Mirrors `naga::Module`.
pub struct Module {
    types: UniqueArena(Type) = UniqueArena(Type).init(),
    special_types: SpecialTypes = SpecialTypes.init(),
    constants: Arena(Constant) = Arena(Constant).init(),
    overrides: Arena(Override) = Arena(Override).init(),
    global_variables: Arena(GlobalVariable) = Arena(GlobalVariable).init(),
    global_expressions: Arena(Expression) = Arena(Expression).init(),
    functions: Arena(Function) = Arena(Function).init(),
    entry_points: ManagedVec<EntryPoint> = ManagedVec<EntryPoint>.init(std.heap.page_allocator),
    diagnostic_filters: Arena(DiagnosticFilterNode) = Arena(DiagnosticFilterNode).init(),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)? = null,

    static fn init(): Module {
        return Module{
            types: UniqueArena(Type).init(),
            special_types: SpecialTypes.init(),
            constants: Arena(Constant).init(),
            overrides: Arena(Override).init(),
            global_variables: Arena(GlobalVariable).init(),
            global_expressions: Arena(Expression).init(),
            functions: Arena(Function).init(),
            entry_points: ManagedVec<EntryPoint>.init(std.heap.page_allocator),
            diagnostic_filters: Arena(DiagnosticFilterNode).init(),
            diagnostic_filter_leaf: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*f of _.functions.sliceMut()) {
            f.deinit(allocator);
        }
        for (*ep of _.entry_points.items) {
            ep.deinit(allocator);
        }
        _.types.deinit(allocator);
        _.special_types.deinit(allocator);
        _.constants.deinit(allocator);
        _.overrides.deinit(allocator);
        _.global_variables.deinit(allocator);
        _.global_expressions.deinit(allocator);
        _.functions.deinit(allocator);
        _.entry_points.deinit();
        _.diagnostic_filters.deinit(allocator);
    }

    /// Generates (or returns cached) a predeclared struct type for `modf`, `frexp`, or
    /// `atomicCompareExchangeWeak`.
    fn generatePredeclaredType(*_, allocator: std.mem.Allocator, special: PredeclaredType): Handle(Type)! {
        if (existing := _.special_types.getPredeclared(special)) {
            return existing;
        }
        const handle = switch (special) {
            .AtomicCompareExchangeWeakResult(scalar) => blk: {
                const bool_ty = try _.types.insert(allocator, Type.unnamed(.Scalar(Scalar.BOOL)), Span.UNDEFINED);
                const val_ty = try _.types.insert(allocator, Type.unnamed(.Scalar(scalar)), Span.UNDEFINED);
                let members = try unsafe { allocator.alloc(StructMember, 2) };
                members[0] = StructMember{ name: "old_value", ty: val_ty, binding: null, offset: 0 };
                members[1] = StructMember{ name: "exchanged", ty: bool_ty, binding: null, offset: u32(scalar.width) };
                const span_size: u32 = u32(scalar.width) * 2;
                break :blk try _.types.insert(
                    allocator,
                    Type.named("__atomic_compare_exchange_result", .Struct { members: members, span: span_size }),
                    Span.UNDEFINED,
                );
            },
            .ModfResult { size, scalar } => blk: {
                const member_inner: TypeInner = if (vs := size) .Vector { size: vs, scalar: scalar } else .Scalar(scalar);
                const member_ty = try _.types.insert(allocator, Type.unnamed(member_inner), Span.UNDEFINED);
                const align_sz = member_inner.naturalAlignment();
                let members = try unsafe { allocator.alloc(StructMember, 2) };
                members[0] = StructMember{ name: "fract", ty: member_ty, binding: null, offset: 0 };
                members[1] = StructMember{ name: "whole", ty: member_ty, binding: null, offset: align_sz };
                break :blk try _.types.insert(
                    allocator,
                    Type.named("__modf_result", .Struct { members: members, span: align_sz * 2 }),
                    Span.UNDEFINED,
                );
            },
            .FrexpResult { size, scalar } => blk: {
                const fract_inner: TypeInner = if (vs := size) .Vector { size: vs, scalar: scalar } else .Scalar(scalar);
                const exp_inner: TypeInner = if (vs := size) .Vector { size: vs, scalar: Scalar.I32 } else .Scalar(Scalar.I32);
                const fract_ty = try _.types.insert(allocator, Type.unnamed(fract_inner), Span.UNDEFINED);
                const exp_ty = try _.types.insert(allocator, Type.unnamed(exp_inner), Span.UNDEFINED);
                const offset1 = if (fract_inner.naturalAlignment() > exp_inner.naturalAlignment()) fract_inner.naturalAlignment() else exp_inner.naturalAlignment();
                let members = try unsafe { allocator.alloc(StructMember, 2) };
                members[0] = StructMember{ name: "fract", ty: fract_ty, binding: null, offset: 0 };
                members[1] = StructMember{ name: "exp", ty: exp_ty, binding: null, offset: offset1 };
                break :blk try _.types.insert(
                    allocator,
                    Type.named("__frexp_result", .Struct { members: members, span: offset1 * 2 }),
                    Span.UNDEFINED,
                );
            },
        };
        try _.special_types.putPredeclared(allocator, special, handle);
        return handle;
    }

    /// Finds an entry point by name and optional stage.
    fn findEntryPoint(name: string, stage: ShaderStage?): usize? {
        let i: usize = 0;
        while (i < _.entry_points.items.len) {
            const ep = _.entry_points.items[i];
            if (std.mem.eql(u8, ep.name, name)) {
                if (st := stage) {
                    if (ep.stage == st) {
                        return i;
                    }
                } else {
                    return i;
                }
            }
            i += 1;
        }
        return null;
    }
}

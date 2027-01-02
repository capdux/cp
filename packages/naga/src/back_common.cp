// Shared backend infrastructure: indentation Level, PipelineConstants, processOverrides,
// NeedBakeExpressions, Baked, Components, RayFlag, FunctionCtx, BinaryOperation, ContinueCtx.
// Ported from `naga-31.0.1/src/back/{mod,pipeline_constants,continue_forward}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Override,
    BinaryOperator,
    SwizzleComponent,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    NamedExpressions,
    Module,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { EntryPointIndex } from "./proc_namer.cp";
import { FunctionInfo, ModuleInfo, ValidationFlags, Capabilities } from "./valid_types.cp";
import { Validator } from "./valid_module.cp";

/// Standard 4-space indentation unit shared across textual backends.
/// Mirrors `naga::back::INDENT`.
pub const INDENT: string = "    ";

/// Indentation nesting level for textual shader writers.
/// Mirrors `naga::back::Level`.
pub struct Level {
    depth: usize = 0,

    pub const ZERO: Level = Level{ depth: 0 };

    static fn init(depth: usize): Level {
        return Level{ depth: depth };
    }

    fn next(): Level {
        return Level{ depth: _.depth + 1 };
    }

    fn write(allocator: std.mem.Allocator, out: auto): void! {
        let i: usize = 0;
        while (i < _.depth) {
            if (comptime @hasField(@TypeOf(out.*), "alloc")) {
                * = allocator;
                try out.appendSlice(INDENT);
            } else {
                try out.appendSlice(allocator, INDENT);
            }
            i += 1;
        }
    }
}

/// Vector component letters (`['x', 'y', 'z', 'w']`).
/// Mirrors `naga::back::COMPONENTS`.
pub const COMPONENTS: [4]u8 = ['x', 'y', 'z', 'w'];

/// Helper for formatting swizzle component strings (e.g. `"xyz"`, `"rg"`).
pub struct Components {
    static fn letter(c: SwizzleComponent): u8 {
        return COMPONENTS[c.index()];
    }

    static fn writeSwizzle(
        allocator: std.mem.Allocator,
        out: auto,
        size: VectorSize,
        pattern: [4]SwizzleComponent,
    ): void! {
        let i: usize = 0;
        while (i < size.asUsize()) {
            if (comptime @hasField(@TypeOf(out.*), "alloc")) {
                * = allocator;
                try out.appendByte(COMPONENTS[pattern[i].index()]);
            } else {
                try out.append(allocator, COMPONENTS[pattern[i].index()]);
            }
            i += 1;
        }
    }
}

/// Expression baking policy for textual backends.
/// Mirrors `naga::back::Baked`.
pub enum Baked: u8 {
    /// Never bake this expression into a temporary variable.
    Never = 0,
    /// Bake only when referenced multiple times or explicitly named.
    Explicit = 1,
    /// Always bake into a temporary local variable.
    Always = 2,
}

/// Set of expressions in a function that must be baked into local temporaries by a backend.
/// Mirrors `naga::back::NeedBakeExpressions`.
pub struct NeedBakeExpressions {
    set: HandleSet(Expression) = HandleSet(Expression).init(),

    static fn init(): NeedBakeExpressions {
        return NeedBakeExpressions{
            set: HandleSet(Expression).init(),
        };
    }

    static fn forFunction(allocator: std.mem.Allocator, func: *const Function): NeedBakeExpressions! {
        return NeedBakeExpressions{
            set: try HandleSet(Expression).forSize(allocator, func.expressions.len()),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.set.deinit(allocator);
    }

    fn clear(*_) {
        _.set.clear();
    }

    fn insert(*_, handle: Handle(Expression)): bool {
        return _.set.insert(handle);
    }

    fn contains(handle: Handle(Expression)): bool {
        return _.set.contains(handle);
    }

    /// Populates the set based on ref counts from `info` and `func.named_expressions`.
    fn collectFromInfo(
        *_,
        allocator: std.mem.Allocator,
        func: *const Function,
        info: *const FunctionInfo,
    ): void! {
        try _.set.resize(allocator, func.expressions.len());
        _.set.clear();
        let i: usize = 0;
        while (i < func.expressions.len()) {
            const h = Handle(Expression).fromUsize(i);
            const expr = func.expressions.get(h);
            const ref_count = if (i < info.expressions.items.len) info.expressions.items[i].ref_count else 0;
            const is_named = func.named_expressions.get(h) != null;
            const always_bake = switch (expr) {
                .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => true,
                else => false,
            };
            const never_bake = switch (expr) {
                .Literal | .Constant | .Override | .ZeroValue | .FunctionArgument | .GlobalVariable | .LocalVariable => true,
                else => false,
            };
            if (always_bake || (!never_bake && (ref_count > 1 || is_named))) {
                * = _.set.insert(h);
            }
            i += 1;
        }
    }
}

/// Ray query / ray tracing flags bitmask.
/// Mirrors `naga::back::RayFlag`.
pub struct RayFlag {
    bits: u32 = 0,

    pub const NONE: RayFlag = RayFlag{ bits: 0 };
    pub const FORCE_OPAQUE: RayFlag = RayFlag{ bits: 0x1 };
    pub const FORCE_NO_OPAQUE: RayFlag = RayFlag{ bits: 0x2 };
    pub const TERMINATE_ON_FIRST_HIT: RayFlag = RayFlag{ bits: 0x4 };
    pub const SKIP_CLOSEST_HIT_SHADER: RayFlag = RayFlag{ bits: 0x8 };
    pub const CULL_BACK_FACING: RayFlag = RayFlag{ bits: 0x10 };
    pub const CULL_FRONT_FACING: RayFlag = RayFlag{ bits: 0x20 };
    pub const CULL_OPAQUE: RayFlag = RayFlag{ bits: 0x40 };
    pub const CULL_NO_OPAQUE: RayFlag = RayFlag{ bits: 0x80 };
    pub const SKIP_TRIANGLES: RayFlag = RayFlag{ bits: 0x100 };
    pub const SKIP_AABBS: RayFlag = RayFlag{ bits: 0x200 };

    fn contains(other: RayFlag): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: RayFlag): RayFlag {
        return RayFlag{ bits: _.bits | other.bits };
    }
}

/// Identifies whether a backend `FunctionCtx` is emitting a regular function or an entry point.
/// Mirrors `naga::back::FunctionType`.
pub enum FunctionType {
    Function: Handle(Function),
    EntryPoint: EntryPointIndex,
}

/// Context passed around when emitting a function body in textual backends.
/// Mirrors `naga::back::FunctionCtx`.
pub struct FunctionCtx {
    ty: FunctionType,
    info: *const FunctionInfo,
    expressions: *const Arena(Expression),
    named_expressions: *const NamedExpressions,

    fn resolveType(handle: Handle(Expression), types: *const UniqueArena(Type)): TypeInner {
        return _.info.getExpressionType(handle).innerWith(types);
    }

    fn resolveTypeResolution(handle: Handle(Expression)): TypeResolution {
        return _.info.getExpressionType(handle);
    }

    fn isNamed(handle: Handle(Expression)): bool {
        return _.named_expressions.get(handle) != null;
    }
}

/// Binary operator formatting and precedence helper shared by backends.
/// Mirrors `naga::back::BinaryOperation`.
pub struct BinaryOperation {
    op: BinaryOperator,

    static fn from(op: BinaryOperator): BinaryOperation {
        return BinaryOperation{ op: op };
    }

    /// Returns the C/WGSL/GLSL/HLSL/MSL infix operator symbol.
    fn symbol(): string {
        return _.op.toStr();
    }

    /// Returns C-like operator precedence (higher binds tighter).
    fn precedence(): u8 {
        return switch (_.op) {
            .Multiply | .Divide | .Modulo => 12,
            .Add | .Subtract => 11,
            .ShiftLeft | .ShiftRight => 10,
            .Less | .LessEqual | .Greater | .GreaterEqual => 9,
            .Equal | .NotEqual => 8,
            .And => 7,
            .ExclusiveOr => 6,
            .InclusiveOr => 5,
            .LogicalAnd => 4,
            .LogicalOr => 3,
        };
    }
}

/// Single override assignment `(key, value)` in `PipelineConstants`.
pub struct PipelineConstantEntry {
    key: string,
    value: f64,
}

/// Map of pipeline-overridable constant names or decimal `@id`s to their `f64` values.
/// Mirrors `naga::back::PipelineConstants`.
pub struct PipelineConstants {
    entries: ManagedVec<PipelineConstantEntry> = ManagedVec<PipelineConstantEntry>.init(std.heap.page_allocator),

    static fn init(): PipelineConstants {
        return PipelineConstants{
            entries: ManagedVec<PipelineConstantEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    fn put(*_, allocator: std.mem.Allocator, key: string, value: f64): void! {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                e.value = value;
                return;
            }
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(PipelineConstantEntry{ key: key, value: value });
    }

    fn get(key: string): f64? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                return e.value;
            }
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }
}

/// Error set for `processOverrides`.
pub err PipelineConstantErr {
    MissingValue,
    NonFiniteValue,
    InvalidOverrideType,
    ValidationFailed,
    OutOfMemory,
}

/// Resolves pipeline-overridable constants in `module` using `constants`,
/// updating override initializers in-place and returning a freshly validated `ModuleInfo`.
/// Mirrors `naga::back::pipeline_constants::process_overrides`.
pub fn processOverrides(
    allocator: std.mem.Allocator,
    module: *Module,
    constants: *const PipelineConstants,
    capabilities: Capabilities,
): ModuleInfo! {
    let ov_idx: usize = 0;
    while (ov_idx < module.overrides.len()) {
        const oh = Handle(Override).fromUsize(ov_idx);
        let ov = module.overrides.getPtr(oh);

        let override_val: f64? = null;
        // First look up by numeric @id if present
        if (id := ov.id) {
            let id_buf: [16]u8 = [0; 16];
            const id_str = std.fmt.bufPrint(&id_buf, "{d}", [id]) catch "";
            override_val = constants.get(id_str);
        }
        // Fallback to override name
        if (override_val == null) {
            if (name := ov.name) {
                override_val = constants.get(name);
            }
        }

        if (val := override_val) {
            if (!std.math.isFinite(val)) {
                return error.NonFiniteValue;
            }
            const sc = module.types.get(ov.ty).inner.scalar() ?? return error.InvalidOverrideType;
            const lit: Literal = switch (sc.kind) {
                .Bool => .Bool(val != 0.0),
                .Sint => switch (sc.width) {
                    4 => .I32(@intFromFloat(val)),
                    8 => .I64(@intFromFloat(val)),
                    else => return error.InvalidOverrideType,
                },
                .Uint => switch (sc.width) {
                    4 => .U32(if (val < 0.0) 0 else @intFromFloat(val)),
                    8 => .U64(if (val < 0.0) 0 else @intFromFloat(val)),
                    else => return error.InvalidOverrideType,
                },
                .Float => switch (sc.width) {
                    2 => .F16(f16(val)),
                    4 => .F32(f32(val)),
                    8 => .F64(val),
                    else => return error.InvalidOverrideType,
                },
                else => return error.InvalidOverrideType,
            };
            const new_expr = try module.global_expressions.append(allocator, .Literal(lit), Span.UNDEFINED);
            ov.init = new_expr;
        } else if (ov.init == null) {
            return error.MissingValue;
        }
        ov_idx += 1;
    }

    let validator = Validator.init(ValidationFlags.ALL, capabilities);
    defer validator.deinit(allocator);
    return validator.validate(allocator, module) catch return error.ValidationFailed;
}

/// Nested switch-in-loop `continue` forwarding helper for C-family backends (HLSL/MSL/GLSL).
/// Mirrors `naga::back::continue_forward::ContinueCtx`.
pub struct ContinueCtx {
    /// Stack of synthetic boolean variable names for enclosing loops whose switches contain `continue`.
    nesting: ManagedVec<string?> = ManagedVec<string?>.init(std.heap.page_allocator),
    next_id: u32 = 0,

    static fn init(): ContinueCtx {
        return ContinueCtx{
            nesting: ManagedVec<string?>.init(std.heap.page_allocator),
            next_id: 0,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nesting.deinit();
    }

    fn clear(*_) {
        _.nesting.clearRetainingCapacity();
        _.next_id = 0;
    }

    fn enterSwitch(*_, allocator: std.mem.Allocator, flag_name: string?): void! {
        if (_.nesting.buf.len == 0) _.nesting.alloc = allocator;
        try _.nesting.push(flag_name);
    }

    fn exitSwitch(*_): string? {
        return _.nesting.pop() ?? null;
    }

    /// Returns the active continue-forwarding flag variable name if currently inside a switch
    /// that must forward `continue` to an outer loop.
    fn activeFlag(): string? {
        if (_.nesting.items.len == 0) {
            return null;
        }
        return _.nesting.items[_.nesting.items.len - 1];
    }

    fn nextFlagId(*_): u32 {
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }
}

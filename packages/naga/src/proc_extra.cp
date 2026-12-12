// Extra IR processing utilities: terminator analysis, bounds check helpers,
// expression kind & purity analysis, diagnostic filter tree resolution,
// type methods, and built-in overload resolution helpers.
// Ported from `naga-31.0.1/src/proc/{terminator,index,type_methods,mod,overloads/*}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    ArraySize,
    ImageDimension,
    ImageClass,
    StorageFormat,
    StorageAccess,
    CooperativeSize,
    CooperativeRole,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    AtomicFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    Severity,
    StandardFilterableTriggeringRule,
    FilterableTriggeringRule,
    DiagnosticFilter,
    DiagnosticFilterNode,
    RayQueryFunction,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import {
    BoundsCheckPolicy,
    BoundsCheckPolicies,
    IndexableLength,
    IndexableLengthError,
    indexableLength,
} from "./proc_emitter.cp";
import { ExpressionKind } from "./proc_const_eval.cp";
import { FunctionInfo } from "./valid_types.cp";

// ============================================================================
// 1. Terminator Analysis & Return Insertion (src/proc/terminator.rs)
// ============================================================================

/// Control-flow termination status of a statement or block.
pub enum TerminationKind: u8 {
    /// Control flow can fall through past the end of this block/statement.
    FallThrough = 0,
    /// Control flow unconditionally exits via `return` or `kill`.
    Returns = 1,
    /// Control flow unconditionally exits via `break`.
    Breaks = 2,
    /// Control flow unconditionally exits via `continue`.
    Continues = 3,
    /// Control flow never exits normally (e.g. infinite loop without break).
    Diverges = 4,

    fn isTerminating(): bool {
        return _ != .FallThrough;
    }
}

/// Statistics collected while normalizing terminators in a function or module.
pub struct TerminatorStats {
    returns_inserted: usize = 0,
    blocks_visited: usize = 0,
    unreachable_trimmed: usize = 0,
}

/// Ensures that `block` has explicit `Return` statements at every control-flow exit path.
/// Unlike a naive append, this recursively descends into trailing `Block`, `If`, and `Switch`
/// statements to avoid emitting dead/redundant returns after exhaustive branches.
/// Mirrors `naga::proc::ensure_block_returns`.
pub fn ensureBlockReturnsFull(allocator: std.mem.Allocator, block: *Block): void! {
    let stats = TerminatorStats{};
    try ensureBlockReturnsTracked(allocator, block, &stats);
}

/// Same as `ensureBlockReturnsFull` while recording instrumentation counters in `stats`.
pub fn ensureBlockReturnsTracked(
    allocator: std.mem.Allocator,
    block: *Block,
    stats: *TerminatorStats,
): void! {
    stats.blocks_visited += 1;
    if (block.body.items.len == 0) {
        try block.push(allocator, .Return { value: null }, Span.UNDEFINED);
        stats.returns_inserted += 1;
        return;
    }

    const last_idx = block.body.items.len - 1;
    switch (block.body.items[last_idx]) {
        .Block => |*b| {
            try ensureBlockReturnsTracked(allocator, b, stats);
        },
        .If => |*if_stmt| {
            try ensureBlockReturnsTracked(allocator, &if_stmt.accept, stats);
            try ensureBlockReturnsTracked(allocator, &if_stmt.reject, stats);
        },
        .Switch => |*sw| {
            for (*c of sw.cases.items) {
                if (!c.fall_through) {
                    try ensureBlockReturnsTracked(allocator, &c.body, stats);
                }
            }
        },
        .Break | .Continue | .Return | .Kill => {},
        else => {
            try block.push(allocator, .Return { value: null }, Span.UNDEFINED);
            stats.returns_inserted += 1;
        },
    }
}

/// Analyzes the control-flow termination behavior of a single statement.
pub fn analyzeStatementTermination(stmt: *const Statement): TerminationKind {
    return switch (stmt.*) {
        .Return | .Kill => .Returns,
        .Break => .Breaks,
        .Continue => .Continues,
        .Block => |*b| analyzeBlockTermination(b),
        .If => |*if_stmt| {
            const acc = analyzeBlockTermination(&if_stmt.accept);
            const rej = analyzeBlockTermination(&if_stmt.reject);
            if (!acc.isTerminating() || !rej.isTerminating()) {
                return .FallThrough;
            }
            if (acc == rej) {
                return acc;
            }
            if (acc == .Breaks || rej == .Breaks) {
                return .Breaks;
            }
            if (acc == .Continues || rej == .Continues) {
                return .Continues;
            }
            return .Returns;
        },
        .Switch => |*sw| {
            if (sw.cases.items.len == 0) {
                return .FallThrough;
            }
            let has_default = false;
            let all_return = true;
            let i: usize = 0;
            while (i < sw.cases.items.len) {
                const c = &sw.cases.items[i];
                if (c.value == .Default) {
                    has_default = true;
                }
                if (!c.fall_through) {
                    const kind = analyzeBlockTermination(&c.body);
                    if (kind == .FallThrough || kind == .Breaks) {
                        all_return = false;
                    }
                }
                i += 1;
            }
            if (has_default && all_return) {
                return .Returns;
            }
            return .FallThrough;
        },
        .Loop => |*lp| {
            if (lp.break_if != null) {
                return .FallThrough;
            }
            if (blockContainsUnnestedBreak(&lp.body) || blockContainsUnnestedBreak(&lp.continuing)) {
                return .FallThrough;
            }
            return .Diverges;
        },
        else => .FallThrough,
    };
}

/// Analyzes the control-flow termination behavior of a `Block`.
pub fn analyzeBlockTermination(block: *const Block): TerminationKind {
    let i: usize = 0;
    while (i < block.body.items.len) {
        const kind = analyzeStatementTermination(&block.body.items[i]);
        if (kind.isTerminating()) {
            return kind;
        }
        i += 1;
    }
    return .FallThrough;
}

/// Returns true if `block` may fall through without hitting a terminator.
pub fn blockMayFallThrough(block: *const Block): bool {
    return analyzeBlockTermination(block) == .FallThrough;
}

/// Returns true if `block` contains a `Break` statement not nested inside an inner loop or switch.
pub fn blockContainsUnnestedBreak(block: *const Block): bool {
    let i: usize = 0;
    while (i < block.body.items.len) {
        switch (block.body.items[i]) {
            .Break => return true,
            .Block => |*b| {
                if (blockContainsUnnestedBreak(b)) {
                    return true;
                }
            },
            .If => |*if_stmt| {
                if (blockContainsUnnestedBreak(&if_stmt.accept) || blockContainsUnnestedBreak(&if_stmt.reject)) {
                    return true;
                }
            },
            else => {},
        }
        i += 1;
    }
    return false;
}

/// Returns true if `block` contains a `Continue` statement not nested inside an inner loop.
pub fn blockContainsUnnestedContinue(block: *const Block): bool {
    let i: usize = 0;
    while (i < block.body.items.len) {
        switch (block.body.items[i]) {
            .Continue => return true,
            .Block => |*b| {
                if (blockContainsUnnestedContinue(b)) {
                    return true;
                }
            },
            .If => |*if_stmt| {
                if (blockContainsUnnestedContinue(&if_stmt.accept) || blockContainsUnnestedContinue(&if_stmt.reject)) {
                    return true;
                }
            },
            .Switch => |*sw| {
                let ci: usize = 0;
                while (ci < sw.cases.items.len) {
                    if (blockContainsUnnestedContinue(&sw.cases.items[ci].body)) {
                        return true;
                    }
                    ci += 1;
                }
            },
            else => {},
        }
        i += 1;
    }
    return false;
}

/// Ensures all void functions and entry points in `module` have explicit returns.
pub fn ensureModuleReturns(allocator: std.mem.Allocator, module: *Module): TerminatorStats! {
    let stats = TerminatorStats{};
    for (*func of module.functions.sliceMut()) {
        if (func.result == null) {
            try ensureBlockReturnsTracked(allocator, &func.body, &stats);
        }
    }
    for (*ep of module.entry_points.items) {
        if (ep.function.result == null) {
            try ensureBlockReturnsTracked(allocator, &ep.function.body, &stats);
        }
    }
    return stats;
}

// ============================================================================
// 2. Index Bounds Checking Helpers (src/proc/index.rs)
// ============================================================================

/// Result of computing a static or dynamic bounds check requirement for an access expression.
pub enum BoundsCheckResult {
    /// Index is statically proven in-bounds (no runtime check needed).
    KnownInBounds,
    /// Index must be checked against a compile-time known length.
    KnownLength: u32,
    /// Index must be checked against a dynamic runtime array length expression.
    DynamicArray: Handle(Expression),
    /// Index is into a binding array whose runtime length must be checked.
    DynamicBindingArray: Handle(Expression),
    /// Bounds check policy is `Unchecked`.
    Unchecked,
}

/// Detailed indexable length descriptor including whether the base is a pointer or value.
pub struct IndexableLengthInfo {
    length: IndexableLength,
    is_pointer: bool,
    is_binding_array: bool,
    address_space: AddressSpace?,
    element_ty: Handle(Type)?,
}

/// Selects the effective `BoundsCheckPolicy` for an access whose base expression is `base`.
/// Mirrors `BoundsCheckPolicies::choose_policy` from `naga/src/proc/index.rs`.
pub fn chooseBoundsCheckPolicy(
    policies: BoundsCheckPolicies,
    base: Handle(Expression),
    types: *const UniqueArena(Type),
    info: *const FunctionInfo,
): BoundsCheckPolicy {
    const base_inner = info.getExpressionType(base).innerWith(types);
    return switch (base_inner) {
        .Pointer { base: ptr_base, space } => switch (space) {
            .Storage | .Uniform => policies.buffer,
            else => switch (types.get(ptr_base).inner) {
                .BindingArray => policies.binding_array,
                else => policies.index,
            },
        },
        .ValuePointer { space } => switch (space) {
            .Storage | .Uniform => policies.buffer,
            else => policies.index,
        },
        .BindingArray => policies.binding_array,
        else => policies.index,
    };
}

/// Queries detailed indexability metadata for `inner`.
pub fn queryIndexableLengthInfo(
    inner: TypeInner,
    types: *const UniqueArena(Type),
): IndexableLengthInfo? {
    return switch (inner) {
        .Vector { size } => IndexableLengthInfo{
            length: .Known(size.asU32()),
            is_pointer: false,
            is_binding_array: false,
            address_space: null,
            element_ty: null,
        },
        .Matrix { columns } => IndexableLengthInfo{
            length: .Known(columns.asU32()),
            is_pointer: false,
            is_binding_array: false,
            address_space: null,
            element_ty: null,
        },
        .Array { base, size } => IndexableLengthInfo{
            length: switch (size) {
                .Constant(n) => .Known(n),
                .Pending | .Dynamic => .Dynamic,
            },
            is_pointer: false,
            is_binding_array: false,
            address_space: null,
            element_ty: base,
        },
        .BindingArray { base, size } => IndexableLengthInfo{
            length: switch (size) {
                .Constant(n) => .Known(n),
                .Pending | .Dynamic => .Dynamic,
            },
            is_pointer: false,
            is_binding_array: true,
            address_space: null,
            element_ty: base,
        },
        .Pointer { base, space } => blk: {
            const sub = queryIndexableLengthInfo(types.get(base).inner, types) ?? break :blk null;
            break :blk IndexableLengthInfo{
                length: sub.length,
                is_pointer: true,
                is_binding_array: sub.is_binding_array,
                address_space: space,
                element_ty: sub.element_ty,
            };
        },
        .ValuePointer { size, space } => if (vs := size) IndexableLengthInfo{
            length: .Known(vs.asU32()),
            is_pointer: true,
            is_binding_array: false,
            address_space: space,
            element_ty: null,
        } else null,
        else => null,
    };
}

/// Evaluates whether a constant integer expression is known to be statically in-bounds
/// for an indexable of `length`.
pub fn isConstantIndexInBounds(
    index_handle: Handle(Expression),
    expressions: *const Arena(Expression),
    global_expressions: *const Arena(Expression),
    constants: *const Arena(Constant),
    length: u32,
): bool {
    const val = extractConstantU32Index(index_handle, expressions, global_expressions, constants) ?? return false;
    return val < length;
}

/// Attempts to extract a non-negative `u32` constant value from an index expression.
pub fn extractConstantU32Index(
    handle: Handle(Expression),
    expressions: *const Arena(Expression),
    global_expressions: *const Arena(Expression),
    constants: *const Arena(Constant),
): u32? {
    const expr = expressions.get(handle);
    return switch (expr) {
        .Literal(lit) => literalToU32Index(lit),
        .Constant(ch) => {
            const c = constants.get(ch);
            const gexpr = global_expressions.get(c.init);
            return switch (gexpr) {
                .Literal(lit) => literalToU32Index(lit),
                .ZeroValue => 0,
                else => null,
            };
        },
        .ZeroValue => 0,
        else => null,
    };
}

fn literalToU32Index(lit: Literal): u32? {
    return switch (lit) {
        .U32(v) => v,
        .I32(v) => if (v >= 0) u32(v) else null,
        .U64(v) => if (v <= 0xFFFF_FFFF) u32(v) else null,
        .I64(v) => if (v >= 0 && v <= 0xFFFF_FFFF) u32(v) else null,
        .AbstractInt(v) => if (v >= 0 && v <= 0xFFFF_FFFF) u32(v) else null,
        else => null,
    };
}

/// Computes the exact `BoundsCheckResult` for an `Expression.Access { base, index }`.
pub fn computeAccessBoundsCheck(
    policies: BoundsCheckPolicies,
    base: Handle(Expression),
    index: Handle(Expression),
    module: *const Module,
    func: *const Function,
    info: *const FunctionInfo,
): BoundsCheckResult {
    const policy = chooseBoundsCheckPolicy(policies, base, &module.types, info);
    if (policy == .Unchecked) {
        return .Unchecked;
    }

    const base_inner = info.getExpressionType(base).innerWith(&module.types);
    const len_info = queryIndexableLengthInfo(base_inner, &module.types) ?? return .Unchecked;

    return switch (len_info.length) {
        .Known(n) => {
            if (isConstantIndexInBounds(
                index,
                &func.expressions,
                &module.global_expressions,
                &module.constants,
                n,
            )) {
                return .KnownInBounds;
            }
            return .KnownLength(n);
        },
        .Dynamic => {
            if (len_info.is_binding_array) {
                return .DynamicBindingArray(base);
            }
            return .DynamicArray(base);
        },
    };
}

/// Computes the `BoundsCheckResult` for an `Expression.AccessIndex { base, index }`.
pub fn computeAccessIndexBoundsCheck(
    policies: BoundsCheckPolicies,
    base: Handle(Expression),
    index: u32,
    module: *const Module,
    info: *const FunctionInfo,
): BoundsCheckResult {
    const policy = chooseBoundsCheckPolicy(policies, base, &module.types, info);
    if (policy == .Unchecked) {
        return .Unchecked;
    }

    const base_inner = info.getExpressionType(base).innerWith(&module.types);
    // Struct member accesses are always statically validated in-bounds.
    const is_struct = switch (base_inner) {
        .Struct => true,
        .Pointer { base: ptr_base } => switch (module.types.get(ptr_base).inner) {
            .Struct => true,
            else => false,
        },
        else => false,
    };
    if (is_struct) {
        return .KnownInBounds;
    }

    const len_info = queryIndexableLengthInfo(base_inner, &module.types) ?? return .Unchecked;
    return switch (len_info.length) {
        .Known(n) => if (index < n) .KnownInBounds else .KnownLength(n),
        .Dynamic => if (len_info.is_binding_array) .DynamicBindingArray(base) else .DynamicArray(base),
    };
}

/// Tracks which expressions in a function require runtime bounds checks or OOB locals.
/// Mirrors the bounds-check planning pass in `naga/src/proc/index.rs`.
pub struct BoundsCheckTracker {
    checked_accesses: HandleSet(Expression) = HandleSet(Expression).init(),
    checked_image_loads: HandleSet(Expression) = HandleSet(Expression).init(),
    oob_local_types: std.ArrayListUnmanaged(Handle(Type)) = std.ArrayListUnmanaged(Handle(Type)).empty,

    static fn init(): BoundsCheckTracker {
        return BoundsCheckTracker{
            checked_accesses: HandleSet(Expression).init(),
            checked_image_loads: HandleSet(Expression).init(),
            oob_local_types: std.ArrayListUnmanaged(Handle(Type)).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.checked_accesses.deinit(allocator);
        _.checked_image_loads.deinit(allocator);
        _.oob_local_types.deinit(allocator);
    }

    fn analyzeFunction(
        *_,
        allocator: std.mem.Allocator,
        policies: BoundsCheckPolicies,
        module: *const Module,
        func: *const Function,
        info: *const FunctionInfo,
    ): void! {
        try _.checked_accesses.resize(allocator, func.expressions.len());
        try _.checked_image_loads.resize(allocator, func.expressions.len());
        _.checked_accesses.clear();
        _.checked_image_loads.clear();
        _.oob_local_types.clearRetainingCapacity();

        let i: usize = 0;
        while (i < func.expressions.len()) {
            const h = Handle(Expression).fromUsize(i);
            const expr = func.expressions.get(h);
            switch (expr) {
                .Access { base, index } => {
                    const res = computeAccessBoundsCheck(policies, base, index, module, func, info);
                    switch (res) {
                        .KnownLength | .DynamicArray | .DynamicBindingArray => {
                            * = _.checked_accesses.insert(h);
                        },
                        else => {},
                    }
                },
                .AccessIndex { base, index } => {
                    const res = computeAccessIndexBoundsCheck(policies, base, index, module, info);
                    switch (res) {
                        .KnownLength | .DynamicArray | .DynamicBindingArray => {
                            * = _.checked_accesses.insert(h);
                        },
                        else => {},
                    }
                },
                .ImageLoad => {
                    if (policies.image_load != .Unchecked) {
                        * = _.checked_image_loads.insert(h);
                    }
                },
                else => {},
            }
            i += 1;
        }
    }

    fn needsBoundsCheck(handle: Handle(Expression)): bool {
        return _.checked_accesses.contains(handle) || _.checked_image_loads.contains(handle);
    }

    fn recordOobLocalType(*_, allocator: std.mem.Allocator, ty: Handle(Type)): void! {
        for (existing of _.oob_local_types.items) {
            if (existing.eql(ty)) {
                return;
            }
        }
        try _.oob_local_types.append(allocator, ty);
    }
}

// ============================================================================
// 3. Diagnostic Filter Tree (src/diagnostic_filter.rs & src/proc/mod.rs)
// ============================================================================

/// Error returned when conflicting diagnostic filters are attached to the same node.
pub struct DiagnosticFilterConflict {
    rule: FilterableTriggeringRule,
    first_severity: Severity,
    second_severity: Severity,
    first_span: Span,
    second_span: Span,
}

/// Error set for diagnostic filter tree operations.
pub err DiagnosticFilterErr {
    ConflictingFilter,
    InvalidNodeHandle,
    OutOfMemory,
}

/// Helper for building and querying hierarchical `DiagnosticFilterNode` chains in a `Module`.
/// Mirrors `DiagnosticFilterMap` / `DiagnosticFilterNode::search`.
pub struct DiagnosticFilterTree {
    nodes: *Arena(DiagnosticFilterNode),

    static fn init(nodes: *Arena(DiagnosticFilterNode)): DiagnosticFilterTree {
        return DiagnosticFilterTree{ nodes: nodes };
    }

    /// Walks up from `leaf` to the root looking for the innermost severity covering `rule`.
    /// Returns the rule's default severity if no filter matches.
    fn lookupSeverity(
        leaf: Handle(DiagnosticFilterNode)?,
        rule: FilterableTriggeringRule,
    ): Severity {
        let cur = leaf;
        while (handle := cur) {
            const node = _.nodes.get(handle);
            if (node.inner.triggering_rule.eql(rule)) {
                return node.inner.new_severity;
            }
            cur = node.parent;
        }
        return defaultSeverityForRule(rule);
    }

    /// Returns true if `rule` is disabled (`Severity.Off`) at `leaf`.
    fn isRuleOff(
        leaf: Handle(DiagnosticFilterNode)?,
        rule: FilterableTriggeringRule,
    ): bool {
        return _.lookupSeverity(leaf, rule) == .Off;
    }

    /// Appends a new diagnostic filter node on top of `parent` and returns the new leaf handle.
    fn pushFilter(
        *_,
        allocator: std.mem.Allocator,
        parent: Handle(DiagnosticFilterNode)?,
        filter: DiagnosticFilter,
        span: Span,
    ): Handle(DiagnosticFilterNode)! {
        return try _.nodes.append(
            allocator,
            DiagnosticFilterNode{
                inner: filter,
                parent: parent,
            },
            span,
        );
    }

    /// Computes the depth of the filter chain starting from `leaf`.
    fn chainDepth(leaf: Handle(DiagnosticFilterNode)?): usize {
        let depth: usize = 0;
        let cur = leaf;
        while (handle := cur) {
            depth += 1;
            cur = _.nodes.get(handle).parent;
        }
        return depth;
    }

    /// Checks whether a local group of filters (attached to the same scope) has duplicate rules
    /// with conflicting severities.
    static fn detectConflict(
        filters: []const DiagnosticFilter,
        spans: []const Span,
    ): DiagnosticFilterConflict? {
        let i: usize = 0;
        while (i < filters.len) {
            let j: usize = i + 1;
            while (j < filters.len) {
                if (filters[i].triggering_rule.eql(filters[j].triggering_rule)) {
                    if (filters[i].new_severity != filters[j].new_severity) {
                        return DiagnosticFilterConflict{
                            rule: filters[i].triggering_rule,
                            first_severity: filters[i].new_severity,
                            second_severity: filters[j].new_severity,
                            first_span: if (i < spans.len) spans[i] else Span.UNDEFINED,
                            second_span: if (j < spans.len) spans[j] else Span.UNDEFINED,
                        };
                    }
                }
                j += 1;
            }
            i += 1;
        }
        return null;
    }

    /// Collects all active filters from `leaf` up to the root in innermost-first order.
    fn collectChain(
        allocator: std.mem.Allocator,
        leaf: Handle(DiagnosticFilterNode)?,
    ): std.ArrayListUnmanaged(DiagnosticFilter)! {
        let out = std.ArrayListUnmanaged(DiagnosticFilter).empty;
        errdefer out.deinit(allocator);
        let cur = leaf;
        while (handle := cur) {
            const node = _.nodes.get(handle);
            try out.append(allocator, node.inner);
            cur = node.parent;
        }
        return out;
    }
}

/// Returns the WGSL default `Severity` for a `FilterableTriggeringRule`.
pub fn defaultSeverityForRule(rule: FilterableTriggeringRule): Severity {
    return switch (rule) {
        .Standard(std_rule) => switch (std_rule) {
            .DerivativeUniformity => .Error,
            .SubgroupUniformity => .Error,
        },
        .Unknown => .Warning,
        .User => .Warning,
    };
}

/// Returns the WGSL textual name of a `Severity`.
pub fn severityToWgsl(sev: Severity): string {
    return switch (sev) {
        .Off => "off",
        .Info => "info",
        .Warning => "warning",
        .Error => "error",
    };
}

/// Returns the WGSL textual name of a `StandardFilterableTriggeringRule`.
pub fn standardRuleToWgsl(rule: StandardFilterableTriggeringRule): string {
    return switch (rule) {
        .DerivativeUniformity => "derivative_uniformity",
        .SubgroupUniformity => "subgroup_uniformity",
    };
}

// ============================================================================
// 4. Expression Kind & Purity Helpers (src/proc/mod.rs & constant_evaluator.rs)
// ============================================================================

/// Side-effect and evaluation classification of an IR expression.
pub enum ExpressionPurity: u8 {
    /// Compile-time constant, completely pure and free to duplicate.
    ConstPure = 0,
    /// Depends on pipeline overrides, pure at pipeline creation time.
    OverridePure = 1,
    /// Pure runtime computation without memory reads or side effects.
    RuntimePure = 2,
    /// Reads mutable memory (locals, globals, images) — cannot be reordered across stores.
    ReadsMemory = 3,
    /// Result of a statement with side effects (Call, Atomic, Subgroup, WorkGroupUniformLoad).
    ImpureResult = 4,
}

/// Summary metadata about an expression's evaluation characteristics.
pub struct ExpressionCharacteristics {
    kind: ExpressionKind,
    purity: ExpressionPurity,
    is_reference: bool,
    must_bake: bool,
    never_bake: bool,
}

/// Classifies an expression's purity and baking requirements.
pub fn classifyExpression(
    expr: Expression,
    expressions: *const Arena(Expression),
): ExpressionCharacteristics {
    return switch (expr) {
        .Literal | .Constant | .ZeroValue => ExpressionCharacteristics{
            kind: .Const,
            purity: .ConstPure,
            is_reference: false,
            must_bake: false,
            never_bake: true,
        },
        .Override => ExpressionCharacteristics{
            kind: .Override,
            purity: .OverridePure,
            is_reference: false,
            must_bake: false,
            never_bake: true,
        },
        .FunctionArgument | .GlobalVariable | .LocalVariable => ExpressionCharacteristics{
            kind: .Runtime,
            purity: .RuntimePure,
            is_reference: true,
            must_bake: false,
            never_bake: true,
        },
        .Load | .ImageSample | .ImageLoad | .ImageQuery | .ArrayLength | .RayQueryVertexPositions | .RayQueryGetIntersection | .HitObjectQuery | .CooperativeLoad => ExpressionCharacteristics{
            kind: .Runtime,
            purity: .ReadsMemory,
            is_reference: false,
            must_bake: false,
            never_bake: false,
        },
        .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => ExpressionCharacteristics{
            kind: .Runtime,
            purity: .ImpureResult,
            is_reference: false,
            must_bake: true,
            never_bake: false,
        },
        .Unary { expr: sub } => {
            const sub_c = classifyExpression(expressions.get(sub), expressions);
            return ExpressionCharacteristics{
                kind: sub_c.kind,
                purity: sub_c.purity,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .Binary { left, right } => {
            const lc = classifyExpression(expressions.get(left), expressions);
            const rc = classifyExpression(expressions.get(right), expressions);
            return ExpressionCharacteristics{
                kind: combineExpressionKind(lc.kind, rc.kind),
                purity: combineExpressionPurity(lc.purity, rc.purity),
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .Splat { value } => {
            const vc = classifyExpression(expressions.get(value), expressions);
            return ExpressionCharacteristics{
                kind: vc.kind,
                purity: vc.purity,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .Swizzle { vector } => {
            const vc = classifyExpression(expressions.get(vector), expressions);
            return ExpressionCharacteristics{
                kind: vc.kind,
                purity: vc.purity,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .As { expr: sub } => {
            const sc = classifyExpression(expressions.get(sub), expressions);
            return ExpressionCharacteristics{
                kind: sc.kind,
                purity: sc.purity,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .Bitcast { expr: sub } => {
            const sc = classifyExpression(expressions.get(sub), expressions);
            return ExpressionCharacteristics{
                kind: sc.kind,
                purity: sc.purity,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        .Compose { components } => {
            let k: ExpressionKind = .Const;
            let p: ExpressionPurity = .ConstPure;
            for (c of components) {
                const cc = classifyExpression(expressions.get(c), expressions);
                k = combineExpressionKind(k, cc.kind);
                p = combineExpressionPurity(p, cc.purity);
            }
            return ExpressionCharacteristics{
                kind: k,
                purity: p,
                is_reference: false,
                must_bake: false,
                never_bake: false,
            };
        },
        else => ExpressionCharacteristics{
            kind: .Runtime,
            purity: .RuntimePure,
            is_reference: false,
            must_bake: false,
            never_bake: false,
        },
    };
}

/// Combines two `ExpressionKind` values, taking the most dynamic kind.
pub fn combineExpressionKind(a: ExpressionKind, b: ExpressionKind): ExpressionKind {
    if (a == .Runtime || b == .Runtime) {
        return .Runtime;
    }
    if (a == .Override || b == .Override) {
        return .Override;
    }
    return .Const;
}

/// Combines two `ExpressionPurity` values, taking the least pure level.
pub fn combineExpressionPurity(a: ExpressionPurity, b: ExpressionPurity): ExpressionPurity {
    return if ((a as u8) >= (b as u8)) a else b;
}

/// Returns true if an expression is a side-effect-free memory reference chain
/// (e.g. `global.field[i]`, `local.x`, `arg[0]`).
pub fn isAccessChainToLocalOrGlobal(
    handle: Handle(Expression),
    expressions: *const Arena(Expression),
): bool {
    let cur = handle;
    let guard: usize = 0;
    while (guard < 64) {
        guard += 1;
        switch (expressions.get(cur)) {
            .GlobalVariable | .LocalVariable | .FunctionArgument => return true,
            .Access { base } => cur = base,
            .AccessIndex { base } => cur = base,
            else => return false,
        }
    }
    return false;
}

/// Traces an access chain back to its root `GlobalVariable` handle, if any.
pub fn rootGlobalVariable(
    handle: Handle(Expression),
    expressions: *const Arena(Expression),
): Handle(GlobalVariable)? {
    let cur = handle;
    let guard: usize = 0;
    while (guard < 64) {
        guard += 1;
        switch (expressions.get(cur)) {
            .GlobalVariable(gv) => return gv,
            .Access { base } => cur = base,
            .AccessIndex { base } => cur = base,
            .Load { pointer } => cur = pointer,
            else => return null,
        }
    }
    return null;
}

/// Traces an access chain back to its root `LocalVariable` handle, if any.
pub fn rootLocalVariable(
    handle: Handle(Expression),
    expressions: *const Arena(Expression),
): Handle(LocalVariable)? {
    let cur = handle;
    let guard: usize = 0;
    while (guard < 64) {
        guard += 1;
        switch (expressions.get(cur)) {
            .LocalVariable(lv) => return lv,
            .Access { base } => cur = base,
            .AccessIndex { base } => cur = base,
            .Load { pointer } => cur = pointer,
            else => return null,
        }
    }
    return null;
}

/// Collects all direct child expression handles referenced by `expr`.
pub fn collectDirectExpressionChildren(
    allocator: std.mem.Allocator,
    expr: Expression,
    out: *std.ArrayListUnmanaged(Handle(Expression)),
): void! {
    switch (expr) {
        .Literal | .Constant | .Override | .ZeroValue | .FunctionArgument | .GlobalVariable | .LocalVariable | .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => {},
        .Compose { components } => {
            for (c of components) {
                try out.append(allocator, c);
            }
        },
        .Access { base, index } => {
            try out.append(allocator, base);
            try out.append(allocator, index);
        },
        .AccessIndex { base } => {
            try out.append(allocator, base);
        },
        .Splat { value } => {
            try out.append(allocator, value);
        },
        .Swizzle { vector } => {
            try out.append(allocator, vector);
        },
        .Load { pointer } => {
            try out.append(allocator, pointer);
        },
        .ImageSample { image, sampler, coordinate, array_index, offset, level, depth_ref } => {
            try out.append(allocator, image);
            try out.append(allocator, sampler);
            try out.append(allocator, coordinate);
            if (ai := array_index) { try out.append(allocator, ai); }
            if (off := offset) { try out.append(allocator, off); }
            switch (level) {
                .Exact(e) => try out.append(allocator, e),
                .Bias(b) => try out.append(allocator, b),
                .Gradient { x, y } => {
                    try out.append(allocator, x);
                    try out.append(allocator, y);
                },
                else => {},
            }
            if (dr := depth_ref) { try out.append(allocator, dr); }
        },
        .ImageLoad { image, coordinate, array_index, sample, level } => {
            try out.append(allocator, image);
            try out.append(allocator, coordinate);
            if (ai := array_index) { try out.append(allocator, ai); }
            if (s := sample) { try out.append(allocator, s); }
            if (l := level) { try out.append(allocator, l); }
        },
        .ImageQuery { image, query } => {
            try out.append(allocator, image);
            switch (query) {
                .Size { level } => {
                    if (l := level) { try out.append(allocator, l); }
                },
                else => {},
            }
        },
        .Unary { expr: sub } => try out.append(allocator, sub),
        .Binary { left, right } => {
            try out.append(allocator, left);
            try out.append(allocator, right);
        },
        .Select { condition, accept, reject } => {
            try out.append(allocator, condition);
            try out.append(allocator, accept);
            try out.append(allocator, reject);
        },
        .Derivative { expr: sub } => try out.append(allocator, sub),
        .Relational { argument } => try out.append(allocator, argument),
        .Math { arg, arg1, arg2, arg3 } => {
            try out.append(allocator, arg);
            if (a1 := arg1) { try out.append(allocator, a1); }
            if (a2 := arg2) { try out.append(allocator, a2); }
            if (a3 := arg3) { try out.append(allocator, a3); }
        },
        .As { expr: sub } => try out.append(allocator, sub),
        .Bitcast { expr: sub } => try out.append(allocator, sub),
        .ArrayLength(sub) => try out.append(allocator, sub),
        .RayQueryVertexPositions { query } => try out.append(allocator, query),
        .RayQueryGetIntersection { query } => try out.append(allocator, query),
        .HitObjectQuery { hit_object } => try out.append(allocator, hit_object),
        .CooperativeLoad { data } => {
            try out.append(allocator, data.pointer);
            try out.append(allocator, data.stride);
        },
        .CooperativeMultiplyAdd { a, b, c } => {
            try out.append(allocator, a);
            try out.append(allocator, b);
            try out.append(allocator, c);
        },
    }
}

// ============================================================================
// 5. Type Methods & Overload Resolution Helpers (src/proc/type_methods.rs & overloads/)
// ============================================================================

/// Scalar conversion rank used during WGSL automatic abstract-type conversion.
/// Mirrors `naga::proc::overloads::ScalarSet` / conversion rank rules.
pub const CONVERSION_RANK_IDENTITY: u8 = 0;
pub const CONVERSION_RANK_ABSTRACT_INT_TO_I32: u8 = 1;
pub const CONVERSION_RANK_ABSTRACT_INT_TO_U32: u8 = 2;
pub const CONVERSION_RANK_ABSTRACT_INT_TO_F32: u8 = 3;
pub const CONVERSION_RANK_ABSTRACT_INT_TO_F16: u8 = 4;
pub const CONVERSION_RANK_ABSTRACT_FLOAT_TO_F32: u8 = 1;
pub const CONVERSION_RANK_ABSTRACT_FLOAT_TO_F16: u8 = 2;

/// Bitset of scalar types supported by an overload rule.
/// Mirrors `naga::proc::overloads::ScalarSet`.
pub struct ScalarSet {
    bits: u16 = 0,

    pub const EMPTY: ScalarSet = ScalarSet{ bits: 0 };
    pub const BOOL: ScalarSet = ScalarSet{ bits: 1 << 0 };
    pub const I32: ScalarSet = ScalarSet{ bits: 1 << 1 };
    pub const U32: ScalarSet = ScalarSet{ bits: 1 << 2 };
    pub const I64: ScalarSet = ScalarSet{ bits: 1 << 3 };
    pub const U64: ScalarSet = ScalarSet{ bits: 1 << 4 };
    pub const F16: ScalarSet = ScalarSet{ bits: 1 << 5 };
    pub const F32: ScalarSet = ScalarSet{ bits: 1 << 6 };
    pub const F64: ScalarSet = ScalarSet{ bits: 1 << 7 };
    pub const ABSTRACT_INT: ScalarSet = ScalarSet{ bits: 1 << 8 };
    pub const ABSTRACT_FLOAT: ScalarSet = ScalarSet{ bits: 1 << 9 };

    pub const FLOAT: ScalarSet = ScalarSet{ bits: (1 << 5) | (1 << 6) | (1 << 7) | (1 << 9) };
    pub const CONCRETE_FLOAT: ScalarSet = ScalarSet{ bits: (1 << 5) | (1 << 6) | (1 << 7) };
    pub const INTEGER: ScalarSet = ScalarSet{ bits: (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 8) };
    pub const SIGNED_INTEGER: ScalarSet = ScalarSet{ bits: (1 << 1) | (1 << 3) | (1 << 8) };
    pub const UNSIGNED_INTEGER: ScalarSet = ScalarSet{ bits: (1 << 2) | (1 << 4) };
    pub const NUMERIC: ScalarSet = ScalarSet{ bits: 0x03FE };

    static fn fromScalar(s: Scalar): ScalarSet {
        return switch (s.kind) {
            .Bool => ScalarSet.BOOL,
            .Sint => switch (s.width) {
                4 => ScalarSet.I32,
                8 => ScalarSet.I64,
                else => ScalarSet.EMPTY,
            },
            .Uint => switch (s.width) {
                4 => ScalarSet.U32,
                8 => ScalarSet.U64,
                else => ScalarSet.EMPTY,
            },
            .Float => switch (s.width) {
                2 => ScalarSet.F16,
                4 => ScalarSet.F32,
                8 => ScalarSet.F64,
                else => ScalarSet.EMPTY,
            },
            .AbstractInt => ScalarSet.ABSTRACT_INT,
            .AbstractFloat => ScalarSet.ABSTRACT_FLOAT,
        };
    }

    fn contains(other: ScalarSet): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn containsScalar(s: Scalar): bool {
        const bit = ScalarSet.fromScalar(s);
        return bit.bits != 0 && (_.bits & bit.bits) == bit.bits;
    }

    fn unionWith(other: ScalarSet): ScalarSet {
        return ScalarSet{ bits: _.bits | other.bits };
    }

    fn intersection(other: ScalarSet): ScalarSet {
        return ScalarSet{ bits: _.bits & other.bits };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }
}

/// Computes the automatic conversion rank from scalar `from` to scalar `to`,
/// or `null` if no implicit conversion is permitted in WGSL.
pub fn scalarConversionRank(src: Scalar, dst: Scalar): u8? {
    if (src.eql(dst)) {
        return CONVERSION_RANK_IDENTITY;
    }
    return switch (src.kind) {
        .AbstractInt => switch (dst.kind) {
            .Sint => if (dst.width == 4) CONVERSION_RANK_ABSTRACT_INT_TO_I32 else 5,
            .Uint => if (dst.width == 4) CONVERSION_RANK_ABSTRACT_INT_TO_U32 else 6,
            .Float => switch (dst.width) {
                4 => CONVERSION_RANK_ABSTRACT_INT_TO_F32,
                2 => CONVERSION_RANK_ABSTRACT_INT_TO_F16,
                8 => 7,
                else => null,
            },
            .AbstractFloat => 1,
            else => null,
        },
        .AbstractFloat => switch (dst.kind) {
            .Float => switch (dst.width) {
                4 => CONVERSION_RANK_ABSTRACT_FLOAT_TO_F32,
                2 => CONVERSION_RANK_ABSTRACT_FLOAT_TO_F16,
                8 => 3,
                else => null,
            },
            else => null,
        },
        else => null,
    };
}

/// Finds the common scalar type for two operands under WGSL automatic conversion rules.
pub fn commonScalar(a: Scalar, b: Scalar): Scalar? {
    if (a.eql(b)) {
        return a;
    }
    if (scalarConversionRank(a, b) != null) {
        return b;
    }
    if (scalarConversionRank(b, a) != null) {
        return a;
    }
    return null;
}

/// Concretizes an abstract scalar to its default concrete WGSL scalar (`i32` / `f32`).
pub fn concretizeScalar(s: Scalar): Scalar {
    return switch (s.kind) {
        .AbstractInt => Scalar.I32,
        .AbstractFloat => Scalar.F32,
        else => s,
    };
}

/// Concretizes an abstract `TypeInner` (scalar, vector, or matrix) to its default concrete form.
pub fn concretizeTypeInner(inner: TypeInner): TypeInner {
    return switch (inner) {
        .Scalar(s) => .Scalar(concretizeScalar(s)),
        .Vector { size, scalar } => .Vector { size: size, scalar: concretizeScalar(scalar) },
        .Matrix { columns, rows, scalar } => .Matrix {
            columns: columns,
            rows: rows,
            scalar: concretizeScalar(scalar),
        },
        else => inner,
    };
}

/// Returns true if `inner` is a floating-point scalar, vector, or matrix.
pub fn isFloatType(inner: TypeInner): bool {
    if (s := inner.scalar()) {
        return s.kind == .Float || s.kind == .AbstractFloat;
    }
    return false;
}

/// Returns true if `inner` is an integer scalar or vector (signed, unsigned, or abstract).
pub fn isIntType(inner: TypeInner): bool {
    if (s := inner.scalar()) {
        return s.kind == .Sint || s.kind == .Uint || s.kind == .AbstractInt;
    }
    return false;
}

/// Returns true if `inner` is a signed integer scalar or vector.
pub fn isSignedIntType(inner: TypeInner): bool {
    if (s := inner.scalar()) {
        return s.kind == .Sint || s.kind == .AbstractInt;
    }
    return false;
}

/// Returns true if `inner` is an unsigned integer scalar or vector.
pub fn isUnsignedIntType(inner: TypeInner): bool {
    if (s := inner.scalar()) {
        return s.kind == .Uint;
    }
    return false;
}

/// Returns true if `inner` is a boolean scalar or vector.
pub fn isBoolType(inner: TypeInner): bool {
    if (s := inner.scalar()) {
        return s.kind == .Bool;
    }
    return false;
}

/// Returns the vector size of `inner` if it is a `Vector`, otherwise `null`.
pub fn vectorSizeOf(inner: TypeInner): VectorSize? {
    return switch (inner) {
        .Vector { size } => size,
        .ValuePointer { size } => size,
        else => null,
    };
}

/// Returns the total scalar component count of a scalar (1), vector (2..4), or matrix (cols*rows).
pub fn componentCountOf(inner: TypeInner): u32? {
    return switch (inner) {
        .Scalar => 1,
        .Vector { size } => size.asU32(),
        .Matrix { columns, rows } => columns.asU32() * rows.asU32(),
        else => null,
    };
}

/// Descriptor for a single built-in math function overload signature.
pub struct OverloadRule {
    arg_count: u8,
    allowed_scalars: ScalarSet,
    allows_scalar: bool,
    allows_vector: bool,
    allows_matrix: bool,
    returns_bool: bool,
    returns_scalar: bool,
}

/// Returns the overload rule descriptor for a `MathFunction`.
/// Mirrors `naga::proc::overloads::math_function_overloads`.
pub fn mathFunctionOverloadRule(fun: MathFunction): OverloadRule {
    return switch (fun) {
        // Float-only unary/binary/ternary scalar-or-vector functions
        .Cos | .Cosh | .Sin | .Sinh | .Tan | .Tanh | .Acos | .Asin | .Atan | .Asinh | .Acosh | .Atanh | .Radians | .Degrees | .Ceil | .Floor | .Round | .Fract | .Trunc | .Exp | .Exp2 | .Log | .Log2 | .Sqrt | .InverseSqrt | .Saturate | .QuantizeToF16 => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Atan2 | .Pow | .Step => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Fma | .Mix | .SmoothStep => OverloadRule{
            arg_count: 3,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        // Numeric (float + int) functions
        .Abs | .Sign => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT.unionWith(ScalarSet.SIGNED_INTEGER).unionWith(ScalarSet.UNSIGNED_INTEGER),
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Min | .Max => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.NUMERIC,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Clamp => OverloadRule{
            arg_count: 3,
            allowed_scalars: ScalarSet.NUMERIC,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        // Geometric functions
        .Dot => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.NUMERIC,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Cross => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Distance => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Length => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Normalize => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Reflect => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .FaceForward | .Refract => OverloadRule{
            arg_count: 3,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        // Matrix functions
        .Transpose | .Inverse => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: false,
            allows_matrix: true,
            returns_bool: false,
            returns_scalar: false,
        },
        .Determinant => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: false,
            allows_matrix: true,
            returns_bool: false,
            returns_scalar: true,
        },
        .Outer => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        // Bit manipulation functions
        .CountTrailingZeros | .CountLeadingZeros | .CountOneBits | .ReverseBits | .FirstTrailingBit | .FirstLeadingBit => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.INTEGER,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .ExtractBits => OverloadRule{
            arg_count: 3,
            allowed_scalars: ScalarSet.INTEGER,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .InsertBits => OverloadRule{
            arg_count: 4,
            allowed_scalars: ScalarSet.INTEGER,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        // Packing / unpacking & decomposition
        .Ldexp => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Modf | .Frexp => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.FLOAT,
            allows_scalar: true,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
        .Dot4I8Packed | .Dot4U8Packed => OverloadRule{
            arg_count: 2,
            allowed_scalars: ScalarSet.U32,
            allows_scalar: true,
            allows_vector: false,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Pack4x8snorm | .Pack4x8unorm | .Pack2x16snorm | .Pack2x16unorm | .Pack2x16float => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.F32,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Pack4xI8 | .Pack4xI8Clamp => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.I32,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Pack4xU8 | .Pack4xU8Clamp => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.U32,
            allows_scalar: false,
            allows_vector: true,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: true,
        },
        .Unpack4x8snorm | .Unpack4x8unorm | .Unpack2x16snorm | .Unpack2x16unorm | .Unpack2x16float | .Unpack4xI8 | .Unpack4xU8 => OverloadRule{
            arg_count: 1,
            allowed_scalars: ScalarSet.U32,
            allows_scalar: true,
            allows_vector: false,
            allows_matrix: false,
            returns_bool: false,
            returns_scalar: false,
        },
    };
}

/// Checks whether a candidate `TypeInner` is accepted as the primary argument for `fun`.
pub fn mathFunctionAcceptsType(fun: MathFunction, inner: TypeInner): bool {
    const rule = mathFunctionOverloadRule(fun);
    return switch (inner) {
        .Scalar(s) => rule.allows_scalar && rule.allowed_scalars.containsScalar(s),
        .Vector { scalar } => rule.allows_vector && rule.allowed_scalars.containsScalar(scalar),
        .Matrix { scalar } => rule.allows_matrix && rule.allowed_scalars.containsScalar(scalar),
        else => false,
    };
}

/// Checks whether a `Module` uses any `f16` types anywhere in its type arena.
pub fn moduleUsesF16(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        if (sc := ty.inner.scalar()) {
            if (sc.kind == .Float && sc.width == 2) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Checks whether a `Module` uses any `f64` types anywhere in its type arena.
pub fn moduleUsesF64(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        if (sc := ty.inner.scalar()) {
            if (sc.kind == .Float && sc.width == 8) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Checks whether a `Module` uses any `i64` or `u64` types anywhere in its type arena.
pub fn moduleUsesInt64(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        if (sc := ty.inner.scalar()) {
            if ((sc.kind == .Sint || sc.kind == .Uint) && sc.width == 8) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Checks whether a `Module` uses dual-source blending (`blend_src != null` on any binding).
pub fn moduleUsesDualSourceBlending(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        switch (ty.inner) {
            .Struct { members } => {
                for (m of members) {
                    if (b := m.binding) {
                        switch (b) {
                            .Location { blend_src } => {
                                if (blend_src != null) {
                                    return true;
                                }
                            },
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
        i += 1;
    }
    for (ep of module.entry_points.items) {
        if (res := ep.function.result) {
            if (b := res.binding) {
                switch (b) {
                    .Location { blend_src } => {
                        if (blend_src != null) {
                            return true;
                        }
                    },
                    else => {},
                }
            }
        }
    }
    return false;
}

/// Checks whether a `Module` uses any `ClipDistances` built-in binding.
pub fn moduleUsesClipDistances(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        switch (ty.inner) {
            .Struct { members } => {
                for (m of members) {
                    if (b := m.binding) {
                        switch (b) {
                            .BuiltIn(bi) => {
                                if (bi == .ClipDistances) {
                                    return true;
                                }
                            },
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
        i += 1;
    }
    return false;
}

/// Checks whether a `Module` uses any `PrimitiveIndex` built-in binding.
pub fn moduleUsesPrimitiveIndex(module: *const Module): bool {
    let i: usize = 0;
    while (i < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(i));
        switch (ty.inner) {
            .Struct { members } => {
                for (m of members) {
                    if (b := m.binding) {
                        switch (b) {
                            .BuiltIn(bi) => {
                                if (bi == .PrimitiveIndex) {
                                    return true;
                                }
                            },
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
        i += 1;
    }
    for (ep of module.entry_points.items) {
        for (arg of ep.function.arguments.items) {
            if (b := arg.binding) {
                switch (b) {
                    .BuiltIn(bi) => {
                        if (bi == .PrimitiveIndex) {
                            return true;
                        }
                    },
                    else => {},
                }
            }
        }
    }
    return false;
}

/// Checks whether a `Module` uses any subgroup operations or subgroup built-ins.
pub fn moduleUsesSubgroups(module: *const Module): bool {
    for (ep of module.entry_points.items) {
        if (functionUsesSubgroups(&ep.function)) {
            return true;
        }
    }
    let i: usize = 0;
    while (i < module.functions.len()) {
        const f = module.functions.getConstPtr(Handle(Function).fromUsize(i));
        if (functionUsesSubgroups(f)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn functionUsesSubgroups(func: *const Function): bool {
    for (arg of func.arguments.items) {
        if (b := arg.binding) {
            switch (b) {
                .BuiltIn(bi) => {
                    if (bi == .SubgroupSize || bi == .SubgroupInvocationId || bi == .NumSubgroups || bi == .SubgroupId) {
                        return true;
                    }
                },
                else => {},
            }
        }
    }
    return blockUsesSubgroups(&func.body);
}

fn blockUsesSubgroups(block: *const Block): bool {
    let i: usize = 0;
    while (i < block.body.items.len) {
        switch (block.body.items[i]) {
            .SubgroupBallot | .SubgroupGather | .SubgroupCollectiveOperation | .SubgroupBallotFindBit => return true,
            .Block => |*b| {
                if (blockUsesSubgroups(b)) {
                    return true;
                }
            },
            .If => |*if_s| {
                if (blockUsesSubgroups(&if_s.accept) || blockUsesSubgroups(&if_s.reject)) {
                    return true;
                }
            },
            .Switch => |*sw| {
                let ci: usize = 0;
                while (ci < sw.cases.items.len) {
                    if (blockUsesSubgroups(&sw.cases.items[ci].body)) {
                        return true;
                    }
                    ci += 1;
                }
            },
            .Loop => |*lp| {
                if (blockUsesSubgroups(&lp.body) || blockUsesSubgroups(&lp.continuing)) {
                    return true;
                }
            },
            else => {},
        }
        i += 1;
    }
    return false;
}

// Pipeline-overridable constants processing, continue-forwarding for switches in loops,
// and diagnostic filter trees/maps.
// Ported from `naga-31.0.1/src/back/pipeline_constants.rs`,
// `naga-31.0.1/src/back/continue_forward.rs`, and `naga-31.0.1/src/diagnostic_filter.rs`.

const std = @import("std");
import { Span, NonMaxU32 } from "./span.cp";
import { Handle, Range, Arena, HandleVec, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
} from "./ir_types.cp";
import {
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    Expression,
    SampleLevel,
    ImageQuery,
    AtomicFunction,
    GatherMode,
    CooperativeData,
} from "./ir_expr.cp";
import {
    ShaderStage,
    Block,
    Statement,
    SwitchCase,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
    ReorderHint,
    Function,
    EntryPoint,
    MeshStageInfo,
    Module,
    Severity,
    StandardFilterableTriggeringRule,
    FilterableTriggeringRule,
    DiagnosticFilter,
    DiagnosticFilterNode,
    NamedExpressions,
    NamedExpressionEntry,
} from "./ir_stmt.cp";
import { compact, KeepUnused } from "./compact.cp";
import { Emitter } from "./proc_emitter.cp";
import { Layouter } from "./proc_layouter.cp";
import { Namer } from "./proc_namer.cp";
import {
    ExpressionKind,
    ExpressionKindTracker,
    ConstantEvaluator,
    ConstantEvaluatorError,
} from "./proc_const_eval.cp";
import {
    ValidationFlags,
    Capabilities,
    ModuleInfo,
    ValidationError,
} from "./valid_types.cp";
import { Validator } from "./valid_module.cp";
import { PipelineConstants, PipelineConstantEntry } from "./back_common.cp";

// ============================================================================
// Part 1: Diagnostic Filter Trees & Maps (`diagnostic_filter.rs`)
// ============================================================================

/// Log level corresponding to non-error diagnostic severities.
pub enum DiagnosticLogLevel: u8 {
    Info,
    Warn,
    Error,

    fn asStr(): string {
        return switch (_) {
            .Info => "info",
            .Warn => "warn",
            .Error => "error",
        };
    }
}

/// Result of consulting a `Severity` for a diagnostic condition.
pub enum DiagnosticAction: u8 {
    /// Diagnostic is suppressed (`Severity::Off`).
    Ignore,
    /// Diagnostic should be logged at `Info` level.
    LogInfo,
    /// Diagnostic should be logged at `Warn` level.
    LogWarn,
    /// Diagnostic is fatal and must fail validation (`Severity::Error`).
    FailError,

    fn isFatal(): bool {
        return _ == .FailError;
    }

    fn isSuppressed(): bool {
        return _ == .Ignore;
    }

    fn logLevel(): DiagnosticLogLevel? {
        return switch (_) {
            .Ignore => null,
            .LogInfo => .Info,
            .LogWarn => .Warn,
            .FailError => .Error,
        };
    }
}

/// Evaluates how a diagnostic at `severity` should be handled.
/// Mirrors `Severity::report_diag`.
pub fn evaluateDiagnosticSeverity(severity: Severity): DiagnosticAction {
    return switch (severity) {
        .Off => .Ignore,
        .Info => .LogInfo,
        .Warning => .LogWarn,
        .Error => .FailError,
    };
}

/// Returns the WGSL default severity for a `StandardFilterableTriggeringRule`.
/// Mirrors `StandardFilterableTriggeringRule::default_severity`.
pub fn standardRuleDefaultSeverity(rule: StandardFilterableTriggeringRule): Severity {
    return switch (rule) {
        .DerivativeUniformity => .Error,
        .SubgroupUniformity => .Error,
    };
}

/// Returns the canonical WGSL name of a `StandardFilterableTriggeringRule`.
pub fn standardRuleName(rule: StandardFilterableTriggeringRule): string {
    return switch (rule) {
        .DerivativeUniformity => "derivative_uniformity",
        .SubgroupUniformity => "subgroup_uniformity",
    };
}

/// Parses a standard filterable triggering rule from its WGSL identifier.
pub fn parseStandardRule(name: string): StandardFilterableTriggeringRule? {
    if (std.mem.eql(u8, name, "derivative_uniformity")) {
        return .DerivativeUniformity;
    }
    return null;
}

/// Parses a diagnostic severity keyword from WGSL.
pub fn parseDiagnosticSeverity(name: string): Severity? {
    if (std.mem.eql(u8, name, "off")) return .Off;
    if (std.mem.eql(u8, name, "info")) return .Info;
    if (std.mem.eql(u8, name, "warning")) return .Warning;
    if (std.mem.eql(u8, name, "error")) return .Error;
    return null;
}

/// Formats a `Severity` back to its WGSL keyword.
pub fn severityToWgsl(severity: Severity): string {
    return switch (severity) {
        .Off => "off",
        .Info => "info",
        .Warning => "warning",
        .Error => "error",
    };
}

/// Determines whether `DiagnosticFilterMap.add` considers full duplicates a conflict.
/// In WGSL, directive position does not consider this a conflict, while attribute position does.
/// Mirrors `naga::diagnostic_filter::ShouldConflictOnFullDuplicate`.
pub enum ShouldConflictOnFullDuplicate: u8 {
    /// Use this for `@diagnostic(...)` attributes in WGSL.
    Yes,
    /// Use this for `diagnostic(...);` module directives in WGSL.
    No,

    fn shouldConflict(): bool {
        return _ == .Yes;
    }
}

/// Error returned by `DiagnosticFilterMap.add` when conflicting rules are encountered.
/// Mirrors `naga::diagnostic_filter::ConflictingDiagnosticRuleError`.
pub struct ConflictingDiagnosticRuleError {
    triggering_rule_spans: [2]Span,

    static fn new(first: Span, second: Span): ConflictingDiagnosticRuleError {
        return ConflictingDiagnosticRuleError{
            triggering_rule_spans: [first, second],
        };
    }

    fn firstSpan(): Span {
        return _.triggering_rule_spans[0];
    }

    fn secondSpan(): Span {
        return _.triggering_rule_spans[1];
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "conflicting diagnostic filter rule (first at {d}..{d}, second at {d}..{d})",
            [
                _.triggering_rule_spans[0].start,
                _.triggering_rule_spans[0].end,
                _.triggering_rule_spans[1].start,
                _.triggering_rule_spans[1].end,
            ],
        ) catch "conflicting diagnostic filter rule";
    }
}

/// Error set for diagnostic filter map operations.
pub err DiagnosticFilterErr {
    ConflictingRule,
    OutOfMemory,
}

/// Compares two `FilterableTriggeringRule` values for structural equality.
pub fn triggeringRulesEqual(a: FilterableTriggeringRule, b: FilterableTriggeringRule): bool {
    switch (a) {
        .Standard(sa) => {
            switch (b) {
                .Standard(sb) => return sa == sb,
                else => return false,
            }
        },
        .Unknown(ua) => {
            switch (b) {
                .Unknown(ub) => return std.mem.eql(u8, ua, ub),
                else => return false,
            }
        },
        .User(pa) => {
            switch (b) {
                .User(pb) => return std.mem.eql(u8, pa[0], pb[0]) && std.mem.eql(u8, pa[1], pb[1]),
                else => return false,
            }
        },
    }
}

/// Entry stored inside a `DiagnosticFilterMap`.
pub struct DiagnosticFilterMapEntry {
    rule: FilterableTriggeringRule,
    severity: Severity,
    span: Span,
}

/// A map from diagnostic filter triggering rules to their `(Severity, Span)`.
/// Preserves insertion order and detects duplicate/conflicting filters.
/// Mirrors `naga::diagnostic_filter::DiagnosticFilterMap`.
pub struct DiagnosticFilterMap {
    entries: std.ArrayListUnmanaged(DiagnosticFilterMapEntry) = std.ArrayListUnmanaged(DiagnosticFilterMapEntry).empty,
    last_conflict: ConflictingDiagnosticRuleError? = null,

    static fn init(): DiagnosticFilterMap {
        return DiagnosticFilterMap{
            entries: std.ArrayListUnmanaged(DiagnosticFilterMapEntry).empty,
            last_conflict: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.last_conflict = null;
    }

    /// Adds the given `diagnostic_filter` parsed at `span` to this map.
    /// Returns `error.ConflictingRule` and populates `last_conflict` on conflict.
    fn add(
        *_,
        allocator: std.mem.Allocator,
        diagnostic_filter: DiagnosticFilter,
        span: Span,
        should_conflict_on_full_duplicate: ShouldConflictOnFullDuplicate,
    ): DiagnosticFilterErr!void {
        for (existing of _.entries.items) {
            if (triggeringRulesEqual(existing.rule, diagnostic_filter.triggering_rule)) {
                if (existing.severity != diagnostic_filter.new_severity || should_conflict_on_full_duplicate.shouldConflict()) {
                    _.last_conflict = ConflictingDiagnosticRuleError.new(existing.span, span);
                    return error.ConflictingRule;
                }
                return;
            }
        }
        _.entries.append(allocator, DiagnosticFilterMapEntry{
            rule: diagnostic_filter.triggering_rule,
            severity: diagnostic_filter.new_severity,
            span: span,
        }) catch return error.OutOfMemory;
    }

    /// Returns true if no rules have been recorded.
    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Returns the number of recorded diagnostic filter rules.
    fn len(): usize {
        return _.entries.items.len;
    }

    /// Looks up the severity and span for a specific triggering rule.
    fn get(rule: FilterableTriggeringRule): DiagnosticFilterMapEntry? {
        for (entry of _.entries.items) {
            if (triggeringRulesEqual(entry.rule, rule)) {
                return entry;
            }
        }
        return null;
    }

    /// Looks up the severity for a standard rule, if present in this map.
    fn getStandard(rule: StandardFilterableTriggeringRule): Severity? {
        if (entry := _.get(.Standard(rule))) {
            return entry.severity;
        }
        return null;
    }

    /// Collects all spans of contained rules into `out`.
    fn collectSpans(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Span)): void! {
        for (entry of _.entries.items) {
            try out.append(allocator, entry.span);
        }
    }

    /// Appends all entries in this map onto a parent-linked chain in `arena`,
    /// returning the new leaf handle (or `parent` unchanged if this map is empty).
    fn appendToArena(
        allocator: std.mem.Allocator,
        arena: *Arena(DiagnosticFilterNode),
        parent: Handle(DiagnosticFilterNode)?,
    ): (Handle(DiagnosticFilterNode)?)! {
        let current = parent;
        for (entry of _.entries.items) {
            const node = DiagnosticFilterNode{
                inner: DiagnosticFilter{
                    new_severity: entry.severity,
                    triggering_rule: entry.rule,
                },
                parent: current,
            };
            current = try arena.append(allocator, node, entry.span);
        }
        return current;
    }
}

/// Finds the most specific filter rule applicable to `triggering_rule` from the chain of
/// diagnostic filter rules in `arena`, starting at `node`, and returns its severity.
/// If none is found, returns `standardRuleDefaultSeverity(triggering_rule)`.
/// Mirrors `DiagnosticFilterNode::search`.
pub fn searchDiagnosticFilter(
    node: Handle(DiagnosticFilterNode)?,
    arena: *const Arena(DiagnosticFilterNode),
    triggering_rule: StandardFilterableTriggeringRule,
): Severity {
    let next = node;
    let depth: usize = 0;
    const max_depth = arena.len() + 1;
    while (handle := next) {
        if (depth >= max_depth) {
            break;
        }
        if (handle.index() >= arena.len()) {
            break;
        }
        const filter_node = arena.get(handle);
        switch (filter_node.inner.triggering_rule) {
            .Standard(rule) => {
                if (rule == triggering_rule) {
                    return filter_node.inner.new_severity;
                }
            },
            else => {},
        }
        next = filter_node.parent;
        depth += 1;
    }
    return standardRuleDefaultSeverity(triggering_rule);
}

/// Searches for a user-defined or unknown diagnostic filter rule in the parent chain.
pub fn searchAnyDiagnosticFilter(
    node: Handle(DiagnosticFilterNode)?,
    arena: *const Arena(DiagnosticFilterNode),
    target_rule: FilterableTriggeringRule,
): Severity? {
    let next = node;
    let depth: usize = 0;
    const max_depth = arena.len() + 1;
    while (handle := next) {
        if (depth >= max_depth) {
            break;
        }
        if (handle.index() >= arena.len()) {
            break;
        }
        const filter_node = arena.get(handle);
        if (triggeringRulesEqual(filter_node.inner.triggering_rule, target_rule)) {
            return filter_node.inner.new_severity;
        }
        next = filter_node.parent;
        depth += 1;
    }
    return null;
}

/// Convenience wrapper for querying diagnostic filter chains on a `Module`.
pub struct DiagnosticFilterTree {
    arena: *const Arena(DiagnosticFilterNode),
    leaf: Handle(DiagnosticFilterNode)?,

    static fn fromModule(module: *const Module): DiagnosticFilterTree {
        return DiagnosticFilterTree{
            arena: &module.diagnostic_filters,
            leaf: module.diagnostic_filter_leaf,
        };
    }

    static fn fromLeaf(
        arena: *const Arena(DiagnosticFilterNode),
        leaf: Handle(DiagnosticFilterNode)?,
    ): DiagnosticFilterTree {
        return DiagnosticFilterTree{
            arena: arena,
            leaf: leaf,
        };
    }

    fn severityFor(rule: StandardFilterableTriggeringRule): Severity {
        return searchDiagnosticFilter(_.leaf, _.arena, rule);
    }

    fn actionFor(rule: StandardFilterableTriggeringRule): DiagnosticAction {
        return evaluateDiagnosticSeverity(_.severityFor(rule));
    }

    fn isDerivativeUniformityError(): bool {
        return _.severityFor(.DerivativeUniformity) == .Error;
    }

    fn isDerivativeUniformityOff(): bool {
        return _.severityFor(.DerivativeUniformity) == .Off;
    }

    /// Returns the length of the chain from `leaf` to root, or null if a cycle is detected.
    fn chainLength(): usize? {
        let count: usize = 0;
        let next = _.leaf;
        const limit = _.arena.len();
        while (handle := next) {
            if (count > limit) {
                return null;
            }
            if (handle.index() >= limit) {
                return null;
            }
            next = _.arena.get(handle).parent;
            count += 1;
        }
        return count;
    }
}

// ============================================================================
// Part 2: Continue Forwarding for Switches in Loops (`back/continue_forward.rs`)
// ============================================================================

/// Summary of the control-flow construct surrounding a statement during backend emission.
/// Mirrors `naga::back::continue_forward::Nesting`.
pub enum ContinueNesting {
    /// Currently nested in a `Statement::Loop`. `Continue` applies directly to this loop.
    Loop,
    /// Currently nested in a `Statement::Switch` that must forward `Continue` to an enclosing loop.
    Switch: {
        variable: string,
        /// Set when at least one `Continue` statement was encountered inside this switch.
        continue_encountered: bool,
    },

    fn isLoop(): bool {
        return _ == .Loop;
    }

    fn isSwitch(): bool {
        return _ == .Switch;
    }
}

/// Micro-IR describing the forwarding code a backend should emit immediately after a `Switch`.
/// Mirrors `naga::back::continue_forward::ExitControlFlow`.
pub enum ExitControlFlow {
    /// No forwarding code needed.
    None,
    /// Emit `if (variable) { continue; }`.
    Continue: {
        variable: string,
    },
    /// Emit `if (variable) { break; }` to exit an enclosing `Switch`.
    Break: {
        variable: string,
    },

    fn isNone(): bool {
        return _ == .None;
    }

    fn variableName(): string? {
        return switch (_) {
            .None => null,
            .Continue { variable } => variable,
            .Break { variable } => variable,
        };
    }

    /// Formats C-family (HLSL/GLSL/MSL) forwarding statement into `buf`.
    fn formatCStatement(buf: []u8): string {
        return switch (_) {
            .None => "",
            .Continue { variable } => std.fmt.bufPrint(buf, "if ({s}) {{ continue; }}", [variable]) catch "",
            .Break { variable } => std.fmt.bufPrint(buf, "if ({s}) {{ break; }}", [variable]) catch "",
        };
    }
}

/// Error set for `ContinueForwardCtx` stack invariants.
pub err ContinueForwardErr {
    StackOutOfSync,
    OutOfMemory,
}

/// Tracks nesting of `Loop` and `Switch` statements to orchestrate forwarding of `Continue`
/// statements inside `Switch` bodies to the innermost enclosing `Loop`.
/// Mirrors `naga::back::continue_forward::ContinueCtx`.
pub struct ContinueForwardCtx {
    stack: std.ArrayListUnmanaged(ContinueNesting) = std.ArrayListUnmanaged(ContinueNesting).empty,
    /// Owned variable names allocated via `Namer` that must be freed on `deinit` / `clear`.
    owned_names: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    static fn init(): ContinueForwardCtx {
        return ContinueForwardCtx{
            stack: std.ArrayListUnmanaged(ContinueNesting).empty,
            owned_names: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (name of _.owned_names.items) {
            unsafe { allocator.free(name); }
        }
        _.owned_names.deinit(allocator);
        _.stack.deinit(allocator);
    }

    /// Resets internal state for reuse between writing sessions.
    fn clear(*_, allocator: std.mem.Allocator) {
        for (name of _.owned_names.items) {
            unsafe { allocator.free(name); }
        }
        _.owned_names.clearRetainingCapacity();
        _.stack.clearRetainingCapacity();
    }

    /// Returns current nesting depth.
    fn depth(): usize {
        return _.stack.items.len;
    }

    /// Returns true if currently inside at least one loop.
    fn inLoop(): bool {
        return _.stack.items.len > 0;
    }

    /// Returns true if the innermost tracked construct is a forwarding switch.
    fn inForwardingSwitch(): bool {
        if (_.stack.items.len == 0) {
            return false;
        }
        return _.stack.items[_.stack.items.len - 1].isSwitch();
    }

    /// Records entering a `Statement::Loop`.
    fn enterLoop(*_, allocator: std.mem.Allocator): ContinueForwardErr!void {
        _.stack.append(allocator, .Loop) catch return error.OutOfMemory;
    }

    /// Records exiting a `Statement::Loop`.
    fn exitLoop(*_): ContinueForwardErr!void {
        if (top := _.stack.pop()) {
            if (!top.isLoop()) {
                return error.StackOutOfSync;
            }
            return;
        }
        return error.StackOutOfSync;
    }

    /// Records entering a `Statement::Switch`.
    /// Returns `Some(variable)` if this switch is immediately inside a `Loop` and the caller
    /// must declare a `bool variable = false;` local ahead of the switch.
    /// Returns `null` if not in a loop or if an outer switch already declared the variable.
    fn enterSwitch(*_, allocator: std.mem.Allocator, namer: *Namer): ContinueForwardErr!(string?) {
        if (_.stack.items.len == 0) {
            return null;
        }
        const top = _.stack.items[_.stack.items.len - 1];
        let result: string? = null;
        switch (top) {
            .Loop => {
                const fresh = namer.call(allocator, "should_continue") catch return error.OutOfMemory;
                _.owned_names.append(allocator, fresh) catch {
                    unsafe { allocator.free(fresh); }
                    return error.OutOfMemory;
                };
                _.stack.append(allocator, .Switch {
                    variable: fresh,
                    continue_encountered: false,
                }) catch return error.OutOfMemory;
                result = fresh;
            },
            .Switch { variable } => {
                _.stack.append(allocator, .Switch {
                    variable: variable,
                    continue_encountered: false,
                }) catch return error.OutOfMemory;
                result = null;
            },
        }
        return result;
    }

    /// Records exiting a `Statement::Switch` and returns the `ExitControlFlow` action
    /// that must be emitted immediately after the switch.
    fn exitSwitch(*_): ContinueForwardErr!ExitControlFlow {
        if (_.stack.items.len == 0) {
            return .None;
        }
        const popped = _.stack.pop() ?? return .None;
        let result: ExitControlFlow = .None;
        let bad_state = false;
        switch (popped) {
            .Loop => {
                bad_state = true;
            },
            .Switch { variable, continue_encountered } => {
                if (!continue_encountered) {
                    result = .None;
                } else if (_.stack.items.len > 0) {
                    const parent_ptr = &_.stack.items[_.stack.items.len - 1];
                    switch (parent_ptr.*) {
                        .Switch => |*outer| {
                            outer.continue_encountered = true;
                            result = .Break { variable: variable };
                        },
                        .Loop => {
                            result = .Continue { variable: variable };
                        },
                    }
                } else {
                    result = .Continue { variable: variable };
                }
            },
        }
        if (bad_state) {
            return error.StackOutOfSync;
        }
        return result;
    }

    /// Determines what to emit for a `Statement::Continue`.
    /// Returns `null` if an ordinary `continue;` can be emitted.
    /// Returns `Some(variable)` if the continue must be rendered as `variable = true; break;`.
    fn continueEncountered(*_): string? {
        if (_.stack.items.len == 0) {
            return null;
        }
        const top_ptr = &_.stack.items[_.stack.items.len - 1];
        switch (top_ptr.*) {
            .Switch => |*sw| {
                sw.continue_encountered = true;
                return sw.variable;
            },
            .Loop => return null,
        }
    }
}

/// Formats a C-family declaration for a continue-forwarding boolean variable.
pub fn formatContinueFlagDecl(buf: []u8, variable: string): string {
    return std.fmt.bufPrint(buf, "bool {s} = false;", [variable]) catch "";
}

/// Formats a C-family forwarded continue (`variable = true; break;`).
pub fn formatForwardedContinue(buf: []u8, variable: string): string {
    return std.fmt.bufPrint(buf, "{s} = true; break;", [variable]) catch "";
}

// ============================================================================
// Part 3: Pipeline Constants Processing (`back/pipeline_constants.rs`)
// ============================================================================

/// Detailed error payload for pipeline-overridable constant specialization.
/// Mirrors `naga::back::pipeline_constants::PipelineConstantError`.
pub enum PipelineConstantError {
    /// Missing value for a pipeline-overridable constant without an initializer.
    MissingValue: string,
    /// Provided pipeline constant key does not match any override in the shader.
    NotFound: string,
    /// Source `f64` value must be finite (NaN and +/-Inf are not allowed for numeric destinations).
    SrcNeedsToBeFinite,
    /// Source `f64` value does not fit in the destination scalar range.
    DstRangeTooSmall,
    /// Error encountered during constant evaluation of expressions depending on overrides.
    ConstantEvaluatorError: ConstantEvaluatorError,
    /// Error encountered when re-validating the specialized module.
    ValidationError: ValidationError,
    /// Workgroup size override evaluated to zero or a negative/non-representable value.
    NegativeWorkgroupSize,
    /// Mesh shader `max_vertices` or `max_primitives` override evaluated to a negative/invalid value.
    NegativeMeshOutputMax,
    /// Override type was not a valid concrete scalar type.
    InvalidOverrideType: Handle(Override),

    fn message(buf: []u8): string {
        return switch (_) {
            .MissingValue(k) => std.fmt.bufPrint(
                buf,
                "Missing value for pipeline-overridable constant with identifier string: '{s}'",
                [k],
            ) catch "Missing value for pipeline-overridable constant",
            .NotFound(k) => std.fmt.bufPrint(
                buf,
                "pipeline-overridable constant '{s}' not found in the shader",
                [k],
            ) catch "pipeline-overridable constant not found in the shader",
            .SrcNeedsToBeFinite => "Source f64 value needs to be finite (NaNs and Infinities are not allowed) for number destinations",
            .DstRangeTooSmall => "Source f64 value doesn't fit in destination",
            .ConstantEvaluatorError => "Constant evaluation error while resolving pipeline constants",
            .ValidationError => "Validation error after resolving pipeline constants",
            .NegativeWorkgroupSize => "workgroup_size override isn't strictly positive",
            .NegativeMeshOutputMax => "max vertices or max primitives is negative",
            .InvalidOverrideType => "Override does not have a valid scalar type",
        };
    }
}

/// Error set for pipeline constant processing operations.
pub err PipelineConstError {
    MissingValue,
    NotFound,
    SrcNeedsToBeFinite,
    DstRangeTooSmall,
    ConstantEvaluationFailed,
    ValidationFailed,
    NegativeWorkgroupSize,
    NegativeMeshOutputMax,
    InvalidOverrideType,
    OutOfMemory,
}

/// Target entry point filter passed to `processOverridesFull`.
pub struct EntryPointTarget {
    stage: ShaderStage,
    name: string,

    static fn new(stage: ShaderStage, name: string): EntryPointTarget {
        return EntryPointTarget{ stage: stage, name: name };
    }

    fn matches(ep: *const EntryPoint): bool {
        return ep.stage == _.stage && std.mem.eql(u8, ep.name, _.name);
    }
}

/// Converts a pipeline-overridable `f64` value into a `Literal` of the given `Scalar` type
/// following WebIDL conversion rules.
/// Mirrors `naga::back::pipeline_constants::map_value_to_literal`.
pub fn mapValueToLiteral(value: f64, scalar: Scalar): PipelineConstError!Literal {
    switch (scalar.kind) {
        .Bool => {
            // https://webidl.spec.whatwg.org/#js-boolean
            // Note: in IEEE-754, 0.0 == -0.0 and NaN != NaN.
            const b = value != 0.0 && !std.math.isNan(value);
            return .Bool(b);
        },
        .Sint => {
            if (!std.math.isFinite(value)) {
                return error.SrcNeedsToBeFinite;
            }
            const trunc_val = @trunc(value);
            switch (scalar.width) {
                2 => {
                    const min_f: f64 = -32768.0;
                    const max_f: f64 = 32767.0;
                    if (trunc_val < min_f || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const iv: i32 = @intFromFloat(trunc_val);
                    return .I32(iv);
                },
                4 => {
                    const min_f: f64 = -2147483648.0;
                    const max_f: f64 = 2147483647.0;
                    if (trunc_val < min_f || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const iv: i32 = @intFromFloat(trunc_val);
                    return .I32(iv);
                },
                8 => {
                    const min_f: f64 = -9223372036854775808.0;
                    const max_f: f64 = 9223372036854774784.0;
                    if (trunc_val < min_f || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const iv: i64 = @intFromFloat(trunc_val);
                    return .I64(iv);
                },
                else => return error.InvalidOverrideType,
            }
        },
        .Uint => {
            if (!std.math.isFinite(value)) {
                return error.SrcNeedsToBeFinite;
            }
            const trunc_val = @trunc(value);
            switch (scalar.width) {
                2 => {
                    const max_f: f64 = 65535.0;
                    if (trunc_val < 0.0 || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const uv: u32 = @intFromFloat(trunc_val);
                    return .U32(uv);
                },
                4 => {
                    const max_f: f64 = 4294967295.0;
                    if (trunc_val < 0.0 || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const uv: u32 = @intFromFloat(trunc_val);
                    return .U32(uv);
                },
                8 => {
                    const max_f: f64 = 18446744073709549568.0;
                    if (trunc_val < 0.0 || trunc_val > max_f) {
                        return error.DstRangeTooSmall;
                    }
                    const uv: u64 = @intFromFloat(trunc_val);
                    return .U64(uv);
                },
                else => return error.InvalidOverrideType,
            }
        },
        .Float => {
            if (!std.math.isFinite(value)) {
                return error.SrcNeedsToBeFinite;
            }
            switch (scalar.width) {
                2 => {
                    const f16_val: f16 = @floatCast(value);
                    if (!std.math.isFinite(f16_val)) {
                        return error.DstRangeTooSmall;
                    }
                    return .F16(f16_val);
                },
                4 => {
                    const f32_val = f32(value);
                    if (!std.math.isFinite(f32_val)) {
                        return error.DstRangeTooSmall;
                    }
                    return .F32(f32_val);
                },
                8 => {
                    return .F64(value);
                },
                else => return error.InvalidOverrideType,
            }
        },
        .AbstractInt | .AbstractFloat => return error.InvalidOverrideType,
    }
}

/// Checks whether an expression must be pre-emitted and therefore must NOT be covered
/// by a `Statement::Emit` range.
/// Mirrors `Expression::needs_pre_emit`.
pub fn expressionNeedsPreEmit(expr: Expression): bool {
    return switch (expr) {
        .Literal | .Constant | .Override | .ZeroValue | .FunctionArgument | .GlobalVariable | .LocalVariable => true,
        else => false,
    };
}

/// Parses a decimal override `@id` (`u16`) from a pipeline constant key string.
pub fn parseOverrideIdKey(key: string): u16? {
    if (key.len == 0) {
        return null;
    }
    return std.fmt.parseInt(u16, key, 10) catch null;
}

/// Checks whether a pipeline constant key matches an `Override` (by `@id` if present, else by `name`).
pub fn overrideMatchesKey(ov: Override, key: string): bool {
    if (ov_id := ov.id) {
        if (parsed_id := parseOverrideIdKey(key)) {
            return ov_id == parsed_id;
        }
        return false;
    }
    if (ov_name := ov.name) {
        return std.mem.eql(u8, ov_name, key);
    }
    return false;
}

/// Extracts a non-negative `u32` integer value from an already-evaluated global expression.
pub fn extractConstU32(module: *const Module, expr_h: Handle(Expression)): u32? {
    if (expr_h.index() >= module.global_expressions.len()) {
        return null;
    }
    switch (module.global_expressions.get(expr_h)) {
        .Literal(lit) => {
            return switch (lit) {
                .U32(v) => v,
                .I32(v) => if (v >= 0) u32(v) else null,
                .U64(v) => if (v <= 4294967295) u32(v) else null,
                .I64(v) => if (v >= 0 && v <= 4294967295) u32(v) else null,
                .AbstractInt(v) => if (v >= 0 && v <= 4294967295) u32(v) else null,
                else => null,
            };
        },
        .Constant(ch) => {
            if (ch.index() >= module.constants.len()) {
                return null;
            }
            const c = module.constants.get(ch);
            return extractConstU32(module, c.init);
        },
        .ZeroValue(ty_h) => {
            if (ty_h.index() >= module.types.len()) {
                return null;
            }
            if (sc := module.types.get(ty_h).inner.scalar()) {
                if (sc.isInt()) {
                    return 0;
                }
            }
            return null;
        },
        else => return null,
    }
}

/// Helper to remap a single expression handle through `new_pos`.
fn remapExprHandle(new_pos: *const HandleVec(Expression, Handle(Expression)), h: *Handle(Expression)) {
    if (mapped := new_pos.get(h.*)) {
        h.* = mapped;
    }
}

const OptExprHandle = Handle(Expression)?;

/// Helper to remap an optional expression handle through `new_pos`.
fn remapOptExprHandle(new_pos: *const HandleVec(Expression, Handle(Expression)), opt_h: *OptExprHandle) {
    if (h := opt_h.*) {
        if (mapped := new_pos.get(h)) {
            opt_h.* = mapped;
        }
    }
}

/// Replaces every expression handle inside `expr` with its counterpart in `new_pos`.
/// Mirrors `naga::back::pipeline_constants::adjust_expr`.
pub fn adjustExpr(
    allocator: std.mem.Allocator,
    new_pos: *const HandleVec(Expression, Handle(Expression)),
    expr: *Expression,
): void! {
    switch (expr.*) {
        .Compose => |*c| {
            if (c.components.len > 0) {
                let updated = try unsafe { allocator.alloc(Handle(Expression), c.components.len) };
                let i: usize = 0;
                while (i < c.components.len) {
                    let h = c.components[i];
                    remapExprHandle(new_pos, &h);
                    updated[i] = h;
                    i += 1;
                }
                c.components = updated;
            }
        },
        .Access => |*a| {
            remapExprHandle(new_pos, &a.base);
            remapExprHandle(new_pos, &a.index);
        },
        .AccessIndex => |*ai| {
            remapExprHandle(new_pos, &ai.base);
        },
        .Splat => |*sp| {
            remapExprHandle(new_pos, &sp.value);
        },
        .Swizzle => |*sw| {
            remapExprHandle(new_pos, &sw.vector);
        },
        .Load => |*ld| {
            remapExprHandle(new_pos, &ld.pointer);
        },
        .ImageSample => |*is| {
            remapExprHandle(new_pos, &is.image);
            remapExprHandle(new_pos, &is.sampler);
            remapExprHandle(new_pos, &is.coordinate);
            remapOptExprHandle(new_pos, &is.array_index);
            remapOptExprHandle(new_pos, &is.offset);
            switch (is.level) {
                .Exact => |*lvl| remapExprHandle(new_pos, lvl),
                .Bias => |*lvl| remapExprHandle(new_pos, lvl),
                .Gradient => |*grad| {
                    remapExprHandle(new_pos, &grad.x);
                    remapExprHandle(new_pos, &grad.y);
                },
                else => {},
            }
            remapOptExprHandle(new_pos, &is.depth_ref);
        },
        .ImageLoad => |*il| {
            remapExprHandle(new_pos, &il.image);
            remapExprHandle(new_pos, &il.coordinate);
            remapOptExprHandle(new_pos, &il.array_index);
            remapOptExprHandle(new_pos, &il.sample);
            remapOptExprHandle(new_pos, &il.level);
        },
        .ImageQuery => |*iq| {
            remapExprHandle(new_pos, &iq.image);
            switch (iq.query) {
                .Size => |*sz| remapOptExprHandle(new_pos, &sz.level),
                else => {},
            }
        },
        .Unary => |*u| {
            remapExprHandle(new_pos, &u.expr);
        },
        .Binary => |*b| {
            remapExprHandle(new_pos, &b.left);
            remapExprHandle(new_pos, &b.right);
        },
        .Select => |*sel| {
            remapExprHandle(new_pos, &sel.condition);
            remapExprHandle(new_pos, &sel.accept);
            remapExprHandle(new_pos, &sel.reject);
        },
        .Derivative => |*d| {
            remapExprHandle(new_pos, &d.expr);
        },
        .Relational => |*r| {
            remapExprHandle(new_pos, &r.argument);
        },
        .Math => |*m| {
            remapExprHandle(new_pos, &m.arg);
            remapOptExprHandle(new_pos, &m.arg1);
            remapOptExprHandle(new_pos, &m.arg2);
            remapOptExprHandle(new_pos, &m.arg3);
        },
        .As => |*a| {
            remapExprHandle(new_pos, &a.expr);
        },
        .Bitcast => |*bc| {
            remapExprHandle(new_pos, &bc.expr);
        },
        .ArrayLength => |*al| {
            remapExprHandle(new_pos, al);
        },
        .RayQueryGetIntersection => |*rq| {
            remapExprHandle(new_pos, &rq.query);
        },
        .RayQueryVertexPositions => |*rq| {
            remapExprHandle(new_pos, &rq.query);
        },
        .HitObjectQuery => |*hq| {
            remapExprHandle(new_pos, &hq.hit_object);
        },
        .CooperativeLoad => |*cl| {
            remapExprHandle(new_pos, &cl.data.pointer);
            remapExprHandle(new_pos, &cl.data.stride);
        },
        .CooperativeMultiplyAdd => |*cm| {
            remapExprHandle(new_pos, &cm.a);
            remapExprHandle(new_pos, &cm.b);
            remapExprHandle(new_pos, &cm.c);
        },
        .Literal | .FunctionArgument | .GlobalVariable | .LocalVariable | .CallResult | .RayQueryProceedResult | .Constant | .Override | .ZeroValue | .AtomicResult | .WorkGroupUniformLoadResult | .SubgroupBallotResult | .SubgroupOperationResult => {},
    }
}

/// Replaces every expression handle inside an optional `ReorderHint` using `new_pos`.
const OptReorderHint = ReorderHint?;

pub fn adjustReorderHint(
    new_pos: *const HandleVec(Expression, Handle(Expression)),
    hint_opt: *OptReorderHint,
) {
    if (hint_opt.* != null) {
        let rh = hint_opt.*.?;
        remapExprHandle(new_pos, &rh.hint);
        remapExprHandle(new_pos, &rh.bits);
        hint_opt.* = rh;
    }
}

/// Replaces every expression handle inside `block` with its counterpart in `new_pos`.
/// Mirrors `naga::back::pipeline_constants::adjust_block`.
pub fn adjustBlock(
    new_pos: *const HandleVec(Expression, Handle(Expression)),
    block: *Block,
) {
    for (*stmt of block.body.items) {
        adjustStmt(new_pos, stmt);
    }
}

/// Replaces every expression handle inside `stmt` with its counterpart in `new_pos`.
/// Mirrors `naga::back::pipeline_constants::adjust_stmt`.
pub fn adjustStmt(
    new_pos: *const HandleVec(Expression, Handle(Expression)),
    stmt: *Statement,
) {
    switch (stmt.*) {
        .Emit => |*range| {
            if (bounds := range.firstAndLast()) {
                let first = bounds[0];
                let last = bounds[1];
                remapExprHandle(new_pos, &first);
                remapExprHandle(new_pos, &last);
                range.* = Range(Expression).newFromBounds(first, last);
            }
        },
        .Block => |*sub| {
            adjustBlock(new_pos, sub);
        },
        .If => |*i| {
            remapExprHandle(new_pos, &i.condition);
            adjustBlock(new_pos, &i.accept);
            adjustBlock(new_pos, &i.reject);
        },
        .Switch => |*sw| {
            remapExprHandle(new_pos, &sw.selector);
            for (*c of sw.cases.items) {
                adjustBlock(new_pos, &c.body);
            }
        },
        .Loop => |*lp| {
            adjustBlock(new_pos, &lp.body);
            adjustBlock(new_pos, &lp.continuing);
            remapOptExprHandle(new_pos, &lp.break_if);
        },
        .Return => |*ret| {
            remapOptExprHandle(new_pos, &ret.value);
        },
        .Store => |*st| {
            remapExprHandle(new_pos, &st.pointer);
            remapExprHandle(new_pos, &st.value);
        },
        .ImageStore => |*ist| {
            remapExprHandle(new_pos, &ist.image);
            remapExprHandle(new_pos, &ist.coordinate);
            remapOptExprHandle(new_pos, &ist.array_index);
            remapExprHandle(new_pos, &ist.value);
        },
        .Atomic => |*at| {
            remapExprHandle(new_pos, &at.pointer);
            remapExprHandle(new_pos, &at.value);
            remapOptExprHandle(new_pos, &at.result);
            switch (at.fun) {
                .Exchange => |*ex| remapOptExprHandle(new_pos, &ex.compare),
                else => {},
            }
        },
        .ImageAtomic => |*iat| {
            remapExprHandle(new_pos, &iat.image);
            remapExprHandle(new_pos, &iat.coordinate);
            remapOptExprHandle(new_pos, &iat.array_index);
            remapExprHandle(new_pos, &iat.value);
        },
        .WorkGroupUniformLoad => |*wg| {
            remapExprHandle(new_pos, &wg.pointer);
            remapExprHandle(new_pos, &wg.result);
        },
        .SubgroupBallot => |*sb| {
            remapOptExprHandle(new_pos, &sb.predicate);
            remapExprHandle(new_pos, &sb.result);
        },
        .SubgroupCollectiveOperation => |*sc| {
            remapExprHandle(new_pos, &sc.argument);
            remapExprHandle(new_pos, &sc.result);
        },
        .SubgroupGather => |*sg| {
            switch (sg.mode) {
                .Broadcast => |*idx| remapExprHandle(new_pos, idx),
                .Shuffle => |*idx| remapExprHandle(new_pos, idx),
                .ShuffleDown => |*idx| remapExprHandle(new_pos, idx),
                .ShuffleUp => |*idx| remapExprHandle(new_pos, idx),
                .ShuffleXor => |*idx| remapExprHandle(new_pos, idx),
                .QuadBroadcast => |*idx| remapExprHandle(new_pos, idx),
                .BroadcastFirst | .QuadSwap => {},
            }
            remapExprHandle(new_pos, &sg.argument);
            remapExprHandle(new_pos, &sg.result);
        },
        .SubgroupBallotFindBit => |*sbf| {
            remapExprHandle(new_pos, &sbf.argument);
            remapExprHandle(new_pos, &sbf.result);
        },
        .Call => |*call| {
            for (*arg of call.arguments.items) {
                remapExprHandle(new_pos, arg);
            }
            remapOptExprHandle(new_pos, &call.result);
        },
        .RayQuery => |*rq| {
            remapExprHandle(new_pos, &rq.query);
            switch (rq.fun) {
                .Initialize => |*init_fn| {
                    remapExprHandle(new_pos, &init_fn.acceleration_structure);
                    remapExprHandle(new_pos, &init_fn.descriptor);
                },
                .Proceed => |*proc_fn| {
                    remapExprHandle(new_pos, &proc_fn.result);
                },
                .GenerateIntersection => |*gi| {
                    remapExprHandle(new_pos, &gi.hit_t);
                },
                .ConfirmIntersection | .Terminate | .Begin => {},
            }
        },
        .HitObject => |*ho| {
            remapExprHandle(new_pos, &ho.hit_object);
            switch (ho.fun) {
                .TraceRay => |*tr| {
                    remapExprHandle(new_pos, &tr.acceleration_structure);
                    remapExprHandle(new_pos, &tr.descriptor);
                    remapExprHandle(new_pos, &tr.payload);
                },
                .RecordMiss => |*rm| {
                    remapExprHandle(new_pos, &rm.descriptor);
                },
                .RecordFromQuery => |*rfq| {
                    remapExprHandle(new_pos, &rfq.query);
                },
                .ExecuteShader => |*es| {
                    remapExprHandle(new_pos, &es.payload);
                },
                .Reorder => |*ro| {
                    adjustReorderHint(new_pos, &ro.hint);
                },
                .RecordEmpty => {},
            }
        },
        .CooperativeStore => |*cs| {
            remapExprHandle(new_pos, &cs.target);
            remapExprHandle(new_pos, &cs.data.pointer);
            remapExprHandle(new_pos, &cs.data.stride);
        },
        .RayPipelineFunction => |*rpf| {
            switch (rpf.*) {
                .ReorderThread => |*rt| {
                    remapExprHandle(new_pos, &rt.hint);
                    remapExprHandle(new_pos, &rt.bits);
                },
                .TraceRay => |*tr| {
                    remapExprHandle(new_pos, &tr.acceleration_structure);
                    remapExprHandle(new_pos, &tr.descriptor);
                    remapExprHandle(new_pos, &tr.payload);
                },
            }
        },
        .DebugPrintf => |*dp| {
            for (*arg of dp.arguments.items) {
                remapExprHandle(new_pos, arg);
            }
        },
        .Break | .Continue | .Kill | .ControlBarrier | .MemoryBarrier => {},
    }
}

/// Adjusts `Statement::Emit` ranges in `block` to skip expressions for which
/// `expressionNeedsPreEmit` returns true.
/// Mirrors `naga::back::pipeline_constants::filter_emits_in_block`.
pub fn filterEmitsInBlock(
    allocator: std.mem.Allocator,
    block: *Block,
    expressions: *const Arena(Expression),
): void! {
    let original = block.*;
    block.* = Block.init();

    let idx: usize = 0;
    while (idx < original.body.items.len) {
        const stmt = original.body.items[idx];
        const span = if (idx < original.span_info.items.len) original.span_info.items[idx] else Span.UNDEFINED;
        switch (stmt) {
            .Emit(range) => {
                let has_run = false;
                let run_first = Handle(Expression).fromU32(0);
                let run_last = Handle(Expression).fromU32(0);
                let it = range.iter();
                while (expr_h := it.next()) {
                    const pre_emit = if (expr_h.index() < expressions.len())
                        expressionNeedsPreEmit(expressions.get(expr_h))
                    else
                        false;
                    if (pre_emit) {
                        if (has_run) {
                            try block.push(
                                allocator,
                                .Emit(Range(Expression).newFromBounds(run_first, run_last)),
                                span,
                            );
                            has_run = false;
                        }
                    } else if (has_run) {
                        run_last = expr_h;
                    } else {
                        run_first = expr_h;
                        run_last = expr_h;
                        has_run = true;
                    }
                }
                if (has_run) {
                    try block.push(
                        allocator,
                        .Emit(Range(Expression).newFromBounds(run_first, run_last)),
                        span,
                    );
                }
            },
            .Block(sub_val) => {
                let child = sub_val;
                try filterEmitsInBlock(allocator, &child, expressions);
                try block.push(allocator, .Block(child), span);
            },
            .If { condition, accept: accept_val, reject: reject_val } => {
                let accept = accept_val;
                let reject = reject_val;
                try filterEmitsInBlock(allocator, &accept, expressions);
                try filterEmitsInBlock(allocator, &reject, expressions);
                try block.push(allocator, .If {
                    condition: condition,
                    accept: accept,
                    reject: reject,
                }, span);
            },
            .Switch { selector, cases: cases_val } => {
                let cases = cases_val;
                for (*c of cases.items) {
                    try filterEmitsInBlock(allocator, &c.body, expressions);
                }
                try block.push(allocator, .Switch {
                    selector: selector,
                    cases: cases,
                }, span);
            },
            .Loop { body: body_val, continuing: cont_val, break_if } => {
                let body = body_val;
                let continuing = cont_val;
                try filterEmitsInBlock(allocator, &body, expressions);
                try filterEmitsInBlock(allocator, &continuing, expressions);
                try block.push(allocator, .Loop {
                    body: body,
                    continuing: continuing,
                    break_if: break_if,
                }, span);
            },
            else => {
                try block.push(allocator, stmt, span);
            },
        }
        idx += 1;
    }

    original.body.deinit(allocator);
    original.span_info.deinit(allocator);
}

/// Evaluates a single global expression into `module.global_expressions` using `ConstantEvaluator`.
fn evalAndAppendGlobalExpr(
    allocator: std.mem.Allocator,
    module: *Module,
    kind_tracker: *ExpressionKindTracker,
    layouter: *Layouter,
    expr: Expression,
    span: Span,
): PipelineConstError!Handle(Expression) {
    let evaluator = ConstantEvaluator.forModule(module, kind_tracker, layouter);
    const h = evaluator.tryEvalAndAppend(allocator, expr, span) catch {
        return error.ConstantEvaluationFailed;
    };
    return h;
}

/// Stateful processor that specializes pipeline-overridable constants on a `Module`.
/// Mirrors the orchestration in `naga::back::pipeline_constants`.
pub struct PipelineConstantProcessor {
    capabilities: Capabilities,
    validation_flags: ValidationFlags,
    last_error: PipelineConstantError? = null,
    /// Number of overrides resolved during the last run.
    overrides_resolved: usize = 0,
    /// Number of functions rewritten during the last run.
    functions_processed: usize = 0,
    /// Number of entry points retained after filtering.
    entry_points_retained: usize = 0,

    static fn init(flags: ValidationFlags, capabilities: Capabilities): PipelineConstantProcessor {
        return PipelineConstantProcessor{
            capabilities: capabilities,
            validation_flags: flags,
            last_error: null,
            overrides_resolved: 0,
            functions_processed: 0,
            entry_points_retained: 0,
        };
    }

    static fn initAll(): PipelineConstantProcessor {
        return PipelineConstantProcessor.init(ValidationFlags.all(), Capabilities.all());
    }

    /// Verifies that every key in `pipeline_constants` corresponds to a distinct override in `module`.
    fn validateConstantKeys(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        pipeline_constants: *const PipelineConstants,
    ): PipelineConstError!void {
        let remaining = std.ArrayListUnmanaged(Handle(Override)).empty;
        defer remaining.deinit(allocator);

        let oi: usize = 0;
        while (oi < module.overrides.len()) {
            remaining.append(allocator, Handle(Override).fromUsize(oi)) catch return error.OutOfMemory;
            oi += 1;
        }

        for (entry of pipeline_constants.entries.items) {
            let found_idx: usize? = null;
            let ri: usize = 0;
            while (ri < remaining.items.len) {
                const ov = module.overrides.get(remaining.items[ri]);
                if (overrideMatchesKey(ov, entry.key)) {
                    found_idx = ri;
                    break;
                }
                ri += 1;
            }
            if (idx := found_idx) {
                * = remaining.swapRemove(idx);
            } else {
                _.last_error = .NotFound(entry.key);
                return error.NotFound;
            }
        }
    }

    /// Retains only the entry point matching `target`, freeing discarded entry points.
    fn retainEntryPoint(
        *_,
        allocator: std.mem.Allocator,
        module: *Module,
        target: EntryPointTarget,
    ) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < module.entry_points.items.len) {
            const ep = &module.entry_points.items[read_idx];
            if (target.matches(ep)) {
                if (write_idx != read_idx) {
                    module.entry_points.items[write_idx] = module.entry_points.items[read_idx];
                }
                write_idx += 1;
            } else {
                ep.deinit(allocator);
            }
            read_idx += 1;
        }
        module.entry_points.items.len = write_idx;
        _.entry_points_retained = write_idx;
    }

    /// Replaces a single `Override` with a new `Constant` in `module.constants` and records
    /// its mapping in `override_map` and `adjusted_constant_initializers`.
    /// Mirrors `naga::back::pipeline_constants::process_override`.
    fn processOverride(
        *_,
        allocator: std.mem.Allocator,
        old_h: Handle(Override),
        ov: *Override,
        span: Span,
        pipeline_constants: *const PipelineConstants,
        module: *Module,
        override_map: *HandleVec(Override, Handle(Constant)),
        adjusted_global_expressions: *const HandleVec(Expression, Handle(Expression)),
        adjusted_constant_initializers: *HandleSet(Constant),
        kind_tracker: *ExpressionKindTracker,
    ): PipelineConstError!Handle(Constant) {
        let id_buf: [16]u8 = [0; 16];
        let key: string = "";
        if (id := ov.id) {
            key = std.fmt.bufPrint(&id_buf, "{d}", [id]) catch "";
        } else if (name := ov.name) {
            key = name;
        }

        let init_expr = Handle(Expression).fromU32(0);
        if (val := pipeline_constants.get(key)) {
            const ty_inner = module.types.get(ov.ty).inner;
            if (scalar := ty_inner.scalar()) {
                const lit = mapValueToLiteral(val, scalar) catch e => {
                    _.recordLiteralError(e, old_h);
                    return e;
                };
                const expr_h = module.global_expressions.append(
                    allocator,
                    .Literal(lit),
                    Span.UNDEFINED,
                ) catch return error.OutOfMemory;
                kind_tracker.insert(allocator, expr_h, .Const) catch return error.OutOfMemory;
                init_expr = expr_h;
            } else {
                _.last_error = .InvalidOverrideType(old_h);
                return error.InvalidOverrideType;
            }
        } else if (orig_init := ov.init) {
            if (mapped := adjusted_global_expressions.get(orig_init)) {
                init_expr = mapped;
            } else {
                init_expr = orig_init;
            }
        } else {
            _.last_error = .MissingValue(key);
            return error.MissingValue;
        }

        const constant = Constant{
            name: ov.name,
            ty: ov.ty,
            init: init_expr,
        };
        const ch = module.constants.append(allocator, constant, span) catch return error.OutOfMemory;
        override_map.insert(allocator, old_h, ch) catch return error.OutOfMemory;
        adjusted_constant_initializers.ensureCapacity(allocator, module.constants.len()) catch return error.OutOfMemory;
        * = adjusted_constant_initializers.insert(ch);
        ov.init = init_expr;
        _.overrides_resolved += 1;
        return ch;
    }

    fn recordLiteralError(*_, e: PipelineConstError, ov_h: Handle(Override)) {
        switch (e) {
            error.SrcNeedsToBeFinite => _.last_error = .SrcNeedsToBeFinite,
            error.DstRangeTooSmall => _.last_error = .DstRangeTooSmall,
            error.InvalidOverrideType => _.last_error = .InvalidOverrideType(ov_h),
            else => {},
        }
    }

    /// Rewrites all override expressions in `function` with their constant counterparts,
    /// evaluates newly constant expressions, adjusts all handle references, and filters emits.
    /// Mirrors `naga::back::pipeline_constants::process_function`.
    fn processFunction(
        *_,
        allocator: std.mem.Allocator,
        module: *Module,
        override_map: *const HandleVec(Override, Handle(Constant)),
        layouter: *Layouter,
        function: *Function,
    ): PipelineConstError!void {
        let adjusted_local_expressions = HandleVec(Expression, Handle(Expression)).init();
        defer adjusted_local_expressions.deinit(allocator);

        let local_kind_tracker = ExpressionKindTracker.init();
        defer local_kind_tracker.deinit(allocator);

        let old_expressions = function.expressions;
        function.expressions = Arena(Expression).init();
        defer old_expressions.deinit(allocator);

        let emitter = Emitter.init();
        let dummy_block = Block.init();
        defer dummy_block.deinit(allocator);

        let evaluator = ConstantEvaluator.forFunction(
            module,
            &function.expressions,
            &local_kind_tracker,
            layouter,
            &emitter,
            &dummy_block,
        );

        let idx: usize = 0;
        while (idx < old_expressions.len()) {
            const old_h = Handle(Expression).fromUsize(idx);
            let expr = old_expressions.get(old_h);
            const span = old_expressions.getSpan(old_h);
            switch (expr) {
                .Override(oh) => {
                    if (ch := override_map.get(oh)) {
                        expr = .Constant(ch);
                    }
                },
                else => {},
            }
            adjustExpr(allocator, &adjusted_local_expressions, &expr) catch return error.OutOfMemory;
            const new_h = evaluator.tryEvalAndAppend(allocator, expr, span) catch {
                if (ce := evaluator.last_error) {
                    _.last_error = .ConstantEvaluatorError(ce);
                }
                return error.ConstantEvaluationFailed;
            };
            adjusted_local_expressions.insert(allocator, old_h, new_h) catch return error.OutOfMemory;
            idx += 1;
        }

        adjustBlock(&adjusted_local_expressions, &function.body);
        filterEmitsInBlock(allocator, &function.body, &function.expressions) catch return error.OutOfMemory;

        // Update local variable initializers
        let lv_idx: usize = 0;
        while (lv_idx < function.local_variables.len()) {
            const lv_ptr = function.local_variables.getPtr(Handle(LocalVariable).fromUsize(lv_idx));
            remapOptExprHandle(&adjusted_local_expressions, &lv_ptr.init);
            lv_idx += 1;
        }

        // Rebuild named_expressions with remapped expression handles
        let old_named = function.named_expressions;
        function.named_expressions = NamedExpressions.init();
        defer old_named.deinit(allocator);
        for (entry of old_named.entries.items) {
            let mapped = entry.expr;
            remapExprHandle(&adjusted_local_expressions, &mapped);
            function.named_expressions.insert(allocator, mapped, entry.name) catch return error.OutOfMemory;
        }

        _.functions_processed += 1;
    }

    /// Evaluates workgroup_size overrides on an entry point into concrete positive `u32`s.
    /// Mirrors `naga::back::pipeline_constants::process_workgroup_size_override`.
    fn processWorkgroupSizeOverride(
        *_,
        module: *const Module,
        adjusted_global_expressions: *const HandleVec(Expression, Handle(Expression)),
        ep: *EntryPoint,
    ): PipelineConstError!void {
        if (wg_overrides := ep.workgroup_size_overrides) {
            let i: usize = 0;
            while (i < 3) {
                if (ov_h := wg_overrides[i]) {
                    const mapped_h = adjusted_global_expressions.get(ov_h) ?? ov_h;
                    if (val := extractConstU32(module, mapped_h)) {
                        if (val == 0) {
                            _.last_error = .NegativeWorkgroupSize;
                            return error.NegativeWorkgroupSize;
                        }
                        ep.workgroup_size[i] = val;
                    } else {
                        _.last_error = .NegativeWorkgroupSize;
                        return error.NegativeWorkgroupSize;
                    }
                }
                i += 1;
            }
            ep.workgroup_size_overrides = null;
        }
    }

    /// Evaluates mesh shader `max_vertices_override` and `max_primitives_override`.
    /// Mirrors `naga::back::pipeline_constants::process_mesh_shader_overrides`.
    fn processMeshShaderOverrides(
        *_,
        module: *const Module,
        adjusted_global_expressions: *const HandleVec(Expression, Handle(Expression)),
        ep: *EntryPoint,
    ): PipelineConstError!void {
        if (ep.mesh_info != null) {
            let mi = ep.mesh_info.?;
            if (mv_h := mi.max_vertices_override) {
                const mapped = adjusted_global_expressions.get(mv_h) ?? mv_h;
                if (val := extractConstU32(module, mapped)) {
                    mi.max_vertices = val;
                    mi.max_vertices_override = null;
                } else {
                    _.last_error = .NegativeMeshOutputMax;
                    return error.NegativeMeshOutputMax;
                }
            }
            if (mp_h := mi.max_primitives_override) {
                const mapped = adjusted_global_expressions.get(mp_h) ?? mp_h;
                if (val := extractConstU32(module, mapped)) {
                    mi.max_primitives = val;
                    mi.max_primitives_override = null;
                } else {
                    _.last_error = .NegativeMeshOutputMax;
                    return error.NegativeMeshOutputMax;
                }
            }
            ep.mesh_info = mi;
        }
    }

    /// Re-validates the specialized module and returns its fresh `ModuleInfo`.
    /// Mirrors `naga::back::pipeline_constants::revalidate`.
    fn revalidate(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
    ): PipelineConstError!ModuleInfo {
        let validator = Validator.init(_.validation_flags, _.capabilities);
        defer validator.deinit(allocator);
        return validator.validate(allocator, module) catch {
            if (ve := validator.last_error) {
                _.last_error = .ValidationError(ve);
            }
            return error.ValidationFailed;
        };
    }

    /// Compacts `module`, filters to `entry_point` (if specified), resolves all pipeline-overridable
    /// constants in tandem with global expressions, rewrites all functions and entry points,
    /// and re-validates the resulting module.
    /// Mirrors `naga::back::pipeline_constants::process_overrides`.
    fn process(
        *_,
        allocator: std.mem.Allocator,
        module: *Module,
        entry_point: EntryPointTarget?,
        pipeline_constants: *const PipelineConstants,
    ): PipelineConstError!ModuleInfo {
        _.last_error = null;
        _.overrides_resolved = 0;
        _.functions_processed = 0;

        // 1. Validate that all supplied pipeline constant keys exist in the module.
        try _.validateConstantKeys(allocator, module, pipeline_constants);

        // 2. Filter entry points if a specific entry point was requested.
        if (target := entry_point) {
            _.retainEntryPoint(allocator, module, target);
        } else {
            _.entry_points_retained = module.entry_points.items.len;
        }

        // 3. Compact the module to drop overrides not reachable from retained entry points.
        compact(allocator, module, .No) catch return error.OutOfMemory;

        // 4. If no overrides remain after compaction, simply re-validate and return.
        if (module.overrides.isEmpty()) {
            return try _.revalidate(allocator, module);
        }

        // 5. Prepare tandem DAG traversal state.
        let override_map = HandleVec(Override, Handle(Constant)).init();
        defer override_map.deinit(allocator);

        let adjusted_global_expressions = HandleVec(Expression, Handle(Expression)).init();
        defer adjusted_global_expressions.deinit(allocator);

        let adjusted_constant_initializers = HandleSet(Constant).forArena(
            allocator,
            &module.constants,
        ) catch return error.OutOfMemory;
        defer adjusted_constant_initializers.deinit(allocator);

        let global_kind_tracker = ExpressionKindTracker.init();
        defer global_kind_tracker.deinit(allocator);

        let layouter = Layouter.init();
        defer layouter.deinit(allocator);

        // Take ownership of original overrides and global expressions arenas.
        let old_overrides = module.overrides;
        module.overrides = Arena(Override).init();

        let old_global_expressions = module.global_expressions;
        module.global_expressions = Arena(Expression).init();
        defer old_global_expressions.deinit(allocator);

        let next_ov_idx: usize = 0;
        let ge_idx: usize = 0;

        // 6. Tandem pass over global expressions and overrides.
        while (ge_idx < old_global_expressions.len()) {
            const old_h = Handle(Expression).fromUsize(ge_idx);
            let expr = old_global_expressions.get(old_h);
            const span = old_global_expressions.getSpan(old_h);

            switch (expr) {
                .Override(ov_h) => {
                    let const_h = Handle(Constant).fromU32(0);
                    if (existing := override_map.get(ov_h)) {
                        const_h = existing;
                    } else {
                        while (next_ov_idx < old_overrides.len()) {
                            const cur_oh = Handle(Override).fromUsize(next_ov_idx);
                            const ov_ptr = old_overrides.getPtr(cur_oh);
                            const ov_span = old_overrides.getSpan(cur_oh);
                            next_ov_idx += 1;
                            const stop = cur_oh.eql(ov_h);
                            const_h = try _.processOverride(
                                allocator,
                                cur_oh,
                                ov_ptr,
                                ov_span,
                                pipeline_constants,
                                module,
                                &override_map,
                                &adjusted_global_expressions,
                                &adjusted_constant_initializers,
                                &global_kind_tracker,
                            );
                            if (stop) {
                                break;
                            }
                        }
                    }
                    expr = .Constant(const_h);
                },
                .Constant(c_h) => {
                    adjusted_constant_initializers.ensureCapacity(
                        allocator,
                        module.constants.len(),
                    ) catch return error.OutOfMemory;
                    if (adjusted_constant_initializers.insert(c_h)) {
                        const c_ptr = module.constants.getPtr(c_h);
                        remapExprHandle(&adjusted_global_expressions, &c_ptr.init);
                    }
                },
                else => {},
            }

            adjustExpr(allocator, &adjusted_global_expressions, &expr) catch return error.OutOfMemory;
            const new_h = try evalAndAppendGlobalExpr(
                allocator,
                module,
                &global_kind_tracker,
                &layouter,
                expr,
                span,
            );
            adjusted_global_expressions.insert(allocator, old_h, new_h) catch return error.OutOfMemory;
            ge_idx += 1;
        }

        // 7. Finish processing any remaining overrides not visited during the global expression pass.
        while (next_ov_idx < old_overrides.len()) {
            const cur_oh = Handle(Override).fromUsize(next_ov_idx);
            const ov_ptr = old_overrides.getPtr(cur_oh);
            const ov_span = old_overrides.getSpan(cur_oh);
            next_ov_idx += 1;
            if (ov_ptr.name != null || ov_ptr.id != null) {
                * = try _.processOverride(
                    allocator,
                    cur_oh,
                    ov_ptr,
                    ov_span,
                    pipeline_constants,
                    module,
                    &override_map,
                    &adjusted_global_expressions,
                    &adjusted_constant_initializers,
                    &global_kind_tracker,
                );
            } else {
                remapOptExprHandle(&adjusted_global_expressions, &ov_ptr.init);
            }
        }

        // 8. Fix up remaining constant initializers and global variable initializers.
        let ci: usize = 0;
        while (ci < module.constants.len()) {
            const ch = Handle(Constant).fromUsize(ci);
            if (!adjusted_constant_initializers.contains(ch)) {
                const c_ptr = module.constants.getPtr(ch);
                remapExprHandle(&adjusted_global_expressions, &c_ptr.init);
            }
            ci += 1;
        }

        let gi: usize = 0;
        while (gi < module.global_variables.len()) {
            const gv_ptr = module.global_variables.getPtr(Handle(GlobalVariable).fromUsize(gi));
            remapOptExprHandle(&adjusted_global_expressions, &gv_ptr.init);
            gi += 1;
        }

        // 9. Rewrite all functions in the module.
        let old_functions = module.functions;
        module.functions = Arena(Function).init();
        let fi: usize = 0;
        while (fi < old_functions.len()) {
            const fh = Handle(Function).fromUsize(fi);
            const f_ptr = old_functions.getPtr(fh);
            try _.processFunction(allocator, module, &override_map, &layouter, f_ptr);
            fi += 1;
        }
        module.functions = old_functions;

        // 10. Rewrite all entry points and evaluate workgroup_size / mesh overrides.
        let old_eps = module.entry_points;
        module.entry_points = std.ArrayListUnmanaged(EntryPoint).empty;
        for (*ep of old_eps.items) {
            try _.processFunction(allocator, module, &override_map, &layouter, &ep.function);
            try _.processWorkgroupSizeOverride(module, &adjusted_global_expressions, ep);
            try _.processMeshShaderOverrides(module, &adjusted_global_expressions, ep);
        }
        module.entry_points = old_eps;

        // Restore overrides arena (now with evaluated initializers; clear if desired by caller).
        module.overrides = old_overrides;

        // 11. Re-validate the transformed module.
        return try _.revalidate(allocator, module);
    }
}

/// Top-level convenience entry point matching `naga::back::pipeline_constants::process_overrides`.
pub fn processOverridesFull(
    allocator: std.mem.Allocator,
    module: *Module,
    entry_point: EntryPointTarget?,
    pipeline_constants: *const PipelineConstants,
    capabilities: Capabilities,
): PipelineConstError!ModuleInfo {
    let processor = PipelineConstantProcessor.init(ValidationFlags.all(), capabilities);
    return try processor.process(allocator, module, entry_point, pipeline_constants);
}

// ============================================================================
// Part 4: Override Diagnostics, Inspection & Summary Utilities
// ============================================================================

/// Summary of a single pipeline-overridable constant declared in a `Module`.
pub struct OverrideDescriptor {
    handle: Handle(Override),
    id: u16?,
    name: string?,
    scalar: Scalar?,
    has_default: bool,
    span: Span,

    /// Formats the override's lookup key (`@id` decimal if set, otherwise `name`) into `buf`.
    fn formatKey(buf: []u8): string {
        if (ov_id := _.id) {
            return std.fmt.bufPrint(buf, "{d}", [ov_id]) catch "";
        }
        if (ov_name := _.name) {
            return ov_name;
        }
        return "";
    }

    /// Returns true if this override requires a value to be provided in `PipelineConstants`.
    fn isRequired(): bool {
        return !_.has_default;
    }
}

/// Collects descriptors for all overrides declared in `module`.
pub fn collectOverrideDescriptors(
    allocator: std.mem.Allocator,
    module: *const Module,
    out: *std.ArrayListUnmanaged(OverrideDescriptor),
): void! {
    let idx: usize = 0;
    while (idx < module.overrides.len()) {
        const oh = Handle(Override).fromUsize(idx);
        const ov = module.overrides.get(oh);
        const sc = if (ov.ty.index() < module.types.len())
            module.types.get(ov.ty).inner.scalar()
        else
            null;
        try out.append(allocator, OverrideDescriptor{
            handle: oh,
            id: ov.id,
            name: ov.name,
            scalar: sc,
            has_default: ov.init != null,
            span: module.overrides.getSpan(oh),
        });
        idx += 1;
    }
}

/// Counts how many overrides in `module` are missing both a default initializer and a supplied value.
pub fn countMissingPipelineConstants(
    module: *const Module,
    pipeline_constants: *const PipelineConstants,
): usize {
    let missing: usize = 0;
    let idx: usize = 0;
    while (idx < module.overrides.len()) {
        const ov = module.overrides.get(Handle(Override).fromUsize(idx));
        if (ov.init == null) {
            let supplied = false;
            for (entry of pipeline_constants.entries.items) {
                if (overrideMatchesKey(ov, entry.key)) {
                    supplied = true;
                    break;
                }
            }
            if (!supplied) {
                missing += 1;
            }
        }
        idx += 1;
    }
    return missing;
}

/// Checks whether a module requires override processing for the given entry point target.
pub fn needsOverrideProcessing(
    module: *const Module,
    entry_point: EntryPointTarget?,
    pipeline_constants: *const PipelineConstants,
): bool {
    if (!module.overrides.isEmpty()) {
        return true;
    }
    if (pipeline_constants.entries.items.len > 0) {
        return true;
    }
    if (entry_point != null && module.entry_points.items.len > 1) {
        return true;
    }
    return false;
}

/// Inspects a `Block` to determine if any `Statement::Switch` nested inside a `Statement::Loop`
/// contains a `Statement::Continue` (which requires `ContinueForwardCtx` in FXC/GLSL).
pub fn blockNeedsContinueForwarding(block: *const Block): bool {
    return blockNeedsContinueForwardingInner(block, false, false);
}

fn blockNeedsContinueForwardingInner(block: *const Block, in_loop: bool, in_switch: bool): bool {
    for (stmt of block.slice()) {
        switch (stmt) {
            .Block(sub) => {
                if (blockNeedsContinueForwardingInner(&sub, in_loop, in_switch)) return true;
            },
            .If { accept, reject } => {
                if (blockNeedsContinueForwardingInner(&accept, in_loop, in_switch)) return true;
                if (blockNeedsContinueForwardingInner(&reject, in_loop, in_switch)) return true;
            },
            .Switch { cases } => {
                for (c of cases.items) {
                    if (blockNeedsContinueForwardingInner(&c.body, in_loop, true)) return true;
                }
            },
            .Loop { body, continuing } => {
                if (blockNeedsContinueForwardingInner(&body, true, false)) return true;
                if (blockNeedsContinueForwardingInner(&continuing, false, false)) return true;
            },
            .Continue => {
                if (in_loop && in_switch) return true;
            },
            else => {},
        }
    }
    return false;
}

/// Checks if a `Statement::Switch` has only a single case body (which backends may render as
/// `do {} while(false);` and therefore requires continue-forwarding when inside a loop).
pub fn isSingleBodySwitch(cases: []const SwitchCase): bool {
    if (cases.len == 0) {
        return true;
    }
    if (cases.len == 1) {
        return true;
    }
    let idx: usize = 0;
    while (idx + 1 < cases.len) {
        if (!cases[idx].fall_through || !cases[idx].body.isEmpty()) {
            return false;
        }
        idx += 1;
    }
    return true;
}

/// Validates that all `ArraySize::Pending` override references in `module.types` can be resolved
/// using `pipeline_constants` or their default initializers.
pub fn checkPendingArrayOverrides(
    module: *const Module,
    pipeline_constants: *const PipelineConstants,
): bool {
    let idx: usize = 0;
    while (idx < module.types.len()) {
        const ty = module.types.get(Handle(Type).fromUsize(idx));
        switch (ty.inner) {
            .Array { size } => {
                switch (size) {
                    .Pending(ov_ref) => {
                        const oh = Handle(Override).fromU32(ov_ref.raw);
                        if (oh.index() >= module.overrides.len()) {
                            return false;
                        }
                        const ov = module.overrides.get(oh);
                        if (ov.init == null) {
                            let found = false;
                            for (entry of pipeline_constants.entries.items) {
                                if (overrideMatchesKey(ov, entry.key)) {
                                    found = true;
                                    break;
                                }
                            }
                            if (!found) {
                                return false;
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        idx += 1;
    }
    return true;
}

/// Counts total `Statement::Emit` instructions recursively inside a `Block`.
pub fn countEmitStatements(block: *const Block): usize {
    let total: usize = 0;
    for (stmt of block.slice()) {
        switch (stmt) {
            .Emit => total += 1,
            .Block(sub) => total += countEmitStatements(&sub),
            .If { accept, reject } => {
                total += countEmitStatements(&accept);
                total += countEmitStatements(&reject);
            },
            .Switch { cases } => {
                for (c of cases.items) {
                    total += countEmitStatements(&c.body);
                }
            },
            .Loop { body, continuing } => {
                total += countEmitStatements(&body);
                total += countEmitStatements(&continuing);
            },
            else => {},
        }
    }
    return total;
}

/// Checks if a `Block` contains any `Statement::Emit` covering a pre-emitted expression.
pub fn blockHasInvalidPreEmit(block: *const Block, expressions: *const Arena(Expression)): bool {
    for (stmt of block.slice()) {
        switch (stmt) {
            .Emit(range) => {
                let it = range.iter();
                while (h := it.next()) {
                    if (h.index() < expressions.len() && expressionNeedsPreEmit(expressions.get(h))) {
                        return true;
                    }
                }
            },
            .Block(sub) => {
                if (blockHasInvalidPreEmit(&sub, expressions)) return true;
            },
            .If { accept, reject } => {
                if (blockHasInvalidPreEmit(&accept, expressions)) return true;
                if (blockHasInvalidPreEmit(&reject, expressions)) return true;
            },
            .Switch { cases } => {
                for (c of cases.items) {
                    if (blockHasInvalidPreEmit(&c.body, expressions)) return true;
                }
            },
            .Loop { body, continuing } => {
                if (blockHasInvalidPreEmit(&body, expressions)) return true;
                if (blockHasInvalidPreEmit(&continuing, expressions)) return true;
            },
            else => {},
        }
    }
    return false;
}

/// Builds a `DiagnosticFilterMap` from a flat slice of `(DiagnosticFilter, Span)` items,
/// validating duplicate/conflict rules according to `conflict_mode`.
pub fn buildDiagnosticFilterMap(
    allocator: std.mem.Allocator,
    items: []const DiagnosticFilter,
    spans: []const Span,
    conflict_mode: ShouldConflictOnFullDuplicate,
): DiagnosticFilterErr!DiagnosticFilterMap {
    let map = DiagnosticFilterMap.init();
    let i: usize = 0;
    while (i < items.len) {
        const sp = if (i < spans.len) spans[i] else Span.UNDEFINED;
        map.add(allocator, items[i], sp, conflict_mode) catch e => {
            map.deinit(allocator);
            return e;
        };
        i += 1;
    }
    return map;
}

/// Merges a child `DiagnosticFilterMap` on top of a parent `DiagnosticFilterMap` into a new map,
/// where child rules override parent rules with the same triggering rule.
pub fn mergeDiagnosticFilterMaps(
    allocator: std.mem.Allocator,
    parent: *const DiagnosticFilterMap,
    child: *const DiagnosticFilterMap,
): DiagnosticFilterMap! {
    let merged = DiagnosticFilterMap.init();
    for (pe of parent.entries.items) {
        let overridden = false;
        for (ce of child.entries.items) {
            if (triggeringRulesEqual(pe.rule, ce.rule)) {
                overridden = true;
                break;
            }
        }
        if (!overridden) {
            try merged.entries.append(allocator, pe);
        }
    }
    for (ce of child.entries.items) {
        try merged.entries.append(allocator, ce);
    }
    return merged;
}

/// Validates that a `DiagnosticFilterNode` arena has no out-of-bounds parent handles or cycles.
pub fn validateDiagnosticFilterArena(arena: *const Arena(DiagnosticFilterNode)): bool {
    const count = arena.len();
    let idx: usize = 0;
    while (idx < count) {
        const h = Handle(DiagnosticFilterNode).fromUsize(idx);
        let cur = arena.get(h).parent;
        let steps: usize = 0;
        while (p := cur) {
            if (p.index() >= count || steps >= count) {
                return false;
            }
            // Parent must precede child in topological arena order
            if (p.index() >= idx && steps == 0) {
                return false;
            }
            cur = arena.get(p).parent;
            steps += 1;
        }
        idx += 1;
    }
    return true;
}

/// Pipeline constant specialization statistics returned alongside `ModuleInfo`.
pub struct PipelineSpecializationStats {
    overrides_resolved: usize = 0,
    functions_processed: usize = 0,
    entry_points_retained: usize = 0,
    remaining_overrides: usize = 0,
    global_expressions_count: usize = 0,
    constants_count: usize = 0,

    static fn fromProcessor(
        proc: *const PipelineConstantProcessor,
        module: *const Module,
    ): PipelineSpecializationStats {
        return PipelineSpecializationStats{
            overrides_resolved: proc.overrides_resolved,
            functions_processed: proc.functions_processed,
            entry_points_retained: proc.entry_points_retained,
            remaining_overrides: module.overrides.len(),
            global_expressions_count: module.global_expressions.len(),
            constants_count: module.constants.len(),
        };
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "overrides_resolved={d} functions={d} entry_points={d} constants={d} global_exprs={d}",
            [
                _.overrides_resolved,
                _.functions_processed,
                _.entry_points_retained,
                _.constants_count,
                _.global_expressions_count,
            ],
        ) catch "PipelineSpecializationStats";
    }
}

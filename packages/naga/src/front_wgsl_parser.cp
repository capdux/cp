// WGSL Recursive-Descent Parser, Local Scope Resolution, and Dependency Indexer.
// Ported from `naga-31.0.1/src/front/wgsl/parse/mod.rs` and `naga-31.0.1/src/front/wgsl/index.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Arena } from "./arena.cp";
import { SymbolTable } from "./front_common.cp";
import { Capabilities } from "./valid_types.cp";
import { RayFlag } from "./back_common.cp";
import { BuiltIn, Interpolation, Sampling, MemoryDecorations } from "./ir_types.cp";
import { UnaryOperator, BinaryOperator } from "./ir_expr.cp";
import {
    ShaderStage, ConservativeDepth, EarlyDepthTest, Severity,
    StandardFilterableTriggeringRule, FilterableTriggeringRule,
    DiagnosticFilter, DiagnosticFilterNode, RayQueryIntersection,
} from "./ir_stmt.cp";
import {
    Number, DirectiveKind, EnableExtensions, ImplementedEnableExtension,
    Ident, Local, IdentExpr, TemplateElaboratedIdent, CallPhrase,
    Dependency, DependencySet, Binding, ResourceBinding, Literal, Expression,
    LocalVariable, Let, LocalConst, LocalDecl, SwitchValue, SwitchCase,
    Block, Statement, StatementKind, FunctionArgument, FunctionResult,
    EntryPoint, Function, GlobalVariable, StructMember, Struct, TypeAlias,
    Const, Override, GlobalDeclKind, GlobalDecl, TranslationUnit,
} from "./front_wgsl_ast.cp";
import {
    Error as WgslError, ExpectedToken, DiagnosticAttributeNotSupportedPosition,
    ConflictingDiagnosticRuleError, CycleEdge,
} from "./front_wgsl_error.cp";
import {
    mapBuiltIn, mapInterpolation, mapSampling, mapConservativeDepth,
} from "./front_wgsl_conv.cp";
import {
    Token, TokenSpan, Lexer, numberRequiresEnableExtension,
    applyEnableExtension, validateLanguageExtension,
} from "./front_wgsl_lexer.cp";

// ============================================================================
// Public Result Type & Parser Options
// ============================================================================

/// Generic result union for public WGSL parser & indexer entry points.
pub fn ParseResult(comptime T: type): type {
    return union(enum) { Ok: T, Err: WgslError };
}

/// Configuration for a WGSL parser run.
/// Mirrors `naga::front::wgsl::Options`.
pub struct Options {
    parse_doc_comments: bool = false,
    capabilities: Capabilities = Capabilities.ALL,

    static fn init(): Options {
        return Options{ parse_doc_comments: false, capabilities: Capabilities.all() };
    }

    static fn withDocComments(parse_docs: bool): Options {
        return Options{ parse_doc_comments: parse_docs, capabilities: Capabilities.all() };
    }
}

// ============================================================================
// Grammar Rule Stack, ParsedAttribute & DiagnosticFilterMap
// ============================================================================

/// Grammar rule currently being parsed (used for span tracking and `<`/`>` disambiguation).
pub enum Rule: u8 {
    Attribute = 0,
    VariableDecl = 1,
    FunctionDecl = 2,
    Block = 3,
    Statement = 4,
    PrimaryExpr = 5,
    SingularExpr = 6,
    UnaryExpr = 7,
    GeneralExpr = 8,
    Directive = 9,
    GenericExpr = 10,
    EnclosedExpr = 11,
    LhsExpr = 12,
}

struct RuleSpanEntry { rule: Rule, start_offset: usize }

/// Helper tracking an attribute that may appear at most once on a declaration.
pub fn ParsedAttribute(comptime T: type): type {
    return struct {
        value: T? = null,
        const Self = @This();

        pub fn init(): Self { return Self{ value: null }; }

        pub fn set(*_, parser: *Parser, val: T, name_span: Span): void! {
            if (_.value != null) return parser.fail(.RepeatedAttribute(name_span));
            _.value = val;
        }
    };
}

/// Controls whether identical duplicate diagnostic rules conflict.
pub enum ShouldConflictOnFullDuplicate: u8 { No = 0, Yes = 1 }

struct DiagnosticFilterEntry { filter: DiagnosticFilter, span: Span }

/// Tracks diagnostic filters attached to a module, function, or compound statement.
pub struct DiagnosticFilterMap {
    entries: std.ArrayListUnmanaged(DiagnosticFilterEntry) = std.ArrayListUnmanaged(DiagnosticFilterEntry).empty,

    static fn init(): DiagnosticFilterMap {
        return DiagnosticFilterMap{ entries: std.ArrayListUnmanaged(DiagnosticFilterEntry).empty };
    }

    fn deinit(*_, allocator: std.mem.Allocator) { _.entries.deinit(allocator); }
    fn isEmpty(): bool { return _.entries.items.len == 0; }
    fn firstSpan(): Span { return if (_.entries.items.len == 0) Span.UNDEFINED else _.entries.items[0].span; }

    fn add(
        *_,
        allocator: std.mem.Allocator,
        parser: *Parser,
        filter: DiagnosticFilter,
        span: Span,
        conflict_on_dup: ShouldConflictOnFullDuplicate,
    ): void! {
        for (existing of _.entries.items) {
            if (existing.filter.triggering_rule.eql(filter.triggering_rule)) {
                const same_sev = existing.filter.new_severity == filter.new_severity;
                if (conflict_on_dup == .Yes || !same_sev) {
                    const rule_name = switch (filter.triggering_rule) {
                        .Standard(sr) => switch (sr) {
                            .DerivativeUniformity => "derivative_uniformity",
                            .SubgroupUniformity => "subgroup_uniformity",
                        },
                        .Unknown(u) => u,
                        .User(pair) => pair[0],
                    };
                    return parser.fail(.DiagnosticDuplicateTriggeringRule(ConflictingDiagnosticRuleError{
                        first_span: existing.span,
                        second_span: span,
                        rule_name: rule_name,
                    }));
                }
                return;
            }
        }
        try _.entries.append(allocator, DiagnosticFilterEntry{ filter: filter, span: span });
    }
}

// ============================================================================
// Local Scope Table & Parsing / Expression Context
// ============================================================================

/// Lexical scope table for function-local variables and parameters.
pub struct LocalScopeTable {
    inner: SymbolTable(Handle(Local)) = SymbolTable(Handle(Local)).init(),
    lookup_reduced: bool = false,

    static fn init(): LocalScopeTable {
        return LocalScopeTable{ inner: SymbolTable(Handle(Local)).init(), lookup_reduced: false };
    }

    fn deinit(*_, allocator: std.mem.Allocator) { _.inner.deinit(allocator); }
    fn pushScope(*_, allocator: std.mem.Allocator): void! { try _.inner.pushScope(allocator); }
    fn popScope(*_) { _.inner.popScope(); }
    fn reduceLookupScope(*_) { _.lookup_reduced = true; }
    fn resetLookupScope(*_) { _.lookup_reduced = false; }

    fn add(*_, allocator: std.mem.Allocator, ident_name: string, handle: Handle(Local)): Handle(Local)?! {
        return try _.inner.add(allocator, ident_name, handle);
    }

    fn lookup(ident_name: string): Handle(Local)? {
        return if (_.lookup_reduced) null else _.inner.lookup(ident_name);
    }
}

/// State for constructing AST expressions and tracking local bindings & global dependencies.
/// Mirrors `naga::front::wgsl::parse::ExpressionContext`.
pub struct ParsingContext {
    allocator: std.mem.Allocator,
    expressions: *Arena(Expression),
    local_table: *LocalScopeTable,
    locals: *Arena(Local),
    unresolved: *DependencySet,

    fn appendExpr(*_, expr: Expression, span: Span): Handle(Expression)! {
        return try _.expressions.append(_.allocator, expr, span);
    }

    fn declareLocal(*_, parser: *Parser, ident: Ident): Handle(Local)! {
        const handle = try _.locals.append(_.allocator, Local{}, ident.span);
        const prev = try _.local_table.add(_.allocator, ident.name, handle);
        if (old := prev) {
            return parser.fail(.Redefinition { previous: _.locals.getSpan(old), current: ident.span });
        }
        return handle;
    }
}

// ============================================================================
// BindingParser (@location, @builtin, @interpolate, @invariant, @blend_src, @per_primitive)
// ============================================================================

struct BindingParser {
    location: ParsedAttribute(Handle(Expression)) = ParsedAttribute(Handle(Expression)).init(),
    built_in: ParsedAttribute(BuiltIn) = ParsedAttribute(BuiltIn).init(),
    interpolation: ParsedAttribute(Interpolation) = ParsedAttribute(Interpolation).init(),
    sampling: ParsedAttribute(Sampling) = ParsedAttribute(Sampling).init(),
    invariant: ParsedAttribute(bool) = ParsedAttribute(bool).init(),
    blend_src: ParsedAttribute(Handle(Expression)) = ParsedAttribute(Handle(Expression)).init(),
    per_primitive: ParsedAttribute(bool) = ParsedAttribute(bool).init(),

    static fn init(): BindingParser { return BindingParser{}; }

    fn parse(
        *_,
        parser: *Parser,
        lexer: *Lexer,
        attr_name: string,
        name_span: Span,
        ctx: *ParsingContext,
    ): void! {
        if (std.mem.eql(u8, attr_name, "location")) {
            try lexer.expect(.Paren('('));
            try _.location.set(parser, try parser.expression(lexer, ctx), name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "builtin")) {
            try lexer.expect(.Paren('('));
            const raw = try lexer.nextIdentWithSpan();
            let bi: BuiltIn = .VertexIndex;
            switch (mapBuiltIn(raw.word, lexer.enable_extensions)) {
                .Ok(b) => { bi = b; },
                .Unknown => return parser.fail(.UnknownBuiltin(raw.span)),
                .MissingExtension(ext) => return parser.fail(.EnableExtensionNotEnabled { kind: .Implemented(ext), span: raw.span }),
            }
            try _.built_in.set(parser, bi, name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "interpolate")) {
            try lexer.expect(.Paren('('));
            const raw = try lexer.nextIdentWithSpan();
            let interp: Interpolation = .Perspective;
            switch (mapInterpolation(raw.word, lexer.enable_extensions)) {
                .Ok(it) => { interp = it; },
                .Unknown => return parser.fail(.UnknownAttribute(raw.span)),
                .MissingExtension(ext) => return parser.fail(.EnableExtensionNotEnabled { kind: .Implemented(ext), span: raw.span }),
            }
            try _.interpolation.set(parser, interp, name_span);
            if (try lexer.nextIf(.Separator(','))) {
                const pk = try lexer.peek();
                if (!pk.token.eql(.Paren(')'))) {
                    const samp_raw = try lexer.nextIdentWithSpan();
                    const samp_opt = mapSampling(samp_raw.word);
                    if (samp_opt == null) return parser.fail(.UnknownAttribute(samp_raw.span));
                    try _.sampling.set(parser, samp_opt.?, name_span);
                    * = try lexer.nextIf(.Separator(','));
                }
            }
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "invariant")) {
            try _.invariant.set(parser, true, name_span);
            return;
        }
        if (std.mem.eql(u8, attr_name, "blend_src")) {
            try lexer.requireEnableExtension(.DualSourceBlending, name_span);
            try lexer.expect(.Paren('('));
            try _.blend_src.set(parser, try parser.expression(lexer, ctx), name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "per_primitive")) {
            try lexer.requireEnableExtension(.WgpuMeshShader, name_span);
            try _.per_primitive.set(parser, true, name_span);
            return;
        }
        return parser.fail(.UnknownAttribute(name_span));
    }

    fn finish(parser: *Parser, span: Span): Binding?! {
        const has_loc = _.location.value != null;
        const has_bi = _.built_in.value != null;
        const has_interp = _.interpolation.value != null;
        const has_samp = _.sampling.value != null;
        const inv = _.invariant.value orelse false;
        const has_blend = _.blend_src.value != null;
        const has_per_prim = _.per_primitive.value != null;

        if (!has_loc && !has_bi && !has_interp && !has_samp && !inv && !has_blend && !has_per_prim) return null;
        if (has_loc && !has_bi && !inv) {
            return .Location {
                location: _.location.value.?,
                interpolation: _.interpolation.value,
                sampling: _.sampling.value,
                blend_src: _.blend_src.value,
                per_primitive: has_per_prim,
            };
        }
        if (!has_loc && has_bi && !has_interp && !has_samp && !has_blend && !has_per_prim) {
            const bi = _.built_in.value.?;
            let is_pos = false;
            switch (bi) { .Position => { is_pos = true; }, else => {} }
            if (is_pos) return .BuiltIn(.Position { invariant: inv });
            if (!inv) return .BuiltIn(bi);
        }
        return parser.fail(.InconsistentBinding(span));
    }
}

// ============================================================================
// Dependency Indexer & Topological Sort (ported from index.rs)
// ============================================================================

struct GlobalNameEntry { name: string, handle: Handle(GlobalDecl) }
struct ResolvedDependency { decl: Handle(GlobalDecl), usage: Span }

/// A `GlobalDecl` ordering in which every definition occurs before all of its uses.
/// Mirrors `naga::front::wgsl::Index`.
pub struct Index {
    dependency_order: std.ArrayListUnmanaged(Handle(GlobalDecl)) = std.ArrayListUnmanaged(Handle(GlobalDecl)).empty,

    fn deinit(*_, allocator: std.mem.Allocator) { _.dependency_order.deinit(allocator); }
    fn visitOrdered(): []const Handle(GlobalDecl) { return _.dependency_order.items; }

    /// Generates an `Index` for `tu`, performing cycle detection and topological sorting.
    static fn generate(allocator: std.mem.Allocator, tu: *const TranslationUnit): ParseResult(Index)! {
        const count = tu.decls.len();
        let globals = std.ArrayListUnmanaged(GlobalNameEntry).empty;
        defer globals.deinit(allocator);
        try globals.ensureTotalCapacity(allocator, count);

        let idx: usize = 0;
        while (idx < count) {
            const handle = Handle(GlobalDecl).fromUsize(idx);
            const decl = tu.decls.getConstPtr(handle);
            if (ident := decl.ident()) {
                for (g of globals.items) {
                    if (std.mem.eql(u8, g.name, ident.name)) {
                        const prev_decl = tu.decls.getConstPtr(g.handle);
                        const prev_span = if (pi := prev_decl.ident()) pi.span else Span.UNDEFINED;
                        return .Err(.Redefinition { previous: prev_span, current: ident.span });
                    }
                }
                try globals.append(allocator, GlobalNameEntry{ name: ident.name, handle: handle });
            }
            idx += 1;
        }

        let solver = try DependencySolver.init(allocator, globals.items, tu);
        defer solver.deinit();
        switch (try solver.solve()) {
            .Ok => return .Ok(Index{ dependency_order: solver.takeOrder() }),
            .Err(e) => return .Err(e),
        }
    }
}

/// Depth-first topological sort solver with cycle path reporting.
/// Mirrors `naga::front::wgsl::index::DependencySolver`.
pub struct DependencySolver {
    allocator: std.mem.Allocator,
    globals: []const GlobalNameEntry,
    module: *const TranslationUnit,
    visited: []bool,
    temp_visited: []bool,
    path: std.ArrayListUnmanaged(ResolvedDependency),
    out: std.ArrayListUnmanaged(Handle(GlobalDecl)),
    cycle_edges: std.ArrayListUnmanaged(CycleEdge),

    static fn init(
        allocator: std.mem.Allocator,
        globals: []const GlobalNameEntry,
        tu: *const TranslationUnit,
    ): DependencySolver! {
        const len = tu.decls.len();
        const visited = try allocator.alloc(bool, len);
        errdefer allocator.free(visited);
        @memset(visited, false);

        const temp_visited = try allocator.alloc(bool, len);
        errdefer allocator.free(temp_visited);
        @memset(temp_visited, false);

        return DependencySolver{
            allocator: allocator,
            globals: globals,
            module: tu,
            visited: visited,
            temp_visited: temp_visited,
            path: std.ArrayListUnmanaged(ResolvedDependency).empty,
            out: std.ArrayListUnmanaged(Handle(GlobalDecl)).empty,
            cycle_edges: std.ArrayListUnmanaged(CycleEdge).empty,
        };
    }

    fn deinit(*_) {
        _.allocator.free(_.visited);
        _.allocator.free(_.temp_visited);
        _.path.deinit(_.allocator);
        _.out.deinit(_.allocator);
        _.cycle_edges.deinit(_.allocator);
    }

    fn takeOrder(*_): std.ArrayListUnmanaged(Handle(GlobalDecl)) {
        const res = _.out;
        _.out = std.ArrayListUnmanaged(Handle(GlobalDecl)).empty;
        return res;
    }

    fn lookupGlobal(ident_name: string): Handle(GlobalDecl)? {
        for (g of _.globals) {
            if (std.mem.eql(u8, g.name, ident_name)) return g.handle;
        }
        return null;
    }

    fn solve(*_): ParseResult(void)! {
        const len = _.module.decls.len();
        let i: usize = 0;
        while (i < len) {
            if (!_.visited[i]) {
                switch (try _.dfs(Handle(GlobalDecl).fromUsize(i))) {
                    .Ok => {},
                    .Err(e) => return .Err(e),
                }
            }
            i += 1;
        }
        return .Ok({});
    }

    fn dfs(*_, id: Handle(GlobalDecl)): ParseResult(void)! {
        const decl = _.module.decls.getConstPtr(id);
        const id_idx = id.index();
        _.temp_visited[id_idx] = true;

        for (dep of decl.dependencies.slice()) {
            if (dep_id := _.lookupGlobal(dep.ident)) {
                try _.path.append(_.allocator, ResolvedDependency{ decl: dep_id, usage: dep.usage });
                const dep_idx = dep_id.index();

                if (_.temp_visited[dep_idx]) {
                    if (dep_id.eql(id)) {
                        const ident_span = if (di := decl.ident()) di.span else Span.UNDEFINED;
                        return .Err(.RecursiveDeclaration { ident: ident_span, usage: dep.usage });
                    }
                    let start_at: usize = 0;
                    let k: usize = _.path.items.len;
                    while (k > 0) {
                        k -= 1;
                        if (_.path.items[k].decl.eql(dep_id)) { start_at = k; break; }
                    }
                    _.cycle_edges.clearRetainingCapacity();
                    let m: usize = start_at;
                    while (m < _.path.items.len) {
                        const curr = _.path.items[m];
                        const curr_decl = _.module.decls.getConstPtr(curr.decl);
                        const curr_span = if (ci := curr_decl.ident()) ci.span else Span.UNDEFINED;
                        try _.cycle_edges.append(_.allocator, CycleEdge{ decl: curr_span, reference: curr.usage });
                        m += 1;
                    }
                    const target_decl = _.module.decls.getConstPtr(dep_id);
                    const target_span = if (ti := target_decl.ident()) ti.span else Span.UNDEFINED;
                    return .Err(.CyclicDeclaration { ident: target_span, path: _.cycle_edges.items });
                } else if (!_.visited[dep_idx]) {
                    switch (try _.dfs(dep_id)) {
                        .Ok => {},
                        .Err(e) => return .Err(e),
                    }
                }
                * = _.path.pop();
            }
        }

        _.temp_visited[id_idx] = false;
        try _.out.append(_.allocator, id);
        _.visited[id_idx] = true;
        return .Ok({});
    }
}

// ============================================================================
// Helper Structs & Small Predicates
// ============================================================================

struct OptTypedIdent { ident: Ident, ty: TemplateElaboratedIdent? }
struct TemplateListResult { list: std.ArrayListUnmanaged(Handle(Expression)), span: Span }
struct BlockSpan { block: Block, span: Span }
struct ElsifEntry { span_start: usize, condition: Handle(Expression), accept: Block }
enum UnaryOpKind: u8 { Negate = 0, LogicalNot = 1, BitwiseNot = 2, Deref = 3, AddrOf = 4 }
struct UnaryOpEntry { op: UnaryOpKind, span: Span }

fn isStartOfCompoundStatement(token: Token): bool {
    return switch (token) {
        .Attribute => true,
        .Paren(c) => c == '{',
        else => false,
    };
}

fn mapCompoundAssignOp(c: u8): BinaryOperator? {
    return switch (c) {
        '<' => .ShiftLeft, '>' => .ShiftRight, '+' => .Add, '-' => .Subtract,
        '*' => .Multiply, '/' => .Divide, '%' => .Modulo,
        '&' => .And, '|' => .InclusiveOr, '^' => .ExclusiveOr,
        else => null,
    };
}

fn matchBuiltinRayConst(word: string): u32? {
    if (std.mem.eql(u8, word, "RAY_FLAG_NONE")) return RayFlag.NONE.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_FORCE_OPAQUE")) return RayFlag.FORCE_OPAQUE.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_FORCE_NO_OPAQUE")) return RayFlag.FORCE_NO_OPAQUE.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_TERMINATE_ON_FIRST_HIT")) return RayFlag.TERMINATE_ON_FIRST_HIT.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_SKIP_CLOSEST_HIT_SHADER")) return RayFlag.SKIP_CLOSEST_HIT_SHADER.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_CULL_BACK_FACING")) return RayFlag.CULL_BACK_FACING.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_CULL_FRONT_FACING")) return RayFlag.CULL_FRONT_FACING.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_CULL_OPAQUE")) return RayFlag.CULL_OPAQUE.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_CULL_NO_OPAQUE")) return RayFlag.CULL_NO_OPAQUE.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_SKIP_TRIANGLES")) return RayFlag.SKIP_TRIANGLES.bits;
    if (std.mem.eql(u8, word, "RAY_FLAG_SKIP_AABBS")) return RayFlag.SKIP_AABBS.bits;
    if (std.mem.eql(u8, word, "RAY_QUERY_INTERSECTION_NONE")) return @intFromEnum(RayQueryIntersection.None);
    if (std.mem.eql(u8, word, "RAY_QUERY_INTERSECTION_TRIANGLE")) return @intFromEnum(RayQueryIntersection.Triangle);
    if (std.mem.eql(u8, word, "RAY_QUERY_INTERSECTION_GENERATED")) return @intFromEnum(RayQueryIntersection.Generated);
    if (std.mem.eql(u8, word, "RAY_QUERY_INTERSECTION_AABB")) return @intFromEnum(RayQueryIntersection.Aabb);
    return null;
}

// ============================================================================
// WGSL Recursive-Descent Parser
// ============================================================================

const MAX_RECURSION_DEPTH: u32 = 200;
const BRACE_NESTING_MAXIMUM: u8 = 127;

/// WGSL recursive-descent parser producing a `TranslationUnit` AST.
/// Mirrors `naga::front::wgsl::parse::Parser`.
pub struct Parser {
    allocator: std.mem.Allocator,
    rules: std.ArrayListUnmanaged(RuleSpanEntry),
    recursion_depth: u32,
    last_error: WgslError?,

    static fn init(allocator: std.mem.Allocator): Parser {
        return Parser{
            allocator: allocator,
            rules: std.ArrayListUnmanaged(RuleSpanEntry).empty,
            recursion_depth: 0,
            last_error: null,
        };
    }

    fn deinit(*_) { _.rules.deinit(_.allocator); }

    fn reset(*_) {
        _.rules.clearRetainingCapacity();
        _.recursion_depth = 0;
        _.last_error = null;
    }

    fn fail(*_, err: WgslError): anyerror {
        _.last_error = err;
        return error.WgslParseError;
    }

    fn takeError(*_): WgslError? {
        const e = _.last_error;
        _.last_error = null;
        return e;
    }

    fn pushRuleSpan(*_, rule: Rule, lexer: *Lexer): void! {
        try _.rules.append(_.allocator, RuleSpanEntry{ rule: rule, start_offset: lexer.startByteOffset() });
    }

    fn popRule(*_) { * = _.rules.pop(); }

    fn popRuleSpan(*_, lexer: *const Lexer): Span {
        if (entry := _.rules.pop()) return lexer.spanFrom(entry.start_offset);
        return Span.UNDEFINED;
    }

    fn peekRuleSpan(lexer: *const Lexer): Span {
        if (_.rules.items.len == 0) return Span.UNDEFINED;
        return lexer.spanFrom(_.rules.items[_.rules.items.len - 1].start_offset);
    }

    fn raceRules(rule0: Rule, rule1: Rule): Rule? {
        let i: usize = _.rules.items.len;
        while (i > 0) {
            i -= 1;
            const r = _.rules.items[i].rule;
            if (r == rule0 || r == rule1) return r;
        }
        return null;
    }

    fn enterRecursion(*_): void! {
        _.recursion_depth += 1;
        if (_.recursion_depth >= MAX_RECURSION_DEPTH) {
            return _.fail(.Internal("Parser recursion limit exceeded"));
        }
    }

    fn leaveRecursion(*_) {
        if (_.recursion_depth > 0) _.recursion_depth -= 1;
    }

    fn increaseBraceNesting(*_, brace_nesting_level: u8, brace_span: Span): u8! {
        if (brace_nesting_level + 1 > BRACE_NESTING_MAXIMUM) {
            return _.fail(.ExceededLimitForNestedBraces { span: brace_span, limit: BRACE_NESTING_MAXIMUM });
        }
        return brace_nesting_level + 1;
    }

    // ========================================================================
    // Top-Level Entry Points
    // ========================================================================

    /// Parses a complete WGSL source string into a `TranslationUnit` AST.
    fn parse(*_, allocator: std.mem.Allocator, source: string, options: Options): ParseResult(TranslationUnit)! {
        _.reset();
        let lexer = Lexer.init(allocator, source, !options.parse_doc_comments);
        defer lexer.deinit();

        let tu = TranslationUnit.init();
        _.parseInto(allocator, &lexer, &tu, options) catch |e| {
            tu.deinit(allocator);
            if (e == error.WgslParseError) {
                if (pe := _.takeError()) return .Err(pe);
                if (le := lexer.takeError()) return .Err(le);
                return .Err(.Internal("WGSL parse error without diagnostic payload"));
            }
            return e;
        };
        return .Ok(tu);
    }

    /// Convenience helper using default `Options`.
    fn parseStr(*_, allocator: std.mem.Allocator, source: string): ParseResult(TranslationUnit)! {
        return try _.parse(allocator, source, Options.init());
    }

    fn parseInto(
        *_,
        allocator: std.mem.Allocator,
        lexer: *Lexer,
        tu: *TranslationUnit,
        options: Options,
    ): void! {
        let enable_extensions = EnableExtensions.empty();
        let diagnostic_filters = DiagnosticFilterMap.init();
        defer diagnostic_filters.deinit(allocator);

        tu.doc_comments = try lexer.accumulateModuleDocComments(allocator);

        while (true) {
            const pk = try lexer.peek();
            let word: string = "";
            let is_word = false;
            switch (pk.token) { .Word(w) => { word = w; is_word = true; }, else => {} }
            if (!is_word) break;
            const dk_opt = DirectiveKind.fromIdent(word);
            if (dk_opt == null) break;

            try _.pushRuleSpan(.Directive, lexer);
            * = try lexer.nextIdentWithSpan();

            switch (dk_opt.?) {
                .Diagnostic => {
                    const filter = try _.parseDiagnosticFilter(lexer);
                    const span = _.peekRuleSpan(lexer);
                    try diagnostic_filters.add(allocator, _, filter, span, .No);
                    try lexer.expect(.Separator(';'));
                },
                .Enable => try _.parseDirectiveIdentList(lexer, true, &enable_extensions, options.capabilities),
                .Requires => try _.parseDirectiveIdentList(lexer, false, &enable_extensions, options.capabilities),
            }
            _.popRule();
        }

        lexer.enable_extensions = enable_extensions;
        tu.enable_extensions = enable_extensions;
        tu.diagnostic_filter_leaf = try Parser.writeDiagnosticFilters(
            allocator, &tu.diagnostic_filters, &diagnostic_filters, null,
        );

        while (true) {
            try _.globalDecl(allocator, lexer, tu);
            const pk = try lexer.peek();
            if (pk.token.isEnd()) break;
        }
    }

    // ========================================================================
    // Directives & Diagnostic Filters
    // ========================================================================

    fn parseDirectiveIdentList(
        *_,
        lexer: *Lexer,
        is_enable: bool,
        enabled: *EnableExtensions,
        capabilities: Capabilities,
    ): void! {
        while (true) {
            const item = try lexer.nextIdentWithSpan();
            if (is_enable) {
                try applyEnableExtension(lexer, enabled, item.word, item.span, capabilities);
            } else {
                try validateLanguageExtension(lexer, item.word, item.span);
            }

            const pk = try lexer.peek();
            let expected: ExpectedToken = .AfterIdentListArg;
            if (pk.token.eql(.Separator(','))) {
                * = try lexer.next();
                const after_comma = try lexer.peek();
                let next_is_word = false;
                switch (after_comma.token) { .Word => { next_is_word = true; }, else => {} }
                if (next_is_word) continue;
                expected = .AfterIdentListComma;
            }

            const semi = try lexer.next();
            if (!semi.token.eql(.Separator(';'))) {
                return _.fail(.Unexpected { span: item.span, expected: expected });
            }
            break;
        }
    }

    fn parseDiagnosticFilter(*_, lexer: *Lexer): DiagnosticFilter! {
        try lexer.expect(.Paren('('));
        const sev_tok = try lexer.nextIdentWithSpan();
        const sev_opt = Severity.fromWgslIdent(sev_tok.word);
        if (sev_opt == null) return _.fail(.DiagnosticInvalidSeverity(sev_tok.span));

        try lexer.expect(.Separator(','));
        const rule_tok = try lexer.nextIdentWithSpan();
        let rule: FilterableTriggeringRule = .Unknown(rule_tok.word);
        if (try lexer.nextIf(.Separator('.'))) {
            const sub_tok = try lexer.nextIdentWithSpan();
            rule = .User([rule_tok.word, sub_tok.word]);
        } else if (std_rule := StandardFilterableTriggeringRule.fromWgslIdent(rule_tok.word)) {
            rule = .Standard(std_rule);
        }

        * = try lexer.nextIf(.Separator(','));
        try lexer.expect(.Paren(')'));
        return DiagnosticFilter{ new_severity: sev_opt.?, triggering_rule: rule };
    }

    static fn writeDiagnosticFilters(
        allocator: std.mem.Allocator,
        arena: *Arena(DiagnosticFilterNode),
        filters: *const DiagnosticFilterMap,
        parent_leaf: Handle(DiagnosticFilterNode)?,
    ): Handle(DiagnosticFilterNode)?! {
        let cur = parent_leaf;
        for (entry of filters.entries.items) {
            cur = try arena.append(allocator, DiagnosticFilterNode{
                inner: entry.filter,
                parent: cur,
            }, entry.span);
        }
        return cur;
    }

    // ========================================================================
    // Expressions (Full Precedence Hierarchy)
    // ========================================================================

    fn parseSwitchValue(*_, lexer: *Lexer, ctx: *ParsingContext): SwitchValue! {
        if (try lexer.nextIf(.Word("default"))) return .Default;
        return .Expr(try _.expression(lexer, ctx));
    }

    fn arguments(*_, lexer: *Lexer, ctx: *ParsingContext): std.ArrayListUnmanaged(Handle(Expression))! {
        try _.pushRuleSpan(.EnclosedExpr, lexer);
        try lexer.openArguments();
        let args = std.ArrayListUnmanaged(Handle(Expression)).empty;
        errdefer args.deinit(ctx.allocator);

        while (true) {
            if (args.items.len > 0) {
                if (!(try lexer.nextArgument())) break;
            } else if (try lexer.nextIf(.Paren(')'))) {
                break;
            }
            try args.append(ctx.allocator, try _.expression(lexer, ctx));
        }

        _.popRule();
        return args;
    }

    fn enclosedExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        try _.pushRuleSpan(.EnclosedExpr, lexer);
        const expr = try _.expression(lexer, ctx);
        _.popRule();
        return expr;
    }

    fn identExpr(*_, ident_name: string, name_span: Span, ctx: *ParsingContext): IdentExpr! {
        if (local := ctx.local_table.lookup(ident_name)) return .Local(local);
        try ctx.unresolved.insert(ctx.allocator, ident_name, name_span);
        return .Unresolved(ident_name);
    }

    fn maybeTemplateList(*_, lexer: *Lexer, ctx: *ParsingContext): TemplateListResult! {
        const start = lexer.startByteOffset();
        if (try lexer.nextIf(.TemplateArgsStart)) {
            try _.pushRuleSpan(.GenericExpr, lexer);
            let args = std.ArrayListUnmanaged(Handle(Expression)).empty;
            errdefer args.deinit(ctx.allocator);

            try args.append(ctx.allocator, try _.expression(lexer, ctx));
            while (try lexer.nextIf(.Separator(','))) {
                const pk = try lexer.peek();
                if (pk.token.eql(.TemplateArgsEnd)) break;
                try args.append(ctx.allocator, try _.expression(lexer, ctx));
            }
            try lexer.expect(.TemplateArgsEnd);
            _.popRule();
            return TemplateListResult{ list: args, span: lexer.spanFrom(start) };
        }
        return TemplateListResult{
            list: std.ArrayListUnmanaged(Handle(Expression)).empty,
            span: Span.UNDEFINED,
        };
    }

    fn templateElaboratedIdent(
        *_,
        word: string,
        span: Span,
        lexer: *Lexer,
        ctx: *ParsingContext,
    ): TemplateElaboratedIdent! {
        const ident = try _.identExpr(word, span, ctx);
        const tlist = try _.maybeTemplateList(lexer, ctx);
        return TemplateElaboratedIdent{
            ident: ident,
            ident_span: span,
            template_list: tlist.list,
            template_list_span: tlist.span,
        };
    }

    fn typeSpecifier(*_, lexer: *Lexer, ctx: *ParsingContext): TemplateElaboratedIdent! {
        const id = try lexer.nextIdentWithSpan();
        return try _.templateElaboratedIdent(id.word, id.span, lexer, ctx);
    }

    fn primaryExpression(*_, lexer: *Lexer, ctx: *ParsingContext, ts: TokenSpan): Handle(Expression)! {
        try _.pushRuleSpan(.PrimaryExpr, lexer);
        if (ts.token.eql(.Paren('('))) {
            const inner = try _.enclosedExpression(lexer, ctx);
            try lexer.expect(.Paren(')'));
            _.popRule();
            return inner;
        }

        let expr: Expression = .Literal(.Bool(false));
        switch (ts.token) {
            .Number(num_res) => {
                let num: Number = .AbstractInt(0);
                switch (num_res) {
                    .Ok(n) => { num = n; },
                    .Err(ne) => return _.fail(.BadNumber { span: ts.span, err: ne }),
                }
                if (ext := numberRequiresEnableExtension(num)) {
                    try lexer.requireEnableExtension(ext, ts.span);
                }
                expr = .Literal(.Number(num));
            },
            .String(s) => { expr = .String(s); },
            .Word(word) => {
                if (std.mem.eql(u8, word, "true")) {
                    expr = .Literal(.Bool(true));
                } else if (std.mem.eql(u8, word, "false")) {
                    expr = .Literal(.Bool(false));
                } else if (std.mem.eql(u8, word, "bitcast")) {
                    try lexer.expect(.TemplateArgsStart);
                    const ty = try _.typeSpecifier(lexer, ctx);
                    try lexer.expect(.TemplateArgsEnd);
                    try lexer.expect(.Paren('('));
                    const inner = try _.enclosedExpression(lexer, ctx);
                    try lexer.expect(.Paren(')'));
                    expr = .Bitcast { ty: ty, expr: inner };
                } else if (ray_val := matchBuiltinRayConst(word)) {
                    expr = .Literal(.Number(.U32(ray_val)));
                } else {
                    const ident = try _.templateElaboratedIdent(word, ts.span, lexer, ctx);
                    const pk = try lexer.peek();
                    if (pk.token.eql(.Paren('('))) {
                        const call_args = try _.arguments(lexer, ctx);
                        expr = .Call(CallPhrase{ function: ident, arguments: call_args });
                    } else {
                        expr = .Ident(ident);
                    }
                }
            },
            else => return _.fail(.Unexpected { span: ts.span, expected: .PrimaryExpression }),
        }

        _.popRule();
        return try ctx.appendExpr(expr, lexer.spanWithStart(ts.span));
    }

    fn componentOrSwizzleSpecifier(
        *_,
        expr_start: Span,
        lexer: *Lexer,
        ctx: *ParsingContext,
        base_expr: Handle(Expression),
    ): Handle(Expression)! {
        let cur = base_expr;
        while (true) {
            const pk = try lexer.peek();
            if (pk.token.eql(.Separator('.'))) {
                * = try lexer.next();
                const field = try lexer.nextIdent();
                cur = try ctx.appendExpr(.Member { base: cur, field: field }, lexer.spanWithStart(expr_start));
            } else if (pk.token.eql(.Paren('['))) {
                * = try lexer.next();
                const idx_expr = try _.enclosedExpression(lexer, ctx);
                try lexer.expect(.Paren(']'));
                cur = try ctx.appendExpr(.Index { base: cur, index: idx_expr }, lexer.spanWithStart(expr_start));
            } else {
                break;
            }
        }
        return cur;
    }

    fn singularExpression(*_, lexer: *Lexer, ctx: *ParsingContext, ts: TokenSpan): Handle(Expression)! {
        try _.pushRuleSpan(.SingularExpr, lexer);
        const primary = try _.primaryExpression(lexer, ctx, ts);
        const singular = try _.componentOrSwizzleSpecifier(ts.span, lexer, ctx, primary);
        _.popRule();
        return singular;
    }

    fn unaryExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        try _.pushRuleSpan(.UnaryExpr, lexer);
        let ops = std.ArrayListUnmanaged(UnaryOpEntry).empty;
        defer ops.deinit(ctx.allocator);

        let expr: Handle(Expression) = Handle(Expression).fromUsize(0);
        while (true) {
            const ts = try lexer.next();
            let pushed = false;
            switch (ts.token) {
                .Operation(c) => {
                    if (c == '-') { try ops.append(ctx.allocator, UnaryOpEntry{ op: .Negate, span: ts.span }); pushed = true; }
                    else if (c == '!') { try ops.append(ctx.allocator, UnaryOpEntry{ op: .LogicalNot, span: ts.span }); pushed = true; }
                    else if (c == '~') { try ops.append(ctx.allocator, UnaryOpEntry{ op: .BitwiseNot, span: ts.span }); pushed = true; }
                    else if (c == '*') { try ops.append(ctx.allocator, UnaryOpEntry{ op: .Deref, span: ts.span }); pushed = true; }
                    else if (c == '&') { try ops.append(ctx.allocator, UnaryOpEntry{ op: .AddrOf, span: ts.span }); pushed = true; }
                },
                else => {},
            }
            if (!pushed) {
                expr = try _.singularExpression(lexer, ctx, ts);
                break;
            }
        }

        let i: usize = ops.items.len;
        while (i > 0) {
            i -= 1;
            const entry = ops.items[i];
            const node: Expression = switch (entry.op) {
                .Negate => .Unary { op: .Negate, expr: expr },
                .LogicalNot => .Unary { op: .LogicalNot, expr: expr },
                .BitwiseNot => .Unary { op: .BitwiseNot, expr: expr },
                .Deref => .Deref(expr),
                .AddrOf => .AddrOf(expr),
            };
            expr = try ctx.appendExpr(node, lexer.spanWithStart(entry.span));
        }

        _.popRule();
        return expr;
    }

    fn lhsExpression(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        initial_token: TokenSpan?,
        expected_token: ExpectedToken,
    ): Handle(Expression)! {
        try _.enterRecursion();
        defer _.leaveRecursion();

        try _.pushRuleSpan(.LhsExpr, lexer);
        const ts = if (initial_token != null) initial_token.? else try lexer.next();

        let expr: Handle(Expression) = Handle(Expression).fromUsize(0);
        if (ts.token.eql(.Operation('*'))) {
            const inner = try _.lhsExpression(lexer, ctx, null, .LhsExpression);
            expr = try ctx.appendExpr(.Deref(inner), _.peekRuleSpan(lexer));
        } else if (ts.token.eql(.Operation('&'))) {
            const inner = try _.lhsExpression(lexer, ctx, null, .LhsExpression);
            expr = try ctx.appendExpr(.AddrOf(inner), _.peekRuleSpan(lexer));
        } else if (ts.token.eql(.Paren('('))) {
            const inner = try _.lhsExpression(lexer, ctx, null, .LhsExpression);
            try lexer.expect(.Paren(')'));
            expr = try _.componentOrSwizzleSpecifier(ts.span, lexer, ctx, inner);
        } else {
            switch (ts.token) {
                .Word(word) => {
                    const ie = try _.identExpr(word, ts.span, ctx);
                    const base = try ctx.appendExpr(.Ident(TemplateElaboratedIdent.simple(ie, ts.span)), ts.span);
                    expr = try _.componentOrSwizzleSpecifier(ts.span, lexer, ctx, base);
                },
                else => return _.fail(.Unexpected { span: ts.span, expected: expected_token }),
            }
        }

        _.popRule();
        return expr;
    }

    fn multiplicativeExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.unaryExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            let op_opt: BinaryOperator? = null;
            switch (pk.token) {
                .Operation(c) => {
                    if (c == '*') op_opt = .Multiply;
                    else if (c == '/') op_opt = .Divide;
                    else if (c == '%') op_opt = .Modulo;
                },
                else => {},
            }
            if (op_opt == null) break;
            * = try lexer.next();
            const right = try _.unaryExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: op_opt.?, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn additiveExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.multiplicativeExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            let op_opt: BinaryOperator? = null;
            switch (pk.token) {
                .Operation(c) => {
                    if (c == '+') op_opt = .Add;
                    else if (c == '-') op_opt = .Subtract;
                },
                else => {},
            }
            if (op_opt == null) break;
            * = try lexer.next();
            const right = try _.multiplicativeExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: op_opt.?, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn shiftExpression(*_, lexer: *Lexer, ctx: *ParsingContext, in_generic: bool): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.additiveExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            let op_opt: BinaryOperator? = null;
            switch (pk.token) {
                .ShiftOperation(c) => {
                    if (c == '<') op_opt = .ShiftLeft;
                    else if (c == '>' && !in_generic) op_opt = .ShiftRight;
                },
                else => {},
            }
            if (op_opt == null) break;
            * = try lexer.next();
            const right = try _.additiveExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: op_opt.?, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn relationalExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const enclosing = _.raceRules(.GenericExpr, .EnclosedExpr);
        const in_generic = enclosing != null && enclosing.? == .GenericExpr;
        const start = lexer.startByteOffset();
        let acc = try _.shiftExpression(lexer, ctx, in_generic);
        while (true) {
            const pk = try lexer.peek();
            let op_opt: BinaryOperator? = null;
            switch (pk.token) {
                .LogicalOperation(c) => {
                    if (c == '<') op_opt = .LessEqual;
                    else if (c == '>' && !in_generic) op_opt = .GreaterEqual;
                },
                .Paren(c) => {
                    if (!in_generic) {
                        if (c == '<') op_opt = .Less;
                        else if (c == '>') op_opt = .Greater;
                    }
                },
                else => {},
            }
            if (op_opt == null) break;
            * = try lexer.next();
            const right = try _.shiftExpression(lexer, ctx, in_generic);
            acc = try ctx.appendExpr(.Binary { op: op_opt.?, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn equalityExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.relationalExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            let op_opt: BinaryOperator? = null;
            switch (pk.token) {
                .LogicalOperation(c) => {
                    if (c == '=') op_opt = .Equal;
                    else if (c == '!') op_opt = .NotEqual;
                },
                else => {},
            }
            if (op_opt == null) break;
            * = try lexer.next();
            const right = try _.relationalExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: op_opt.?, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn bitwiseAndExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.equalityExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            if (!pk.token.eql(.Operation('&'))) break;
            * = try lexer.next();
            const right = try _.equalityExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: .And, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn exclusiveOrExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.bitwiseAndExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            if (!pk.token.eql(.Operation('^'))) break;
            * = try lexer.next();
            const right = try _.bitwiseAndExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: .ExclusiveOr, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn inclusiveOrExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.exclusiveOrExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            if (!pk.token.eql(.Operation('|'))) break;
            * = try lexer.next();
            const right = try _.exclusiveOrExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: .InclusiveOr, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn logicalAndExpression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        const start = lexer.startByteOffset();
        let acc = try _.inclusiveOrExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            if (!pk.token.eql(.LogicalOperation('&'))) break;
            * = try lexer.next();
            const right = try _.inclusiveOrExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: .LogicalAnd, left: acc, right: right }, lexer.spanFrom(start));
        }
        return acc;
    }

    fn expression(*_, lexer: *Lexer, ctx: *ParsingContext): Handle(Expression)! {
        try _.enterRecursion();
        defer _.leaveRecursion();

        try _.pushRuleSpan(.GeneralExpr, lexer);
        const start = lexer.startByteOffset();
        let acc = try _.logicalAndExpression(lexer, ctx);
        while (true) {
            const pk = try lexer.peek();
            if (!pk.token.eql(.LogicalOperation('|'))) break;
            * = try lexer.next();
            const right = try _.logicalAndExpression(lexer, ctx);
            acc = try ctx.appendExpr(.Binary { op: .LogicalOr, left: acc, right: right }, lexer.spanFrom(start));
        }
        _.popRule();
        return acc;
    }

    // ========================================================================
    // Statements
    // ========================================================================

    fn optionallyTypedIdent(*_, lexer: *Lexer, ctx: *ParsingContext): OptTypedIdent! {
        const ident = try lexer.nextIdent();
        const ty = if (try lexer.nextIf(.Separator(':'))) try _.typeSpecifier(lexer, ctx) else null;
        return OptTypedIdent{ ident: ident, ty: ty };
    }

    fn variableUpdatingStatement(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        blk: *Block,
        ts: TokenSpan,
        expected_token: ExpectedToken,
    ): void! {
        if (ts.token.eql(.Word("_"))) {
            try lexer.expect(.Operation('='));
            const expr = try _.expression(lexer, ctx);
            try blk.push(ctx.allocator, Statement.new(.Phony(expr), lexer.spanWithStart(ts.span)));
            return;
        }

        const target = try _.lhsExpression(lexer, ctx, ts, expected_token);
        const op_ts = try lexer.next();

        if (op_ts.token.eql(.Operation('='))) {
            const val = try _.expression(lexer, ctx);
            try blk.push(ctx.allocator, Statement.new(.Assign { target: target, op: null, value: val }, lexer.spanWithStart(ts.span)));
            return;
        }
        if (op_ts.token.eql(.IncrementOperation)) {
            try blk.push(ctx.allocator, Statement.new(.Increment(target), lexer.spanWithStart(ts.span)));
            return;
        }
        if (op_ts.token.eql(.DecrementOperation)) {
            try blk.push(ctx.allocator, Statement.new(.Decrement(target), lexer.spanWithStart(ts.span)));
            return;
        }
        switch (op_ts.token) {
            .AssignmentOperation(c) => {
                const bop = mapCompoundAssignOp(c);
                if (bop == null) return _.fail(.Unexpected { span: op_ts.span, expected: .Assignment });
                const val = try _.expression(lexer, ctx);
                try blk.push(ctx.allocator, Statement.new(.Assign { target: target, op: bop, value: val }, lexer.spanWithStart(ts.span)));
                return;
            },
            else => return _.fail(.Unexpected { span: op_ts.span, expected: .Assignment }),
        }
    }

    fn maybeFuncCallStatement(*_, lexer: *Lexer, ctx: *ParsingContext, blk: *Block, ts: TokenSpan): bool! {
        let word: string = "";
        let is_word = false;
        switch (ts.token) { .Word(w) => { word = w; is_word = true; }, else => {} }
        if (!is_word) return false;

        let ident = try _.templateElaboratedIdent(word, ts.span, lexer, ctx);
        const pk = try lexer.peek();
        if (!ident.hasTemplateArgs() && !pk.token.eql(.Paren('('))) {
            ident.deinit(ctx.allocator);
            return false;
        }

        try _.pushRuleSpan(.SingularExpr, lexer);
        const call_args = try _.arguments(lexer, ctx);
        try blk.push(ctx.allocator, Statement.new(.Call(CallPhrase{ function: ident, arguments: call_args }), lexer.spanWithStart(ts.span)));
        _.popRule();
        return true;
    }

    fn funcCallOrVariableUpdatingStatement(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        blk: *Block,
        ts: TokenSpan,
        expected_token: ExpectedToken,
    ): void! {
        if (!(try _.maybeFuncCallStatement(lexer, ctx, blk, ts))) {
            try _.variableUpdatingStatement(lexer, ctx, blk, ts, expected_token);
        }
    }

    fn variableOrValueOrFuncCallOrVariableUpdatingStatement(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        blk: *Block,
        ts: TokenSpan,
        expected_token: ExpectedToken,
    ): void! {
        if (ts.token.eql(.Word("let"))) {
            const oti = try _.optionallyTypedIdent(lexer, ctx);
            try lexer.expect(.Operation('='));
            const init_expr = try _.expression(lexer, ctx);
            const handle = try ctx.declareLocal(_, oti.ident);
            try blk.push(ctx.allocator, Statement.new(.LocalDecl(.Let(Let{
                name: oti.ident, ty: oti.ty, init: init_expr, handle: handle,
            })), lexer.spanWithStart(ts.span)));
            return;
        }
        if (ts.token.eql(.Word("const"))) {
            const oti = try _.optionallyTypedIdent(lexer, ctx);
            try lexer.expect(.Operation('='));
            const init_expr = try _.expression(lexer, ctx);
            const handle = try ctx.declareLocal(_, oti.ident);
            try blk.push(ctx.allocator, Statement.new(.LocalDecl(.Const(LocalConst{
                name: oti.ident, ty: oti.ty, init: init_expr, handle: handle,
            })), lexer.spanWithStart(ts.span)));
            return;
        }
        if (ts.token.eql(.Word("var"))) {
            if (try lexer.nextIf(.TemplateArgsStart)) {
                const space_tok = try lexer.nextIdentWithSpan();
                if (!std.mem.eql(u8, space_tok.word, "function")) {
                    return _.fail(.InvalidLocalVariableAddressSpace(space_tok.span));
                }
                try lexer.expect(.TemplateArgsEnd);
            }
            const oti = try _.optionallyTypedIdent(lexer, ctx);
            const init_expr = if (try lexer.nextIf(.Operation('='))) try _.expression(lexer, ctx) else null;
            const handle = try ctx.declareLocal(_, oti.ident);
            try blk.push(ctx.allocator, Statement.new(.LocalDecl(.Var(LocalVariable{
                name: oti.ident, ty: oti.ty, init: init_expr, handle: handle,
            })), lexer.spanWithStart(ts.span)));
            return;
        }
        try _.funcCallOrVariableUpdatingStatement(lexer, ctx, blk, ts, expected_token);
    }

    fn parseIfStatement(*_, lexer: *Lexer, ctx: *ParsingContext, brace_nesting_level: u8): StatementKind! {
        const condition = try _.expression(lexer, ctx);
        const accept = (try _.block(lexer, ctx, brace_nesting_level)).block;

        let elsif_stack = std.ArrayListUnmanaged(ElsifEntry).empty;
        defer elsif_stack.deinit(ctx.allocator);

        let elseif_span_start = lexer.startByteOffset();
        let reject = Block.init();

        while (true) {
            if (!(try lexer.nextIf(.Word("else")))) break;
            if (!(try lexer.nextIf(.Word("if")))) {
                reject = (try _.block(lexer, ctx, brace_nesting_level)).block;
                break;
            }
            const other_cond = try _.expression(lexer, ctx);
            const other_blk = try _.block(lexer, ctx, brace_nesting_level);
            try elsif_stack.append(ctx.allocator, ElsifEntry{
                span_start: elseif_span_start, condition: other_cond, accept: other_blk.block,
            });
            elseif_span_start = lexer.startByteOffset();
        }

        let i: usize = elsif_stack.items.len;
        while (i > 0) {
            i -= 1;
            const entry = elsif_stack.items[i];
            let wrapper = Block.init();
            try wrapper.push(ctx.allocator, Statement.new(.If {
                condition: entry.condition, accept: entry.accept, reject: reject,
            }, lexer.spanFrom(entry.span_start)));
            reject = wrapper;
        }

        return .If { condition: condition, accept: accept, reject: reject };
    }

    fn parseSwitchStatement(*_, lexer: *Lexer, ctx: *ParsingContext, brace_nesting_level: u8): StatementKind! {
        const selector = try _.expression(lexer, ctx);
        const brace_span = try lexer.expectSpan(.Paren('{'));
        const nested_level = try _.increaseBraceNesting(brace_nesting_level, brace_span);

        let cases = std.ArrayListUnmanaged(SwitchCase).empty;
        errdefer {
            for (*c of cases.items) c.deinit(ctx.allocator);
            cases.deinit(ctx.allocator);
        }

        while (true) {
            const ts = try lexer.next();
            if (ts.token.eql(.Word("case"))) {
                let last_val: SwitchValue = .Default;
                while (true) {
                    const sv = try _.parseSwitchValue(lexer, ctx);
                    if (try lexer.nextIf(.Separator(','))) {
                        const pk = try lexer.peek();
                        if (pk.token.eql(.Separator(':')) || isStartOfCompoundStatement(pk.token)) {
                            last_val = sv;
                            break;
                        }
                        try cases.append(ctx.allocator, SwitchCase{ value: sv, body: Block.init(), fall_through: true });
                    } else {
                        last_val = sv;
                        break;
                    }
                }
                * = try lexer.nextIf(.Separator(':'));
                const body_res = try _.block(lexer, ctx, nested_level);
                try cases.append(ctx.allocator, SwitchCase{ value: last_val, body: body_res.block, fall_through: false });
            } else if (ts.token.eql(.Word("default"))) {
                * = try lexer.nextIf(.Separator(':'));
                const body_res = try _.block(lexer, ctx, nested_level);
                try cases.append(ctx.allocator, SwitchCase{ value: .Default, body: body_res.block, fall_through: false });
            } else if (ts.token.eql(.Paren('}'))) {
                break;
            } else {
                return _.fail(.Unexpected { span: ts.span, expected: .SwitchItem });
            }
        }

        return .Switch { selector: selector, cases: cases };
    }

    fn parseLoopStatement(*_, lexer: *Lexer, ctx: *ParsingContext, brace_nesting_level: u8): StatementKind! {
        let body = Block.init();
        errdefer body.deinit(ctx.allocator);
        let continuing = Block.init();
        errdefer continuing.deinit(ctx.allocator);
        let break_if: Handle(Expression)? = null;

        const brace_span = try lexer.expectSpan(.Paren('{'));
        const nested_level = try _.increaseBraceNesting(brace_nesting_level, brace_span);

        try ctx.local_table.pushScope(ctx.allocator);
        defer ctx.local_table.popScope();

        while (true) {
            if (try lexer.nextIf(.Word("continuing"))) {
                const cont_brace = try lexer.expectSpan(.Paren('{'));
                const cont_level = try _.increaseBraceNesting(nested_level, cont_brace);
                try ctx.local_table.pushScope(ctx.allocator);
                defer ctx.local_table.popScope();

                while (true) {
                    if (try lexer.nextIf(.Word("break"))) {
                        try lexer.expect(.Word("if"));
                        break_if = try _.expression(lexer, ctx);
                        try lexer.expect(.Separator(';'));
                        try lexer.expect(.Paren('}'));
                        break;
                    }
                    if (try lexer.nextIf(.Paren('}'))) break;
                    try _.statement(lexer, ctx, &continuing, cont_level);
                }
                try lexer.expect(.Paren('}'));
                break;
            }
            if (try lexer.nextIf(.Paren('}'))) break;
            try _.statement(lexer, ctx, &body, nested_level);
        }

        return .Loop { body: body, continuing: continuing, break_if: break_if };
    }

    fn parseWhileStatement(*_, lexer: *Lexer, ctx: *ParsingContext, brace_nesting_level: u8): StatementKind! {
        let body = Block.init();
        errdefer body.deinit(ctx.allocator);

        const cond_start = lexer.currentByteOffset();
        const condition = try _.expression(lexer, ctx);
        const cond_span = Span.fromRange(cond_start, lexer.currentByteOffset());

        let reject = Block.init();
        try reject.push(ctx.allocator, Statement.new(.Break, cond_span));
        try body.push(ctx.allocator, Statement.new(.If { condition: condition, accept: Block.init(), reject: reject }, cond_span));

        const inner_res = try _.block(lexer, ctx, brace_nesting_level);
        try body.push(ctx.allocator, Statement.new(.Block(inner_res.block), inner_res.span));

        return .Loop { body: body, continuing: Block.init(), break_if: null };
    }

    fn parseForStatement(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        outer_block: *Block,
        brace_nesting_level: u8,
    ): StatementKind! {
        try lexer.expect(.Paren('('));
        try ctx.local_table.pushScope(ctx.allocator);
        defer ctx.local_table.popScope();

        if (!(try lexer.nextIf(.Separator(';')))) {
            const init_tok = try lexer.next();
            try _.variableOrValueOrFuncCallOrVariableUpdatingStatement(lexer, ctx, outer_block, init_tok, .ForInit);
            try lexer.expect(.Separator(';'));
        }

        let body = Block.init();
        errdefer body.deinit(ctx.allocator);
        if (!(try lexer.nextIf(.Separator(';')))) {
            const cond_start = lexer.currentByteOffset();
            const condition = try _.expression(lexer, ctx);
            try lexer.expect(.Separator(';'));
            const cond_span = Span.fromRange(cond_start, lexer.currentByteOffset());

            let reject = Block.init();
            try reject.push(ctx.allocator, Statement.new(.Break, cond_span));
            try body.push(ctx.allocator, Statement.new(.If { condition: condition, accept: Block.init(), reject: reject }, cond_span));
        }

        let continuing = Block.init();
        errdefer continuing.deinit(ctx.allocator);
        if (!(try lexer.nextIf(.Paren(')')))) {
            const upd_tok = try lexer.next();
            try _.funcCallOrVariableUpdatingStatement(lexer, ctx, &continuing, upd_tok, .ForUpdate);
            try lexer.expect(.Paren(')'));
        }

        const inner_res = try _.block(lexer, ctx, brace_nesting_level);
        try body.push(ctx.allocator, Statement.new(.Block(inner_res.block), inner_res.span));

        return .Loop { body: body, continuing: continuing, break_if: null };
    }

    fn statement(*_, lexer: *Lexer, ctx: *ParsingContext, blk: *Block, brace_nesting_level: u8): void! {
        try _.enterRecursion();
        defer _.leaveRecursion();
        try _.pushRuleSpan(.Statement, lexer);

        const pk = try lexer.peek();
        if (isStartOfCompoundStatement(pk.token)) {
            const inner_res = try _.block(lexer, ctx, brace_nesting_level);
            try blk.push(ctx.allocator, Statement.new(.Block(inner_res.block), inner_res.span));
            _.popRule();
            return;
        }

        const ts = try lexer.next();
        if (ts.token.eql(.Separator(';'))) {
            _.popRule();
            return;
        }

        let kind: StatementKind = .Break;
        if (ts.token.eql(.Word("return"))) {
            const next_pk = try lexer.peek();
            const val = if (!next_pk.token.eql(.Separator(';'))) try _.expression(lexer, ctx) else null;
            try lexer.expect(.Separator(';'));
            kind = .Return { value: val };
        } else if (ts.token.eql(.Word("if"))) {
            kind = try _.parseIfStatement(lexer, ctx, brace_nesting_level);
        } else if (ts.token.eql(.Word("switch"))) {
            kind = try _.parseSwitchStatement(lexer, ctx, brace_nesting_level);
        } else if (ts.token.eql(.Word("loop"))) {
            kind = try _.parseLoopStatement(lexer, ctx, brace_nesting_level);
        } else if (ts.token.eql(.Word("while"))) {
            kind = try _.parseWhileStatement(lexer, ctx, brace_nesting_level);
        } else if (ts.token.eql(.Word("for"))) {
            kind = try _.parseForStatement(lexer, ctx, blk, brace_nesting_level);
        } else if (ts.token.eql(.Word("break"))) {
            const next_pk = try lexer.peek();
            if (next_pk.token.eql(.Word("if"))) return _.fail(.InvalidBreakIf(ts.span.until(next_pk.span)));
            try lexer.expect(.Separator(';'));
            kind = .Break;
        } else if (ts.token.eql(.Word("continue"))) {
            try lexer.expect(.Separator(';'));
            kind = .Continue;
        } else if (ts.token.eql(.Word("discard"))) {
            try lexer.expect(.Separator(';'));
            kind = .Kill;
        } else if (ts.token.eql(.Word("const_assert"))) {
            const has_paren = try lexer.nextIf(.Paren('('));
            const cond = try _.expression(lexer, ctx);
            if (has_paren) try lexer.expect(.Paren(')'));
            try lexer.expect(.Separator(';'));
            kind = .ConstAssert(cond);
        } else {
            try _.variableOrValueOrFuncCallOrVariableUpdatingStatement(lexer, ctx, blk, ts, .Statement);
            try lexer.expect(.Separator(';'));
            _.popRule();
            return;
        }

        try blk.push(ctx.allocator, Statement.new(kind, _.popRuleSpan(lexer)));
    }

    fn block(*_, lexer: *Lexer, ctx: *ParsingContext, brace_nesting_level: u8): BlockSpan! {
        try _.pushRuleSpan(.Block, lexer);
        try ctx.local_table.pushScope(ctx.allocator);
        defer ctx.local_table.popScope();

        let diag_filters = DiagnosticFilterMap.init();
        defer diag_filters.deinit(ctx.allocator);

        try _.pushRuleSpan(.Attribute, lexer);
        while (try lexer.nextIf(.Attribute)) {
            const attr_id = try lexer.nextIdentWithSpan();
            const dk = DirectiveKind.fromIdent(attr_id.word);
            if (dk != null && dk.? == .Diagnostic) {
                const filter = try _.parseDiagnosticFilter(lexer);
                try diag_filters.add(ctx.allocator, _, filter, _.peekRuleSpan(lexer), .Yes);
            } else {
                return _.fail(.Unexpected { span: attr_id.span, expected: .DiagnosticAttribute });
            }
        }
        _.popRule();

        if (!diag_filters.isEmpty()) {
            return _.fail(.DiagnosticAttributeNotSupported { on_what: .Other, span: diag_filters.firstSpan() });
        }

        const brace_span = try lexer.expectSpan(.Paren('{'));
        const nested_level = try _.increaseBraceNesting(brace_nesting_level, brace_span);

        let blk = Block.init();
        errdefer blk.deinit(ctx.allocator);
        while (!(try lexer.nextIf(.Paren('}')))) {
            try _.statement(lexer, ctx, &blk, nested_level);
        }

        return BlockSpan{ block: blk, span: _.popRuleSpan(lexer) };
    }

    // ========================================================================
    // Global Declarations (struct, alias, const, override, var, fn, const_assert)
    // ========================================================================

    fn varyingBinding(*_, lexer: *Lexer, ctx: *ParsingContext): Binding?! {
        let bp = BindingParser.init();
        try _.pushRuleSpan(.Attribute, lexer);
        while (try lexer.nextIf(.Attribute)) {
            const attr_id = try lexer.nextIdentWithSpan();
            try bp.parse(_, lexer, attr_id.word, attr_id.span, ctx);
        }
        return try bp.finish(_, _.popRuleSpan(lexer));
    }

    fn variableDecl(*_, lexer: *Lexer, ctx: *ParsingContext): GlobalVariable! {
        try _.pushRuleSpan(.VariableDecl, lexer);
        const tlist = try _.maybeTemplateList(lexer, ctx);
        const oti = try _.optionallyTypedIdent(lexer, ctx);
        const init_expr = if (try lexer.nextIf(.Operation('='))) try _.expression(lexer, ctx) else null;
        try lexer.expect(.Separator(';'));
        _.popRule();

        return GlobalVariable{
            name: oti.ident,
            template_list: tlist.list,
            binding: null,
            ty: oti.ty,
            init: init_expr,
            doc_comments: std.ArrayListUnmanaged(string).empty,
            memory_decorations: MemoryDecorations.EMPTY,
        };
    }

    fn structBody(*_, lexer: *Lexer, ctx: *ParsingContext): std.ArrayListUnmanaged(StructMember)! {
        let members = std.ArrayListUnmanaged(StructMember).empty;
        errdefer {
            for (*m of members.items) m.deinit(ctx.allocator);
            members.deinit(ctx.allocator);
        }

        try lexer.expect(.Paren('{'));
        let ready = true;
        while (!(try lexer.nextIf(.Paren('}')))) {
            if (!ready) {
                const bad = try lexer.next();
                return _.fail(.Unexpected { span: bad.span, expected: .Separator(',') });
            }

            const docs = try lexer.accumulateDocComments(ctx.allocator);
            let size_attr = ParsedAttribute(Handle(Expression)).init();
            let align_attr = ParsedAttribute(Handle(Expression)).init();

            try _.pushRuleSpan(.Attribute, lexer);
            let bp = BindingParser.init();
            while (try lexer.nextIf(.Attribute)) {
                const attr_id = try lexer.nextIdentWithSpan();
                if (std.mem.eql(u8, attr_id.word, "size")) {
                    try lexer.expect(.Paren('('));
                    const expr = try _.expression(lexer, ctx);
                    * = try lexer.nextIf(.Separator(','));
                    try lexer.expect(.Paren(')'));
                    try size_attr.set(_, expr, attr_id.span);
                } else if (std.mem.eql(u8, attr_id.word, "align")) {
                    try lexer.expect(.Paren('('));
                    const expr = try _.expression(lexer, ctx);
                    * = try lexer.nextIf(.Separator(','));
                    try lexer.expect(.Paren(')'));
                    try align_attr.set(_, expr, attr_id.span);
                } else {
                    try bp.parse(_, lexer, attr_id.word, attr_id.span, ctx);
                }
            }

            const binding = try bp.finish(_, _.popRuleSpan(lexer));
            const member_name = try lexer.nextIdent();
            try lexer.expect(.Separator(':'));
            const ty = try _.typeSpecifier(lexer, ctx);
            ready = try lexer.nextIf(.Separator(','));

            for (existing of members.items) {
                if (std.mem.eql(u8, existing.name.name, member_name.name)) {
                    return _.fail(.Redefinition { previous: existing.name.span, current: member_name.span });
                }
            }

            let sm = StructMember{
                name: member_name, ty: ty, binding: binding, size: size_attr.value, doc_comments: docs,
            };
            @field(sm, "align") = align_attr.value;
            try members.append(ctx.allocator, sm);
        }

        return members;
    }

    fn functionDecl(
        *_,
        allocator: std.mem.Allocator,
        lexer: *Lexer,
        diagnostic_filter_leaf: Handle(DiagnosticFilterNode)?,
        must_use: Span?,
        out: *TranslationUnit,
        dependencies: *DependencySet,
    ): Function! {
        try _.pushRuleSpan(.FunctionDecl, lexer);
        const fun_name = try lexer.nextIdent();

        let locals = Arena(Local).init();
        defer locals.deinit(allocator);
        let local_table = LocalScopeTable.init();
        defer local_table.deinit(allocator);

        let ctx = ParsingContext{
            allocator: allocator,
            expressions: &out.expressions,
            local_table: &local_table,
            locals: &locals,
            unresolved: dependencies,
        };

        try ctx.local_table.pushScope(allocator);
        defer ctx.local_table.popScope();
        ctx.local_table.reduceLookupScope();

        let args = std.ArrayListUnmanaged(FunctionArgument).empty;
        errdefer {
            for (*a of args.items) a.deinit(allocator);
            args.deinit(allocator);
        }

        try lexer.expect(.Paren('('));
        let ready = true;
        while (!(try lexer.nextIf(.Paren(')')))) {
            if (!ready) {
                const bad = try lexer.next();
                return _.fail(.Unexpected { span: bad.span, expected: .Separator(',') });
            }
            const binding = try _.varyingBinding(lexer, &ctx);
            const param_name = try lexer.nextIdent();
            try lexer.expect(.Separator(':'));
            const param_ty = try _.typeSpecifier(lexer, &ctx);
            const handle = try ctx.declareLocal(_, param_name);
            try args.append(allocator, FunctionArgument{
                name: param_name, ty: param_ty, binding: binding, handle: handle,
            });
            ready = try lexer.nextIf(.Separator(','));
        }

        let result: FunctionResult? = null;
        if (try lexer.nextIf(.Arrow)) {
            const ret_binding = try _.varyingBinding(lexer, &ctx);
            const ret_ty = try _.typeSpecifier(lexer, &ctx);
            result = FunctionResult{ ty: ret_ty, binding: ret_binding, must_use: must_use != null };
        } else if (mu_span := must_use) {
            return _.fail(.FunctionMustUseReturnsVoid { attr_span: mu_span, fn_span: _.peekRuleSpan(lexer) });
        }

        ctx.local_table.resetLookupScope();

        try lexer.expect(.Paren('{'));
        let body = Block.init();
        errdefer body.deinit(allocator);
        while (!(try lexer.nextIf(.Paren('}')))) {
            try _.statement(lexer, &ctx, &body, 1);
        }

        _.popRule();
        return Function{
            entry_point: null,
            name: fun_name,
            arguments: args,
            result: result,
            body: body,
            diagnostic_filter_leaf: diagnostic_filter_leaf,
            doc_comments: std.ArrayListUnmanaged(string).empty,
        };
    }

    fn ensureNoDiagAttrs(*_, pos: DiagnosticAttributeNotSupportedPosition, filters: *const DiagnosticFilterMap): void! {
        if (!filters.isEmpty()) {
            return _.fail(.DiagnosticAttributeNotSupported { on_what: pos, span: filters.firstSpan() });
        }
    }

    fn globalDecl(*_, allocator: std.mem.Allocator, lexer: *Lexer, out: *TranslationUnit): void! {
        let doc_comments = try lexer.accumulateDocComments(allocator);
        let docs_consumed = false;
        defer { if (!docs_consumed) doc_comments.deinit(allocator); }

        let binding: ResourceBinding? = null;
        let stage = ParsedAttribute(ShaderStage).init();
        let shader_stage_error_span = Span.UNDEFINED;
        let workgroup_size = ParsedAttribute([3](Handle(Expression)?)).init();
        let early_depth_test = ParsedAttribute(EarlyDepthTest).init();
        let bind_index = ParsedAttribute(Handle(Expression)).init();
        let bind_group = ParsedAttribute(Handle(Expression)).init();
        let id_attr = ParsedAttribute(Handle(Expression)).init();
        let payload = ParsedAttribute(Ident).init();
        let incoming_payload = ParsedAttribute(Ident).init();
        let mesh_output = ParsedAttribute(Ident).init();
        let must_use = ParsedAttribute(Span).init();
        let memory_decorations = MemoryDecorations.EMPTY;

        let dependencies = DependencySet.init();
        let deps_consumed = false;
        defer { if (!deps_consumed) dependencies.deinit(allocator); }

        let dummy_locals = Arena(Local).init();
        defer dummy_locals.deinit(allocator);
        let dummy_table = LocalScopeTable.init();
        defer dummy_table.deinit(allocator);

        let ctx = ParsingContext{
            allocator: allocator,
            expressions: &out.expressions,
            local_table: &dummy_table,
            locals: &dummy_locals,
            unresolved: &dependencies,
        };

        let diag_filters = DiagnosticFilterMap.init();
        defer diag_filters.deinit(allocator);

        try _.pushRuleSpan(.Attribute, lexer);
        while (try lexer.nextIf(.Attribute)) {
            const attr_id = try lexer.nextIdentWithSpan();
            const dk = DirectiveKind.fromIdent(attr_id.word);
            if (dk != null && dk.? == .Diagnostic) {
                const filter = try _.parseDiagnosticFilter(lexer);
                try diag_filters.add(allocator, _, filter, _.peekRuleSpan(lexer), .Yes);
                continue;
            }
            try _.parseGlobalAttribute(
                lexer, &ctx, attr_id.word, attr_id.span,
                &stage, &shader_stage_error_span, &workgroup_size, &early_depth_test,
                &bind_index, &bind_group, &id_attr, &payload, &incoming_payload,
                &mesh_output, &must_use, &memory_decorations,
            );
        }

        const attrib_span = _.popRuleSpan(lexer);
        if (bind_group.value != null && bind_index.value != null) {
            binding = ResourceBinding{ group: bind_group.value.?, binding: bind_index.value.? };
        } else if (bind_group.value != null) {
            return _.fail(.MissingAttribute { name: "binding", span: attrib_span });
        } else if (bind_index.value != null) {
            return _.fail(.MissingAttribute { name: "group", span: attrib_span });
        }

        const start = lexer.startByteOffset();
        const ts = try lexer.next();
        if (ts.token.isEnd()) return;
        switch (ts.token) {
            .UnterminatedBlockComment => return _.fail(.UnterminatedBlockComment(ts.span)),
            else => {},
        }

        let kind_opt: GlobalDeclKind? = null;
        if (ts.token.eql(.Separator(';'))) {
            try _.ensureNoDiagAttrs(.SemicolonInModulePosition, &diag_filters);
        } else if (ts.token.eql(.Word("struct"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            const struct_name = try lexer.nextIdent();
            const members = try _.structBody(lexer, &ctx);
            docs_consumed = true;
            kind_opt = .Struct(Struct{ name: struct_name, members: members, doc_comments: doc_comments });
        } else if (ts.token.eql(.Word("alias"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            const alias_name = try lexer.nextIdent();
            try lexer.expect(.Operation('='));
            const ty = try _.typeSpecifier(lexer, &ctx);
            try lexer.expect(.Separator(';'));
            kind_opt = .Type(TypeAlias{ name: alias_name, ty: ty });
        } else if (ts.token.eql(.Word("const"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            const oti = try _.optionallyTypedIdent(lexer, &ctx);
            try lexer.expect(.Operation('='));
            const init_expr = try _.expression(lexer, &ctx);
            try lexer.expect(.Separator(';'));
            docs_consumed = true;
            kind_opt = .Const(Const{ name: oti.ident, ty: oti.ty, init: init_expr, doc_comments: doc_comments });
        } else if (ts.token.eql(.Word("override"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            const oti = try _.optionallyTypedIdent(lexer, &ctx);
            const init_expr = if (try lexer.nextIf(.Operation('='))) try _.expression(lexer, &ctx) else null;
            try lexer.expect(.Separator(';'));
            kind_opt = .Override(Override{ name: oti.ident, id: id_attr.value, ty: oti.ty, init: init_expr });
        } else if (ts.token.eql(.Word("var"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            let gv = try _.variableDecl(lexer, &ctx);
            gv.binding = binding;
            binding = null;
            docs_consumed = true;
            gv.doc_comments = doc_comments;
            gv.memory_decorations = memory_decorations;
            kind_opt = .Var(gv);
        } else if (ts.token.eql(.Word("fn"))) {
            const diag_leaf = try Parser.writeDiagnosticFilters(
                allocator, &out.diagnostic_filters, &diag_filters, out.diagnostic_filter_leaf,
            );
            let func = try _.functionDecl(allocator, lexer, diag_leaf, must_use.value, out, &dependencies);
            if (st := stage.value) {
                if (st.computeLike() && workgroup_size.value == null) {
                    func.deinit(allocator);
                    return _.fail(.MissingWorkgroupSize(shader_stage_error_span));
                }
                if ((st == .AnyHit || st == .ClosestHit || st == .Miss) && incoming_payload.value == null) {
                    func.deinit(allocator);
                    return _.fail(.MissingAttribute { name: "incoming_payload", span: shader_stage_error_span });
                }
                func.entry_point = EntryPoint{
                    stage: st,
                    early_depth_test: early_depth_test.value,
                    workgroup_size: workgroup_size.value,
                    mesh_output_variable: mesh_output.value,
                    task_payload: payload.value,
                    ray_incoming_payload: incoming_payload.value,
                };
            }
            docs_consumed = true;
            func.doc_comments = doc_comments;
            kind_opt = .Fn(func);
        } else if (ts.token.eql(.Word("const_assert"))) {
            try _.ensureNoDiagAttrs(.Other, &diag_filters);
            const has_paren = try lexer.nextIf(.Paren('('));
            const cond = try _.expression(lexer, &ctx);
            if (has_paren) try lexer.expect(.Paren(')'));
            try lexer.expect(.Separator(';'));
            kind_opt = .ConstAssert(cond);
        } else {
            switch (ts.token) {
                .Word(w) => {
                    if (DirectiveKind.fromIdent(w) != null) return _.fail(.DirectiveAfterFirstGlobalDecl(ts.span));
                },
                else => {},
            }
            return _.fail(.Unexpected { span: ts.span, expected: .GlobalItem });
        }

        if (mu_span := must_use.value) {
            let is_fn = false;
            if (k := kind_opt) {
                switch (k) { .Fn => { is_fn = true; }, else => {} }
            }
            if (!is_fn) return _.fail(.FunctionMustUseOnNonFunction(mu_span));
        }

        if (k := kind_opt) {
            deps_consumed = true;
            * = try out.decls.append(allocator, GlobalDecl.init(k, dependencies), lexer.spanFrom(start));
        }
        if (_.rules.items.len != 0) return _.fail(.Internal("rule stack is not empty at end of global declaration"));
        if (binding != null) return _.fail(.Internal("resource binding attribute attached to non-var declaration"));
    }

    fn parseGlobalAttribute(
        *_,
        lexer: *Lexer,
        ctx: *ParsingContext,
        attr_name: string,
        name_span: Span,
        stage: *ParsedAttribute(ShaderStage),
        shader_stage_error_span: *Span,
        workgroup_size: *ParsedAttribute([3](Handle(Expression)?)),
        early_depth_test: *ParsedAttribute(EarlyDepthTest),
        bind_index: *ParsedAttribute(Handle(Expression)),
        bind_group: *ParsedAttribute(Handle(Expression)),
        id_attr: *ParsedAttribute(Handle(Expression)),
        payload: *ParsedAttribute(Ident),
        incoming_payload: *ParsedAttribute(Ident),
        mesh_output: *ParsedAttribute(Ident),
        must_use: *ParsedAttribute(Span),
        memory_decorations: *MemoryDecorations,
    ): void! {
        if (std.mem.eql(u8, attr_name, "binding")) {
            try lexer.expect(.Paren('('));
            try bind_index.set(_, try _.expression(lexer, ctx), name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "group")) {
            try lexer.expect(.Paren('('));
            try bind_group.set(_, try _.expression(lexer, ctx), name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "id")) {
            try lexer.expect(.Paren('('));
            try id_attr.set(_, try _.expression(lexer, ctx), name_span);
            * = try lexer.nextIf(.Separator(','));
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "vertex")) { try stage.set(_, .Vertex, name_span); return; }
        if (std.mem.eql(u8, attr_name, "fragment")) { try stage.set(_, .Fragment, name_span); return; }
        if (std.mem.eql(u8, attr_name, "compute")) {
            try stage.set(_, .Compute, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "task")) {
            try lexer.requireEnableExtension(.WgpuMeshShader, name_span);
            try stage.set(_, .Task, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "mesh")) {
            try lexer.requireEnableExtension(.WgpuMeshShader, name_span);
            try stage.set(_, .Mesh, name_span);
            shader_stage_error_span.* = name_span;
            try lexer.expect(.Paren('('));
            const mo = try lexer.nextIdentWithSpan();
            try mesh_output.set(_, Ident.new(mo.word, mo.span), name_span);
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "ray_generation")) {
            try lexer.requireEnableExtension(.WgpuRayTracingPipeline, name_span);
            try stage.set(_, .RayGeneration, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "any_hit")) {
            try lexer.requireEnableExtension(.WgpuRayTracingPipeline, name_span);
            try stage.set(_, .AnyHit, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "closest_hit")) {
            try lexer.requireEnableExtension(.WgpuRayTracingPipeline, name_span);
            try stage.set(_, .ClosestHit, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "miss")) {
            try lexer.requireEnableExtension(.WgpuRayTracingPipeline, name_span);
            try stage.set(_, .Miss, name_span);
            shader_stage_error_span.* = name_span;
            return;
        }
        if (std.mem.eql(u8, attr_name, "payload")) {
            try lexer.requireEnableExtension(.WgpuMeshShader, name_span);
            try lexer.expect(.Paren('('));
            const p = try lexer.nextIdentWithSpan();
            try payload.set(_, Ident.new(p.word, p.span), name_span);
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "incoming_payload")) {
            try lexer.requireEnableExtension(.WgpuRayTracingPipeline, name_span);
            try lexer.expect(.Paren('('));
            const ip = try lexer.nextIdentWithSpan();
            try incoming_payload.set(_, Ident.new(ip.word, ip.span), name_span);
            try lexer.expect(.Paren(')'));
            return;
        }
        if (std.mem.eql(u8, attr_name, "workgroup_size")) {
            try lexer.expect(.Paren('('));
            let wg: [3](Handle(Expression)?) = [null, null, null];
            let dim: usize = 0;
            while (dim < 3) {
                wg[dim] = try _.expression(lexer, ctx);
                const sep = try lexer.next();
                if (sep.token.eql(.Paren(')'))) break;
                if (sep.token.eql(.Separator(','))) {
                    if (try lexer.nextIf(.Paren(')'))) break;
                    dim += 1;
                    continue;
                }
                return _.fail(.Unexpected { span: sep.span, expected: .WorkgroupSizeSeparator });
            }
            try workgroup_size.set(_, wg, name_span);
            return;
        }
        if (std.mem.eql(u8, attr_name, "early_depth_test")) {
            try lexer.expect(.Paren('('));
            const ed = try lexer.nextIdentWithSpan();
            let val: EarlyDepthTest = .Force;
            if (!std.mem.eql(u8, ed.word, "force")) {
                const cd = mapConservativeDepth(ed.word);
                if (cd == null) return _.fail(.UnknownConservativeDepth(ed.span));
                val = .Allow { conservative: cd.? };
            }
            try lexer.expect(.Paren(')'));
            try early_depth_test.set(_, val, name_span);
            return;
        }
        if (std.mem.eql(u8, attr_name, "must_use")) { try must_use.set(_, name_span, name_span); return; }
        if (std.mem.eql(u8, attr_name, "coherent")) {
            memory_decorations.* = memory_decorations.*.unionWith(MemoryDecorations.COHERENT);
            return;
        }
        if (std.mem.eql(u8, attr_name, "volatile")) {
            memory_decorations.* = memory_decorations.*.unionWith(MemoryDecorations.VOLATILE);
            return;
        }
        return _.fail(.UnknownAttribute(name_span));
    }
}

// Semantic analysis: terms, rules, patterns, expressions, and `TermEnv`.
// Ported from `crates.io/cranelift-isle@0.138.1/src/sema.rs` (Part 2: TermEnv & Rules).

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";

import { Pos, Files } from "./files.cp";
import { IsleError, Span } from "./error.cp";
import { logTrace } from "./log.cp";
import {
    Def,
    DefKind,
    Ident,
    Pattern as AstPattern,
    PatternKind as AstPatternKind,
    Expr as AstExpr,
    ExprKind as AstExprKind,
    IfLet as AstIfLet,
    ExternKind as AstExternKind,
} from "./ast.cp";
import {
    Sym,
    TypeId,
    VariantId,
    FieldId,
    TermId,
    RuleId,
    VarId,
    TYPE_ID_BOOL,
    BuiltinType,
    SemaType,
    SemaTypeKind,
    SemaVariant,
    TypeEnv,
} from "./sema_types.cp";

/// Flags from a term's declaration with `(decl ...)`.
pub struct TermFlags {
    /// Whether the term is marked as `pure`.
    pub pure: bool = false;
    /// Whether the term is marked as `multi`.
    pub multi: bool = false;
    /// Whether the term is marked as `partial`.
    pub partial: bool = false;
    /// Whether the term is marked as `rec`.
    pub rec: bool = false;

    /// Return a new `TermFlags` suitable for a term on the LHS of a rule.
    pub fn onLhs(): TermFlags {
        return TermFlags {
            pure: true,
            multi: _.multi,
            partial: true,
            rec: _.rec,
        };
    }
}

/// How many values a function can return.
pub enum ReturnKind {
    /// Exactly one return value.
    Plain,
    /// Zero or one return values.
    Option,
    /// Zero or more return values.
    Iterator,
}

/// An external function signature.
pub struct ExternalSig {
    /// The name of the external function.
    pub func_name: []u8 = "",
    /// The name of the external function, prefixed with the context trait (`C::...`).
    pub full_name: []u8 = "",
    /// The types of this function signature's parameters.
    pub param_tys: ManagedVec<TypeId> = ManagedVec<TypeId>.init(std.heap.page_allocator);
    /// The types of this function signature's results.
    pub ret_tys: ManagedVec<TypeId> = ManagedVec<TypeId>.init(std.heap.page_allocator);
    /// How many values can this function return.
    pub ret_kind: ReturnKind = ReturnKind.Plain;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.func_name.len > 0) unsafe { alloc.free(_.func_name); }
        if (_.full_name.len > 0) unsafe { alloc.free(_.full_name); }
        _.param_tys.deinit();
        _.ret_tys.deinit();
    }
}

/// Discriminant for `ConstructorKind`.
pub enum ConstructorKindTag {
    None,
    InternalConstructor,
    ExternalConstructor,
}

/// The kind of a constructor for a term.
pub struct ConstructorKind {
    pub tag: ConstructorKindTag = ConstructorKindTag.None;
    /// External constructor function name when `tag == .ExternalConstructor`.
    pub ext_name: Sym = 0;

    pub static fn none(): ConstructorKind {
        return ConstructorKind { tag: ConstructorKindTag.None };
    }

    pub static fn internal(): ConstructorKind {
        return ConstructorKind { tag: ConstructorKindTag.InternalConstructor };
    }

    pub static fn external(name: Sym): ConstructorKind {
        return ConstructorKind {
            tag: ConstructorKindTag.ExternalConstructor,
            ext_name: name,
        };
    }

    pub fn isSome(): bool {
        return _.tag != .None;
    }
}

/// Discriminant for `ExtractorKind`.
pub enum ExtractorKindTag {
    None,
    InternalExtractor,
    ExternalExtractor,
}

/// The kind of an extractor for a term.
pub struct ExtractorKind {
    pub tag: ExtractorKindTag = ExtractorKindTag.None;
    /// Macro template pattern when `tag == .InternalExtractor`.
    pub template: AstPattern = AstPattern {},
    /// External extractor function name when `tag == .ExternalExtractor`.
    pub ext_name: Sym = 0;
    /// Whether the external extractor is infallible.
    pub infallible: bool = false;
    /// Source position where the external extractor was declared.
    pub pos: Pos = Pos.defaultPos();

    pub static fn none(): ExtractorKind {
        return ExtractorKind { tag: ExtractorKindTag.None };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .InternalExtractor) {
            _.template.deinit(alloc);
        }
    }

    pub fn isSome(): bool {
        return _.tag != .None;
    }
}

/// Discriminant for `TermKind`.
pub enum TermKindTag {
    EnumVariant,
    Struct,
    Decl,
}

/// The kind of a semantic term.
pub struct TermKind {
    pub tag: TermKindTag = TermKindTag.Decl;
    pub variant: VariantId = 0;
    pub flags: TermFlags = TermFlags {},
    pub constructor_kind: ConstructorKind = ConstructorKind.none();
    pub extractor_kind: ExtractorKind = ExtractorKind.none();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .Decl) {
            _.extractor_kind.deinit(alloc);
        }
    }
}

/// A semantic term in `TermEnv`.
pub struct Term {
    pub id: TermId = 0;
    pub decl_pos: Pos = Pos.defaultPos();
    pub name: Sym = 0;
    pub arg_tys: ManagedVec<TypeId> = ManagedVec<TypeId>.init(std.heap.page_allocator);
    pub ret_ty: TypeId = 0;
    pub kind: TermKind = TermKind {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.arg_tys.deinit();
        _.kind.deinit(alloc);
    }

    /// Get this term's return type.
    pub fn ty(): TypeId {
        return _.ret_ty;
    }

    /// Is this term an enum variant?
    pub fn isEnumVariant(): bool {
        return _.kind.tag == .EnumVariant;
    }

    /// Is this term a struct?
    pub fn isStruct(): bool {
        return _.kind.tag == .Struct;
    }

    /// Is this term partial?
    pub fn isPartial(): bool {
        return _.kind.tag == .Decl and _.kind.flags.partial;
    }

    /// Is this term marked as recursive?
    pub fn isRecursive(): bool {
        return _.kind.tag == .Decl and _.kind.flags.rec;
    }

    /// Is this term marked as multi?
    pub fn isMulti(): bool {
        return _.kind.tag == .Decl and _.kind.flags.multi;
    }

    /// Is this term marked as pure?
    pub fn isPure(): bool {
        return _.kind.tag == .Decl and _.kind.flags.pure;
    }

    /// Does this term have a constructor?
    pub fn hasConstructor(): bool {
        if (_.kind.tag == .EnumVariant or _.kind.tag == .Struct) return true;
        return _.kind.tag == .Decl and _.kind.constructor_kind.isSome();
    }

    /// Does this term have an extractor?
    pub fn hasExtractor(): bool {
        if (_.kind.tag == .EnumVariant or _.kind.tag == .Struct) return true;
        return _.kind.tag == .Decl and _.kind.extractor_kind.isSome();
    }

    /// Is this term's extractor external?
    pub fn hasExternalExtractor(): bool {
        return _.kind.tag == .Decl and _.kind.extractor_kind.tag == .ExternalExtractor;
    }

    /// Is this term's constructor external?
    pub fn hasExternalConstructor(): bool {
        return _.kind.tag == .Decl and _.kind.constructor_kind.tag == .ExternalConstructor;
    }

    /// Is this term's constructor internal?
    pub fn hasInternalConstructor(): bool {
        return _.kind.tag == .Decl and _.kind.constructor_kind.tag == .InternalConstructor;
    }

    /// Get this term's extractor's external function signature, if any.
    pub fn extractorSig(alloc: std.mem.Allocator, tyenv: *const TypeEnv): !ExternalSig? {
        if (_.kind.tag != .Decl or !_.kind.extractor_kind.isSome()) {
            return null;
        }
        let func_name: []u8 = "";
        let full_name: []u8 = "";
        let infallible = false;
        if (_.kind.extractor_kind.tag == .InternalExtractor) {
            func_name = try std.fmt.allocPrint(alloc, "extractor_{s}", .{tyenv.symName(_.name)});
            errdefer { unsafe { alloc.free(func_name); } }
            full_name = try unsafe { alloc.dupe(u8, func_name) };
            infallible = false;
        } else {
            const ename = tyenv.symName(_.kind.extractor_kind.ext_name);
            func_name = try unsafe { alloc.dupe(u8, ename) };
            errdefer { unsafe { alloc.free(func_name); } }
            full_name = try std.fmt.allocPrint(alloc, "C::{s}", .{ename});
            infallible = _.kind.extractor_kind.infallible;
        }
        errdefer {
            unsafe { alloc.free(func_name); }
            unsafe { alloc.free(full_name); }
        }

        let param_tys = ManagedVec<TypeId>.init(alloc);
        try param_tys.push(_.ret_ty);

        let ret_tys = ManagedVec<TypeId>.init(alloc);
        try ret_tys.appendSlice(_.arg_tys.items);

        const ret_kind = if (_.kind.flags.multi)
            ReturnKind.Iterator
        else if (infallible)
            ReturnKind.Plain
        else
            ReturnKind.Option;

        return ExternalSig {
            func_name: func_name,
            full_name: full_name,
            param_tys: param_tys,
            ret_tys: ret_tys,
            ret_kind: ret_kind,
        };
    }

    /// Get this term's constructor's external function signature, if any.
    pub fn constructorSig(alloc: std.mem.Allocator, tyenv: *const TypeEnv): !ExternalSig? {
        if (_.kind.tag != .Decl or !_.kind.constructor_kind.isSome()) {
            return null;
        }
        let func_name: []u8 = "";
        let full_name: []u8 = "";
        if (_.kind.constructor_kind.tag == .InternalConstructor) {
            func_name = try std.fmt.allocPrint(alloc, "constructor_{s}", .{tyenv.symName(_.name)});
            errdefer { unsafe { alloc.free(func_name); } }
            full_name = try unsafe { alloc.dupe(u8, func_name) };
        } else {
            const cname = tyenv.symName(_.kind.constructor_kind.ext_name);
            func_name = try unsafe { alloc.dupe(u8, cname) };
            errdefer { unsafe { alloc.free(func_name); } }
            full_name = try std.fmt.allocPrint(alloc, "C::{s}", .{cname});
        }
        errdefer {
            unsafe { alloc.free(func_name); }
            unsafe { alloc.free(full_name); }
        }

        let param_tys = ManagedVec<TypeId>.init(alloc);
        try param_tys.appendSlice(_.arg_tys.items);

        let ret_tys = ManagedVec<TypeId>.init(alloc);
        try ret_tys.push(_.ret_ty);

        const ret_kind = if (_.kind.flags.multi)
            ReturnKind.Iterator
        else if (_.kind.flags.partial)
            ReturnKind.Option
        else
            ReturnKind.Plain;

        return ExternalSig {
            func_name: func_name,
            full_name: full_name,
            param_tys: param_tys,
            ret_tys: ret_tys,
            ret_kind: ret_kind,
        };
    }
}

/// A name bound in a pattern or let-expression.
pub struct BoundVar {
    pub id: VarId = 0;
    pub name: Sym = 0;
    pub ty: TypeId = 0;
    pub scope: usize = 0;
}

/// Discriminant for semantic `SemaPattern`.
pub enum SemaPatternKind {
    BindPattern,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Term,
    Wildcard,
    And,
}

/// A typed left-hand side pattern of a semantic rule.
pub struct SemaPattern {
    pub kind: SemaPatternKind = SemaPatternKind.Wildcard;
    pub ty: TypeId = 0;
    pub var_id: VarId = 0;
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub prim_sym: Sym = 0;
    pub term_id: TermId = 0;
    pub subpat: (*SemaPattern)? = null;
    pub args: ManagedVec<SemaPattern> = ManagedVec<SemaPattern>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (sp := _.subpat) {
            sp.deinit(alloc);
            unsafe { alloc.destroy(sp); }
            _.subpat = null;
        }
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
    }
}

/// A single binding `(VarId, TypeId, *SemaExpr)` inside `SemaExpr.Let`.
pub struct SemaLetBinding {
    pub var_id: VarId = 0;
    pub ty: TypeId = 0;
    pub expr: (*SemaExpr)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (e := _.expr) {
            e.deinit(alloc);
            unsafe { alloc.destroy(e); }
            _.expr = null;
        }
    }
}

/// Discriminant for semantic `SemaExpr`.
pub enum SemaExprKind {
    Term,
    Var,
    ConstBool,
    ConstInt,
    ConstPrim,
    Let,
}

/// A typed right-hand side expression of a semantic rule.
pub struct SemaExpr {
    pub kind: SemaExprKind = SemaExprKind.Var;
    pub ty: TypeId = 0;
    pub term_id: TermId = 0;
    pub var_id: VarId = 0;
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub prim_sym: Sym = 0;
    pub args: ManagedVec<SemaExpr> = ManagedVec<SemaExpr>.init(std.heap.page_allocator);
    pub bindings: ManagedVec<SemaLetBinding> = ManagedVec<SemaLetBinding>.init(std.heap.page_allocator);
    pub body: (*SemaExpr)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        i = 0;
        while (i < _.bindings.items.len) {
            _.bindings.items[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit();
        if (b := _.body) {
            b.deinit(alloc);
            unsafe { alloc.destroy(b); }
            _.body = null;
        }
    }
}

/// A typed `if-let` clause inside a semantic rule.
pub struct SemaIfLet {
    pub lhs: SemaPattern = SemaPattern {},
    pub rhs: SemaExpr = SemaExpr {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lhs.deinit(alloc);
        _.rhs.deinit(alloc);
    }
}

/// A typed term rewrite rule.
pub struct SemaRule {
    pub id: RuleId = 0;
    pub root_term: TermId = 0;
    pub args: ManagedVec<SemaPattern> = ManagedVec<SemaPattern>.init(std.heap.page_allocator);
    pub iflets: ManagedVec<SemaIfLet> = ManagedVec<SemaIfLet>.init(std.heap.page_allocator);
    pub rhs: SemaExpr = SemaExpr {},
    pub vars: ManagedVec<BoundVar> = ManagedVec<BoundVar>.init(std.heap.page_allocator);
    pub prio: i64 = 0;
    pub pos: Pos = Pos.defaultPos();
    pub name: Sym? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.args.items[i].deinit(alloc);
            i += 1;
        }
        _.args.deinit();
        i = 0;
        while (i < _.iflets.items.len) {
            _.iflets.items[i].deinit(alloc);
            i += 1;
        }
        _.iflets.deinit();
        _.rhs.deinit(alloc);
        _.vars.deinit();
    }

    /// Return a human-readable identifier for this rule (either its name or `file line N`).
    pub fn identifier(alloc: std.mem.Allocator, tyenv: *const TypeEnv, files: *const Files): ![]u8 {
        if (sym := _.name) {
            return unsafe { alloc.dupe(u8, tyenv.symName(sym)) };
        }
        return _.pos.prettyPrintLine(alloc, files);
    }
}

/// Pair of `(inner_ty, outer_ty)` used as a key in `TermEnv.converters`.
pub struct TypePair {
    pub inner_ty: TypeId = 0;
    pub outer_ty: TypeId = 0;
}

/// Scope tracker for variable bindings during rule translation.
struct Bindings {
    seen: ManagedVec<BoundVar> = ManagedVec<BoundVar>.init(std.heap.page_allocator);
    next_scope: usize = 0;
    in_scope: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);

    fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.seen.deinit();
        _.in_scope.deinit();
    }

    fn enterScope(*_, alloc: std.mem.Allocator): !void {
        if (_.in_scope.capacity() == 0) _.in_scope.alloc = alloc;
        try _.in_scope.push(_.next_scope);
        _.next_scope += 1;
    }

    fn exitScope(*_) {
        if (_.in_scope.items.len > 0) {
            * = _.in_scope.pop();
        }
    }

    fn addVar(*_, alloc: std.mem.Allocator, name: Sym, ty: TypeId): !VarId {
        const id: VarId = _.seen.items.len;
        const cur_scope = if (_.in_scope.items.len > 0) _.in_scope.items[_.in_scope.items.len - 1] else 0;
        if (_.seen.capacity() == 0) _.seen.alloc = alloc;
        try _.seen.push(BoundVar {
            id: id,
            name: name,
            ty: ty,
            scope: cur_scope,
        });
        return id;
    }

    fn scopeActive(scope_id: usize): bool {
        for (s of _.in_scope.items) {
            if (s == scope_id) return true;
        }
        return false;
    }

    fn lookup(name: Sym): BoundVar? {
        let i = _.seen.items.len;
        while (i > 0) {
            i -= 1;
            const b = _.seen.items[i];
            if (b.name == name and _.scopeActive(b.scope)) {
                return b;
            }
        }
        return null;
    }
}

/// Result of constructing `TermEnv` from AST definitions.
pub struct TermEnvResult {
    pub ok: bool = true;
    pub termenv: TermEnv = TermEnv {},
    pub errors: ManagedVec<IsleError> = ManagedVec<IsleError>.init(std.heap.page_allocator);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.termenv.deinit(alloc);
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(alloc);
            i += 1;
        }
        _.errors.deinit();
    }
}

/// The term environment: typed terms, rules, and implicit type converters.
pub struct TermEnv {
    /// Arena of interned terms, indexed by `TermId`.
    pub terms: ManagedVec<Term> = ManagedVec<Term>.init(std.heap.page_allocator);
    /// Map from term name `Sym` to `TermId`.
    pub term_map: ManagedAutoMap<Sym, TermId> = ManagedAutoMap<Sym, TermId>.init(std.heap.page_allocator);
    /// Arena of interned rules, indexed by `RuleId`.
    pub rules: ManagedVec<SemaRule> = ManagedVec<SemaRule>.init(std.heap.page_allocator);
    /// Map from rule name `Sym` to `RuleId`.
    pub rule_map: ManagedAutoMap<Sym, RuleId> = ManagedAutoMap<Sym, RuleId>.init(std.heap.page_allocator);
    /// Implicit converters mapping `(inner_ty, outer_ty)` -> `TermId`.
    pub converters: ManagedAutoMap<TypePair, TermId> = ManagedAutoMap<TypePair, TermId>.init(std.heap.page_allocator);
    /// Whether to expand internal extractors during AST-to-sema translation.
    pub expand_internal_extractors: bool = true;

    /// Free all owned memory in this `TermEnv`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].deinit(alloc);
            i += 1;
        }
        _.terms.deinit();
        _.term_map.deinit();

        i = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(alloc);
            i += 1;
        }
        _.rules.deinit();
        _.rule_map.deinit();
        _.converters.deinit();
    }

    /// Look up a `TermId` by `ast.Ident`.
    pub fn getTermByName(tyenv: *const TypeEnv, ident: Ident): TermId? {
        const sym = tyenv.intern(ident) orelse return null;
        return _.term_map.get(sym);
    }

    /// Look up a `TermId` by string name.
    pub fn getTermByStr(tyenv: *const TypeEnv, name: []const u8): TermId? {
        const sym = tyenv.lookupSym(name) orelse return null;
        return _.term_map.get(sym);
    }

    /// Look up a `RuleId` by `ast.Ident`.
    pub fn getRuleByName(tyenv: *const TypeEnv, ident: Ident): RuleId? {
        const sym = tyenv.intern(ident) orelse return null;
        return _.rule_map.get(sym);
    }

    /// Look up the `TermId` corresponding to a given enum variant.
    pub fn getVariantTerm(tyenv: *const TypeEnv, ty: TypeId, variant: VariantId): TermId {
        const sty = &tyenv.types.items[ty];
        const v = &sty.variants.items[variant];
        return _.term_map.get(v.fullname).?;
    }

    /// Construct the term environment from the AST and type environment.
    pub static fn fromAst(
        alloc: std.mem.Allocator,
        tyenv: *TypeEnv,
        defs: []const Def,
        expand_internal_extractors: bool,
    ): !TermEnvResult {
        let env = TermEnv {
            expand_internal_extractors: expand_internal_extractors,
        };
        errdefer env.deinit(alloc);

        try env.collectTermSigs(alloc, tyenv, defs);
        try env.collectEnumVariantTerms(alloc, tyenv);
        if (tyenv.errors.items.len > 0) {
            return TermEnvResult { ok: false, termenv: env, errors: tyenv.takeErrors() };
        }

        try env.collectConstructors(alloc, tyenv, defs);
        try env.collectExtractorTemplates(alloc, tyenv, defs);
        if (tyenv.errors.items.len > 0) {
            return TermEnvResult { ok: false, termenv: env, errors: tyenv.takeErrors() };
        }

        try env.collectConverters(alloc, tyenv, defs);
        if (tyenv.errors.items.len > 0) {
            return TermEnvResult { ok: false, termenv: env, errors: tyenv.takeErrors() };
        }

        try env.collectExterns(alloc, tyenv, defs);
        if (tyenv.errors.items.len > 0) {
            return TermEnvResult { ok: false, termenv: env, errors: tyenv.takeErrors() };
        }

        try env.collectRules(alloc, tyenv, defs);
        try env.checkForUndefinedDecls(alloc, tyenv, defs);
        try env.checkForExprTermsWithoutConstructors(alloc, tyenv, defs);
        if (tyenv.errors.items.len > 0) {
            return TermEnvResult { ok: false, termenv: env, errors: tyenv.takeErrors() };
        }

        return TermEnvResult {
            ok: true,
            termenv: env,
            errors: ManagedVec<IsleError>.init(alloc),
        };
    }

    fn collectTermSigs(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Decl) continue;
            const decl = &def.decl;
            const name = try tyenv.internMut(alloc, decl.term);
            if (tid := _.term_map.get(name)) {
                const msg = try std.fmt.allocPrint(alloc, "Duplicate decl for '{s}'", .{decl.term.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, decl.pos, msg);
                try tyenv.reportError(alloc, _.terms.items[tid].decl_pos, msg);
            }
            if (decl.multi and decl.partial) {
                const msg = try std.fmt.allocPrint(alloc, "Term '{s}' can't be both multi and partial", .{decl.term.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, decl.pos, msg);
            }

            let arg_tys = ManagedVec<TypeId>.init(alloc);
            let ok_args = true;
            for (arg_id of decl.arg_tys.items) {
                if (atid := tyenv.getTypeByName(arg_id)) {
                    try arg_tys.push(atid);
                } else {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown arg type: '{s}'", .{arg_id.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, arg_id.pos, msg);
                    ok_args = false;
                }
            }
            if (!ok_args) {
                arg_tys.deinit();
                continue;
            }

            const ret_ty = tyenv.getTypeByName(decl.ret_ty) orelse {
                const msg = try std.fmt.allocPrint(alloc, "Unknown return type: '{s}'", .{decl.ret_ty.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, decl.ret_ty.pos, msg);
                arg_tys.deinit();
                continue;
            };

            const tid: TermId = _.terms.items.len;
            if (_.term_map.capacity() == 0) _.term_map.alloc = alloc;
            if (_.terms.capacity() == 0) _.terms.alloc = alloc;
            try _.term_map.put(name, tid);
            try _.terms.push(Term {
                id: tid,
                decl_pos: decl.pos,
                name: name,
                arg_tys: arg_tys,
                ret_ty: ret_ty,
                kind: TermKind {
                    tag: TermKindTag.Decl,
                    flags: TermFlags {
                        pure: decl.pure,
                        multi: decl.multi,
                        partial: decl.partial,
                        rec: decl.rec,
                    },
                    constructor_kind: ConstructorKind.none(),
                    extractor_kind: ExtractorKind.none(),
                },
            });
        }
    }

    fn collectEnumVariantTerms(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv): !void {
        let i: usize = 0;
        while (i < tyenv.types.items.len) {
            const sty = &tyenv.types.items[i];
            if (sty.kind == .Enum) {
                for (variant of sty.variants.items) {
                    if (_.term_map.contains(variant.fullname)) {
                        const msg = try std.fmt.allocPrint(alloc, "Duplicate enum variant constructor: '{s}'", .{tyenv.symName(variant.fullname)});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, sty.pos, msg);
                        break;
                    }
                    const tid: TermId = _.terms.items.len;
                    const arg_tys = try variant.fields.types(alloc);
                    if (_.terms.capacity() == 0) _.terms.alloc = alloc;
                    try _.terms.push(Term {
                        id: tid,
                        decl_pos: variant.pos,
                        name: variant.fullname,
                        arg_tys: arg_tys,
                        ret_ty: sty.id,
                        kind: TermKind {
                            tag: TermKindTag.EnumVariant,
                            variant: variant.id,
                        },
                    });
                    if (_.term_map.capacity() == 0) _.term_map.alloc = alloc;
                    try _.term_map.put(variant.fullname, tid);
                }
            } else if (sty.kind == .Struct) {
                if (_.term_map.contains(sty.name_sym)) {
                    const msg = try std.fmt.allocPrint(alloc, "Duplicate struct constructor: '{s}'", .{tyenv.symName(sty.name_sym)});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, sty.pos, msg);
                } else {
                    const tid: TermId = _.terms.items.len;
                    const arg_tys = try sty.fields.types(alloc);
                    if (_.terms.capacity() == 0) _.terms.alloc = alloc;
                    try _.terms.push(Term {
                        id: tid,
                        decl_pos: sty.pos,
                        name: sty.name_sym,
                        arg_tys: arg_tys,
                        ret_ty: sty.id,
                        kind: TermKind {
                            tag: TermKindTag.Struct,
                        },
                    });
                    if (_.term_map.capacity() == 0) _.term_map.alloc = alloc;
                    try _.term_map.put(sty.name_sym, tid);
                }
            }
            i += 1;
        }
    }

    fn collectConstructors(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Rule) continue;
            const rule = &def.rule;
            const p = rule.pos;
            if (rule.pattern.kind != .Term) {
                try tyenv.reportError(alloc, p, "Rule does not have a term at the LHS root");
                continue;
            }
            const term_id = _.getTermByName(tyenv, rule.pattern.ident) orelse {
                try tyenv.reportError(alloc, p, "Rule LHS root term is not defined");
                continue;
            };
            let td = &_.terms.items[term_id];
            switch (td.kind.tag) {
                .Decl => {
                    switch (td.kind.constructor_kind.tag) {
                        .None => {
                            td.kind.constructor_kind = ConstructorKind.internal();
                        },
                        .InternalConstructor => {},
                        .ExternalConstructor => {
                            try tyenv.reportError(alloc, p, "Rule LHS root term is incorrect kind; cannot be external constructor");
                        },
                    }
                },
                .EnumVariant => {
                    try tyenv.reportError(alloc, p, "Rule LHS root term is incorrect kind; cannot be enum variant");
                },
                .Struct => {
                    try tyenv.reportError(alloc, p, "Rule LHS root term is incorrect kind; cannot be struct");
                },
            }
        }
    }

    fn collectPatternTermRefs(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, ext_name: []const u8, pat: *const AstPattern, callees: *ManagedVec<TermId>): !void {
        switch (pat.kind) {
            .Term => {
                if (tid := _.getTermByName(tyenv, pat.ident)) {
                    try callees.push(tid);
                } else {
                    const msg = try std.fmt.allocPrint(alloc, "`{s}` extractor definition references unknown term `{s}`", .{ ext_name, pat.ident.name });
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }
                for (arg of pat.args.items) {
                    try _.collectPatternTermRefs(alloc, tyenv, ext_name, &arg, callees);
                }
            },
            .And => {
                for (sub of pat.args.items) {
                    try _.collectPatternTermRefs(alloc, tyenv, ext_name, &sub, callees);
                }
            },
            .BindPattern => {
                if (sp := pat.subpat) {
                    try _.collectPatternTermRefs(alloc, tyenv, ext_name, sp, callees);
                }
            },
            else => {},
        }
    }

    fn collectExtractorTemplates(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        let call_graph = ManagedAutoMap<TermId, ManagedVec<TermId> >.init(alloc);
        defer {
            let slot: usize = 0;
            const cap = call_graph.slotCount();
            while (slot < cap) : (slot += 1) {
                if (call_graph.isOccupied(slot)) {
                    call_graph.valuePtrAt(slot).deinit();
                }
            }
            call_graph.deinit();
        }
        let roots = ManagedVec<TermId>.init(alloc);

        for (def of defs) {
            if (def.kind != .Extractor) continue;
            const ext = &def.extractor;
            const term_id = _.getTermByName(tyenv, ext.term) orelse {
                try tyenv.reportError(alloc, ext.pos, "Extractor macro body definition on a non-existent term");
                return;
            };

            let template = try ext.template.makeMacroTemplate(alloc, ext.args.items);
            errdefer template.deinit(alloc);

            let callees = ManagedVec<TermId>.init(alloc);
            try _.collectPatternTermRefs(alloc, tyenv, ext.term.name, &template, &callees);

            if (old := call_graph.getPtr(term_id)) {
                old.deinit();
                old.* = callees;
            } else {
                try call_graph.put(term_id, callees);
                try roots.push(term_id);
            }

            let td = &_.terms.items[term_id];
            switch (td.kind.tag) {
                .EnumVariant => {
                    template.deinit(alloc);
                    try tyenv.reportError(alloc, ext.pos, "Extractor macro body defined on term of incorrect kind; cannot be an enum variant");
                },
                .Struct => {
                    template.deinit(alloc);
                    try tyenv.reportError(alloc, ext.pos, "Extractor macro body defined on term of incorrect kind; cannot be a struct");
                },
                .Decl => {
                    if (!td.kind.extractor_kind.isSome()) {
                        if (td.kind.flags.multi) {
                            template.deinit(alloc);
                            try tyenv.reportError(alloc, ext.pos, "A term declared with `multi` cannot have an internal extractor.");
                        } else {
                            td.kind.extractor_kind = ExtractorKind {
                                tag: ExtractorKindTag.InternalExtractor,
                                template: template,
                            };
                        }
                    } else {
                        template.deinit(alloc);
                        try tyenv.reportError(alloc, ext.pos, "Duplicate extractor definition");
                        const prev_pos = if (td.kind.extractor_kind.tag == .InternalExtractor)
                            td.kind.extractor_kind.template.pos
                        else
                            td.kind.extractor_kind.pos;
                        try tyenv.reportError(alloc, prev_pos, "Extractor was already defined here");
                    }
                },
            }
        }

        // Check for cycles in the extractor call graph using DFS.
        for (root of roots.items) {
            let visited = ManagedAutoMap<TermId, u8>.init(alloc);
            let path = ManagedVec<TermId>.init(alloc);
            if (try detectExtractorCycle(alloc, root, &call_graph, &visited, &path)) {
                const caller = path.items[path.items.len - 1];
                let td = &_.terms.items[caller];
                if (td.kind.tag == .Decl and td.kind.extractor_kind.tag == .InternalExtractor) {
                    const msg = try std.fmt.allocPrint(alloc, "`{s}` extractor definition is recursive", .{tyenv.symName(_.terms.items[root].name)});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, td.kind.extractor_kind.template.pos, msg);
                }
            }
        }
    }

    fn collectConverters(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Converter) continue;
            const conv = &def.converter;

            const inner_id = tyenv.getTypeByName(conv.inner_ty) orelse {
                const msg = try std.fmt.allocPrint(alloc, "Unknown inner type for converter: '{s}'", .{conv.inner_ty.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, conv.inner_ty.pos, msg);
                continue;
            };
            const outer_id = tyenv.getTypeByName(conv.outer_ty) orelse {
                const msg = try std.fmt.allocPrint(alloc, "Unknown outer type for converter: '{s}'", .{conv.outer_ty.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, conv.outer_ty.pos, msg);
                continue;
            };
            const term_id = _.getTermByName(tyenv, conv.term) orelse {
                const msg = try std.fmt.allocPrint(alloc, "Unknown term for converter: '{s}'", .{conv.term.name});
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, conv.term.pos, msg);
                continue;
            };

            const key = TypePair { inner_ty: inner_id, outer_ty: outer_id };
            if (_.converters.contains(key)) {
                const msg = try std.fmt.allocPrint(alloc, "Converter already exists for this type pair: '{s}', '{s}'", .{ conv.inner_ty.name, conv.outer_ty.name });
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, conv.pos, msg);
                continue;
            }
            if (_.converters.capacity() == 0) _.converters.alloc = alloc;
            try _.converters.put(key, term_id);
        }
    }

    fn collectExterns(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Extern) continue;
            const ext = &def.ext;
            if (ext.kind == .Constructor) {
                const func_sym = try tyenv.internMut(alloc, ext.func);
                const term_id = _.getTermByName(tyenv, ext.term) orelse {
                    const msg = try std.fmt.allocPrint(alloc, "Constructor declared on undefined term '{s}'", .{ext.term.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, ext.pos, msg);
                    continue;
                };
                let td = &_.terms.items[term_id];
                switch (td.kind.tag) {
                    .Decl => {
                        switch (td.kind.constructor_kind.tag) {
                            .None => {
                                td.kind.constructor_kind = ConstructorKind.external(func_sym);
                            },
                            .InternalConstructor => {
                                const msg = try std.fmt.allocPrint(alloc, "External constructor declared on term that already has rules: {s}", .{ext.term.name});
                                defer { unsafe { alloc.free(msg); } }
                                try tyenv.reportError(alloc, ext.pos, msg);
                            },
                            .ExternalConstructor => {
                                try tyenv.reportError(alloc, ext.pos, "Duplicate external constructor definition");
                            },
                        }
                    },
                    .EnumVariant => {
                        const msg = try std.fmt.allocPrint(alloc, "External constructor cannot be defined on enum variant: {s}", .{ext.term.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, ext.pos, msg);
                    },
                    .Struct => {
                        const msg = try std.fmt.allocPrint(alloc, "External constructor cannot be defined on a struct: {s}", .{ext.term.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, ext.pos, msg);
                    },
                }
            } else if (ext.kind == .Extractor) {
                const func_sym = try tyenv.internMut(alloc, ext.func);
                const term_id = _.getTermByName(tyenv, ext.term) orelse {
                    const msg = try std.fmt.allocPrint(alloc, "Extractor declared on undefined term '{s}'", .{ext.term.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, ext.pos, msg);
                    continue;
                };
                let td = &_.terms.items[term_id];
                switch (td.kind.tag) {
                    .Decl => {
                        switch (td.kind.extractor_kind.tag) {
                            .None => {
                                td.kind.extractor_kind = ExtractorKind {
                                    tag: ExtractorKindTag.ExternalExtractor,
                                    ext_name: func_sym,
                                    infallible: ext.infallible,
                                    pos: ext.pos,
                                };
                            },
                            .ExternalExtractor => {
                                try tyenv.reportError(alloc, ext.pos, "Duplicate external extractor definition");
                                try tyenv.reportError(alloc, td.kind.extractor_kind.pos, "External extractor already defined");
                            },
                            .InternalExtractor => {
                                try tyenv.reportError(alloc, ext.pos, "Cannot define external extractor for term that already has an internal extractor macro body defined");
                                try tyenv.reportError(alloc, td.kind.extractor_kind.template.pos, "Internal extractor macro body already defined");
                            },
                        }
                    },
                    .EnumVariant => {
                        const msg = try std.fmt.allocPrint(alloc, "Cannot define extractor for enum variant '{s}'", .{ext.term.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, ext.pos, msg);
                    },
                    .Struct => {
                        const msg = try std.fmt.allocPrint(alloc, "Cannot define extractor for struct '{s}'", .{ext.term.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, ext.pos, msg);
                    },
                }
            }
        }
    }

    fn collectRules(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Rule) continue;
            const rule = &def.rule;
            const p = rule.pos;

            let bindings = Bindings {};
            defer bindings.deinit(alloc);
            try bindings.enterScope(alloc);

            if (rule.pattern.kind != .Term) {
                try tyenv.reportError(alloc, p, "Rule does not have a term at the root of its left-hand side");
                continue;
            }
            const sym = rule.pattern.ident;
            const root_term = _.getTermByName(tyenv, sym) orelse {
                try tyenv.reportError(alloc, p, "Cannot define a rule for an unknown term");
                continue;
            };
            let td = &_.terms.items[root_term];
            if (td.kind.tag != .Decl) {
                try tyenv.reportError(alloc, p, "Cannot define a rule on a left-hand-side that is an enum variant or struct");
                continue;
            }
            const flags = td.kind.flags;

            if (td.arg_tys.items.len != rule.pattern.args.items.len) {
                const msg = try std.fmt.allocPrint(
                    alloc,
                    "Incorrect argument count for term '{s}': got {d}, expect {d}",
                    .{ sym.name, rule.pattern.args.items.len, td.arg_tys.items.len },
                );
                defer { unsafe { alloc.free(msg); } }
                try tyenv.reportError(alloc, p, msg);
            }

            let sema_args = try _.translateArgs(alloc, rule.pattern.args.items, td.arg_tys.items, tyenv, &bindings);
            errdefer {
                let i: usize = 0;
                while (i < sema_args.items.len) {
                    sema_args.items[i].deinit(alloc);
                    i += 1;
                }
                sema_args.deinit();
            }

            let sema_iflets = ManagedVec<SemaIfLet>.init(alloc);
            errdefer {
                let i: usize = 0;
                while (i < sema_iflets.items.len) {
                    sema_iflets.items[i].deinit(alloc);
                    i += 1;
                }
                sema_iflets.deinit();
            }
            for (ifl of rule.iflets.items) {
                if (sifl := try _.translateIfLet(alloc, tyenv, &ifl, &bindings, flags)) {
                    try sema_iflets.push(sifl);
                }
            }

            const rhs_opt = try _.translateExpr(alloc, tyenv, &rule.expr, td.ret_ty, &bindings, flags);
            const rhs = rhs_opt orelse {
                let i: usize = 0;
                while (i < sema_args.items.len) {
                    sema_args.items[i].deinit(alloc);
                    i += 1;
                }
                sema_args.deinit();
                i = 0;
                while (i < sema_iflets.items.len) {
                    sema_iflets.items[i].deinit(alloc);
                    i += 1;
                }
                sema_iflets.deinit();
                continue;
            };

            bindings.exitScope();

            let prio: i64 = 0;
            if (rp := rule.prio) {
                if (flags.multi) {
                    try tyenv.reportError(alloc, p, "Cannot set rule priorities in multi-terms");
                }
                prio = rp;
            }

            let rule_name: Sym? = null;
            if (rn := rule.name) {
                rule_name = try tyenv.internMut(alloc, rn);
            }

            let vars_copy = ManagedVec<BoundVar>.init(alloc);
            try vars_copy.appendSlice(bindings.seen.items);

            if (_.rules.capacity() == 0) _.rules.alloc = alloc;
            const rid: RuleId = _.rules.items.len;
            try _.rules.push(SemaRule {
                id: rid,
                root_term: root_term,
                args: sema_args,
                iflets: sema_iflets,
                rhs: rhs,
                vars: vars_copy,
                prio: prio,
                pos: p,
                name: rule_name,
            });
        }

        // Populate default rule names when a term has exactly one rule.
        let term_rule_count = ManagedAutoMap<TermId, usize>.init(alloc);
        for (rule of _.rules.items) {
            if (ptr := term_rule_count.getPtr(rule.root_term)) {
                ptr.* += 1;
            } else {
                try term_rule_count.put(rule.root_term, 1);
            }
        }

        let r_idx: usize = 0;
        while (r_idx < _.rules.items.len) {
            if (_.rules.items[r_idx].name == null) {
                const cnt = term_rule_count.get(_.rules.items[r_idx].root_term) orelse 0;
                if (cnt == 1) {
                    _.rules.items[r_idx].name = _.terms.items[_.rules.items[r_idx].root_term].name;
                }
            }
            r_idx += 1;
        }

        // Populate rule_map and detect duplicate rule names.
        for (rule of _.rules.items) {
            if (rname := rule.name) {
                if (_.rule_map.contains(rname)) {
                    const msg = try std.fmt.allocPrint(alloc, "Duplicate rule name: '{s}'", .{tyenv.symName(rname)});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, rule.pos, msg);
                } else {
                    if (_.rule_map.capacity() == 0) _.rule_map.alloc = alloc;
                    try _.rule_map.put(rname, rule.id);
                }
            }
        }
    }

    fn checkForUndefinedDecls(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Decl) continue;
            const decl = &def.decl;
            if (tid := _.getTermByName(tyenv, decl.term)) {
                let td = &_.terms.items[tid];
                if (!td.hasConstructor() and !td.hasExtractor()) {
                    const msg = try std.fmt.allocPrint(alloc, "no rules, extractor, or external definition for declaration '{s}'", .{decl.term.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, decl.pos, msg);
                }
            }
        }
    }

    fn checkExprTermsHaveConstructors(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, expr: *const AstExpr): !void {
        switch (expr.kind) {
            .Term => {
                if (tid := _.getTermByName(tyenv, expr.ident)) {
                    let td = &_.terms.items[tid];
                    if (!td.hasConstructor()) {
                        const msg = try std.fmt.allocPrint(alloc, "term `{s}` cannot be used in an expression because it does not have a constructor", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                }
                for (arg of expr.args.items) {
                    try _.checkExprTermsHaveConstructors(alloc, tyenv, &arg);
                }
            },
            .Let => {
                for (d of expr.defs.items) {
                    if (v := d.val) {
                        try _.checkExprTermsHaveConstructors(alloc, tyenv, v);
                    }
                }
                if (b := expr.body) {
                    try _.checkExprTermsHaveConstructors(alloc, tyenv, b);
                }
            },
            else => {},
        }
    }

    fn checkForExprTermsWithoutConstructors(*_, alloc: std.mem.Allocator, tyenv: *TypeEnv, defs: []const Def): !void {
        for (def of defs) {
            if (def.kind != .Rule) continue;
            try _.checkExprTermsHaveConstructors(alloc, tyenv, &def.rule.expr);
        }
    }

    fn maybeImplicitConvertPattern(
        alloc: std.mem.Allocator,
        tyenv: *const TypeEnv,
        pat: *const AstPattern,
        inner_ty: TypeId,
        outer_ty: TypeId,
    ): !AstPattern? {
        const key = TypePair { inner_ty: inner_ty, outer_ty: outer_ty };
        if (conv_tid := _.converters.get(key)) {
            if (_.terms.items[conv_tid].hasExtractor()) {
                let conv_ident = try Ident.init(alloc, tyenv.symName(_.terms.items[conv_tid].name), pat.pos);
                errdefer conv_ident.deinit(alloc);
                let args = ManagedVec<AstPattern>.init(alloc);
                try args.push(try pat.clone(alloc));
                return AstPattern {
                    kind: AstPatternKind.Term,
                    ident: conv_ident,
                    args: args,
                    pos: pat.pos,
                };
            }
        }
        return null;
    }

    fn translatePattern(
        alloc: std.mem.Allocator,
        tyenv: *TypeEnv,
        pat: *const AstPattern,
        expected_ty: TypeId,
        bindings: *Bindings,
    ): !SemaPattern? {
        logTrace("translate_pattern");
        switch (pat.kind) {
            .ConstInt => {
                const sty = &tyenv.types.items[expected_ty];
                if (!sty.isInt() and !sty.isPrim()) {
                    const msg = try std.fmt.allocPrint(alloc, "expected non-integer type {s}, but found integer literal '{d}'", .{ sty.name(tyenv), pat.int_val });
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }
                return SemaPattern {
                    kind: SemaPatternKind.ConstInt,
                    ty: expected_ty,
                    int_val: pat.int_val,
                };
            },
            .ConstBool => {
                if (expected_ty != TYPE_ID_BOOL) {
                    const msg = try std.fmt.allocPrint(alloc, "Boolean literal has type bool but we need {s} in context", .{tyenv.types.items[expected_ty].name(tyenv)});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }
                return SemaPattern {
                    kind: SemaPatternKind.ConstBool,
                    ty: TYPE_ID_BOOL,
                    bool_val: pat.bool_val,
                };
            },
            .ConstPrim => {
                const sym = try tyenv.internMut(alloc, pat.ident);
                const const_ty = tyenv.const_types.get(sym) orelse {
                    try tyenv.reportError(alloc, pat.pos, "Unknown constant");
                    return null;
                };
                if (expected_ty != const_ty) {
                    try tyenv.reportError(alloc, pat.pos, "Type mismatch for constant");
                }
                return SemaPattern {
                    kind: SemaPatternKind.ConstPrim,
                    ty: const_ty,
                    prim_sym: sym,
                };
            },
            .Wildcard => {
                return SemaPattern {
                    kind: SemaPatternKind.Wildcard,
                    ty: expected_ty,
                };
            },
            .And => {
                let children = ManagedVec<SemaPattern>.init(alloc);
                errdefer {
                    let i: usize = 0;
                    while (i < children.items.len) {
                        children.items[i].deinit(alloc);
                        i += 1;
                    }
                    children.deinit();
                }
                for (sub of pat.args.items) {
                    if (sp := try _.translatePattern(alloc, tyenv, &sub, expected_ty, bindings)) {
                        try children.push(sp);
                    }
                }
                return SemaPattern {
                    kind: SemaPatternKind.And,
                    ty: expected_ty,
                    args: children,
                };
            },
            .BindPattern => {
                const sub_ast = pat.subpat orelse return null;
                const sub_opt = try _.translatePattern(alloc, tyenv, sub_ast, expected_ty, bindings);
                const sub_val = sub_opt orelse return null;
                const ty = sub_val.ty;
                const name = try tyenv.internMut(alloc, pat.ident);
                if (bindings.lookup(name) != null) {
                    const msg = try std.fmt.allocPrint(alloc, "Re-bound variable name in LHS pattern: '{s}'", .{pat.ident.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }
                const id = try bindings.addVar(alloc, name, ty);
                let boxed = try unsafe { alloc.create(SemaPattern) };
                boxed.* = sub_val;
                return SemaPattern {
                    kind: SemaPatternKind.BindPattern,
                    ty: ty,
                    var_id: id,
                    subpat: boxed,
                };
            },
            .Var => {
                const name = try tyenv.internMut(alloc, pat.ident);
                if (bv := bindings.lookup(name)) {
                    if (expected_ty != bv.ty) {
                        const msg = try std.fmt.allocPrint(
                            alloc,
                            "Mismatched types: pattern expects type '{s}' but already-bound var '{s}' has type '{s}'",
                            .{ tyenv.types.items[expected_ty].name(tyenv), pat.ident.name, tyenv.types.items[bv.ty].name(tyenv) },
                        );
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, pat.pos, msg);
                    }
                    return SemaPattern {
                        kind: SemaPatternKind.Var,
                        ty: bv.ty,
                        var_id: bv.id,
                    };
                }
                const id = try bindings.addVar(alloc, name, expected_ty);
                let wc = try unsafe { alloc.create(SemaPattern) };
                wc.* = SemaPattern { kind: SemaPatternKind.Wildcard, ty: expected_ty };
                return SemaPattern {
                    kind: SemaPatternKind.BindPattern,
                    ty: expected_ty,
                    var_id: id,
                    subpat: wc,
                };
            },
            .Term => {
                const tid = _.getTermByName(tyenv, pat.ident) orelse {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown term in pattern: '{s}'", .{pat.ident.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                    return null;
                };
                let td = &_.terms.items[tid];
                const ret_ty = td.ret_ty;
                if (expected_ty != ret_ty) {
                    let conv_opt = try _.maybeImplicitConvertPattern(alloc, tyenv, pat, ret_ty, expected_ty);
                    if (conv_opt != null) {
                        defer conv_opt.?.deinit(alloc);
                        return _.translatePattern(alloc, tyenv, &conv_opt.?, expected_ty, bindings);
                    }
                    const msg = try std.fmt.allocPrint(
                        alloc,
                        "Mismatched types: pattern expects type '{s}' but term has return type '{s}'",
                        .{ tyenv.types.items[expected_ty].name(tyenv), tyenv.types.items[ret_ty].name(tyenv) },
                    );
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }

                if (td.arg_tys.items.len != pat.args.items.len) {
                    const msg = try std.fmt.allocPrint(
                        alloc,
                        "Incorrect argument count for term '{s}': got {d}, expect {d}",
                        .{ pat.ident.name, pat.args.items.len, td.arg_tys.items.len },
                    );
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, pat.pos, msg);
                }

                if (td.kind.tag == .Decl) {
                    if (td.kind.extractor_kind.tag == .InternalExtractor and _.expand_internal_extractors) {
                        let expanded_opt = try td.kind.extractor_kind.template.substMacroArgs(alloc, pat.args.items);
                        if (expanded_opt != null) {
                            defer expanded_opt.?.deinit(alloc);
                            return _.translatePattern(alloc, tyenv, &expanded_opt.?, expected_ty, bindings);
                        }
                        return null;
                    } else if (!td.kind.extractor_kind.isSome()) {
                        const msg = try std.fmt.allocPrint(alloc, "Cannot use term '{s}' that does not have a defined extractor in a left-hand side pattern", .{pat.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, pat.pos, msg);
                    }
                }

                const subpats = try _.translateArgs(alloc, pat.args.items, td.arg_tys.items, tyenv, bindings);
                return SemaPattern {
                    kind: SemaPatternKind.Term,
                    ty: ret_ty,
                    term_id: tid,
                    args: subpats,
                };
            },
            .MacroArg => return null,
        }
    }

    fn translateArgs(
        alloc: std.mem.Allocator,
        args: []const AstPattern,
        arg_tys: []const TypeId,
        tyenv: *TypeEnv,
        bindings: *Bindings,
    ): !ManagedVec<SemaPattern> {
        let out = ManagedVec<SemaPattern>.init(alloc);
        errdefer {
            let j: usize = 0;
            while (j < out.items.len) {
                out.items[j].deinit(alloc);
                j += 1;
            }
            out.deinit();
        }
        const n = @min(args.len, arg_tys.len);
        let i: usize = 0;
        while (i < n) {
            if (sp := try _.translatePattern(alloc, tyenv, &args[i], arg_tys[i], bindings)) {
                try out.push(sp);
            }
            i += 1;
        }
        return out;
    }

    fn maybeImplicitConvertExpr(
        alloc: std.mem.Allocator,
        tyenv: *const TypeEnv,
        expr: *const AstExpr,
        inner_ty: TypeId,
        outer_ty: TypeId,
    ): !AstExpr? {
        const key = TypePair { inner_ty: inner_ty, outer_ty: outer_ty };
        if (conv_tid := _.converters.get(key)) {
            if (_.terms.items[conv_tid].hasConstructor()) {
                let conv_ident = try Ident.init(alloc, tyenv.symName(_.terms.items[conv_tid].name), expr.pos);
                errdefer conv_ident.deinit(alloc);
                let args = ManagedVec<AstExpr>.init(alloc);
                try args.push(try expr.clone(alloc));
                return AstExpr {
                    kind: AstExprKind.Term,
                    ident: conv_ident,
                    args: args,
                    pos: expr.pos,
                };
            }
        }
        return null;
    }

    fn translateExpr(
        alloc: std.mem.Allocator,
        tyenv: *TypeEnv,
        expr: *const AstExpr,
        expected_ty: TypeId?,
        bindings: *Bindings,
        root_flags: TermFlags,
    ): !SemaExpr? {
        logTrace("translate_expr");
        switch (expr.kind) {
            .Term => {
                const name = try tyenv.internMut(alloc, expr.ident);
                const tid = _.term_map.get(name) orelse {
                    if (bindings.lookup(name) != null) {
                        const msg = try std.fmt.allocPrint(alloc, "Unknown term in expression: '{s}'. Variable binding under this name exists; try removing the parens?", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    } else {
                        const msg = try std.fmt.allocPrint(alloc, "Unknown term in expression: '{s}'", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                    return null;
                };
                let td = &_.terms.items[tid];
                const ret_ty = td.ret_ty;

                if (exp := expected_ty) {
                    if (ret_ty != exp) {
                        let conv_opt = try _.maybeImplicitConvertExpr(alloc, tyenv, expr, ret_ty, exp);
                        if (conv_opt != null) {
                            defer conv_opt.?.deinit(alloc);
                            return _.translateExpr(alloc, tyenv, &conv_opt.?, expected_ty, bindings, root_flags);
                        }
                        const msg = try std.fmt.allocPrint(
                            alloc,
                            "Mismatched types: expression expects type '{s}' but term has return type '{s}'",
                            .{ tyenv.types.items[exp].name(tyenv), tyenv.types.items[ret_ty].name(tyenv) },
                        );
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                }

                if (td.kind.tag == .Decl) {
                    const flags = td.kind.flags;
                    if (root_flags.pure and !flags.pure) {
                        const msg = try std.fmt.allocPrint(alloc, "Used non-pure constructor '{s}' in pure expression context", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                    if (!root_flags.multi and flags.multi) {
                        const msg = try std.fmt.allocPrint(alloc, "Used multi-constructor '{s}' but this rule is not in a multi-term", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                    if (!root_flags.partial and flags.partial) {
                        const msg = try std.fmt.allocPrint(alloc, "Rule can't use partial constructor '{s}' on RHS; try moving it to if-let", .{expr.ident.name});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                }

                if (td.arg_tys.items.len != expr.args.items.len) {
                    const msg = try std.fmt.allocPrint(
                        alloc,
                        "Incorrect argument count for term '{s}': got {d}, expect {d}",
                        .{ expr.ident.name, expr.args.items.len, td.arg_tys.items.len },
                    );
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, expr.pos, msg);
                }

                let subexprs = ManagedVec<SemaExpr>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < subexprs.items.len) {
                        subexprs.items[j].deinit(alloc);
                        j += 1;
                    }
                    subexprs.deinit();
                }
                const n = @min(expr.args.items.len, td.arg_tys.items.len);
                let i: usize = 0;
                while (i < n) {
                    if (se := try _.translateExpr(alloc, tyenv, &expr.args.items[i], td.arg_tys.items[i], bindings, root_flags)) {
                        try subexprs.push(se);
                    }
                    i += 1;
                }

                return SemaExpr {
                    kind: SemaExprKind.Term,
                    ty: ret_ty,
                    term_id: tid,
                    args: subexprs,
                };
            },
            .Var => {
                const sym = try tyenv.internMut(alloc, expr.ident);
                const bv = bindings.lookup(sym) orelse {
                    const msg = try std.fmt.allocPrint(alloc, "Unknown variable '{s}'", .{expr.ident.name});
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, expr.pos, msg);
                    return null;
                };
                if (exp := expected_ty) {
                    if (bv.ty != exp) {
                        let conv_opt = try _.maybeImplicitConvertExpr(alloc, tyenv, expr, bv.ty, exp);
                        if (conv_opt != null) {
                            defer conv_opt.?.deinit(alloc);
                            return _.translateExpr(alloc, tyenv, &conv_opt.?, expected_ty, bindings, root_flags);
                        }
                        const msg = try std.fmt.allocPrint(
                            alloc,
                            "Variable '{s}' has type {s} but we need {s} in context",
                            .{ expr.ident.name, tyenv.types.items[bv.ty].name(tyenv), tyenv.types.items[exp].name(tyenv) },
                        );
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                }
                return SemaExpr {
                    kind: SemaExprKind.Var,
                    ty: bv.ty,
                    var_id: bv.id,
                };
            },
            .ConstBool => {
                if (exp := expected_ty) {
                    if (exp != TYPE_ID_BOOL) {
                        const msg = try std.fmt.allocPrint(alloc, "Boolean literal has type bool but we need {s} in context", .{tyenv.types.items[exp].name(tyenv)});
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                    }
                }
                return SemaExpr {
                    kind: SemaExprKind.ConstBool,
                    ty: TYPE_ID_BOOL,
                    bool_val: expr.bool_val,
                };
            },
            .ConstInt => {
                const exp = expected_ty orelse {
                    try tyenv.reportError(alloc, expr.pos, "integer literal in a context that needs an explicit type");
                    return null;
                };
                const sty = &tyenv.types.items[exp];
                if (!sty.isInt() and !sty.isPrim()) {
                    const msg = try std.fmt.allocPrint(alloc, "expected non-integer type {s}, but found integer literal '{d}'", .{ sty.name(tyenv), expr.int_val });
                    defer { unsafe { alloc.free(msg); } }
                    try tyenv.reportError(alloc, expr.pos, msg);
                }
                return SemaExpr {
                    kind: SemaExprKind.ConstInt,
                    ty: exp,
                    int_val: expr.int_val,
                };
            },
            .ConstPrim => {
                const sym = try tyenv.internMut(alloc, expr.ident);
                const const_ty = tyenv.const_types.get(sym) orelse {
                    try tyenv.reportError(alloc, expr.pos, "Unknown constant");
                    return null;
                };
                if (exp := expected_ty) {
                    if (const_ty != exp) {
                        const msg = try std.fmt.allocPrint(
                            alloc,
                            "Constant '{s}' has wrong type: expected {s}, but is actually {s}",
                            .{ tyenv.symName(sym), tyenv.types.items[exp].name(tyenv), tyenv.types.items[const_ty].name(tyenv) },
                        );
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                        return null;
                    }
                }
                return SemaExpr {
                    kind: SemaExprKind.ConstPrim,
                    ty: const_ty,
                    prim_sym: sym,
                };
            },
            .Let => {
                try bindings.enterScope(alloc);
                let let_defs = ManagedVec<SemaLetBinding>.init(alloc);
                errdefer {
                    let j: usize = 0;
                    while (j < let_defs.items.len) {
                        let_defs.items[j].deinit(alloc);
                        j += 1;
                    }
                    let_defs.deinit();
                }
                for (d of expr.defs.items) {
                    const vname = try tyenv.internMut(alloc, d.var_ident);
                    const tid = tyenv.getTypeByName(d.ty) orelse {
                        const msg = try std.fmt.allocPrint(alloc, "Unknown type {s} for variable '{s}'", .{ d.ty.name, d.var_ident.name });
                        defer { unsafe { alloc.free(msg); } }
                        try tyenv.reportError(alloc, expr.pos, msg);
                        continue;
                    };
                    const val_ast = d.val orelse continue;
                    const val_opt = try _.translateExpr(alloc, tyenv, val_ast, tid, bindings, root_flags);
                    const val_sema = val_opt orelse continue;
                    let boxed_val = try unsafe { alloc.create(SemaExpr) };
                    boxed_val.* = val_sema;
                    const vid = try bindings.addVar(alloc, vname, tid);
                    try let_defs.push(SemaLetBinding {
                        var_id: vid,
                        ty: tid,
                        expr: boxed_val,
                    });
                }

                const body_ast = expr.body orelse {
                    bindings.exitScope();
                    let j: usize = 0;
                    while (j < let_defs.items.len) {
                        let_defs.items[j].deinit(alloc);
                        j += 1;
                    }
                    let_defs.deinit();
                    return null;
                };
                const body_opt = try _.translateExpr(alloc, tyenv, body_ast, expected_ty, bindings, root_flags);
                bindings.exitScope();

                const body_sema = body_opt orelse {
                    let j: usize = 0;
                    while (j < let_defs.items.len) {
                        let_defs.items[j].deinit(alloc);
                        j += 1;
                    }
                    let_defs.deinit();
                    return null;
                };
                const body_ty = body_sema.ty;
                let boxed_body = try unsafe { alloc.create(SemaExpr) };
                boxed_body.* = body_sema;

                return SemaExpr {
                    kind: SemaExprKind.Let,
                    ty: body_ty,
                    bindings: let_defs,
                    body: boxed_body,
                };
            },
        }
    }

    fn translateIfLet(
        alloc: std.mem.Allocator,
        tyenv: *TypeEnv,
        iflet: *const AstIfLet,
        bindings: *Bindings,
        root_flags: TermFlags,
    ): !SemaIfLet? {
        const rhs_opt = try _.translateExpr(alloc, tyenv, &iflet.expr, null, bindings, root_flags.onLhs());
        let rhs = rhs_opt orelse return null;
        errdefer rhs.deinit(alloc);
        const lhs_opt = try _.translatePattern(alloc, tyenv, &iflet.pattern, rhs.ty, bindings);
        const lhs = lhs_opt orelse {
            rhs.deinit(alloc);
            return null;
        };
        return SemaIfLet { lhs: lhs, rhs: rhs };
    }
}

fn detectExtractorCycle(
    alloc: std.mem.Allocator,
    node: TermId,
    graph: *ManagedAutoMap<TermId, ManagedVec<TermId> >,
    state: *ManagedAutoMap<TermId, u8>,
    path: *ManagedVec<TermId>,
): !bool {
    const st = state.get(node) orelse 0;
    if (st == 1) {
        try path.push(node);
        return true;
    }
    if (st == 2) return false;

    try state.put(node, 1);
    try path.push(node);

    if (callees := graph.getPtr(node)) {
        for (callee of callees.items) {
            if (try detectExtractorCycle(alloc, callee, graph, state, path)) {
                return true;
            }
        }
    }

    * = path.pop();
    try state.put(node, 2);
    return false;
}

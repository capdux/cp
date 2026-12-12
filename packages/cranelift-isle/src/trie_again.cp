// A strongly-normalizing intermediate representation for ISLE rules.
// Chosen to closely reflect operations we can emit in generated code.
// Ported from `crates.io/cranelift-isle@0.138.1/src/trie_again.rs`.

const std = @import("std");
import { Pos } from "./files.cp";
import { IsleError, Span } from "./error.cp";
import { DisjointSets } from "./disjointsets.cp";
import { StableSet } from "./stablemapset.cp";
import {
    Sym,
    TypeId,
    VariantId,
    TermId,
    RuleId,
    VarId,
    TypeEnv,
} from "./sema_types.cp";
import {
    TermEnv,
    TermKindTag,
    ExtractorKindTag,
    SemaPattern,
    SemaPatternKind,
    SemaExpr,
    SemaExprKind,
    SemaRule,
} from "./sema.cp";

/// A field index in a tuple, struct, or enum variant.
pub type TupleIndex = u8;
/// A hash-consed identifier for a binding, stored in a `RuleSet`.
pub type BindingId = u16;

/// Discriminant for `Binding`.
pub enum BindingKind {
    ConstBool,
    ConstInt,
    ConstPrim,
    Argument,
    Extractor,
    Constructor,
    Iterator,
    MakeVariant,
    MatchVariant,
    MakeStruct,
    ExtractStruct,
    MakeSome,
    MatchSome,
    MatchTuple,
}

/// Bindings represent anything bound to a variable name in generated code:
/// expressions (constants, function calls) and pattern-match extractions.
pub struct Binding {
    pub kind: BindingKind = BindingKind.ConstBool;
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub sym_val: Sym = 0;
    pub ty: TypeId = 0;
    pub term: TermId = 0;
    pub variant: VariantId = 0;
    pub index: TupleIndex = 0;
    pub source: BindingId = 0;
    pub instance: u32 = 0;
    pub params: std.ArrayListUnmanaged(BindingId) = std.ArrayListUnmanaged(BindingId).empty;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.params.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Binding {
        let p = std.ArrayListUnmanaged(BindingId).empty;
        errdefer p.deinit(alloc);
        try p.appendSlice(alloc, _.params.items);
        return Binding {
            kind: _.kind,
            bool_val: _.bool_val,
            int_val: _.int_val,
            sym_val: _.sym_val,
            ty: _.ty,
            term: _.term,
            variant: _.variant,
            index: _.index,
            source: _.source,
            instance: _.instance,
            params: p,
        };
    }

    /// Structural equality between two `Binding` values.
    pub fn eql(other: Binding): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .ConstBool => return _.bool_val == other.bool_val and _.ty == other.ty,
            .ConstInt => return _.int_val == other.int_val and _.ty == other.ty,
            .ConstPrim => return _.sym_val == other.sym_val,
            .Argument => return _.index == other.index,
            .Extractor => return _.term == other.term and _.source == other.source,
            .Constructor => {
                if (_.term != other.term or _.instance != other.instance) return false;
                return std.mem.eql(BindingId, _.params.items, other.params.items);
            },
            .Iterator => return _.source == other.source,
            .MakeVariant => {
                if (_.ty != other.ty or _.variant != other.variant) return false;
                return std.mem.eql(BindingId, _.params.items, other.params.items);
            },
            .MatchVariant => return _.source == other.source and _.variant == other.variant and _.index == other.index,
            .MakeStruct => {
                if (_.ty != other.ty) return false;
                return std.mem.eql(BindingId, _.params.items, other.params.items);
            },
            .ExtractStruct => return _.source == other.source and _.index == other.index,
            .MakeSome => return _.source == other.source,
            .MatchSome => return _.source == other.source,
            .MatchTuple => return _.source == other.source and _.index == other.index,
        }
    }

    /// Compute a 64-bit hash of this `Binding` for hash-consing.
    pub fn hash64(): u64 {
        let h: u64 = 14695981039346656037;
        h = mixU64(h, @intFromEnum(_.kind));
        switch (_.kind) {
            .ConstBool => {
                h = mixU64(h, if (_.bool_val) 1 else 0);
                h = mixU64(h, _.ty);
            },
            .ConstInt => {
                const bits: u128 = @bitCast(_.int_val);
                h = mixU64(h, @truncate(bits));
                h = mixU64(h, @truncate(bits >> 64));
                h = mixU64(h, _.ty);
            },
            .ConstPrim => h = mixU64(h, _.sym_val),
            .Argument => h = mixU64(h, _.index),
            .Extractor => {
                h = mixU64(h, _.term);
                h = mixU64(h, _.source);
            },
            .Constructor => {
                h = mixU64(h, _.term);
                h = mixU64(h, _.instance);
                for (p of _.params.items) h = mixU64(h, p);
            },
            .Iterator, .MakeSome, .MatchSome => h = mixU64(h, _.source),
            .MakeVariant => {
                h = mixU64(h, _.ty);
                h = mixU64(h, _.variant);
                for (p of _.params.items) h = mixU64(h, p);
            },
            .MatchVariant => {
                h = mixU64(h, _.source);
                h = mixU64(h, _.variant);
                h = mixU64(h, _.index);
            },
            .MakeStruct => {
                h = mixU64(h, _.ty);
                for (p of _.params.items) h = mixU64(h, p);
            },
            .ExtractStruct, .MatchTuple => {
                h = mixU64(h, _.source);
                h = mixU64(h, _.index);
            },
        }
        return h;
    }

    /// Append all `BindingId`s that must be evaluated before this binding into `out`.
    pub fn collectSources(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(BindingId)): !void {
        switch (_.kind) {
            .ConstBool, .ConstInt, .ConstPrim, .Argument => {},
            .Extractor, .Iterator, .MatchVariant, .ExtractStruct, .MakeSome, .MatchSome, .MatchTuple => {
                try out.append(alloc, _.source);
            },
            .Constructor, .MakeVariant, .MakeStruct => {
                try out.appendSlice(alloc, _.params.items);
            },
        }
    }

    /// Return the `TermId` referenced by this binding, if any.
    pub fn referencedTerm(tyenv: *const TypeEnv, termenv: *const TermEnv): TermId? {
        switch (_.kind) {
            .Extractor, .Constructor => return _.term,
            .MakeVariant => return termenv.getVariantTerm(tyenv, _.ty, _.variant),
            else => return null,
        }
    }
}

fn mixU64(h: u64, val: u64): u64 {
    return (h ^ val) *% 1099511628211;
}

/// Discriminant for `Constraint`.
pub enum ConstraintKind {
    Variant,
    Struct,
    ConstBool,
    ConstInt,
    ConstPrim,
    Some,
}

/// Pattern matches which can fail. A rule applies constraints to binding sites to determine
/// whether the rule matches.
pub struct Constraint {
    pub kind: ConstraintKind = ConstraintKind.Some;
    pub ty: TypeId = 0;
    pub variant: VariantId = 0;
    pub fields: TupleIndex = 0;
    pub bool_val: bool = false;
    pub int_val: i128 = 0;
    pub prim_val: Sym = 0;

    /// Check exact equality between two constraints.
    pub fn eql(other: Constraint): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Variant => return _.ty == other.ty and _.variant == other.variant and _.fields == other.fields,
            .Struct => return _.ty == other.ty and _.fields == other.fields,
            .ConstBool => return _.bool_val == other.bool_val and _.ty == other.ty,
            .ConstInt => return _.int_val == other.int_val and _.ty == other.ty,
            .ConstPrim => return _.prim_val == other.prim_val,
            .Some => return true,
        }
    }

    /// Compare two constraints deterministically for sorting.
    pub fn cmp(other: Constraint): i32 {
        const ka = @intFromEnum(_.kind);
        const kb = @intFromEnum(other.kind);
        if (ka < kb) return -1;
        if (ka > kb) return 1;
        switch (_.kind) {
            .Variant => {
                if (_.ty != other.ty) return if (_.ty < other.ty) -1 else 1;
                if (_.variant != other.variant) return if (_.variant < other.variant) -1 else 1;
                if (_.fields != other.fields) return if (_.fields < other.fields) -1 else 1;
                return 0;
            },
            .Struct => {
                if (_.ty != other.ty) return if (_.ty < other.ty) -1 else 1;
                if (_.fields != other.fields) return if (_.fields < other.fields) -1 else 1;
                return 0;
            },
            .ConstBool => {
                if (_.bool_val != other.bool_val) return if (!_.bool_val and other.bool_val) -1 else 1;
                if (_.ty != other.ty) return if (_.ty < other.ty) -1 else 1;
                return 0;
            },
            .ConstInt => {
                if (_.int_val != other.int_val) return if (_.int_val < other.int_val) -1 else 1;
                if (_.ty != other.ty) return if (_.ty < other.ty) -1 else 1;
                return 0;
            },
            .ConstPrim => {
                if (_.prim_val != other.prim_val) return if (_.prim_val < other.prim_val) -1 else 1;
                return 0;
            },
            .Some => return 0,
        }
    }

    /// Return the nested `Binding`s produced by matching this constraint against `source`.
    pub fn bindingsFor(alloc: std.mem.Allocator, source: BindingId): !std.ArrayListUnmanaged(Binding) {
        let out = std.ArrayListUnmanaged(Binding).empty;
        errdefer out.deinit(alloc);
        switch (_.kind) {
            .ConstBool, .ConstInt, .ConstPrim => {},
            .Some => {
                try out.append(alloc, Binding {
                    kind: BindingKind.MatchSome,
                    source: source,
                });
            },
            .Variant => {
                let f: u8 = 0;
                while (f < _.fields) {
                    try out.append(alloc, Binding {
                        kind: BindingKind.MatchVariant,
                        source: source,
                        variant: _.variant,
                        index: f,
                    });
                    f += 1;
                }
            },
            .Struct => {
                let f: u8 = 0;
                while (f < _.fields) {
                    try out.append(alloc, Binding {
                        kind: BindingKind.ExtractStruct,
                        source: source,
                        index: f,
                    });
                    f += 1;
                }
            },
        }
        return out;
    }

    /// Determine whether this constraint could be compatible with a given binding.
    pub fn compatible(binding: *const Binding): bool {
        if (_.kind == .Variant and binding.kind == .MakeVariant) {
            return binding.ty == _.ty and binding.variant == _.variant;
        }
        if (_.kind == .ConstInt and binding.kind == .ConstInt) {
            return _.int_val == binding.int_val and _.ty == binding.ty;
        }
        return true;
    }
}

/// Records whether a given pair of rules can both match on some input.
pub struct Overlap {
    pub overlaps: bool = false;
    pub subset: bool = false;

    pub static fn no(): Overlap {
        return Overlap { overlaps: false, subset: false };
    }

    pub static fn yes(subset: bool): Overlap {
        return Overlap { overlaps: true, subset: subset };
    }
}

/// Conflicting constraints discovered while normalizing a rule.
struct UnreachableDetail {
    pos: Pos = Pos.defaultPos();
    constraint_a: Constraint = Constraint {},
    constraint_b: Constraint = Constraint {},
}

/// A normalized term-rewriting rule. All `BindingId`s refer to the enclosing `RuleSet`.
pub struct TrieRule {
    pub id: RuleId = 0;
    pub pos: Pos = Pos.defaultPos();
    pub constraints: std.AutoHashMapUnmanaged(BindingId, Constraint) = std.AutoHashMapUnmanaged(BindingId, Constraint).empty;
    pub equals: DisjointSets<BindingId> = DisjointSets<BindingId>.empty();
    pub iterators: StableSet<BindingId> = StableSet<BindingId>.new();
    pub prio: i64 = 0;
    pub name: Sym? = null;
    pub impure: std.ArrayListUnmanaged(BindingId) = std.ArrayListUnmanaged(BindingId).empty;
    pub result: BindingId = 0;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.constraints.deinit(alloc);
        _.equals.deinit(alloc);
        _.iterators.deinit(alloc);
        _.impure.deinit(alloc);
    }

    /// Return the total number of constrained binding sites (concrete + equality).
    pub fn totalConstraints(): usize {
        return _.constraints.count() + _.equals.len();
    }

    /// Return the constraint on `source`, if any.
    pub fn getConstraint(source: BindingId): Constraint? {
        return _.constraints.get(source);
    }

    /// Return whether `self` and `other` can both match on some input, and if so whether one is a
    /// subset of the other.
    pub fn mayOverlap(other: *const TrieRule): Overlap {
        const self_smaller = _.constraints.count() <= other.constraints.count();
        let small_constraints = if (self_smaller) &_.constraints else &other.constraints;
        let big_constraints = if (self_smaller) &other.constraints else &_.constraints;

        let subset = _.equals.isEmpty() and other.equals.isEmpty();

        let it = small_constraints.iterator();
        while (entry := it.next()) {
            const bid = entry.key_ptr.*;
            const ca = entry.value_ptr.*;
            if (cb := big_constraints.get(bid)) {
                if (!ca.eql(cb)) {
                    return Overlap.no();
                }
            } else {
                subset = false;
            }
        }
        return Overlap.yes(subset);
    }

    fn setConstraint(*_, alloc: std.mem.Allocator, source: BindingId, constraint: Constraint): !UnreachableDetail? {
        if (existing := _.constraints.get(source)) {
            if (!existing.eql(constraint)) {
                return UnreachableDetail {
                    pos: _.pos,
                    constraint_a: existing,
                    constraint_b: constraint,
                };
            }
            return null;
        }
        try _.constraints.put(alloc, source, constraint);
        return null;
    }
}

/// A collection of normalized `TrieRule`s and hash-consed `Binding`s for a single term.
pub struct RuleSet {
    pub rules: std.ArrayListUnmanaged(TrieRule) = std.ArrayListUnmanaged(TrieRule).empty;
    pub bindings: std.ArrayListUnmanaged(Binding) = std.ArrayListUnmanaged(Binding).empty;
    pub binding_buckets: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(BindingId)) = std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(BindingId)).empty;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(alloc);
            i += 1;
        }
        _.rules.deinit(alloc);
        i = 0;
        while (i < _.bindings.items.len) {
            _.bindings.items[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit(alloc);
        let it = _.binding_buckets.valueIterator();
        while (bucket := it.next()) {
            bucket.deinit(alloc);
        }
        _.binding_buckets.deinit(alloc);
    }

    /// Find an existing `BindingId` matching `binding`, if present.
    pub fn findBinding(binding: *const Binding): BindingId? {
        const h = binding.hash64();
        if (bucket := _.binding_buckets.get(h)) {
            for (bid of bucket.items) {
                if (_.bindings.items[bid].eql(binding.*)) {
                    return bid;
                }
            }
        }
        return null;
    }

    /// Hash-cons `binding`, returning its existing or newly allocated `BindingId`.
    /// Takes ownership of `binding` if inserted, or frees `binding` if deduplicated.
    pub fn dedupBinding(*_, alloc: std.mem.Allocator, move binding: Binding): !BindingId {
        let b = move binding;
        const h = b.hash64();
        if (bucket := _.binding_buckets.get(h)) {
            for (bid of bucket.items) {
                if (_.bindings.items[bid].eql(b)) {
                    b.deinit(alloc);
                    return bid;
                }
            }
        }
        const new_id: BindingId = @intCast(_.bindings.items.len);
        try _.bindings.append(alloc, b);
        let gop = try _.binding_buckets.getOrPut(alloc, h);
        if (!gop.found_existing) {
            gop.value_ptr.* = std.ArrayListUnmanaged(BindingId).empty;
        }
        try gop.value_ptr.append(alloc, new_id);
        return new_id;
    }
}

/// Association between a `TermId` and its compiled `RuleSet`.
pub struct TermRuleSet {
    pub term_id: TermId = 0;
    pub ruleset: RuleSet = RuleSet {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ruleset.deinit(alloc);
    }
}

/// Result of `build(termenv)`.
pub struct BuildResult {
    pub terms: std.ArrayListUnmanaged(TermRuleSet) = std.ArrayListUnmanaged(TermRuleSet).empty;
    pub errors: std.ArrayListUnmanaged(IsleError) = std.ArrayListUnmanaged(IsleError).empty;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.terms.items.len) {
            _.terms.items[i].deinit(alloc);
            i += 1;
        }
        _.terms.deinit(alloc);
        i = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(alloc);
            i += 1;
        }
        _.errors.deinit(alloc);
    }
}

struct DeferredConstraint {
    binding: BindingId = 0;
    constraint: Constraint = Constraint {},
}

struct RuleSetBuilder {
    current_rule: TrieRule = TrieRule {},
    impure_instance: u32 = 0,
    unreachable: std.ArrayListUnmanaged(UnreachableDetail) = std.ArrayListUnmanaged(UnreachableDetail).empty,
    rules: RuleSet = RuleSet {},

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.current_rule.deinit(alloc);
        _.unreachable.deinit(alloc);
        _.rules.deinit(alloc);
    }

    fn setConstraint(*_, alloc: std.mem.Allocator, input: BindingId, constraint: Constraint): !std.ArrayListUnmanaged(BindingId) {
        if (err_detail := try _.current_rule.setConstraint(alloc, input, constraint)) {
            try _.unreachable.append(alloc, err_detail);
        }
        let nested = try constraint.bindingsFor(alloc, input);
        defer nested.deinit(alloc);

        let out = std.ArrayListUnmanaged(BindingId).empty;
        errdefer out.deinit(alloc);
        for (b of nested.items) {
            const bid = try _.rules.dedupBinding(alloc, b);
            try out.append(alloc, bid);
        }
        return out;
    }

    fn normalizeEquivalenceClasses(*_, alloc: std.mem.Allocator): !void {
        let deferred = std.ArrayListUnmanaged(DeferredConstraint).empty;
        defer deferred.deinit(alloc);

        let it = _.current_rule.constraints.iterator();
        while (entry := it.next()) {
            const bid = entry.key_ptr.*;
            const con = entry.value_ptr.*;
            if (root := _.current_rule.equals.findMut(bid)) {
                try deferred.append(alloc, DeferredConstraint {
                    binding: root,
                    constraint: con,
                });
            }
        }

        while (deferred.items.len > 0) {
            const item = deferred.pop().?;
            let set = try _.current_rule.equals.removeSetOf(alloc, item.binding);
            defer set.deinit(alloc);
            if (set.items.len == 0) continue;

            const base = set.items[0];
            let base_fields = try _.setConstraint(alloc, base, item.constraint);
            defer base_fields.deinit(alloc);

            for (x of base_fields.items) {
                if (xc := _.current_rule.getConstraint(x)) {
                    try deferred.append(alloc, DeferredConstraint { binding: x, constraint: xc });
                }
            }

            let idx: usize = 1;
            while (idx < set.items.len) {
                const b = set.items[idx];
                let b_fields = try _.setConstraint(alloc, b, item.constraint);
                defer b_fields.deinit(alloc);

                const n = @min(base_fields.items.len, b_fields.items.len);
                let j: usize = 0;
                while (j < n) {
                    const x = base_fields.items[j];
                    const y = b_fields.items[j];
                    if (yc := _.current_rule.getConstraint(y)) {
                        try deferred.append(alloc, DeferredConstraint { binding: y, constraint: yc });
                    }
                    if (x != y) {
                        try _.current_rule.equals.merge(alloc, x, y);
                    }
                    j += 1;
                }
                idx += 1;
            }
        }
    }

    fn visitPattern(
        *_,
        alloc: std.mem.Allocator,
        pat: *const SemaPattern,
        input: BindingId,
        termenv: *const TermEnv,
        vars: *std.AutoHashMapUnmanaged(VarId, BindingId),
    ): !void {
        switch (pat.kind) {
            .BindPattern => {
                try vars.put(alloc, pat.var_id, input);
                if (sp := pat.subpat) {
                    try _.visitPattern(alloc, sp, input, termenv, vars);
                }
            },
            .Var => {
                if (var_val := vars.get(pat.var_id)) {
                    if (input != var_val) {
                        try _.current_rule.equals.merge(alloc, input, var_val);
                    }
                }
            },
            .ConstBool => {
                let res = try _.setConstraint(alloc, input, Constraint {
                    kind: ConstraintKind.ConstBool,
                    ty: pat.ty,
                    bool_val: pat.bool_val,
                });
                res.deinit(alloc);
            },
            .ConstInt => {
                let res = try _.setConstraint(alloc, input, Constraint {
                    kind: ConstraintKind.ConstInt,
                    ty: pat.ty,
                    int_val: pat.int_val,
                });
                res.deinit(alloc);
            },
            .ConstPrim => {
                let res = try _.setConstraint(alloc, input, Constraint {
                    kind: ConstraintKind.ConstPrim,
                    prim_val: pat.prim_sym,
                });
                res.deinit(alloc);
            },
            .Term => {
                const td = &termenv.terms.items[pat.term_id];
                let arg_vals = std.ArrayListUnmanaged(BindingId).empty;
                defer arg_vals.deinit(alloc);

                switch (td.kind.tag) {
                    .EnumVariant => {
                        arg_vals = try _.setConstraint(alloc, input, Constraint {
                            kind: ConstraintKind.Variant,
                            ty: pat.ty,
                            variant: td.kind.variant,
                            fields: @intCast(td.arg_tys.items.len),
                        });
                    },
                    .Struct => {
                        arg_vals = try _.setConstraint(alloc, input, Constraint {
                            kind: ConstraintKind.Struct,
                            ty: pat.ty,
                            fields: @intCast(td.arg_tys.items.len),
                        });
                    },
                    .Decl => {
                        const is_infallible = td.kind.extractor_kind.tag == .ExternalExtractor and td.kind.extractor_kind.infallible;
                        const is_multi = td.kind.flags.multi;
                        let src = try _.rules.dedupBinding(alloc, Binding {
                            kind: BindingKind.Extractor,
                            term: pat.term_id,
                            source: input,
                        });

                        if (is_multi) {
                            * = try _.current_rule.iterators.insert(alloc, src);
                            src = try _.rules.dedupBinding(alloc, Binding {
                                kind: BindingKind.Iterator,
                                source: src,
                            });
                        } else if (!is_infallible) {
                            let some_b = try _.setConstraint(alloc, src, Constraint { kind: ConstraintKind.Some });
                            defer some_b.deinit(alloc);
                            if (some_b.items.len > 0) {
                                src = some_b.items[0];
                            }
                        }

                        if (pat.args.items.len == 1) {
                            try arg_vals.append(alloc, src);
                        } else if (pat.args.items.len > 1) {
                            let f: u8 = 0;
                            while (f < pat.args.items.len) {
                                const tb = try _.rules.dedupBinding(alloc, Binding {
                                    kind: BindingKind.MatchTuple,
                                    source: src,
                                    index: f,
                                });
                                try arg_vals.append(alloc, tb);
                                f += 1;
                            }
                        }
                    },
                }

                const n = @min(pat.args.items.len, arg_vals.items.len);
                let i: usize = 0;
                while (i < n) {
                    try _.visitPattern(alloc, &pat.args.items[i], arg_vals.items[i], termenv, vars);
                    i += 1;
                }
            },
            .And => {
                for (child of pat.args.items) {
                    try _.visitPattern(alloc, &child, input, termenv, vars);
                }
            },
            .Wildcard => {},
        }
    }

    fn visitExpr(
        *_,
        alloc: std.mem.Allocator,
        expr: *const SemaExpr,
        termenv: *const TermEnv,
        vars: *const std.AutoHashMapUnmanaged(VarId, BindingId),
    ): !BindingId {
        switch (expr.kind) {
            .ConstBool => {
                return _.rules.dedupBinding(alloc, Binding {
                    kind: BindingKind.ConstBool,
                    ty: expr.ty,
                    bool_val: expr.bool_val,
                });
            },
            .ConstInt => {
                return _.rules.dedupBinding(alloc, Binding {
                    kind: BindingKind.ConstInt,
                    ty: expr.ty,
                    int_val: expr.int_val,
                });
            },
            .ConstPrim => {
                return _.rules.dedupBinding(alloc, Binding {
                    kind: BindingKind.ConstPrim,
                    sym_val: expr.prim_sym,
                });
            },
            .Var => {
                return vars.get(expr.var_id) orelse 0;
            },
            .Let => {
                let local_vars = try vars.clone(alloc);
                defer local_vars.deinit(alloc);
                for (b of expr.bindings.items) {
                    if (be := b.expr) {
                        const val_id = try _.visitExpr(alloc, be, termenv, &local_vars);
                        try local_vars.put(alloc, b.var_id, val_id);
                    }
                }
                if (body := expr.body) {
                    return _.visitExpr(alloc, body, termenv, &local_vars);
                }
                return 0;
            },
            .Term => {
                const td = &termenv.terms.items[expr.term_id];
                let param_ids = std.ArrayListUnmanaged(BindingId).empty;
                errdefer param_ids.deinit(alloc);
                for (arg of expr.args.items) {
                    const aid = try _.visitExpr(alloc, &arg, termenv, vars);
                    try param_ids.append(alloc, aid);
                }
                switch (td.kind.tag) {
                    .EnumVariant => {
                        return _.rules.dedupBinding(alloc, Binding {
                            kind: BindingKind.MakeVariant,
                            ty: expr.ty,
                            variant: td.kind.variant,
                            params: param_ids,
                        });
                    },
                    .Struct => {
                        return _.rules.dedupBinding(alloc, Binding {
                            kind: BindingKind.MakeStruct,
                            ty: expr.ty,
                            params: param_ids,
                        });
                    },
                    .Decl => {
                        const flags = td.kind.flags;
                        let inst: u32 = 0;
                        if (!flags.pure) {
                            _.impure_instance += 1;
                            inst = _.impure_instance;
                        }
                        let src = try _.rules.dedupBinding(alloc, Binding {
                            kind: BindingKind.Constructor,
                            term: expr.term_id,
                            instance: inst,
                            params: param_ids,
                        });
                        if (flags.multi) {
                            * = try _.current_rule.iterators.insert(alloc, src);
                            src = try _.rules.dedupBinding(alloc, Binding {
                                kind: BindingKind.Iterator,
                                source: src,
                            });
                        } else if (flags.partial) {
                            src = try _.rules.dedupBinding(alloc, Binding {
                                kind: BindingKind.MatchSome,
                                source: src,
                            });
                        }
                        if (!flags.pure) {
                            try _.current_rule.impure.append(alloc, src);
                        }
                        return src;
                    },
                }
            },
        }
    }

    fn exprAsPattern(*_, alloc: std.mem.Allocator, expr: BindingId): !void {
        let todo = std.ArrayListUnmanaged(BindingId).empty;
        defer todo.deinit(alloc);
        try todo.append(alloc, expr);

        while (todo.items.len > 0) {
            const cur = todo.pop().?;
            let b = &_.rules.bindings.items[cur];
            try b.collectSources(alloc, &todo);
            if (b.kind == .MatchSome) {
                let ignored = try _.setConstraint(alloc, b.source, Constraint { kind: ConstraintKind.Some });
                ignored.deinit(alloc);
            }
        }
    }

    fn addRule(*_, alloc: std.mem.Allocator, rule: *const SemaRule, termenv: *const TermEnv, errors: *std.ArrayListUnmanaged(IsleError)): !void {
        _.impure_instance = 0;
        _.current_rule = TrieRule {
            id: rule.id,
            pos: rule.pos,
            prio: rule.prio,
            name: rule.name,
        };

        let vars = std.AutoHashMapUnmanaged(VarId, BindingId).empty;
        defer vars.deinit(alloc);

        // Visit root arguments.
        let i: usize = 0;
        while (i < rule.args.items.len) {
            const arg_bid = try _.rules.dedupBinding(alloc, Binding {
                kind: BindingKind.Argument,
                index: @intCast(i),
            });
            try _.visitPattern(alloc, &rule.args.items[i], arg_bid, termenv, &vars);
            i += 1;
        }

        // Visit if-let clauses.
        for (ifl of rule.iflets.items) {
            const sub_expr = try _.visitExpr(alloc, &ifl.rhs, termenv, &vars);
            try _.exprAsPattern(alloc, sub_expr);
            try _.visitPattern(alloc, &ifl.lhs, sub_expr, termenv, &vars);
        }

        // Visit RHS expression.
        let res = try _.visitExpr(alloc, &rule.rhs, termenv, &vars);
        if (termenv.terms.items[rule.root_term].isPartial()) {
            res = try _.rules.dedupBinding(alloc, Binding {
                kind: BindingKind.MakeSome,
                source: res,
            });
        }
        _.current_rule.result = res;

        try _.normalizeEquivalenceClasses(alloc);

        if (_.unreachable.items.len == 0) {
            const finished = _.current_rule;
            _.current_rule = TrieRule {};
            try _.rules.rules.append(alloc, finished);
        } else {
            _.current_rule.deinit(alloc);
            _.current_rule = TrieRule {};
            for (u of _.unreachable.items) {
                try errors.append(alloc, try IsleError.unreachableError(
                    alloc,
                    "rule requires binding to match conflicting constraints",
                    Span.newSingle(u.pos),
                ));
            }
            _.unreachable.clearRetainingCapacity();
        }
    }
}

/// Construct a `RuleSet` for each term in `termenv` that has rules, sorted by `TermId`.
pub fn build(alloc: std.mem.Allocator, termenv: *const TermEnv): !BuildResult {
    let errors = std.ArrayListUnmanaged(IsleError).empty;
    errdefer {
        let i: usize = 0;
        while (i < errors.items.len) {
            errors.items[i].deinit(alloc);
            i += 1;
        }
        errors.deinit(alloc);
    }

    let builders = std.AutoHashMapUnmanaged(TermId, RuleSetBuilder).empty;
    defer {
        let it = builders.valueIterator();
        while (b := it.next()) {
            b.deinit(alloc);
        }
        builders.deinit(alloc);
    }

    for (rule of termenv.rules.items) {
        let gop = try builders.getOrPut(alloc, rule.root_term);
        if (!gop.found_existing) {
            gop.value_ptr.* = RuleSetBuilder {};
        }
        try gop.value_ptr.addRule(alloc, &rule, termenv, &errors);
    }

    let terms = std.ArrayListUnmanaged(TermRuleSet).empty;
    errdefer {
        let i: usize = 0;
        while (i < terms.items.len) {
            terms.items[i].deinit(alloc);
            i += 1;
        }
        terms.deinit(alloc);
    }

    let it = builders.iterator();
    while (entry := it.next()) {
        const tid = entry.key_ptr.*;
        const rs = entry.value_ptr.rules;
        entry.value_ptr.rules = RuleSet {};
        try terms.append(alloc, TermRuleSet {
            term_id: tid,
            ruleset: rs,
        });
    }

    // Sort by TermId for deterministic output.
    let i: usize = 1;
    while (i < terms.items.len) {
        const key = terms.items[i];
        let j = i;
        while (j > 0 and terms.items[j - 1].term_id > key.term_id) {
            terms.items[j] = terms.items[j - 1];
            j -= 1;
        }
        terms.items[j] = key;
        i += 1;
    }

    return BuildResult {
        terms: terms,
        errors: errors,
    };
}

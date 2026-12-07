// Cassowary incremental simplex / dual-simplex constraint solver.
// Ported 1:1 from `crates.io/cassowary@0.3.0` (`src/solver_impl.rs`).

const std = @import("std");

import {
    Variable,
    Term,
    Expression,
    REQUIRED,
    strengthClip,
    RelationalOperator,
    relationalOperatorEq,
    Constraint,
    SymbolType,
    Symbol,
    nearZero,
    Row,
    AddConstraintError,
    RemoveConstraintError,
    RemoveConstraintErrorKind,
    AddEditVariableError,
    RemoveEditVariableError,
    SuggestValueError,
    InternalSolverError,
    VarChange,
} from "./types.cp";

struct Tag {
    marker: Symbol;
    other: Symbol;
}

struct EditInfo {
    tag: Tag;
    constraint: Constraint;
    constant: f64;
}

struct VarData {
    value: f64;
    symbol: Symbol;
    ref_count: usize;
}

struct CreatedRow {
    row: Row;
    tag: Tag;
}

struct LeavingRow {
    symbol: Symbol;
    row: Row;
}

struct ArtificialResult {
    ok: bool;
    satisfied: bool;
    message: []const u8;
}

/// A constraint solver using the Cassowary incremental simplex algorithm.
pub struct Solver {
    alloc: std.mem.Allocator;
    /// Active constraints keyed by `Constraint.id` -> `Tag`.
    cns: std.AutoHashMapUnmanaged(usize, Tag);
    /// Per-variable tracking `(last_reported_value, external_symbol, ref_count)`.
    var_data: std.AutoHashMapUnmanaged(Variable, VarData);
    /// Reverse lookup from external tableau `Symbol` to `Variable`.
    var_for_symbol: std.AutoHashMapUnmanaged(Symbol, Variable);
    /// Reusable buffer returned by `fetchChanges()`.
    public_changes: std.ArrayListUnmanaged(VarChange);
    /// Set of variables whose values may have changed since the last `fetchChanges()`.
    changed: std.AutoHashMapUnmanaged(Variable, void);
    should_clear_changes: bool;
    /// Basic tableau rows keyed by their basic `Symbol`.
    rows: std.AutoHashMapUnmanaged(Symbol, Row);
    /// Active edit variables keyed by `Variable`.
    edits: std.AutoHashMapUnmanaged(Variable, EditInfo);
    /// Non-external rows whose constant became negative during dual updates.
    infeasible_rows: std.ArrayListUnmanaged(Symbol);
    /// Primary objective row minimized by Phase 2 simplex.
    objective: Row;
    /// Optional artificial objective row used during Phase 1 feasibility.
    has_artificial: bool;
    artificial: Row;
    /// Monotonic symbol ID generator (starts at 1; 0 is reserved for Invalid).
    id_tick: usize;

    /// Construct a new empty Cassowary `Solver` backed by `alloc`.
    pub static fn init(alloc: std.mem.Allocator): Solver {
        return Solver {
            alloc: alloc,
            cns: .empty,
            var_data: .empty,
            var_for_symbol: .empty,
            public_changes: .empty,
            changed: .empty,
            should_clear_changes: false,
            rows: .empty,
            edits: .empty,
            infeasible_rows: .empty,
            objective: Row.init(0.0),
            has_artificial: false,
            artificial: Row.init(0.0),
            id_tick: 1,
        };
    }

    /// Releases all heap memory owned by the solver.
    pub fn deinit(*_) {
        _.freeAllRows();
        _.freeAllEdits();
        _.cns.deinit(_.alloc);
        _.var_data.deinit(_.alloc);
        _.var_for_symbol.deinit(_.alloc);
        _.public_changes.deinit(_.alloc);
        _.changed.deinit(_.alloc);
        _.rows.deinit(_.alloc);
        _.edits.deinit(_.alloc);
        _.infeasible_rows.deinit(_.alloc);
        _.objective.deinit(_.alloc);
        _.artificial.deinit(_.alloc);
    }

    fn freeAllRows(*_) {
        let it = _.rows.iterator();
        while (entry := it.next()) {
            entry.value_ptr.deinit(_.alloc);
        }
        _.rows.clearRetainingCapacity();
    }

    fn freeAllEdits(*_) {
        let it = _.edits.iterator();
        while (entry := it.next()) {
            entry.value_ptr.constraint.deinit(_.alloc);
        }
        _.edits.clearRetainingCapacity();
    }

    /// Add multiple constraints to the solver in order.
    pub fn addConstraints(*_, constraints: []const Constraint): AddConstraintError {
        let i: usize = 0;
        while (i < constraints.len) {
            const res = _.addConstraint(&constraints[i]);
            if (res.isErr()) return res;
            i += 1;
        }
        return AddConstraintError.ok();
    }

    /// Add a single constraint to the solver.
    pub fn addConstraint(*_, constraint: *const Constraint): AddConstraintError {
        if (_.cns.contains(constraint.id)) {
            return AddConstraintError.duplicate();
        }

        const created = _.createRow(constraint);
        let row = created.row;
        const tag = created.tag;
        let subject = Solver.chooseSubject(&row, &tag);

        // If chooseSubject could not find a valid entering symbol, check if
        // the entire row is composed of dummy variables.
        if (@intFromEnum(subject.kind) == @intFromEnum(SymbolType.Invalid) && Solver.allDummies(&row)) {
            if (!nearZero(row.constant)) {
                row.deinit(_.alloc);
                return AddConstraintError.unsatisfiable();
            } else {
                subject = tag.marker;
            }
        }

        // If an entering symbol still isn't found, add using an artificial variable.
        if (@intFromEnum(subject.kind) == @intFromEnum(SymbolType.Invalid)) {
            const art_res = _.addWithArtificialVariable(&row);
            row.deinit(_.alloc);
            if (!art_res.ok) {
                return AddConstraintError.internal(art_res.message);
            }
            if (!art_res.satisfied) {
                return AddConstraintError.unsatisfiable();
            }
        } else {
            row.solveForSymbol(subject);
            _.substitute(subject, &row);
            if (@intFromEnum(subject.kind) == @intFromEnum(SymbolType.External) && row.constant != 0.0) {
                if (v := _.var_for_symbol.get(subject)) {
                    _.varChanged(v);
                }
            }
            _.rows.put(_.alloc, subject, row) catch @panic("cassowary: out of memory");
        }

        _.cns.put(_.alloc, constraint.id, tag) catch @panic("cassowary: out of memory");

        // Optimize after each constraint is added to keep the tableau consistent.
        const opt = _.optimisePrimary();
        if (!opt.ok) {
            return AddConstraintError.internal(opt.message);
        }
        return AddConstraintError.ok();
    }

    /// Remove a constraint from the solver.
    pub fn removeConstraint(*_, constraint: *const Constraint): RemoveConstraintError {
        const removed_tag = _.cns.fetchRemove(constraint.id) orelse return RemoveConstraintError.unknown();
        const tag = removed_tag.value;

        // Remove the error effects from the objective function *before* pivoting,
        // or substitutions into the objective will lead to incorrect solver results.
        _.removeConstraintEffects(constraint, &tag);

        // If the marker is basic, simply drop the row. Otherwise, pivot the
        // marker into the basis and then drop the row.
        if (removed_row := _.rows.fetchRemove(tag.marker)) {
            let dropped = removed_row.value;
            dropped.deinit(_.alloc);
        } else {
            const leaving_opt = _.getMarkerLeavingRow(tag.marker);
            if (leaving_opt == null) {
                return RemoveConstraintError.internal("Failed to find leaving row.");
            }
            let lr = leaving_opt.?;
            lr.row.solveForSymbols(_.alloc, lr.symbol, tag.marker);
            _.substitute(tag.marker, &lr.row);
            lr.row.deinit(_.alloc);
        }

        // Optimizing after each constraint removal keeps the solver consistent.
        const opt = _.optimisePrimary();
        if (!opt.ok) {
            return RemoveConstraintError.internal(opt.message);
        }

        // Decrease reference counts for variables referenced by the constraint;
        // remove variables whose reference count drops to zero.
        const terms = constraint.expression.terms.items;
        let i: usize = 0;
        while (i < terms.len) {
            const term = terms[i];
            if (!nearZero(term.coefficient)) {
                let should_remove = false;
                let sym_to_remove = Symbol.invalid();
                if (vd := _.var_data.getPtr(term.variable)) {
                    vd.ref_count -= 1;
                    if (vd.ref_count == 0) {
                        should_remove = true;
                        sym_to_remove = vd.symbol;
                    }
                }
                if (should_remove) {
                    * = _.var_for_symbol.remove(sym_to_remove);
                    * = _.var_data.remove(term.variable);
                }
            }
            i += 1;
        }

        return RemoveConstraintError.ok();
    }

    /// Test whether a constraint has been added to the solver.
    pub fn hasConstraint(constraint: *const Constraint): bool {
        return _.cns.contains(constraint.id);
    }

    /// Add an edit variable to the solver.
    /// Must be called before `suggestValue` is used for `v`.
    pub fn addEditVariable(*_, v: Variable, strength: f64): AddEditVariableError {
        if (_.edits.contains(v)) {
            return AddEditVariableError.DuplicateEditVariable;
        }
        const clipped = strengthClip(strength);
        if (clipped == REQUIRED) {
            return AddEditVariableError.BadRequiredStrength;
        }
        let cn = Constraint.new(
            Expression.fromTerm(_.alloc, Term.new(v, 1.0)),
            RelationalOperator.Equal,
            clipped,
        );
        const add_res = _.addConstraint(&cn);
        if (add_res.isErr()) {
            cn.deinit(_.alloc);
            @panic("cassowary: failed to add internal edit constraint");
        }
        const tag = _.cns.get(cn.id).?;
        _.edits.put(_.alloc, v, EditInfo {
            tag: tag,
            constraint: cn,
            constant: 0.0,
        }) catch @panic("cassowary: out of memory");
        return AddEditVariableError.None;
    }

    /// Remove an edit variable from the solver.
    pub fn removeEditVariable(*_, v: Variable): RemoveEditVariableError {
        const removed = _.edits.fetchRemove(v) orelse return RemoveEditVariableError.unknown();
        let cn = removed.value.constraint;
        const rem_res = _.removeConstraint(&cn);
        cn.deinit(_.alloc);
        if (rem_res.isErr()) {
            if (@intFromEnum(rem_res.kind) == @intFromEnum(RemoveConstraintErrorKind.UnknownConstraint)) {
                return RemoveEditVariableError.internal("Edit constraint not in system");
            }
            return RemoveEditVariableError.internal(rem_res.message);
        }
        return RemoveEditVariableError.ok();
    }

    /// Test whether an edit variable has been added to the solver.
    pub fn hasEditVariable(v: Variable): bool {
        return _.edits.contains(v);
    }

    /// Suggest a value for the given edit variable.
    pub fn suggestValue(*_, variable: Variable, value: f64): SuggestValueError {
        let info_ptr = _.edits.getPtr(variable) orelse return SuggestValueError.unknown();
        const delta = value - info_ptr.constant;
        info_ptr.constant = value;
        const info_tag_marker = info_ptr.tag.marker;
        const info_tag_other = info_ptr.tag.other;

        if (row_ptr := _.rows.getPtr(info_tag_marker)) {
            if (row_ptr.add(-delta) < 0.0) {
                _.infeasible_rows.append(_.alloc, info_tag_marker) catch @panic("cassowary: out of memory");
            }
        } else if (row_ptr2 := _.rows.getPtr(info_tag_other)) {
            if (row_ptr2.add(delta) < 0.0) {
                _.infeasible_rows.append(_.alloc, info_tag_other) catch @panic("cassowary: out of memory");
            }
        } else {
            let it = _.rows.iterator();
            while (entry := it.next()) {
                const sym = entry.key_ptr.*;
                const row_p = entry.value_ptr;
                const coeff = row_p.coefficientFor(info_tag_marker);
                const diff = delta * coeff;
                if (diff != 0.0 && @intFromEnum(sym.kind) == @intFromEnum(SymbolType.External)) {
                    if (v := _.var_for_symbol.get(sym)) {
                        _.varChanged(v);
                    }
                }
                if (coeff != 0.0 &&
                    row_p.add(diff) < 0.0 &&
                    @intFromEnum(sym.kind) != @intFromEnum(SymbolType.External))
                {
                    _.infeasible_rows.append(_.alloc, sym) catch @panic("cassowary: out of memory");
                }
            }
        }

        const dual_res = _.dualOptimise();
        if (!dual_res.ok) {
            return SuggestValueError.internal(dual_res.message);
        }
        return SuggestValueError.ok();
    }

    fn varChanged(*_, v: Variable) {
        if (_.should_clear_changes) {
            _.changed.clearRetainingCapacity();
            _.should_clear_changes = false;
        }
        _.changed.put(_.alloc, v, {}) catch @panic("cassowary: out of memory");
    }

    /// Fetches all changes to the values of variables since the last call to this function.
    ///
    /// The list of changes returned is not in a specific order. Each change comprises
    /// the variable changed and its new value.
    pub fn fetchChanges(*_): []const VarChange {
        if (_.should_clear_changes) {
            _.changed.clearRetainingCapacity();
            _.should_clear_changes = false;
        } else {
            _.should_clear_changes = true;
        }
        _.public_changes.clearRetainingCapacity();
        let it = _.changed.iterator();
        while (entry := it.next()) {
            const v = entry.key_ptr.*;
            if (vd := _.var_data.getPtr(v)) {
                let new_value: f64 = 0.0;
                if (row_ptr := _.rows.getPtr(vd.symbol)) {
                    new_value = row_ptr.constant;
                }
                const old_value = vd.value;
                if (old_value != new_value) {
                    _.public_changes.append(_.alloc, VarChange {
                        variable: v,
                        value: new_value,
                    }) catch @panic("cassowary: out of memory");
                    vd.value = new_value;
                }
            }
        }
        return _.public_changes.items;
    }

    /// Reset the solver to the empty starting condition while retaining allocated capacity.
    pub fn reset(*_) {
        _.freeAllRows();
        _.freeAllEdits();
        _.cns.clearRetainingCapacity();
        _.var_data.clearRetainingCapacity();
        _.var_for_symbol.clearRetainingCapacity();
        _.changed.clearRetainingCapacity();
        _.should_clear_changes = false;
        _.public_changes.clearRetainingCapacity();
        _.infeasible_rows.clearRetainingCapacity();
        _.objective.deinit(_.alloc);
        _.objective = Row.init(0.0);
        _.artificial.deinit(_.alloc);
        _.artificial = Row.init(0.0);
        _.has_artificial = false;
        _.id_tick = 1;
    }

    /// Get the symbol for the given variable, creating one if it does not yet exist.
    fn getVarSymbol(*_, v: Variable): Symbol {
        if (vd := _.var_data.getPtr(v)) {
            vd.ref_count += 1;
            return vd.symbol;
        }
        const s = Symbol.init(_.id_tick, SymbolType.External);
        _.id_tick += 1;
        _.var_for_symbol.put(_.alloc, s, v) catch @panic("cassowary: out of memory");
        _.var_data.put(_.alloc, v, VarData {
            value: std.math.nan(f64),
            symbol: s,
            ref_count: 1,
        }) catch @panic("cassowary: out of memory");
        return s;
    }

    /// Create a new `Row` and `Tag` for the given constraint.
    fn createRow(*_, constraint: *const Constraint): CreatedRow {
        let row = Row.init(constraint.expression.constant);
        const terms = constraint.expression.terms.items;
        let i: usize = 0;
        while (i < terms.len) {
            const term = terms[i];
            if (!nearZero(term.coefficient)) {
                const sym = _.getVarSymbol(term.variable);
                if (other_row := _.rows.getPtr(sym)) {
                    * = row.insertRow(_.alloc, other_row, term.coefficient);
                } else {
                    row.insertSymbol(_.alloc, sym, term.coefficient);
                }
            }
            i += 1;
        }

        let tag = Tag {
            marker: Symbol.invalid(),
            other: Symbol.invalid(),
        };

        const op = constraint.op;
        if (relationalOperatorEq(op, RelationalOperator.GreaterOrEqual) ||
            relationalOperatorEq(op, RelationalOperator.LessOrEqual))
        {
            const coeff: f64 = if (relationalOperatorEq(op, RelationalOperator.LessOrEqual)) 1.0 else -1.0;
            const slack = Symbol.init(_.id_tick, SymbolType.Slack);
            _.id_tick += 1;
            row.insertSymbol(_.alloc, slack, coeff);
            if (constraint.strength < REQUIRED) {
                const err_sym = Symbol.init(_.id_tick, SymbolType.ErrorSym);
                _.id_tick += 1;
                row.insertSymbol(_.alloc, err_sym, -coeff);
                _.objective.insertSymbol(_.alloc, err_sym, constraint.strength);
                tag = Tag { marker: slack, other: err_sym };
            } else {
                tag = Tag { marker: slack, other: Symbol.invalid() };
            }
        } else {
            if (constraint.strength < REQUIRED) {
                const errplus = Symbol.init(_.id_tick, SymbolType.ErrorSym);
                _.id_tick += 1;
                const errminus = Symbol.init(_.id_tick, SymbolType.ErrorSym);
                _.id_tick += 1;
                row.insertSymbol(_.alloc, errplus, -1.0);
                row.insertSymbol(_.alloc, errminus, 1.0);
                _.objective.insertSymbol(_.alloc, errplus, constraint.strength);
                _.objective.insertSymbol(_.alloc, errminus, constraint.strength);
                tag = Tag { marker: errplus, other: errminus };
            } else {
                const dummy = Symbol.init(_.id_tick, SymbolType.Dummy);
                _.id_tick += 1;
                row.insertSymbol(_.alloc, dummy, 1.0);
                tag = Tag { marker: dummy, other: Symbol.invalid() };
            }
        }

        // Ensure the row has a non-negative constant.
        if (row.constant < 0.0) {
            row.reverseSign();
        }
        return CreatedRow { row: row, tag: tag };
    }

    /// Choose the subject for solving the row:
    /// 1) First external symbol in the row.
    /// 2) Negative slack or error tag symbol.
    /// Otherwise `Symbol.invalid()`.
    static fn chooseSubject(row: *const Row, tag: *const Tag): Symbol {
        let it = row.cells.iterator();
        while (entry := it.next()) {
            const s = entry.key_ptr.*;
            if (@intFromEnum(s.kind) == @intFromEnum(SymbolType.External)) {
                return s;
            }
        }
        if (@intFromEnum(tag.marker.kind) == @intFromEnum(SymbolType.Slack) ||
            @intFromEnum(tag.marker.kind) == @intFromEnum(SymbolType.ErrorSym))
        {
            if (row.coefficientFor(tag.marker) < 0.0) {
                return tag.marker;
            }
        }
        if (@intFromEnum(tag.other.kind) == @intFromEnum(SymbolType.Slack) ||
            @intFromEnum(tag.other.kind) == @intFromEnum(SymbolType.ErrorSym))
        {
            if (row.coefficientFor(tag.other) < 0.0) {
                return tag.other;
            }
        }
        return Symbol.invalid();
    }

    /// Add the row to the tableau using an artificial variable (Phase 1 simplex).
    fn addWithArtificialVariable(*_, row: *const Row): ArtificialResult {
        const art = Symbol.init(_.id_tick, SymbolType.Slack);
        _.id_tick += 1;
        _.rows.put(_.alloc, art, row.clone(_.alloc)) catch @panic("cassowary: out of memory");

        _.artificial.deinit(_.alloc);
        _.artificial = row.clone(_.alloc);
        _.has_artificial = true;

        // Optimize the artificial objective; feasible iff minimized constant is ~0.
        const opt = _.optimiseArtificial();
        if (!opt.ok) {
            _.has_artificial = false;
            _.artificial.deinit(_.alloc);
            _.artificial = Row.init(0.0);
            return ArtificialResult { ok: false, satisfied: false, message: opt.message };
        }
        const success = nearZero(_.artificial.constant);
        _.has_artificial = false;
        _.artificial.deinit(_.alloc);
        _.artificial = Row.init(0.0);

        // If the artificial variable is still basic, pivot it out.
        if (removed := _.rows.fetchRemove(art)) {
            let art_row = removed.value;
            if (art_row.cells.count() == 0) {
                art_row.deinit(_.alloc);
                return ArtificialResult { ok: true, satisfied: success, message: "" };
            }
            const entering = Solver.anyPivotableSymbol(&art_row);
            if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.Invalid)) {
                art_row.deinit(_.alloc);
                return ArtificialResult { ok: true, satisfied: false, message: "" };
            }
            art_row.solveForSymbols(_.alloc, art, entering);
            _.substitute(entering, &art_row);
            _.rows.put(_.alloc, entering, art_row) catch @panic("cassowary: out of memory");
        }

        // Remove the artificial symbol from every remaining row and objective.
        let it = _.rows.iterator();
        while (entry := it.next()) {
            entry.value_ptr.remove(art);
        }
        _.objective.remove(art);
        return ArtificialResult { ok: true, satisfied: success, message: "" };
    }

    /// Substitute all occurrences of `symbol` in the tableau and objective(s) with `row`.
    fn substitute(*_, symbol: Symbol, row: *const Row) {
        let it = _.rows.iterator();
        while (entry := it.next()) {
            const other_symbol = entry.key_ptr.*;
            const other_row = entry.value_ptr;
            const constant_changed = other_row.substitute(_.alloc, symbol, row);
            if (@intFromEnum(other_symbol.kind) == @intFromEnum(SymbolType.External) && constant_changed) {
                if (v := _.var_for_symbol.get(other_symbol)) {
                    _.varChanged(v);
                }
            }
            if (@intFromEnum(other_symbol.kind) != @intFromEnum(SymbolType.External) && other_row.constant < 0.0) {
                _.infeasible_rows.append(_.alloc, other_symbol) catch @panic("cassowary: out of memory");
            }
        }
        * = _.objective.substitute(_.alloc, symbol, row);
        if (_.has_artificial) {
            * = _.artificial.substitute(_.alloc, symbol, row);
        }
    }

    /// Optimize the system for the primary objective function (Phase 2 simplex).
    fn optimisePrimary(*_): InternalSolverError {
        while (true) {
            const entering = Solver.getEnteringSymbol(&_.objective);
            if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.Invalid)) {
                return InternalSolverError.success();
            }
            const leaving_opt = _.getLeavingRow(entering);
            if (leaving_opt == null) {
                return InternalSolverError.fail("The objective is unbounded");
            }
            let lr = leaving_opt.?;
            lr.row.solveForSymbols(_.alloc, lr.symbol, entering);
            _.substitute(entering, &lr.row);
            if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.External) && lr.row.constant != 0.0) {
                if (v := _.var_for_symbol.get(entering)) {
                    _.varChanged(v);
                }
            }
            _.rows.put(_.alloc, entering, lr.row) catch @panic("cassowary: out of memory");
        }
    }

    /// Optimize the system for the artificial objective function (Phase 1 simplex).
    fn optimiseArtificial(*_): InternalSolverError {
        while (true) {
            const entering = Solver.getEnteringSymbol(&_.artificial);
            if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.Invalid)) {
                return InternalSolverError.success();
            }
            const leaving_opt = _.getLeavingRow(entering);
            if (leaving_opt == null) {
                return InternalSolverError.fail("The objective is unbounded");
            }
            let lr = leaving_opt.?;
            lr.row.solveForSymbols(_.alloc, lr.symbol, entering);
            _.substitute(entering, &lr.row);
            if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.External) && lr.row.constant != 0.0) {
                if (v := _.var_for_symbol.get(entering)) {
                    _.varChanged(v);
                }
            }
            _.rows.put(_.alloc, entering, lr.row) catch @panic("cassowary: out of memory");
        }
    }

    /// Optimize the system using the dual simplex method until all infeasible rows are restored.
    fn dualOptimise(*_): InternalSolverError {
        while (_.infeasible_rows.items.len > 0) {
            const leaving = _.infeasible_rows.pop().?;
            let row_opt: Row? = null;
            if (row_ptr := _.rows.getPtr(leaving)) {
                if (row_ptr.constant < 0.0) {
                    if (removed := _.rows.fetchRemove(leaving)) {
                        row_opt = removed.value;
                    }
                }
            }
            if (r := row_opt) {
                let row = r;
                const entering = _.getDualEnteringSymbol(&row);
                if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.Invalid)) {
                    row.deinit(_.alloc);
                    return InternalSolverError.fail("Dual optimise failed.");
                }
                row.solveForSymbols(_.alloc, leaving, entering);
                _.substitute(entering, &row);
                if (@intFromEnum(entering.kind) == @intFromEnum(SymbolType.External) && row.constant != 0.0) {
                    if (v := _.var_for_symbol.get(entering)) {
                        _.varChanged(v);
                    }
                }
                _.rows.put(_.alloc, entering, row) catch @panic("cassowary: out of memory");
            }
        }
        return InternalSolverError.success();
    }

    /// Compute the entering variable for a primal pivot operation.
    static fn getEnteringSymbol(objective: *const Row): Symbol {
        let it = objective.cells.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const val = entry.value_ptr.*;
            if (@intFromEnum(sym.kind) != @intFromEnum(SymbolType.Dummy) && val < 0.0) {
                return sym;
            }
        }
        return Symbol.invalid();
    }

    /// Compute the entering symbol for a dual simplex pivot operation.
    fn getDualEnteringSymbol(row: *const Row): Symbol {
        let entering = Symbol.invalid();
        let ratio = std.math.inf(f64);
        let it = row.cells.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const val = entry.value_ptr.*;
            if (val > 0.0 && @intFromEnum(sym.kind) != @intFromEnum(SymbolType.Dummy)) {
                const coeff = _.objective.coefficientFor(sym);
                const r = coeff / val;
                if (r < ratio) {
                    ratio = r;
                    entering = sym;
                }
            }
        }
        return entering;
    }

    /// Get the first `Slack` or `ErrorSym` symbol in the row.
    static fn anyPivotableSymbol(row: *const Row): Symbol {
        let it = row.cells.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            if (@intFromEnum(sym.kind) == @intFromEnum(SymbolType.Slack) ||
                @intFromEnum(sym.kind) == @intFromEnum(SymbolType.ErrorSym))
            {
                return sym;
            }
        }
        return Symbol.invalid();
    }

    /// Compute and remove the leaving row for a primal pivot on `entering`.
    fn getLeavingRow(*_, entering: Symbol): LeavingRow? {
        let ratio = std.math.inf(f64);
        let found: Symbol? = null;
        let it = _.rows.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            if (@intFromEnum(sym.kind) != @intFromEnum(SymbolType.External)) {
                const temp = entry.value_ptr.coefficientFor(entering);
                if (temp < 0.0) {
                    const temp_ratio = -entry.value_ptr.constant / temp;
                    if (temp_ratio < ratio) {
                        ratio = temp_ratio;
                        found = sym;
                    }
                }
            }
        }
        if (s := found) {
            const removed = _.rows.fetchRemove(s).?;
            return LeavingRow { symbol: s, row: removed.value };
        }
        return null;
    }

    /// Compute and remove the leaving row for a marker variable during constraint removal.
    fn getMarkerLeavingRow(*_, marker: Symbol): LeavingRow? {
        let r1 = std.math.inf(f64);
        let r2 = r1;
        let first: Symbol? = null;
        let second: Symbol? = null;
        let third: Symbol? = null;
        let it = _.rows.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const c = entry.value_ptr.coefficientFor(marker);
            if (c == 0.0) continue;
            if (@intFromEnum(sym.kind) == @intFromEnum(SymbolType.External)) {
                third = sym;
            } else if (c < 0.0) {
                const r = -entry.value_ptr.constant / c;
                if (r < r1) {
                    r1 = r;
                    first = sym;
                }
            } else {
                const r = entry.value_ptr.constant / c;
                if (r < r2) {
                    r2 = r;
                    second = sym;
                }
            }
        }
        let chosen: Symbol? = first;
        if (chosen == null) chosen = second;
        if (chosen == null) chosen = third;

        if (s := chosen) {
            if (@intFromEnum(s.kind) == @intFromEnum(SymbolType.External)) {
                if (row_ptr := _.rows.getPtr(s)) {
                    if (row_ptr.constant != 0.0) {
                        if (v := _.var_for_symbol.get(s)) {
                            _.varChanged(v);
                        }
                    }
                }
            }
            if (removed := _.rows.fetchRemove(s)) {
                return LeavingRow { symbol: s, row: removed.value };
            }
        }
        return null;
    }

    /// Remove the effects of a constraint on the objective function.
    fn removeConstraintEffects(*_, cn: *const Constraint, tag: *const Tag) {
        if (@intFromEnum(tag.marker.kind) == @intFromEnum(SymbolType.ErrorSym)) {
            _.removeMarkerEffects(tag.marker, cn.strength);
        } else if (@intFromEnum(tag.other.kind) == @intFromEnum(SymbolType.ErrorSym)) {
            _.removeMarkerEffects(tag.other, cn.strength);
        }
    }

    /// Remove the effects of an error marker on the objective function.
    fn removeMarkerEffects(*_, marker: Symbol, strength: f64) {
        if (row_ptr := _.rows.getPtr(marker)) {
            * = _.objective.insertRow(_.alloc, row_ptr, -strength);
        } else {
            _.objective.insertSymbol(_.alloc, marker, -strength);
        }
    }

    /// Test whether a row is composed entirely of dummy variables.
    static fn allDummies(row: *const Row): bool {
        let it = row.cells.iterator();
        while (entry := it.next()) {
            if (@intFromEnum(entry.key_ptr.kind) != @intFromEnum(SymbolType.Dummy)) {
                return false;
            }
        }
        return true;
    }

    /// Get the stored value for a variable.
    /// Normally values should be retrieved via `fetchChanges`, but this method
    /// is useful for direct inspection, debugging, and testing.
    pub fn getValue(v: Variable): f64 {
        if (vd := _.var_data.get(v)) {
            if (row_ptr := _.rows.getPtr(vd.symbol)) {
                return row_ptr.constant;
            }
        }
        return 0.0;
    }
}

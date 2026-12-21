// packages/kasuari/src/solver.cp
// Incremental Cassowary simplex constraint solver matching crates.io/kasuari@0.4.13.

const std = @import("std");
import { Variable, VarChange } from "./variable.cp";
import { Term } from "./term.cp";
import { Expression } from "./expression.cp";
import { RelationalOperator } from "./relations.cp";
import { Strength } from "./strength.cp";
import { Constraint } from "./constraint.cp";
import { Symbol, SymbolKind, Row, nearZero } from "./row.cp";
import { SolverError } from "./error.cp";

/// Marker and auxiliary error symbol pair tracking a constraint in the tableau.
struct Tag {
    marker: Symbol,
    other: Symbol,
}

/// Which objective row `optimize` should minimize.
enum OptimizeTarget {
    Objective,
    Artificial,
}

/// Stored metadata for an active constraint in the solver.
struct StoredConstraint {
    tag: Tag,
    constraint: Constraint,
}

/// Stored metadata for an active edit variable.
struct EditInfo {
    tag: Tag,
    constraint: Constraint,
    constant: f64,
}

/// Per-variable tracking record (`(last_value, symbol, ref_count)`).
struct VarData {
    value: f64,
    symbol: Symbol,
    ref_count: usize,
}

/// Internal result of `createRow`.
struct CreatedRow {
    row: *Row,
    tag: Tag,
}

/// Internal result of `getLeavingRow` / `getMarkerLeavingRow`.
struct LeavingRow {
    symbol: Symbol,
    row: *Row,
}

/// Incremental linear constraint solver using the Cassowary simplex algorithm (`kasuari::Solver`).
pub struct Solver {
    alloc: std.mem.Allocator,
    constraints: std.AutoHashMapUnmanaged(usize, StoredConstraint),
    var_data: std.AutoHashMapUnmanaged(Variable, VarData),
    var_for_symbol: std.AutoHashMapUnmanaged(Symbol, Variable),
    public_changes: std.ArrayListUnmanaged(VarChange),
    changed: std.AutoHashMapUnmanaged(Variable, void),
    should_clear_changes: bool,
    rows: std.AutoHashMapUnmanaged(Symbol, *Row),
    edits: std.AutoHashMapUnmanaged(Variable, EditInfo),
    infeasible_rows: std.ArrayListUnmanaged(Symbol),
    objective: Row,
    artificial: Row?,
    id_tick: usize,

    /// Construct a new empty `Solver` using an explicit allocator (`Solver::new`).
    pub static fn initWith(alloc: std.mem.Allocator): Solver {
        return Solver{
            .alloc = alloc,
            .constraints = .{},
            .var_data = .{},
            .var_for_symbol = .{},
            .public_changes = .empty,
            .changed = .{},
            .should_clear_changes = false,
            .rows = .{},
            .edits = .{},
            .infeasible_rows = .empty,
            .objective = Row.init(alloc, 0.0),
            .artificial = null,
            .id_tick = 1,
        };
    }

    /// Construct a new empty `Solver` using the default page allocator.
    pub static fn init(): Solver {
        return Solver.initWith(std.heap.page_allocator);
    }

    /// Free all heap allocations owned by this solver.
    pub fn deinit(*_) {
        _.freeAllRowsAndConstraints();
        _.constraints.deinit(_.alloc);
        _.var_data.deinit(_.alloc);
        _.var_for_symbol.deinit(_.alloc);
        _.public_changes.deinit(_.alloc);
        _.changed.deinit(_.alloc);
        _.rows.deinit(_.alloc);
        _.edits.deinit(_.alloc);
        _.infeasible_rows.deinit(_.alloc);
        _.objective.deinit();
        if (art := _.artificial) {
            let mut_art = art;
            mut_art.deinit();
            _.artificial = null;
        }
    }

    /// Internal helper: destroy all heap-allocated `Row`s, `Constraint`s, and `EditInfo`s.
    fn freeAllRowsAndConstraints(*_) {
        let rit = _.rows.valueIterator();
        while (rp := rit.next()) {
            rp.*.deinit();
            unsafe { _.alloc.destroy(rp.*); }
        }
        let cit = _.constraints.valueIterator();
        while (sc := cit.next()) {
            sc.constraint.deinit();
        }
        let eit = _.edits.valueIterator();
        while (ed := eit.next()) {
            ed.constraint.deinit();
        }
    }

    /// Allocate a heap-owned `Row` from a value.
    fn allocRow(*_, r: Row): !*Row {
        let ptr = try unsafe { _.alloc.create(Row) };
        ptr.* = r;
        return ptr;
    }

    /// Destroy a heap-owned `Row`.
    fn destroyRow(*_, ptr: *Row) {
        ptr.deinit();
        unsafe { _.alloc.destroy(ptr); }
    }

    /// Add a slice of constraints to the solver in order (`Solver::add_constraints`).
    pub fn addConstraints(*_, list: []const Constraint): !void {
        let i: usize = 0;
        while (i < list.len) {
            try _.addConstraint(&list[i]);
            i += 1;
        }
    }

    /// Add a single constraint to the solver (`Solver::add_constraint`).
    ///
    /// Clones `constraint` internally so the caller retains ownership of its handle
    /// for subsequent `hasConstraint` / `removeConstraint` calls.
    pub fn addConstraint(*_, constraint: *const Constraint): !void {
        const cid = constraint.constraintId();
        if (_.constraints.contains(cid)) {
            return SolverError.DuplicateConstraint;
        }

        const created = try _.createRow(constraint);
        let row_ptr = created.row;
        const tag = created.tag;

        let subject = Solver.chooseSubject(row_ptr, tag);

        // If no entering symbol was found and all cells are dummies:
        // constant == 0 => redundant constraint; constant != 0 => unsatisfiable.
        if (subject.isInvalid() and Solver.allDummies(row_ptr)) {
            if (!nearZero(row_ptr.constant)) {
                _.destroyRow(row_ptr);
                return SolverError.UnsatisfiableConstraint;
            }
            subject = tag.marker;
        }

        if (subject.isInvalid()) {
            const satisfiable = _.addWithArtificialVariable(row_ptr) catch |e| {
                _.destroyRow(row_ptr);
                return e;
            };
            _.destroyRow(row_ptr);
            if (!satisfiable) {
                return SolverError.UnsatisfiableConstraint;
            }
        } else {
            row_ptr.solveForSymbol(subject);
            try _.substitute(subject, row_ptr);
            if (subject.isExternal() and row_ptr.constant != 0.0) {
                if (v := _.var_for_symbol.get(subject)) {
                    try _.varChanged(v);
                }
            }
            try _.rows.put(_.alloc, subject, row_ptr);
        }

        const cn_copy = try constraint.cloneWith(_.alloc);
        try _.constraints.put(_.alloc, cid, StoredConstraint{
            .tag = tag,
            .constraint = cn_copy,
        });

        try _.optimize(OptimizeTarget.Objective);
    }

    /// Remove a previously added constraint from the solver (`Solver::remove_constraint`).
    pub fn removeConstraint(*_, constraint: *const Constraint): !void {
        const cid = constraint.constraintId();
        const removed = _.constraints.fetchRemove(cid) orelse {
            return SolverError.UnknownConstraint;
        };
        const tag = removed.value.tag;
        let stored_cn = removed.value.constraint;
        defer stored_cn.deinit();

        // Remove error effects from the objective function before pivoting.
        try _.removeConstraintEffects(&stored_cn, tag);

        // If the marker is basic, drop its row; otherwise pivot it into the basis first.
        if (basic_removed := _.rows.fetchRemove(tag.marker)) {
            _.destroyRow(basic_removed.value);
        } else {
            const leaving_res = (try _.getMarkerLeavingRow(tag.marker)) orelse {
                return SolverError.FailedToFindLeavingRow;
            };
            let row_ptr = leaving_res.row;
            defer _.destroyRow(row_ptr);
            try row_ptr.solveForSymbols(leaving_res.symbol, tag.marker);
            try _.substitute(tag.marker, row_ptr);
        }

        try _.optimize(OptimizeTarget.Objective);

        // Decrement reference counts for variables referenced by the removed constraint.
        const terms = stored_cn.terms();
        let i: usize = 0;
        while (i < terms.len) {
            const t = terms[i];
            if (!nearZero(t.coefficient)) {
                let should_remove = false;
                let sym_to_remove = Symbol.invalid();
                if (vd := _.var_data.getPtr(t.variable)) {
                    if (vd.ref_count > 0) {
                        vd.ref_count -= 1;
                    }
                    if (vd.ref_count == 0) {
                        should_remove = true;
                        sym_to_remove = vd.symbol;
                    }
                }
                if (should_remove) {
                    * = _.var_for_symbol.remove(sym_to_remove);
                    * = _.var_data.remove(t.variable);
                }
            }
            i += 1;
        }
    }

    /// Return true if `constraint` is currently active in the solver (`Solver::has_constraint`).
    pub fn hasConstraint(constraint: *const Constraint): bool {
        return _.constraints.contains(constraint.constraintId());
    }

    /// Return the total number of active constraints (including edit constraints).
    pub fn constraintCount(): usize {
        return _.constraints.count();
    }

    /// Register `v` as an edit variable with the given non-required `strength`
    /// (`Solver::add_edit_variable`).
    pub fn addEditVariable(*_, v: Variable, s: Strength): !void {
        if (_.edits.contains(v)) {
            return SolverError.DuplicateEditVariable;
        }
        if (s.isRequired()) {
            return SolverError.BadRequiredStrength;
        }
        const ex = try Expression.fromTerm(_.alloc, Term.init(v, 1.0));
        let cn = Constraint.init(ex, RelationalOperator.Equal, s);
        try _.addConstraint(&cn);
        const stored = _.constraints.get(cn.constraintId()).?;
        try _.edits.put(_.alloc, v, EditInfo{
            .tag = stored.tag,
            .constraint = cn,
            .constant = 0.0,
        });
    }

    /// Remove a previously registered edit variable (`Solver::remove_edit_variable`).
    pub fn removeEditVariable(*_, v: Variable): !void {
        const removed = _.edits.fetchRemove(v) orelse {
            return SolverError.UnknownEditVariable;
        };
        let cn = removed.value.constraint;
        defer cn.deinit();
        _.removeConstraint(&cn) catch |e| {
            if (e == SolverError.UnknownConstraint) {
                return SolverError.EditConstraintNotInSystem;
            }
            return e;
        };
    }

    /// Return true if `v` is currently registered as an edit variable (`Solver::has_edit_variable`).
    pub fn hasEditVariable(v: Variable): bool {
        return _.edits.contains(v);
    }

    /// Suggest a new target `val` for the edit variable `v` (`Solver::suggest_value`).
    pub fn suggestValue(*_, v: Variable, val: f64): !void {
        let info = _.edits.getPtr(v) orelse {
            return SolverError.UnknownEditVariable;
        };
        const delta = val - info.constant;
        info.constant = val;
        const marker = info.tag.marker;
        const other = info.tag.other;

        if (row_m := _.rows.get(marker)) {
            if (row_m.add(-delta) < 0.0) {
                try _.infeasible_rows.append(_.alloc, marker);
            }
        } else if (row_o := _.rows.get(other)) {
            if (row_o.add(delta) < 0.0) {
                try _.infeasible_rows.append(_.alloc, other);
            }
        } else {
            let it = _.rows.iterator();
            while (entry := it.next()) {
                const sym = entry.key_ptr.*;
                const row_ptr = entry.value_ptr.*;
                const coeff = row_ptr.coefficientFor(marker);
                const diff = delta * coeff;
                if (diff != 0.0 and sym.isExternal()) {
                    if (ext_v := _.var_for_symbol.get(sym)) {
                        try _.varChanged(ext_v);
                    }
                }
                if (coeff != 0.0 and row_ptr.add(diff) < 0.0 and !sym.isExternal()) {
                    try _.infeasible_rows.append(_.alloc, sym);
                }
            }
        }

        try _.dualOptimize();
    }

    /// Record that external variable `v` may have changed since the last `fetchChanges`.
    fn varChanged(*_, v: Variable): !void {
        if (_.should_clear_changes) {
            _.changed.clearRetainingCapacity();
            _.should_clear_changes = false;
        }
        try _.changed.put(_.alloc, v, {});
    }

    /// Fetch all variable value changes since the previous call to `fetchChanges`
    /// (`Solver::fetch_changes`).
    pub fn fetchChanges(*_): ![]const VarChange {
        if (_.should_clear_changes) {
            _.changed.clearRetainingCapacity();
            _.should_clear_changes = false;
        } else {
            _.should_clear_changes = true;
        }
        _.public_changes.clearRetainingCapacity();

        let it = _.changed.keyIterator();
        while (vp := it.next()) {
            const v = vp.*;
            if (vd := _.var_data.getPtr(v)) {
                const new_val: f64 = if (r := _.rows.get(vd.symbol)) r.constant else 0.0;
                const old_val = vd.value;
                if (old_val != new_val) {
                    try _.public_changes.append(_.alloc, VarChange.init(v, new_val));
                    vd.value = new_val;
                }
            }
        }
        return _.public_changes.items;
    }

    /// Reset the solver back to an empty system (`Solver::reset`).
    pub fn reset(*_) {
        _.freeAllRowsAndConstraints();
        _.rows.clearRetainingCapacity();
        _.constraints.clearRetainingCapacity();
        _.var_data.clearRetainingCapacity();
        _.var_for_symbol.clearRetainingCapacity();
        _.public_changes.clearRetainingCapacity();
        _.changed.clearRetainingCapacity();
        _.should_clear_changes = false;
        _.edits.clearRetainingCapacity();
        _.infeasible_rows.clearRetainingCapacity();
        _.objective.deinit();
        _.objective = Row.init(_.alloc, 0.0);
        if (art := _.artificial) {
            let mut_art = art;
            mut_art.deinit();
            _.artificial = null;
        }
        _.id_tick = 1;
    }

    /// Get the current solved value for variable `v` (or `0.0` if non-basic / unknown)
    /// (`Solver::get_value`).
    pub fn getValue(v: Variable): f64 {
        if (vd := _.var_data.get(v)) {
            if (r := _.rows.get(vd.symbol)) {
                return r.constant;
            }
        }
        return 0.0;
    }

    /// Look up or allocate the external `Symbol` for `v`, incrementing its ref count.
    fn getVarSymbol(*_, v: Variable): !Symbol {
        let gop = try _.var_data.getOrPut(_.alloc, v);
        if (!gop.found_existing) {
            const s = Symbol.init(_.id_tick, SymbolKind.External);
            _.id_tick += 1;
            try _.var_for_symbol.put(_.alloc, s, v);
            gop.value_ptr.* = VarData{
                .value = std.math.nan(f64),
                .symbol = s,
                .ref_count = 0,
            };
        }
        gop.value_ptr.ref_count += 1;
        return gop.value_ptr.symbol;
    }

    /// Build a tableau `Row` and `Tag` for `constraint`, substituting basic variables
    /// and inserting slack/error/dummy markers.
    fn createRow(*_, constraint: *const Constraint): !CreatedRow {
        const ex = &constraint.expr_val;
        let row = Row.init(_.alloc, ex.constant);
        errdefer row.deinit();

        const terms = ex.termsSlice();
        let i: usize = 0;
        while (i < terms.len) {
            const t = terms[i];
            if (!nearZero(t.coefficient)) {
                const sym = try _.getVarSymbol(t.variable);
                if (other_row := _.rows.get(sym)) {
                    * = try row.insertRow(other_row, t.coefficient);
                } else {
                    try row.insertSymbol(sym, t.coefficient);
                }
            }
            i += 1;
        }

        const op = constraint.op();
        const s = constraint.strength();
        let tag = Tag{
            .marker = Symbol.invalid(),
            .other = Symbol.invalid(),
        };

        switch (op) {
            .LessOrEqual, .GreaterOrEqual => {
                const coeff: f64 = if (op == RelationalOperator.LessOrEqual) 1.0 else -1.0;
                const slack = Symbol.init(_.id_tick, SymbolKind.Slack);
                _.id_tick += 1;
                try row.insertSymbol(slack, coeff);
                if (s.lt(Strength.REQUIRED)) {
                    const err_sym = Symbol.init(_.id_tick, SymbolKind.Error);
                    _.id_tick += 1;
                    try row.insertSymbol(err_sym, -coeff);
                    try _.objective.insertSymbol(err_sym, s.value());
                    tag = Tag{ .marker = slack, .other = err_sym };
                } else {
                    tag = Tag{ .marker = slack, .other = Symbol.invalid() };
                }
            },
            .Equal => {
                if (s.lt(Strength.REQUIRED)) {
                    const errplus = Symbol.init(_.id_tick, SymbolKind.Error);
                    _.id_tick += 1;
                    const errminus = Symbol.init(_.id_tick, SymbolKind.Error);
                    _.id_tick += 1;
                    try row.insertSymbol(errplus, -1.0);
                    try row.insertSymbol(errminus, 1.0);
                    try _.objective.insertSymbol(errplus, s.value());
                    try _.objective.insertSymbol(errminus, s.value());
                    tag = Tag{ .marker = errplus, .other = errminus };
                } else {
                    const dummy = Symbol.init(_.id_tick, SymbolKind.Dummy);
                    _.id_tick += 1;
                    try row.insertSymbol(dummy, 1.0);
                    tag = Tag{ .marker = dummy, .other = Symbol.invalid() };
                }
            },
        }

        if (row.constant < 0.0) {
            row.reverseSign();
        }

        const row_ptr = try _.allocRow(row);
        return CreatedRow{
            .row = row_ptr,
            .tag = tag,
        };
    }

    /// Choose the best subject symbol for solving `row`.
    static fn chooseSubject(row: *const Row, tag: Tag): Symbol {
        let it = row.cells.keyIterator();
        while (sp := it.next()) {
            if (sp.*.isExternal()) {
                return sp.*;
            }
        }
        if (tag.marker.isPivotable() and row.coefficientFor(tag.marker) < 0.0) {
            return tag.marker;
        }
        if (tag.other.isPivotable() and row.coefficientFor(tag.other) < 0.0) {
            return tag.other;
        }
        return Symbol.invalid();
    }

    /// Add `row` to the tableau via an artificial variable and minimize it to 0.
    fn addWithArtificialVariable(*_, row: *const Row): !bool {
        const art = Symbol.init(_.id_tick, SymbolKind.Slack);
        _.id_tick += 1;

        const art_row_ptr = try _.allocRow(try row.clone());
        try _.rows.put(_.alloc, art, art_row_ptr);
        _.artificial = try row.clone();

        try _.optimize(OptimizeTarget.Artificial);
        const success = nearZero(_.artificial.?.constant);
        if (art_obj := _.artificial) {
            let mut_art = art_obj;
            mut_art.deinit();
            _.artificial = null;
        }

        if (removed := _.rows.fetchRemove(art)) {
            let r_ptr = removed.value;
            if (r_ptr.isEmpty()) {
                _.destroyRow(r_ptr);
                return success;
            }
            const entering = Solver.anyPivotableSymbol(r_ptr);
            if (entering.isInvalid()) {
                _.destroyRow(r_ptr);
                return false;
            }
            try r_ptr.solveForSymbols(art, entering);
            try _.substitute(entering, r_ptr);
            try _.rows.put(_.alloc, entering, r_ptr);
        }

        let it = _.rows.valueIterator();
        while (rp := it.next()) {
            rp.*.remove(art);
        }
        _.objective.remove(art);
        return success;
    }

    /// Substitute `symbol` with `row` across all tableau rows and active objectives.
    fn substitute(*_, symbol: Symbol, row: *const Row): !void {
        let it = _.rows.iterator();
        while (entry := it.next()) {
            const other_sym = entry.key_ptr.*;
            const other_row = entry.value_ptr.*;
            const constant_changed = try other_row.substitute(symbol, row);
            if (other_sym.isExternal() and constant_changed) {
                if (v := _.var_for_symbol.get(other_sym)) {
                    try _.varChanged(v);
                }
            }
            if (!other_sym.isExternal() and other_row.constant < 0.0) {
                try _.infeasible_rows.append(_.alloc, other_sym);
            }
        }
        * = try _.objective.substitute(symbol, row);
        if (_.artificial != null) {
            * = try _.artificial.?.substitute(symbol, row);
        }
    }

    /// Phase-2 simplex optimization until the target objective reaches its minimum.
    fn optimize(*_, target: OptimizeTarget): !void {
        while (true) {
            const entering = switch (target) {
                .Objective => Solver.getEnteringSymbol(&_.objective),
                .Artificial => Solver.getEnteringSymbol(&_.artificial.?),
            };
            if (entering.isInvalid()) {
                return;
            }
            const leaving_res = _.getLeavingRow(entering) orelse {
                return SolverError.ObjectiveUnbounded;
            };
            let row_ptr = leaving_res.row;
            try row_ptr.solveForSymbols(leaving_res.symbol, entering);
            try _.substitute(entering, row_ptr);
            if (entering.isExternal() and row_ptr.constant != 0.0) {
                if (v := _.var_for_symbol.get(entering)) {
                    try _.varChanged(v);
                }
            }
            try _.rows.put(_.alloc, entering, row_ptr);
        }
    }

    /// Dual simplex optimization restoring feasibility after edit-variable deltas.
    fn dualOptimize(*_): !void {
        while (_.infeasible_rows.items.len > 0) {
            const leaving = _.infeasible_rows.pop().?;
            let removed_row: (*Row)? = null;
            if (existing := _.rows.get(leaving)) {
                if (existing.constant < 0.0) {
                    const kv = _.rows.fetchRemove(leaving).?;
                    removed_row = kv.value;
                }
            }
            if (row_ptr := removed_row) {
                const entering = _.getDualEnteringSymbol(row_ptr);
                if (entering.isInvalid()) {
                    // Re-insert row so deinit stays consistent before returning error.
                    try _.rows.put(_.alloc, leaving, row_ptr);
                    return SolverError.DualOptimizeFailed;
                }
                try row_ptr.solveForSymbols(leaving, entering);
                try _.substitute(entering, row_ptr);
                if (entering.isExternal() and row_ptr.constant != 0.0) {
                    if (v := _.var_for_symbol.get(entering)) {
                        try _.varChanged(v);
                    }
                }
                try _.rows.put(_.alloc, entering, row_ptr);
            }
        }
    }

    /// First non-dummy symbol in `obj` with a negative coefficient.
    static fn getEnteringSymbol(obj: *const Row): Symbol {
        let it = obj.cells.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const val = entry.value_ptr.*;
            if (!sym.isDummy() and val < 0.0) {
                return sym;
            }
        }
        return Symbol.invalid();
    }

    /// Symbol in infeasible `row` with positive coeff minimizing `objective[s] / row[s]`.
    fn getDualEnteringSymbol(row: *const Row): Symbol {
        let entering = Symbol.invalid();
        let ratio = std.math.inf(f64);
        let it = row.cells.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const val = entry.value_ptr.*;
            if (val > 0.0 and !sym.isDummy()) {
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

    /// First `Slack` or `Error` symbol in `row`.
    static fn anyPivotableSymbol(row: *const Row): Symbol {
        let it = row.cells.keyIterator();
        while (sp := it.next()) {
            if (sp.*.isPivotable()) {
                return sp.*;
            }
        }
        return Symbol.invalid();
    }

    /// Find and remove the leaving non-external row with minimal `-constant / coeff`.
    fn getLeavingRow(*_, entering: Symbol): LeavingRow? {
        let ratio = std.math.inf(f64);
        let found: Symbol? = null;
        let it = _.rows.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const row_ptr = entry.value_ptr.*;
            if (!sym.isExternal()) {
                const temp = row_ptr.coefficientFor(entering);
                if (temp < 0.0) {
                    const temp_ratio = -row_ptr.constant / temp;
                    if (temp_ratio < ratio) {
                        ratio = temp_ratio;
                        found = sym;
                    }
                }
            }
        }
        if (s := found) {
            const kv = _.rows.fetchRemove(s).?;
            return LeavingRow{ .symbol = s, .row = kv.value };
        }
        return null;
    }

    /// Find and remove the leaving row for `marker` during constraint removal.
    fn getMarkerLeavingRow(*_, marker: Symbol): !LeavingRow? {
        let r1 = std.math.inf(f64);
        let r2 = std.math.inf(f64);
        let first: Symbol? = null;
        let second: Symbol? = null;
        let third: Symbol? = null;

        let it = _.rows.iterator();
        while (entry := it.next()) {
            const sym = entry.key_ptr.*;
            const row_ptr = entry.value_ptr.*;
            const c = row_ptr.coefficientFor(marker);
            if (c == 0.0) continue;

            if (sym.isExternal()) {
                third = sym;
            } else if (c < 0.0) {
                const r = -row_ptr.constant / c;
                if (r < r1) {
                    r1 = r;
                    first = sym;
                }
            } else {
                const r = row_ptr.constant / c;
                if (r < r2) {
                    r2 = r;
                    second = sym;
                }
            }
        }

        const chosen: Symbol? = first orelse (second orelse third);
        if (s := chosen) {
            if (s.isExternal()) {
                if (r := _.rows.get(s)) {
                    if (r.constant != 0.0) {
                        if (v := _.var_for_symbol.get(s)) {
                            try _.varChanged(v);
                        }
                    }
                }
            }
            const kv = _.rows.fetchRemove(s).?;
            return LeavingRow{ .symbol = s, .row = kv.value };
        }
        return null;
    }

    /// Remove error-symbol contributions of `constraint` from the objective function.
    fn removeConstraintEffects(*_, constraint: *const Constraint, tag: Tag): !void {
        const w = constraint.strength().value();
        if (tag.marker.kind() == SymbolKind.Error) {
            try _.removeMarkerEffects(tag.marker, w);
        }
        if (tag.other.kind() == SymbolKind.Error) {
            try _.removeMarkerEffects(tag.other, w);
        }
    }

    /// Subtract `w * marker` from the objective function.
    fn removeMarkerEffects(*_, marker: Symbol, w: f64): !void {
        if (row_ptr := _.rows.get(marker)) {
            * = try _.objective.insertRow(row_ptr, -w);
        } else {
            try _.objective.insertSymbol(marker, -w);
        }
    }

    /// Return true if every cell in `row` is a `Dummy` symbol.
    static fn allDummies(row: *const Row): bool {
        let it = row.cells.keyIterator();
        while (sp := it.next()) {
            if (!sp.*.isDummy()) return false;
        }
        return true;
    }
}

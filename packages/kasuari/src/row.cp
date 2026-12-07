// packages/kasuari/src/row.cp
// Simplex tableau Row and Symbol representation matching crates.io/kasuari@0.4.13.

const std = @import("std");

/// Epsilon threshold used for floating-point zero comparisons in Cassowary pivots.
pub const NEAR_ZERO_EPS: f64 = 1.0e-8;

/// Kind of symbol in the Cassowary simplex tableau (`kasuari::row::SymbolKind`).
pub enum SymbolKind {
    Invalid,
    External,
    Slack,
    Error,
    Dummy,
}

/// Typed tableau variable symbol (`kasuari::row::Symbol`).
pub struct Symbol {
    id: usize,
    sym_kind: SymbolKind,

    /// Construct a new `Symbol` with the given ID and kind (`Symbol::new`).
    pub static fn init(raw_id: usize, k: SymbolKind): Symbol {
        return Symbol{
            .id = raw_id,
            .sym_kind = k,
        };
    }

    /// Construct the sentinel invalid symbol (`Symbol::invalid`).
    pub static fn invalid(): Symbol {
        return Symbol{
            .id = 0,
            .sym_kind = SymbolKind.Invalid,
        };
    }

    /// Return this symbol's `SymbolKind` (`Symbol::kind`).
    pub fn kind(): SymbolKind {
        return _.sym_kind;
    }

    /// Return true if this symbol is `SymbolKind.Invalid`.
    pub fn isInvalid(): bool {
        return _.sym_kind == SymbolKind.Invalid;
    }

    /// Return true if this symbol is an `External` user variable.
    pub fn isExternal(): bool {
        return _.sym_kind == SymbolKind.External;
    }

    /// Return true if this symbol is a `Slack` or `Error` pivotable variable.
    pub fn isPivotable(): bool {
        return _.sym_kind == SymbolKind.Slack or _.sym_kind == SymbolKind.Error;
    }

    /// Return true if this symbol is a `Dummy` variable.
    pub fn isDummy(): bool {
        return _.sym_kind == SymbolKind.Dummy;
    }

    /// Exact equality comparison.
    pub fn eql(other: Symbol): bool {
        return _.id == other.id and _.sym_kind == other.sym_kind;
    }
}

/// Return true if `|value| < 1e-8` (`kasuari::row::near_zero`).
pub fn nearZero(value: f64): bool {
    if (value < 0.0) {
        return -value < NEAR_ZERO_EPS;
    }
    return value < NEAR_ZERO_EPS;
}

/// A single row in the Cassowary simplex tableau (`kasuari::row::Row`):
/// `basic_var = constant + sum(cells[s] * s)`.
pub struct Row {
    cells: std.AutoHashMapUnmanaged(Symbol, f64),
    constant: f64,
    alloc: std.mem.Allocator,

    /// Construct a new empty `Row` with the given `constant` (`Row::new`).
    pub static fn init(alloc: std.mem.Allocator, c: f64): Row {
        return Row{
            .cells = .{},
            .constant = c,
            .alloc = alloc,
        };
    }

    /// Deep-clone this row using the same allocator.
    pub fn clone(): !Row {
        let out = Row.init(_.alloc, _.constant);
        let it = _.cells.iterator();
        while (entry := it.next()) {
            try out.cells.put(_.alloc, entry.key_ptr.*, entry.value_ptr.*);
        }
        return out;
    }

    /// Free all heap memory owned by this row's cell map.
    pub fn deinit(*_) {
        _.cells.deinit(_.alloc);
    }

    /// Add `v` to the row's constant term and return the updated constant (`Row::add`).
    pub fn add(*_, v: f64): f64 {
        _.constant += v;
        return _.constant;
    }

    /// Insert or accumulate `coefficient * s` into the row (`Row::insert_symbol`).
    /// Removes the entry if the resulting coefficient is near zero.
    pub fn insertSymbol(*_, s: Symbol, coefficient: f64): !void {
        let gop = try _.cells.getOrPut(_.alloc, s);
        if (gop.found_existing) {
            const next_val = gop.value_ptr.* + coefficient;
            if (nearZero(next_val)) {
                * = _.cells.remove(s);
            } else {
                gop.value_ptr.* = next_val;
            }
        } else {
            if (nearZero(coefficient)) {
                * = _.cells.remove(s);
            } else {
                gop.value_ptr.* = coefficient;
            }
        }
    }

    /// Add `other * coefficient` into this row (`Row::insert_row`).
    /// Returns true if the row's constant changed by a non-zero amount.
    pub fn insertRow(*_, other: *const Row, coefficient: f64): !bool {
        const constant_diff = other.constant * coefficient;
        _.constant += constant_diff;
        let it = other.cells.iterator();
        while (entry := it.next()) {
            try _.insertSymbol(entry.key_ptr.*, entry.value_ptr.* * coefficient);
        }
        return constant_diff != 0.0;
    }

    /// Remove symbol `s` from this row's cells (`Row::remove`).
    pub fn remove(*_, s: Symbol) {
        * = _.cells.remove(s);
    }

    /// Negate the constant and every cell coefficient in this row (`Row::reverse_sign`).
    pub fn reverseSign(*_) {
        _.constant = -_.constant;
        let it = _.cells.valueIterator();
        while (val_ptr := it.next()) {
            val_ptr.* = -val_ptr.*;
        }
    }

    /// Solve the equation `0 = constant + sum(c_i * s_i)` for symbol `s` (`Row::solve_for_symbol`).
    pub fn solveForSymbol(*_, s: Symbol) {
        const removed = _.cells.fetchRemove(s) orelse unreachable;
        const coeff = -1.0 / removed.value;
        _.constant *= coeff;
        let it = _.cells.valueIterator();
        while (val_ptr := it.next()) {
            val_ptr.* *= coeff;
        }
    }

    /// Solve the equation `lhs = constant + sum(c_i * s_i)` for `rhs` (`Row::solve_for_symbols`).
    pub fn solveForSymbols(*_, lhs: Symbol, rhs: Symbol): !void {
        try _.insertSymbol(lhs, -1.0);
        _.solveForSymbol(rhs);
    }

    /// Return the coefficient of `s` in this row, or `0.0` if absent (`Row::coefficient_for`).
    pub fn coefficientFor(s: Symbol): f64 {
        return _.cells.get(s) orelse 0.0;
    }

    /// Substitute parametric symbol `s` with `other_row` if present (`Row::substitute`).
    /// Returns true if the constant changed.
    pub fn substitute(*_, s: Symbol, other_row: *const Row): !bool {
        if (removed := _.cells.fetchRemove(s)) {
            return try _.insertRow(other_row, removed.value);
        }
        return false;
    }

    /// Return true if this row has no variable cells.
    pub fn isEmpty(): bool {
        return _.cells.count() == 0;
    }

    /// Return the number of non-zero variable cells in this row.
    pub fn cellCount(): usize {
        return _.cells.count();
    }
}

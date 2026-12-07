// packages/kasuari/src/variable.cp
// Unique solver variable identifier matching crates.io/kasuari@0.4.13.

const std = @import("std");

/// Global atomic counter guaranteeing globally unique `Variable` IDs across threads.
let next_variable_id: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);

/// Identifies a single scalar unknown in a Cassowary linear constraint system (`kasuari::Variable`).
///
/// Variables are lightweight copyable IDs allocated monotonically via `Variable.init()`.
pub struct Variable {
    id: usize,

    /// Create a new globally unique `Variable` (`Variable::new`).
    pub static fn init(): Variable {
        const assigned = next_variable_id.fetchAdd(1, .monotonic);
        return Variable{ .id = assigned };
    }

    /// Construct a `Variable` with an explicit numeric ID (useful for deterministic serialization/tests).
    pub static fn fromId(raw_id: usize): Variable {
        return Variable{ .id = raw_id };
    }

    /// Return the underlying numeric identifier.
    pub fn rawId(): usize {
        return _.id;
    }

    /// Equality comparison by variable ID.
    pub fn eql(other: Variable): bool {
        return _.id == other.id;
    }

    /// Ordering comparison by variable ID.
    pub fn cmp(other: Variable): std.math.Order {
        if (_.id < other.id) return .lt;
        if (_.id > other.id) return .gt;
        return .eq;
    }

    /// Hash key helper for hash maps.
    pub fn hashKey(): u64 {
        return @as(u64, _.id);
    }
}

/// A `(Variable, f64)` change record returned by `Solver.fetchChanges`.
pub struct VarChange {
    variable: Variable,
    value: f64,

    pub static fn init(v: Variable, val: f64): VarChange {
        return VarChange{
            .variable = v,
            .value = val,
        };
    }
}

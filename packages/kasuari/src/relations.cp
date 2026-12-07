// packages/kasuari/src/relations.cp
// Relational operators and weighted relations matching crates.io/kasuari@0.4.13.

import { Strength } from "./strength.cp";

/// Relational operator for a linear constraint (`<=`, `==`, `>=`).
pub enum RelationalOperator {
    /// `<=` (less than or equal)
    LessOrEqual,
    /// `==` (equal)
    Equal,
    /// `>=` (greater than or equal)
    GreaterOrEqual,

    /// Return the canonical symbolic representation (`"<="`, `"=="`, `">="`).
    pub fn symbol(): string {
        return switch (_) {
            .LessOrEqual => "<=",
            .Equal => "==",
            .GreaterOrEqual => ">=",
        };
    }

    /// Return the flipped operator when both sides of an inequality are negated.
    pub fn flipped(): RelationalOperator {
        return switch (_) {
            .LessOrEqual => RelationalOperator.GreaterOrEqual,
            .Equal => RelationalOperator.Equal,
            .GreaterOrEqual => RelationalOperator.LessOrEqual,
        };
    }

    /// Return true if this operator is an inequality (`<=` or `>=`).
    pub fn isInequality(): bool {
        return _ != RelationalOperator.Equal;
    }

    /// Return true if this operator is strict equality (`==`).
    pub fn isEquality(): bool {
        return _ == RelationalOperator.Equal;
    }
}

/// A relational operator paired with a `Strength` weight (`kasuari::WeightedRelation`).
pub union(enum) WeightedRelation {
    /// `==` with associated strength
    EQ: Strength,
    /// `<=` with associated strength
    LE: Strength,
    /// `>=` with associated strength
    GE: Strength,

    /// Construct a weighted equality relation.
    pub static fn eq(s: Strength): WeightedRelation {
        return WeightedRelation{ .EQ = s };
    }

    /// Construct a weighted less-than-or-equal relation.
    pub static fn le(s: Strength): WeightedRelation {
        return WeightedRelation{ .LE = s };
    }

    /// Construct a weighted greater-than-or-equal relation.
    pub static fn ge(s: Strength): WeightedRelation {
        return WeightedRelation{ .GE = s };
    }

    /// Extract the `RelationalOperator` from this weighted relation.
    pub fn operator(): RelationalOperator {
        return switch (_) {
            .EQ => RelationalOperator.Equal,
            .LE => RelationalOperator.LessOrEqual,
            .GE => RelationalOperator.GreaterOrEqual,
        };
    }

    /// Extract the `Strength` from this weighted relation.
    pub fn strength(): Strength {
        return switch (_) {
            .EQ => |s| s,
            .LE => |s| s,
            .GE => |s| s,
        };
    }

    /// Return true if the relation carries `Strength.REQUIRED`.
    pub fn isRequired(): bool {
        const s = _.strength();
        return s.isRequired();
    }
}

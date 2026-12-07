// packages/kasuari/src/term.cp
// Linear term (`coefficient * variable`) matching crates.io/kasuari@0.4.13.

import { Variable } from "./variable.cp";

/// A single linear term representing `coefficient * variable` (`kasuari::Term`).
pub struct Term {
    variable: Variable,
    coefficient: f64,

    /// Construct a new `Term` with explicit variable and coefficient (`Term::new`).
    pub static fn init(v: Variable, coeff: f64): Term {
        return Term{
            .variable = v,
            .coefficient = coeff,
        };
    }

    /// Construct a unit-coefficient `Term` (`1.0 * variable`, `Term::from_variable`).
    pub static fn fromVariable(v: Variable): Term {
        return Term{
            .variable = v,
            .coefficient = 1.0,
        };
    }

    /// Negate the term (`-coefficient * variable`).
    pub fn neg(): Term {
        return Term{
            .variable = _.variable,
            .coefficient = -_.coefficient,
        };
    }

    /// Multiply this term's coefficient by a scalar `f64`.
    pub fn mul(factor: f64): Term {
        return Term{
            .variable = _.variable,
            .coefficient = _.coefficient * factor,
        };
    }

    /// Multiply this term's coefficient by a scalar `f32`.
    pub fn mulF32(factor: f32): Term {
        return Term{
            .variable = _.variable,
            .coefficient = _.coefficient * @as(f64, factor),
        };
    }

    /// Divide this term's coefficient by a scalar `f64`.
    pub fn div(divisor: f64): Term {
        return Term{
            .variable = _.variable,
            .coefficient = _.coefficient / divisor,
        };
    }

    /// Divide this term's coefficient by a scalar `f32`.
    pub fn divF32(divisor: f32): Term {
        return Term{
            .variable = _.variable,
            .coefficient = _.coefficient / @as(f64, divisor),
        };
    }

    /// Scale this term in place by `factor`.
    pub fn scaleInPlace(*_, factor: f64) {
        _.coefficient *= factor;
    }

    /// Return true if this term has an approximately zero coefficient (`|c| < 1e-8`).
    pub fn isNearZero(): bool {
        const c = _.coefficient;
        if (c < 0.0) return -c < 1.0e-8;
        return c < 1.0e-8;
    }

    /// Exact structural equality comparison.
    pub fn eql(other: Term): bool {
        return _.variable.eql(other.variable) and _.coefficient == other.coefficient;
    }
}

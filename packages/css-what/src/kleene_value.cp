// Source: crates.io/selectors (https://github.com/servo/stylo)
// Kleene three-valued logic: https://en.wikipedia.org/wiki/Three-valued_logic#Kleene_and_Priest_logics

/// Feature flag for standard operator trait implementations.
const FEATURE_OPS: bool = true;

/// Logical negation trait mirroring `std::ops::Not`.
pub trait KleeneNot {
    /// Return the logical negation of `self`.
    fn not(): KleeneValue;
}

/// Logical conjunction trait mirroring `std::ops::BitAnd`.
pub trait KleeneBitAnd {
    /// Return the logical conjunction of `self` and `other`.
    fn bitand(other: KleeneValue): KleeneValue;
}

/// Logical disjunction trait mirroring `std::ops::BitOr`.
pub trait KleeneBitOr {
    /// Return the logical disjunction of `self` and `other`.
    fn bitor(other: KleeneValue): KleeneValue;
}

/// A "trilean" value based on Kleene three-valued logic.
///
/// Used during selector matching when evaluating sub-selectors whose
/// truth value may be indeterminate (e.g., visited-link privacy rules
/// or invalidation checks).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KleeneValue {
    /// Definitely false.
    False,
    /// Definitely true.
    True,
    /// Either true or false, but not yet determined.
    Unknown,

    /// Convert a `bool` into a `KleeneValue`.
    pub static fn from_bool(b: bool): KleeneValue {
        if (b) {
            return .True;
        }
        return .False;
    }

    /// Convert a raw numeric tag (`0` = False, `1` = True, other = Unknown).
    pub static fn from_u8(v: u8): KleeneValue {
        if (v == 0) return .False;
        if (v == 1) return .True;
        return .Unknown;
    }

    /// Convert this `KleeneValue` into a compact `u8` tag.
    pub fn to_u8(): u8 {
        if (_ == .False) return 0;
        if (_ == .True) return 1;
        return 2;
    }

    /// Turns this Kleene value into a `bool`, using `unknown` when the value
    /// is `KleeneValue.Unknown`.
    pub fn to_bool(unknown: bool): bool {
        if (_ == .True) return true;
        if (_ == .False) return false;
        return unknown;
    }

    /// Return true if this value is definitely `True`.
    pub fn is_true(): bool {
        return _ == .True;
    }

    /// Return true if this value is definitely `False`.
    pub fn is_false(): bool {
        return _ == .False;
    }

    /// Return true if this value is `Unknown`.
    pub fn is_unknown(): bool {
        return _ == .Unknown;
    }

    /// Logical negation under Kleene logic:
    /// `!True == False`, `!False == True`, `!Unknown == Unknown`.
    pub fn invert(): KleeneValue {
        if (_ == .True) return .False;
        if (_ == .False) return .True;
        return .Unknown;
    }

    /// Logical AND under Kleene logic:
    /// Returns `False` if either operand is `False`, `Unknown` if either is
    /// `Unknown`, and `True` only when both operands are `True`.
    pub fn and_val(other: KleeneValue): KleeneValue {
        if (_ == .False || other == .False) {
            return .False;
        }
        if (_ == .Unknown || other == .Unknown) {
            return .Unknown;
        }
        return .True;
    }

    /// Logical OR under Kleene logic:
    /// Returns `True` if either operand is `True`, `Unknown` if either is
    /// `Unknown`, and `False` only when both operands are `False`.
    pub fn or_val(other: KleeneValue): KleeneValue {
        if (_ == .True || other == .True) {
            return .True;
        }
        if (_ == .Unknown || other == .Unknown) {
            return .Unknown;
        }
        return .False;
    }

    /// In-place logical OR assignment (`self |= other`).
    pub fn bitor_assign(*_, other: KleeneValue) {
        *_ = _.or_val(other);
    }

    /// In-place logical AND assignment (`self &= other`).
    pub fn bitand_assign(*_, other: KleeneValue) {
        *_ = _.and_val(other);
    }

    /// Reduce a slice of `KleeneValue`s with logical OR, short-circuiting
    /// as soon as `True` is observed. Returns `False` for an empty slice.
    pub static fn any_slice(values: []const KleeneValue): KleeneValue {
        if (values.len == 0) {
            return .False;
        }
        let result: KleeneValue = .False;
        let i: usize = 0;
        while (i < values.len) {
            const r = values[i];
            if (r == .True) {
                return .True;
            }
            if (i == 0) {
                result = r;
            } else {
                result = result.or_val(r);
            }
            i += 1;
        }
        return result;
    }

    /// Reduce a slice of `KleeneValue`s with logical AND, short-circuiting
    /// as soon as `False` is observed. Returns `True` for an empty slice.
    pub static fn any_false_slice(values: []const KleeneValue): KleeneValue {
        if (values.len == 0) {
            return .True;
        }
        let result: KleeneValue = .True;
        let i: usize = 0;
        while (i < values.len) {
            const r = values[i];
            if (r == .False) {
                return .False;
            }
            if (i == 0) {
                result = r;
            } else {
                result = result.and_val(r);
            }
            i += 1;
        }
        return result;
    }

    /// Evaluate a predicate over a slice of `usize` indices with Kleene OR semantics.
    /// Short-circuits on `True`; returns `False` if the slice is empty.
    pub static fn any_index(items: []const usize, f: fn(usize): KleeneValue): KleeneValue {
        return KleeneValue.any_value_index(items, .True, .False, kleene_or_op, f);
    }

    /// Evaluate a predicate over a slice of `usize` indices with Kleene AND semantics.
    /// Short-circuits on `False`; returns `True` if the slice is empty.
    pub static fn any_false_index(items: []const usize, f: fn(usize): KleeneValue): KleeneValue {
        return KleeneValue.any_value_index(items, .False, .True, kleene_and_op, f);
    }

    static fn any_value_index(
        items: []const usize,
        short_circuit: KleeneValue,
        on_empty: KleeneValue,
        op: fn(KleeneValue, KleeneValue): KleeneValue,
        f: fn(usize): KleeneValue,
    ): KleeneValue {
        let has_result = false;
        let result: KleeneValue = on_empty;
        let i: usize = 0;
        while (i < items.len) {
            const r = f(items[i]);
            if (r == short_circuit) {
                return r;
            }
            if (has_result) {
                result = op(result, r);
            } else {
                result = r;
                has_result = true;
            }
            i += 1;
        }
        if (!has_result) {
            return on_empty;
        }
        return result;
    }
}

fn kleene_or_op(a: KleeneValue, b: KleeneValue): KleeneValue {
    return a.or_val(b);
}

fn kleene_and_op(a: KleeneValue, b: KleeneValue): KleeneValue {
    return a.and_val(b);
}

@cfg(FEATURE_OPS)
impl KleeneNot for KleeneValue {
    fn not(): KleeneValue {
        return _.invert();
    }
}

@cfg(FEATURE_OPS)
impl KleeneBitAnd for KleeneValue {
    fn bitand(other: KleeneValue): KleeneValue {
        return _.and_val(other);
    }
}

@cfg(FEATURE_OPS)
impl KleeneBitOr for KleeneValue {
    fn bitor(other: KleeneValue): KleeneValue {
        return _.or_val(other);
    }
}

// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// A simple binary sum type.
///
/// This is occasionally useful in an ad hoc fashion.
/// 1:1 port of upstream `regex_syntax::either`.

/// Tag distinguishing the `Left` vs `Right` variant of `Either`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EitherTag {
    /// Indicates the left value is active.
    Left,
    /// Indicates the right value is active.
    Right,
}

/// A simple binary sum type holding either a `Left` or `Right` value.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Either<Left, Right> {
    /// Active branch tag.
    pub tag: EitherTag,
    /// Value when `tag == EitherTag.Left`.
    pub left_val: Left?,
    /// Value when `tag == EitherTag.Right`.
    pub right_val: Right?,

    /// Constructs the `Left` variant.
    pub static fn left(v: Left): Either<Left, Right> {
        return Either<Left, Right> { tag: EitherTag.Left, left_val: v, right_val: null };
    }

    /// Constructs the `Right` variant.
    pub static fn right(v: Right): Either<Left, Right> {
        return Either<Left, Right> { tag: EitherTag.Right, left_val: null, right_val: v };
    }

    /// Returns `true` if this is the `Left` variant.
    pub fn isLeft(): bool {
        return _.tag == EitherTag.Left;
    }

    /// Returns `true` if this is the `Right` variant.
    pub fn isRight(): bool {
        return _.tag == EitherTag.Right;
    }
}

// Transitive operator implementations for `MaybeOwned<T>` and `MaybeOwnedMut<T>`.
// 1:1 port of `maybe-owned/src/transitive_impl.rs`.
//
// Covers: Add, Sub, Mul, Div, Shl, Shr, BitAnd, BitOr, BitXor,
// AddAssign, SubAssign, MulAssign, DivAssign, ShlAssign, ShrAssign,
// BitAndAssign, BitOrAssign, BitXorAssign, Neg, and Not.

import { MaybeOwned, MaybeOwnedMut } from "./types.cp";

// --- Binary arithmetic & bitwise ops on MaybeOwned<T> ---

/// Transitive `Add` for `MaybeOwned<T>`.
pub fn addMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() + rhs.get();
}

/// Transitive `Sub` for `MaybeOwned<T>`.
pub fn subMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() - rhs.get();
}

/// Transitive `Mul` for `MaybeOwned<T>`.
pub fn mulMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() * rhs.get();
}

/// Transitive `Div` for `MaybeOwned<T>`.
pub fn divMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() / rhs.get();
}

/// Transitive `Shl` for `MaybeOwned<T>`.
pub fn shlMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T {
    return lhs.get() << rhs.get();
}

/// Transitive `Shr` for `MaybeOwned<T>`.
pub fn shrMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T {
    return lhs.get() >> rhs.get();
}

/// Transitive `BitAnd` for `MaybeOwned<T>`.
pub fn bitandMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() & rhs.get();
}

/// Transitive `BitOr` for `MaybeOwned<T>`.
pub fn bitorMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() | rhs.get();
}

/// Transitive `BitXor` for `MaybeOwned<T>`.
pub fn bitxorMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T {
    return lhs.get() ^ rhs.get();
}

/// Transitive unary `Neg` (`-x`) for `MaybeOwned<T>`.
pub fn negMaybeOwned<T>(val: MaybeOwned<T>): T {
    return -val.get();
}

/// Transitive unary `Not` (`~x` bitwise / `!x` boolean) for `MaybeOwned<T>`.
pub fn bitnotMaybeOwned<T>(val: MaybeOwned<T>): T {
    return ~val.get();
}

/// Transitive boolean `Not` (`!x`) for `MaybeOwned<bool>`.
pub fn notMaybeOwnedBool(val: MaybeOwned<bool>): bool {
    return !val.get();
}

// --- Binary arithmetic & bitwise ops on MaybeOwnedMut<T> ---

/// Transitive `Add` for `MaybeOwnedMut<T>`.
pub fn addMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() + rhs.get();
}

/// Transitive `Sub` for `MaybeOwnedMut<T>`.
pub fn subMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() - rhs.get();
}

/// Transitive `Mul` for `MaybeOwnedMut<T>`.
pub fn mulMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() * rhs.get();
}

/// Transitive `Div` for `MaybeOwnedMut<T>`.
pub fn divMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() / rhs.get();
}

/// Transitive `Shl` for `MaybeOwnedMut<T>`.
pub fn shlMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T {
    return lhs.get() << rhs.get();
}

/// Transitive `Shr` for `MaybeOwnedMut<T>`.
pub fn shrMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T {
    return lhs.get() >> rhs.get();
}

/// Transitive `BitAnd` for `MaybeOwnedMut<T>`.
pub fn bitandMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() & rhs.get();
}

/// Transitive `BitOr` for `MaybeOwnedMut<T>`.
pub fn bitorMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() | rhs.get();
}

/// Transitive `BitXor` for `MaybeOwnedMut<T>`.
pub fn bitxorMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T {
    return lhs.get() ^ rhs.get();
}

/// Transitive unary `Neg` (`-x`) for `MaybeOwnedMut<T>`.
pub fn negMaybeOwnedMut<T>(val: MaybeOwnedMut<T>): T {
    return -val.get();
}

/// Transitive unary bitwise `Not` (`~x`) for `MaybeOwnedMut<T>`.
pub fn bitnotMaybeOwnedMut<T>(val: MaybeOwnedMut<T>): T {
    return ~val.get();
}

/// Transitive boolean `Not` (`!x`) for `MaybeOwnedMut<bool>`.
pub fn notMaybeOwnedMutBool(val: MaybeOwnedMut<bool>): bool {
    return !val.get();
}

// --- Assign ops on MaybeOwned<T> (promotes Borrowed -> Owned via makeOwned) ---

/// Transitive `AddAssign` (`+=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn addAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* + rhs.get();
}

/// Transitive `SubAssign` (`-=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn subAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* - rhs.get();
}

/// Transitive `MulAssign` (`*=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn mulAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* * rhs.get();
}

/// Transitive `DivAssign` (`/=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn divAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* / rhs.get();
}

/// Transitive `ShlAssign` (`<<=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn shlAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<u6>) {
    let target = lhs.makeOwned();
    target.* = target.* << rhs.get();
}

/// Transitive `ShrAssign` (`>>=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn shrAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<u6>) {
    let target = lhs.makeOwned();
    target.* = target.* >> rhs.get();
}

/// Transitive `BitAndAssign` (`&=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn bitandAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* & rhs.get();
}

/// Transitive `BitOrAssign` (`|=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn bitorAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* | rhs.get();
}

/// Transitive `BitXorAssign` (`^=`) for `MaybeOwned<T>`. Promotes borrowed to owned.
pub fn bitxorAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) {
    let target = lhs.makeOwned();
    target.* = target.* ^ rhs.get();
}

// --- Assign ops on MaybeOwnedMut<T> (mutates in-place through borrowed &mut) ---

/// Transitive `AddAssign` (`+=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn addAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* + rhs.get();
}

/// Transitive `SubAssign` (`-=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn subAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* - rhs.get();
}

/// Transitive `MulAssign` (`*=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn mulAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* * rhs.get();
}

/// Transitive `DivAssign` (`/=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn divAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* / rhs.get();
}

/// Transitive `ShlAssign` (`<<=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn shlAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>) {
    let target = lhs.asMut();
    target.* = target.* << rhs.get();
}

/// Transitive `ShrAssign` (`>>=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn shrAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>) {
    let target = lhs.asMut();
    target.* = target.* >> rhs.get();
}

/// Transitive `BitAndAssign` (`&=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn bitandAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* & rhs.get();
}

/// Transitive `BitOrAssign` (`|=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn bitorAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* | rhs.get();
}

/// Transitive `BitXorAssign` (`^=`) for `MaybeOwnedMut<T>`. Mutates borrowed source in-place.
pub fn bitxorAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) {
    let target = lhs.asMut();
    target.* = target.* ^ rhs.get();
}

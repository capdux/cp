// Serde-compatible serialization/deserialization helpers for `MaybeOwned` and `MaybeOwnedMut`.
// 1:1 port of `maybe-owned/src/serde_impls.rs`.

import { MaybeOwned, MaybeOwnedMut } from "./types.cp";

/// Unwraps the inner value of `MaybeOwned<T>` for serialization without unnecessary cloning.
pub fn serializeRef<T>(val: *MaybeOwned<T>): *const T {
    return val.deref();
}

/// Unwraps the inner value of `MaybeOwnedMut<T>` for serialization without unnecessary cloning.
pub fn serializeRefMut<T>(val: *MaybeOwnedMut<T>): *const T {
    return val.deref();
}

/// Wraps a freshly deserialized `T` into `MaybeOwned<T>.owned(v)`.
pub fn deserializeOwned<T>(val: T): MaybeOwned(@TypeOf(val)) {
    return MaybeOwned(@TypeOf(val)).owned(val);
}

/// Wraps a freshly deserialized `T` into `MaybeOwnedMut<T>.owned(v)`.
pub fn deserializeOwnedMut<T>(val: T): MaybeOwnedMut(@TypeOf(val)) {
    return MaybeOwnedMut(@TypeOf(val)).owned(val);
}

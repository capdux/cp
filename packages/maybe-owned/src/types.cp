// Core `MaybeOwned<T>` and `MaybeOwnedMut<T>` types.
// 1:1 port of `maybe-owned/src/lib.rs`.

/// Discriminant indicating whether a `MaybeOwned` / `MaybeOwnedMut` owns or borrows its value.
pub enum OwnershipKind {
    /// The wrapper owns the value `T`.
    Owned,
    /// The wrapper borrows a reference to `T`.
    Borrowed,
}

/// Three-way comparison ordering mirroring `std::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Cow-like wrapper mirroring `std::borrow::Cow<'a, T>` for conversion compatibility.
pub struct CowValue<T> {
    pub kind: OwnershipKind;
    pub owned_val: T;
    pub borrowed_ptr: (*const T)?;

    pub static fn owned(v: T): CowValue<T> {
        return CowValue<T> {
            kind: OwnershipKind.Owned,
            owned_val: v,
            borrowed_ptr: null,
        };
    }

    pub static fn borrowed(ptr: *const T): CowValue<T> {
        return CowValue<T> {
            kind: OwnershipKind.Borrowed,
            owned_val: ptr.*,
            borrowed_ptr: ptr,
        };
    }

    pub fn isOwned(): bool {
        return _.kind == OwnershipKind.Owned;
    }

    pub fn get(): T {
        if (_.kind == OwnershipKind.Owned) {
            return _.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr.*;
        }
        return _.owned_val;
    }
}

/// This type provides a way to store data to which you either have a
/// reference to or which you do own.
///
/// It provides `fromValue(T)` and `fromRef(*const T)` constructors and, in difference
/// to `Cow`, does _not_ require `ToOwned` to be implemented which makes it
/// compatible with non-cloneable or opaque data.
pub struct MaybeOwned<T> {
    /// Discriminant indicating `Owned` vs `Borrowed`.
    pub kind: OwnershipKind;
    /// Owned storage (active when `kind == OwnershipKind.Owned`).
    pub owned_val: T;
    /// Borrowed immutable pointer (active when `kind == OwnershipKind.Borrowed`).
    pub borrowed_ptr: (*const T)?;

    /// Construct an `Owned` variant holding `v`.
    pub static fn owned(v: T): MaybeOwned<T> {
        return MaybeOwned<T> {
            kind: OwnershipKind.Owned,
            owned_val: v,
            borrowed_ptr: null,
        };
    }

    /// Construct a `Borrowed` variant referencing `ptr`.
    pub static fn borrowed(ptr: *const T): MaybeOwned<T> {
        return MaybeOwned<T> {
            kind: OwnershipKind.Borrowed,
            owned_val: ptr.*,
            borrowed_ptr: ptr,
        };
    }

    /// Mirrors `From<T> for MaybeOwned<'_, T>`.
    pub static fn fromValue(v: T): MaybeOwned<T> {
        return MaybeOwned<T>.owned(v);
    }

    /// Mirrors `From<&'a T> for MaybeOwned<'a, T>`.
    pub static fn fromRef(ptr: *const T): MaybeOwned<T> {
        return MaybeOwned<T>.borrowed(ptr);
    }

    /// Mirrors `Default for MaybeOwned<'_, T>` given a default value.
    pub static fn fromDefault(defaultVal: T): MaybeOwned<T> {
        return MaybeOwned<T>.owned(defaultVal);
    }

    /// Mirrors `From<Cow<'a, T>> for MaybeOwned<'a, T>`.
    pub static fn fromCow(cow: CowValue<T>): MaybeOwned<T> {
        if (cow.kind == OwnershipKind.Owned) {
            return MaybeOwned<T>.owned(cow.owned_val);
        }
        if (ptr := cow.borrowed_ptr) {
            return MaybeOwned<T>.borrowed(ptr);
        }
        return MaybeOwned<T>.owned(cow.owned_val);
    }

    /// Mirrors `Into<Cow<'a, T>> for MaybeOwned<'a, T>`.
    pub fn intoCow(): CowValue<T> {
        if (_.kind == OwnershipKind.Owned) {
            return CowValue<T>.owned(_.owned_val);
        }
        if (ptr := _.borrowed_ptr) {
            return CowValue<T>.borrowed(ptr);
        }
        return CowValue<T>.owned(_.owned_val);
    }

    /// Returns true if the data is owned else false.
    pub fn isOwned(): bool {
        return _.kind == OwnershipKind.Owned;
    }

    /// Snake-case alias matching Rust `MaybeOwned::is_owned`.
    pub fn is_owned(): bool {
        return _.kind == OwnershipKind.Owned;
    }

    /// Returns true if the data is borrowed else false.
    pub fn isBorrowed(): bool {
        return _.kind == OwnershipKind.Borrowed;
    }

    /// Snake-case alias for `isBorrowed`.
    pub fn is_borrowed(): bool {
        return _.kind == OwnershipKind.Borrowed;
    }

    /// Returns the contained value by copy/value (for Copy/value types).
    pub fn get(): T {
        if (_.kind == OwnershipKind.Owned) {
            return _.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr.*;
        }
        return _.owned_val;
    }

    /// Mirrors `Deref::deref(&self) -> &T`.
    pub fn deref(*_): *const T {
        if (_.kind == OwnershipKind.Owned) {
            return &_.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr;
        }
        return &_.owned_val;
    }

    /// Mirrors `AsRef<T>::as_ref(&self) -> &T`.
    pub fn asRef(*_): *const T {
        return _.deref();
    }

    /// Mirrors `Borrow<T>::borrow(&self) -> &T`.
    pub fn borrow(*_): *const T {
        return _.deref();
    }

    /// Return the contained data in its owned form.
    /// If it is borrowed this will copy/clone it.
    pub fn intoOwned(): T {
        return _.get();
    }

    /// Snake-case alias matching Rust `MaybeOwned::into_owned`.
    pub fn into_owned(): T {
        return _.get();
    }

    /// Returns a `*T` if possible.
    /// If the internal representation is borrowed (`*const T`), returns `null`.
    pub fn asMut(*_): (*T)? {
        if (_.kind == OwnershipKind.Owned) {
            return &_.owned_val;
        }
        return null;
    }

    /// Snake-case alias matching Rust `MaybeOwned::as_mut`.
    pub fn as_mut(*_): (*T)? {
        return _.asMut();
    }

    /// Internally converts the type into its owned variant and returns a mutable pointer `*T`.
    /// Conversion from a reference to the owned variant is done by copying/cloning.
    pub fn makeOwned(*_): *T {
        if (_.kind == OwnershipKind.Borrowed) {
            if (ptr := _.borrowed_ptr) {
                _.owned_val = ptr.*;
            }
            _.borrowed_ptr = null;
            _.kind = OwnershipKind.Owned;
        }
        return &_.owned_val;
    }

    /// Snake-case alias matching Rust `MaybeOwned::make_owned`.
    pub fn make_owned(*_): *T {
        return _.makeOwned();
    }

    /// Acquires a mutable reference to owned data, cloning if borrowed.
    /// Mirrors deprecated Rust `MaybeOwned::to_mut` (use `makeOwned` instead).
    pub fn toMut(*_): *T {
        return _.makeOwned();
    }

    /// Snake-case alias matching Rust `MaybeOwned::to_mut`.
    pub fn to_mut(*_): *T {
        return _.makeOwned();
    }

    /// Mirrors `Clone::clone`: Owned clones the value, Borrowed copies the pointer.
    pub fn clone(): MaybeOwned<T> {
        if (_.kind == OwnershipKind.Owned) {
            return MaybeOwned<T>.owned(_.owned_val);
        }
        if (ptr := _.borrowed_ptr) {
            return MaybeOwned<T>.borrowed(ptr);
        }
        return MaybeOwned<T>.owned(_.owned_val);
    }

    /// Mirrors `PartialEq::eq`.
    pub fn eq(other: MaybeOwned<T>): bool {
        return _.get() == other.get();
    }

    /// Mirrors `PartialEq::ne`.
    pub fn ne(other: MaybeOwned<T>): bool {
        return _.get() != other.get();
    }

    /// Mirrors `Ord::cmp`.
    pub fn cmp(other: MaybeOwned<T>): Ordering {
        const a = _.get();
        const b = other.get();
        if (a < b) {
            return Ordering.Less;
        }
        if (a > b) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Mirrors `PartialOrd::partial_cmp`.
    pub fn partialCmp(other: MaybeOwned<T>): Ordering? {
        return _.cmp(other);
    }
}

/// This type is basically the same as `MaybeOwned`, but works with mutable references.
///
/// Unlike `MaybeOwned` (which acts like Copy-On-Write), mutating a `MaybeOwnedMut`
/// through `asMut` / `derefMut` / `borrowMut` directly mutates the underlying borrowed
/// source if it is in the `Borrowed` state. Calling `makeOwned` explicitly detaches
/// by copying into owned storage.
pub struct MaybeOwnedMut<T> {
    /// Discriminant indicating `Owned` vs `Borrowed`.
    pub kind: OwnershipKind;
    /// Owned storage (active when `kind == OwnershipKind.Owned`).
    pub owned_val: T;
    /// Borrowed mutable pointer (active when `kind == OwnershipKind.Borrowed`).
    pub borrowed_ptr: (*T)?;

    /// Construct an `Owned` variant holding `v`.
    pub static fn owned(v: T): MaybeOwnedMut<T> {
        return MaybeOwnedMut<T> {
            kind: OwnershipKind.Owned,
            owned_val: v,
            borrowed_ptr: null,
        };
    }

    /// Construct a `Borrowed` variant referencing mutable `ptr`.
    pub static fn borrowed(ptr: *T): MaybeOwnedMut<T> {
        return MaybeOwnedMut<T> {
            kind: OwnershipKind.Borrowed,
            owned_val: ptr.*,
            borrowed_ptr: ptr,
        };
    }

    /// Mirrors `From<T> for MaybeOwnedMut<'_, T>`.
    pub static fn fromValue(v: T): MaybeOwnedMut<T> {
        return MaybeOwnedMut<T>.owned(v);
    }

    /// Mirrors `From<&'a mut T> for MaybeOwnedMut<'a, T>`.
    pub static fn fromMutRef(ptr: *T): MaybeOwnedMut<T> {
        return MaybeOwnedMut<T>.borrowed(ptr);
    }

    /// Mirrors `Default for MaybeOwnedMut<'_, T>` given a default value.
    pub static fn fromDefault(defaultVal: T): MaybeOwnedMut<T> {
        return MaybeOwnedMut<T>.owned(defaultVal);
    }

    /// Returns true if the data is owned else false.
    pub fn isOwned(): bool {
        return _.kind == OwnershipKind.Owned;
    }

    /// Snake-case alias matching Rust `MaybeOwnedMut::is_owned`.
    pub fn is_owned(): bool {
        return _.kind == OwnershipKind.Owned;
    }

    /// Returns true if the data is borrowed else false.
    pub fn isBorrowed(): bool {
        return _.kind == OwnershipKind.Borrowed;
    }

    /// Snake-case alias for `isBorrowed`.
    pub fn is_borrowed(): bool {
        return _.kind == OwnershipKind.Borrowed;
    }

    /// Returns the contained value by copy/value.
    pub fn get(): T {
        if (_.kind == OwnershipKind.Owned) {
            return _.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr.*;
        }
        return _.owned_val;
    }

    /// Mirrors `Deref::deref(&self) -> &T`.
    pub fn deref(*_): *const T {
        if (_.kind == OwnershipKind.Owned) {
            return &_.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr;
        }
        return &_.owned_val;
    }

    /// Mirrors `AsRef<T>::as_ref(&self) -> &T`.
    pub fn asRef(*_): *const T {
        return _.deref();
    }

    /// Mirrors `Borrow<T>::borrow(&self) -> &T`.
    pub fn borrow(*_): *const T {
        return _.deref();
    }

    /// Mirrors `DerefMut::deref_mut(&mut self) -> &mut T`.
    pub fn derefMut(*_): *T {
        if (_.kind == OwnershipKind.Owned) {
            return &_.owned_val;
        }
        if (ptr := _.borrowed_ptr) {
            return ptr;
        }
        return &_.owned_val;
    }

    /// Mirrors `AsMut<T>::as_mut(&mut self) -> &mut T`.
    pub fn asMut(*_): *T {
        return _.derefMut();
    }

    /// Snake-case alias matching Rust `MaybeOwnedMut::as_mut`.
    pub fn as_mut(*_): *T {
        return _.derefMut();
    }

    /// Mirrors `BorrowMut<T>::borrow_mut(&mut self) -> &mut T`.
    pub fn borrowMut(*_): *T {
        return _.derefMut();
    }

    /// Return the contained data in its owned form.
    /// If it is borrowed this will copy/clone it.
    pub fn intoOwned(): T {
        return _.get();
    }

    /// Snake-case alias matching Rust `MaybeOwnedMut::into_owned`.
    pub fn into_owned(): T {
        return _.get();
    }

    /// Internally converts the type into its owned variant and returns a mutable pointer `*T`.
    pub fn makeOwned(*_): *T {
        if (_.kind == OwnershipKind.Borrowed) {
            if (ptr := _.borrowed_ptr) {
                _.owned_val = ptr.*;
            }
            _.borrowed_ptr = null;
            _.kind = OwnershipKind.Owned;
        }
        return &_.owned_val;
    }

    /// Snake-case alias matching Rust `MaybeOwnedMut::make_owned`.
    pub fn make_owned(*_): *T {
        return _.makeOwned();
    }

    /// Mirrors `PartialEq::eq`.
    pub fn eq(other: MaybeOwnedMut<T>): bool {
        return _.get() == other.get();
    }

    /// Mirrors `PartialEq::ne`.
    pub fn ne(other: MaybeOwnedMut<T>): bool {
        return _.get() != other.get();
    }

    /// Mirrors `Ord::cmp`.
    pub fn cmp(other: MaybeOwnedMut<T>): Ordering {
        const a = _.get();
        const b = other.get();
        if (a < b) {
            return Ordering.Less;
        }
        if (a > b) {
            return Ordering.Greater;
        }
        return Ordering.Equal;
    }

    /// Mirrors `PartialOrd::partial_cmp`.
    pub fn partialCmp(other: MaybeOwnedMut<T>): Ordering? {
        return _.cmp(other);
    }
}

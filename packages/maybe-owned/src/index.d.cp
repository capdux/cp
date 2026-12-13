// Type definitions for CP

export enum OwnershipKind {
    Owned,
    Borrowed
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class CowValue {
    kind: OwnershipKind,
    owned_val: T,
    borrowed_ptr: (&T)?,
    fn owned(v: T): CowValue<T>;
    fn borrowed(ptr: &T): CowValue<T>;
    fn isOwned(): bool;
    fn get(): T;
}

export class MaybeOwned {
    kind: OwnershipKind,
    owned_val: T,
    borrowed_ptr: (&T)?,
    fn owned(v: T): MaybeOwned<T>;
    fn borrowed(ptr: &T): MaybeOwned<T>;
    fn fromValue(v: T): MaybeOwned<T>;
    fn fromRef(ptr: &T): MaybeOwned<T>;
    fn fromDefault(defaultVal: T): MaybeOwned<T>;
    fn fromCow(cow: CowValue<T>): MaybeOwned<T>;
    fn intoCow(): CowValue<T>;
    fn isOwned(): bool;
    fn is_owned(): bool;
    fn isBorrowed(): bool;
    fn is_borrowed(): bool;
    fn get(): T;
    fn deref(_: auto): &T;
    fn asRef(_: auto): &T;
    fn borrow(_: auto): &T;
    fn intoOwned(): T;
    fn into_owned(): T;
    fn asMut(_: auto): (&mut T)?;
    fn as_mut(_: auto): (&mut T)?;
    fn makeOwned(_: auto): &mut T;
    fn make_owned(_: auto): &mut T;
    fn toMut(_: auto): &mut T;
    fn to_mut(_: auto): &mut T;
    fn clone(): MaybeOwned<T>;
    fn eq(other: MaybeOwned<T>): bool;
    fn ne(other: MaybeOwned<T>): bool;
    fn cmp(other: MaybeOwned<T>): Ordering;
    fn partialCmp(other: MaybeOwned<T>): Ordering?;
}

export class MaybeOwnedMut {
    kind: OwnershipKind,
    owned_val: T,
    borrowed_ptr: (&mut T)?,
    fn owned(v: T): MaybeOwnedMut<T>;
    fn borrowed(ptr: &mut T): MaybeOwnedMut<T>;
    fn fromValue(v: T): MaybeOwnedMut<T>;
    fn fromMutRef(ptr: &mut T): MaybeOwnedMut<T>;
    fn fromDefault(defaultVal: T): MaybeOwnedMut<T>;
    fn isOwned(): bool;
    fn is_owned(): bool;
    fn isBorrowed(): bool;
    fn is_borrowed(): bool;
    fn get(): T;
    fn deref(_: auto): &T;
    fn asRef(_: auto): &T;
    fn borrow(_: auto): &T;
    fn derefMut(_: auto): &mut T;
    fn asMut(_: auto): &mut T;
    fn as_mut(_: auto): &mut T;
    fn borrowMut(_: auto): &mut T;
    fn intoOwned(): T;
    fn into_owned(): T;
    fn makeOwned(_: auto): &mut T;
    fn make_owned(_: auto): &mut T;
    fn eq(other: MaybeOwnedMut<T>): bool;
    fn ne(other: MaybeOwnedMut<T>): bool;
    fn cmp(other: MaybeOwnedMut<T>): Ordering;
    fn partialCmp(other: MaybeOwnedMut<T>): Ordering?;
}

export fn addMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn subMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn mulMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn divMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn shlMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T;
export fn shrMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T;
export fn bitandMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn bitorMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn bitxorMaybeOwned(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T;
export fn negMaybeOwned(val: MaybeOwned<T>): T;
export fn bitnotMaybeOwned(val: MaybeOwned<T>): T;
export fn notMaybeOwnedBool(val: MaybeOwned<bool>): bool;
export fn addMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn subMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn mulMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn divMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn shlMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T;
export fn shrMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T;
export fn bitandMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn bitorMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn bitxorMaybeOwnedMut(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T;
export fn negMaybeOwnedMut(val: MaybeOwnedMut<T>): T;
export fn bitnotMaybeOwnedMut(val: MaybeOwnedMut<T>): T;
export fn notMaybeOwnedMutBool(val: MaybeOwnedMut<bool>): bool;
export fn addAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn subAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn mulAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn divAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn shlAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<u6>);
export fn shrAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<u6>);
export fn bitandAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn bitorAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn bitxorAssignMaybeOwned(lhs: &mut MaybeOwned<T>, rhs: MaybeOwned<T>);
export fn addAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn subAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn mulAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn divAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn shlAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>);
export fn shrAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>);
export fn bitandAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn bitorAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn bitxorAssignMaybeOwnedMut(lhs: &mut MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>);
export fn serializeRef(val: &mut MaybeOwned<T>): &T;
export fn serializeRefMut(val: &mut MaybeOwnedMut<T>): &T;
export fn deserializeOwned(val: T): MaybeOwned(@TypeOf(val));
export fn deserializeOwnedMut(val: T): MaybeOwnedMut(@TypeOf(val));

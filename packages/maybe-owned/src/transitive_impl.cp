// Transitive operator implementations for `MaybeOwned<T>` and `MaybeOwnedMut<T>`.
import { MaybeOwned, MaybeOwnedMut } from "./types.cp";

// Binary & unary ops on MaybeOwned<T>
pub fn addMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() + rhs.get(); }
pub fn subMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() - rhs.get(); }
pub fn mulMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() * rhs.get(); }
pub fn divMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() / rhs.get(); }
pub fn shlMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T { return lhs.get() << rhs.get(); }
pub fn shrMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<u6>): T { return lhs.get() >> rhs.get(); }
pub fn bitandMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() & rhs.get(); }
pub fn bitorMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() | rhs.get(); }
pub fn bitxorMaybeOwned<T>(lhs: MaybeOwned<T>, rhs: MaybeOwned<T>): T { return lhs.get() ^ rhs.get(); }
pub fn negMaybeOwned<T>(val: MaybeOwned<T>): T { return -val.get(); }
pub fn bitnotMaybeOwned<T>(val: MaybeOwned<T>): T { return ~val.get(); }
pub fn notMaybeOwnedBool(val: MaybeOwned<bool>): bool { return !val.get(); }

// Binary & unary ops on MaybeOwnedMut<T>
pub fn addMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() + rhs.get(); }
pub fn subMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() - rhs.get(); }
pub fn mulMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() * rhs.get(); }
pub fn divMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() / rhs.get(); }
pub fn shlMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T { return lhs.get() << rhs.get(); }
pub fn shrMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>): T { return lhs.get() >> rhs.get(); }
pub fn bitandMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() & rhs.get(); }
pub fn bitorMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() | rhs.get(); }
pub fn bitxorMaybeOwnedMut<T>(lhs: MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>): T { return lhs.get() ^ rhs.get(); }
pub fn negMaybeOwnedMut<T>(val: MaybeOwnedMut<T>): T { return -val.get(); }
pub fn bitnotMaybeOwnedMut<T>(val: MaybeOwnedMut<T>): T { return ~val.get(); }
pub fn notMaybeOwnedMutBool(val: MaybeOwnedMut<bool>): bool { return !val.get(); }

// Assign ops on MaybeOwned<T> (promotes Borrowed -> Owned via makeOwned)
pub fn addAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* + rhs.get(); }
pub fn subAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* - rhs.get(); }
pub fn mulAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* * rhs.get(); }
pub fn divAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* / rhs.get(); }
pub fn shlAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<u6>) { const t = lhs.makeOwned(); t.* = t.* << rhs.get(); }
pub fn shrAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<u6>) { const t = lhs.makeOwned(); t.* = t.* >> rhs.get(); }
pub fn bitandAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* & rhs.get(); }
pub fn bitorAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* | rhs.get(); }
pub fn bitxorAssignMaybeOwned<T>(lhs: *MaybeOwned<T>, rhs: MaybeOwned<T>) { const t = lhs.makeOwned(); t.* = t.* ^ rhs.get(); }

// Assign ops on MaybeOwnedMut<T> (mutates in-place through borrowed &mut)
pub fn addAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* + rhs.get(); }
pub fn subAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* - rhs.get(); }
pub fn mulAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* * rhs.get(); }
pub fn divAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* / rhs.get(); }
pub fn shlAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>) { const t = lhs.asMut(); t.* = t.* << rhs.get(); }
pub fn shrAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<u6>) { const t = lhs.asMut(); t.* = t.* >> rhs.get(); }
pub fn bitandAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* & rhs.get(); }
pub fn bitorAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* | rhs.get(); }
pub fn bitxorAssignMaybeOwnedMut<T>(lhs: *MaybeOwnedMut<T>, rhs: MaybeOwnedMut<T>) { const t = lhs.asMut(); t.* = t.* ^ rhs.get(); }

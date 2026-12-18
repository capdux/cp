// cap/test/testPkgMaybeOwned.cp — Comprehensive tests for maybe-owned package
import { test, expect } from "cap:test";
import {
    OwnershipKind,
    Ordering,
    CowValue,
    MaybeOwned,
    MaybeOwnedMut,
    addMaybeOwned,
    subMaybeOwned,
    mulMaybeOwned,
    negMaybeOwned,
    notMaybeOwnedBool,
    addAssignMaybeOwned,
    addAssignMaybeOwnedMut,
    bitxorAssignMaybeOwnedMut,
    deserializeOwned,
    deserializeOwnedMut,
} from "maybe-owned";

test("maybe-owned: MaybeOwned owned vs borrowed lifecycle", () => {
    const base: i32 = 42;
    let borrowed = MaybeOwned<i32>.fromRef(&base);
    expect(borrowed.isOwned()).toBe(false);
    expect(borrowed.isBorrowed()).toBe(true);
    expect(borrowed.get() == 42).toBe(true);
    expect(borrowed.asMut() == null).toBe(true);

    // makeOwned promotes Borrowed -> Owned without mutating `base`
    let mutPtr = borrowed.makeOwned();
    mutPtr.* = 99;
    expect(borrowed.isOwned()).toBe(true);
    expect(borrowed.get() == 99).toBe(true);
    expect(base == 42).toBe(true);

    // Cow conversion roundtrip
    const cow = borrowed.intoCow();
    expect(cow.isOwned()).toBe(true);
    const back = MaybeOwned<i32>.fromCow(cow);
    expect(back.get() == 99).toBe(true);

    // Clone & equality & ordering
    const cloned = back.clone();
    expect(cloned.eq(back)).toBe(true);
    const smaller = MaybeOwned<i32>.owned(10);
    expect(smaller.cmp(back) == Ordering.Less).toBe(true);
});

test("maybe-owned: MaybeOwnedMut mutates borrowed source in-place", () => {
    let source: i32 = 10;
    let m = MaybeOwnedMut<i32>.fromMutRef(&source);
    expect(m.isBorrowed()).toBe(true);
    expect(m.get() == 10).toBe(true);

    let p = m.asMut();
    p.* = 25;
    expect(source == 25).toBe(true);
    expect(m.get() == 25).toBe(true);
    expect(m.isBorrowed()).toBe(true);

    // Transitive addAssign mutates source in-place
    const delta = MaybeOwnedMut<i32>.owned(5);
    addAssignMaybeOwnedMut(i32, &m, delta);
    expect(source == 30).toBe(true);

    // makeOwned detaches from source
    let detached = m.makeOwned();
    detached.* = 100;
    expect(m.isOwned()).toBe(true);
    expect(m.get() == 100).toBe(true);
    expect(source == 30).toBe(true);
});

test("maybe-owned: transitive operators and serde helpers", () => {
    const a: i32 = 12;
    const b: i32 = 3;
    let ma = MaybeOwned<i32>.fromRef(&a);
    const mb = MaybeOwned<i32>.fromRef(&b);

    expect(addMaybeOwned(i32, ma, mb) == 15).toBe(true);
    expect(subMaybeOwned(i32, ma, mb) == 9).toBe(true);
    expect(mulMaybeOwned(i32, ma, mb) == 36).toBe(true);
    expect(negMaybeOwned(i32, ma) == -12).toBe(true);
    expect(notMaybeOwnedBool(MaybeOwned<bool>.owned(true)) == false).toBe(true);

    // addAssign on MaybeOwned promotes borrowed -> owned
    addAssignMaybeOwned(i32, &ma, mb);
    expect(ma.isOwned()).toBe(true);
    expect(ma.get() == 15).toBe(true);
    expect(a == 12).toBe(true);

    // Bitwise xor assign on MaybeOwnedMut
    let bits: u32 = 0b1010;
    let mbits = MaybeOwnedMut<u32>.borrowed(&bits);
    bitxorAssignMaybeOwnedMut(u32, &mbits, MaybeOwnedMut<u32>.owned(0b1100));
    expect(bits == 0b0110).toBe(true);

    // Serde helpers
    const d1 = deserializeOwned(77);
    expect(d1.isOwned() && d1.get() == 77).toBe(true);
    const d2 = deserializeOwnedMut(88);
    expect(d2.isOwned() && d2.get() == 88).toBe(true);
});

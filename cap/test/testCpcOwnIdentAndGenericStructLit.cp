import { expect_eq, expect_true } from "cap:test";

struct Vessel {
    is_own: bool,
    id: u32,
}

fn makeVessel(is_own: bool, id: u32): Vessel {
    return Vessel{ is_own: is_own, id: id };
}

fn inspectVessel(own_flag: bool): u32 {
    const own = makeVessel(own_flag, 7);
    if (own.is_own) {
        return own.id;
    }
    return 0;
}

struct OwnedToken {
    value: i32,
}

fn consumeOwned(own tok: OwnedToken): i32 {
    return tok.value * 2;
}

struct Inner<K, V> {
    occupied: bool = false,
    key: K = std.mem.zeroes(K),
    val: V = std.mem.zeroes(V),

    static fn empty(): Inner<K, V> {
        return Inner<K, V>{};
    }

    fn isOccupied(): bool {
        return _.occupied;
    }
}

struct Outer<K, V, const CAP: usize> {
    slots: [CAP]Inner<K, V> = [Inner<K, V>{}; CAP],
    backup: Inner<K, V> = Inner<K, V>{},
    count: usize = 0,

    static fn init(): Outer<K, V, CAP> {
        return Outer<K, V, CAP>{};
    }

    fn makeInner(k: K, v: V): Inner<K, V> {
        return Inner<K, V>{ occupied: true, key: k, val: v };
    }

    fn cloneEmpty(): Outer<K, V, CAP> {
        return Outer<K, V, CAP>{ count: 0 };
    }
}

test("1. contextual keyword own as variable name before dot and member access", () => {
    const own = Vessel{ is_own: true, id: 7 };
    expect_true(own.is_own);
    expect_eq(own.id, 7 as u32);
    expect_eq(inspectVessel(true), 7 as u32);
    expect_eq(inspectVessel(false), 0 as u32);

    // Ensure `own` still works as an ownership transfer prefix operator
    const t = OwnedToken{ value: 21 };
    expect_eq(consumeOwned(own t), 42);
});

test("2. generic struct literal Inner<K, V>{} and self Outer<K, V, CAP>{} inside Outer", () => {
    let o = Outer<u32, i64, 4>.init();
    expect_eq(o.count, 0 as usize);
    expect_true(!o.slots[0].isOccupied());
    expect_true(!o.backup.isOccupied());

    const item = o.makeInner(99 as u32, -123 as i64);
    expect_true(item.isOccupied());
    expect_eq(item.key, 99 as u32);
    expect_eq(item.val, -123 as i64);

    const o2 = o.cloneEmpty();
    expect_eq(o2.count, 0 as usize);
    expect_true(!o2.slots[3].isOccupied());
});

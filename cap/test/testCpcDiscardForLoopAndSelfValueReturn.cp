// Regression test for cpc codegen (Batch 89a):
// 1. `for (_ of 0..N)` / `for (_ of start..=end)` / `for (_ of slice)` without Zig 0.17 `'_' used as an identifier` error.
// 2. Value-semantic `struct` method `return _;` returning `T` / `T?` / `T ! E` auto-dereferencing `self.*`,
//    while preserving `*const T` pointer returns and `ref_classes`.

import { test, expect_eq } from "cap:test";

error CounterErr {
    Negative,
}

struct Counter {
    val: i32;
    label: []const u8 = "ok";

    fn bumpAndReturn(*_): Counter {
        _.val += 1;
        return _;
    }

    fn asValue(&_): Counter {
        return _;
    }

    fn positiveOrNull(&_): Counter? {
        if (_.val > 0) {
            return _;
        }
        return null;
    }

    fn checkedNative(&_): Counter ! CounterErr {
        if (_.val < 0) {
            return CounterErr.Negative;
        }
        return _;
    }

    fn checkedDyn(&_): Counter ! Err {
        if (_.val < 0) {
            return Err("negative");
        }
        return _;
    }

    fn asConstPtr(&_): *const Counter {
        return _;
    }

    fn repeatAdd(*_, n: i32): i32 {
        for (_ of 0..n) {
            _.val += 2;
        }
        return _.val;
    }
}

class RefBox {
    v: i32;

    fn bump(*_): RefBox {
        _.v += 10;
        return _;
    }
}

test("discard binding in range and slice for loops", () => {
    let count1: i32 = 0;
    for (_ of 0..5) {
        count1 += 1;
    }
    expect_eq(count1, 5);

    let count2: i32 = 0;
    for (_ of 1..=3) {
        count2 += 10;
    }
    expect_eq(count2, 30);

    // Nested discard range loops should generate unique hidden loop indices
    let nested: i32 = 0;
    for (_ of 0..3) {
        for (_ of 1..=2) {
            nested += 1;
        }
    }
    expect_eq(nested, 6);

    // Slice discard iteration
    const items = [10, 20, 30, 40];
    let sliceCount: i32 = 0;
    for (_ of items) {
        sliceCount += 1;
    }
    expect_eq(sliceCount, 4);

    // Discard range loop inside struct method without shadowing receiver `_`
    let c = Counter{ val: 1 };
    expect_eq(c.repeatAdd(3), 7);
});

test("value-semantic struct return _ for Self / Self? / Self!E and *const Self", () => {
    let c = Counter{ val: 5 };
    const bumped = c.bumpAndReturn();
    expect_eq(bumped.val, 6);
    expect_eq(c.val, 6);

    const copied = c.asValue();
    expect_eq(copied.val, 6);

    const optHit = c.positiveOrNull();
    expect_eq(optHit != null, true);
    if (v := optHit) {
        expect_eq(v.val, 6);
    }

    const neg = Counter{ val: -1 };
    const optMiss = neg.positiveOrNull();
    expect_eq(optMiss == null, true);

    const okNative = c.checkedNative() catch Counter{ val: 0 };
    expect_eq(okNative.val, 6);

    const okDyn = c.checkedDyn() catch Counter{ val: 0 };
    expect_eq(okDyn.val, 6);

    // Pointer return `*const Counter` must still return pointer without dereference
    const p: *const Counter = c.asConstPtr();
    expect_eq(p.*.val, 6);

    // Reference class `return _;` must remain unaffected
    let rb = RefBox{ v: 3 };
    const rb2 = rb.bump();
    expect_eq(rb2.v, 13);
});

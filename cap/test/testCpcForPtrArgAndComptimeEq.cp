import { test, expect_eq } from "cap:test";

struct Item {
    id: i32,
    weight: i32,
}

fn readPtr(p: *const Item): i32 {
    return p.id * 10 + p.weight;
}

fn bumpPtr(p: *Item, delta: i32) {
    p.weight += delta;
}

fn takeByVal(v: Item): i32 {
    return v.id + v.weight;
}

fn checkN(comptime N: usize): usize {
    if (N == 4) {
        return 40;
    } else {
        @compileError("bad N");
    }
}

fn checkPair(comptime A: usize, comptime B: usize): usize {
    if (A == B) {
        return A * 10 + B;
    } else {
        @compileError("mismatched pair");
    }
}

fn makeLenChecker(comptime max_bytes: usize): type {
    return struct {
        pub static fn checkExact(comptime s: string): usize {
            if (s.len == max_bytes) {
                return max_bytes * 2;
            } else {
                @compileError("wrong length");
            }
        }
    };
}

enum SampleError {
    Alpha,
    Beta,
}

test("1. for (*item of slice) passes pointer to *const T, *T, and value to T", () => {
    let items: [3]Item = [
        Item { id: 1, weight: 2 },
        Item { id: 2, weight: 3 },
        Item { id: 3, weight: 4 },
    ];
    let slice: []Item = items[0..];

    let sum_const_ptr: i32 = 0;
    for (*item of slice) {
        sum_const_ptr += readPtr(item);
        bumpPtr(item, 5);
    }
    // Before bump: (12 + 23 + 34) = 69
    expect_eq(sum_const_ptr, i32(69));

    let sum_by_val: i32 = 0;
    for (*item of slice) {
        sum_by_val += takeByVal(item);
    }
    // After bump (+5 each): (1+7) + (2+8) + (3+9) = 8 + 10 + 12 = 30
    expect_eq(sum_by_val, i32(30));
});

test("2. comptime == prunes @compileError branches", () => {
    expect_eq(checkN(4), usize(40));
    expect_eq(checkPair(7, 7), usize(77));
    const C4 = makeLenChecker(4);
    expect_eq(C4.checkExact("abcd"), usize(8));
});

test("3. non-regression: string ==, optional == null, error-set ==", () => {
    const a: string = "hello";
    const b: string = "hello";
    const c: string = "world";
    expect_eq(a == b, true);
    expect_eq(a != c, true);
    expect_eq(a == c, false);

    let opt_none: i32? = null;
    let opt_some: i32? = 42;
    expect_eq(opt_none == null, true);
    expect_eq(opt_some != null, true);
    expect_eq(opt_some == i32(42), true);

    const e1: anyerror = error.Alpha;
    const e2: anyerror = error.Alpha;
    const e3: anyerror = error.Beta;
    expect_eq(e1 == e2, true);
    expect_eq(e1 != e3, true);
    expect_eq(e1 == e3, false);
});

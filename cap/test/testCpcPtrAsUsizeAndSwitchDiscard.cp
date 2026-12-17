import { test, expect_eq } from "cap:test";

struct BoxedVal {
    val: i64,
}

error SampleErr {
    Boom,
}

fn mayFail(flag: bool): i32!SampleErr {
    if (flag) {
        return SampleErr.Boom;
    }
    return 42;
}

let discard_calls: i32 = 0;

fn helper(): i32 {
    discard_calls += 1;
    return discard_calls;
}

test("pointer-to-int cast (&x) as usize, ptr as usize, (&x) as u64 and round-trip", () => {
    let x = BoxedVal{ val: 99 };
    const addr = (&x) as usize;
    const ptr: *const BoxedVal = &x;
    const addr2 = ptr as usize;
    const addr64 = (&x) as u64;
    const addr_isize = (&x) as isize;

    expect_eq(addr != 0, true);
    expect_eq(addr, addr2);
    expect_eq(addr64, addr as u64);
    expect_eq(addr_isize, addr as isize);

    unsafe {
        const back = addr as *const BoxedVal;
        expect_eq(back.val, @as(i64, 99));
    }
});

test("switch statement immediately followed by discard * = helper() without semicolon", () => {
    discard_calls = 0;
    let hit: i32 = 0;
    const x: i32 = 1;
    switch (x) {
        1 => { hit = 10; },
        else => { hit = 20; },
    }
    * = helper();
    expect_eq(hit, 10);
    expect_eq(discard_calls, 1);

    let err_seen: i32 = 0;
    switch (mayFail(true)) {
        v => { * = v; },
        err(e) => { * = e; err_seen += 1; },
    }
    * = helper();
    expect_eq(err_seen, 1);
    expect_eq(discard_calls, 2);
});

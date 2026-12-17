// Regression test for cpc codegen:
// 1. Void-payload tagged union literals `Msg{ .ping = {} }` / `Msg{ ping: {} }` emitting `{}` instead of `.{}`.
// 2. Empty slice borrow `&[]` emitting `&.{}` instead of `(&&.{})`.

import { test, expect_eq } from "cap:test";

union(enum) Msg {
    ping: void;
    data: i32;
}

enum Event {
    idle,
    count(i32),
}

struct SliceHolder {
    items: []const u8 = &[];
    tag: u32 = 7;
}

fn describeMsg(m: Msg): i32 {
    return match (m) {
        .ping => 1,
        .data(v) => v,
    };
}

fn describeEvent(e: Event): i32 {
    return match (e) {
        .idle => 10,
        .count(n) => n,
    };
}

test("void-payload tagged union literal with dot and colon syntax", () => {
    const m1 = Msg{ .ping = {} };
    const m2 = Msg{ ping: {} };
    const m3 = Msg{ data: 42 };

    expect_eq(describeMsg(m1), 1);
    expect_eq(describeMsg(m2), 1);
    expect_eq(describeMsg(m3), 42);

    const e1 = Event{ .idle = {} };
    const e2 = Event{ idle: {} };
    const e3 = Event{ count: 99 };

    expect_eq(describeEvent(e1), 10);
    expect_eq(describeEvent(e2), 10);
    expect_eq(describeEvent(e3), 99);
});

test("empty slice borrow in struct default and local const", () => {
    const empty: []const u8 = &[];
    expect_eq(empty.len, 0);

    const h = SliceHolder{};
    expect_eq(h.items.len, 0);
    expect_eq(h.tag, 7);

    const h2 = SliceHolder{ .items = &[], .tag = 9 };
    expect_eq(h2.items.len, 0);
    expect_eq(h2.tag, 9);
});

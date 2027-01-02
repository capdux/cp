// cap/test/testAsyncIfAwait.cp
// Regression test for task-cappage-20270103-dux-async-if-await:
// Lowering `if` / `if-else` containing `await` inside `Dux` `async fn` CPS state machines.

import { expect_eq } from "cap:test";

async fn async_step(x: i32): i32 {
    return x + 10;
}

pub class CacheDux extends Dux {
    hits: i32;
    last_reply: []const u8;

    pub fn init() {
        _.hits = 0;
        _.last_reply = "";
    }

    pub async fn incr(*_, key: []const u8): []const u8 {
        * = key;
        _.hits += 1;
        return "ok";
    }

    pub fn reply(*_, msg: []const u8) {
        _.last_reply = msg;
    }

    // Case 1: Dux `async fn` with `if` containing `await` and early `return`
    pub async fn runWithEarlyReturn(*_, hot: []const u8) {
        if (hot.len > 0) {
            const hit = await _.incr("stats:hit");
            if (hit.len > 0) {}
            _.reply(hot);
            return;
        }
        _.reply("miss");
    }

    // Case 2: `if / else` where both branches contain `await` and fall through to join
    pub async fn runIfElseAwait(*_, flag: bool): i32 {
        let out: i32 = 0;
        if (flag) {
            const a = await async_step(5);
            out = a + 1;
        } else {
            const b = await async_step(20);
            out = b + 2;
        }
        const tail = await async_step(out);
        return tail;
    }

    // Case 3: `if` without `else` containing `await`, followed by trailing statements
    pub async fn runIfFallthrough(*_, take_branch: bool): i32 {
        let total: i32 = 1;
        if (take_branch) {
            const step = await async_step(total);
            total = step;
        }
        total += 100;
        return total;
    }
}

async fn main() {
    let total: i32 = 1;
    if (total > 0) {
        const v1 = await async_step(total);
        total = v1;
    }
    expect_eq(total, 11);

    let branch_res: i32 = 0;
    if (total == 11) {
        const a = await async_step(2);
        branch_res = a;
    } else {
        const b = await async_step(99);
        branch_res = b;
    }
    expect_eq(branch_res, 12);

    let skip_res: i32 = 7;
    if (total == 999) {
        const c = await async_step(1);
        skip_res = c;
    }
    expect_eq(skip_res, 7);

    @print("testAsyncIfAwait passed!");
}

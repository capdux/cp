// cap/test/testPkgLoop9.cp — Comprehensive tests for loop9 package
const std = @import("std");
import { test, expect } from "cap:test";
import { ImgRef } from "imgref";
import { Triple, loop9Img, loop9, loop9ImgCtx, loop9Ctx } from "loop9";

struct CountCtx {
    pub count: usize,
}

fn countCb(ctx: *CountCtx, _x: usize, _y: usize, _top: Triple<i32>, _mid: Triple<i32>, _bot: Triple<i32>) {
    ctx.count += 1;
}

struct CollectCtx {
    pub items: [32]i32,
    pub len: usize,
}

fn collectCenterCb(ctx: *CollectCtx, _x: usize, _y: usize, _top: Triple<i32>, mid: Triple<i32>, _bot: Triple<i32>) {
    ctx.items[ctx.len] = mid.curr;
    ctx.len += 1;
}

struct WindowCheckCtx {
    pub checked_tl: bool,
    pub checked_center: bool,
    pub checked_br: bool,
}

fn windowCheckCb(ctx: *WindowCheckCtx, x: usize, y: usize, top: Triple<i32>, mid: Triple<i32>, bot: Triple<i32>) {
    if (x == 0 && y == 0) {
        // Top-left corner duplicates edges: all prev/top are 1
        ctx.checked_tl = top.prev == 1 && top.curr == 1 && top.next == 2
            && mid.prev == 1 && mid.curr == 1 && mid.next == 2
            && bot.prev == 5 && bot.curr == 5 && bot.next == 6;
    }
    if (x == 1 && y == 1) {
        // Center pixel 6 surrounded by [1,2,3], [5,6,7], [9,10,11]
        ctx.checked_center = top.prev == 1 && top.curr == 2 && top.next == 3
            && mid.prev == 5 && mid.curr == 6 && mid.next == 7
            && bot.prev == 9 && bot.curr == 10 && bot.next == 11;
    }
    if (x == 3 && y == 3) {
        // Bottom-right corner pixel 16 duplicates right/bottom edges
        ctx.checked_br = top.prev == 11 && top.curr == 12 && top.next == 12
            && mid.prev == 15 && mid.curr == 16 && mid.next == 16
            && bot.prev == 15 && bot.curr == 16 && bot.next == 16;
    }
}

test("loop9: Triple new, asArray, advance, and eql", () => {
    let t = Triple<i32>.new(1, 2, 3);
    const arr = t.asArray();
    expect(arr[0] == 1 && arr[1] == 2 && arr[2] == 3).toBe(true);

    const t2 = t.advance(4);
    expect(t2.eql(Triple<i32>.new(2, 3, 4))).toBe(true);

    // Passing null duplicates the last element
    const t3 = t2.advance(null);
    expect(t3.eql(Triple<i32>.new(3, 4, 4))).toBe(true);
});

test("loop9: out-of-bounds fragments visit exact w*h pixels without panicking", () => {
    const buf: [20]i32 = [0; 20];
    const img = ImgRef<i32>.new(&buf, 5, 4);
    let w: usize = 1;
    while (w < 8) {
        let h: usize = 1;
        while (h < 8) {
            let x: usize = 0;
            while (x < 8) {
                let y: usize = 0;
                while (y < 8) {
                    let ctx = CountCtx { count: 0 };
                    loop9Ctx(i32, CountCtx, img, x, y, w, h, &ctx, countCb);
                    expect(ctx.count == w * h).toBe(true);
                    y += 1;
                }
                x += 1;
            }
            h += 1;
        }
        w += 1;
    }
});

test("loop9: strided image fragments and 3x3 edge-duplicated windows", () => {
    const src: [20]i32 = [
        1, 2, 3, 4, 0,
        5, 6, 7, 8, 0,
        9, 10, 11, 12, 0,
        13, 14, 15, 16, 0,
    ];
    const img = ImgRef<i32>.newStride(&src, 4, 4, 5);
    expect(img.width() == 4).toBe(true);
    expect(img.stride() == 5).toBe(true);
    expect(img.height() == 4).toBe(true);

    // Full image
    let c1 = CollectCtx { items: [0; 32], len: 0 };
    loop9ImgCtx(i32, CollectCtx, img, &c1, collectCenterCb);
    expect(c1.len == 16).toBe(true);
    expect(c1.items[0] == 1 && c1.items[5] == 6 && c1.items[15] == 16).toBe(true);

    // Top row fragment (0, 0, 4, 1)
    let c2 = CollectCtx { items: [0; 32], len: 0 };
    loop9Ctx(i32, CollectCtx, img, 0, 0, 4, 1, &c2, collectCenterCb);
    expect(c2.len == 4).toBe(true);
    expect(c2.items[0] == 1 && c2.items[3] == 4).toBe(true);

    // Bottom row fragment (0, 3, 4, 1)
    let c3 = CollectCtx { items: [0; 32], len: 0 };
    loop9Ctx(i32, CollectCtx, img, 0, 3, 4, 1, &c3, collectCenterCb);
    expect(c3.len == 4).toBe(true);
    expect(c3.items[0] == 13 && c3.items[3] == 16).toBe(true);

    // Sub-rect (1, 0, 3, 4)
    let c4 = CollectCtx { items: [0; 32], len: 0 };
    loop9Ctx(i32, CollectCtx, img, 1, 0, 3, 4, &c4, collectCenterCb);
    expect(c4.len == 12).toBe(true);
    expect(c4.items[0] == 2 && c4.items[11] == 16).toBe(true);

    // Verify 3x3 neighbor windows at corners & center
    let wctx = WindowCheckCtx {
        checked_tl: false,
        checked_center: false,
        checked_br: false,
    };
    loop9ImgCtx(i32, WindowCheckCtx, img, &wctx, windowCheckCb);
    expect(wctx.checked_tl).toBe(true);
    expect(wctx.checked_center).toBe(true);
    expect(wctx.checked_br).toBe(true);
});

const std = @import("std");
import { test, expect_eq } from "cap:test";

struct WordStore {
    words: []u64;
    count: i32;
    data: i32;

    pub fn cloneWordsTopLevel(alloc: anytype): ![]u64 {
        let words = alloc.alloc(u64, _.words.len)?;
        @memcpy(words, _.words);
        return words;
    }

    pub fn cloneWordsInIf(alloc: anytype, doCopy: bool): ![]u64 {
        if (doCopy) {
            let words = alloc.alloc(u64, _.words.len)?;
            @memcpy(words, _.words);
            return words;
        }
        return _.words;
    }

    pub fn addCount(count: i32): i32 {
        return _.count + count;
    }

    pub fn nestedBlockShadow(): i32 {
        let out: i32 = 0;
        {
            let data: i32 = 40;
            out = data + _.data;
        }
        // After the nested block exits, bare `data` must refer to `_.data` again
        return out + data;
    }

    pub fn loopAndCaptureShadow(opt: i32?): i32 {
        let total: i32 = 0;
        if (data := opt) {
            total += data + _.data;
        }
        for (count in 1..4) {
            total += count;
        }
        return total + count;
    }
}

test("struct method local variable shadowing field with @memcpy (top-level & inside if)", () => {
    const alloc = std.testing.allocator;
    let src = alloc.alloc(u64, 3)?;
    defer alloc.free(src);
    src[0] = 11;
    src[1] = 22;
    src[2] = 33;

    const store = WordStore{
        words: src,
        count: 10,
        data: 5,
    };

    let c1 = store.cloneWordsTopLevel(alloc)?;
    defer alloc.free(c1);
    expect_eq(c1.len, 3);
    expect_eq(c1[0], 11);
    expect_eq(c1[1], 22);
    expect_eq(c1[2], 33);
    c1[0] = 999;
    expect_eq(store.words[0], 11);

    let c2 = store.cloneWordsInIf(alloc, true)?;
    defer alloc.free(c2);
    expect_eq(c2.len, 3);
    expect_eq(c2[0], 11);
    expect_eq(c2[1], 22);
    expect_eq(c2[2], 33);
    c2[1] = 888;
    expect_eq(store.words[1], 22);
});

test("struct method parameter shadowing field", () => {
    const alloc = std.testing.allocator;
    let empty = alloc.alloc(u64, 0)?;
    defer alloc.free(empty);
    const store = WordStore{
        words: empty,
        count: 10,
        data: 5,
    };
    expect_eq(store.addCount(7), 17);
});

test("struct method nested block and control-flow local shadowing field", () => {
    const alloc = std.testing.allocator;
    let empty = alloc.alloc(u64, 0)?;
    defer alloc.free(empty);
    const store = WordStore{
        words: empty,
        count: 10,
        data: 5,
    };
    // Inside block: data(40) + _.data(5) = 45; after block: + data(5) = 50
    expect_eq(store.nestedBlockShadow(), 50);
    // if-capture: data(100) + _.data(5) = 105; for count in 1..4: +1+2+3 = 111; after loop: + count(10) = 121
    expect_eq(store.loopAndCaptureShadow(100), 121);
});

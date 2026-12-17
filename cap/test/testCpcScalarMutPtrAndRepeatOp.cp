import { test, assert, assertEq } from "cap:test";

fn writeByte(buf: []u8, pos: *usize, b: u8) {
    buf[pos.*] = b;
    pos.* += 1;
}

fn bump(x: *i32) {
    x.* += 5;
}

fn accumulateCopy(cursor: *usize, steps: usize): usize {
    cursor += steps;
    return cursor;
}

fn strEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

test("scalar mutable pointer params mutate caller state", () => {
    let buf: [8]u8 = [0; 8];
    let pos: usize = 0;
    writeByte(buf[0..], *pos, 'A');
    writeByte(buf[0..], *pos, 'B');
    assertEq(pos, 2);
    assertEq(buf[0], 'A');
    assertEq(buf[1], 'B');

    let n: i32 = 10;
    bump(*n);
    assertEq(n, 15);
    bump(*n);
    assertEq(n, 20);

    // Value-copy mutable parameter (direct reassignment without .*) does not mutate caller
    let base: usize = 7;
    const next = accumulateCopy(base, 3);
    assertEq(next, 10);
    assertEq(base, 7);
});

test("Zig ** repeat operator on string literals", () => {
    const zeros = "0" ** 8;
    assertEq(zeros.len, 8);
    assert(strEql(zeros, "00000000"));

    const ab3 = "ab" ** 3;
    assertEq(ab3.len, 6);
    assert(strEql(ab3, "ababab"));
});

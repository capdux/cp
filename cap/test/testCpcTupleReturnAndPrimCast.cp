import { test, expect } from "cap:test";

struct Slot {
    title_len: usize;
    count: u32;
}

fn makePair(a: usize, b: usize): [usize, usize] {
    return [a, b];
}

fn findRange(found: bool, start: usize, end: usize): [usize, usize]? {
    if (!found) {
        return null;
    }
    return [start, end];
}

fn makeMixed(id: i32, name: string): [i32, string] {
    return [id, name];
}

fn checkedPair(ok: bool, a: usize, b: usize): [usize, usize]! {
    if (!ok) {
        return error.InvalidPair;
    }
    return [a, b];
}

test("return [a, b] from tuple and optional-tuple functions", () => {
    let [x, y] = makePair(10, 25);
    expect(x).toBe(10);
    expect(y).toBe(25);

    let some_pair = findRange(true, 3, 9);
    expect(some_pair != null).toBe(true);
    if (p := some_pair) {
        expect(p[0]).toBe(3);
        expect(p[1]).toBe(9);
    }

    let none_pair = findRange(false, 1, 2);
    expect(none_pair == null).toBe(true);

    let [mid, mname] = makeMixed(7, "ok");
    expect(mid).toBe(7);
    expect(mname).toBe("ok");

    let [cx, cy] = checkedPair(true, 4, 8) catch [0 as usize, 0 as usize];
    expect(cx).toBe(4);
    expect(cy).toBe(8);
});

test("function-style float casts f64/f32 on ints and floats", () => {
    let slot = Slot { title_len: 42, count: 7 };
    let a: f64 = f64(slot.title_len);
    expect(a == 42.0).toBe(true);

    let i_val: i32 = -15;
    let b: f64 = f64(i_val);
    expect(b == -15.0).toBe(true);

    let f32_val: f32 = 3.5;
    let c: f64 = f64(f32_val);
    expect(c == 3.5).toBe(true);

    let u32_val: u32 = 12;
    let d: f32 = f32(u32_val);
    expect(d == 12.0).toBe(true);

    let e: f32 = f32(slot.count);
    expect(e == 7.0).toBe(true);
});

test("function-style arbitrary-width int casts u21/u24/u7", () => {
    let cp1: u21 = u21(0x1F600 as u32);
    expect(u32(cp1)).toBe(0x1F600);

    let cp2: u21 = u21(65);
    expect(u32(cp2)).toBe(65);

    let v24: u24 = u24(0x123456 as u32);
    expect(u32(v24)).toBe(0x123456);

    let v7: u7 = u7(127);
    expect(u8(v7)).toBe(127);
});

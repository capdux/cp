// Source: npm/js-levenshtein@1.1.6 (https://github.com/gustf/js-levenshtein, MIT) | Upstream LOC: 105 -> CP LOC: 111 (105.7%)
const std = @import("std");

fn minStep(d0: usize, d1: usize, d2: usize, bx: usize, ay: usize): usize {
    if (d0 < d1 || d2 < d1) {
        if (d0 > d2) {
            return d2 + 1;
        }
        return d0 + 1;
    }
    if (bx == ay) {
        return d1;
    }
    return d1 + 1;
}

/// Compute the Levenshtein edit distance between two byte strings.
pub fn levenshtein(alloc: std.mem.Allocator, a_in: []const u8, b_in: []const u8): !usize {
    if (std.mem.eql(u8, a_in, b_in)) {
        return 0;
    }

    let a = a_in;
    let b = b_in;
    if (a.len > b.len) {
        const tmp = a;
        a = b;
        b = tmp;
    }

    let la = a.len;
    let lb = b.len;

    while (la > 0 && a[la - 1] == b[lb - 1]) {
        la -= 1;
        lb -= 1;
    }

    let offset: usize = 0;
    while (offset < la && a[offset] == b[offset]) {
        offset += 1;
    }

    la -= offset;
    lb -= offset;

    if (la == 0 || lb < 3) {
        return lb;
    }

    let vector = try unsafe { alloc.alloc(usize, la * 2) };
    defer { unsafe { alloc.free(vector); } }

    for (y of 0..la) {
        vector[y * 2] = y + 1;
        vector[y * 2 + 1] = a[offset + y] as usize;
    }

    const len = vector.len - 1;
    let x: usize = 0;
    let d0: usize = 0;
    let d1: usize = 0;
    let d2: usize = 0;
    let d3: usize = 0;
    let dd: usize = 0;

    while (x + 3 < lb) {
        d0 = x;
        const bx0 = b[offset + d0] as usize;
        d1 = x + 1;
        const bx1 = b[offset + d1] as usize;
        d2 = x + 2;
        const bx2 = b[offset + d2] as usize;
        d3 = x + 3;
        const bx3 = b[offset + d3] as usize;
        x += 4;
        dd = x;

        let y: usize = 0;
        while (y < len) : (y += 2) {
            const dy = vector[y];
            const ay = vector[y + 1];
            d0 = minStep(dy, d0, d1, bx0, ay);
            d1 = minStep(d0, d1, d2, bx1, ay);
            d2 = minStep(d1, d2, d3, bx2, ay);
            dd = minStep(d2, d3, dd, bx3, ay);
            vector[y] = dd;
            d3 = d2;
            d2 = d1;
            d1 = d0;
            d0 = dy;
        }
    }

    while (x < lb) {
        d0 = x;
        const bx0 = b[offset + d0] as usize;
        x += 1;
        dd = x;

        let y: usize = 0;
        while (y < len) : (y += 2) {
            const dy = vector[y];
            dd = minStep(dy, d0, dd, bx0, vector[y + 1]);
            vector[y] = dd;
            d0 = dy;
        }
    }

    return dd;
}

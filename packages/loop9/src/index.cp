// Source: crates.io/loop9@0.1.5 (https://gitlab.com/kornelski/loop9.git, MIT) | Upstream LOC: 118 -> CP LOC: 258 (218.6%)
//
// Tiny helper function to visit every pixel in an image together with its
// 8 neighboring pixels (a 3x3 window). Duplicates pixels on the edges.

const std = @import("std");
import { ImgRef } from "imgref";

export { ImgRef } from "imgref";

/// Previous, current, and next pixel or row.
export class Triple<T> {
    pub prev: T,
    pub curr: T,
    pub next: T,

    /// Construct a new `Triple` from `prev_val`, `curr_val`, and `next_val`.
    pub static fn new(prev_val: T, curr_val: T, next_val: T): Triple<T> {
        return Triple<T> {
            prev: prev_val,
            curr: curr_val,
            next: next_val,
        };
    }

    /// Return the triple elements as a fixed 3-element array (`AsRef<[T]>` / `Deref<Target = [T]>`).
    pub fn asArray(): [3]T {
        return [_.prev, _.curr, _.next];
    }

    /// Add the next item and shift others (`prev` is dropped, `prev = curr`, `curr = next`).
    /// If `next_opt` is `null`, it duplicates the last element (`_.next`) instead.
    pub fn advance(next_opt: T?): Triple<T> {
        let shifted_next: T = _.next;
        if (next_opt != null) {
            shifted_next = next_opt.?;
        }
        return Triple<T> {
            prev: _.curr,
            curr: _.next,
            next: shifted_next,
        };
    }

    /// Element-wise equality comparison (`PartialEq` / `Eq`).
    pub fn eql(other: Triple<T>): bool {
        return _.prev == other.prev && _.curr == other.curr && _.next == other.next;
    }
}

/// Saturating subtraction for `usize` (`a.saturating_sub(b)`).
fn saturatingSub(a: usize, b: usize): usize {
    if (a >= b) {
        return a - b;
    }
    return 0;
}

/// Minimum of two `usize` values.
fn minUsize(a: usize, b: usize): usize {
    if (a < b) {
        return a;
    }
    return b;
}

/// Safe slice sub-range getter (`data.get(start..end)`).
fn getRowSlice(comptime Pixel: type, data: []const Pixel, start: usize, end: usize): ([]const Pixel)? {
    if (start > end || end > data.len) {
        return null;
    }
    return data[start..end];
}

/// Loop over 9 neighboring pixels in the entire image described by `ImgRef<Pixel>`.
///
/// The callback signature is: `(x, y, previous_row, current_row, next_row)`.
/// This function will never panic if your callback doesn't panic.
export fn loop9Img(
    comptime Pixel: type,
    img: ImgRef<Pixel>,
    cb: fn(usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    loop9(Pixel, img, 0, 0, img.width(), img.height(), cb);
}

/// Loop over 9 neighboring pixels in the `left/top/width/height` fragment of the image
/// described by `ImgRef<Pixel>`.
///
/// The callback signature is: `(x, y, previous_row, current_row, next_row)`.
/// Pixels on the edges (or out-of-bounds fragments) duplicate the nearest edge pixel.
/// This function will never panic if your callback doesn't panic.
export fn loop9(
    comptime Pixel: type,
    img: ImgRef<Pixel>,
    left: usize,
    top: usize,
    width: usize,
    height: usize,
    cb: fn(usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    const max_width = img.width();
    const max_height = img.height();
    const stride = img.stride();
    if (stride == 0 || max_height == 0 || max_width == 0) {
        return;
    }
    const data = img.buf();
    const t0 = minUsize(top, max_height - 1) * stride;
    const start_row_opt = getRowSlice(Pixel, data, t0, t0 + max_width);
    if (start_row_opt == null) {
        return;
    }
    const start_row = start_row_opt.?;
    if (start_row.len == 0) {
        return;
    }
    let row = Triple<[]const Pixel>.new(start_row, start_row, start_row);

    let y: usize = top;
    const y_end = top + height;
    while (y < y_end) {
        const next_t = (y + 1) * stride;
        const next_row = getRowSlice(Pixel, data, next_t, next_t + max_width);
        row = row.advance(next_row);
        if (row.prev.len == 0 || row.curr.len == 0 || row.next.len == 0) {
            return;
        }
        let tp: Pixel = row.prev[0];
        let tn: Pixel = row.prev[minUsize(left, row.prev.len - 1)];
        let tc: Pixel = row.prev[minUsize(saturatingSub(left, 1), row.prev.len - 1)];

        let mp: Pixel = row.curr[0];
        let mn: Pixel = row.curr[minUsize(left, row.curr.len - 1)];
        let mc: Pixel = row.curr[minUsize(saturatingSub(left, 1), row.curr.len - 1)];

        let bp: Pixel = row.next[0];
        let bn: Pixel = row.next[minUsize(left, row.next.len - 1)];
        let bc: Pixel = row.next[minUsize(saturatingSub(left, 1), row.next.len - 1)];

        let x: usize = left;
        const x_end = left + width;
        while (x < x_end) {
            tp = tc;
            tc = tn;
            tn = if (x + 1 < row.prev.len) row.prev[x + 1] else tc;

            mp = mc;
            mc = mn;
            mn = if (x + 1 < row.curr.len) row.curr[x + 1] else mc;

            bp = bc;
            bc = bn;
            bn = if (x + 1 < row.next.len) row.next[x + 1] else bc;

            cb(
                x - left,
                y - top,
                Triple<Pixel>.new(tp, tc, tn),
                Triple<Pixel>.new(mp, mc, mn),
                Triple<Pixel>.new(bp, bc, bn),
            );
            x += 1;
        }
        y += 1;
    }
}

/// Context-carrying variant of `loop9Img` for stateful callbacks (Rust `FnMut` equivalent).
export fn loop9ImgCtx(
    comptime Pixel: type,
    comptime Ctx: type,
    img: ImgRef<Pixel>,
    ctx: *Ctx,
    cb: fn(*Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    loop9Ctx(Pixel, Ctx, img, 0, 0, img.width(), img.height(), ctx, cb);
}

/// Context-carrying variant of `loop9` for stateful callbacks (Rust `FnMut` equivalent).
export fn loop9Ctx(
    comptime Pixel: type,
    comptime Ctx: type,
    img: ImgRef<Pixel>,
    left: usize,
    top: usize,
    width: usize,
    height: usize,
    ctx: *Ctx,
    cb: fn(*Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    const max_width = img.width();
    const max_height = img.height();
    const stride = img.stride();
    if (stride == 0 || max_height == 0 || max_width == 0) {
        return;
    }
    const data = img.buf();
    const t0 = minUsize(top, max_height - 1) * stride;
    const start_row_opt = getRowSlice(Pixel, data, t0, t0 + max_width);
    if (start_row_opt == null) {
        return;
    }
    const start_row = start_row_opt.?;
    if (start_row.len == 0) {
        return;
    }
    let row = Triple<[]const Pixel>.new(start_row, start_row, start_row);

    let y: usize = top;
    const y_end = top + height;
    while (y < y_end) {
        const next_t = (y + 1) * stride;
        const next_row = getRowSlice(Pixel, data, next_t, next_t + max_width);
        row = row.advance(next_row);
        if (row.prev.len == 0 || row.curr.len == 0 || row.next.len == 0) {
            return;
        }
        let tp: Pixel = row.prev[0];
        let tn: Pixel = row.prev[minUsize(left, row.prev.len - 1)];
        let tc: Pixel = row.prev[minUsize(saturatingSub(left, 1), row.prev.len - 1)];

        let mp: Pixel = row.curr[0];
        let mn: Pixel = row.curr[minUsize(left, row.curr.len - 1)];
        let mc: Pixel = row.curr[minUsize(saturatingSub(left, 1), row.curr.len - 1)];

        let bp: Pixel = row.next[0];
        let bn: Pixel = row.next[minUsize(left, row.next.len - 1)];
        let bc: Pixel = row.next[minUsize(saturatingSub(left, 1), row.next.len - 1)];

        let x: usize = left;
        const x_end = left + width;
        while (x < x_end) {
            tp = tc;
            tc = tn;
            tn = if (x + 1 < row.prev.len) row.prev[x + 1] else tc;

            mp = mc;
            mc = mn;
            mn = if (x + 1 < row.curr.len) row.curr[x + 1] else mc;

            bp = bc;
            bc = bn;
            bn = if (x + 1 < row.next.len) row.next[x + 1] else bc;

            cb(
                ctx,
                x - left,
                y - top,
                Triple<Pixel>.new(tp, tc, tn),
                Triple<Pixel>.new(mp, mc, mn),
                Triple<Pixel>.new(bp, bc, bn),
            );
            x += 1;
        }
        y += 1;
    }
}

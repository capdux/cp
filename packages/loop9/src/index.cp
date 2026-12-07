// Source: crates.io/loop9@0.1.5 (https://gitlab.com/kornelski/loop9.git, MIT) | Upstream LOC: 118 -> CP LOC: 125 (105.9%)
import { ImgRef } from "imgref";
export { ImgRef } from "imgref";

export class Triple<T> {
    pub prev: T,
    pub curr: T,
    pub next: T,

    pub static fn new(prev_val: T, curr_val: T, next_val: T): Triple<T> {
        return Triple<T>{ prev: prev_val, curr: curr_val, next: next_val };
    }

    pub fn asArray(): [3]T {
        return [_.prev, _.curr, _.next];
    }

    pub fn advance(next_opt: T?): Triple<T> {
        return Triple<T>{ prev: _.curr, curr: _.next, next: next_opt ?? _.next };
    }

    pub fn eql(other: Triple<T>): bool {
        return _.prev == other.prev && _.curr == other.curr && _.next == other.next;
    }
}

class NoCtx<Pixel> {
    pub cb: fn(usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),

    pub static fn call(
        ctx: *NoCtx<Pixel>,
        x: usize,
        y: usize,
        top: Triple<Pixel>,
        mid: Triple<Pixel>,
        bot: Triple<Pixel>,
    ) {
        ctx.cb(x, y, top, mid, bot);
    }
}

fn getRow(comptime Pixel: type, data: []const Pixel, start: usize, end: usize): ([]const Pixel)? {
    if (start > end || end > data.len) return null;
    return data[start..end];
}

export fn loop9Img(
    comptime Pixel: type,
    img: ImgRef<Pixel>,
    cb: fn(usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    loop9(Pixel, img, 0, 0, img.width(), img.height(), cb);
}

export fn loop9(
    comptime Pixel: type,
    img: ImgRef<Pixel>,
    left: usize,
    top: usize,
    width: usize,
    height: usize,
    cb: fn(usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    let ctx = NoCtx<Pixel>{ cb: cb };
    loop9Ctx(Pixel, @TypeOf(ctx), img, left, top, width, height, &ctx, NoCtx<Pixel>.call);
}

export fn loop9ImgCtx(
    comptime Pixel: type,
    comptime Ctx: type,
    img: ImgRef<Pixel>,
    ctx: *Ctx,
    cb: fn(*Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>),
) {
    loop9Ctx(Pixel, Ctx, img, 0, 0, img.width(), img.height(), ctx, cb);
}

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
    if (stride == 0 || max_height == 0 || max_width == 0) return;
    const data = img.buf();
    const t0 = @min(top, max_height - 1) * stride;
    const start_row = getRow(Pixel, data, t0, t0 + max_width) ?? return;
    if (start_row.len == 0) return;
    let row = Triple<[]const Pixel>.new(start_row, start_row, start_row);

    let y: usize = top;
    while (y < top + height) {
        const next_t = (y + 1) * stride;
        row = row.advance(getRow(Pixel, data, next_t, next_t + max_width));
        if (row.prev.len == 0 || row.curr.len == 0 || row.next.len == 0) return;
        const left_m1 = if (left > 0) left - 1 else 0;
        let tp = row.prev[0];
        let tn = row.prev[@min(left, row.prev.len - 1)];
        let tc = row.prev[@min(left_m1, row.prev.len - 1)];
        let mp = row.curr[0];
        let mn = row.curr[@min(left, row.curr.len - 1)];
        let mc = row.curr[@min(left_m1, row.curr.len - 1)];
        let bp = row.next[0];
        let bn = row.next[@min(left, row.next.len - 1)];
        let bc = row.next[@min(left_m1, row.next.len - 1)];

        let x: usize = left;
        while (x < left + width) {
            tp = tc; tc = tn; tn = if (x + 1 < row.prev.len) row.prev[x + 1] else tc;
            mp = mc; mc = mn; mn = if (x + 1 < row.curr.len) row.curr[x + 1] else mc;
            bp = bc; bc = bn; bn = if (x + 1 < row.next.len) row.next[x + 1] else bc;
            cb(ctx, x - left, y - top, Triple<Pixel>.new(tp, tc, tn), Triple<Pixel>.new(mp, mc, mn), Triple<Pixel>.new(bp, bc, bn));
            x += 1;
        }
        y += 1;
    }
}

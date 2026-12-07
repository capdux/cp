// Type definitions for CP

import { ImgRef } from "imgref";
export class Triple {
    prev: T,
    curr: T,
    next: T,
    fn new(prev_val: T, curr_val: T, next_val: T): Triple<T>;
    fn asArray(): [3]T;
    fn advance(next_opt: T?): Triple<T>;
    fn eql(other: Triple<T>): bool;
}

export fn saturatingSub(a: usize, b: usize): usize;
export fn minUsize(a: usize, b: usize): usize;
export fn getRowSlice(comptime Pixel: type, data: &[]Pixel, start: usize, end: usize): (&[]Pixel)?;
export fn loop9Img(comptime Pixel: type, img: ImgRef<Pixel>, cb: (usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);
export fn loop9(comptime Pixel: type, img: ImgRef<Pixel>, left: usize, top: usize, width: usize, height: usize, cb: (usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);
export fn loop9ImgCtx(comptime Pixel: type, comptime Ctx: type, img: ImgRef<Pixel>, ctx: &mut Ctx, cb: (&mut Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);
export fn loop9Ctx(comptime Pixel: type, comptime Ctx: type, img: ImgRef<Pixel>, left: usize, top: usize, width: usize, height: usize, ctx: &mut Ctx, cb: (&mut Ctx, usize, usize, Triple<Pixel>, Triple<Pixel>, Triple<Pixel>) => void);

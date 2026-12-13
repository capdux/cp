// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class SizeHint {
    lower: usize,
    upper: usize?,
    fn exact(n: usize): SizeHint;
    fn unbounded(lower: usize): SizeHint;
    fn new(lower: usize, upper: usize?): SizeHint;
    fn add(other: SizeHint): SizeHint;
    fn clampMax(limit: usize): SizeHint;
    fn saturatingSub(n: usize): SizeHint;
    fn eql(other: SizeHint): bool;
}

export fn StreamingOps(comptime Iter: type, comptime Item: type): type;
export enum WindowPosition {
    Init,
    Front,
    Back
}

export fn WindowsMut(comptime T: type): type;
export fn windowsMut(comptime T: type, slice: []T, size: usize): WindowsMut(T);
export fn Windows(comptime T: type): type;
export fn windows(comptime T: type, slice: &[]T, size: usize): Windows(T);
export fn Convert(comptime T: type): type;
export fn convert(comptime T: type, slice: &[]T): Convert(T);
export fn ConvertRef(comptime T: type): type;
export fn convertRef(comptime T: type, slice: &[]T): ConvertRef(T);
export fn ConvertMut(comptime T: type): type;
export fn convertMut(comptime T: type, slice: []T): ConvertMut(T);
export fn Empty(comptime T: type): type;
export fn empty(comptime T: type): Empty(T);
export fn FromFn(comptime T: type, comptime F: type): type;
export fn fromFn(comptime T: type, comptime F: type, gen_fn: F): FromFn(T, F);
export fn Once(comptime T: type): type;
export fn once(comptime T: type, item: T): Once(T);
export fn OnceWith(comptime T: type, comptime F: type): type;
export fn onceWith(comptime T: type, comptime F: type, gen_fn: F): OnceWith(T, F);
export fn Repeat(comptime T: type): type;
export fn repeat(comptime T: type, item: T): Repeat(T);
export fn RepeatWith(comptime T: type, comptime F: type): type;
export fn repeatWith(comptime T: type, comptime F: type, gen_fn: F): RepeatWith(T, F);
export fn Successors(comptime T: type, comptime F: type): type;
export fn successors(comptime T: type, comptime F: type, first_item: T?, succ_fn: F): Successors(T, F);
export enum ChainState {
    Init,
    First,
    Second,
    Done
}

export fn Chain(comptime A: type, comptime B: type, comptime Item: type): type;
export fn chain(comptime A: type, comptime B: type, comptime Item: type, a: A, b: B): Chain(A, B, Item);
export fn Cloned(comptime I: type, comptime Item: type): type;
export fn cloned(comptime I: type, comptime Item: type, inner: I): Cloned(I, Item);
export fn Copied(comptime I: type, comptime Item: type): type;
export fn copied(comptime I: type, comptime Item: type, inner: I): Copied(I, Item);
export fn Owned(comptime I: type, comptime OwnedItem: type): type;
export fn owned(comptime I: type, comptime OwnedItem: type, inner: I): Owned(I, OwnedItem);
export fn Filter(comptime I: type, comptime Item: type, comptime F: type): type;
export fn filter(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): Filter(I, Item, F);
export fn FilterMap(comptime I: type, comptime B: type, comptime F: type): type;
export fn filterMap(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): FilterMap(I, B, F);
export fn FilterMapDeref(comptime I: type, comptime B: type, comptime F: type): type;
export fn filterMapDeref(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): FilterMapDeref(I, B, F);
export fn Fuse(comptime I: type, comptime Item: type): type;
export fn fuse(comptime I: type, comptime Item: type, inner: I): Fuse(I, Item);
export fn Inspect(comptime I: type, comptime Item: type, comptime F: type): type;
export fn inspect(comptime I: type, comptime Item: type, comptime F: type, inner: I, func: F): Inspect(I, Item, F);
export fn Map(comptime I: type, comptime B: type, comptime F: type): type;
export fn map(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): Map(I, B, F);
export fn MapDeref(comptime I: type, comptime B: type, comptime F: type): type;
export fn mapDeref(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapDeref(I, B, F);
export fn MapDerefMut(comptime I: type, comptime B: type, comptime F: type): type;
export fn mapDerefMut(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapDerefMut(I, B, F);
export fn MapRef(comptime I: type, comptime B: type, comptime F: type): type;
export fn mapRef(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapRef(I, B, F);
export fn FlatMap(comptime I: type, comptime J: type, comptime Item: type, comptime F: type): type;
export fn flatMap(comptime I: type, comptime J: type, comptime Item: type, comptime F: type, inner: I, func: F): FlatMap(I, J, Item, F);
export fn Flatten(comptime I: type, comptime J: type, comptime Item: type): type;
export fn flatten(comptime I: type, comptime J: type, comptime Item: type, inner: I): Flatten(I, J, Item);
export fn Skip(comptime I: type, comptime Item: type): type;
export fn skip(comptime I: type, comptime Item: type, inner: I, n: usize): Skip(I, Item);
export fn SkipWhile(comptime I: type, comptime Item: type, comptime F: type): type;
export fn skipWhile(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): SkipWhile(I, Item, F);
export fn Take(comptime I: type, comptime Item: type): type;
export fn take(comptime I: type, comptime Item: type, inner: I, n: usize): Take(I, Item);
export fn TakeWhile(comptime I: type, comptime Item: type, comptime F: type): type;
export fn takeWhile(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): TakeWhile(I, Item, F);
export fn Rev(comptime I: type, comptime Item: type): type;
export fn rev(comptime I: type, comptime Item: type, inner: I): Rev(I, Item);

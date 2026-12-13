// Type definitions for CP

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class RowsIter {
    data: &[]T,
    row_width: usize,
    row_stride: usize,
    front_row: usize,
    back_row: usize,
    fn init(valid_data: &[]T, w: usize, h: usize, s: usize): RowsIter<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): (&[]T)?;
    fn nextBack(_: auto): (&[]T)?;
    fn nth(_: auto, n: usize): (&[]T)?;
    fn nthBack(_: auto, n: usize): (&[]T)?;
    fn count(_: auto): usize;
}

export class RowsIterMut {
    data: []T,
    row_width: usize,
    row_stride: usize,
    front_row: usize,
    back_row: usize,
    fn init(valid_data: []T, w: usize, h: usize, s: usize): RowsIterMut<T>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn next(_: auto): ([]T)?;
    fn nextBack(_: auto): ([]T)?;
    fn nth(_: auto, n: usize): ([]T)?;
    fn nthBack(_: auto, n: usize): ([]T)?;
    fn count(_: auto): usize;
}

export class RowsPaddedIter {
    data: &[]T,
    chunk_stride: usize,
    pos: usize,
    fn init(buf_data: &[]T, s: usize): RowsPaddedIter<T>;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn next(_: auto): (&[]T)?;
    fn count(_: auto): usize;
}

export class RowsPaddedIterMut {
    data: []T,
    chunk_stride: usize,
    pos: usize,
    fn init(buf_data: []T, s: usize): RowsPaddedIterMut<T>;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn next(_: auto): ([]T)?;
    fn count(_: auto): usize;
}

export class PixelsRefIter {
    data: &[]T,
    current: usize,
    current_line_end: usize,
    rows_left: usize,
    row_width: usize,
    pad: usize,
    fn init(valid_data: &[]T, w: usize, h: usize, s: usize): PixelsRefIter<T>;
    fn next(_: auto): (&T)?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn count(_: auto): usize;
}

export class PixelsIter {
    inner: PixelsRefIter<T>,
    fn init(valid_data: &[]T, w: usize, h: usize, s: usize): PixelsIter<T>;
    fn next(_: auto): T?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn count(_: auto): usize;
}

export class PixelsIterMut {
    data: []T,
    current: usize,
    current_line_end: usize,
    rows_left: usize,
    row_width: usize,
    pad: usize,
    fn init(valid_data: []T, w: usize, h: usize, s: usize): PixelsIterMut<T>;
    fn next(_: auto): (&mut T)?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
    fn count(_: auto): usize;
}

export class SubImageBounds {
    start: usize,
    end: usize,
    stride: usize,
}

export fn imgrefInvalidSize(w: u32, h: u32, s: usize, min_size: usize, buf_len: usize): noreturn;
export fn computeValidMinLen(w: usize, h: usize, s: usize, buf_len: usize): usize;
export fn computeSubImageBounds(left: usize, top: usize, w: usize, h: usize, s: usize, buf_len: usize): SubImageBounds;
export class CowBuf {
    borrowed: &[]T,
    owned: std.ArrayList(T),
    allocator: std.mem.Allocator?,
    is_owned: bool,
    fn fromBorrowed(slice: &[]T): CowBuf<T>;
    fn fromOwned(allocator: std.mem.Allocator, list: std.ArrayList(T)): CowBuf<T>;
    fn deinit(_: auto);
    fn asSlice(): &[]T;
    fn len(): usize;
    fn intoOwned(_: auto, alloc: std.mem.Allocator): std.ArrayList(T);
}

export class ContiguousBuf {
    buf: CowBuf<T>,
    img_width: usize,
    img_height: usize,
    fn deinit(_: auto);
    fn asSlice(): &[]T;
}

export class OwnedContiguousBuf {
    buf: std.ArrayList(T),
    allocator: std.mem.Allocator,
    img_width: usize,
    img_height: usize,
    fn deinit(_: auto);
    fn asSlice(): &[]T;
}

export class Img {
    inner_buf: Container,
    inner_stride: usize,
    inner_width: u32,
    inner_height: u32,
    fn newStride(storage: Container, w: usize, h: usize, s: usize): Img<Container>;
    fn new(storage: Container, w: usize, h: usize): Img<Container>;
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn buf(_: auto): &Container;
    fn bufMut(_: auto): &mut Container;
    fn intoBuf(): Container;
    fn validMinLen(buf_len: usize): usize;
}

export class ImgRef {
    inner_buf: &[]T,
    inner_stride: usize,
    inner_width: u32,
    inner_height: u32,
    fn newStride(slice: &[]T, w: usize, h: usize, s: usize): ImgRef<T>;
    fn new(slice: &[]T, w: usize, h: usize): ImgRef<T>;
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn widthPadded(): usize;
    fn heightPadded(): usize;
    fn buf(): &[]T;
    fn intoBuf(): &[]T;
    fn asRef(): ImgRef<T>;
    fn validBuf(): &[]T;
    fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T>;
    fn rows(): RowsIter<T>;
    fn rowsPadded(): RowsPaddedIter<T>;
    fn pixels(): PixelsIter<T>;
    fn pixelsRef(): PixelsRefIter<T>;
    fn getPixel(x: usize, y: usize): T;
    fn getPixelU32(x: u32, y: u32): T;
    fn row(row_idx: usize): &[]T;
    fn toContiguousBuf(allocator: std.mem.Allocator): ContiguousBuf<T>;
    fn newBuf(replacement_buf: &[]T): ImgRef<T>;
    fn toOwned(allocator: std.mem.Allocator): ImgVec<T>;
    fn toCow(): ImgCow<T>;
}

export class ImgRefMut {
    inner_buf: []T,
    inner_stride: usize,
    inner_width: u32,
    inner_height: u32,
    fn newStride(slice: []T, w: usize, h: usize, s: usize): ImgRefMut<T>;
    fn new(slice: []T, w: usize, h: usize): ImgRefMut<T>;
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn widthPadded(): usize;
    fn heightPadded(): usize;
    fn buf(): &[]T;
    fn bufMut(_: auto): []T;
    fn intoBuf(): []T;
    fn asRef(): ImgRef<T>;
    fn asMut(_: auto): ImgRefMut<T>;
    fn validBufMut(_: auto): []T;
    fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T>;
    fn subImageMut(_: auto, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T>;
    fn intoSubImageMut(_: auto, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T>;
    fn rows(): RowsIter<T>;
    fn rowsMut(_: auto): RowsIterMut<T>;
    fn rowsPadded(): RowsPaddedIter<T>;
    fn rowsPaddedMut(_: auto): RowsPaddedIterMut<T>;
    fn pixels(): PixelsIter<T>;
    fn pixelsRef(): PixelsRefIter<T>;
    fn pixelsMut(_: auto): PixelsIterMut<T>;
    fn getPixel(x: usize, y: usize): T;
    fn getPixelU32(x: u32, y: u32): T;
    fn getPixelMut(_: auto, x: usize, y: usize): &mut T;
    fn setPixel(_: auto, x: usize, y: usize, px: T);
    fn setPixelU32(_: auto, x: u32, y: u32, px: T);
    fn row(row_idx: usize): &[]T;
    fn rowMut(_: auto, row_idx: usize): []T;
    fn newBuf(replacement_buf: []T): ImgRefMut<T>;
}

export class ImgVec {
    inner_buf: std.ArrayList(T),
    allocator: std.mem.Allocator,
    inner_stride: usize,
    inner_width: u32,
    inner_height: u32,
    fn newStride(allocator: std.mem.Allocator, list: std.ArrayList(T), w: usize, h: usize, s: usize): ImgVec<T>;
    fn new(allocator: std.mem.Allocator, list: std.ArrayList(T), w: usize, h: usize): ImgVec<T>;
    fn fromSliceStride(allocator: std.mem.Allocator, slice: &[]T, w: usize, h: usize, s: usize): ImgVec<T>;
    fn fromSlice(allocator: std.mem.Allocator, slice: &[]T, w: usize, h: usize): ImgVec<T>;
    fn filledStride(allocator: std.mem.Allocator, fill_val: T, w: usize, h: usize, s: usize): ImgVec<T>;
    fn filled(allocator: std.mem.Allocator, fill_val: T, w: usize, h: usize): ImgVec<T>;
    fn deinit(_: auto);
    fn clone(): ImgVec<T>;
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn widthPadded(): usize;
    fn heightPadded(): usize;
    fn buf(): &[]T;
    fn bufMut(_: auto): []T;
    fn intoBuf(_: auto): std.ArrayList(T);
    fn asRef(): ImgRef<T>;
    fn asMut(_: auto): ImgRefMut<T>;
    fn subImage(left: usize, top: usize, w: usize, h: usize): ImgRef<T>;
    fn subImageMut(_: auto, left: usize, top: usize, w: usize, h: usize): ImgRefMut<T>;
    fn rows(): RowsIter<T>;
    fn rowsMut(_: auto): RowsIterMut<T>;
    fn rowsPadded(): RowsPaddedIter<T>;
    fn rowsPaddedMut(_: auto): RowsPaddedIterMut<T>;
    fn pixels(): PixelsIter<T>;
    fn pixelsRef(): PixelsRefIter<T>;
    fn pixelsMut(_: auto): PixelsIterMut<T>;
    fn getPixel(x: usize, y: usize): T;
    fn getPixelU32(x: u32, y: u32): T;
    fn setPixel(_: auto, x: usize, y: usize, px: T);
    fn setPixelU32(_: auto, x: u32, y: u32, px: T);
    fn row(row_idx: usize): &[]T;
    fn rowMut(_: auto, row_idx: usize): []T;
    fn asContiguousBuf(_: auto): &[]T;
    fn intoContiguousBuf(_: auto): OwnedContiguousBuf<T>;
    fn newBuf(replacement: std.ArrayList(T)): ImgVec<T>;
    fn intoCow(_: auto): ImgCow<T>;
}

export class ImgCow {
    inner_buf: CowBuf<T>,
    inner_stride: usize,
    inner_width: u32,
    inner_height: u32,
    fn fromRef(img: ImgRef<T>): ImgCow<T>;
    fn deinit(_: auto);
    fn width(): usize;
    fn height(): usize;
    fn stride(): usize;
    fn asRef(): ImgRef<T>;
    fn intoOwned(_: auto, allocator: std.mem.Allocator): ImgVec<T>;
}

export fn indexFail(row_idx: usize): noreturn;
export fn indexPixel(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T;
export fn indexPixelU32(comptime T: type, img: ImgRef<T>, x: u32, y: u32): T;
export fn indexPixelMut(comptime T: type, img: &mut ImgRefMut<T>, x: usize, y: usize): &mut T;
export fn indexPixelU32Mut(comptime T: type, img: &mut ImgRefMut<T>, x: u32, y: u32): &mut T;
export fn indexRow(comptime T: type, img: ImgRef<T>, row_idx: usize): &[]T;
export fn indexRowMut(comptime T: type, img: &mut ImgRefMut<T>, row_idx: usize): []T;
export fn getPixelChecked(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T?;
export fn getRowChecked(comptime T: type, img: ImgRef<T>, row_idx: usize): (&[]T)?;
export fn imgRefEql(comptime T: type, a: ImgRef<T>, b: ImgRef<T>): bool;
export fn imgRefMutEql(comptime T: type, a: ImgRefMut<T>, b: ImgRefMut<T>): bool;
export fn imgVecEql(comptime T: type, a: ImgVec<T>, b: ImgVec<T>): bool;
export fn imgVecEqlRef(comptime T: type, a: ImgVec<T>, b: ImgRef<T>): bool;
export fn imgRefEqlVec(comptime T: type, a: ImgRef<T>, b: ImgVec<T>): bool;
export fn imgRefMutEqlRef(comptime T: type, a: ImgRefMut<T>, b: ImgRef<T>): bool;
export fn imgRefEqlMut(comptime T: type, a: ImgRef<T>, b: ImgRefMut<T>): bool;
export class ImgHasher {
    state: u64,
    fn new(): ImgHasher;
    fn write(_: auto, bytes: &[]u8);
    fn writeU32(_: auto, val: u32);
    fn finish(): u64;
}

export fn imgRefHash(comptime T: type, img: ImgRef<T>): u64;
export fn imgRefMutHash(comptime T: type, img: ImgRefMut<T>): u64;
export fn imgVecHash(comptime T: type, img: ImgVec<T>): u64;

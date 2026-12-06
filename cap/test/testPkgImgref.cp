// cap/test/testPkgImgref.cp — Comprehensive tests for imgref package
import { test, expect } from "cap:test";
import {
    Img,
    ImgRef,
    ImgRefMut,
    ImgVec,
    ImgCow,
    RowsIter,
    RowsIterMut,
    PixelsIter,
    PixelsRefIter,
    PixelsIterMut,
    indexPixel,
    indexPixelU32,
    indexRow,
    getPixelChecked,
    getRowChecked,
    imgRefEql,
    imgVecEql,
    imgVecEqlRef,
    imgRefEqlVec,
    imgRefHash,
    imgVecHash,
    imgRefMutHash,
} from "imgref";

test("imgref: ImgRef and ImgVec basic dimensions, stride, and indexing", () => {
    const data: [9]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9];
    const img = ImgRef<u8>.newStride(&data, 3, 2, 4);
    expect(img.width() == 3).toBe(true);
    expect(img.height() == 2).toBe(true);
    expect(img.stride() == 4).toBe(true);
    expect(img.widthPadded() == 4).toBe(true);
    expect(img.getPixel(0, 0) == 1).toBe(true);
    expect(img.getPixel(2, 0) == 3).toBe(true);
    expect(img.getPixel(0, 1) == 5).toBe(true);
    expect(img.getPixel(2, 1) == 7).toBe(true);
    expect(img.getPixelU32(1, 1) == 6).toBe(true);
    expect(indexPixel(u8, img, 1, 0) == 2).toBe(true);
    expect(indexPixelU32(u8, img, 2, 1) == 7).toBe(true);

    const r0 = img.row(0);
    expect(r0.len == 3).toBe(true);
    expect(r0[0] == 1 && r0[1] == 2 && r0[2] == 3).toBe(true);
    const r1 = indexRow(u8, img, 1);
    expect(r1.len == 3).toBe(true);
    expect(r1[0] == 5 && r1[1] == 6 && r1[2] == 7).toBe(true);

    expect(getPixelChecked(u8, img, 3, 0) == null).toBe(true);
    expect(getRowChecked(u8, img, 2) == null).toBe(true);
});

test("imgref: subImage, RowsIter (forward/backward/nth), and PixelsIter", () => {
    const data: [9]i32 = [1, 2, 3, 4, 5, 6, 7, 8, 9];
    const img = ImgRef<i32>.newStride(&data, 3, 2, 4);

    let px_it = img.pixels();
    expect(px_it.len() == 6).toBe(true);
    let sum: i32 = 0;
    while (px := px_it.next()) {
        sum += px;
    }
    expect(sum == 24).toBe(true);
    expect(px_it.len() == 0).toBe(true);

    // Sub-image hitting end of buffer with stride
    const sub = img.subImage(1, 1, 2, 1);
    expect(sub.width() == 2).toBe(true);
    expect(sub.height() == 1).toBe(true);
    expect(sub.stride() == 4).toBe(true);
    expect(sub.buf()[0] == 6).toBe(true);

    let r_it = img.rows();
    expect(r_it.len() == 2).toBe(true);
    const back = r_it.nextBack().?;
    expect(back[0] == 5 && back[2] == 7).toBe(true);
    const front = r_it.next().?;
    expect(front[0] == 1 && front[2] == 3).toBe(true);
    expect(r_it.next() == null).toBe(true);
});

test("imgref: ImgVec mutable operations, subImageMut, and intoContiguousBuf", () => {
    const alloc = std.testing.allocator;
    const raw: [9]u8 = [1, 2, 99, 3, 4, 99, 5, 6, 99];
    let img = ImgVec<u8>.fromSliceStride(alloc, &raw, 2, 3, 3);
    defer img.deinit();

    // Mutate via subImageMut
    let sub = img.subImageMut(0, 1, 2, 1);
    let row0 = sub.rowMut(0);
    row0[0] = 30;
    row0[1] = 40;
    expect(img.getPixel(0, 1) == 30).toBe(true);
    expect(img.getPixel(1, 1) == 40).toBe(true);

    // Compact into contiguous buffer
    let contig = img.intoContiguousBuf();
    defer contig.deinit();
    expect(contig.img_width == 2).toBe(true);
    expect(contig.img_height == 3).toBe(true);
    const s = contig.asSlice();
    expect(s.len == 6).toBe(true);
    expect(s[0] == 1 && s[1] == 2 && s[2] == 30 && s[3] == 40 && s[4] == 5 && s[5] == 6).toBe(true);
});

test("imgref: stride-independent equality, hashing, and ImgCow", () => {
    const alloc = std.testing.allocator;
    const d1: [4]u8 = [0, 1, 2, 3];
    const d2: [6]u8 = [0, 1, 255, 2, 3, 255];
    const d3: [5]u8 = [0, 1, 255, 2, 3];

    let v1 = ImgVec<u8>.fromSlice(alloc, &d1, 2, 2);
    defer v1.deinit();
    let v2 = ImgVec<u8>.fromSliceStride(alloc, &d2, 2, 2, 3);
    defer v2.deinit();
    let v3 = ImgVec<u8>.fromSliceStride(alloc, &d3, 2, 2, 3);
    defer v3.deinit();

    expect(imgVecEql(u8, v1, v2)).toBe(true);
    expect(imgVecEql(u8, v2, v3)).toBe(true);
    const ref1 = v1.asRef();
    const ref3 = v3.asRef();
    expect(imgRefEql(u8, ref1, ref3)).toBe(true);
    expect(imgVecHash(u8, v1) == imgVecHash(u8, v2)).toBe(true);
    expect(imgRefHash(u8, ref1) == imgRefMutHash(u8, v3.asMut())).toBe(true);

    // ImgCow borrowed -> owned
    let cow = v2.asRef().toCow();
    let owned = cow.intoOwned(alloc);
    defer owned.deinit();
    expect(owned.stride() == 2).toBe(true);
    expect(imgVecEql(u8, v1, owned)).toBe(true);
});

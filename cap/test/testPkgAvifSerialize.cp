// cap/test/testPkgAvifSerialize.cp — Tests for avif-serialize package
import { test, expect } from "cap:test";
import { CpVec } from "cap:collections";
import {
    Aviffy,
    AvifErrorKind,
    ColorPrimaries,
    TransferCharacteristics,
    MatrixCoefficients,
    ChromaticityPoint,
    serialize,
    serializeToVec,
    looksLikeHeifExifItem,
    looksLikeTiffHeader,
} from "avif-serialize";

const std = @import("std");

fn containsSubslice(haystack: []const u8, needle: []const u8) -> bool {
    if (needle.len == 0) { return true; }
    if (needle.len > haystack.len) { return false; }
    let mut_i: usize = 0;
    while (mut_i + needle.len <= haystack.len) {
        if (std.mem.eql(u8, haystack[mut_i..(mut_i + needle.len)], needle)) {
            return true;
        }
        mut_i += 1;
    }
    return false;
}

test("avif-serialize: basic AVIF container with ftyp, meta, mdat", () => {
    const color = "av12356abc";
    let res = serializeToVec(color, null, 10, 20, 8);
    expect(res.ok).toBe(true);
    defer res.data.deinit();

    const bytes = res.data.asSlice();
    expect(bytes.len > 64).toBe(true);
    // Box 0: ftyp with major brand "avif"
    expect(std.mem.eql(u8, bytes[4..8], "ftyp")).toBe(true);
    expect(std.mem.eql(u8, bytes[8..12], "avif")).toBe(true);
    expect(containsSubslice(bytes, "meta")).toBe(true);
    expect(containsSubslice(bytes, "mdat")).toBe(true);
    expect(containsSubslice(bytes, color)).toBe(true);
});

test("avif-serialize: alpha, premultiplied, HDR clli/mdcv, and colr boxes", () => {
    let av = Aviffy.new();
    defer av.deinit();
    * = av.setColorPrimaries(ColorPrimaries.Bt2020);
    * = av.setTransferCharacteristics(TransferCharacteristics.Smpte2084);
    * = av.setMatrixCoefficients(MatrixCoefficients.Bt2020Ncl);
    * = av.setContentLightLevel(4000, 1000);
    let primaries: [3]ChromaticityPoint = [
        ChromaticityPoint.new(8500, 39850),
        ChromaticityPoint.new(6550, 2300),
        ChromaticityPoint.new(35400, 14600),
    ];
    * = av.setMasteringDisplay(primaries, ChromaticityPoint.new(15635, 16450), 40000000, 50);
    * = av.setPremultipliedAlpha(true);

    let res = av.toVec("color_payload", "alpha_payload", 1920, 1080, 10);
    expect(res.ok).toBe(true);
    defer res.data.deinit();

    const bytes = res.data.asSlice();
    expect(containsSubslice(bytes, "colr")).toBe(true);
    expect(containsSubslice(bytes, "clli")).toBe(true);
    expect(containsSubslice(bytes, "mdcv")).toBe(true);
    expect(containsSubslice(bytes, "auxl")).toBe(true);
    expect(containsSubslice(bytes, "prem")).toBe(true);
    expect(containsSubslice(bytes, "alpha_payload")).toBe(true);
    expect(containsSubslice(bytes, "color_payload")).toBe(true);
});

test("avif-serialize: Exif framing detection and input validation", () => {
    const raw_tiff = "MM\x00*\x00\x00\x00\x08";
    expect(looksLikeTiffHeader(raw_tiff)).toBe(true);
    expect(looksLikeHeifExifItem(raw_tiff)).toBe(false);

    const heif_exif = "\x00\x00\x00\x00MM\x00*\x00\x00\x00\x08";
    expect(looksLikeHeifExifItem(heif_exif)).toBe(true);

    // Invalid bit depth
    let out = CpVec<u8>.new();
    defer out.deinit();
    const err_depth = serialize(&out, "abc", null, 10, 10, 9);
    expect(err_depth.isErr() && err_depth.kind == AvifErrorKind.InvalidInput).toBe(true);

    // Missing dimensions
    const err_dim = serialize(&out, "abc", null, 0, 10, 8);
    expect(err_dim.isErr() && err_dim.kind == AvifErrorKind.InvalidInput).toBe(true);
});

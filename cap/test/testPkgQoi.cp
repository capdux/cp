// cap/test/testPkgQoi.cp — Comprehensive tests for qoi package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    QOI_HEADER_SIZE,
    QOI_PADDING_SIZE,
    QOI_MAGIC,
    QOI_PIXELS_MAX,
    QoiErrorKind,
    QoiError,
    Channels,
    ColorSpace,
    Header,
    Pixel,
    Encoder,
    Decoder,
    encodeMaxLen,
    encodeToBuf,
    encodeToVec,
    decodeHeader,
    decodeToBuf,
    decodeToVec,
} from "qoi";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("qoi: Header encode/decode roundtrip and validation", () => {
    const h_res = Header.tryNew(320, 240, Channels.Rgba, ColorSpace.Linear);
    expect(h_res.ok).toBe(true);
    const h = h_res.value;
    expect(h.nPixels() == 76800).toBe(true);
    expect(h.nBytes() == 307200).toBe(true);

    const raw = h.encode();
    const decoded_hdr = decodeHeader(raw[0..14]);
    expect(decoded_hdr.ok).toBe(true);
    expect(decoded_hdr.value.equals(h)).toBe(true);

    // Invalid dimensions
    const bad_dim = Header.tryNew(0, 10, Channels.Rgb, ColorSpace.Srgb);
    expect(bad_dim.ok).toBe(false);
    expect(bad_dim.err.kind == QoiErrorKind.InvalidImageDimensions).toBe(true);

    // Invalid magic
    let bad_magic: [14]u8 = [0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 3, 0];
    const bm_res = decodeHeader(bad_magic[0..14]);
    expect(bm_res.ok).toBe(false);
    expect(bm_res.err.kind == QoiErrorKind.InvalidMagic).toBe(true);
});

test("qoi: RGB and RGBA encodeToVec -> decodeToVec full roundtrip (RUN, INDEX, DIFF, LUMA, RGB, RGBA)", () => {
    // 4x2 RGBA image exercising all QOI chunk opcodes:
    // px0: (0, 0, 0, 255) -> RUN (matches initial prev)
    // px1: (1, 1, 1, 255) -> DIFF
    // px2: (10, 12, 11, 255) -> LUMA
    // px3: (200, 50, 100, 255) -> RGB
    // px4: (200, 50, 100, 128) -> RGBA (alpha changed)
    // px5: (200, 50, 100, 128) -> RUN
    // px6: (1, 1, 1, 255) -> INDEX (cached from px1)
    // px7: (10, 12, 11, 255) -> INDEX (cached from px2)
    const pixels: [32]u8 = [
        0, 0, 0, 255,
        1, 1, 1, 255,
        10, 12, 11, 255,
        200, 50, 100, 255,
        200, 50, 100, 128,
        200, 50, 100, 128,
        1, 1, 1, 255,
        10, 12, 11, 255,
    ];

    let enc = encodeToVec(pixels[0..32], 4, 2);
    defer enc.deinit();
    expect(enc.ok).toBe(true);
    expect(enc.data.len > QOI_HEADER_SIZE + QOI_PADDING_SIZE).toBe(true);

    let decoded = decodeToVec(enc.data.asSlice());
    defer decoded.deinit();
    expect(decoded.ok).toBe(true);
    expect(decoded.header.width == 4).toBe(true);
    expect(decoded.header.height == 2).toBe(true);
    expect(decoded.header.channels == Channels.Rgba).toBe(true);
    expect(bytesEq(decoded.data.asSlice(), pixels[0..32])).toBe(true);

    // 3x1 RGB image
    const rgb: [9]u8 = [255, 0, 0, 0, 255, 0, 0, 0, 255];
    let enc_rgb = encodeToVec(rgb[0..9], 3, 1);
    defer enc_rgb.deinit();
    expect(enc_rgb.ok).toBe(true);

    let dec_rgb = decodeToVec(enc_rgb.data.asSlice());
    defer dec_rgb.deinit();
    expect(dec_rgb.ok).toBe(true);
    expect(dec_rgb.header.channels == Channels.Rgb).toBe(true);
    expect(bytesEq(dec_rgb.data.asSlice(), rgb[0..9])).toBe(true);
});

test("qoi: encodeToBuf, decodeToBuf, cross-channel decoding (RGB -> RGBA), and error handling", () => {
    const rgb: [6]u8 = [10, 20, 30, 40, 50, 60];
    const max_len = encodeMaxLen(2, 1, Channels.Rgb);
    let enc_buf = CpVec<u8>.withCapacity(max_len);
    defer enc_buf.deinit();
    enc_buf.reserve(max_len); enc_buf.len = max_len; @memset(enc_buf.data[0..max_len], 0);

    const enc_res = encodeToBuf(enc_buf.asMutSlice(), rgb[0..6], 2, 1);
    expect(enc_res.ok).toBe(true);
    const encoded_slice = enc_buf.asSlice()[0..enc_res.size];

    // Decode into pre-allocated RGB buffer
    let dec_buf: [6]u8 = [0, 0, 0, 0, 0, 0];
    const hdr_res = decodeToBuf(dec_buf[0..6], encoded_slice);
    expect(hdr_res.ok).toBe(true);
    expect(bytesEq(dec_buf[0..6], rgb[0..6])).toBe(true);

    // Cross-channel decode: RGB stream -> RGBA output (alpha = 255)
    let dec_r = Decoder.tryNew(encoded_slice);
    expect(dec_r.ok).toBe(true);
    let dec_rgba = dec_r.decoder.withChannels(Channels.Rgba);
    let rgba_out = dec_rgba.decodeToVec();
    defer rgba_out.deinit();
    expect(rgba_out.ok).toBe(true);
    expect(rgba_out.data.len == 8).toBe(true);
    expect(rgba_out.data.asSlice()[3] == 255).toBe(true);
    expect(rgba_out.data.asSlice()[7] == 255).toBe(true);

    // OutputBufferTooSmall error
    let tiny: [2]u8 = [0, 0];
    const too_small = encodeToBuf(tiny[0..2], rgb[0..6], 2, 1);
    expect(too_small.ok).toBe(false);
    expect(too_small.err.kind == QoiErrorKind.OutputBufferTooSmall).toBe(true);
});

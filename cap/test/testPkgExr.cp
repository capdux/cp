// cap/test/testPkgExr.cp — Comprehensive unit tests for pure CP `exr` (OpenEXR) package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ExrError,
    Vec2Usize,
    Vec2I32,
    Vec2F32,
    RoundingMode,
    floorLog2,
    ceilLog2,
    divP,
    modP,
    F16,
    SliceReader,
    BufferWriter,
    Text,
    TextVector,
    Rational,
    IntegerBounds,
    SampleType,
    ChannelDescription,
    ChannelList,
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    Chromaticities,
    TimeCode,
    KeyCode,
    Matrix3x3,
    AttributeValue,
    writeAttribute,
    readAttribute,
    Header,
    ImageAttributes,
    LayerAttributes,
    MetaData,
    validateMetaDataDetailed,
    inspectMetaDataSummary,
    CaptureDate,
    formatTimeCodeSmpte,
    parseTimeCodeSmpte,
    compressRle,
    decompressRle,
    compressZip,
    decompressZip,
    compressPxr24,
    decompressPxr24,
    f32ToF24,
    f24ToF32,
    waveletEncode,
    waveletDecode,
    huffmanCompress,
    huffmanDecompress,
    compressPiz,
    decompressPiz,
    compressB44,
    decompressB44,
    dctForward8x8,
    dctInverse8x8,
    dwaToNonlinear,
    dwaToLinear,
    compressDwa,
    decompressDwa,
    Sample,
    DeepRgbaSample,
    compositeDeepSamplesFrontToBack,
    RgbF32,
    RgbaF32,
    ChannelGroups,
    CropMode,
    detectCropWindowRgbaF32,
    cropRgbaF32,
    PixelVecRgbaF32,
    Encoding,
    FlatSamples,
    AnyChannel,
    AnyChannels,
    Layer,
    FlatImage,
    generateMipMaps,
    MultiLevelChannel,
    MultiLevelLayer,
    chromaticitiesRec709,
    rgbToXyzMatrix,
    xyzToRgbMatrix,
    transformRgb,
    toneMapAcesFilmic,
    Vec3F32,
    directionToLatLongAngles,
    latLongAnglesToDirection,
    directionToCubeFace,
    cubeFaceToDirection,
    viewFromChannelName,
    removeViewName,
    insertViewName,
    computeStatsF32,
    compareBuffersF32,
    generatePreviewFromRgbaF32,
    DeepRgbaImage,
    ReadConfig,
    ChannelRequest,
    read as exrRead,
    write as exrWrite,
    writeFlatImageToBuffer,
    writeRgbaF32ToBuffer,
    writeRgbF32ToBuffer,
    writeMultiLevelLayerToBuffer,
    readFirstRgbaLayerFromSlice,
    readFirstRgbLayerFromSlice,
    readAllFlatLayersFromSlice,
    readSpecificChannelsFromSlice,
    readAllLevelsFromSlice,
} from "exr";

test("F16 IEEE 754 conversion, specials, and arithmetic", fn () {
    expect(F16.ZERO.toF32() == 0.0).toBe(true);
    expect(F16.ONE.toF32() == 1.0).toBe(true);
    expect(F16.NEG_ONE.toF32() == -1.0).toBe(true);
    expect(F16.HALF.toF32() == 0.5).toBe(true);
    expect(F16.TWO.toF32() == 2.0).toBe(true);
    expect(F16.MAX.toF32() == 65504.0).toBe(true);
    expect(F16.INFINITY.isInfinite()).toBe(true);
    expect(F16.NAN.isNan()).toBe(true);

    const h = F16.fromF32(3.5);
    expect(h.toF32() == 3.5).toBe(true);
    const sum = h.add(F16.fromF32(1.25));
    expect(sum.toF32() == 4.75).toBe(true);
    const neg_h = h.neg();
    expect(neg_h.toF32() == -3.5).toBe(true);
    expect(neg_h.abs().toF32() == 3.5).toBe(true);

    // Subnormal round-trip
    const sub = F16.fromBits(0x0001);
    expect(sub.isSubnormal()).toBe(true);
    expect(F16.fromF32(sub.toF32()).bits == 0x0001).toBe(true);
});

test("Vec2, RoundingMode, divP, modP, and IntegerBounds", fn () {
    const a = Vec2Usize.new(16, 8);
    expect(a.area() == 128).toBe(true);
    expect(floorLog2(16) == 4).toBe(true);
    expect(ceilLog2(17) == 5).toBe(true);
    expect(RoundingMode.down.divideUsize(7, 2) == 3).toBe(true);
    expect(RoundingMode.up.divideUsize(7, 2) == 4).toBe(true);

    expect(divP(-1, 4) == -1).toBe(true);
    expect(modP(-1, 4) == 3).toBe(true);
    expect(divP(9, 4) == 2).toBe(true);
    expect(modP(9, 4) == 1).toBe(true);

    const bounds = IntegerBounds.fromBox2I(10, 20, 25, 39) catch @panic("box2i");
    expect(bounds.position.x == 10 && bounds.position.y == 20).toBe(true);
    expect(bounds.size.x == 16 && bounds.size.y == 20).toBe(true);
    expect(bounds.contains(Vec2I32.new(10, 20))).toBe(true);
    expect(bounds.contains(Vec2I32.new(26, 20))).toBe(false);
});

test("Attributes, TimeCode, CaptureDate, and Header binary round-trip", fn () {
    const alloc = std.testing.allocator;

    const tc = parseTimeCodeSmpte("12:34:56;23") catch @panic("smpte");
    expect(tc.hours == 12 && tc.minutes == 34 && tc.seconds == 56 && tc.frame == 23).toBe(true);
    expect(tc.drop_frame).toBe(true);
    const tc_unpacked = TimeCode.unpack(tc.packTimeAndFlags(), tc.packUserData());
    expect(tc_unpacked.hours == 12 && tc_unpacked.frame == 23 && tc_unpacked.drop_frame).toBe(true);
    const tc_str = formatTimeCodeSmpte(tc_unpacked);
    expect(std.mem.eql(u8, &tc_str, "12:34:56;23")).toBe(true);

    const dt = CaptureDate.parse("2026:12:08 14:30:05") catch @panic("capDate");
    const dt_fmt = dt.format();
    expect(std.mem.eql(u8, &dt_fmt, "2026:12:08 14:30:05")).toBe(true);

    // Binary attribute round-trip
    let bw = BufferWriter.init(alloc);
    defer bw.deinit();
    writeAttribute(&bw, "chromaticities", AttributeValue { chromaticities: Chromaticities.rec709() }) catch @panic("wattr");
    writeAttribute(&bw, "compression", AttributeValue { compression: .piz }) catch @panic("wattr2");

    let sr = SliceReader.init(bw.items());
    let a1 = readAttribute(alloc, &sr, 31) catch @panic("rattr1");
    defer a1.deinit(alloc);
    expect(a1.name.eqlSlice("chromaticities")).toBe(true);
    expect(a1.value == .chromaticities).toBe(true);

    let a2 = readAttribute(alloc, &sr, 31) catch @panic("rattr2");
    defer a2.deinit(alloc);
    expect(a2.name.eqlSlice("compression")).toBe(true);
    expect(a2.value == .compression && a2.value.compression == .piz).toBe(true);
});

test("RLE, ZIP, PXR24, PIZ, B44, and DWA block compression round-trips", fn () {
    const alloc = std.testing.allocator;
    const w: usize = 16;
    const h: usize = 16;
    const rect = IntegerBounds.fromDimensions(Vec2Usize.new(w, h));

    const ch_descs: [4]ChannelDescription = [
        ChannelDescription.namedF16("A", true),
        ChannelDescription.namedF16("B", false),
        ChannelDescription.namedF16("G", false),
        ChannelDescription.namedF16("R", false),
    ];
    let cl = ChannelList.new(alloc, &ch_descs) catch @panic("chlist");
    defer cl.deinit(alloc);

    // Build smooth gradient F16 test block (scanline-interleaved: for y, for ch, for x)
    const total_bytes = w * h * 4 * 2;
    let raw = alloc.alloc(u8, total_bytes) catch @panic("oom");
    defer alloc.free(raw);
    let pos: usize = 0;
    let y: usize = 0;
    while (y < h) : (y += 1) {
        let ci: usize = 0;
        while (ci < 4) : (ci += 1) {
            let x: usize = 0;
            while (x < w) : (x += 1) {
                const v: f32 = if (ci == 0) 1.0 else ((x + y * 2 + ci * 5) as f32) / 64.0;
                const h16 = F16.fromF32(v);
                std.mem.writeInt(u16, raw[pos .. pos + 2][0..2], h16.bits, .little);
                pos += 2;
            }
        }
    }

    // 1. RLE lossless
    const rle_c = compressRle(alloc, cl, raw, rect) catch @panic("rle_c");
    defer alloc.free(rle_c);
    const rle_d = decompressRle(alloc, cl, rle_c, rect, total_bytes, true) catch @panic("rle_d");
    defer alloc.free(rle_d);
    expect(std.mem.eql(u8, raw, rle_d)).toBe(true);

    // 2. ZIP lossless
    const zip_c = compressZip(alloc, cl, raw, rect) catch @panic("zip_c");
    defer alloc.free(zip_c);
    const zip_d = decompressZip(alloc, cl, zip_c, rect, total_bytes, true) catch @panic("zip_d");
    defer alloc.free(zip_d);
    expect(std.mem.eql(u8, raw, zip_d)).toBe(true);

    // 3. PXR24 (lossless for F16)
    const pxr_c = compressPxr24(alloc, cl, raw, rect) catch @panic("pxr_c");
    defer alloc.free(pxr_c);
    const pxr_d = decompressPxr24(alloc, cl, pxr_c, rect, total_bytes, true) catch @panic("pxr_d");
    defer alloc.free(pxr_d);
    expect(std.mem.eql(u8, raw, pxr_d)).toBe(true);

    // 4. PIZ lossless (wavelet + Huffman)
    const piz_c = compressPiz(alloc, cl, raw, rect) catch @panic("piz_c");
    defer alloc.free(piz_c);
    const piz_d = decompressPiz(alloc, cl, piz_c, rect, total_bytes, true) catch @panic("piz_d");
    defer alloc.free(piz_d);
    expect(std.mem.eql(u8, raw, piz_d)).toBe(true);

    // 5. B44A lossy (should decompress to exact size with small error)
    const b44_c = compressB44(alloc, cl, raw, rect, true) catch @panic("b44_c");
    defer alloc.free(b44_c);
    const b44_d = decompressB44(alloc, cl, b44_c, rect, total_bytes, true) catch @panic("b44_d");
    defer alloc.free(b44_d);
    expect(b44_d.len == total_bytes).toBe(true);

    // 6. DWAA lossy (DCT + CSC 709 + AC Huffman + DC zlib + RLE alpha)
    const dwa_c = compressDwa(alloc, cl, raw, rect, 45.0) catch @panic("dwa_c");
    defer alloc.free(dwa_c);
    const dwa_d = decompressDwa(alloc, cl, dwa_c, rect, total_bytes, true) catch @panic("dwa_d");
    defer alloc.free(dwa_d);
    expect(dwa_d.len == total_bytes).toBe(true);
});

test("Full EXR RGBA image write/read round-trip across scanline, tiled, and multi-part", fn () {
    const alloc = std.testing.allocator;
    const size = Vec2Usize.new(12, 10);
    let pixels = alloc.alloc(RgbaF32, size.area()) catch @panic("oom");
    defer alloc.free(pixels);

    let y: usize = 0;
    while (y < size.y) : (y += 1) {
        let x: usize = 0;
        while (x < size.x) : (x += 1) {
            pixels[y * size.x + x] = RgbaF32.new(
                (x as f32) / 12.0,
                (y as f32) / 10.0,
                ((x + y) as f32) * 0.1,
                1.0,
            );
        }
    }

    // ZIP16 lossless F32 round-trip
    const exr_zip = exrWrite().withCompression(.zip16).withSampleType(.f32).rgbaToBuffer(alloc, size, pixels) catch @panic("wzip");
    defer alloc.free(exr_zip);

    let decoded = exrRead().pedantic().firstRgbaLayerFromSlice(alloc, exr_zip) catch @panic("rzip");
    defer decoded.deinit(alloc);
    expect(decoded.width() == 12 && decoded.height() == 10).toBe(true);
    expect(decoded.getPixel(5, 4).approxEql(pixels[4 * 12 + 5], 1e-6)).toBe(true);

    // Tiled PIZ F16 round-trip
    const exr_tiled = exrWrite().withEncoding(Encoding.tiled(Vec2Usize.new(8, 8), .piz)).withSampleType(.f16).rgbaToBuffer(alloc, size, pixels) catch @panic("wtiled");
    defer alloc.free(exr_tiled);

    let decoded_tiled = exrRead().pedantic().firstRgbaLayerFromSlice(alloc, exr_tiled) catch @panic("rtiled");
    defer decoded_tiled.deinit(alloc);
    expect(decoded_tiled.getPixel(11, 9).approxEql(pixels[9 * 12 + 11], 0.01)).toBe(true);

    // Specific channel extraction (required R + optional missing Z with default 99.0)
    const reqs: [2]ChannelRequest = [
        ChannelRequest.requiredChannel("R"),
        ChannelRequest.optionalChannel("Z", 99.0),
    ];
    let extracted = exrRead().specificChannelsFromSlice(alloc, exr_zip, &reqs) catch @panic("spec");
    defer extracted.deinit(alloc);
    expect(extracted.channelCount() == 2).toBe(true);
    expect(extracted.channels[0].found_in_file).toBe(true);
    expect(extracted.channels[1].found_in_file == false).toBe(true);
    expect(extracted.sampleAt(1, 0, 0) == 99.0).toBe(true);

    // Metadata validation report
    let meta = exrRead().metaDataFromSlice(alloc, exr_zip) catch @panic("meta");
    defer meta.deinit(alloc);
    let report = validateMetaDataDetailed(alloc, meta) catch @panic("val");
    defer report.deinit(alloc);
    expect(report.isValid()).toBe(true);
    const summary = inspectMetaDataSummary(meta);
    expect(summary.part_count == 1 && summary.total_channels == 4).toBe(true);
});

test("MipMap tiled pyramid write and read round-trip", fn () {
    const alloc = std.testing.allocator;
    const base_size = Vec2Usize.new(8, 8);
    let base_buf = alloc.alloc(f32, base_size.area()) catch @panic("oom");
    let i: usize = 0;
    while (i < base_buf.len) : (i += 1) {
        base_buf[i] = 2.0;
    }
    let base_samples = FlatSamples { f32_samples: base_buf };
    defer base_samples.deinit(alloc);

    let lvls = generateMipMaps(alloc, base_size, base_samples, .down) catch @panic("mip");
    expect(lvls.totalLevelCount() == 4).toBe(true); // 8, 4, 2, 1

    let ch_arr = alloc.alloc(MultiLevelChannel, 1) catch @panic("oom");
    ch_arr[0] = MultiLevelChannel {
        name: Text.fromSlice(alloc, "Y") catch @panic("oom"),
        levels: lvls,
    };
    let mlayer = MultiLevelLayer {
        base_size: base_size,
        level_mode: .mip_map,
        channels: ch_arr,
    };
    defer mlayer.deinit(alloc);

    const bytes = writeMultiLevelLayerToBuffer(alloc, mlayer, Vec2Usize.new(4, 4), .down, .zip16) catch @panic("wmip");
    defer alloc.free(bytes);

    let read_ml = readAllLevelsFromSlice(alloc, bytes, 0, true) catch @panic("rmip");
    defer read_ml.deinit(alloc);
    expect(read_ml.level_mode == .mip_map).toBe(true);
    const y_ch = read_ml.findChannel("Y").?;
    expect(y_ch.levels.totalLevelCount() == 4).toBe(true);
    const smallest = y_ch.levels.getLevel(3, 3).?;
    expect(smallest.size.x == 1 && smallest.size.y == 1).toBe(true);
    expect(smallest.samples.getF32(0) == 2.0).toBe(true);
});

test("Deep scanline EXR write, read, and front-to-back compositing", fn () {
    const alloc = std.testing.allocator;
    let deep = DeepRgbaImage.init(alloc, Vec2Usize.new(4, 4), .zip1) catch @panic("deep init");
    defer deep.deinit(alloc);

    // Add two depth layers at pixel (1, 2): front semi-transparent red, back opaque blue
    deep.addSample(alloc, 1, 2, DeepRgbaSample { z: 2.0, r: 0.0, g: 0.0, b: 1.0, a: 1.0 }) catch @panic("add1");
    deep.addSample(alloc, 1, 2, DeepRgbaSample { z: 1.0, r: 0.5, g: 0.0, b: 0.0, a: 0.5 }) catch @panic("add2");

    const bytes = deep.writeToBuffer(alloc) catch @panic("deep write");
    defer alloc.free(bytes);

    let decoded = DeepRgbaImage.readFromSlice(alloc, bytes, true) catch @panic("deep read");
    defer decoded.deinit(alloc);
    expect(decoded.totalSampleCount() == 2).toBe(true);

    let flat = decoded.flattenToRgba(alloc) catch @panic("flatten");
    defer flat.deinit(alloc);
    const p = flat.getPixel(1, 2);
    expect(p.approxEql(RgbaF32.new(0.5, 0.0, 0.5, 1.0), 1e-5)).toBe(true);
});

test("Color space matrices, EnvMap projections, Stereo views, Crop, Preview, and Stats", fn () {
    const alloc = std.testing.allocator;

    // Color space RGB -> XYZ -> RGB identity
    const rec709 = chromaticitiesRec709();
    const m_fwd = rgbToXyzMatrix(rec709, 1.0) catch @panic("m_fwd");
    const m_inv = xyzToRgbMatrix(rec709, 1.0) catch @panic("m_inv");
    const c = RgbF32.new(0.25, 0.5, 0.75);
    const round = transformRgb(m_inv, transformRgb(m_fwd, c));
    expect(round.approxEql(c, 1e-4)).toBe(true);

    const tm = toneMapAcesFilmic(RgbF32.new(4.0, 2.0, 0.5));
    expect(tm.r > tm.g && tm.g > tm.b && tm.r <= 1.0).toBe(true);

    // EnvMap round-trip
    const dir = Vec3F32.new(0.3, 0.6, -0.74).normalize();
    const ll = directionToLatLongAngles(dir);
    const dir2 = latLongAnglesToDirection(ll.x, ll.y);
    expect(@abs(dir.x - dir2.x) < 1e-4 && @abs(dir.y - dir2.y) < 1e-4).toBe(true);

    const cf = directionToCubeFace(dir);
    const dir3 = cubeFaceToDirection(cf.face, cf.uv);
    expect(@abs(dir.x - dir3.x) < 1e-4 && @abs(dir.z - dir3.z) < 1e-4).toBe(true);

    // Stereo multi-view naming
    let views_arr = alloc.alloc(Text, 2) catch @panic("oom");
    views_arr[0] = Text.fromSlice(alloc, "left") catch @panic("oom");
    views_arr[1] = Text.fromSlice(alloc, "right") catch @panic("oom");
    let mv = TextVector { items: views_arr };
    defer mv.deinit(alloc);

    expect(std.mem.eql(u8, viewFromChannelName("R", mv), "left")).toBe(true);
    expect(std.mem.eql(u8, viewFromChannelName("diffuse.right.R", mv), "right")).toBe(true);
    const stripped = removeViewName(alloc, "diffuse.right.R", "right") catch @panic("strip");
    defer alloc.free(stripped);
    expect(std.mem.eql(u8, stripped, "diffuse.R")).toBe(true);
    const inserted = insertViewName(alloc, "diffuse.R", "left") catch @panic("ins");
    defer alloc.free(inserted);
    expect(std.mem.eql(u8, inserted, "diffuse.left.R")).toBe(true);

    // Crop detection + Preview + Stats
    let grid = PixelVecRgbaF32.init(alloc, Vec2Usize.new(6, 6), RgbaF32.zero()) catch @panic("oom");
    defer grid.deinit(alloc);
    grid.setPixel(2, 2, RgbaF32.new(1.0, 0.5, 0.25, 1.0));
    grid.setPixel(4, 3, RgbaF32.new(0.5, 1.0, 0.25, 1.0));

    const win = detectCropWindowRgbaF32(grid.pixels, grid.resolution, .transparent, 0.0).?;
    expect(win.min_x == 2 && win.min_y == 2 && win.width == 3 && win.height == 2).toBe(true);

    let prev = generatePreviewFromRgbaF32(alloc, grid.pixels, grid.resolution, Vec2Usize.new(2, 2)) catch @panic("prev");
    defer prev.deinit(alloc);
    expect(prev.pixel_data.len == 16).toBe(true);

    const vals: [4]f32 = [1.0, 2.0, 3.0, 4.0];
    const stats = computeStatsF32(&vals);
    expect(@abs(stats.mean - 2.5) < 1e-6 && stats.min_val == 1.0 && stats.max_val == 4.0).toBe(true);
    const diff = compareBuffersF32(&vals, &vals, 4.0) catch @panic("diff");
    expect(diff.max_abs_error == 0.0).toBe(true);
});

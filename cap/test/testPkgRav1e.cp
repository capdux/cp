// cap/test/testPkgRav1e.cp — Comprehensive test suite for packages/rav1e (crates.io/rav1e@0.8.1)

const std = @import("std");
import {
    RAV1E_VERSION,
    ChromaSampling,
    PixelRange,
    Tune,
    FrameType,
    EncoderStatus,
    Rational,
    SpeedSettings,
    EncoderConfig,
    TxSize,
    TxType,
    PredictionMode,
    MotionVector,
    dcQuant,
    acQuant,
    fdct4_1d,
    idct4_1d,
    fdct4x4,
    quantizeBlock4x4,
    dequantizeBlock4x4,
    predictIntra4x4,
    sad4x4,
    sse4x4,
    computePsnr,
    ObuType,
    obuTypeCode,
    writeLeb128,
    writeObuPacket,
    EcWriter,
    EncoderContext,
    RAV1E_SPEC_01_COUNT,
    av1TableCount01,
} from "../../packages/rav1e/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main() {
    assertTrue(std.mem.eql(u8, RAV1E_VERSION, "0.8.1"), "rav1e version");

    // 1. Config & SpeedSettings
    let cfg = EncoderConfig.defaultConfig();
    * = cfg.withSpeedPreset(8);
    assertTrue(cfg.validate(), "default config valid");
    assertTrue(cfg.speed_settings.preset == 8 && cfg.speed_settings.fast_deblock, "speed preset 8");
    let fps = Rational.new(60, 1);
    assertTrue(@abs(fps.asF64() - 60.0) < 1.0e-9, "Rational 60/1");
    assertTrue(cfg.chroma_sampling == ChromaSampling.Cs420, "Cs420");
    assertTrue(cfg.pixel_range == PixelRange.Limited, "Limited range");
    assertTrue(cfg.tune == Tune.Psychovisual, "Psychovisual tune");

    // 2. Transforms, Quantization & Distortion
    let vec4 = std.mem.zeroes([4]i32);
    vec4[0] = 40; vec4[1] = 40; vec4[2] = 40; vec4[3] = 40;
    let f4 = fdct4_1d(vec4);
    assertTrue(f4[0] == 320 && f4[1] == 0 && f4[2] == 0 && f4[3] == 0, "flat 1D DCT has only DC");
    let inv4 = idct4_1d(f4);
    assertTrue(inv4[0] == 40 && inv4[3] == 40, "1D IDCT recovers flat signal");

    let blk = std.mem.zeroes([16]i32);
    let i: usize = 0;
    while (i < 16) { blk[i] = 64; i += 1; }
    let t2d = fdct4x4(blk);
    assertTrue(t2d[0] > 0 && t2d[1] == 0, "2D 4x4 DCT DC energy");
    let qblk = quantizeBlock4x4(t2d, 50);
    let dqblk = dequantizeBlock4x4(qblk, 50);
    assertTrue(dqblk[0] > 0 && dcQuant(50) > 4 && acQuant(50) > 4, "quant/dequant");

    // 3. Intra Prediction & SAD/SSE/PSNR & MotionVector
    let above = std.mem.zeroes([4]u8);
    let left = std.mem.zeroes([4]u8);
    above[0] = 100; above[1] = 100; above[2] = 100; above[3] = 100;
    left[0] = 100; left[1] = 100; left[2] = 100; left[3] = 100;
    let pred_dc = predictIntra4x4(PredictionMode.DcPred, above, left, 100);
    assertTrue(pred_dc[0] == 100 && pred_dc[15] == 100, "DC intra prediction");
    let pred_v = predictIntra4x4(PredictionMode.VPred, above, left, 100);
    assertTrue(sad4x4(pred_dc, pred_v) == 0, "SAD == 0 for identical blocks");
    assertTrue(sse4x4(pred_dc, pred_v) == 0, "SSE == 0");
    assertTrue(computePsnr(0, 16, 255.0) == 99.0, "PSNR lossless == 99.0");

    let mv = MotionVector.init(-4, 6);
    assertTrue(!mv.isZero() && mv.l1Norm() == 10, "MotionVector L1 norm");
    assertTrue(TxSize.Tx4x4 == TxSize.Tx4x4 && TxType.DctDct == TxType.DctDct, "Tx enums");

    // 4. LEB128, OBU framing, Daala EC Writer & Full EncoderContext Pipeline
    let leb_buf = std.mem.zeroes([8]u8);
    let leb_n = writeLeb128(300, leb_buf[0..8]);
    assertTrue(leb_n == 2, "LEB128(300) is 2 bytes");
    assertTrue(obuTypeCode(ObuType.SequenceHeader) == 1 && obuTypeCode(ObuType.Frame) == 6, "OBU codes");

    let obu_buf = std.mem.zeroes([64]u8);
    let obu_len = writeObuPacket(ObuType.TemporalDelimiter, "", obu_buf[0..64]);
    assertTrue(obu_len == 2, "TemporalDelimiter OBU is 2 bytes");

    let ec = EcWriter.init();
    ec.encodeBit(true, 16384);
    ec.encodeBit(false, 16384);
    ec.encodeBit(true, 20000);
    let ec_bytes = ec.done();
    assertTrue(ec_bytes.len >= 2 && ec.symbols_encoded == 3, "Daala EC writer");

    let enc = EncoderContext.newContext(cfg);
    assertTrue(enc.sendFrame(pred_dc) == EncoderStatus.Success, "sendFrame 0 (key)");
    assertTrue(enc.sendFrame(pred_dc) == EncoderStatus.Success, "sendFrame 1 (inter)");
    enc.flush();

    if (p0 := enc.receivePacket()) {
        assertTrue(p0.input_frameno == 0 && p0.frame_type == FrameType.Key && p0.data_len > 6, "keyframe packet");
    } else {
        assertTrue(false, "missing keyframe packet");
    }
    if (p1 := enc.receivePacket()) {
        assertTrue(p1.input_frameno == 1 && p1.frame_type == FrameType.Inter && p1.data_len > 2, "inter packet");
    } else {
        assertTrue(false, "missing inter packet");
    }
    assertTrue(enc.receivePacket() == null, "no extra packets");
    assertTrue(RAV1E_SPEC_01_COUNT > 0 && av1TableCount01() > 0, "spec & table counts");

    std.debug.print("PASS testPkgRav1e (all assertions succeeded)\n", .{});
}

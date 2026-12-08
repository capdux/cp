// cap/test/testPkgAvScenechange.cp — Comprehensive tests for `av-scenechange`
const std = @import("std");
import { expect } from "cap:test";
import { Frame, ChromaSubsampling } from "v-frame";
import {
    CpuFeatures,
    Rational32,
    floorLog2,
    ceilLog2,
    alignPowerOfTwoAndShift,
    msb,
    BlockSize,
    hadamard4x4,
    hadamard8x8,
    hadamardCost4x4,
    hadamardCost8x8,
    PredictionVariant,
    predictDc8x8,
    DirectionalMode,
    selectBestIntraMode8x8,
    downscale,
    planeMean,
    VideoDetails,
    createSolidFrame,
    createGradientFrame,
    createCheckerFrame,
    MotionVector,
    FrameMEStats,
    mvBits,
    median3Mv,
    sadPlane,
    satd8x8U16,
    SubpelFilterKind,
    interpolateBlock8x8,
    estimateImportanceBlockDifference,
    estimateIntraCosts,
    summarizeIntraCosts,
    estimateInterCosts,
    MotionPyramid,
    estimateBlockPyramid,
    SceneDetectionSpeed,
    detectScaleFactor,
    DetectionOptions,
    SceneChangeDetector,
    detectSceneChanges,
    parseY4mHeader,
    Y4mDecoder,
    encodeY4m,
    serializeResultsJson,
    CliConfig,
} from "av-scenechange";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Math, Rational32, CPU features, BlockSize
    {
        const cpu = CpuFeatures.detect();
        expect(cpu.supports(.Native));

        const fps = Rational32.new(30000, 1001);
        expect(fps.numer == 30000 and fps.denom == 1001);
        expect(fps.recip().numer == 1001);
        expect(Rational32.new(60, 2).eql(Rational32.fromInt(30)));

        expect(floorLog2(123, 4) == 112);
        expect(ceilLog2(123, 4) == 128);
        expect(alignPowerOfTwoAndShift(17, 3) == 3);
        expect(msb(8) == 3 and msb(1) == 0);

        expect(BlockSize.BLOCK_16X16.width() == 16 and BlockSize.BLOCK_16X16.area() == 256);
        expect(BlockSize.BLOCK_8X16.subsampledSize(1, 1) == .BLOCK_4X8);
        expect(detectScaleFactor(1920, 1080, .Fast) == 8);
        expect(detectScaleFactor(320, 240, .Fast) == 1);
    }

    // 2. Hadamard 4x4 & 8x8 + SATD + Directional Intra prediction
    {
        let h4: [16]i32 = @splat(4);
        const c4 = hadamardCost4x4(&h4);
        expect(h4[0] == 64 and h4[1] == 0 and c4 == 32);

        let h8: [64]i32 = @splat(2);
        const c8 = hadamardCost8x8(&h8);
        expect(h8[0] == 128 and h8[1] == 0 and c8 == 32);

        // Flat 8x8 block should have 0 SATD with DC_PRED
        const flat: [64]u16 = @splat(100);
        const edge: [8]u16 = @splat(100);
        const best = selectBestIntraMode8x8(&flat, .BOTH, &edge, &edge, 100, 8);
        expect(best.satd_cost == 0);
    }

    // 3. v-frame integration: downscale, SAD, Importance Block Diff, Intra, Inter, Pyramid ME
    {
        let f_dark = createSolidFrame(u8, alloc, 64, 64, .Yuv420, 8, 20)?;
        defer f_dark.deinit();
        let f_bright = createSolidFrame(u8, alloc, 64, 64, .Yuv420, 8, 220)?;
        defer f_bright.deinit();

        expect(planeMean(u8, &f_dark.y_plane) == 20.0);
        expect(sadPlane(u8, &f_dark.y_plane, &f_dark.y_plane) == 0);
        expect(sadPlane(u8, &f_dark.y_plane, &f_bright.y_plane) == 64 * 64 * 200);

        let ds = downscale(u8, alloc, &f_bright.y_plane, 2)?;
        defer ds.deinit();
        expect(ds.width() == 32 and ds.height() == 32);
        expect(planeMean(u8, &ds) == 220.0);

        const imp_same = estimateImportanceBlockDifference(u8, &f_dark, &f_dark);
        const imp_cut = estimateImportanceBlockDifference(u8, &f_dark, &f_bright);
        expect(imp_same == 0.0 and imp_cut == 200.0);

        const intra = estimateIntraCosts(u8, alloc, &f_dark, 8)?;
        defer alloc.free(intra);
        const summary = summarizeIntraCosts(intra);
        expect(summary.block_count == 64);

        // Motion estimation on shifted checkerboard frames
        let chk0 = createCheckerFrame(u8, alloc, 64, 64, .Yuv420, 8, 8, 0, 0, 40, 200)?;
        defer chk0.deinit();
        let chk1 = createCheckerFrame(u8, alloc, 64, 64, .Yuv420, 8, 8, 2, 0, 40, 200)?;
        defer chk1.deinit();

        let me_stats = FrameMEStats.new(alloc, 16, 16)?;
        defer me_stats.deinit();
        const inter_same = estimateInterCosts(u8, alloc, &chk0, &chk0, 8, Rational32.new(30, 1), .Yuv420, &me_stats)?;
        const inter_cut = estimateInterCosts(u8, alloc, &f_bright, &f_dark, 8, Rational32.new(30, 1), .Yuv420, &me_stats)?;
        expect(inter_same == 0.0 and inter_cut > 100.0);

        // 3-level pyramid ME & 8-tap subpel interpolation
        let pyr0 = MotionPyramid(u8).build(alloc, &chk0.y_plane)?;
        defer pyr0.deinit();
        let pyr1 = MotionPyramid(u8).build(alloc, &chk1.y_plane)?;
        defer pyr1.deinit();
        expect(pyr0.levels() == 3);
        const pres = estimateBlockPyramid(u8, &chk0.y_plane, &chk1.y_plane, &pyr0, &pyr1, 16, 16, MotionVector.default(), 4, 8);
        expect(pres.sad <= 2000);

        let interp_blk: [64]u16 = undefined;
        interpolateBlock8x8(u8, &f_bright.y_plane, 8 * 8 + 4, 8 * 8 + 4, .Regular, 8, &interp_blk);
        expect(interp_blk[0] == 220);
    }

    // 4. Full SceneChangeDetector (Fast + Standard) detecting a clean scene cut at frame 3
    {
        let frames = std.ArrayListUnmanaged(Frame(u8)).empty;
        defer {
            for (i in 0..frames.items.len) frames.items[i].deinit();
            frames.deinit(alloc);
        }
        frames.append(alloc, createSolidFrame(u8, alloc, 32, 32, .Yuv420, 8, 20)?)?;
        frames.append(alloc, createSolidFrame(u8, alloc, 32, 32, .Yuv420, 8, 21)?)?;
        frames.append(alloc, createSolidFrame(u8, alloc, 32, 32, .Yuv420, 8, 22)?)?;
        frames.append(alloc, createGradientFrame(u8, alloc, 32, 32, .Yuv420, 8, 5)?)?;
        frames.append(alloc, createGradientFrame(u8, alloc, 32, 32, .Yuv420, 8, 5)?)?;
        frames.append(alloc, createGradientFrame(u8, alloc, 32, 32, .Yuv420, 8, 5)?)?;

        const details = VideoDetails.new(32, 32, 8, .Yuv420, Rational32.new(30, 1));

        // Fast mode
        let fast_res = detectSceneChanges(u8, alloc, frames.items, details, DetectionOptions.fast())?;
        defer fast_res.deinit();
        expect(fast_res.frame_count == 6);
        expect(fast_res.hasSceneChange(0));
        expect(fast_res.hasSceneChange(3));
        expect(!fast_res.hasSceneChange(1));
        expect(!fast_res.hasSceneChange(4));

        // Standard mode
        let std_res = detectSceneChanges(u8, alloc, frames.items, details, DetectionOptions.default())?;
        defer std_res.deinit();
        expect(std_res.hasSceneChange(0));
        expect(std_res.hasSceneChange(3));

        // JSON serialization
        const json = serializeResultsJson(alloc, &fast_res)?;
        defer alloc.free(json);
        expect(std.mem.indexOf(u8, json, "\"scene_changes\":[0,3]") != null);

        // Y4M roundtrip encode -> decode
        const y4m_bytes = encodeY4m(u8, alloc, frames.items[0..2], Rational32.new(30, 1))?;
        defer alloc.free(y4m_bytes);
        let y4m_dec = Y4mDecoder.init(y4m_bytes)?;
        expect(y4m_dec.header.width == 32 and y4m_dec.header.height == 32);
        let rf0 = (y4m_dec.readFrame(u8, alloc)?).?;
        defer rf0.deinit();
        expect(planeMean(u8, &rf0.y_plane) == 20.0);

        const cli = CliConfig.default("clip.y4m");
        expect(cli.toDetectionOptions().analysis_speed == .Standard);
    }
}

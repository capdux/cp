// cap/test/testPkgAv1Grain.cp — Tests for av1-grain package
const std = @import("std");
import { expect } from "cap:test";
import {
    NUM_Y_POINTS,
    DEFAULT_GRAIN_SEED,
    GrainTableSegment,
    TransferFunction,
    NoiseGenArgs,
    generatePhotonNoiseParams,
    formatGrainTable,
    parseGrainTable,
    ParseErrorKind,
    PlaneU8,
    FrameU8,
    ChromaSubsampling,
    Rational64,
    estimatePlaneNoiseU8,
    linsolve,
    normalizedCrossCorrelation,
    buildArCoords,
    ArCoord,
    DiffGenerator,
    DiffErrorKind,
} from "av1-grain";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. TransferFunction BT1886 & SMPTE2084 roundtrip
    {
        const x: f32 = 0.5;
        const lin_sdr = TransferFunction.BT1886.toLinear(x);
        const back_sdr = TransferFunction.BT1886.fromLinear(lin_sdr);
        expect(@abs(back_sdr - x) < 1.0e-4);

        const lin_hdr = TransferFunction.SMPTE2084.toLinear(x);
        const back_hdr = TransferFunction.SMPTE2084.fromLinear(lin_hdr);
        expect(@abs(back_hdr - x) < 1.0e-4);
    }

    // 2. Photon noise generation -> filmgrn1 format -> parseGrainTable exact roundtrip
    {
        const seg = generatePhotonNoiseParams(0, 10_000_000, NoiseGenArgs {
            iso_setting: 400,
            width: 1920,
            height: 1080,
            transfer_function: TransferFunction.BT1886,
            full_range: false,
            chroma_grain: true,
            random_seed: null,
        });
        expect(seg.scaling_points_y.len == NUM_Y_POINTS);
        expect(seg.random_seed == DEFAULT_GRAIN_SEED);
        expect(seg.chroma_scaling_from_luma);
        expect(seg.overlap_flag);

        const segs: [1]GrainTableSegment = [seg];
        const table_txt = try formatGrainTable(alloc, &segs);
        defer alloc.free(table_txt);
        expect(std.mem.startsWith(u8, table_txt, "filmgrn1\n"));

        let parsed = parseGrainTable(alloc, table_txt);
        expect(parsed.ok);
        defer parsed.deinit(alloc);
        expect(parsed.segments.items.len == 1);
        expect(parsed.segments.items[0].eql(seg));

        // Reject invalid header
        let bad = parseGrainTable(alloc, "badhdr\n");
        expect(!bad.ok);
        expect(bad.err.kind == ParseErrorKind.InvalidHeader);
    }

    // 3. Single-plane noise estimator (flat plane -> 0 noise; checkerboard/noisy plane -> > 0)
    {
        let flat_plane = try PlaneU8.init(alloc, 16, 16, 0, 0);
        defer flat_plane.deinit(alloc);
        @memset(flat_plane.data, 128);
        const est_flat = estimatePlaneNoiseU8(&flat_plane).?;
        expect(est_flat == 0.0);

        let noisy_plane = try PlaneU8.init(alloc, 16, 16, 0, 0);
        defer noisy_plane.deinit(alloc);
        let y: usize = 0;
        while (y < 16) {
            let x: usize = 0;
            while (x < 16) {
                const delta: u8 = if (((x + y) & 1) == 0) 2 else 0;
                noisy_plane.setPixel(x, y, 128 + delta);
                x += 1;
            }
            y += 1;
        }
        const est_noisy = estimatePlaneNoiseU8(&noisy_plane).?;
        expect(est_noisy > 0.5);
    }

    // 4. Linear solver & normalized cross-correlation & AR coords
    {
        // Solve 2x + y = 5, x + 3y = 10 => x = 1, y = 3
        let a: [4]f64 = [2.0, 1.0, 1.0, 3.0];
        let b: [2]f64 = [5.0, 10.0];
        let x_out: [2]f64 = [0.0, 0.0];
        expect(linsolve(2, &a, 2, &b, &x_out));
        expect(@abs(x_out[0] - 1.0) < 1.0e-9);
        expect(@abs(x_out[1] - 3.0) < 1.0e-9);

        const v1: [3]f64 = [1.0, 2.0, 3.0];
        const v2: [3]f64 = [2.0, 4.0, 6.0];
        expect(@abs(normalizedCrossCorrelation(&v1, &v2, 3) - 1.0) < 1.0e-9);

        let coords: [24]ArCoord = undefined;
        expect(buildArCoords(3, &coords) == 24);
        expect(buildArCoords(2, &coords) == 12);
        expect(buildArCoords(1, &coords) == 4);
    }

    // 5. DiffGenerator end-to-end on 64x64 YUV420 frames
    {
        let src = try FrameU8.init(alloc, 64, 64, ChromaSubsampling.Yuv420);
        defer src.deinit(alloc);
        let den = try FrameU8.init(alloc, 64, 64, ChromaSubsampling.Yuv420);
        defer den.deinit(alloc);

        let y: usize = 0;
        while (y < 64) {
            let x: usize = 0;
            while (x < 64) {
                const base: u8 = @as(u8, @intCast(64 + (x + y)));
                den.y_plane.setPixel(x, y, base);
                const noise: i16 = if (((x * 7 + y * 13) & 3) == 0) 3 else if (((x * 7 + y * 13) & 3) == 1) -3 else 0;
                const noisy_val: u8 = @as(u8, @intCast(@as(i16, base) + noise));
                src.y_plane.setPixel(x, y, noisy_val);
                x += 1;
            }
            y += 1;
        }

        let gen = DiffGenerator.new(alloc, Rational64.new(24000, 1001), 8, 8);
        defer gen.deinit();
        expect(gen.diffFrame(&src, &den).isOk());
        expect(gen.diffFrame(&src, &den).isOk());

        // Dimension mismatch check
        let small = try FrameU8.init(alloc, 32, 32, ChromaSubsampling.Yuv420);
        defer small.deinit(alloc);
        expect(gen.diffFrame(&src, &small).kind == DiffErrorKind.LumaDimensionMismatch);

        const segments = try gen.finish();
        defer alloc.free(segments);
        expect(segments.len >= 1);
        expect(segments[0].scaling_points_y.len > 0);
        expect(segments[0].ar_coeffs_y.len == 24);
    }
}

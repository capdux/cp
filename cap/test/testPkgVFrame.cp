// cap/test/testPkgVFrame.cp — Comprehensive tests for `v-frame`
const std = @import("std");
import { expect } from "cap:test";
import {
    ChromaSubsampling,
    ChromaDimensions,
    SubsampleRatio,
    bitDepthMax,
    bitDepthMidpoint,
    clampToBitDepth,
    convertBitDepth,
    DATA_ALIGNMENT,
    AlignedData,
    PlaneGeometry,
    Plane,
    Frame,
    FrameBuilder,
    FrameError,
} from "v-frame";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. ChromaSubsampling ratios & dimensions
    {
        expect(ChromaSubsampling.Yuv420.hasChroma());
        expect(!ChromaSubsampling.Monochrome.hasChroma());
        expect(ChromaSubsampling.Yuv420.planeCount() == 3);
        expect(ChromaSubsampling.Monochrome.planeCount() == 1);

        const d420 = ChromaSubsampling.Yuv420.chromaDimensions(1920, 1080).?;
        expect(d420.width == 960 and d420.height == 540);
        expect(ChromaSubsampling.Yuv420.chromaDimensions(1919, 1080) == null);

        const d422 = ChromaSubsampling.Yuv422.chromaDimensions(1920, 1080).?;
        expect(d422.width == 960 and d422.height == 1080);

        const d444 = ChromaSubsampling.Yuv444.chromaDimensions(1919, 1079).?;
        expect(d444.width == 1919 and d444.height == 1079);

        expect(ChromaSubsampling.parse("yuv420").? == .Yuv420);
        expect(ChromaSubsampling.parse("4:2:2").? == .Yuv422);
        expect(ChromaSubsampling.parse("mono").? == .Monochrome);
    }

    // 2. Pixel bit-depth helpers
    {
        expect((bitDepthMax(8)?) == 255);
        expect((bitDepthMax(10)?) == 1023);
        expect((bitDepthMax(16)?) == 65535);
        expect((bitDepthMidpoint(8)?) == 128);
        expect((bitDepthMidpoint(10)?) == 512);
        expect((clampToBitDepth(-5, 8)?) == 0);
        expect((clampToBitDepth(300, 8)?) == 255);
        expect((convertBitDepth(255, 8, 10)?) == 1020);
        expect((convertBitDepth(1020, 10, 8)?) == 255);
    }

    // 3. PlaneGeometry validation & subsampling
    {
        expect(PlaneGeometry.unpadded(0, 100, 1, 1) == null);
        expect(PlaneGeometry.unpadded(100, 0, 1, 1) == null);
        const g = PlaneGeometry.new(16, 8, 4, 4, 2, 2, 1, 1).?;
        expect(g.stride() == 24);
        expect(g.allocHeight() == 12);
        expect(g.allocSize() == 288);
        expect(g.dataOrigin() == 24 * 2 + 4);
        const cg_opt = g.forSubsampling(.Yuv420)?;
        const cg = cg_opt.?;
        expect(cg.width() == 8 and cg.height() == 4);
        expect(cg.padLeft() == 2 and cg.padTop() == 1);
        expect(cg.subsamplingX() == 2 and cg.subsamplingY() == 2);
    }

    // 4. AlignedData 64-byte alignment
    {
        let ad = AlignedData(u8).new(alloc, 256)?;
        defer ad.deinit();
        expect(ad.len() == 256);
        expect(ad.alignment() == DATA_ALIGNMENT);
        expect(ad.isProperlyAligned());
        expect(ad.get(0).? == 0);
        expect(ad.set(10, 42));
        expect(ad.get(10).? == 42);
    }

    // 5. FrameBuilder 8-bit YUV420 with padding, copyFromSlice, extendPadding, SAD, clone
    {
        let fb = FrameBuilder.new(8, 4, .Yuv420, 8);
        * = fb.lumaPaddingAll(4);
        let frame = fb.build(u8, alloc)?;
        defer frame.deinit();

        expect(frame.width() == 8 and frame.height() == 4);
        expect(frame.plane(0) != null);
        expect(frame.plane(1) != null);
        expect(frame.plane(2) != null);
        expect(frame.plane(3) == null);
        expect(frame.u_plane.?.width() == 4 and frame.u_plane.?.height() == 2);

        let src_y: [32]u8 = std.mem.zeroes([32]u8);
        let idx: usize = 0;
        while (idx < 32) {
            src_y[idx] = @intCast(idx + 10);
            idx += 1;
        }
        frame.y_plane.copyFromSlice(&src_y)?;
        expect(frame.y_plane.pixel(0, 0).? == 10);
        expect(frame.y_plane.pixel(7, 3).? == 41);

        // Extend padding replicates borders
        frame.extendAllPadding();
        const y_raw = frame.y_plane.data();
        const y_stride = frame.y_plane.geometry().stride();
        // Top-left padding pixel (0,0 in raw buffer) should equal visible (0,0) = 10
        expect(y_raw[0] == 10);
        // Right padding of first visible row should equal visible (7,0) = 17
        expect(y_raw[4 * y_stride + 4 + 8] == 17);

        // Clone & equality & SAD == 0
        let cloned = frame.clone()?;
        defer cloned.deinit();
        expect(frame.eql(cloned));
        expect((frame.y_plane.sad(cloned.y_plane)?) == 0);

        // Mutate one pixel in clone -> SAD == 5
        expect(cloned.y_plane.setPixel(0, 0, 15));
        expect((frame.y_plane.sad(cloned.y_plane)?) == 5);

        // Packed YUV export (32 + 8 + 8 = 48 bytes)
        const packed_yuv = frame.toPackedYuvBytes(alloc)?;
        defer alloc.free(packed_yuv);
        expect(packed_yuv.len == 48);
        expect(packed_yuv[0] == 10 and packed_yuv[31] == 41);
    }

    // 6. High bit-depth (10-bit u16) Frame + copyFromU8SliceWithStride + ByteDataIter
    {
        let fb = FrameBuilder.new(4, 2, .Monochrome, 10);
        let frame = fb.build(u16, alloc)?;
        defer frame.deinit();
        expect(frame.u_plane == null and frame.v_plane == null);

        // 2 rows, each 4 u16s = 8 bytes + 2 bytes extra stride padding = 10 bytes per row
        const raw_le: [20]u8 = [
            0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0xFF, 0xFF,
            0x10, 0x00, 0x20, 0x00, 0x30, 0x00, 0x40, 0x00, 0xEE, 0xEE,
        ];
        frame.y_plane.copyFromU8SliceWithStride(&raw_le, 10)?;
        expect(frame.y_plane.pixel(0, 0).? == 0x0201);
        expect(frame.y_plane.pixel(3, 0).? == 0x0807);
        expect(frame.y_plane.pixel(0, 1).? == 0x0010);
        expect(frame.y_plane.pixel(3, 1).? == 0x0040);

        let bit = frame.y_plane.byteData();
        expect(bit.len() == 16);
        expect(bit.next().? == 0x01);
        expect(bit.next().? == 0x02);
    }

    // 7. FrameBuilder error checks (DataTypeMismatch, UnsupportedBitDepth, UnsupportedResolution)
    {
        let fb1 = FrameBuilder.new(8, 8, .Yuv420, 10);
        const r1 = fb1.build(u8, alloc) catch null;
        expect(r1 == null);

        let fb2 = FrameBuilder.new(8, 8, .Yuv420, 7);
        const r2 = fb2.build(u8, alloc) catch null;
        expect(r2 == null);

        let fb3 = FrameBuilder.new(7, 8, .Yuv420, 8);
        const r3 = fb3.build(u8, alloc) catch null;
        expect(r3 == null);
    }
}

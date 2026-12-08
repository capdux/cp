import * as mi from "../../packages/mimalloc/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    let alloc = mi.MiMalloc.default();

    const layout = try mi.Layout.fromSizeAlign(64, 16);
    if (layout.alignedSize() != 64) return error.AlignedSizeMismatch;

    let buf = try alloc.allocZeroed(layout);
    if (buf.len != 64 or buf[0] != 0 or buf[63] != 0) return error.AllocZeroedFailed;
    buf[0] = 0xAB;

    buf = try alloc.realloc(buf, 128);
    if (buf.len != 128 or buf[0] != 0xAB) return error.ReallocFailed;

    const st1 = alloc.stats();
    if (st1.live_bytes != 128 or st1.peak_bytes < 128) return error.StatsMismatch;

    alloc.dealloc(buf);
    const st2 = alloc.stats();
    if (st2.live_bytes != 0) return error.LeakDetected;

    const node = try alloc.create(u64, 999);
    if (node.* != 999) return error.CreateMismatch;
    alloc.destroy(u64, node);

    print("testPkgMimalloc: ALL PASSED\n");
}

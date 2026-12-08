import * as memfd from "../../packages/memfd/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const opts = memfd.MemfdOptions.default().allowSealing(true);
    let mfd = try opts.create("cp-test-memfd");
    defer mfd.close();

    if (!memfd.isMemfd(mfd.asRawFd())) return error.IsMemfdFailed;
    try mfd.setLen(1024);

    const payload = "hello memfd world";
    const written = try mfd.writeAt(payload, 0);
    if (written != payload.len) return error.WriteLenMismatch;

    let read_buf: [32]u8 = undefined;
    const n = try mfd.readAt(read_buf[0..payload.len], 0);
    if (n != payload.len or !std.mem.eql(u8, read_buf[0..n], payload)) return error.ReadMismatch;

    const seal_list: [2]memfd.FileSeal = .{ .seal_shrink, .seal_grow };
    try mfd.addSeals(&seal_list);
    try mfd.addSeal(.seal_seal);

    const seals = try mfd.seals();
    if (!seals.contains(.seal_shrink) or !seals.contains(.seal_grow) or !seals.contains(.seal_seal)) {
        return error.SealsMismatch;
    }
    if (seals.len() != 3) return error.SealsLenMismatch;

    // Further sealing must fail once seal_seal is applied
    let add_failed = false;
    mfd.addSeal(.seal_write) catch {
        add_failed = true;
    };
    if (!add_failed) return error.ExpectedAddSealFailure;

    print("testPkgMemfd: ALL PASSED\n");
}

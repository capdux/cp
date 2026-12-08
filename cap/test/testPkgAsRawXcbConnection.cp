import * as xcb from "../../packages/as-raw-xcb-connection/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    let dummy: u64 = 0x12345678;
    const raw: *xcb.xcb_connection_t = unsafe { @ptrCast(&dummy) };

    const valid = xcb.ValidConnection.init(raw);
    if (!xcb.supportsAsRawXcbConnection(xcb.ValidConnection)) return error.SupportsCheckFailed;
    if (xcb.supportsAsRawXcbConnection(u32)) return error.NegativeSupportsFailed;

    const extracted = xcb.asRawXcbConnection(valid);
    const same = unsafe { @intFromPtr(extracted) == @intFromPtr(raw) };
    if (!same) return error.ExtractMismatch;

    const borrowed = xcb.BorrowedConnection.init(&valid);
    const extracted2 = xcb.asRawXcbConnection(borrowed);
    const same2 = unsafe { @intFromPtr(extracted2) == @intFromPtr(raw) };
    if (!same2) return error.BorrowedMismatch;

    const null_ptr: (*xcb.xcb_connection_t)? = null;
    const maybe_valid: xcb.ValidConnection? = xcb.ValidConnection.fromNullable(null_ptr) catch null;
    if (maybe_valid != null) return error.ExpectedNullErr;

    print("testPkgAsRawXcbConnection: ALL PASSED\n");
}

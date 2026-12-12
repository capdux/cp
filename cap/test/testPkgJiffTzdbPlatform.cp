const std = @import("std");
import * as jtp from "../../packages/jiff-tzdb-platform/src/index.cp";

fn main(): !void {
    if (!jtp.usesBundledTzdbByDefault(true, false)) return error.ExpectedWindowsBundled;
    if (!jtp.usesBundledTzdbByDefault(false, true)) return error.ExpectedWasmBundled;
    if (jtp.usesBundledTzdbByDefault(false, false)) return error.ExpectedUnixSystem;
    if (!std.mem.eql(u8, jtp.CRATE_VERSION, "1.0.0")) return error.WrongVersion;
    * = jtp.hostUsesBundledTzdb();
    std.debug.print("testPkgJiffTzdbPlatform: PASS\n", .{});
}

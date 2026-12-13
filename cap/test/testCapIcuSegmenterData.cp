// End-to-end native cdylib test for @cap/icu-segmenter-data (crates.io/icu_segmenter_data@2.4.0)
const std = @import("std");
import { hasBakedProvider, version } from "@cap/icu-segmenter-data";

pub fn main(): !void {
    try std.testing.expect(std.mem.startsWith(u8, version(), "icu_segmenter_data"));
    try std.testing.expect(hasBakedProvider());
    std.debug.print("testCapIcuSegmenterData: PASS\n", .{});
}

// End-to-end native cdylib test for @cap/icu-locale-data (crates.io/icu_locale_data@2.4.0)
const std = @import("std");
import { hasBakedProvider, version } from "@cap/icu-locale-data";

pub fn main(): !void {
    try std.testing.expect(std.mem.startsWith(u8, version(), "icu_locale_data"));
    try std.testing.expect(hasBakedProvider());
    std.debug.print("testCapIcuLocaleData: PASS\n", .{});
}

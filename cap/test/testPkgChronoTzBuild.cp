import * as ctb from "../../packages/chrono-tz-build/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Identifier conversion
    const id1 = try ctb.convertBadChars(alloc, "America/New_York");
    defer alloc.free(id1);
    if (!std.mem.eql(u8, id1, "America__New_York")) return error.Id1Mismatch;

    const id2 = try ctb.convertBadChars(alloc, "Etc/GMT-5");
    defer alloc.free(id2);
    if (!std.mem.eql(u8, id2, "Etc__GMTMinus5")) return error.Id2Mismatch;

    const id3 = try ctb.convertBadChars(alloc, "Etc/GMT+8");
    defer alloc.free(id3);
    if (!std.mem.eql(u8, id3, "Etc__GMTPlus8")) return error.Id3Mismatch;

    const id4 = try ctb.convertBadChars(alloc, "America/Port-au-Prince");
    defer alloc.free(id4);
    if (!std.mem.eql(u8, id4, "America__PortauPrince")) return error.Id4Mismatch;

    // 2. Offset parsing & formatting
    if ((try ctb.parseOffsetSeconds("-5:00")) != -18000) return error.OffsetParseFailed;
    if ((try ctb.parseOffsetSeconds("+05:30")) != 19800) return error.OffsetPosFailed;
    const norm = try ctb.normalizeOffsetString(alloc, "-5:30");
    defer alloc.free(norm);
    if (!std.mem.eql(u8, norm, "-05:30")) return error.NormOffsetFailed;

    // 3. Parse tzdb & codegen
    let tbl = ctb.TzTable.init(alloc, "2025a");
    defer tbl.deinit();
    const tzdb =
        \\# Sample IANA tzdb
        \\Zone America/New_York -5:00 US E%sT
        \\Zone Europe/London 0:00 EU GMT/BST
        \\Zone Asia/Tokyo 9:00 - JST
        \\Link America/New_York US/Eastern
    ;
    try tbl.parseTzdbText(tzdb);
    try ctb.validateLinks(&tbl);
    if (tbl.totalZoneCount() != 4) return error.ZoneCountMismatch;
    if (tbl.resolveZone("US/Eastern") == null) return error.LinkResolveFailed;

    const regions = try ctb.extractTopLevelRegions(alloc, &tbl);
    defer alloc.free(regions);
    if (regions.len != 3) return error.RegionCountMismatch;

    const gen = try tbl.generateTimezoneSource(alloc, true);
    defer alloc.free(gen);
    if (std.mem.indexOf(u8, gen, "America__New_York") == null) return error.CodegenMissingZone;
    if (std.mem.indexOf(u8, gen, "TZ_VARIANTS_LEN: usize = 4;") == null) return error.CodegenCountMismatch;

    print("testPkgChronoTzBuild: ALL PASSED\n");
}

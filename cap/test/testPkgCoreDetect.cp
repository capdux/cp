import * as cd from "../../packages/core-detect/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    if (cd.isHostX86()) {
        if (!cd.isX86FeatureDetected("sse2")) return error.ExpectedSse2OnX86_64;
        if (!cd.checkFor(.sse2)) return error.CheckForSse2Failed;
        const vendor = cd.vendorString();
        if (vendor[0] == 0) return error.EmptyVendor;
    }
    if (cd.isX86FeatureDetected("nonexistent_feature")) return error.UnexpectedFeature;

    const names = try cd.detectedFeatureNames(alloc);
    defer alloc.free(names);
    if (cd.isHostX86() and names.len == 0) return error.ExpectedSomeFeatures;

    cd.resetCache();
    const snap = cd.cachedSnapshot();
    if (cd.isHostX86() and snap.countSet() == 0) return error.ExpectedCachedBits;

    print("testPkgCoreDetect: ALL PASSED\n");
}

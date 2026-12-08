import * as rec from "../../packages/recursive/src/index.cp";
import { print } from "cap:io";

fn computeSum(n: u64): u64 {
    if (n == 0) return 0;
    return n + rec.maybeGrow(u64, n - 1, &computeSum);
}

pub fn main() !void {
    if (rec.getMinimumStackSize() != 128 * 1024) return error.DefaultMinMismatch;
    if (rec.getStackAllocationSize() != 2 * 1024 * 1024) return error.DefaultAllocMismatch;

    rec.setMinimumStackSize(64 * 1024);
    rec.setStackAllocationSize(4 * 1024 * 1024);
    if (rec.getMinimumStackSize() != 64 * 1024) return error.SetMinFailed;
    if (rec.getStackAllocationSize() != 4 * 1024 * 1024) return error.SetAllocFailed;
    rec.resetDefaults();

    if (computeSum(100) != 5050) return error.RecursiveSumFailed;

    let guard = rec.RecursionGuard.withLimit(2);
    try guard.enter();
    try guard.enter();
    let overflowed = false;
    guard.enter() catch {
        overflowed = true;
    };
    if (!overflowed) return error.ExpectedOverflow;
    guard.leave();
    try guard.enter();

    print("testPkgRecursive: ALL PASSED\n");
}

import * as mv from "../../packages/multiversion-no-op/src/index.cp";
import { print } from "cap:io";

fn compute(x: i32): i32 {
    return x * 3 + 1;
}

pub fn main() !void {
    if (mv.isDynamicDispatchActive()) return error.ShouldBeNoOp;
    if (mv.dispatch(i32, @as(i32, 10), &compute) != 31) return error.DispatchFailed;
    const targets: [1]mv.TargetSpec = .{ mv.TargetSpec.portable() };
    if (mv.multiversion(i32, &targets, @as(i32, 5), &compute) != 16) return error.MultiversionFailed;
    print("testPkgMultiversionNoOp: ALL PASSED\n");
}

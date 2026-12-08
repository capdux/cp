import * as ed from "../../packages/errno-dragonfly/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    let loc = ed.errnoLocation();
    loc.* = 0;
    if (loc.* != 0) return error.ErrnoWriteFailed;
    print("testPkgErrnoDragonfly: ALL PASSED\n");
}

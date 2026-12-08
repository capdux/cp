import * as ap from "../../packages/atomic-polyfill/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    let flag = ap.AtomicBool.init(false);
    if (flag.load(.seq_cst)) return error.InitBoolMismatch;
    if (!ap.atomicAcquireFlag(&flag)) return error.AcquireFailed;
    if (ap.atomicAcquireFlag(&flag)) return error.DoubleAcquire;
    ap.atomicReleaseFlag(&flag);
    if (flag.load(.acquire)) return error.ReleaseFailed;

    let counter = ap.AtomicU32.init(10);
    if (counter.fetchAdd(5, .seq_cst) != 10) return error.FetchAddMismatch;
    if (counter.fetchSub(3, .seq_cst) != 15) return error.FetchSubMismatch;
    if (counter.fetchMax(20, .seq_cst) != 12) return error.FetchMaxMismatch;
    if (counter.fetchMin(8, .seq_cst) != 20) return error.FetchMinMismatch;
    if (counter.load(.seq_cst) != 8) return error.FinalCounterMismatch;

    let bits = ap.AtomicU32.init(0);
    if (ap.atomicBitSetU32(&bits, 3, .seq_cst)) return error.BitWasSet;
    if (!ap.atomicBitSetU32(&bits, 3, .seq_cst)) return error.BitNotSet;
    if (!ap.atomicBitClearU32(&bits, 3, .seq_cst)) return error.BitClearFailed;

    let v1: u32 = 11;
    let v2: u32 = 22;
    let aptr = ap.AtomicPtr(u32).init(&v1);
    const cas = aptr.compareExchange(&v1, &v2, .seq_cst, .seq_cst);
    if (!cas.isOk() or aptr.load(.seq_cst).?.* != 22) return error.AtomicPtrFailed;

    ap.fence(.seq_cst);
    ap.compilerFence(.seq_cst);
    ap.spinLoopHint();

    print("testPkgAtomicPolyfill: ALL PASSED\n");
}

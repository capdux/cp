import * as vte_gen from "../../packages/vte-generate-state-changes/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    const p = vte_gen.pack(3, 5);
    if (vte_gen.unpackState(p) != 3 or vte_gen.unpackAction(p) != 5) return error.PackMismatch;

    const rules: [2]vte_gen.StateChangeRule = .{
        vte_gen.StateChangeRule.range(0, 0x20, 0x7f, 0, 1),
        vte_gen.StateChangeRule.single(0, 0x1b, 2, 0),
    };
    const tbl = try vte_gen.generateStateChanges(&rules);
    if (vte_gen.unpackAction(vte_gen.lookup(&tbl, 0, 'A')) != 1) return error.RangeRuleFailed;
    if (vte_gen.unpackState(vte_gen.lookup(&tbl, 0, 0x1b)) != 2) return error.SingleRuleFailed;
    if (vte_gen.lookup(&tbl, 0, 0x00) != 0) return error.DefaultZeroFailed;

    const dsl =
        \\// Ground state transitions
        \\0: 0x20..=0x7f => (0, 2)
        \\0: 0x1b => (4, 0)
    ;
    const tbl2 = try vte_gen.parseStateChangesDsl(dsl);
    if (vte_gen.unpackAction(vte_gen.lookup(&tbl2, 0, 'z')) != 2) return error.DslRangeFailed;
    if (vte_gen.unpackState(vte_gen.lookup(&tbl2, 0, 0x1b)) != 4) return error.DslSingleFailed;

    print("testPkgVteGenerateStateChanges: ALL PASSED\n");
}

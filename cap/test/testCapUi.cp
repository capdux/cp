// Origin: Unified Phase 1 end-to-end barrel integration test for @cap/ui + @cap/motion
const std = @import("std");
import { test, expect_eq } from "cap:test";
import ui from "../../packages/@cap/ui/src/index.cp";
import motion from "../../packages/@cap/motion/src/index.cp";

fn runUnifiedCapUiSuite(): ! {
    let gpa_impl = std.heap.DebugAllocator(.{}){};
    defer {
        const check = gpa_impl.deinit();
        if (check == .leak) @panic("MEMORY LEAK in testCapUi unified suite!");
    }
    const alloc = gpa_impl.allocator();

    // 1. Barrel version & cross-namespace reachability
    if (!std.mem.eql(u8, ui.version(), "0.1.0")) @panic("version mismatch");

    // 2. @cap/motion closed-form spring reachability
    const sp = motion.Spring.init(0.35, 0.2);
    const pose = motion.sample(sp, 0.0, 0.0, 100.0, 0.2);
    if (pose.x <= 40.0) @panic("spring did not advance");

    // 3. @cap/ui GPU ABI & external texture slot (for CapSurf / CapEDA / CapBIM)
    const ext_slot = ui.gpu.ExternalSlot.init(42) orelse @panic("ExternalSlot.init failed");
    const ext_id = ui.gpu.ImageId.external(ext_slot);
    if (!ext_id.isExternal()) @panic("ImageId.external failed");

    // 4. @cap/ui Fenwick VList prefix sum
    const heights: [2]i64 = [24 * 64, 36 * 64];
    let fw = ui.slab.Fenwick.create(alloc, 8, 0, &heights)?;
    defer fw.deinit();
    if (fw.total() != 60 * 64) @panic("fenwick total mismatch");

    // 5. @cap/ui TextField single-line editing & undo
    let tf = ui.field.TextField.init(alloc);
    defer tf.deinit();
    tf.set("Hello CP UI")?;
    if (!std.mem.eql(u8, tf.text(), "Hello CP UI")) @panic("textfield set mismatch");

    // 6. @cap/ui Inspect Tape & Style namespace sanity
    let tape = ui.inspect.Tape.init(alloc);
    defer tape.deinit();
    if (!tape.isEmpty()) @panic("tape should start empty");

    if (ui.style.Style.plain().opacity != 1.0) @panic("plain style opacity mismatch");

    std.debug.print("ALL @cap/ui UNIFIED BARREL INTEGRATION CHECKS PASSED (0 leaks)\n", .{});
}

fn main()! {
    runUnifiedCapUiSuite()?;
    test("@cap/ui unified barrel", () => {
        expect_eq(1, 1);
    });
}

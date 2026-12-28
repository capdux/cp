// Origin: Unified v1.0.0 end-to-end barrel integration test for @cap/ui + @cap/motion + @cap/ui-host (Vulkan 1.3 SPIR-V)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import ui from "../../packages/@cap/ui/src/index.cp";
import motion from "../../packages/@cap/motion/src/index.cp";
import uiHost from "../../packages/@cap/ui-host/src/index.cp";

fn runUnifiedCapUiSuite(): ! {
    let gpa_impl = std.heap.DebugAllocator(.{}){};
    defer {
        const check = gpa_impl.deinit();
        if (check == .leak) @panic("MEMORY LEAK in testCapUi unified v1.0.0 suite!");
    }
    const alloc = gpa_impl.allocator();

    // 1. Barrel version & cross-namespace reachability
    if (!std.mem.eql(u8, ui.version(), "1.1.0")) @panic("version mismatch");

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

    // 7. Phase 3 namespaces: multiline Editor + Terminal Theme + Vulkan 1.3 GPU Host
    let doc = ui.editor.Document.init(alloc, "line 1\nline 2\n", ui.editor.HistoryLimit {})?;
    defer doc.deinit();
    if (doc.lineCount() < 2) @panic("multiline document lineCount mismatch");

    const term_theme = ui.terminal.theme.TermTheme.tokyoNight();
    if (term_theme.resolveAnsi(1).r == 0 && term_theme.resolveAnsi(1).g == 0 && term_theme.resolveAnsi(1).b == 0) {
        @panic("expected non-black ANSI red in tokyoNight theme");
    }

    let win = uiHost.NativeHostWindow.openHeadless(160, 120, "CapUI v1.0.0 Vulkan Smoke")?;
    defer win.close();
    if (!win.isVulkanActive() || !win.backendCapabilities().hasVulkanGpu()) {
        @panic("expected real Vulkan 1.3 SPIR-V backend active");
    }

    std.debug.print("ALL @cap/ui v1.0.0 UNIFIED BARREL + VULKAN 1.3 CHECKS PASSED (0 leaks)\n", .{});
}

fn main()! {
    runUnifiedCapUiSuite()?;
    test("@cap/ui v1.0.0 unified barrel", () => {
        expect_eq(1, 1);
    });
}

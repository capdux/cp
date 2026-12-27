// Integration & Strict-RAII verification test for @cap/rvt v0.1.0 and @cap/bimcraft v0.1.0.
import { test, expect_eq } from "cap:test";
import { exists } from "cap:fs";
import rvt from "../../packages/@cap/rvt/src/index.cp";
import bimcraft from "../../packages/@cap/bimcraft/src/index.cp";

fn runRvtAndBimcraftWorkerTests()! {
    const alloc = std.testing.allocator;

    // 1. Live subprocess execution via @cap/rvt runWorkerWithTimeout
    const echo_argv: [2][]const u8 = [ "echo", "cap-rvt-ok" ];
    let r_echo = rvt.runWorkerWithTimeout(alloc, &echo_argv, 5)?;
    defer r_echo.deinit();
    expect_eq(r_echo.ok(), true);
    expect_eq(std.mem.indexOf(u8, r_echo.stdout.asSlice(), "cap-rvt-ok") != null, true);

    // 2. Live execution against CapBIM's prebuilt /data/dev/capbim/bin/rvt-info if present
    if (exists("/data/dev/capbim/bin/rvt-info")) {
        let client = rvt.RvtClient.init(alloc, "/data/dev/capbim/bin", 10)?;
        defer client.deinit();
        let ver = client.version(alloc)?;
        defer ver.deinit();
        expect_eq(ver.ok(), true);
    }

    // 3. @cap/bimcraft client construction & timeout enforcement test
    let bc = bimcraft.BimcraftClient.init(alloc, "/bin/echo", 5)?;
    defer bc.deinit();
    let ver_bc = bc.version(alloc)?;
    defer ver_bc.deinit();
    expect_eq(ver_bc.ok(), true);
    expect_eq(ver_bc.stdout.asSlice().len > 0, true);

    // 4. Timeout enforcement marks timed_out=true cleanly with 0 leaks
    const sleep_argv: [2][]const u8 = [ "sleep", "5" ];
    let r_to = bimcraft.runWorkerWithTimeout(alloc, &sleep_argv, 1)?;
    defer r_to.deinit();
    expect_eq(r_to.ok(), false);
    expect_eq(r_to.timed_out, true);
}

test("@cap/rvt and @cap/bimcraft isolated OS worker tests", fn()! {
    runRvtAndBimcraftWorkerTests()?;
});

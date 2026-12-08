// Comprehensive tests for packages/gix-submodule (crates.io/gix-submodule@0.37.0)
const std = @import("std");
import { File as ConfigFile } from "../../packages/gix-config/src/index.cp";
import {
    File,
    SubmoduleFile,
    Ignore,
    FetchRecurse,
    Branch,
    Update,
    IsActivePlatform,
} from "../../packages/gix-submodule/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testConfigValueParsers(alloc: std.mem.Allocator): !void {
    try assertTrue(Ignore.parse("all").? == Ignore.all);
    try assertTrue(Ignore.parse("dirty").? == Ignore.dirty);
    try assertTrue(Ignore.parse("untracked").? == Ignore.untracked);
    try assertTrue(Ignore.parse("none").? == Ignore.none);
    try assertTrue(Ignore.parse("bogus") == null);

    try assertTrue((try FetchRecurse.fromBoolOrRaw(true, null)).? == FetchRecurse.always);
    try assertTrue((try FetchRecurse.fromBoolOrRaw(false, null)).? == FetchRecurse.never);
    try assertTrue((try FetchRecurse.fromBoolOrRaw(null, "on-demand")).? == FetchRecurse.on_demand);

    let b_cur = try Branch.parse(alloc, ".");
    defer b_cur.deinit(alloc);
    try assertTrue(b_cur == .current_in_superproject);

    let b_main = try Branch.parse(alloc, "main");
    defer b_main.deinit(alloc);
    switch (b_main) {
        .name => |n| try assertEqStr(n, "main"),
        .current_in_superproject => return error.TestAssertionFailed,
    }

    let u_cmd = try Update.parse(alloc, "!./sync.sh");
    defer u_cmd.deinit(alloc);
    try assertTrue(u_cmd.isCommand());
}

fn testGitmodulesParsingOverridesAndSecurity(alloc: std.mem.Allocator): !void {
    const gitmodules =
        "[submodule \"alpha\"]\n" ++
        "    path = libs/alpha\n" ++
        "    url = https://example.com/alpha.git\n" ++
        "    branch = main\n" ++
        "    ignore = dirty\n" ++
        "    fetchRecurseSubmodules = on-demand\n" ++
        "    shallow = true\n" ++
        "    update = rebase\n" ++
        "[submodule \"beta\"]\n" ++
        "    path = libs/beta\n" ++
        "    url = ../beta.git\n" ++
        "    update = !evil_shared_cmd\n" ++
        "[submodule \"badpath\"]\n" ++
        "    path = ../../outside\n";

    const super_cfg_bytes =
        "[submodule \"alpha\"]\n" ++
        "    url = https://mirror.example.com/alpha.git\n" ++
        "    update = !local_trusted_script\n" ++
        "    active = true\n" ++
        "[submodule \"beta\"]\n" ++
        "    active = false\n" ++
        "[submodule]\n" ++
        "    active = .\n";

    let super_res = ConfigFile.fromStr(alloc, super_cfg_bytes);
    try assertTrue(super_res.isOk());
    let super_cfg = super_res.file.?;
    defer super_cfg.deinit();

    let mf = try File.fromBytes(alloc, gitmodules, ".gitmodules", &super_cfg);
    defer mf.deinit();

    try assertEqStr(mf.configPath().?, ".gitmodules");

    let names = try mf.names();
    defer {
        for (n of names.items) alloc.free(n);
        names.deinit(alloc);
    }
    try assertTrue(names.items.len == 3);

    const p_alpha = try mf.path("alpha");
    defer alloc.free(p_alpha);
    try assertEqStr(p_alpha, "libs/alpha");

    const found_name = (try mf.nameByPath("libs/beta")).?;
    defer alloc.free(found_name);
    try assertEqStr(found_name, "beta");

    // Overridden URL
    let u_alpha = try mf.url("alpha");
    defer u_alpha.deinit(alloc);
    try assertEqStr(u_alpha.host.?, "mirror.example.com");

    // Overridden !command is allowed for alpha
    let upd_alpha = (try mf.update("alpha")).?;
    defer upd_alpha.deinit(alloc);
    try assertTrue(upd_alpha.isCommand());

    // Shared !command in .gitmodules (without override) MUST be rejected for beta
    let rejected_cmd = false;
    * = mf.update("beta") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "SharedUpdateCommandDisallowed")) rejected_cmd = true;
    };
    try assertTrue(rejected_cmd);

    // Path escaping worktree MUST be rejected
    let rejected_path = false;
    * = mf.path("badpath") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "PathOutsideWorktree")) rejected_path = true;
    };
    try assertTrue(rejected_path);

    // Ignore / FetchRecurse / Shallow / Branch
    try assertTrue((try mf.ignore("alpha")).? == Ignore.dirty);
    try assertTrue((try mf.fetchRecurse("alpha")).? == FetchRecurse.on_demand);
    try assertTrue((try mf.shallow("alpha")).? == true);
    let br = (try mf.branch("alpha")).?;
    defer br.deinit(alloc);
    switch (br) {
        .name => |n| try assertEqStr(n, "main"),
        .current_in_superproject => return error.TestAssertionFailed,
    }

    // Active platform evaluation
    let platform = try mf.isActivePlatform(&super_cfg);
    defer platform.deinit();
    try assertTrue(try platform.isActive(&super_cfg, "alpha"));
    try assertTrue(!(try platform.isActive(&super_cfg, "beta")));
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testConfigValueParsers(alloc);
    try testGitmodulesParsingOverridesAndSecurity(alloc);
    std.debug.print("PASS: testPkgGixSubmodule\n", .{});
}

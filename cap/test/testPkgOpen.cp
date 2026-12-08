import {
    OpenError,
    PlatformKind,
    ExitStatusPolicy,
    OpenCommand,
    CommandList,
    POWERSHELL_SCRIPT,
    DESKTOP_LAUNCHERS,
    drvfsPath,
    interopPath,
    wslenvWithTarget,
    wslCommandWithDistro,
    unixOptionSafePath,
    unixCommandsEx,
    isExplorerOption,
    windowsOptionSafePath,
    windowsCommandsEx,
    macosCommands,
    macosWithCommand,
    haikuCommands,
    redoxCommands,
    iosCommands,
    commandsForPlatform,
    withCommandForPlatform,
    with,
    withDetached,
    tryLaunchers,
} from "../../packages/open/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Unix option-injection protection for dash-leading paths
    {
        let cmds = try unixCommandsEx(alloc, "--load-modules=/tmp/bad.so", false, null, null);
        defer cmds.deinit();
        try std.testing.expectEqual(@as(usize, DESKTOP_LAUNCHERS.len), cmds.len);

        // xdg-open: no `--`, prefixed with `./`
        try std.testing.expectEqualStrings("xdg-open", cmds.items[0].getProgram());
        try std.testing.expectEqualStrings("./--load-modules=/tmp/bad.so", cmds.items[0].getArg(0).?);

        // gio open: no `--`, prefixed with `./`
        try std.testing.expectEqualStrings("gio", cmds.items[1].getProgram());
        try std.testing.expectEqualStrings("open", cmds.items[1].getArg(0).?);
        try std.testing.expectEqualStrings("./--load-modules=/tmp/bad.so", cmds.items[1].getArg(1).?);

        // kde-open6: supports `--`, path unchanged
        try std.testing.expectEqualStrings("kde-open6", cmds.items[3].getProgram());
        try std.testing.expectEqualStrings("--", cmds.items[3].getArg(0).?);
        try std.testing.expectEqualStrings("--load-modules=/tmp/bad.so", cmds.items[3].getArg(1).?);
    }

    // 2. WSL drvfs + interop path translation & WSLENV forwarding
    {
        const p1 = (try drvfsPath(alloc, "/mnt/c/Users/alice/doc.pdf")).?;
        defer alloc.free(p1);
        try std.testing.expectEqualStrings("C:\\Users\\alice\\doc.pdf", p1);

        const p2 = (try drvfsPath(alloc, "/mnt/d")).?;
        defer alloc.free(p2);
        try std.testing.expectEqualStrings("D:\\", p2);

        try std.testing.expect((try drvfsPath(alloc, "/home/alice/doc.pdf")) == null);

        const p3 = try interopPath(alloc, "/home/alice/doc.pdf", "Ubuntu");
        defer alloc.free(p3);
        try std.testing.expectEqualStrings("\\\\wsl$\\Ubuntu\\home\\alice\\doc.pdf", p3);

        const wenv = try wslenvWithTarget(alloc, "FOO/p");
        defer alloc.free(wenv);
        try std.testing.expectEqualStrings("OPEN_RS_TARGET:FOO/p", wenv);

        let wcmd = try wslCommandWithDistro(alloc, "https://example.com/a'b;c", "Ubuntu", null);
        defer wcmd.deinit();
        try std.testing.expectEqualStrings("powershell.exe", wcmd.getProgram());
        try std.testing.expectEqualStrings(POWERSHELL_SCRIPT, wcmd.getArg(3).?);
        try std.testing.expectEqualStrings("https://example.com/a'b;c", wcmd.getEnv("OPEN_RS_TARGET").?);
        try std.testing.expectEqualStrings("OPEN_RS_TARGET", wcmd.getEnv("WSLENV").?);
    }

    // 3. Windows Explorer option protection + Wine + macOS/Haiku/Redox/iOS builders
    {
        try std.testing.expect(isExplorerOption("/e"));
        try std.testing.expect(isExplorerOption("/SEPARATE"));
        try std.testing.expect(isExplorerOption("/select,C:\\Windows"));
        try std.testing.expect(!isExplorerOption("C:\\Users\\test.pdf"));

        let wcmds = try windowsCommandsEx(alloc, "/select,C:\\foo", true);
        defer wcmds.deinit();
        try std.testing.expectEqual(@as(usize, 3), wcmds.len);
        try std.testing.expectEqualStrings("winebrowser", wcmds.items[0].getProgram());
        try std.testing.expectEqualStrings("powershell.exe", wcmds.items[1].getProgram());
        try std.testing.expectEqualStrings("explorer.exe", wcmds.items[2].getProgram());
        try std.testing.expectEqualStrings(".\\/select,C:\\foo", wcmds.items[2].getArg(0).?);

        let mcmds = try macosCommands(alloc, "-aCalculator");
        defer mcmds.deinit();
        try std.testing.expectEqualStrings("/usr/bin/open", mcmds.items[0].getProgram());
        try std.testing.expectEqualStrings("--", mcmds.items[0].getArg(0).?);
        try std.testing.expectEqualStrings("-aCalculator", mcmds.items[0].getArg(1).?);

        let mw = try macosWithCommand(alloc, "-aCalculator", "Preview");
        defer mw.deinit();
        try std.testing.expectEqualStrings("-a", mw.getArg(0).?);
        try std.testing.expectEqualStrings("Preview", mw.getArg(1).?);
        try std.testing.expectEqualStrings("--", mw.getArg(2).?);

        let hcmds = try commandsForPlatform(alloc, PlatformKind.Haiku, "doc.txt");
        defer hcmds.deinit();
        try std.testing.expectEqualStrings("open", hcmds.items[0].getProgram());

        let rcmds = try commandsForPlatform(alloc, PlatformKind.Redox, "doc.txt");
        defer rcmds.deinit();
        try std.testing.expectEqualStrings("launcher", rcmds.items[0].getProgram());

        let icmds = try commandsForPlatform(alloc, PlatformKind.Ios, "https://example.com");
        defer icmds.deinit();
        try std.testing.expectEqualStrings("uiopen", icmds.items[0].getProgram());
    }

    // 4. Real POSIX execution: `with` using `/bin/true` and fallback in `tryLaunchers`
    {
        try with(alloc, "ignored-arg", "/bin/true");
        try withDetached(alloc, "ignored-arg", "/bin/true");

        // Fallback chain: nonexistent launcher -> /bin/false (RetryOnFailure) -> /bin/true (succeeds!)
        let list = CommandList.init();
        defer list.deinit();
        let c1 = try OpenCommand.init(alloc, "/nonexistent_open_rs_launcher_9999");
        c1.setExitPolicy(ExitStatusPolicy.RetryOnFailure);
        try list.push(c1);
        let c2 = try OpenCommand.init(alloc, "/bin/false");
        c2.setExitPolicy(ExitStatusPolicy.RetryOnFailure);
        try list.push(c2);
        let c3 = try OpenCommand.init(alloc, "/bin/true");
        c3.setExitPolicy(ExitStatusPolicy.RetryOnFailure);
        try list.push(c3);
        try tryLaunchers(alloc, &list, false, 0);
    }
}

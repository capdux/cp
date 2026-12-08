// cap/test/testPkgGixCommand.cp — Comprehensive tests for `gix-command`
const std = @import("std");
import { expect, expect_eq } from "cap:test";
import {
    prepare,
    commandLine,
    arguments,
    parseShebang,
    isBareCommand,
    splitPaths,
    preventFurtherPathLookup,
    Context,
    Stdio,
} from "gix-command";

fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. POSIX shell command-line parsing (quotes, escapes, env assignments, comments)
    {
        let out = commandLine(alloc, "FOO=bar BAZ='hello world' git commit -m \"fix \\\"bug\\\"\" # trailing comment")?;
        defer out.deinit(alloc);
        expect_eq(out.env.items.len, 2);
        expect(std.mem.eql(u8, out.env.items[0].key, "FOO"));
        expect(std.mem.eql(u8, out.env.items[0].value, "bar"));
        expect(std.mem.eql(u8, out.env.items[1].key, "BAZ"));
        expect(std.mem.eql(u8, out.env.items[1].value, "hello world"));
        expect(std.mem.eql(u8, out.command, "git"));
        expect_eq(out.args.items.len, 3);
        expect(std.mem.eql(u8, out.args.items[0], "commit"));
        expect(std.mem.eql(u8, out.args.items[1], "-m"));
        expect(std.mem.eql(u8, out.args.items[2], "fix \"bug\""));
    }

    // 2. Parse error cases
    {
        expect(commandLine(alloc, "FOO=1") == error.MissingCommand);
        expect(commandLine(alloc, "echo 'unterminated") == error.MissingClosingQuote);
        expect(commandLine(alloc, "echo \\") == error.MissingEscapedByte);
    }

    // 3. Shebang parsing
    {
        const sb_opt = parseShebang(alloc, "#!/usr/bin/env python3 -u\nprint('hi')\n")?;
        expect(sb_opt != null);
        let sb = sb_opt.?;
        defer sb.deinit(alloc);
        expect(std.mem.eql(u8, sb.interpreter, "/usr/bin/env"));
        expect_eq(sb.args.items.len, 2);
        expect(std.mem.eql(u8, sb.args.items[0], "python3"));
        expect(std.mem.eql(u8, sb.args.items[1], "-u"));

        expect((parseShebang(alloc, "not a shebang\n")?) == null);
    }

    // 4. PATH helpers
    {
        expect(isBareCommand("git"));
        expect(!isBareCommand("/usr/bin/git"));
        expect(!isBareCommand("dir\\git.exe"));
        let paths = splitPaths(alloc, ":/usr/bin::/bin:", ':')?;
        defer paths.deinit(alloc);
        expect_eq(paths.items.len, 2);
        expect(std.mem.eql(u8, paths.items[0], "/usr/bin"));
        expect(std.mem.eql(u8, paths.items[1], "/bin"));

        const prevented = preventFurtherPathLookup(alloc, "missing", "/usr/bin:/bin", ':')?;
        expect(std.mem.eql(u8, prevented, "/usr/bin/missing"));
    }

    // 5. Prepare builder: shell detection, quoting, "$@" injection, manual splitting, Context env
    {
        let p = prepare("my prog");
        defer p.deinit(alloc);
        * = p.commandMayBeShellScriptDisallowManualArgumentSplitting().withQuotedCommand();
        * = p.arg(alloc, "arg1")?;
        * = p.withContext(Context{
            .git_dir = "/repo/.git",
            .worktree_dir = "/repo",
            .no_replace_objects = true,
            .glob_pathspecs = false,
            .stderr = false,
        });
        let spec = p.toCommandSpec(alloc)?;
        defer spec.deinit(alloc);
        expect(std.mem.eql(u8, spec.program, "sh"));
        expect(std.mem.eql(u8, spec.argv.items[1], "-c"));
        expect(std.mem.eql(u8, spec.argv.items[2], "'my prog' \"$@\""));
        expect(std.mem.eql(u8, spec.argv.items[3], "sh"));
        expect(std.mem.eql(u8, spec.argv.items[4], "arg1"));
        expect(std.mem.eql(u8, spec.getEnv("GIT_DIR").?, "/repo/.git"));
        expect(std.mem.eql(u8, spec.getEnv("GIT_WORK_TREE").?, "/repo"));
        expect(std.mem.eql(u8, spec.getEnv("GIT_NO_REPLACE_OBJECTS").?, "1"));
        expect(std.mem.eql(u8, spec.getEnv("GIT_NOGLOB_PATHSPECS").?, "1"));
        expect(spec.stderr == Stdio.Null);
    }

    // 6. Manual argument splitting with inline env
    {
        let p = prepare("KEY=val echo hello");
        defer p.deinit(alloc);
        * = p.commandMayBeShellScriptAllowManualArgumentSplitting();
        let spec = p.toCommandSpec(alloc)?;
        defer spec.deinit(alloc);
        expect(std.mem.eql(u8, spec.program, "echo"));
        expect(std.mem.eql(u8, spec.argv.items[1], "hello"));
        expect(std.mem.eql(u8, spec.getEnv("KEY").?, "val"));
    }

    // 7. Live process spawn test (`true`)
    {
        let io_impl = std.Io.Threaded.init(std.heap.page_allocator, .{});
        defer io_impl.deinit();
        const io = io_impl.io();

        let p = prepare("true");
        defer p.deinit(alloc);
        let child = p.spawn(alloc, io)?;
        const term = child.wait(io)?;
        expect(term == .exited && term.exited == 0);
    }
}

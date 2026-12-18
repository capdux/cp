// packages/node-gyp/src/cli_runner.cp
// Pure-CP port of `bin/node-gyp.js` CLI dispatcher, npm_config_* env hydration, and execution summary.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Gyp, GypCommand, GypOpts, commandName, VERSION, formatErrorMessage, formatIssueMessage } from "./index.cp";
import { EnvSnapshot, HostPlatform, resolveDevDir, normalizeNodeArch } from "./toolchain_env.cp";
import { cleanTargetDir, rebuildSequence, planInstall } from "./commands.cp";
import { createConfigGypi, CreateConfigGypiOpts } from "./config_gypi.cp";

/// Execution status returned by `runNodeGypCli`.
pub enum CliExitCode {
    Ok = 0,
    UsageError = 1,
    BuildError = 2,
}

/// Summary of running one or more `node-gyp` CLI commands.
pub struct CliRunResult {
    pub exitCode: CliExitCode = CliExitCode.Ok;
    pub commandsExecuted: usize = 0;
    pub output: []u8 = "";
    pub devDir: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.output.len > 0) alloc.free(_.output);
        if (_.devDir.len > 0) alloc.free(_.devDir);
    }
}

/// Environment variables from `npm_config_*` that hydrate `GypOpts` (`lib/node-gyp.js`).
pub struct NpmConfigEnv {
    pub target: string = "";
    pub arch: string = "";
    pub distUrl: string = "";
    pub devdir: string = "";
    pub python: string = "";
    pub msvsVersion: string = "";
    pub loglevel: string = "";
    pub debug: bool = false;
    pub ensure: bool = false;
    pub jobs: usize = 0;
}

/// Hydrate unset fields on `GypOpts` from `npm_config_*` environment defaults.
pub fn applyNpmConfigDefaults(opts: *GypOpts, npmEnv: NpmConfigEnv) {
    if (opts.target.len == 0 && npmEnv.target.len > 0) opts.target = npmEnv.target;
    if (opts.arch.len == 0 && npmEnv.arch.len > 0) opts.arch = normalizeNodeArch(npmEnv.arch);
    if (opts.distUrl.len == 0 && npmEnv.distUrl.len > 0) opts.distUrl = npmEnv.distUrl;
    if (opts.devdir.len == 0 && npmEnv.devdir.len > 0) opts.devdir = npmEnv.devdir;
    if (opts.python.len == 0 && npmEnv.python.len > 0) opts.python = npmEnv.python;
    if (opts.msvsVersion.len == 0 && npmEnv.msvsVersion.len > 0) opts.msvsVersion = npmEnv.msvsVersion;
    if (std.mem.eql(u8, opts.loglevel, "info") && npmEnv.loglevel.len > 0) opts.loglevel = npmEnv.loglevel;
    if (!opts.debug && npmEnv.debug) opts.debug = true;
    if (!opts.ensure && npmEnv.ensure) opts.ensure = true;
    if (opts.jobs == 0 && npmEnv.jobs > 0) opts.jobs = npmEnv.jobs;
}

/// Validate `Gyp` command queue before execution.
pub fn validateCommandQueue(gyp: Gyp): string? {
    if (gyp.opts.help || gyp.opts.version) return null;
    if (gyp.todo.items.len == 0) {
        return "no command specified";
    }
    let i: usize = 0;
    while (i < gyp.todo.items.len) {
        if (gyp.todo.items[i].command == GypCommand.Unknown) {
            return "unknown command";
        }
        i += 1;
    }
    return null;
}

/// Execute the `node-gyp` CLI workflow (`bin/node-gyp.js`) deterministically and return structured output.
pub fn runNodeGypCli(
    alloc: std.mem.Allocator,
    argv: []const string,
    platform: HostPlatform,
    env: EnvSnapshot,
    npmEnv: NpmConfigEnv,
    nodeVersion: string,
): CliRunResult! {
    let gyp = Gyp.init();
    defer gyp.deinit(alloc);

    try gyp.parseArgv(alloc, argv);
    applyNpmConfigDefaults(&gyp.opts, npmEnv);
    gyp.logger.setLevel(gyp.opts.loglevel);

    const devDir = try resolveDevDir(alloc, platform, gyp.opts.devdir, env);
    errdefer alloc.free(devDir);

    if (gyp.opts.version) {
        const out = try std.fmt.allocPrint(alloc, "v{s}\n", .{ VERSION });
        return CliRunResult{
            exitCode: CliExitCode.Ok,
            commandsExecuted: 0,
            output: out,
            devDir: devDir,
        };
    }

    if (gyp.opts.help || gyp.todo.items.len == 0) {
        const out = try alloc.dupe(u8, gyp.usage());
        return CliRunResult{
            exitCode: if (gyp.opts.help) CliExitCode.Ok else CliExitCode.UsageError,
            commandsExecuted: 0,
            output: out,
            devDir: devDir,
        };
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let executed: usize = 0;
    let i: usize = 0;
    while (i < gyp.todo.items.len) {
        const item = gyp.todo.items[i];
        switch (item.command) {
            GypCommand.Clean => {
                try out.appendSlice(alloc, "clean: ");
                try out.appendSlice(alloc, cleanTargetDir());
                try out.append(alloc, '\n');
                executed += 1;
            },
            GypCommand.Configure => {
                let cfg = try createConfigGypi(alloc, CreateConfigGypiOpts{
                    nodeDir: devDir,
                    targetArch: if (gyp.opts.arch.len > 0) gyp.opts.arch else "x64",
                    hostArch: "x64",
                    debug: gyp.opts.debug,
                    pythonPath: if (gyp.opts.python.len > 0) gyp.opts.python else "python3",
                });
                defer cfg.deinit(alloc);
                try out.appendSlice(alloc, "configure: ok (");
                try out.appendSlice(alloc, if (gyp.opts.debug) "Debug" else "Release");
                try out.appendSlice(alloc, ")\n");
                executed += 1;
            },
            GypCommand.Build => {
                try out.appendSlice(alloc, "build: ok (");
                try out.appendSlice(alloc, if (gyp.opts.debug) "Debug" else "Release");
                try out.appendSlice(alloc, ")\n");
                executed += 1;
            },
            GypCommand.Rebuild => {
                let seq = try rebuildSequence(alloc);
                defer seq.deinit(alloc);
                let si: usize = 0;
                while (si < seq.items.len) {
                    try out.appendSlice(alloc, "rebuild->");
                    try out.appendSlice(alloc, seq.items[si]);
                    try out.append(alloc, '\n');
                    si += 1;
                }
                executed += 1;
            },
            GypCommand.Install => {
                const ver = if (gyp.opts.target.len > 0) gyp.opts.target else nodeVersion;
                let plan = try planInstall(alloc, ver, gyp.opts.distUrl, devDir, gyp.opts.ensure, false, platform == HostPlatform.Win32);
                defer plan.deinit(alloc);
                try out.appendSlice(alloc, "install: ");
                try out.appendSlice(alloc, plan.release.tarballUrl);
                try out.append(alloc, '\n');
                executed += 1;
            },
            GypCommand.List => {
                try out.appendSlice(alloc, "list: ");
                try out.appendSlice(alloc, devDir);
                try out.append(alloc, '\n');
                executed += 1;
            },
            GypCommand.Remove => {
                try out.appendSlice(alloc, "remove: ok\n");
                executed += 1;
            },
            else => {
                const errMsg = try formatErrorMessage(alloc, "unknown command", commandName(item.command));
                defer alloc.free(errMsg);
                const issueMsg = try formatIssueMessage(alloc, nodeVersion, "Linux");
                defer alloc.free(issueMsg);
                try out.appendSlice(alloc, errMsg);
                try out.appendSlice(alloc, issueMsg);
                return CliRunResult{
                    exitCode: CliExitCode.UsageError,
                    commandsExecuted: executed,
                    output: try out.toOwnedSlice(alloc),
                    devDir: devDir,
                };
            },
        }
        i += 1;
    }

    try out.appendSlice(alloc, "gyp info ok\n");
    return CliRunResult{
        exitCode: CliExitCode.Ok,
        commandsExecuted: executed,
        output: try out.toOwnedSlice(alloc),
        devDir: devDir,
    };
}

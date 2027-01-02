// Multi-step container exec script builder and output assertion helpers (src/core/containers/*/exec.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ExecCommand } from "./image.cp";
import { CmdWaitFor } from "./wait.cp";
import { DockerClient, ExecResult } from "./client.cp";

/// Helper for constructing shell-wrapped or direct `ExecCommand` instances.
pub struct ShellExecHelper {
    pub static fn shCommand(alloc: std.mem.Allocator, script: []const u8): ExecCommand! {
        const argv: [3][]const u8 = ["sh", "-c", script];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn bashCommand(alloc: std.mem.Allocator, script: []const u8): ExecCommand! {
        const argv: [3][]const u8 = ["bash", "-c", script];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn expectExitZero(alloc: std.mem.Allocator, args: []const []const u8): ExecCommand! {
        let cmd = ExecCommand.init(alloc, args)?;
        * = cmd.withCmdReadyCondition(CmdWaitFor.exitCode(0));
        return cmd;
    }
}

/// Summary of executing an ordered sequence of initialization commands inside a container.
pub struct ExecBatchReport {
    total_commands: usize = 0,
    succeeded: usize = 0,
    failed_index: usize? = null,
    last_exit_code: i64 = 0,

    pub fn allSucceeded(): bool {
        return _.failed_index == null && _.succeeded == _.total_commands;
    }
}

/// Runs a batch of `ExecCommand`s sequentially against a container, stopping on first non-zero exit.
pub struct ExecBatchRunner {
    commands: ManagedVec<ExecCommand> = ManagedVec<ExecCommand>.init(std.heap.page_allocator),

    pub static fn init(): ExecBatchRunner { return ExecBatchRunner{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.commands.items) c.deinit(alloc);
        _.commands.deinit();
    }

    pub fn add(*_, alloc: std.mem.Allocator, cmd: ExecCommand): !void {
        if (_.commands.buf.len == 0) _.commands.alloc = alloc;
        _.commands.push(cmd)?;
    }

    pub fn runAll(*_, alloc: std.mem.Allocator, client: *DockerClient, container_id: []const u8): ExecBatchReport! {
        let report = ExecBatchReport{ total_commands: _.commands.items.len };
        for (i of 0.._.commands.items.len) {
            let res = client.execCommand(alloc, container_id, &_.commands.items[i])?;
            defer res.deinit(alloc);
            report.last_exit_code = res.exitCode();
            if (res.isSuccess()) {
                report.succeeded += 1;
            } else {
                report.failed_index = i;
                return report;
            }
        }
        return report;
    }
}

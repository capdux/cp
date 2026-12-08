import { Jake } from "./jake.cp";
import { Program, JAKE_VERSION } from "./program.cp";
import { Loader } from "./loader.cp";
import { checkVersionMismatch } from "./api.cp";
import { absolutize } from "./file_utils.cp";
const std = @import("std");

pub struct CliRunResult {
    pub exit_code: u8 = 0,
    pub stdout: []u8 = "",
    pub stderr: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.stdout.len > 0) allocator.free(_.stdout);
        if (_.stderr.len > 0) allocator.free(_.stderr);
        _.stdout = "";
        _.stderr = "";
    }
}

/// Execute a full Jake CLI invocation (`--help`, `--version`, `--tasks`, `--autocomplete-tasks`,
/// or task execution) and capture structured stdout/stderr/exit_code.
pub fn runJakeCli(
    jake: *Jake,
    allocator: std.mem.Allocator,
    argv: []const []const u8,
    local_version: ([]const u8)?,
): !CliRunResult {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let err_out = std.ArrayList(u8).empty;
    errdefer err_out.deinit(allocator);

    if (lv := local_version) {
        if (warn_msg := try checkVersionMismatch(allocator, lv)) {
            defer allocator.free(warn_msg);
            try err_out.appendSlice(allocator, warn_msg);
            try err_out.append(allocator, '\n');
        }
    }

    jake.program.parseArgs(allocator, argv) catch {
        try err_out.appendSlice(allocator, "jake aborted: invalid CLI arguments\n");
        return CliRunResult{
            exit_code: 1,
            stdout: try out.toOwnedSlice(allocator),
            stderr: try err_out.toOwnedSlice(allocator),
        };
    };

    jake.logger.quiet = jake.program.opts.quiet;

    if (jake.program.opts.version) {
        const ver = try jake.program.formatVersion(allocator);
        defer allocator.free(ver);
        try out.appendSlice(allocator, ver);
        return CliRunResult{
            exit_code: 0,
            stdout: try out.toOwnedSlice(allocator),
            stderr: try err_out.toOwnedSlice(allocator),
        };
    }

    if (jake.program.opts.help) {
        const help = try jake.program.formatHelp(allocator);
        defer allocator.free(help);
        try out.appendSlice(allocator, help);
        return CliRunResult{
            exit_code: 0,
            stdout: try out.toOwnedSlice(allocator),
            stderr: try err_out.toOwnedSlice(allocator),
        };
    }

    if (jake.program.opts.list_tasks) {
        const list = try jake.formatTaskDescriptions(allocator, jake.program.opts.tasks_filter);
        defer allocator.free(list);
        try out.appendSlice(allocator, list);
        return CliRunResult{
            exit_code: 0,
            stdout: try out.toOwnedSlice(allocator),
            stderr: try err_out.toOwnedSlice(allocator),
        };
    }

    // Execute requested tasks in order
    for (tname of jake.program.task_names.items) {
        jake.invoke(allocator, tname) catch e => {
            const msg = try formatJakeError(allocator, tname, @errorName(e), jake.program.opts.trace);
            defer allocator.free(msg);
            try err_out.appendSlice(allocator, msg);
            return CliRunResult{
                exit_code: 1,
                stdout: try out.toOwnedSlice(allocator),
                stderr: try err_out.toOwnedSlice(allocator),
            };
        };
    }

    return CliRunResult{
        exit_code: 0,
        stdout: try out.toOwnedSlice(allocator),
        stderr: try err_out.toOwnedSlice(allocator),
    };
}

pub fn formatJakeError(
    allocator: std.mem.Allocator,
    task_name: []const u8,
    err_name: []const u8,
    trace: bool,
): ![]u8 {
    if (trace) {
        return try std.fmt.allocPrint(
            allocator,
            "jake aborted.\nError: {s} while running task '{s}'\n(Trace enabled)\n",
            .{ err_name, task_name },
        );
    }
    return try std.fmt.allocPrint(
        allocator,
        "jake aborted.\nError: {s} while running task '{s}'\n(See full trace by running task with --trace)\n",
        .{ err_name, task_name },
    );
}

/// Resolve the effective working directory from `-C / --directory` and current cwd.
pub fn resolveWorkingDirectory(
    allocator: std.mem.Allocator,
    cwd: []const u8,
    dir_opt: []const u8,
): ![]u8 {
    if (dir_opt.len == 0) return try allocator.dupe(u8, cwd);
    return try absolutize(allocator, dir_opt, cwd);
}

/// Collect all registered task full names from a `Jake` instance (for autocompletion).
pub fn collectTaskNames(allocator: std.mem.Allocator, jake: *const Jake): ![][]const u8 {
    let names = try allocator.alloc([]const u8, jake.tasks.items.len);
    for (i of 0..jake.tasks.items.len) {
        const idx = @as(usize, @intCast(i));
        names[idx] = jake.tasks.items[idx].full_name;
    }
    return names;
}

/// Generate a Bash completion script snippet for Jake tasks.
pub fn formatBashCompletionScript(allocator: std.mem.Allocator): ![]u8 {
    return try allocator.dupe(u8,
        "_jake_completions() {\n" ++
        "  local cur=\"${COMP_WORDS[COMP_CWORD]}\"\n" ++
        "  COMPREPLY=( $(compgen -W \"$(jake --autocomplete-tasks 2>/dev/null)\" -- \"$cur\") )\n" ++
        "}\n" ++
        "complete -F _jake_completions jake\n"
    );
}

/// Generate a Zsh completion script snippet for Jake tasks.
pub fn formatZshCompletionScript(allocator: std.mem.Allocator): ![]u8 {
    return try allocator.dupe(u8,
        "#compdef jake\n" ++
        "_jake() {\n" ++
        "  local -a tasks\n" ++
        "  tasks=(${(f)\"$(jake --autocomplete-tasks 2>/dev/null)\"})\n" ++
        "  _describe 'task' tasks\n" ++
        "}\n" ++
        "compdef _jake jake\n"
    );
}

pub struct JakeSummaryStats {
    pub total_tasks: usize = 0,
    pub standard_tasks: usize = 0,
    pub file_tasks: usize = 0,
    pub dir_tasks: usize = 0,
    pub total_namespaces: usize = 0,
    pub total_rules: usize = 0,
    pub completed_tasks: usize = 0,
    pub failed_tasks: usize = 0,

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "tasks={d} (std={d}, file={d}, dir={d}) ns={d} rules={d} done={d} failed={d}",
            .{
                _.total_tasks,
                _.standard_tasks,
                _.file_tasks,
                _.dir_tasks,
                _.total_namespaces,
                _.total_rules,
                _.completed_tasks,
                _.failed_tasks,
            },
        );
    }
}

/// Collect summary statistics across all registered tasks, namespaces, and rules in a `Jake` instance.
pub fn collectJakeStats(jake: *const Jake): JakeSummaryStats {
    let st = JakeSummaryStats{
        total_tasks: jake.tasks.items.len,
        total_namespaces: jake.namespaces.items.len,
        total_rules: jake.rules.items.len,
    };
    for (t of jake.tasks.items) {
        switch (t.kind) {
            .JakeTask => { st.standard_tasks += 1; }
            .FileTask => { st.file_tasks += 1; }
            .DirectoryTask => { st.dir_tasks += 1; }
        }
        switch (t.status) {
            .Done => { st.completed_tasks += 1; }
            .Failed => { st.failed_tasks += 1; }
            else => {}
        }
    }
    return st;
}

/// Summarize a `Loader` discovery state for diagnostics.
pub fn formatLoaderSummary(allocator: std.mem.Allocator, loader: *const Loader): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const head = try std.fmt.allocPrint(allocator, "cwd={s} loaded={d}", .{ loader.cwd, loader.loaded_files.items.len });
    defer allocator.free(head);
    try out.appendSlice(allocator, head);
    for (f of loader.loaded_files.items) {
        try out.appendSlice(allocator, " ");
        try out.appendSlice(allocator, f);
    }
    return try out.toOwnedSlice(allocator);
}

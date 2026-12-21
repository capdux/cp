// Builder and command preparation logic for `gix-command` (1:1 port of `src/prepare.rs`).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { commandLine, EnvEntry } from "./parse.cp";

/// Standard I/O stream configuration for spawned child processes.
pub enum Stdio {
    Null,
    Piped,
    Inherit,

    pub fn toZig(): std.process.SpawnOptions.StdIo {
        return switch (_) {
            Stdio.Null => .ignore,
            Stdio.Piped => .pipe,
            Stdio.Inherit => .inherit,
        };
    }
}

/// Additional contextual information relevant to processes spawned from Git.
///
/// Repository paths should be absolute, resolved against the caller's working directory.
pub struct Context {
    /// Absolute path to the `.git` directory (`GIT_DIR`).
    pub git_dir: ([]const u8)? = null,
    /// Absolute path to the worktree directory (`GIT_WORK_TREE`).
    pub worktree_dir: ([]const u8)? = null,
    /// If set, configures `GIT_NO_REPLACE_OBJECTS` to `"1"` or `"0"`.
    pub no_replace_objects: bool? = null,
    /// If set, configures `GIT_NAMESPACE`.
    pub ref_namespace: ([]const u8)? = null,
    /// If set, configures `GIT_LITERAL_PATHSPECS` to `"1"` or `"0"`.
    pub literal_pathspecs: bool? = null,
    /// If `true`, sets `GIT_GLOB_PATHSPECS=1`; if `false`, sets `GIT_NOGLOB_PATHSPECS=1`.
    pub glob_pathspecs: bool? = null,
    /// If set, configures `GIT_ICASE_PATHSPECS` to `"1"` or `"0"`.
    pub icase_pathspecs: bool? = null,
    /// If `true`, inherit `stderr`; if `false`, suppress `stderr` (`Stdio.Null`).
    pub stderr: bool? = null,

    pub static fn default(): Context {
        return Context{};
    }
}

/// Finalized command specification produced by `Prepare.toCommandSpec()`, ready for
/// inspection or spawning via `std.process.spawn`.
pub struct CommandSpec {
    pub program: []u8,
    pub argv: std.ArrayList([]u8),
    pub env: std.ArrayList(EnvEntry),
    pub stdin: Stdio,
    pub stdout: Stdio,
    pub stderr: Stdio,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.program); }
        for (a of _.argv.items) unsafe { alloc.free(a); }
        _.argv.deinit(alloc);
        for (e of _.env.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.value); }
        }
        _.env.deinit(alloc);
    }

    /// Return the argument slice excluding `argv[0]` (the program name).
    pub fn args(): []const []u8 {
        if (_.argv.items.len <= 1) return &.{};
        return _.argv.items[1..];
    }

    /// Look up the last value set for an environment variable `key`.
    pub fn getEnv(key: []const u8): ([]const u8)? {
        let i: usize = _.env.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.env.items[i].key, key)) {
                return _.env.items[i].value;
            }
        }
        return null;
    }
}

/// Shell metacharacters that trigger shell execution in `commandMayBeShellScript()`.
pub const SHELL_SCRIPT_CHARS: []const u8 = "|&;<>()$`\\\"' \t\n*?[#~=%";

/// Shell metacharacters that prevent safe manual argument splitting without a shell.
pub const NO_MANUAL_SPLIT_CHARS: []const u8 = "\\|&;<>()$`\n*?[#~%";

/// Builder structure holding configuration for launching a Git-aware command.
pub struct Prepare {
    /// The command to invoke, either directly or with a shell depending on `use_shell`.
    pub command: []const u8,
    /// Additional Git context to inject into the child environment.
    pub context: Context? = null,
    /// Standard input configuration (default: `Stdio.Null`).
    pub stdin_cfg: Stdio = Stdio.Null,
    /// Standard output configuration (default: `Stdio.Piped`).
    pub stdout_cfg: Stdio = Stdio.Piped,
    /// Standard error configuration (default: `Stdio.Inherit`).
    pub stderr_cfg: Stdio = Stdio.Inherit,
    /// Arguments to pass to the process.
    pub args_list: std.ArrayList([]const u8) = .empty,
    /// Environment variables to set for the spawned process.
    pub env_list: std.ArrayList(EnvEntry) = .empty,
    /// If `true`, invoke via `shell_program` or `sh`.
    pub use_shell: bool = false,
    /// If `true`, single-quote `command` when appending `"$@"` under shell execution.
    pub quote_command: bool = false,
    /// Explicit shell program to use instead of `sh`.
    pub shell_program: ([]const u8)? = null,
    /// If `true`, attempt safe manual argument splitting before falling back to a shell.
    pub allow_manual_arg_splitting: bool = (@import("builtin").os.tag == .windows),

    /// Release builder-owned lists (does not free borrowed string slices).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.args_list.deinit(alloc);
        _.env_list.deinit(alloc);
    }

    /// Inspect `command` for shell metacharacters and enable `use_shell` if any are found.
    pub fn commandMayBeShellScript(*_): *Prepare {
        _.use_shell = std.mem.indexOfAny(u8, _.command, SHELL_SCRIPT_CHARS) != null;
        return _;
    }

    /// Unconditionally use a shell to execute `command`, disallowing manual argument splitting.
    pub fn withShell(*_): *Prepare {
        _.use_shell = true;
        _.allow_manual_arg_splitting = false;
        return _;
    }

    /// Quote `command` when running under a shell so paths containing spaces stay intact.
    pub fn withQuotedCommand(*_): *Prepare {
        _.quote_command = true;
        return _;
    }

    /// Set the shell program path/name to use instead of the default `sh`.
    pub fn withShellProgram(*_, program: []const u8): *Prepare {
        _.shell_program = program;
        return _;
    }

    /// Unconditionally disable shell execution.
    pub fn withoutShell(*_): *Prepare {
        _.use_shell = false;
        return _;
    }

    /// Attach Git repository `Context` environment variables and stderr override.
    pub fn withContext(*_, ctx: Context): *Prepare {
        _.context = ctx;
        return _;
    }

    /// Enable manual argument splitting and check whether `command` may be a shell script.
    pub fn commandMayBeShellScriptAllowManualArgumentSplitting(*_): *Prepare {
        _.allow_manual_arg_splitting = true;
        return _.commandMayBeShellScript();
    }

    /// Disable manual argument splitting and check whether `command` may be a shell script.
    pub fn commandMayBeShellScriptDisallowManualArgumentSplitting(*_): *Prepare {
        _.allow_manual_arg_splitting = false;
        return _.commandMayBeShellScript();
    }

    /// Configure stdin.
    pub fn stdin(*_, stdio: Stdio): *Prepare {
        _.stdin_cfg = stdio;
        return _;
    }

    /// Configure stdout.
    pub fn stdout(*_, stdio: Stdio): *Prepare {
        _.stdout_cfg = stdio;
        return _;
    }

    /// Configure stderr.
    pub fn stderr(*_, stdio: Stdio): *Prepare {
        _.stderr_cfg = stdio;
        return _;
    }

    /// Append a single argument.
    pub fn arg(*_, alloc: std.mem.Allocator, a: []const u8): !*Prepare {
        _.args_list.append(alloc, a)?;
        return _;
    }

    /// Append multiple arguments.
    pub fn args(*_, alloc: std.mem.Allocator, items: []const []const u8): !*Prepare {
        for (a of items) {
            _.args_list.append(alloc, a)?;
        }
        return _;
    }

    /// Add an environment variable `(key, value)`.
    pub fn env(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !*Prepare {
        _.env_list.append(alloc, EnvEntry{ .key = key, .value = value })?;
        return _;
    }

    /// Finalize this `Prepare` configuration into a `CommandSpec` (mirrors `TryFrom<Prepare> for Command`).
    pub fn toCommandSpec(alloc: std.mem.Allocator): !CommandSpec {
        let argv = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (a of argv.items) unsafe { alloc.free(a); }
            argv.deinit();
        }
        let env_out: std.ArrayList(EnvEntry) = .empty;
        errdefer {
            for (e of env_out.items) {
                unsafe { alloc.free(e.key); }
                unsafe { alloc.free(e.value); }
            }
            env_out.deinit(alloc);
        }
        let inline_env = ManagedVec<EnvEntry>.init(alloc);
        defer {
            for (e of inline_env.items) {
                unsafe { alloc.free(e.key); }
                unsafe { alloc.free(e.value); }
            }
            inline_env.deinit();
        }

        let program_owned: []u8 = undefined;
        let program_set = false;
        errdefer if (program_set) unsafe { alloc.free(program_owned); }

        if (_.use_shell) {
            let split_done = false;
            if (_.allow_manual_arg_splitting && std.mem.indexOfAny(u8, _.command, NO_MANUAL_SPLIT_CHARS) == null) {
                const parsed_opt = commandLine(alloc, _.command) catch null;
                if (parsed_val := parsed_opt) {
                    let parsed = parsed_val;
                    defer parsed.deinit(alloc);
                    program_owned = unsafe { alloc.dupe(u8, parsed.command) }?;
                    program_set = true;
                    argv.push(unsafe { alloc.dupe(u8, parsed.command) }?)?;
                    for (pa of parsed.args.items) {
                        argv.push(unsafe { alloc.dupe(u8, pa) }?)?;
                    }
                    for (pe of parsed.env.items) {
                        inline_env.push(EnvEntry{
                            .key = unsafe { alloc.dupe(u8, pe.key) }?,
                            .value = unsafe { alloc.dupe(u8, pe.value) }?,
                        })?;
                    }
                    split_done = true;
                }
            }

            if (!split_done) {
                const shell = _.shell_program orelse "sh";
                program_owned = unsafe { alloc.dupe(u8, shell) }?;
                program_set = true;
                const base = std.fs.path.basename(shell);
                const arg0 = if (base.len > 0) base else "_";

                argv.push(unsafe { alloc.dupe(u8, shell) }?)?;
                argv.push(unsafe { alloc.dupe(u8, "-c") }?)?;

                if (_.args_list.items.len > 0) {
                    if (std.mem.indexOf(u8, _.command, "$@") == null) {
                        let cmd_buf = OwnedBytes.init(alloc);
                        if (_.quote_command) {
                            const q = quoteSingle(alloc, _.command)?;
                            defer { unsafe { alloc.free(q); } }
                            cmd_buf.appendSlice(q)?;
                        } else {
                            cmd_buf.appendSlice(_.command)?;
                        }
                        cmd_buf.appendSlice(" \"$@\"")?;
                        argv.push(cmd_buf.toOwnedSlice()?)?;
                    } else {
                        argv.push(unsafe { alloc.dupe(u8, _.command) }?)?;
                    }
                } else {
                    argv.push(unsafe { alloc.dupe(u8, _.command) }?)?;
                }
                argv.push(unsafe { alloc.dupe(u8, arg0) }?)?;
            }
        } else {
            program_owned = unsafe { alloc.dupe(u8, _.command) }?;
            program_set = true;
            argv.push(unsafe { alloc.dupe(u8, _.command) }?)?;
        }

        // Append user args
        for (a of _.args_list.items) {
            argv.push(unsafe { alloc.dupe(u8, a) }?)?;
        }

        // Append user env
        for (e of _.env_list.items) {
            env_out.append(alloc, EnvEntry{
                .key = unsafe { alloc.dupe(u8, e.key) }?,
                .value = unsafe { alloc.dupe(u8, e.value) }?,
            })?;
        }

        let final_stderr = _.stderr_cfg;
        if (ctx := _.context) {
            if (gd := ctx.git_dir) {
                appendEnv(alloc, &env_out, "GIT_DIR", gd)?;
            }
            if (wt := ctx.worktree_dir) {
                appendEnv(alloc, &env_out, "GIT_WORK_TREE", wt)?;
            }
            if (nro := ctx.no_replace_objects) {
                appendEnv(alloc, &env_out, "GIT_NO_REPLACE_OBJECTS", if (nro) "1" else "0")?;
            }
            if (ns := ctx.ref_namespace) {
                appendEnv(alloc, &env_out, "GIT_NAMESPACE", ns)?;
            }
            if (lp := ctx.literal_pathspecs) {
                appendEnv(alloc, &env_out, "GIT_LITERAL_PATHSPECS", if (lp) "1" else "0")?;
            }
            if (gp := ctx.glob_pathspecs) {
                appendEnv(alloc, &env_out, if (gp) "GIT_GLOB_PATHSPECS" else "GIT_NOGLOB_PATHSPECS", "1")?;
            }
            if (ic := ctx.icase_pathspecs) {
                appendEnv(alloc, &env_out, "GIT_ICASE_PATHSPECS", if (ic) "1" else "0")?;
            }
            if (se := ctx.stderr) {
                final_stderr = if (se) Stdio.Inherit else Stdio.Null;
            }
        }

        // Inline env from manual arg splitting takes highest precedence
        for (ie of inline_env.items) {
            appendEnv(alloc, &env_out, ie.key, ie.value)?;
        }

        return CommandSpec{
            .program = program_owned,
            .argv = argv,
            .env = env_out,
            .stdin = _.stdin_cfg,
            .stdout = _.stdout_cfg,
            .stderr = final_stderr,
        };
    }

    /// Spawn the prepared command using `std.process.spawn`.
    pub fn spawn(alloc: std.mem.Allocator, io: std.Io): !std.process.Child {
        let spec = _.toCommandSpec(alloc)?;
        defer spec.deinit(alloc);

        let argv_const = unsafe { alloc.alloc([]const u8, spec.argv.items.len) }?;
        defer { unsafe { alloc.free(argv_const); } }
        let i: usize = 0;
        while (i < spec.argv.items.len) : (i += 1) {
            argv_const[i] = spec.argv.items[i];
        }

        return std.process.spawn(io, .{
            .argv = argv_const,
            .stdin = spec.stdin.toZig(),
            .stdout = spec.stdout.toZig(),
            .stderr = spec.stderr.toZig(),
        });
    }
}

fn quoteSingle(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    out.appendByte('\'')?;
    let rem = value;
    while (pos := std.mem.indexOfAny(u8, rem, "'!")) {
        out.appendSlice(rem[0..pos])?;
        out.appendByte('\'')?;
        out.appendByte('\\')?;
        out.appendByte(rem[pos])?;
        out.appendByte('\'')?;
        rem = rem[(pos + 1)..];
    }
    out.appendSlice(rem)?;
    out.appendByte('\'')?;
    return out.toOwnedSlice();
}

fn appendEnv(alloc: std.mem.Allocator, list: *std.ArrayList(EnvEntry), k: []const u8, v: []const u8): !void {
    const key = unsafe { alloc.dupe(u8, k) }?;
    errdefer { unsafe { alloc.free(key); } }
    const val = unsafe { alloc.dupe(u8, v) }?;
    errdefer { unsafe { alloc.free(val); } }
    list.append(alloc, EnvEntry{ .key = key, .value = val })?;
}

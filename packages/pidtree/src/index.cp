// Source: npm/pidtree@1.0.0 (https://github.com/simonepri/pidtree, MIT) | Upstream LOC: 519 -> CP LOC: 480 (92.5%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, trim } from "cap:ascii";
import { startsWithBytes } from "cap:bin";

pub error PidTreeError {
    InvalidPid,
    NoMatchingPid,
    UnsupportedPlatform,
    CommandFailed,
    CommandNotFound,
    OutOfMemory,
}

pub enum BackendKind {
    Ps,
    Windows,
}

pub struct PidPair {
    pub ppid: i32,
    pub pid: i32,
}

pub struct PidEntry {
    pub ppid: i32?,
    pub pid: i32,
}

pub struct PidTreeOptions {
    pub root: bool = false,
    pub advanced: bool = false,
}

pub struct CommandResult {
    pub stdout: []u8,
    pub exit_code: i32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.stdout.len > 0) {
            unsafe { alloc.free(_.stdout); }
            _.stdout = "";
        }
    }
}

pub const PS_ARGS: [4][]const u8 = [ "ps", "-A", "-o", "ppid,pid" ];
pub const WMIC_ARGS: [4][]const u8 = [ "wmic", "PROCESS", "get", "ParentProcessId,ProcessId" ];
pub const POWERSHELL_COMMAND: []const u8 =
    "$ProgressPreference = 'SilentlyContinue'; " ++
    "Get-CimInstance -ClassName Win32_Process | " ++
    "ForEach-Object { \"$($_.ParentProcessId) $($_.ProcessId)\" }";

/// Maps platform name to backend kind (matches upstream platformToMethod).
pub fn platformBackend(platform_name: []const u8): BackendKind? {
    if (startsWithBytes(platform_name, "win")) {
        return BackendKind.Windows;
    }
    if (std.mem.eql(u8, platform_name, "linux") ||
        std.mem.eql(u8, platform_name, "darwin") ||
        std.mem.eql(u8, platform_name, "freebsd") ||
        std.mem.eql(u8, platform_name, "netbsd") ||
        std.mem.eql(u8, platform_name, "sunos") ||
        std.mem.eql(u8, platform_name, "aix"))
    {
        return BackendKind.Ps;
    }
    return null;
}

/// Parses `<ppid> <pid>` output produced by ps/wmic/powershell into PidPair list.
/// Skips headers and non-numeric lines; handles `\n`, `\r\n`, and `\r\r\n`.
pub fn parse(alloc: std.mem.Allocator, stdout: []const u8): ([]PidPair)!PidTreeError {
    let list: std.ArrayListUnmanaged(PidPair) = .empty;
    errdefer list.deinit(alloc);

    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= stdout.len) : (i += 1) {
        if (i == stdout.len || stdout[i] == '\n') {
            const raw_line = stdout[line_start..i];
            line_start = i + 1;
            const line = trim(raw_line);
            if (line.len == 0) continue;

            // Split first two whitespace-delimited tokens
            let p: usize = 0;
            while (p < line.len && !isSpace(line[p])) : (p += 1) {}
            const raw_ppid = line[0..p];
            while (p < line.len && isSpace(line[p])) : (p += 1) {}
            const pid_start = p;
            while (p < line.len && !isSpace(line[p])) : (p += 1) {}
            const raw_pid = line[pid_start..p];

            if (raw_ppid.len == 0 || raw_pid.len == 0) continue;

            const ppid = std.fmt.parseInt(i32, raw_ppid, 10) catch continue;
            const pid = std.fmt.parseInt(i32, raw_pid, 10) catch continue;
            list.append(alloc, PidPair{ ppid: ppid, pid: pid }) catch return PidTreeError.OutOfMemory;
        }
    }
    return list.toOwnedSlice(alloc) catch return PidTreeError.OutOfMemory;
}

/// Executes an external binary and captures its stdout and exit code.
pub fn runBin(alloc: std.mem.Allocator, argv: []const []const u8): CommandResult!PidTreeError {
    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();

    const res = std.process.run(alloc, io, .{ .argv = argv }) catch {
        return PidTreeError.CommandNotFound;
    };
    unsafe { alloc.free(res.stderr); }

    const exit_code: i32 = switch (res.term) {
        .exited => |code| code as i32,
        else => -1,
    };
    return CommandResult{ stdout: res.stdout, exit_code: exit_code };
}

/// Lists all system PIDs through the `ps` command.
pub fn ps(alloc: std.mem.Allocator): ([]PidPair)!PidTreeError {
    let res = try runBin(alloc, &PS_ARGS);
    defer res.deinit(alloc);
    if (res.exit_code != 0) {
        return PidTreeError.CommandFailed;
    }
    return parse(alloc, res.stdout);
}

/// Lists all system PIDs through the `wmic` command (Windows).
pub fn wmic(alloc: std.mem.Allocator): ([]PidPair)!PidTreeError {
    let res = try runBin(alloc, &WMIC_ARGS);
    defer res.deinit(alloc);
    if (res.exit_code != 0) {
        return PidTreeError.CommandFailed;
    }
    return parse(alloc, res.stdout);
}

/// Encodes an ASCII command string to UTF-16LE Base64 for PowerShell `-EncodedCommand`.
pub fn encodePowerShellCommand(alloc: std.mem.Allocator, cmd: []const u8): ([]u8)!PidTreeError {
    let utf16 = unsafe { alloc.alloc(u8, cmd.len * 2) } catch return PidTreeError.OutOfMemory;
    defer { unsafe { alloc.free(utf16); } }
    for (i of 0..cmd.len) {
        utf16[i * 2] = cmd[i];
        utf16[i * 2 + 1] = 0;
    }
    const enc_len = std.base64.standard.Encoder.calcSize(utf16.len);
    let out = unsafe { alloc.alloc(u8, enc_len) } catch return PidTreeError.OutOfMemory;
    * = std.base64.standard.Encoder.encode(out, utf16);
    return out;
}

/// Lists all system PIDs through PowerShell Get-CimInstance (Windows fallback).
pub fn powershell(alloc: std.mem.Allocator): ([]PidPair)!PidTreeError {
    const encoded = try encodePowerShellCommand(alloc, POWERSHELL_COMMAND);
    defer { unsafe { alloc.free(encoded); } }
    const argv: [5][]const u8 = [ "powershell", "-NoProfile", "-NonInteractive", "-EncodedCommand", encoded ];
    let res = try runBin(alloc, &argv);
    defer res.deinit(alloc);
    if (res.exit_code != 0) {
        return PidTreeError.CommandFailed;
    }
    return parse(alloc, res.stdout);
}

/// Lists system PIDs on Windows: tries wmic first, falls back to PowerShell if missing.
pub fn getWindows(alloc: std.mem.Allocator): ([]PidPair)!PidTreeError {
    return wmic(alloc) catch |e| {
        if (e == PidTreeError.CommandNotFound) {
            return powershell(alloc);
        }
        return e;
    };
}

/// Lists all PIDs of the current operating system.
pub fn get(alloc: std.mem.Allocator): ([]PidPair)!PidTreeError {
    const builtin = @import("builtin");
    if (builtin.os.tag == .windows) {
        return getWindows(alloc);
    }
    return ps(alloc);
}

/// Core BFS subtree traversal on a pre-parsed `[ppid, pid]` list.
/// If `pid == -1`, returns all entries.
pub fn pidtreeFromPairs(
    alloc: std.mem.Allocator,
    pairs: []const PidPair,
    pid: i32,
    opts: PidTreeOptions,
): ([]PidEntry)!PidTreeError {
    if (pid < -1) {
        return PidTreeError.InvalidPid;
    }

    if (pid == -1) {
        let all = unsafe { alloc.alloc(PidEntry, pairs.len) } catch return PidTreeError.OutOfMemory;
        for (i of 0..pairs.len) {
            all[i] = PidEntry{
                ppid: if (opts.advanced) pairs[i].ppid else null,
                pid: pairs[i].pid,
            };
        }
        return all;
    }

    let root_entry: PidEntry? = null;
    for (i of 0..pairs.len) {
        if (pairs[i].pid == pid) {
            root_entry = PidEntry{
                ppid: if (opts.advanced) pairs[i].ppid else null,
                pid: pid,
            };
            break;
        }
        if (pairs[i].ppid == pid) {
            // Special pids like 0 on *nix.
            root_entry = PidEntry{ ppid: null, pid: pid };
        }
    }

    const root = root_entry orelse return PidTreeError.NoMatchingPid;

    // Build adjacency map: ppid -> list of child pids
    let tree: std.AutoHashMapUnmanaged(i32, std.ArrayListUnmanaged(i32)) = .empty;
    defer {
        let it = tree.valueIterator();
        while (children := it.next()) {
            children.deinit(alloc);
        }
        tree.deinit(alloc);
    }

    for (i of 0..pairs.len) {
        const gop = tree.getOrPut(alloc, pairs[i].ppid) catch return PidTreeError.OutOfMemory;
        if (!gop.found_existing) {
            gop.value_ptr.* = .empty;
        }
        gop.value_ptr.append(alloc, pairs[i].pid) catch return PidTreeError.OutOfMemory;
    }

    let pids: std.ArrayListUnmanaged(PidEntry) = .empty;
    errdefer pids.deinit(alloc);
    pids.append(alloc, root) catch return PidTreeError.OutOfMemory;

    let idx: usize = 0;
    while (idx < pids.items.len) {
        const current = pids.items[idx].pid;
        idx += 1;
        if (children := tree.get(current)) {
            for (j of 0..children.items.len) {
                const child_pid = children.items[j];
                pids.append(alloc, PidEntry{
                    ppid: if (opts.advanced) current else null,
                    pid: child_pid,
                }) catch return PidTreeError.OutOfMemory;
            }
            if (removed := tree.fetchRemove(current)) {
                let mut_list = removed.value;
                mut_list.deinit(alloc);
            }
        }
    }

    if (!opts.root && pids.items.len > 0) {
        * = pids.orderedRemove(0);
    }

    return pids.toOwnedSlice(alloc) catch return PidTreeError.OutOfMemory;
}

/// Convenience helper returning just the child PID integers from a pair list.
pub fn pidtreePidsFromPairs(
    alloc: std.mem.Allocator,
    pairs: []const PidPair,
    pid: i32,
    include_root: bool,
): ([]i32)!PidTreeError {
    const entries = try pidtreeFromPairs(alloc, pairs, pid, PidTreeOptions{ root: include_root, advanced: false });
    defer { unsafe { alloc.free(entries); } }
    let out = unsafe { alloc.alloc(i32, entries.len) } catch return PidTreeError.OutOfMemory;
    for (i of 0..entries.len) {
        out[i] = entries[i].pid;
    }
    return out;
}

/// Gets the list of children and grandchildren of `pid` on the live system.
pub fn pidtree(alloc: std.mem.Allocator, pid: i32, opts: PidTreeOptions): ([]PidEntry)!PidTreeError {
    if (pid < -1) {
        return PidTreeError.InvalidPid;
    }
    const pairs = try get(alloc);
    defer { unsafe { alloc.free(pairs); } }
    return pidtreeFromPairs(alloc, pairs, pid, opts);
}

/// Gets the list of children and grandchildren PIDs as `[]i32` on the live system.
pub fn pidtreePids(alloc: std.mem.Allocator, pid: i32, include_root: bool): ([]i32)!PidTreeError {
    if (pid < -1) {
        return PidTreeError.InvalidPid;
    }
    const pairs = try get(alloc);
    defer { unsafe { alloc.free(pairs); } }
    return pidtreePidsFromPairs(alloc, pairs, pid, include_root);
}

/// String-PID overload matching JS `pidtree("123", opts)`.
pub fn pidtreeStr(alloc: std.mem.Allocator, pid_str: []const u8, opts: PidTreeOptions): ([]PidEntry)!PidTreeError {
    const pid = std.fmt.parseInt(i32, trim(pid_str), 10) catch return PidTreeError.InvalidPid;
    return pidtree(alloc, pid, opts);
}

// ============================================================================
// CLI Formatting & Argument Parsing (bin/pidtree.js parity)
// ============================================================================

pub enum CliMode {
    Tree,
    List,
    Help,
}

pub struct CliConfig {
    pub mode: CliMode = CliMode.Tree,
    pub ppid: i32 = -1,
}

pub fn formatHelp(): []const u8 {
    return "  Usage\n" ++
        "  $ pidtree <ppid>\n" ++
        "\n" ++
        "Options\n" ++
        "  --list                     To print the pids as a list.\n" ++
        "\n" ++
        "Examples\n" ++
        "  $ pidtree\n" ++
        "  $ pidtree --list\n" ++
        "  $ pidtree 1\n" ++
        "  $ pidtree 1 --list\n";
}

pub fn parseCliArgs(args: []const []const u8): CliConfig!PidTreeError {
    let flag: ([]const u8)? = null;
    let ppid_str: ([]const u8)? = null;

    for (i of 0..args.len) {
        if (startsWithBytes(args[i], "--")) {
            flag = args[i];
        } else {
            ppid_str = args[i];
        }
    }

    let ppid: i32 = -1;
    if (ps_val := ppid_str) {
        ppid = std.fmt.parseInt(i32, trim(ps_val), 10) catch return PidTreeError.InvalidPid;
    }

    if (f := flag) {
        if (std.mem.eql(u8, f, "--list")) {
            return CliConfig{ mode: CliMode.List, ppid: ppid };
        }
        return CliConfig{ mode: CliMode.Help, ppid: ppid };
    }
    return CliConfig{ mode: CliMode.Tree, ppid: ppid };
}

pub fn formatList(alloc: std.mem.Allocator, pids: []const i32): ([]u8)!PidTreeError {
    let out = OwnedBytes.init(alloc);
    for (i of 0..pids.len) {
        if (i > 0) {
            out.appendByte('\n') catch return PidTreeError.OutOfMemory;
        }
        const s = std.fmt.allocPrint(alloc, "{d}", .{pids[i]}) catch return PidTreeError.OutOfMemory;
        defer { unsafe { alloc.free(s); } }
        out.appendSlice(s) catch return PidTreeError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return PidTreeError.OutOfMemory;
}

fn formatBranchRec(
    alloc: std.mem.Allocator,
    tree: *const std.AutoHashMapUnmanaged(i32, std.ArrayListUnmanaged(i32)),
    node: i32,
    branch: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): void!PidTreeError {
    const is_graph_head = branch.len == 0;
    const children_opt = tree.get(node);
    const has_children = children_opt != null && children_opt.?.items.len > 0;

    let branch_head: []const u8 = "";
    if (!is_graph_head) {
        branch_head = if (has_children) "┬ " else "─ ";
    }

    const line = std.fmt.allocPrint(alloc, "{s}{s}{d}\n", .{ branch, branch_head, node }) catch return PidTreeError.OutOfMemory;
    defer { unsafe { alloc.free(line); } }
    out.appendSlice(alloc, line) catch return PidTreeError.OutOfMemory;

    if (!has_children) return;
    const children = children_opt.?.items;

    let base_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer base_buf.deinit(alloc);

    if (!is_graph_head) {
        // UTF-8 "└─" is 6 bytes (E2 94 94 E2 94 80)
        const suffix_len: usize = 6;
        if (branch.len >= suffix_len && std.mem.eql(u8, branch[branch.len - suffix_len ..], "└─")) {
            base_buf.appendSlice(alloc, branch[0 .. branch.len - suffix_len]) catch return PidTreeError.OutOfMemory;
            base_buf.appendSlice(alloc, "  ") catch return PidTreeError.OutOfMemory;
        } else if (branch.len >= suffix_len) {
            base_buf.appendSlice(alloc, branch[0 .. branch.len - suffix_len]) catch return PidTreeError.OutOfMemory;
            base_buf.appendSlice(alloc, "| ") catch return PidTreeError.OutOfMemory;
        } else {
            base_buf.appendSlice(alloc, branch) catch return PidTreeError.OutOfMemory;
        }
    }

    const next_branch = std.fmt.allocPrint(alloc, "{s}├─", .{base_buf.items}) catch return PidTreeError.OutOfMemory;
    defer { unsafe { alloc.free(next_branch); } }
    const last_branch = std.fmt.allocPrint(alloc, "{s}└─", .{base_buf.items}) catch return PidTreeError.OutOfMemory;
    defer { unsafe { alloc.free(last_branch); } }

    for (i of 0..children.len) {
        const b = if (i + 1 == children.len) last_branch else next_branch;
        try formatBranchRec(alloc, tree, children[i], b, out);
    }
}

/// Renders an ASCII/Unicode process tree matching `bin/pidtree.js`.
pub fn formatTree(alloc: std.mem.Allocator, entries: []const PidEntry, root_pid: i32): ([]u8)!PidTreeError {
    let parents: std.AutoHashMapUnmanaged(i32, i32) = .empty;
    defer parents.deinit(alloc);
    let tree: std.AutoHashMapUnmanaged(i32, std.ArrayListUnmanaged(i32)) = .empty;
    defer {
        let it = tree.valueIterator();
        while (children := it.next()) {
            children.deinit(alloc);
        }
        tree.deinit(alloc);
    }

    for (i of 0..entries.len) {
        const e = entries[i];
        if (p := e.ppid) {
            const gop = tree.getOrPut(alloc, p) catch return PidTreeError.OutOfMemory;
            if (!gop.found_existing) {
                gop.value_ptr.* = .empty;
            }
            gop.value_ptr.append(alloc, e.pid) catch return PidTreeError.OutOfMemory;
            if (root_pid == -1) {
                parents.put(alloc, e.pid, p) catch return PidTreeError.OutOfMemory;
            }
        }
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (root_pid == -1) {
        let it = tree.keyIterator();
        while (k := it.next()) {
            if (!parents.contains(k.*)) {
                try formatBranchRec(alloc, &tree, k.*, "", &out);
            }
        }
    } else {
        try formatBranchRec(alloc, &tree, root_pid, "", &out);
    }
    return out.toOwnedSlice(alloc) catch return PidTreeError.OutOfMemory;
}

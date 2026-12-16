// Origin: Pure-CP Stdlib (Core Coding & General Agent Built-In Tools + ToolRegistry) | Created: 2026-12-16
// Provides 6 production-safe agent tools with strict output byte caps (default 32 KB) so giant
// files, directories, or command outputs never blow up RAM:
//   1. toolReadFile      (streaming line-range reader)
//   2. toolWriteFile     (parent-dir-creating file writer)
//   3. toolApplyPatch    (exact-match unambiguous safe patcher)
//   4. toolGrepSearch    (recursive line-numbered grep skipping .git/node_modules/.cap/target)
//   5. toolExecShell     (/bin/sh -c runner with bounded stdout+stderr capture & timeout)
//   6. ToolRegistry      (unified dispatcher for built-in + custom QuickJS/WAMR/MCP tool hooks)

const std = @import("std");
import { Pipe } from "cap:io";
import {
    FD,
    File,
    DirIterator,
    DirEntryKind,
    PosixSpawn,
    SpawnOptions,
    PollFd,
    POLLIN,
    POLLERR,
    POLLHUP,
    O_CREAT,
    O_TRUNC,
    O_WRONLY,
    O_CLOEXEC,
    WNOHANG,
    waitpidMaybe,
    killMaybe,
    poll,
    monotonicNs,
} from "cap:sys";

/// Default maximum output bytes per tool invocation (32 KB).
pub const DEFAULT_MAX_TOOL_OUTPUT_BYTES: usize = 32768;

/// Default maximum grep matches when `max_matches == 0`.
pub const DEFAULT_MAX_GREP_MATCHES: usize = 200;

/// Default shell execution timeout in milliseconds when `timeout_ms == 0`.
pub const DEFAULT_SHELL_TIMEOUT_MS: u32 = 30000;

/// Maximum file size eligible for `toolApplyPatch` (16 MB safety guard).
pub const MAX_PATCH_FILE_BYTES: usize = 16 * 1024 * 1024;

/// Maximum directory recursion depth for `toolGrepSearch`.
pub const MAX_GREP_DEPTH: usize = 32;

/// Maximum number of custom tool handlers registered in `ToolRegistry`.
pub const MAX_CUSTOM_TOOLS: usize = 32;

/// Errors returned by built-in agent tools and `ToolRegistry`.
pub err ToolError {
    InvalidArgument,
    EmptySearchBlock,
    FileOpenFailed,
    FileReadFailed,
    FileWriteFailed,
    FileTooLarge,
    PatchTargetNotFound,
    PatchTargetAmbiguous,
    DirOpenFailed,
    SpawnFailed,
    UnknownTool,
    RegistryFull,
    OutputBufferTooSmall,
    OutOfMemory,
}

/// Result returned by `toolExecShell`.
/// Caller owns `output` and must free it with the allocator passed to `toolExecShell`.
pub struct ShellExecResult {
    pub output: []u8,
    pub exit_code: i32 = 0,
    pub timed_out: bool = false,
    pub truncated: bool = false,
}

/// Callback signature for custom tools (e.g., `@cap/quickjs`, `@cap/wamr`, `cap:mcp` hooks).
/// Writes tool result into `out_buf` and returns the number of bytes written.
pub type CustomToolHandler = fn(
    alloc: std.mem.Allocator,
    userdata: usize,
    args_json: string,
    out_buf: []u8,
): usize!ToolError;

// ============================================================================
// 1. toolReadFile — Streaming Line-Range File Reader with Hard Byte Cap
// ============================================================================

/// Reads lines `[start_line, end_line]` (1-based inclusive; `start_line == 0` means 1,
/// `end_line == 0` means read until EOF) from `path`, capped at `max_bytes`
/// (defaults to `DEFAULT_MAX_TOOL_OUTPUT_BYTES` = 32 KB when `max_bytes == 0`).
/// Streams in fixed 8 KB chunks so arbitrarily large files never blow up RAM.
pub fn toolReadFile(
    alloc: std.mem.Allocator,
    path: string,
    start_line: usize,
    end_line: usize,
    max_bytes: usize,
): ([]u8)! {
    if (path.len == 0) return ToolError.InvalidArgument;
    const cap_bytes = if (max_bytes == 0) DEFAULT_MAX_TOOL_OUTPUT_BYTES else max_bytes;
    const eff_start: usize = if (start_line == 0) 1 else start_line;
    if (end_line > 0 && end_line < eff_start) return ToolError.InvalidArgument;

    let f = File.openReadOnly(path) catch return ToolError.FileOpenFailed;
    defer f.close();

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let chunk: [8192]u8 = undefined;
    let cur_line: usize = 1;
    let done = false;

    while (!done) {
        const n = f.read(chunk[0..]) catch return ToolError.FileReadFailed;
        if (n == 0) break;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const b = chunk[i];
            if (cur_line >= eff_start && (end_line == 0 || cur_line <= end_line)) {
                if (out.items.len >= cap_bytes) {
                    done = true;
                    break;
                }
                out.append(alloc, b) catch return ToolError.OutOfMemory;
            }
            if (b == '\n') {
                cur_line += 1;
                if (end_line > 0 && cur_line > end_line) {
                    done = true;
                    break;
                }
            }
        }
    }

    return out.toOwnedSlice(alloc) catch return ToolError.OutOfMemory;
}

// ============================================================================
// 2. toolWriteFile — Safe File Writer (Creates Parent Dirs Automatically)
// ============================================================================

/// Writes `content` to `path`, creating missing parent directories automatically.
pub fn toolWriteFile(path: string, content: []const u8): void! {
    if (path.len == 0) return ToolError.InvalidArgument;
    let f = File.makeOpen(path, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0o644) catch return ToolError.FileWriteFailed;
    defer f.close();
    f.writeAll(content) catch return ToolError.FileWriteFailed;
}

// ============================================================================
// 3. toolApplyPatch — Exact-Match Unambiguous Safe File Patcher
// ============================================================================

/// Replaces `search_block` with `replace_block` inside `path`.
/// Returns `ToolError.EmptySearchBlock` if `search_block` is empty,
/// `ToolError.PatchTargetNotFound` if `search_block` does not occur, or
/// `ToolError.PatchTargetAmbiguous` if `search_block` occurs more than once.
pub fn toolApplyPatch(
    alloc: std.mem.Allocator,
    path: string,
    search_block: string,
    replace_block: string,
): void! {
    if (path.len == 0) return ToolError.InvalidArgument;
    if (search_block.len == 0) return ToolError.EmptySearchBlock;

    let f = File.openReadOnly(path) catch return ToolError.FileOpenFailed;
    let raw: std.ArrayListUnmanaged(u8) = .empty;
    defer raw.deinit(alloc);

    {
        defer f.close();
        let chunk: [8192]u8 = undefined;
        while (true) {
            const n = f.read(chunk[0..]) catch return ToolError.FileReadFailed;
            if (n == 0) break;
            if (raw.items.len + n > MAX_PATCH_FILE_BYTES) {
                return ToolError.FileTooLarge;
            }
            raw.appendSlice(alloc, chunk[0..n]) catch return ToolError.OutOfMemory;
        }
    }

    const content = raw.items;
    const first_pos = std.mem.indexOf(u8, content, search_block) ?? return ToolError.PatchTargetNotFound;

    // Ensure target is unambiguous (no second occurrence)
    if (first_pos + search_block.len < content.len) {
        if (std.mem.indexOfPos(u8, content, first_pos + 1, search_block) != null) {
            return ToolError.PatchTargetAmbiguous;
        }
    }

    const new_len = content.len - search_block.len + replace_block.len;
    let patched = alloc.alloc(u8, new_len) catch return ToolError.OutOfMemory;
    defer alloc.free(patched);

    if (first_pos > 0) {
        @memcpy(patched[0..first_pos], content[0..first_pos]);
    }
    if (replace_block.len > 0) {
        @memcpy(patched[first_pos .. first_pos + replace_block.len], replace_block);
    }
    const tail_start = first_pos + search_block.len;
    const tail_len = content.len - tail_start;
    if (tail_len > 0) {
        @memcpy(patched[first_pos + replace_block.len .. new_len], content[tail_start..content.len]);
    }

    try toolWriteFile(path, patched);
}

// ============================================================================
// 4. toolGrepSearch — Fast Recursive Line-Numbered Search with Hard Caps
// ============================================================================

fn shouldSkipDir(name: []const u8): bool {
    return std.mem.eql(u8, name, ".git") ||
        std.mem.eql(u8, name, "node_modules") ||
        std.mem.eql(u8, name, ".cap") ||
        std.mem.eql(u8, name, "target") ||
        std.mem.eql(u8, name, ".zig-cache") ||
        std.mem.eql(u8, name, "zig-out");
}

struct GrepState {
    alloc: std.mem.Allocator,
    pattern: string,
    max_matches: usize,
    max_bytes: usize,
    match_count: usize = 0,
    out: std.ArrayListUnmanaged(u8) = .empty,

    fn isFull(): bool {
        return _.match_count >= _.max_matches || _.out.items.len >= _.max_bytes;
    }

    fn appendMatch(*_, file_path: []const u8, line_num: usize, line_text: []const u8) {
        if (_.isFull()) return;
        let num_buf: [32]u8 = undefined;
        const num_s = std.fmt.bufPrint(&num_buf, ":{d}:", .{line_num}) catch return;

        // Trim trailing \r from CRLF lines
        let clean_line = line_text;
        if (clean_line.len > 0 && clean_line[clean_line.len - 1] == '\r') {
            clean_line = clean_line[0 .. clean_line.len - 1];
        }

        const rem = _.max_bytes - _.out.items.len;
        const needed = file_path.len + num_s.len + clean_line.len + 1;
        if (needed <= rem) {
            _.out.appendSlice(_.alloc, file_path) catch return;
            _.out.appendSlice(_.alloc, num_s) catch return;
            _.out.appendSlice(_.alloc, clean_line) catch return;
            _.out.append(_.alloc, '\n') catch return;
            _.match_count += 1;
        } else if (rem > file_path.len + num_s.len + 1) {
            const take_line = rem - file_path.len - num_s.len - 1;
            _.out.appendSlice(_.alloc, file_path) catch return;
            _.out.appendSlice(_.alloc, num_s) catch return;
            _.out.appendSlice(_.alloc, clean_line[0..take_line]) catch return;
            _.out.append(_.alloc, '\n') catch return;
            _.match_count += 1;
        } else {
            // Fill remaining budget signal so caller stops immediately
            _.match_count = _.max_matches;
        }
    }
}

fn grepSingleFile(st: *GrepState, file_path: []const u8) {
    if (st.isFull()) return;
    let f = File.openReadOnly(file_path) catch return;
    defer f.close();

    let chunk: [8192]u8 = undefined;
    let line_buf: [4096]u8 = undefined;
    let line_len: usize = 0;
    let line_num: usize = 1;
    let checked_binary = false;
    let total_read: usize = 0;

    while (!st.isFull()) {
        const n = f.read(chunk[0..]) catch return;
        if (n == 0) break;

        if (!checked_binary) {
            checked_binary = true;
            const probe_len = if (n < 512) n else 512;
            if (std.mem.indexOfScalar(u8, chunk[0..probe_len], 0) != null) {
                return;
            }
        }

        total_read += n;
        if (total_read > 4 * 1024 * 1024) return;

        let i: usize = 0;
        while (i < n) : (i += 1) {
            const b = chunk[i];
            if (b == '\n') {
                const line_slice = line_buf[0..line_len];
                if (std.mem.indexOf(u8, line_slice, st.pattern) != null) {
                    st.appendMatch(file_path, line_num, line_slice);
                    if (st.isFull()) return;
                }
                line_len = 0;
                line_num += 1;
            } else if (line_len < line_buf.len) {
                line_buf[line_len] = b;
                line_len += 1;
            }
        }
    }

    if (line_len > 0 && !st.isFull()) {
        const line_slice = line_buf[0..line_len];
        if (std.mem.indexOf(u8, line_slice, st.pattern) != null) {
            st.appendMatch(file_path, line_num, line_slice);
        }
    }
}

fn grepWalkDir(st: *GrepState, dir_path: []const u8, depth: usize) {
    if (st.isFull() || depth >= MAX_GREP_DEPTH) return;
    let it = DirIterator.open(dir_path) catch return;
    defer it.close();

    let child_buf: [4096]u8 = undefined;

    while (!st.isFull()) {
        const entry_opt = it.next() catch break;
        if (entry_opt == null) break;
        const entry = entry_opt.?;

        if (entry.kind == DirEntryKind.directory && shouldSkipDir(entry.name)) {
            continue;
        }

        const need_sep = dir_path.len > 0 && dir_path[dir_path.len - 1] != '/';
        const sep_len: usize = if (need_sep) 1 else 0;
        const full_len = dir_path.len + sep_len + entry.name.len;
        if (full_len >= child_buf.len) continue;

        @memcpy(child_buf[0..dir_path.len], dir_path);
        if (need_sep) {
            child_buf[dir_path.len] = '/';
        }
        @memcpy(child_buf[dir_path.len + sep_len .. full_len], entry.name);
        const child_path = child_buf[0..full_len];

        if (entry.kind == DirEntryKind.directory) {
            grepWalkDir(st, child_path, depth + 1);
        } else if (entry.kind == DirEntryKind.file) {
            grepSingleFile(st, child_path);
        }
    }
}

/// Fast recursive line-numbered search under `root_dir` matching `pattern`,
/// skipping `.git`, `node_modules`, `.cap`, `target`, `.zig-cache`, and `zig-out`.
/// Output format: `<path>:<line>:<text>\n`, capped at `max_matches` and `max_bytes`.
pub fn toolGrepSearch(
    alloc: std.mem.Allocator,
    root_dir: string,
    pattern: string,
    max_matches: usize,
    max_bytes: usize,
): ([]u8)! {
    if (root_dir.len == 0 || pattern.len == 0) return ToolError.InvalidArgument;

    const eff_matches = if (max_matches == 0) DEFAULT_MAX_GREP_MATCHES else max_matches;
    const eff_bytes = if (max_bytes == 0) DEFAULT_MAX_TOOL_OUTPUT_BYTES else max_bytes;

    let st = GrepState{
        alloc: alloc,
        pattern: pattern,
        max_matches: eff_matches,
        max_bytes: eff_bytes,
    };
    errdefer st.out.deinit(alloc);

    // Check if root_dir is a directory; if not, try searching it as a single file.
    let is_dir = false;
    const probe_dir: DirIterator? = DirIterator.open(root_dir) catch null;
    if (it_res := probe_dir) {
        let mut_it = it_res;
        mut_it.close();
        is_dir = true;
    }

    if (is_dir) {
        grepWalkDir(*st, root_dir, 0);
    } else {
        grepSingleFile(*st, root_dir);
    }

    return st.out.toOwnedSlice(alloc) catch return ToolError.OutOfMemory;
}

// ============================================================================
// 5. toolExecShell — Bounded /bin/sh -c Execution with Timeout & Output Cap
// ============================================================================

/// Spawns `/bin/sh -c <cmd>` with optional working directory `cwd` (empty = inherit),
/// enforcing `timeout_ms` (default 30s) and capturing combined stdout+stderr up to
/// `max_output_bytes` (default 32 KB).
pub fn toolExecShell(
    alloc: std.mem.Allocator,
    cmd: string,
    cwd: string,
    timeout_ms: u32,
    max_output_bytes: usize,
): ShellExecResult! {
    if (cmd.len == 0) return ToolError.InvalidArgument;

    const eff_timeout_ms: u64 = if (timeout_ms == 0) (DEFAULT_SHELL_TIMEOUT_MS as u64) else (timeout_ms as u64);
    const eff_max_bytes: usize = if (max_output_bytes == 0) DEFAULT_MAX_TOOL_OUTPUT_BYTES else max_output_bytes;

    let out_pipe = Pipe.create() catch return ToolError.SpawnFailed;
    let pipe_closed = false;
    defer {
        if (!pipe_closed) out_pipe.close();
    }

    const argv: [3]string = ["/bin/sh", "-c", cmd];
    const cwd_opt: ([]const u8)? = if (cwd.len > 0) cwd else null;
    const wfd = FD.fromNative(out_pipe.writer.getFd());
    const spawn_opts = SpawnOptions{
        cwd: cwd_opt,
        stdout_fd: wfd,
        stderr_fd: wfd,
        search_path: false,
    };

    const pid = PosixSpawn.spawn(alloc, argv[0..3], spawn_opts) catch return ToolError.SpawnFailed;
    out_pipe.writer.close();
    * = out_pipe.reader.setNonblocking(true) catch {};

    let out_buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out_buf.deinit(alloc);

    const start_ns = monotonicNs();
    const deadline_ns = start_ns + (eff_timeout_ms * 1_000_000);
    let timed_out = false;
    let truncated = false;
    let rbuf: [4096]u8 = undefined;

    while (true) {
        const now_ns = monotonicNs();
        if (now_ns >= deadline_ns) {
            timed_out = true;
            * = killMaybe(pid, 9);
            break;
        }
        const rem_ms_u64 = (deadline_ns - now_ns) / 1_000_000;
        const wait_ms: i32 = if (rem_ms_u64 > 250) 250 else if (rem_ms_u64 == 0) 1 else @intCast(rem_ms_u64);

        let pfds: [1]PollFd = [PollFd{
            fd: out_pipe.reader.getFd(),
            events: POLLIN,
            revents: 0,
        }];
        * = poll(pfds[0..1], wait_ms) catch break;

        if ((pfds[0].revents & (POLLIN | POLLERR | POLLHUP)) != 0) {
            let eof = false;
            while (true) {
                const r_rc = std.c.read(out_pipe.reader.getFd(), &rbuf, rbuf.len);
                if (r_rc > 0) {
                    const got: usize = @intCast(r_rc);
                    if (out_buf.items.len < eff_max_bytes) {
                        const avail = eff_max_bytes - out_buf.items.len;
                        const take = if (got <= avail) got else avail;
                        if (take < got) truncated = true;
                        out_buf.appendSlice(alloc, rbuf[0..take]) catch return ToolError.OutOfMemory;
                    } else {
                        truncated = true;
                    }
                } else if (r_rc == 0) {
                    eof = true;
                    break;
                } else {
                    break;
                }
            }
            if (eof) break;
        } else {
            // Check if child already exited without closing inherited fd
            const w_check = waitpidMaybe(pid, WNOHANG);
            if (w_check.isOk()) {
                const wr = w_check.unwrap() catch break;
                if (wr.pid == pid) {
                    out_pipe.reader.close();
                    pipe_closed = true;
                    const owned = out_buf.toOwnedSlice(alloc) catch return ToolError.OutOfMemory;
                    return ShellExecResult{
                        output: owned,
                        exit_code: if (wr.exited()) @as(i32, wr.exitCode()) else -1,
                        timed_out: false,
                        truncated: truncated,
                    };
                }
            }
        }
    }

    out_pipe.reader.close();
    pipe_closed = true;

    let exit_code: i32 = -1;
    const wait_res = waitpidMaybe(pid, 0);
    if (wait_res.isOk()) {
        const wr_opt = wait_res.unwrap() catch null;
        if (wr := wr_opt) {
            exit_code = if (wr.exited()) @as(i32, wr.exitCode()) else -1;
        }
    }

    const owned = out_buf.toOwnedSlice(alloc) catch return ToolError.OutOfMemory;
    return ShellExecResult{
        output: owned,
        exit_code: exit_code,
        timed_out: timed_out,
        truncated: truncated,
    };
}

// ============================================================================
// Internal Zero-Dependency JSON Argument Extractors for ToolRegistry
// ============================================================================

fn isWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn hexNib(b: u8): u16? {
    if (b >= '0' && b <= '9') return (b - '0') as u16;
    if (b >= 'A' && b <= 'F') return (b - 'A' + 10) as u16;
    if (b >= 'a' && b <= 'f') return (b - 'a' + 10) as u16;
    return null;
}

fn skipStr(s: string, pos: usize): usize? {
    if (pos >= s.len || s[pos] != '"') return null;
    let i = pos + 1;
    let esc = false;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (esc) {
            esc = false;
        } else if (b == '\\') {
            esc = true;
        } else if (b == '"') {
            return i + 1;
        }
    }
    return null;
}

fn skipVal(s: string, start: usize): usize? {
    let i = start;
    while (i < s.len && isWs(s[i])) : (i += 1) {}
    if (i >= s.len) return null;
    if (s[i] == '"') return skipStr(s, i);
    if (s[i] == '{' || s[i] == '[') {
        let depth: usize = 0;
        let in_str = false;
        let esc = false;
        while (i < s.len) : (i += 1) {
            const b = s[i];
            if (in_str) {
                if (esc) {
                    esc = false;
                } else if (b == '\\') {
                    esc = true;
                } else if (b == '"') {
                    in_str = false;
                }
            } else {
                if (b == '"') {
                    in_str = true;
                } else if (b == '{' || b == '[') {
                    depth += 1;
                } else if (b == '}' || b == ']') {
                    if (depth == 0) return null;
                    depth -= 1;
                    if (depth == 0) return i + 1;
                }
            }
        }
        return null;
    }
    const p0 = i;
    while (i < s.len && !isWs(s[i]) && s[i] != ',' && s[i] != '}' && s[i] != ']') : (i += 1) {}
    if (i == p0) return null;
    return i;
}

fn findJsonFieldRaw(obj: string, key: string): string? {
    let s = obj;
    let a: usize = 0;
    while (a < s.len && isWs(s[a])) : (a += 1) {}
    let b = s.len;
    while (b > a && isWs(s[b - 1])) : (b -= 1) {}
    s = s[a..b];
    if (s.len < 2 || s[0] != '{' || s[s.len - 1] != '}') return null;

    let i: usize = 1;
    const end = s.len - 1;
    while (i < end) {
        while (i < end && (isWs(s[i]) || s[i] == ',')) : (i += 1) {}
        if (i >= end || s[i] != '"') return null;
        const k_end = skipStr(s, i) ?? return null;
        const raw_key = s[i + 1 .. k_end - 1];
        i = k_end;
        while (i < end && isWs(s[i])) : (i += 1) {}
        if (i >= end || s[i] != ':') return null;
        i += 1;
        while (i < end && isWs(s[i])) : (i += 1) {}
        if (i >= end) return null;
        const v_start = i;
        const v_end = skipVal(s, v_start) ?? return null;
        if (std.mem.eql(u8, raw_key, key)) {
            return s[v_start..v_end];
        }
        i = v_end;
    }
    return null;
}

fn decodeJsonStrIntoList(alloc: std.mem.Allocator, raw: string, out: *std.ArrayListUnmanaged(u8)): bool {
    if (raw.len < 2 || raw[0] != '"' || raw[raw.len - 1] != '"') return false;
    let i: usize = 1;
    const end = raw.len - 1;
    while (i < end) {
        const c = raw[i];
        if (c == '\\') {
            i += 1;
            if (i >= end) return false;
            const esc = raw[i];
            if (esc == 'u') {
                if (i + 4 >= end) return false;
                const d0 = hexNib(raw[i + 1]) ?? return false;
                const d1 = hexNib(raw[i + 2]) ?? return false;
                const d2 = hexNib(raw[i + 3]) ?? return false;
                const d3 = hexNib(raw[i + 4]) ?? return false;
                const cp: u16 = (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
                i += 5;
                if (cp < 0x80) {
                    out.append(alloc, cp as u8) catch return false;
                } else if (cp < 0x800) {
                    out.append(alloc, (0xC0 | (cp >> 6)) as u8) catch return false;
                    out.append(alloc, (0x80 | (cp & 0x3F)) as u8) catch return false;
                } else {
                    out.append(alloc, (0xE0 | (cp >> 12)) as u8) catch return false;
                    out.append(alloc, (0x80 | ((cp >> 6) & 0x3F)) as u8) catch return false;
                    out.append(alloc, (0x80 | (cp & 0x3F)) as u8) catch return false;
                }
                continue;
            }
            const decoded_byte: u8 = switch (esc) {
                '"' => '"',
                '\\' => '\\',
                '/' => '/',
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                'b' => 0x08,
                'f' => 0x0C,
                else => return false,
            };
            out.append(alloc, decoded_byte) catch return false;
            i += 1;
        } else {
            out.append(alloc, c) catch return false;
            i += 1;
        }
    }
    return true;
}

fn decodeJsonStrAlloc(alloc: std.mem.Allocator, raw: string): ([]u8)? {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    if (!decodeJsonStrIntoList(alloc, raw, *out)) {
        out.deinit(alloc);
        return null;
    }
    return out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return null;
    };
}

fn jsonArgStringAlloc(alloc: std.mem.Allocator, args_json: string, key: string): ([]u8)? {
    const raw = findJsonFieldRaw(args_json, key) ?? return null;
    return decodeJsonStrAlloc(alloc, raw);
}

fn jsonArgUsize(args_json: string, key: string, default_val: usize): usize {
    const raw = findJsonFieldRaw(args_json, key) ?? return default_val;
    return std.fmt.parseInt(usize, raw, 10) catch default_val;
}

fn copyIntoOutBuf(out_buf: []u8, src: []const u8): usize {
    const n = if (src.len <= out_buf.len) src.len else out_buf.len;
    if (n > 0) @memcpy(out_buf[0..n], src[0..n]);
    return n;
}

// ============================================================================
// 6. ToolRegistry — Unified Built-In + Custom Tool Dispatcher
// ============================================================================

struct CustomToolEntry {
    name_buf: [64]u8 = [0; 64],
    name_len: usize = 0,
    handler: CustomToolHandler? = null,
    userdata: usize = 0,
    occupied: bool = false,
}

/// Unified tool registry mapping built-in coding tools (`read_file`, `write_file`,
/// `apply_patch`, `grep_search`, `exec_shell`) and custom tool callbacks (e.g.
/// `@cap/quickjs`, `@cap/wamr`, `cap:mcp`) to a single `dispatch` call.
pub struct ToolRegistry {
    custom_tools: [MAX_CUSTOM_TOOLS]CustomToolEntry = [CustomToolEntry{}; MAX_CUSTOM_TOOLS],
    custom_count: usize = 0,

    pub static fn init(): ToolRegistry {
        return ToolRegistry{};
    }

    /// Registers (or updates) a custom tool handler by `name`.
    pub fn registerTool(
        *_,
        name: string,
        handler: CustomToolHandler,
        userdata: usize,
    ): void! {
        if (name.len == 0 || name.len > 64) return ToolError.InvalidArgument;

        // Overwrite existing entry if already registered
        let i: usize = 0;
        while (i < _.custom_count) : (i += 1) {
            if (_.custom_tools[i].occupied &&
                std.mem.eql(u8, _.custom_tools[i].name_buf[0.._.custom_tools[i].name_len], name))
            {
                _.custom_tools[i].handler = handler;
                _.custom_tools[i].userdata = userdata;
                return;
            }
        }

        if (_.custom_count >= MAX_CUSTOM_TOOLS) return ToolError.RegistryFull;
        let entry = CustomToolEntry{
            name_len: name.len,
            handler: handler,
            userdata: userdata,
            occupied: true,
        };
        @memcpy(entry.name_buf[0..name.len], name);
        _.custom_tools[_.custom_count] = entry;
        _.custom_count += 1;
    }

    /// Returns the number of registered custom tools.
    pub fn customToolCount(): usize {
        return _.custom_count;
    }

    /// Dispatches tool `name` with JSON object `args_json`, writing bounded output into `out_buf`.
    /// Returns the number of bytes written to `out_buf`.
    pub fn dispatch(
        alloc: std.mem.Allocator,
        name: string,
        args_json: string,
        out_buf: []u8,
    ): usize! {
        // 1. Check custom tools first (allows plugins / QuickJS / WAMR / MCP hooks)
        let i: usize = 0;
        while (i < _.custom_count) : (i += 1) {
            if (_.custom_tools[i].occupied &&
                std.mem.eql(u8, _.custom_tools[i].name_buf[0.._.custom_tools[i].name_len], name))
            {
                if (h := _.custom_tools[i].handler) {
                    return try h(alloc, _.custom_tools[i].userdata, args_json, out_buf);
                }
            }
        }

        // 2. Built-in tools
        if (std.mem.eql(u8, name, "read_file")) {
            const path = jsonArgStringAlloc(alloc, args_json, "path") ?? return ToolError.InvalidArgument;
            defer alloc.free(path);
            const start_line = jsonArgUsize(args_json, "start_line", 1);
            const end_line = jsonArgUsize(args_json, "end_line", 0);
            const req_max = jsonArgUsize(args_json, "max_bytes", DEFAULT_MAX_TOOL_OUTPUT_BYTES);
            const eff_max = if (out_buf.len < req_max) out_buf.len else req_max;
            const data = try toolReadFile(alloc, path, start_line, end_line, eff_max);
            defer alloc.free(data);
            return copyIntoOutBuf(out_buf, data);
        }

        if (std.mem.eql(u8, name, "write_file")) {
            const path = jsonArgStringAlloc(alloc, args_json, "path") ?? return ToolError.InvalidArgument;
            defer alloc.free(path);
            const content = jsonArgStringAlloc(alloc, args_json, "content") ?? return ToolError.InvalidArgument;
            defer alloc.free(content);
            try toolWriteFile(path, content);
            return copyIntoOutBuf(out_buf, "ok");
        }

        if (std.mem.eql(u8, name, "apply_patch")) {
            const path = jsonArgStringAlloc(alloc, args_json, "path") ?? return ToolError.InvalidArgument;
            defer alloc.free(path);
            const search_opt = jsonArgStringAlloc(alloc, args_json, "search_block") ?? jsonArgStringAlloc(alloc, args_json, "search");
            const search = search_opt ?? return ToolError.InvalidArgument;
            defer alloc.free(search);
            const replace_opt = jsonArgStringAlloc(alloc, args_json, "replace_block") ?? jsonArgStringAlloc(alloc, args_json, "replace");
            const replace = replace_opt ?? return ToolError.InvalidArgument;
            defer alloc.free(replace);
            try toolApplyPatch(alloc, path, search, replace);
            return copyIntoOutBuf(out_buf, "ok");
        }

        if (std.mem.eql(u8, name, "grep_search")) {
            const root_opt = jsonArgStringAlloc(alloc, args_json, "root_dir") ?? jsonArgStringAlloc(alloc, args_json, "path");
            const root_dir = root_opt ?? return ToolError.InvalidArgument;
            defer alloc.free(root_dir);
            const pattern = jsonArgStringAlloc(alloc, args_json, "pattern") ?? return ToolError.InvalidArgument;
            defer alloc.free(pattern);
            const max_matches = jsonArgUsize(args_json, "max_matches", DEFAULT_MAX_GREP_MATCHES);
            const req_max = jsonArgUsize(args_json, "max_bytes", DEFAULT_MAX_TOOL_OUTPUT_BYTES);
            const eff_max = if (out_buf.len < req_max) out_buf.len else req_max;
            const data = try toolGrepSearch(alloc, root_dir, pattern, max_matches, eff_max);
            defer alloc.free(data);
            return copyIntoOutBuf(out_buf, data);
        }

        if (std.mem.eql(u8, name, "exec_shell")) {
            const cmd_opt = jsonArgStringAlloc(alloc, args_json, "cmd") ?? jsonArgStringAlloc(alloc, args_json, "command");
            const cmd = cmd_opt ?? return ToolError.InvalidArgument;
            defer alloc.free(cmd);
            const cwd_opt = jsonArgStringAlloc(alloc, args_json, "cwd");
            defer {
                if (c := cwd_opt) alloc.free(c);
            }
            const cwd: string = cwd_opt ?? "";
            const timeout_ms_sz = jsonArgUsize(args_json, "timeout_ms", DEFAULT_SHELL_TIMEOUT_MS);
            const timeout_ms: u32 = if (timeout_ms_sz > 0xFFFFFFFF) 0xFFFFFFFF else @intCast(timeout_ms_sz);
            const req_max = jsonArgUsize(args_json, "max_output_bytes", DEFAULT_MAX_TOOL_OUTPUT_BYTES);
            const eff_max = if (out_buf.len < req_max) out_buf.len else req_max;

            const res = try toolExecShell(alloc, cmd, cwd, timeout_ms, eff_max);
            defer alloc.free(res.output);
            return copyIntoOutBuf(out_buf, res.output);
        }

        return ToolError.UnknownTool;
    }
}

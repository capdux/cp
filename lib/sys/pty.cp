// Origin: /data/dev/capcode/src/io/standalonePty.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// lib/sys/pty.cp — Pure Safe Strict-RAII POSIX PTY Driver (`cap:sys/pty`)
// Provides real Linux/POSIX pseudo-terminal lifecycle via `/dev/ptmx` (`posix_openpt`,
// `grantpt`, `unlockpt`, `ptsname_r`, `ioctl(TIOCSWINSZ/TIOCGWINSZ)`, `fork`, `setsid`,
// `dup2`, `execv`), non-blocking master I/O, signal delivery, exit polling, and RAII `~init()`.
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations, integer fd handles only).

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub err PtyError {
    OpenPtmxFailed,
    GrantUnlockFailed,
    PtsNameFailed,
    ForkFailed,
    ResizeFailed,
    GetSizeFailed,
    Closed,
    InvalidArgument,
    InvalidSize,
    WriteFailed,
    SignalFailed,
    OutOfMemory,
}

@c struct CWinSize {
    ws_row: u16 = 24,
    ws_col: u16 = 80,
    ws_xpixel: u16 = 0,
    ws_ypixel: u16 = 0,
}

type OptCStr = cstr?;

@extern("c") fn posix_openpt(flags: i32): i32;
@extern("c") fn grantpt(fd: i32): i32;
@extern("c") fn unlockpt(fd: i32): i32;
@extern("c") fn ptsname_r(fd: i32, buf: *u8!, buflen: usize): i32;
@extern("c") fn open(path: cstr, flags: i32): i32;
@extern("c") fn ioctl(fd: i32, request: usize, arg: *CWinSize!): i32;
@extern("c") fn fcntl(fd: i32, cmd: i32, arg: i32): i32;
@extern("c") fn chdir(path: cstr): i32;
@extern("c") fn fork(): i32;
@extern("c") fn setsid(): i32;
@extern("c") fn dup2(oldfd: i32, newfd: i32): i32;
@extern("c") fn execv(path: cstr, argv: [*c]const OptCStr): i32;
@extern("c") fn _exit(status: i32);
@extern("c") fn read(fd: i32, buf: *u8!, count: usize): isize;
@extern("c") fn write(fd: i32, buf: [*]const u8!, count: usize): isize;
@extern("c") fn close(fd: i32): i32;
@extern("c") fn waitpid(pid: i32, status: *i32!, options: i32): i32;
@extern("c") fn kill(pid: i32, sig: i32): i32;

const PTY_O_RDWR: i32 = 2;
const PTY_O_NOCTTY: i32 = 0x100;
const PTY_O_NONBLOCK: i32 = 0x800;
const PTY_F_GETFL: i32 = 3;
const PTY_F_SETFL: i32 = 4;
const PTY_TIOCGWINSZ_LINUX: usize = 0x5413;
const PTY_TIOCSWINSZ_LINUX: usize = 0x5414;
const PTY_WNOHANG: i32 = 1;
const PTY_SIGTERM: i32 = 15;

/// Terminal window dimensions in character cells and optional pixels.
pub struct PtySize {
    pub cols: u16 = 80,
    pub rows: u16 = 24,
    pub xpixel: u16 = 0,
    pub ypixel: u16 = 0,
}

/// Configuration for spawning a child process attached to a POSIX PTY.
pub struct PtySpawnOptions {
    pub shell_path: []const u8 = "/bin/sh",
    pub arg0: []const u8 = "sh",
    pub command: ([]const u8)? = null,
    pub cwd: ([]const u8)? = null,
    pub cols: u16 = 80,
    pub rows: u16 = 24,
    pub nonblocking: bool = true,
}

/// Decoded child exit status reported by `pollExit` / `waitExit`.
pub struct PtyExitStatus {
    pub exited: bool = false,
    pub exit_code: i32 = 0,
    pub term_signal: i32 = 0,
    pub still_running: bool = true,
}

fn cstrLen(buf: []const u8): usize {
    let i: usize = 0;
    while (i < buf.len && buf[i] != 0) : (i += 1) {}
    return i;
}

fn copyCStr(dst: []u8, src: []const u8): bool {
    if (src.len == 0 || src.len >= dst.len) return false;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == 0) return false;
        dst[i] = src[i];
    }
    dst[src.len] = 0;
    return true;
}

fn decodeWaitStatus(raw_status: i32, out_code: *i32, out_sig: *i32) {
    const low = raw_status & 0x7F;
    if (low == 0) {
        out_code.* = (raw_status >> 8) & 0xFF;
        out_sig.* = 0;
    } else {
        out_code.* = 128 + low;
        out_sig.* = low;
    }
}

/// Real POSIX PTY session backed by `/dev/ptmx` with deterministic RAII `~init()` cleanup.
pub struct PtySession {
    master_fd: i32 = -1,
    child_pid: i32 = -1,
    slave_path_buf: [128]u8 = [0; 128],
    slave_path_len: usize = 0,
    pub cols: u16 = 80,
    pub rows: u16 = 24,
    pub exited: bool = false,
    pub exit_code: i32 = 0,
    pub term_signal: i32 = 0,
    active: bool = false,

    /// Opens an interactive `/bin/sh` session attached to a new POSIX PTY.
    pub static fn spawnShell(cols: u16, rows: u16): PtySession ! PtyError {
        return PtySession.spawn(PtySpawnOptions{
            cols: cols,
            rows: rows,
        });
    }

    /// Opens only the PTY master/slave pair without forking a child process.
    /// Useful for low-level terminal control, `TIOCSWINSZ`/`TIOCGWINSZ` tests, and custom exec flows.
    pub static fn openMasterOnly(cols: u16, rows: u16, nonblocking: bool): PtySession ! PtyError {
        if (cols == 0 || rows == 0) return PtyError.InvalidSize;

        let mfd: i32 = -1;
        let slave_name: [128]u8 = [0; 128];
        let ws = CWinSize{ ws_row: rows, ws_col: cols };
        unsafe {
            mfd = posix_openpt(PTY_O_RDWR | PTY_O_NOCTTY);
            if (mfd < 0) return PtyError.OpenPtmxFailed;
            if (grantpt(mfd) != 0 || unlockpt(mfd) != 0) {
                * = close(mfd);
                return PtyError.GrantUnlockFailed;
            }
            if (ptsname_r(mfd, &slave_name[0], slave_name.len) != 0) {
                * = close(mfd);
                return PtyError.PtsNameFailed;
            }
            * = ioctl(mfd, PTY_TIOCSWINSZ_LINUX, &ws);
            if (nonblocking) {
                const fl = fcntl(mfd, PTY_F_GETFL, 0);
                if (fl >= 0) {
                    * = fcntl(mfd, PTY_F_SETFL, fl | PTY_O_NONBLOCK);
                }
            }
        }

        let sess = PtySession{
            master_fd: mfd,
            child_pid: -1,
            slave_path_buf: slave_name,
            slave_path_len: cstrLen(slave_name[0..]),
            cols: cols,
            rows: rows,
            exited: true,
            exit_code: 0,
            term_signal: 0,
            active: true,
        };
        return sess;
    }

    /// Spawns a shell or command (`shell -c <command>`) attached to a freshly allocated POSIX PTY.
    pub static fn spawn(opts: PtySpawnOptions): PtySession ! PtyError {
        if (opts.cols == 0 || opts.rows == 0) return PtyError.InvalidSize;

        let shell_buf: [512]u8 = [0; 512];
        let arg0_buf: [256]u8 = [0; 256];
        let cmd_buf: [2048]u8 = [0; 2048];
        let cwd_buf: [1024]u8 = [0; 1024];

        if (!copyCStr(shell_buf[0..], opts.shell_path)) return PtyError.InvalidArgument;
        if (!copyCStr(arg0_buf[0..], opts.arg0)) return PtyError.InvalidArgument;

        let has_cmd = false;
        if (cmd_s := opts.command) {
            if (!copyCStr(cmd_buf[0..], cmd_s)) return PtyError.InvalidArgument;
            has_cmd = true;
        }
        let has_cwd = false;
        if (cwd_s := opts.cwd) {
            if (!copyCStr(cwd_buf[0..], cwd_s)) return PtyError.InvalidArgument;
            has_cwd = true;
        }

        let mfd: i32 = -1;
        let slave_name: [128]u8 = [0; 128];
        let ws = CWinSize{ ws_row: opts.rows, ws_col: opts.cols };
        unsafe {
            mfd = posix_openpt(PTY_O_RDWR | PTY_O_NOCTTY);
            if (mfd < 0) return PtyError.OpenPtmxFailed;
            if (grantpt(mfd) != 0 || unlockpt(mfd) != 0) {
                * = close(mfd);
                return PtyError.GrantUnlockFailed;
            }
            if (ptsname_r(mfd, &slave_name[0], slave_name.len) != 0) {
                * = close(mfd);
                return PtyError.PtsNameFailed;
            }
            * = ioctl(mfd, PTY_TIOCSWINSZ_LINUX, &ws);
        }

        let pid: i32 = -1;
        unsafe {
            pid = fork();
        }
        if (pid < 0) {
            unsafe { * = close(mfd); }
            return PtyError.ForkFailed;
        }

        if (pid == 0) {
            // Child process: establish new session, attach slave PTY as controlling terminal, exec.
            unsafe {
                * = close(mfd);
                * = setsid();
                const sname_ptr: cstr = @ptrCast(&slave_name[0]);
                const sfd = open(sname_ptr, PTY_O_RDWR);
                if (sfd < 0) _exit(127);
                * = dup2(sfd, 0);
                * = dup2(sfd, 1);
                * = dup2(sfd, 2);
                if (sfd > 2) * = close(sfd);

                if (has_cwd) {
                    const cwd_ptr: cstr = @ptrCast(&cwd_buf[0]);
                    if (chdir(cwd_ptr) != 0) _exit(126);
                }

                const shell_ptr: cstr = @ptrCast(&shell_buf[0]);
                const arg0_ptr: cstr = @ptrCast(&arg0_buf[0]);
                const dash_c: cstr = "-c";
                let argv: [4]OptCStr = [arg0_ptr, null, null, null];
                if (has_cmd) {
                    const cmd_ptr: cstr = @ptrCast(&cmd_buf[0]);
                    argv[1] = dash_c;
                    argv[2] = cmd_ptr;
                    argv[3] = null;
                }
                * = execv(shell_ptr, &argv[0]);
                _exit(127);
            }
        }

        if (opts.nonblocking) {
            unsafe {
                const fl = fcntl(mfd, PTY_F_GETFL, 0);
                if (fl >= 0) {
                    * = fcntl(mfd, PTY_F_SETFL, fl | PTY_O_NONBLOCK);
                }
            }
        }

        return PtySession{
            master_fd: mfd,
            child_pid: pid,
            slave_path_buf: slave_name,
            slave_path_len: cstrLen(slave_name[0..]),
            cols: opts.cols,
            rows: opts.rows,
            exited: false,
            exit_code: 0,
            term_signal: 0,
            active: true,
        };
    }

    ~init() {
        _.terminate();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn masterFd(): i32 {
        return _.master_fd;
    }

    pub fn childPid(): i32 {
        return _.child_pid;
    }

    pub fn isOpen(): bool {
        return _.master_fd >= 0;
    }

    pub fn slavePath(): []const u8 {
        return _.slave_path_buf[0.._.slave_path_len];
    }

    pub fn size(): PtySize {
        return PtySize{ cols: _.cols, rows: _.rows };
    }

    /// Queries the live PTY window size from the kernel via `ioctl(TIOCGWINSZ)`.
    pub fn querySize(): PtySize ! PtyError {
        if (_.master_fd < 0) return PtyError.Closed;
        let ws = CWinSize{};
        let rc: i32 = -1;
        unsafe {
            rc = ioctl(_.master_fd, PTY_TIOCGWINSZ_LINUX, &ws);
        }
        if (rc != 0) return PtyError.GetSizeFailed;
        return PtySize{
            cols: ws.ws_col,
            rows: ws.ws_row,
            xpixel: ws.ws_xpixel,
            ypixel: ws.ws_ypixel,
        };
    }

    /// Resizes the PTY window via `ioctl(TIOCSWINSZ)` and delivers `SIGWINCH` to the foreground group.
    pub fn resize(*_, cols: u16, rows: u16): void ! PtyError {
        if (_.master_fd < 0) return PtyError.Closed;
        if (cols == 0 || rows == 0) return PtyError.InvalidSize;
        let ws = CWinSize{ ws_row: rows, ws_col: cols };
        let rc: i32 = -1;
        unsafe {
            rc = ioctl(_.master_fd, PTY_TIOCSWINSZ_LINUX, &ws);
        }
        if (rc != 0) return PtyError.ResizeFailed;
        _.cols = cols;
        _.rows = rows;
    }

    /// Writes up to `data.len` bytes to the PTY master descriptor.
    pub fn writeInput(*_, data: []const u8): usize ! PtyError {
        if (_.master_fd < 0) return PtyError.Closed;
        if (data.len == 0) return 0;
        let n: isize = 0;
        unsafe {
            n = write(_.master_fd, data.ptr, data.len);
        }
        if (n < 0) return 0;
        return n as usize;
    }

    /// Writes the complete `data` slice to the PTY master descriptor (bounded retry for short writes).
    pub fn writeAll(*_, data: []const u8): void ! PtyError {
        if (_.master_fd < 0) return PtyError.Closed;
        let off: usize = 0;
        let spins: usize = 0;
        while (off < data.len) {
            let n: isize = 0;
            unsafe {
                n = write(_.master_fd, data[off..].ptr, data.len - off);
            }
            if (n > 0) {
                off += n as usize;
                spins = 0;
            } else {
                spins += 1;
                if (spins >= 64) return PtyError.WriteFailed;
            }
        }
    }

    /// Performs a single read into `buf`. Returns 0 if no data is immediately ready (non-blocking).
    pub fn readInto(*_, buf: []u8): usize ! PtyError {
        if (_.master_fd < 0) return PtyError.Closed;
        if (buf.len == 0) return 0;
        let n: isize = 0;
        unsafe {
            n = read(_.master_fd, &buf[0], buf.len);
        }
        if (n <= 0) return 0;
        return n as usize;
    }

    /// Drains currently available output bytes (up to 32 KiB per call) into `out`.
    pub fn readAvailable(*_, out: *OwnedBytes): usize {
        if (_.master_fd < 0) return 0;
        let buf: [4096]u8 = [0; 4096];
        let total: usize = 0;
        let rounds: usize = 0;
        while (rounds < 8) : (rounds += 1) {
            let n: isize = 0;
            unsafe {
                n = read(_.master_fd, &buf[0], buf.len);
            }
            if (n <= 0) break;
            out.appendSlice(buf[0..(n as usize)]) catch break;
            total += n as usize;
        }
        return total;
    }

    /// Sends a POSIX signal (e.g. `SIGINT = 2`, `SIGTERM = 15`) to the child process.
    pub fn sendSignal(*_, sig: i32): void ! PtyError {
        if (_.child_pid <= 0 || _.exited) return PtyError.Closed;
        let rc: i32 = -1;
        unsafe {
            rc = kill(_.child_pid, sig);
        }
        if (rc != 0) return PtyError.SignalFailed;
    }

    /// Non-blocking exit check via `waitpid(WNOHANG)`. Returns `true` once the child has exited.
    pub fn pollExit(*_): bool {
        if (_.exited || _.child_pid <= 0) return true;
        let raw_status: i32 = 0;
        let got: i32 = 0;
        unsafe {
            got = waitpid(_.child_pid, &raw_status, PTY_WNOHANG);
        }
        if (got == _.child_pid) {
            _.exited = true;
            decodeWaitStatus(raw_status, &_.exit_code, &_.term_signal);
            return true;
        }
        return false;
    }

    /// Blocking wait for child exit via `waitpid(0)`.
    pub fn waitExit(*_): PtyExitStatus {
        if (!_.exited && _.child_pid > 0) {
            let raw_status: i32 = 0;
            let got: i32 = 0;
            unsafe {
                got = waitpid(_.child_pid, &raw_status, 0);
            }
            if (got == _.child_pid) {
                _.exited = true;
                decodeWaitStatus(raw_status, &_.exit_code, &_.term_signal);
            }
        }
        return _.status();
    }

    /// Returns a snapshot of the session's exit status without blocking.
    pub fn status(): PtyExitStatus {
        return PtyExitStatus{
            exited: _.exited,
            exit_code: _.exit_code,
            term_signal: _.term_signal,
            still_running: !_.exited && _.child_pid > 0,
        };
    }

    /// Closes the master file descriptor and gracefully terminates/reaps any live child process.
    pub fn terminate(*_) {
        if (!_.active && _.master_fd < 0 && _.child_pid <= 0) return;
        if (_.master_fd >= 0) {
            unsafe { * = close(_.master_fd); }
            _.master_fd = -1;
        }
        if (_.child_pid > 0 && !_.exited) {
            let raw_status: i32 = 0;
            unsafe {
                * = kill(_.child_pid, PTY_SIGTERM);
                * = waitpid(_.child_pid, &raw_status, 0);
            }
            _.exited = true;
            decodeWaitStatus(raw_status, &_.exit_code, &_.term_signal);
        }
        _.active = false;
    }
}

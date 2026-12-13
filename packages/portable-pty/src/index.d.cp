// Type definitions for CP

export class PtySize {
    rows: u16,
    cols: u16,
    pixel_width: u16,
    pixel_height: u16,
    fn defaultSize(): PtySize;
    fn init(rows: u16, cols: u16): !PtySize;
    fn withPixels(rows: u16, cols: u16, pixel_width: u16, pixel_height: u16): !PtySize;
    fn cellCount(): u32;
    fn cellWidthPx(): u16;
    fn cellHeightPx(): u16;
    fn eql(other: PtySize): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class ExitStatus {
    exit_code: u32,
    signal: ([]u8)?,
    fn withExitCode(code: u32): ExitStatus;
    fn withSignal(allocator: std.mem.Allocator, sig_name: &[]u8): !ExitStatus;
    fn success(): bool;
    fn exitCode(): u32;
    fn signalName(): (&[]u8)?;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PtyBytePipe {
    buf: std.ArrayList(u8),
    read_offset: usize,
    eof: bool,
    fn init(): PtyBytePipe;
    fn write(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn available(): usize;
    fn read(_: auto, dst: []u8): usize;
    fn closeWrite(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { PtyError } from "./types.cp";
export class EnvEntry {
    key: []u8,
    value: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CommandBuilder {
    args: std.ArrayList([]u8),
    envs: std.ArrayList(EnvEntry),
    clear_env: bool,
    cwd_path: ([]u8)?,
    umask_val: u32?,
    is_default_prog: bool,
    controlling_tty: bool,
    fn new(allocator: std.mem.Allocator, program: &[]u8): !CommandBuilder;
    fn newDefaultProg(): CommandBuilder;
    fn fromArgv(allocator: std.mem.Allocator, argv: &[]&[]u8): !CommandBuilder;
    fn arg(_: auto, allocator: std.mem.Allocator, a: &[]u8): !void;
    fn addArgs(_: auto, allocator: std.mem.Allocator, more: &[]&[]u8): !void;
    fn env(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn envRemove(_: auto, allocator: std.mem.Allocator, key: &[]u8): !void;
    fn envClear(_: auto, allocator: std.mem.Allocator);
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn isEnvRemoved(key: &[]u8): bool;
    fn cwd(_: auto, allocator: std.mem.Allocator, dir: &[]u8): !void;
    fn getCwd(): (&[]u8)?;
    fn umask(_: auto, mask: u32);
    fn setControllingTty(_: auto, enabled: bool);
    fn getArgv(): &[][]u8;
    fn programName(): (&[]u8)?;
    fn argCount(): usize;
    fn buildWindowsCommandLine(allocator: std.mem.Allocator): ![]u8;
    fn buildPosixShellLine(allocator: std.mem.Allocator): ![]u8;
    fn buildEnvBlock(allocator: std.mem.Allocator): ![]u8;
    fn clone(allocator: std.mem.Allocator): !CommandBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn appendWindowsQuotedArg(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: &[]u8): !void;
export fn appendPosixQuotedArg(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: &[]u8): !void;
import { CommandBuilder } from "./cmdbuilder.cp";
import { PtyError } from "./types.cp";
export fn pathListSeparator(is_windows: bool): u8;
export fn splitPathDirs(allocator: std.mem.Allocator, path_env: &[]u8, is_windows: bool): ![]&[]u8;
export fn isExplicitExecutablePath(prog: &[]u8): bool;
export fn hasWindowsExecutableExt(prog: &[]u8): bool;
export fn buildPathCandidates(allocator: std.mem.Allocator, program: &[]u8, path_env: &[]u8, is_windows: bool): ![][]u8;
export fn resolveDefaultShell(env_shell: (&[]u8)?, comspec: (&[]u8)?, is_windows: bool): &[]u8;
export fn parseWindowsCommandLine(allocator: std.mem.Allocator, cmdline: &[]u8): ![][]u8;
export class ResolvedEnvVar {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn resolveEnvironment(allocator: std.mem.Allocator, base_env: &[]&[]u8, cmd: &CommandBuilder): ![]ResolvedEnvVar;
export fn applyDefaultTerminalEnv(allocator: std.mem.Allocator, cmd: &mut CommandBuilder): !void;
import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBytePipe, PtyError, PtySize } from "./types.cp";
export class TermiosConfig {
    echo: bool,
    canonical: bool,
    isig: bool,
    opost: bool,
    onlcr: bool,
    icrnl: bool,
    iutf8: bool,
    fn cooked(): TermiosConfig;
    fn raw(): TermiosConfig;
    fn isRaw(): bool;
}

export class UnixPtyState {
    master_fd: i32,
    slave_fd: i32,
    pts_name: []u8,
    winsize: Winsize,
    termios: TermiosConfig,
    master_to_slave: PtyBytePipe,
    slave_to_master: PtyBytePipe,
    writer_taken: bool,
    process_group_leader: i32?,
    closed: bool,
    fn create(allocator: std.mem.Allocator, master_fd: i32, slave_fd: i32, pts_idx: u32, size: PtySize): !UnixPtyState;
    fn resize(_: auto, size: PtySize): !void;
    fn getSize(): !PtySize;
    fn setRawMode(_: auto);
    fn setCookedMode(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class UnixChild {
    pid: u32,
    command_line: []u8,
    status: ExitStatus?,
    killed: bool,
    fn spawn(allocator: std.mem.Allocator, pid: u32, cmd: &CommandBuilder, pty: &mut UnixPtyState): !UnixChild;
    fn processId(): u32;
    fn completeWithCode(_: auto, code: u32);
    fn kill(_: auto, allocator: std.mem.Allocator): !void;
    fn tryWait(): ExitStatus?;
    fn isRunning(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class UnixPtySystem {
    next_fd: i32,
    next_pts: u32,
    next_pid: u32,
    fn init(): UnixPtySystem;
    fn openPty(_: auto, allocator: std.mem.Allocator, size: PtySize): !UnixPtyState;
    fn spawnChild(_: auto, allocator: std.mem.Allocator, cmd: &CommandBuilder, pty: &mut UnixPtyState): !UnixChild;
}

export fn masterWrite(allocator: std.mem.Allocator, pty: &mut UnixPtyState, data: &[]u8): !usize;
export fn masterRead(pty: &mut UnixPtyState, dst: []u8): !usize;
export fn slaveWrite(allocator: std.mem.Allocator, pty: &mut UnixPtyState, data: &[]u8): !usize;
export fn slaveRead(pty: &mut UnixPtyState, dst: []u8): !usize;
import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBytePipe, PtyError, PtySize } from "./types.cp";
export class ProcThreadAttributeList {
    max_attributes: u32,
    count: u32,
    pseudoconsole_handle: usize?,
    initialized: bool,
    fn withCapacity(max_attributes: u32): !ProcThreadAttributeList;
    fn setPseudoConsole(_: auto, hpc: usize): !void;
    fn hasPseudoConsole(): bool;
    fn deinit(_: auto);
}

export class PseudoConsole {
    handle_id: usize,
    size: Coord,
    flags: u32,
    input_pipe: PtyBytePipe,
    output_pipe: PtyBytePipe,
    closed: bool,
    fn create(handle_id: usize, size: PtySize, inherit_cursor: bool): !PseudoConsole;
    fn resize(_: auto, size: PtySize): !void;
    fn currentSize(): PtySize;
    fn writeInput(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn readOutput(_: auto, dst: []u8): !usize;
    fn injectOutput(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn close(_: auto, allocator: std.mem.Allocator);
}

export class WinChild {
    pid: u32,
    command_line: []u8,
    creation_flags: u32,
    status: ExitStatus?,
    fn spawn(allocator: std.mem.Allocator, pid: u32, cmd: &CommandBuilder, con: &PseudoConsole): !WinChild;
    fn processId(): u32;
    fn terminate(_: auto, exit_code: u32);
    fn tryWait(): ExitStatus?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ConPtySystem {
    next_hpc: usize,
    next_pid: u32,
    fn init(): ConPtySystem;
    fn openConPty(_: auto, size: PtySize, inherit_cursor: bool): !PseudoConsole;
    fn spawnChild(_: auto, allocator: std.mem.Allocator, cmd: &CommandBuilder, con: &PseudoConsole): !WinChild;
}

import { PtyBytePipe, PtyError, PtySize } from "./types.cp";
export class SerialConfig {
    baud_rate: u32,
    data_bits: DataBits,
    parity: Parity,
    stop_bits: StopBits,
    flow_control: FlowControl,
    timeout_ms: u32,
    fn defaults(): SerialConfig;
    fn highSpeed115200(): SerialConfig;
    fn validate(): !void;
    fn formatShort(allocator: std.mem.Allocator): ![]u8;
}

export class SerialTty {
    port_name: []u8,
    config: SerialConfig,
    size: PtySize,
    is_open: bool,
    rx: PtyBytePipe,
    tx: PtyBytePipe,
    fn new(allocator: std.mem.Allocator, port_name: &[]u8): !SerialTty;
    fn setBaudRate(_: auto, baud: u32): !void;
    fn setDataBits(_: auto, bits: DataBits);
    fn setParity(_: auto, parity: Parity);
    fn setStopBits(_: auto, stop: StopBits);
    fn setFlowControl(_: auto, flow: FlowControl);
    fn open(_: auto, size: PtySize): !void;
    fn resize(_: auto, size: PtySize): !void;
    fn write(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn read(_: auto, dst: []u8): !usize;
    fn loopbackFlush(_: auto, allocator: std.mem.Allocator): !usize;
    fn close(_: auto, allocator: std.mem.Allocator);
}

export fn isStandardBaudRate(baud: u32): bool;
import { CommandBuilder } from "./cmdbuilder.cp";
import { ExitStatus, PtyBackend, PtyError, PtySize } from "./types.cp";
import { UnixChild, UnixPtyState, UnixPtySystem, masterRead, masterWrite, slaveRead, slaveWrite } from "./unix.cp";
import { ConPtySystem, PseudoConsole, WinChild } from "./win_conpty.cp";
export class NativePtySystem {
    backend: PtyBackend,
    unix_sys: UnixPtySystem,
    win_sys: ConPtySystem,
    fn initNative(): NativePtySystem;
    fn initWithBackend(backend: PtyBackend): NativePtySystem;
    fn openUnixPty(_: auto, allocator: std.mem.Allocator, size: PtySize): !UnixPtyState;
    fn openWinConPty(_: auto, size: PtySize, inherit_cursor: bool): !PseudoConsole;
    fn backendName(): &[]u8;
}

export class ManagedSession {
    id: u64,
    label: []u8,
    pty: UnixPtyState,
    child: UnixChild?,
    resize_count: u32,
    signal_count: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PtySessionManager {
    system: NativePtySystem,
    sessions: std.ArrayList(ManagedSession),
    next_id: u64,
    fn init(): PtySessionManager;
    fn createSession(_: auto, allocator: std.mem.Allocator, label: &[]u8, size: PtySize): !u64;
    fn findIndex(id: u64): usize?;
    fn spawnInSession(_: auto, allocator: std.mem.Allocator, id: u64, cmd: &CommandBuilder): !u32;
    fn resizeSession(_: auto, id: u64, size: PtySize): !void;
    fn resizeAll(_: auto, size: PtySize): !usize;
    fn sendSignal(_: auto, allocator: std.mem.Allocator, id: u64, sig: PtySignal): !void;
    fn writeInput(_: auto, allocator: std.mem.Allocator, id: u64, data: &[]u8): !usize;
    fn readOutput(_: auto, id: u64, dst: []u8): !usize;
    fn writeSlaveOutput(_: auto, allocator: std.mem.Allocator, id: u64, data: &[]u8): !usize;
    fn readSlaveInput(_: auto, id: u64, dst: []u8): !usize;
    fn sessionCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatCsiResizeSequence(allocator: std.mem.Allocator, size: PtySize): ![]u8;
export fn formatOscTitleSequence(allocator: std.mem.Allocator, title: &[]u8): ![]u8;
export class ControlChars {
    cc: [16]u8,
    fn posixDefaults(): ControlChars;
    fn get(index: usize): u8;
    fn set(_: auto, index: usize, val: u8);
    fn isInterruptByte(b: u8): bool;
    fn isEofByte(b: u8): bool;
}

export class WinConsoleMode {
    input_mode: u32,
    output_mode: u32,
    fn virtualTerminalDefaults(): WinConsoleMode;
    fn cookedDefaults(): WinConsoleMode;
    fn hasVirtualTerminalInput(): bool;
    fn hasVirtualTerminalOutput(): bool;
    fn enableRawVt(_: auto);
}

export class SerialLineSignals {
    dtr: bool,
    rts: bool,
    cts: bool,
    dsr: bool,
    cd: bool,
    ri: bool,
    fn defaults(): SerialLineSignals;
    fn setDtr(_: auto, active: bool);
    fn setRts(_: auto, active: bool);
    fn isReadyToTransmit(): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn stripAnsiEscapes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
import { PtySize } from "./types.cp";
export class CsiCommand {
    final_byte: u8,
    param_count: u8,
    params: [4]u16,
    fn paramOr(index: usize, fallback: u16): u16;
}

export class VtStreamParser {
    state: VtParserState,
    csi_params: [4]u16,
    csi_param_idx: u8,
    csi_has_digit: bool,
    osc_buf: std.ArrayList(u8),
    bell_count: u32,
    csi_count: u32,
    fn init(): VtStreamParser;
    fn resetCsi(_: auto);
    fn feed(_: auto, allocator: std.mem.Allocator, data: &[]u8, out: &mut std.ArrayList(VtEvent)): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PtyScreenBuffer {
    rows: u16,
    cols: u16,
    cursor_row: u16,
    cursor_col: u16,
    cells: []u8,
    window_title: ([]u8)?,
    fn init(allocator: std.mem.Allocator, size: PtySize): !PtyScreenBuffer;
    fn clear(_: auto);
    fn scrollUp(_: auto);
    fn putChar(_: auto, ch: u8);
    fn lineFeed(_: auto);
    fn applyEvent(_: auto, allocator: std.mem.Allocator, ev: VtEvent): !void;
    fn rowSlice(row: u16): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PtyTranscript {
    lines: std.ArrayList([]u8),
    current_line: std.ArrayList(u8),
    total_bytes: usize,
    fn init(): PtyTranscript;
    fn pushBytes(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn flush(_: auto, allocator: std.mem.Allocator): !void;
    fn lineCount(): usize;
    fn lineAt(index: usize): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}


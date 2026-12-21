// Interprocess Communication anonymous and named pipes
// mirroring `crates.io/miow@0.6.1/src/pipe.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import {
    WIN_FALSE,
    MiowError,
    DurationSpec,
    IoCountResult,
    OverlappedCountResult,
    PIPE_ACCESS_INBOUND,
    PIPE_ACCESS_OUTBOUND,
    PIPE_ACCESS_DUPLEX,
    FILE_FLAG_FIRST_PIPE_INSTANCE,
    FILE_FLAG_OVERLAPPED,
    PIPE_TYPE_BYTE,
    PIPE_TYPE_MESSAGE,
    PIPE_READMODE_BYTE,
    PIPE_READMODE_MESSAGE,
    PIPE_REJECT_REMOTE_CLIENTS,
    PIPE_UNLIMITED_INSTANCES,
    ERROR_ACCESS_DENIED,
    ERROR_BROKEN_PIPE,
    ERROR_FILE_NOT_FOUND,
    ERROR_INVALID_HANDLE,
    ERROR_INVALID_PARAMETER,
    ERROR_NOT_ENOUGH_MEMORY,
    ERROR_PIPE_BUSY,
    ERROR_PIPE_NOT_CONNECTED,
    WAIT_TIMEOUT,
    setFlagBits,
    dur2ms,
} from "./constants.cp";
import { Handle, HandleOverlappedResult, allocHandle } from "./handle.cp";
import { Overlapped } from "./overlapped.cp";
import { CompletionPort } from "./iocp.cp";

pub enum PipeMode { Byte, Message }
pub enum PipeState { Listening, Connected, Disconnected, Closed }

/// Win32 `SECURITY_ATTRIBUTES` descriptor passed to `NamedPipeBuilder.withSecurityAttributes`.
pub struct SecurityAttributes {
    pub n_length: u32,
    pub lp_security_descriptor: usize,
    pub b_inherit_handle: i32,

    pub static fn defaultAttrs(): SecurityAttributes {
        return SecurityAttributes { n_length: 24, lp_security_descriptor: 0, b_inherit_handle: WIN_FALSE };
    }
}

/// Shared backing buffer connecting `AnonRead` and `AnonWrite`.
pub struct AnonPipeChannel {
    pub alloc: std.mem.Allocator,
    pub buf: std.ArrayList(u8),
    pub read_pos: usize,
    pub buffer_size: u32,
    pub write_closed: bool,
    pub read_closed: bool,
}

/// Readable half of an anonymous pipe (`miow::pipe::AnonRead`).
pub struct AnonRead {
    pub handle: Handle,
    pub channel: *AnonPipeChannel,

    pub fn read(*_, buf: []u8): IoCountResult {
        if (!_.handle.isValid()) return IoCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        const avail = if (_.channel.read_pos < _.channel.buf.items.len)
            (_.channel.buf.items.len - _.channel.read_pos) else 0;
        if (avail == 0 or buf.len == 0) return IoCountResult.ok(0);
        const n: usize = if (avail < buf.len) avail else buf.len;
        std.mem.copyForwards(u8, buf[0..n], _.channel.buf.items[_.channel.read_pos .. _.channel.read_pos + n]);
        _.channel.read_pos += n;
        if (_.channel.read_pos == _.channel.buf.items.len) {
            _.channel.buf.clearRetainingCapacity();
            _.channel.read_pos = 0;
        }
        return IoCountResult.ok(n);
    }

    pub fn asRawHandle(): usize { return _.handle.raw(); }
    pub fn intoRawHandle(*_): usize { return _.handle.intoRaw(); }
    pub fn close(*_) {
        _.channel.read_closed = true;
        _.handle.close();
    }
}

/// Writable half of an anonymous pipe (`miow::pipe::AnonWrite`).
pub struct AnonWrite {
    pub handle: Handle,
    pub channel: *AnonPipeChannel,

    pub fn write(*_, buf: []const u8): IoCountResult {
        if (!_.handle.isValid()) return IoCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        if (_.channel.read_closed) return IoCountResult.failed(MiowError.fromOsError(ERROR_BROKEN_PIPE));
        _.channel.buf.appendSlice(_.channel.alloc, buf) catch {
            return IoCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
        };
        return IoCountResult.ok(buf.len);
    }

    pub fn flush(): MiowError {
        return if (_.handle.isValid()) MiowError.ok() else MiowError.fromOsError(ERROR_INVALID_HANDLE);
    }

    pub fn asRawHandle(): usize { return _.handle.raw(); }
    pub fn intoRawHandle(*_): usize { return _.handle.intoRaw(); }
    pub fn close(*_) {
        _.channel.write_closed = true;
        _.handle.close();
    }
}

/// Pair returned by `anonymous(alloc, buffer_size)`.
pub struct AnonPipePair {
    pub reader: AnonRead,
    pub writer: AnonWrite,
    pub channel: *AnonPipeChannel,

    pub fn deinit(*_) {
        _.reader.close();
        _.writer.close();
        const a = _.channel.alloc;
        _.channel.buf.deinit(a);
        a.destroy(_.channel);
    }
}

/// Creates a new anonymous in-memory pipe returning linked `(AnonRead, AnonWrite)` ends.
pub fn anonymous(alloc: std.mem.Allocator, buffer_size: u32): !AnonPipePair {
    let ch = try unsafe { alloc.create(AnonPipeChannel) };
    ch.* = AnonPipeChannel {
        alloc: alloc,
        buf: std.ArrayList(u8).empty,
        read_pos: 0,
        buffer_size: buffer_size,
        write_closed: false,
        read_closed: false,
    };
    return AnonPipePair {
        reader: AnonRead { handle: Handle.new(allocHandle()), channel: ch },
        writer: AnonWrite { handle: Handle.new(allocHandle()), channel: ch },
        channel: ch,
    };
}

/// Encodes a UTF-8 pipe name into null-terminated UTF-16LE code units (`CreateNamedPipeW`).
pub fn encodePipeNameUtf16(alloc: std.mem.Allocator, addr: []const u8): !std.ArrayList(u16) {
    let out = std.ArrayList(u16).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < addr.len) {
        try out.append(alloc, addr[i] as u16);
        i += 1;
    }
    try out.append(alloc, 0);
    return out;
}

const MAX_TRACKED_PIPES: usize = 64;

struct PipeRegistrySlot {
    active: bool,
    name_buf: [128]u8,
    name_len: usize,
    instances: u32,
    max_instances: u32,
    listening: bool,
}

let g_pipe_registry: [64]PipeRegistrySlot = undefined;
let g_pipe_registry_init: bool = false;

fn ensurePipeRegistry() {
    if (g_pipe_registry_init) return;
    let i: usize = 0;
    while (i < MAX_TRACKED_PIPES) {
        g_pipe_registry[i] = PipeRegistrySlot {
            active: false, name_buf: [0; 128], name_len: 0,
            instances: 0, max_instances: PIPE_UNLIMITED_INSTANCES, listening: false,
        };
        i += 1;
    }
    g_pipe_registry_init = true;
}

fn findPipeSlot(name: []const u8): usize? {
    ensurePipeRegistry();
    let i: usize = 0;
    while (i < MAX_TRACKED_PIPES) {
        if (g_pipe_registry[i].active and g_pipe_registry[i].name_len == name.len) {
            if (bytesEq(g_pipe_registry[i].name_buf[0..name.len], name)) return i;
        }
        i += 1;
    }
    return null;
}

fn registerPipeInstance(name: []const u8, first_only: bool, max_instances: u32): MiowError {
    ensurePipeRegistry();
    if (name.len == 0 or name.len > 128) return MiowError.fromOsError(ERROR_INVALID_PARAMETER);
    if (idx := findPipeSlot(name)) {
        if (first_only) return MiowError.fromOsError(ERROR_ACCESS_DENIED);
        if (g_pipe_registry[idx].max_instances != PIPE_UNLIMITED_INSTANCES
            and g_pipe_registry[idx].instances >= g_pipe_registry[idx].max_instances)
        {
            return MiowError.fromOsError(ERROR_PIPE_BUSY);
        }
        g_pipe_registry[idx].instances += 1;
        g_pipe_registry[idx].listening = true;
        return MiowError.ok();
    }
    let i: usize = 0;
    while (i < MAX_TRACKED_PIPES) {
        if (!g_pipe_registry[i].active) {
            g_pipe_registry[i].active = true;
            std.mem.copyForwards(u8, g_pipe_registry[i].name_buf[0..name.len], name);
            g_pipe_registry[i].name_len = name.len;
            g_pipe_registry[i].instances = 1;
            g_pipe_registry[i].max_instances = max_instances;
            g_pipe_registry[i].listening = true;
            return MiowError.ok();
        }
        i += 1;
    }
    return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
}

fn unregisterPipeInstance(name: []const u8) {
    if (idx := findPipeSlot(name)) {
        if (g_pipe_registry[idx].instances > 1) {
            g_pipe_registry[idx].instances -= 1;
        } else {
            g_pipe_registry[idx].active = false;
            g_pipe_registry[idx].instances = 0;
            g_pipe_registry[idx].listening = false;
        }
    }
}

/// Result of `NamedPipe.connectOverlapped`.
pub struct PipeConnectResult {
    pub err: MiowError,
    pub connected_immediately: bool,

    pub static fn immediate(): PipeConnectResult { return PipeConnectResult { err: MiowError.ok(), connected_immediately: true }; }
    pub static fn pending(): PipeConnectResult { return PipeConnectResult { err: MiowError.ok(), connected_immediately: false }; }
    pub static fn failed(err: MiowError): PipeConnectResult { return PipeConnectResult { err: err, connected_immediately: false }; }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Result of `NamedPipeBuilder.create` / `NamedPipe.new`.
pub struct NamedPipeCreateResult {
    pub err: MiowError,
    pub pipe: NamedPipe?,
    pub fn isOk(): bool { return _.err.isOk() and _.pipe != null; }
}

/// A named pipe server instance supporting synchronous and overlapped I/O.
pub struct NamedPipe {
    pub handle: Handle,
    pub alloc: std.mem.Allocator,
    pub name_utf8: []u8,
    pub open_mode: u32,
    pub pipe_mode: u32,
    pub max_instances: u32,
    pub out_buffer_size: u32,
    pub in_buffer_size: u32,
    pub state: PipeState,
    pub client_waiting: bool,
    pub threadlocal_ov: Overlapped,

    pub static fn new(alloc: std.mem.Allocator, addr: []const u8): NamedPipeCreateResult {
        let builder = NamedPipeBuilder.new(alloc, addr);
        defer builder.deinit();
        return builder.create();
    }

    pub static fn wait(addr: []const u8, timeout: DurationSpec?): MiowError {
        * = dur2ms(timeout);
        if (idx := findPipeSlot(addr)) {
            return if (g_pipe_registry[idx].listening) MiowError.ok() else MiowError.fromOsError(WAIT_TIMEOUT);
        }
        return MiowError.fromOsError(ERROR_FILE_NOT_FOUND);
    }

    pub fn deinit(*_) {
        if (_.state != PipeState.Closed) {
            unregisterPipeInstance(_.name_utf8);
            _.state = PipeState.Closed;
        }
        unsafe { _.alloc.free(_.name_utf8); }
        _.handle.deinit();
    }

    pub fn asRawHandle(): usize { return _.handle.raw(); }
    pub fn intoRawHandle(*_): usize { return _.handle.intoRaw(); }
    pub fn name(): []const u8 { return _.name_utf8; }
    pub fn acceptClientArrival(*_) { _.client_waiting = true; }
    pub fn drainToClient(): []const u8 { return _.handle.writtenBytes(); }

    pub fn connect(*_): MiowError {
        if (!_.handle.isValid() or _.state == PipeState.Closed) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        _.state = PipeState.Connected;
        _.client_waiting = false;
        if (idx := findPipeSlot(_.name_utf8)) { g_pipe_registry[idx].listening = false; }
        return MiowError.ok();
    }

    pub fn connectOverlapped(*_, overlapped: *Overlapped, port: *CompletionPort?): PipeConnectResult {
        if (!_.handle.isValid() or _.state == PipeState.Closed) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return PipeConnectResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        if (_.state == PipeState.Connected or _.client_waiting) {
            _.state = PipeState.Connected;
            _.client_waiting = false;
            overlapped.markCompleted(0, 0);
            if (p := port) { * = p.postForHandle(_.handle.raw(), 0, overlapped.raw()); }
            return PipeConnectResult.immediate();
        }
        overlapped.markPending();
        return PipeConnectResult.pending();
    }

    pub fn disconnect(*_): MiowError {
        if (!_.handle.isValid() or _.state == PipeState.Closed) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        _.state = PipeState.Disconnected;
        if (idx := findPipeSlot(_.name_utf8)) { g_pipe_registry[idx].listening = true; }
        return MiowError.ok();
    }

    pub fn feedFromClient(*_, data: []const u8): MiowError {
        if ((_.open_mode & PIPE_ACCESS_INBOUND) == 0) return MiowError.fromOsError(ERROR_ACCESS_DENIED);
        return _.handle.feedReadable(data);
    }

    pub fn read(*_, buf: []u8): IoCountResult {
        if (_.state != PipeState.Connected) return IoCountResult.failed(MiowError.fromOsError(ERROR_PIPE_NOT_CONNECTED));
        if ((_.open_mode & PIPE_ACCESS_INBOUND) == 0) return IoCountResult.failed(MiowError.fromOsError(ERROR_ACCESS_DENIED));
        return _.handle.readOverlappedWait(buf, &_.threadlocal_ov);
    }

    pub fn write(*_, buf: []const u8): IoCountResult {
        if (_.state != PipeState.Connected) return IoCountResult.failed(MiowError.fromOsError(ERROR_PIPE_NOT_CONNECTED));
        if ((_.open_mode & PIPE_ACCESS_OUTBOUND) == 0) return IoCountResult.failed(MiowError.fromOsError(ERROR_ACCESS_DENIED));
        return _.handle.writeOverlappedWait(buf, &_.threadlocal_ov);
    }

    pub fn flush(): MiowError {
        if (!_.handle.isValid() or _.state == PipeState.Closed) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        return MiowError.ok();
    }

    pub fn readOverlapped(*_, buf: []u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.state != PipeState.Connected) {
            overlapped.markFailed(ERROR_PIPE_NOT_CONNECTED);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_PIPE_NOT_CONNECTED));
        }
        const res = _.handle.readOverlapped(buf, overlapped);
        if (res.isOk()) {
            if (n := res.bytes) {
                if (p := port) { * = p.postForHandle(_.handle.raw(), n as u32, overlapped.raw()); }
            }
        }
        return res;
    }

    pub fn writeOverlapped(*_, buf: []const u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.state != PipeState.Connected) {
            overlapped.markFailed(ERROR_PIPE_NOT_CONNECTED);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_PIPE_NOT_CONNECTED));
        }
        const res = _.handle.writeOverlapped(buf, overlapped);
        if (res.isOk()) {
            if (n := res.bytes) {
                if (p := port) { * = p.postForHandle(_.handle.raw(), n as u32, overlapped.raw()); }
            }
        }
        return res;
    }

    pub fn result(overlapped: *Overlapped): HandleOverlappedResult {
        return _.handle.getOverlappedResult(overlapped, WIN_FALSE);
    }
}

/// Builder for configuring and creating a `NamedPipe` (`miow::pipe::NamedPipeBuilder`).
pub struct NamedPipeBuilder {
    pub alloc: std.mem.Allocator,
    pub name_utf8: []const u8,
    pub name_utf16: std.ArrayList(u16),
    pub dw_open_mode: u32,
    pub dw_pipe_mode: u32,
    pub n_max_instances: u32,
    pub n_out_buffer_size: u32,
    pub n_in_buffer_size: u32,
    pub n_default_timeout: u32,

    pub static fn new(alloc: std.mem.Allocator, addr: []const u8): NamedPipeBuilder {
        let wide = encodePipeNameUtf16(alloc, addr) catch std.ArrayList(u16).empty;
        return NamedPipeBuilder {
            alloc: alloc,
            name_utf8: addr,
            name_utf16: wide,
            dw_open_mode: PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
            dw_pipe_mode: PIPE_TYPE_BYTE,
            n_max_instances: PIPE_UNLIMITED_INSTANCES,
            n_out_buffer_size: 65536,
            n_in_buffer_size: 65536,
            n_default_timeout: 0,
        };
    }

    pub fn deinit(*_) { _.name_utf16.deinit(_.alloc); }

    pub fn inbound(*_, allowed: bool): *NamedPipeBuilder {
        setFlagBits(&_.dw_open_mode, allowed, PIPE_ACCESS_INBOUND);
        return _;
    }

    pub fn outbound(*_, allowed: bool): *NamedPipeBuilder {
        setFlagBits(&_.dw_open_mode, allowed, PIPE_ACCESS_OUTBOUND);
        return _;
    }

    pub fn first(*_, is_first: bool): *NamedPipeBuilder {
        setFlagBits(&_.dw_open_mode, is_first, FILE_FLAG_FIRST_PIPE_INSTANCE);
        return _;
    }

    pub fn acceptRemote(*_, accept: bool): *NamedPipeBuilder {
        setFlagBits(&_.dw_pipe_mode, !accept, PIPE_REJECT_REMOTE_CLIENTS);
        return _;
    }

    pub fn maxInstances(*_, instances: u8): *NamedPipeBuilder { _.n_max_instances = instances as u32; return _; }
    pub fn outBufferSize(*_, buffer: u32): *NamedPipeBuilder { _.n_out_buffer_size = buffer; return _; }
    pub fn inBufferSize(*_, buffer: u32): *NamedPipeBuilder { _.n_in_buffer_size = buffer; return _; }
    pub fn defaultTimeout(*_, ms: u32): *NamedPipeBuilder { _.n_default_timeout = ms; return _; }

    pub fn pipeMode(*_, mode: PipeMode): *NamedPipeBuilder {
        if (mode == PipeMode.Message) {
            setFlagBits(&_.dw_pipe_mode, true, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE);
        } else {
            setFlagBits(&_.dw_pipe_mode, false, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE);
            _.dw_pipe_mode = _.dw_pipe_mode | PIPE_TYPE_BYTE | PIPE_READMODE_BYTE;
        }
        return _;
    }

    pub fn create(*_): NamedPipeCreateResult { return _.withSecurityAttributes(null); }

    pub fn withSecurityAttributes(*_, attrs: SecurityAttributes?): NamedPipeCreateResult {
        * = attrs;
        const first_only = (_.dw_open_mode & FILE_FLAG_FIRST_PIPE_INSTANCE) != 0;
        const reg_err = registerPipeInstance(_.name_utf8, first_only, _.n_max_instances);
        if (reg_err.isErr()) return NamedPipeCreateResult { err: reg_err, pipe: null };
        const name_copy = unsafe { _.alloc.dupe(u8, _.name_utf8) } catch {
            unregisterPipeInstance(_.name_utf8);
            return NamedPipeCreateResult { err: MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY), pipe: null };
        };
        const pipe = NamedPipe {
            handle: Handle.newBuffered(_.alloc),
            alloc: _.alloc,
            name_utf8: name_copy,
            open_mode: _.dw_open_mode,
            pipe_mode: _.dw_pipe_mode,
            max_instances: _.n_max_instances,
            out_buffer_size: _.n_out_buffer_size,
            in_buffer_size: _.n_in_buffer_size,
            state: PipeState.Listening,
            client_waiting: false,
            threadlocal_ov: Overlapped.initializeWithAutoresetEvent(),
        };
        return NamedPipeCreateResult { err: MiowError.ok(), pipe: pipe };
    }
}

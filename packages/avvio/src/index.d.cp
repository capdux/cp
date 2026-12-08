// Type definitions for CP

import { strEq } from "cap:ascii";
import { ErrorCode, ErrorDetail, makeRootPluginBooted, makeParentPluginLoaded, makePluginFailed } from "./errors.cp";
import { TimeTree } from "./time_tree.cp";
import { ContextPtr, PluginOpts, HookResult, PluginRecord } from "./plugin.cp";
export class ExposeOptions {
    use_key: &[]u8,
    after_key: &[]u8,
    ready_key: &[]u8,
    on_close_key: &[]u8,
    close_key: &[]u8,
}

export class BootOptions {
    autostart: bool,
    timeout: u64,
    expose: ExposeOptions,
    server: ContextPtr,
    clock_fn: (&() => i64)?,
}

export enum EventKind {
    Start,
    PreReady,
    Close,
    PluginStart,
    PluginLoaded
}

export class ReadyEntry {
    cb: &((&[]u8)?, ContextPtr) => void,
}

export class CloseEntry {
    cb: &(ContextPtr) => HookResult,
}

export class ListenerEntry {
    event: EventKind,
    cb: &(EventKind, ContextPtr) => void,
    once: bool,
    fired: bool,
}

export class Boot {
    alloc: std.mem.Allocator,
    opts: BootOptions,
    server: ContextPtr,
    started: bool,
    booted: bool,
    closed: bool,
    closing: bool,
    plugin_tree: TimeTree,
    root: &mut PluginRecord,
    active_stack: std.ArrayList(*PluginRecord),
    ready_queue: std.ArrayList(ReadyEntry),
    close_hooks: std.ArrayList(CloseEntry),
    listeners: std.ArrayList(ListenerEntry),
    override_fn: (&(ContextPtr, &[]u8, PluginOpts) => ContextPtr)?,
    last_err: ErrorDetail?,
    last_err_msg: ([]u8)?,
    next_plugin_id: u64,
    logical_clock_ms: i64,
    total_plugins_registered: usize,
    total_plugins_loaded: usize,
    fn init(alloc: std.mem.Allocator, opts: BootOptions): !&mut Boot;
    fn deinit(_: auto);
    fn nowMs(_: auto): i64;
    fn clearLastError(_: auto);
    fn setLastError(_: auto, detail: ErrorDetail): !void;
    fn lastError(): (&[]u8)?;
    fn lastErrorCode(): ErrorCode?;
    fn setOverride(_: auto, fn_ptr: &(ContextPtr, &[]u8, PluginOpts) => ContextPtr);
    fn on(_: auto, event: EventKind, cb: &(EventKind, ContextPtr) => void): !void;
    fn once(_: auto, event: EventKind, cb: &(EventKind, ContextPtr) => void): !void;
    fn emit(_: auto, event: EventKind);
    fn currentPlugin(): &mut PluginRecord;
    fn computeChildTimeout(_: auto, parent_loaded: bool, parent_timeout: u64, parent_start: i64): u64;
    fn use(_: auto, name: &[]u8, plugin_fn: &(ContextPtr, PluginOpts) => HookResult, opts: PluginOpts): !&mut Boot;
    fn after(_: auto, after_fn: &((&[]u8)?, ContextPtr) => HookResult): !&mut Boot;
    fn ready(_: auto, cb: &((&[]u8)?, ContextPtr) => void): !void;
    fn onClose(_: auto, hook: &(ContextPtr) => HookResult): !&mut Boot;
    fn close(_: auto, done_cb: (&((&[]u8)?, ContextPtr) => void)?): !void;
    fn start(_: auto): !void;
    fn drainChildren(_: auto, parent: &mut PluginRecord, parent_ctx: ContextPtr): !void;
    fn executePlugin(_: auto, plugin: &mut PluginRecord, parent_ctx: ContextPtr): !void;
    fn prettyPrint(alloc: std.mem.Allocator): ![]u8;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn pluginCount(): usize;
    fn loadedCount(): usize;
}

export fn avvio(alloc: std.mem.Allocator, opts: BootOptions): !&mut Boot;

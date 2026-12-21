// External filter driver definitions, %f quoting, delayed filter queue, and DriverState lifecycle.
// Mirrors crates.io/gix-filter/src/driver/{mod,init,apply,delayed,shutdown}.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Capabilities,
    ProcessStatus,
    PacketReader,
    encodeClientHandshake,
    encodeServerHandshake,
    decodeHandshake,
    encodeProcessRequest,
    decodeProcessRequest,
    encodeProcessResponse,
    decodeProcessResponse,
} from "./driver_process.cp";

/// Direction of a filter driver operation.
pub enum Operation: u8 {
    /// Clean a worktree file for storage in Git.
    clean,
    /// Smudge a Git blob for checkout into the worktree.
    smudge,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .clean => "clean",
            .smudge => "smudge",
        };
    }
}

/// Whether a filter invocation is allowed to delay its response.
pub enum ApplyDelay: u8 {
    allow,
    forbid,
}

/// Declaration of a Git filter driver (`[filter "<name>"]`).
pub struct Driver {
    name: []const u8,
    clean: ([]const u8)?,
    smudge: ([]const u8)?,
    process: ([]const u8)?,
    required: bool,

    pub static fn init(
        name: []const u8,
        clean: ([]const u8)?,
        smudge: ([]const u8)?,
        process: ([]const u8)?,
        required: bool,
    ): Driver {
        return Driver {
            name: name,
            clean: clean,
            smudge: smudge,
            process: process,
            required: required,
        };
    }

    pub fn hasProgramFor(op: Operation): bool {
        if (_.process != null) return true;
        return switch (op) {
            .clean => _.clean != null,
            .smudge => _.smudge != null,
        };
    }
}

/// Key identifying a delayed filter result that can later be fetched via `DriverState.fetchDelayed()`.
pub struct DelayedKey {
    driver_index: usize,
    rel_path: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rel_path); }
    }

    pub fn clone(alloc: std.mem.Allocator): !DelayedKey {
        return DelayedKey {
            driver_index: _.driver_index,
            rel_path: try unsafe { alloc.dupe(u8, _.rel_path) },
        };
    }
}

/// Result of applying a filter driver to a single buffer.
pub union(enum) DriverApplyOutcome {
    /// No transformation occurred (either no driver matched or optional driver failed).
    unchanged,
    /// Transformed output buffer.
    buffer: []u8,
    /// Output was delayed by a long-running process filter; fetch later with this key.
    delayed: DelayedKey,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .unchanged => {},
            .buffer => |b| unsafe { alloc.free(b) },
            .delayed => |*k| k.deinit(alloc),
        }
    }
}

/// Callback signature for custom pure-CP filter driver execution (clean/smudge/process).
/// Returns transformed bytes, or `null` to indicate delayed processing, or an error on failure.
pub type DriverHandlerFn = *const fn (
    alloc: std.mem.Allocator,
    driver_name: []const u8,
    command: []const u8,
    op: Operation,
    rel_path: []const u8,
    input: []const u8,
    can_delay: bool,
) anyerror!([]u8)?;

/// Substitute `%f` placeholders in a Git `clean` / `smudge` command template with POSIX single-quoted `rel_path`.
pub fn substituteFileArg(alloc: std.mem.Allocator, cmd_template: []const u8, rel_path: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < cmd_template.len) {
        if (cmd_template[i] == '%' && i + 1 < cmd_template.len && cmd_template[i + 1] == 'f') {
            try out.appendByte('\'');
            for (c of rel_path) {
                if (c == '\'') {
                    try out.appendSlice("'\\''");
                } else {
                    try out.appendByte(c);
                }
            }
            try out.appendByte('\'');
            i += 2;
        } else {
            try out.appendByte(cmd_template[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Entry stored in the delayed-blobs map for a running process driver.
pub struct DelayedBlobEntry {
    driver_index: usize,
    rel_path: []u8,
    payload: []u8,
    ready: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rel_path); }
        unsafe { alloc.free(_.payload); }
    }
}

/// Active state of a long-running filter process session.
pub struct RunningProcess {
    driver_index: usize,
    driver_name: []u8,
    command: []u8,
    capabilities: Capabilities,
    handshake_done: bool,
    invocations: usize,
    shutdown_called: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.driver_name); }
        unsafe { alloc.free(_.command); }
    }
}

/// Statistics for driver state shutdown.
pub struct ShutdownReport {
    processes_closed: usize,
    pending_delayed_cleared: usize,
}

/// Manages active long-running filter processes, custom handlers, and delayed filter blobs.
pub struct DriverState {
    alloc: std.mem.Allocator,
    handler: DriverHandlerFn?,
    processes: std.ArrayListUnmanaged(RunningProcess),
    delayed_blobs: std.ArrayListUnmanaged(DelayedBlobEntry),

    pub static fn init(alloc: std.mem.Allocator): DriverState {
        return DriverState {
            alloc: alloc,
            handler: null,
            processes: std.ArrayListUnmanaged(RunningProcess).empty,
            delayed_blobs: std.ArrayListUnmanaged(DelayedBlobEntry).empty,
        };
    }

    pub fn deinit(*_) {
        for (*p of _.processes.items) p.deinit(_.alloc);
        _.processes.deinit(_.alloc);
        for (*d of _.delayed_blobs.items) d.deinit(_.alloc);
        _.delayed_blobs.deinit(_.alloc);
    }

    /// Register a handler callback for executing clean/smudge/process filters in-process.
    pub fn setHandler(*_, handler: DriverHandlerFn?) {
        _.handler = handler;
    }

    /// Ensure a long-running process session is initialized and protocol-v2 handshake verified.
    fn ensureProcessSession(*_, driver_idx: usize, driver: Driver): !*RunningProcess {
        let i: usize = 0;
        while (i < _.processes.items.len) {
            if (_.processes.items[i].driver_index == driver_idx) return &_.processes.items[i];
            i += 1;
        }

        // Perform protocol v2 wire handshake validation round-trip.
        let wire_client = std.ArrayListUnmanaged(u8).empty;
        defer wire_client.deinit(_.alloc);
        try encodeClientHandshake(_.alloc, Capabilities.all(), &wire_client);

        let r_client = PacketReader.init(wire_client.items);
        const client_caps = try decodeHandshake(&r_client, "git-filter-client");

        let wire_server = std.ArrayListUnmanaged(u8).empty;
        defer wire_server.deinit(_.alloc);
        try encodeServerHandshake(_.alloc, client_caps, &wire_server);

        let r_server = PacketReader.init(wire_server.items);
        const negotiated = try decodeHandshake(&r_server, "git-filter-server");

        const cmd = driver.process orelse "";
        try _.processes.append(_.alloc, RunningProcess {
            driver_index: driver_idx,
            driver_name: try unsafe { _.alloc.dupe(u8, driver.name) },
            command: try unsafe { _.alloc.dupe(u8, cmd) },
            capabilities: negotiated,
            handshake_done: true,
            invocations: 0,
            shutdown_called: false,
        });
        return &_.processes.items[_.processes.items.len - 1];
    }

    /// Register a completed payload for a previously delayed filter key so `listAvailableBlobs()`
    /// and `fetchDelayed()` can retrieve it.
    pub fn completeDelayedBlob(*_, driver_index: usize, rel_path: []const u8, payload: []const u8): !void {
        for (*entry of _.delayed_blobs.items) {
            if (entry.driver_index == driver_index && std.mem.eql(u8, entry.rel_path, rel_path)) {
                unsafe { _.alloc.free(entry.payload); }
                entry.payload = try unsafe { _.alloc.dupe(u8, payload) };
                entry.ready = true;
                return;
            }
        }
        try _.delayed_blobs.append(_.alloc, DelayedBlobEntry {
            driver_index: driver_index,
            rel_path: try unsafe { _.alloc.dupe(u8, rel_path) },
            payload: try unsafe { _.alloc.dupe(u8, payload) },
            ready: true,
        });
    }

    /// List all pathnames currently ready for delayed retrieval on `driver_index`.
    pub fn listAvailableBlobs(*_, driver_index: usize): !std.ArrayListUnmanaged([]u8) {
        let out = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (p of out.items) unsafe { _.alloc.free(p); }
            out.deinit(_.alloc);
        }
        for (entry of _.delayed_blobs.items) {
            if (entry.driver_index == driver_index && entry.ready) {
                try out.append(_.alloc, try unsafe { _.alloc.dupe(u8, entry.rel_path) });
            }
        }
        return out;
    }

    /// Fetch and remove a ready delayed blob by its `DelayedKey`.
    pub fn fetchDelayed(*_, key: DelayedKey): !([]u8)? {
        let i: usize = 0;
        while (i < _.delayed_blobs.items.len) {
            const entry = &_.delayed_blobs.items[i];
            if (entry.driver_index == key.driver_index && std.mem.eql(u8, entry.rel_path, key.rel_path)) {
                if (!entry.ready) return null;
                const payload = try unsafe { _.alloc.dupe(u8, entry.payload) };
                let removed = _.delayed_blobs.orderedRemove(i);
                removed.deinit(_.alloc);
                return payload;
            }
            i += 1;
        }
        return null;
    }

    /// Apply `driver` for `op` (`clean` or `smudge`) on `input` at `rel_path`.
    ///
    /// If `driver.process` is configured, uses the long-running process v2 protocol framing;
    /// otherwise substitutes `%f` into `driver.clean` / `driver.smudge`.
    /// If `driver.required` is false and the driver fails, returns `DriverApplyOutcome.unchanged`.
    pub fn apply(
        *_,
        driver_idx: usize,
        driver: Driver,
        op: Operation,
        rel_path: []const u8,
        input: []const u8,
        delay: ApplyDelay,
        ref_name: ([]const u8)?,
        treeish: ([]const u8)?,
        blob: ([]const u8)?,
    ): !DriverApplyOutcome {
        if (!driver.hasProgramFor(op)) return DriverApplyOutcome.unchanged;

        const can_delay = (delay == ApplyDelay.allow && driver.process != null);
        if (driver.process != null) {
            let proc = try _.ensureProcessSession(driver_idx, driver);
            if (!proc.capabilities.supports(op.asStr())) return DriverApplyOutcome.unchanged;
            proc.invocations += 1;

            // Frame request via protocol v2 pkt-line wire format and decode to verify integrity.
            let req_wire = std.ArrayListUnmanaged(u8).empty;
            defer req_wire.deinit(_.alloc);
            try encodeProcessRequest(_.alloc, op.asStr(), rel_path, can_delay, ref_name, treeish, blob, input, &req_wire);
            let req_reader = PacketReader.init(req_wire.items);
            let parsed_req = (try decodeProcessRequest(_.alloc, &req_reader)) orelse return error.InvalidProcessRequest;
            defer parsed_req.deinit(_.alloc);

            if (_.handler == null) {
                if (driver.required) return error.DriverExecutionFailed;
                return DriverApplyOutcome.unchanged;
            }
            const handler: DriverHandlerFn = _.handler.?;

            const res_opt = handler(_.alloc, driver.name, driver.process.?, op, rel_path, parsed_req.payload, can_delay) catch {
                if (driver.required) return error.DriverExecutionFailed;
                return DriverApplyOutcome.unchanged;
            };

            if (res_bytes := res_opt) {
                defer { unsafe { _.alloc.free(res_bytes); } }
                let resp_wire = std.ArrayListUnmanaged(u8).empty;
                defer resp_wire.deinit(_.alloc);
                try encodeProcessResponse(_.alloc, ProcessStatus.success, res_bytes, ProcessStatus.success, &.{}, &resp_wire);
                let resp_reader = PacketReader.init(resp_wire.items);
                let decoded_resp = try decodeProcessResponse(_.alloc, &resp_reader, false);
                defer decoded_resp.deinit(_.alloc);
                if (!decoded_resp.effectiveStatus().isSuccess()) {
                    if (driver.required) return error.DriverExecutionFailed;
                    return DriverApplyOutcome.unchanged;
                }
                return DriverApplyOutcome { .buffer = try unsafe { _.alloc.dupe(u8, decoded_resp.payload) } };
            } else {
                // Delayed response
                try _.delayed_blobs.append(_.alloc, DelayedBlobEntry {
                    driver_index: driver_idx,
                    rel_path: try unsafe { _.alloc.dupe(u8, rel_path) },
                    payload: try unsafe { _.alloc.dupe(u8, "") },
                    ready: false,
                });
                return DriverApplyOutcome {
                    .delayed = DelayedKey {
                        driver_index: driver_idx,
                        rel_path: try unsafe { _.alloc.dupe(u8, rel_path) },
                    },
                };
            }
        }

        // Single-shot clean / smudge command with %f substitution.
        const tmpl = switch (op) {
            .clean => driver.clean orelse return DriverApplyOutcome.unchanged,
            .smudge => driver.smudge orelse return DriverApplyOutcome.unchanged,
        };
        const expanded_cmd = try substituteFileArg(_.alloc, tmpl, rel_path);
        defer { unsafe { _.alloc.free(expanded_cmd); } }

        if (_.handler == null) {
            if (driver.required) return error.DriverExecutionFailed;
            return DriverApplyOutcome.unchanged;
        }
        const handler: DriverHandlerFn = _.handler.?;
        const res_opt = handler(_.alloc, driver.name, expanded_cmd, op, rel_path, input, false) catch {
            if (driver.required) return error.DriverExecutionFailed;
            return DriverApplyOutcome.unchanged;
        };
        if (res_bytes := res_opt) {
            return DriverApplyOutcome { .buffer = res_bytes };
        }
        return DriverApplyOutcome.unchanged;
    }

    /// Gracefully shut down all running filter processes and clear pending delayed entries.
    pub fn shutdown(*_): ShutdownReport {
        const closed = _.processes.items.len;
        for (*p of _.processes.items) {
            p.shutdown_called = true;
            p.deinit(_.alloc);
        }
        _.processes.clearRetainingCapacity();

        const pending = _.delayed_blobs.items.len;
        for (*d of _.delayed_blobs.items) d.deinit(_.alloc);
        _.delayed_blobs.clearRetainingCapacity();

        return ShutdownReport {
            processes_closed: closed,
            pending_delayed_cleared: pending,
        };
    }
}

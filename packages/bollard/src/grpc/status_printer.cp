// BuildKit progress tracker & plain-text vertex status renderer (`--progress=plain` style).
// Aggregates `BuildkitStatusUpdate` frames into numbered steps, cached/error counts, and logs.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { StatusVertex, StatusVertexProgress, StatusVertexLog, BuildkitStatusUpdate } from "./client.cp";

/// Execution phase of a tracked BuildKit vertex.
pub enum TrackedVertexPhase: u8 {
    Pending,
    Running,
    Cached,
    Done,
    Error,

    pub fn label(): []const u8 {
        if (_ == TrackedVertexPhase.Pending) return "PENDING";
        if (_ == TrackedVertexPhase.Running) return "RUNNING";
        if (_ == TrackedVertexPhase.Cached) return "CACHED";
        if (_ == TrackedVertexPhase.Done) return "DONE";
        return "ERROR";
    }
}

/// Tracked state of a single BuildKit DAG vertex.
pub struct TrackedVertex {
    pub step_number: usize,
    pub digest: []u8,
    pub name: []u8,
    pub phase: TrackedVertexPhase,
    pub started_unix_ns: i64?,
    pub completed_unix_ns: i64?,
    pub error_msg: ([]u8)?,
    pub log_lines: ManagedVec<[]u8>,
    pub bytes_transferred: i64,

    pub fn durationMs(): i64? {
        const s = _.started_unix_ns orelse return null;
        const c = _.completed_unix_ns orelse return null;
        if (c < s) return 0;
        return @divTrunc(c - s, 1_000_000);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.digest.len > 0) unsafe { alloc.free(_.digest); }
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (e := _.error_msg) unsafe { alloc.free(e); }
        let i: usize = 0;
        while (i < _.log_lines.items.len) {
            unsafe { alloc.free(_.log_lines.items[i]); }
            i += 1;
        }
        _.log_lines.deinit();
    }
}

/// Summary statistics for a completed or in-progress BuildKit build.
pub struct BuildProgressSummary {
    pub total_steps: usize = 0,
    pub completed_steps: usize = 0,
    pub cached_steps: usize = 0,
    pub errored_steps: usize = 0,
    pub total_log_lines: usize = 0,
    pub total_bytes_transferred: i64 = 0,

    pub fn succeeded(): bool {
        return _.errored_steps == 0 && _.completed_steps == _.total_steps;
    }
}

/// Stateful BuildKit progress tracker ingesting `BuildkitStatusUpdate` stream frames.
pub struct BuildProgressTracker {
    pub vertices: ManagedVec<TrackedVertex>,

    pub static fn init(): BuildProgressTracker {
        return BuildProgressTracker {
            vertices: ManagedVec<TrackedVertex>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.vertices.items.len) {
            _.vertices.items[i].deinit(alloc);
            i += 1;
        }
        _.vertices.deinit();
    }

    pub fn findVertexIndex(digest: []const u8): usize? {
        let i: usize = 0;
        while (i < _.vertices.items.len) {
            if (std.mem.eql(u8, _.vertices.items[i].digest, digest)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Ingest a single `StatusVertex` update, creating or updating its tracked step entry.
    pub fn applyVertex(*_, alloc: std.mem.Allocator, v: StatusVertex): !usize {
        if (idx := _.findVertexIndex(v.digest)) {
            let tv = &_.vertices.items[idx];
            if (v.started_unix_ns != null) tv.started_unix_ns = v.started_unix_ns;
            if (v.completed_unix_ns != null) tv.completed_unix_ns = v.completed_unix_ns;
            if (err := v.error_msg) {
                if (err.len > 0) {
                    if (old := tv.error_msg) unsafe { alloc.free(old); }
                    tv.error_msg = try unsafe { alloc.dupe(u8, err) };
                    tv.phase = TrackedVertexPhase.Error;
                    return idx;
                }
            }
            if (v.cached) {
                tv.phase = TrackedVertexPhase.Cached;
            } else if (v.completed_unix_ns != null) {
                tv.phase = TrackedVertexPhase.Done;
            } else if (v.started_unix_ns != null) {
                tv.phase = TrackedVertexPhase.Running;
            }
            return idx;
        }

        const step_no = _.vertices.items.len + 1;
        let phase = TrackedVertexPhase.Pending;
        let err_copy: ([]u8)? = null;
        if (err := v.error_msg) {
            if (err.len > 0) {
                err_copy = try unsafe { alloc.dupe(u8, err) };
                phase = TrackedVertexPhase.Error;
            }
        }
        if (phase != TrackedVertexPhase.Error) {
            if (v.cached) {
                phase = TrackedVertexPhase.Cached;
            } else if (v.completed_unix_ns != null) {
                phase = TrackedVertexPhase.Done;
            } else if (v.started_unix_ns != null) {
                phase = TrackedVertexPhase.Running;
            }
        }

        const idx = _.vertices.items.len;
        if (_.vertices.buf.len == 0) _.vertices.alloc = alloc;
        try _.vertices.push(TrackedVertex {
            step_number: step_no,
            digest: try unsafe { alloc.dupe(u8, v.digest) },
            name: try unsafe { alloc.dupe(u8, v.name) },
            phase: phase,
            started_unix_ns: v.started_unix_ns,
            completed_unix_ns: v.completed_unix_ns,
            error_msg: err_copy,
            log_lines: ManagedVec<[]u8>.init(alloc),
            bytes_transferred: 0,
        });
        return idx;
    }

    /// Ingest a complete `BuildkitStatusUpdate` frame (vertices, progress counters, and logs).
    pub fn applyUpdate(*_, alloc: std.mem.Allocator, update: *const BuildkitStatusUpdate): !void {
        let i: usize = 0;
        while (i < update.vertexes.items.len) {
            * = try _.applyVertex(alloc, update.vertexes.items[i]);
            i += 1;
        }
        let p: usize = 0;
        while (p < update.statuses.items.len) {
            const st = update.statuses.items[p];
            if (idx := _.findVertexIndex(st.vertex_digest)) {
                if (st.current > _.vertices.items[idx].bytes_transferred) {
                    _.vertices.items[idx].bytes_transferred = st.current;
                }
            }
            p += 1;
        }
        let l: usize = 0;
        while (l < update.logs.items.len) {
            const lg = update.logs.items[l];
            if (idx := _.findVertexIndex(lg.vertex_digest)) {
                if (_.vertices.items[idx].log_lines.buf.len == 0) _.vertices.items[idx].log_lines.alloc = alloc;
                try _.vertices.items[idx].log_lines.push(try unsafe { alloc.dupe(u8, lg.msg) });
            }
            l += 1;
        }
    }

    /// Compute aggregate build summary metrics.
    pub fn summarize(): BuildProgressSummary {
        let s = BuildProgressSummary {};
        s.total_steps = _.vertices.items.len;
        let i: usize = 0;
        while (i < _.vertices.items.len) {
            const tv = &_.vertices.items[i];
            if (tv.phase == TrackedVertexPhase.Cached) {
                s.cached_steps += 1;
                s.completed_steps += 1;
            } else if (tv.phase == TrackedVertexPhase.Done) {
                s.completed_steps += 1;
            } else if (tv.phase == TrackedVertexPhase.Error) {
                s.errored_steps += 1;
            }
            s.total_log_lines += tv.log_lines.items.len;
            s.total_bytes_transferred += tv.bytes_transferred;
            i += 1;
        }
        return s;
    }

    /// Render tracked steps in `docker buildx --progress=plain` format (`#1 [stage] ...`).
    pub fn renderPlainAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.vertices.items.len) {
            const tv = &_.vertices.items[i];
            const hdr = try std.fmt.allocPrint(alloc, "#{d} {s}\n", .{ tv.step_number, tv.name });
            defer { unsafe { alloc.free(hdr); } }
            try out.appendSlice(hdr);

            let l: usize = 0;
            while (l < tv.log_lines.items.len) {
                const lstr = try std.fmt.allocPrint(alloc, "#{d} {s}\n", .{ tv.step_number, tv.log_lines.items[l] });
                defer { unsafe { alloc.free(lstr); } }
                try out.appendSlice(lstr);
                l += 1;
            }

            if (tv.phase == TrackedVertexPhase.Cached) {
                const cstr = try std.fmt.allocPrint(alloc, "#{d} CACHED\n", .{ tv.step_number });
                defer { unsafe { alloc.free(cstr); } }
                try out.appendSlice(cstr);
            } else if (tv.phase == TrackedVertexPhase.Done) {
                const ms = tv.durationMs() orelse 0;
                const dstr = try std.fmt.allocPrint(alloc, "#{d} DONE {d}ms\n", .{ tv.step_number, ms });
                defer { unsafe { alloc.free(dstr); } }
                try out.appendSlice(dstr);
            } else if (tv.phase == TrackedVertexPhase.Error) {
                const em = tv.error_msg orelse "unknown error";
                const estr = try std.fmt.allocPrint(alloc, "#{d} ERROR: {s}\n", .{ tv.step_number, em });
                defer { unsafe { alloc.free(estr); } }
                try out.appendSlice(estr);
            }
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

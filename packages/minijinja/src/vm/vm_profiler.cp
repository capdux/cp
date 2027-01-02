// Execution profiler, bytecode trace recorder, and hot-instruction analyzer for MiniJinja.
// Provides deterministic instruction-count profiling without wall-clock dependencies.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { bytesEq } from "cap:bin";
import { InstructionKind } from "../compiler/instructions.cp";

/// A single bytecode execution trace event.
pub struct TraceEvent {
    step: u64 = 0,
    ip: u32 = 0,
    kind: InstructionKind = InstructionKind.Nop,
    symbol: []const u8 = "",
    stack_depth: usize = 0,
}

/// Per-symbol execution counter (used for blocks, macros, filters, functions).
pub struct SymbolCounter {
    name: []u8,
    calls: u64 = 0,
    instructions: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }
}

/// Deterministic VM profiler tracking instruction counts, peak stack depth,
/// block/macro/filter invocation counts, and optional execution trace buffer.
pub struct VmProfiler {
    total_steps: u64 = 0,
    peak_stack_depth: usize = 0,
    peak_frame_depth: usize = 0,
    emit_raw_bytes: u64 = 0,
    emit_expr_count: u64 = 0,
    filter_calls: ManagedVec<SymbolCounter> = ManagedVec<SymbolCounter>.init(std.heap.page_allocator),
    block_calls: ManagedVec<SymbolCounter> = ManagedVec<SymbolCounter>.init(std.heap.page_allocator),
    function_calls: ManagedVec<SymbolCounter> = ManagedVec<SymbolCounter>.init(std.heap.page_allocator),
    trace_events: ManagedVec<TraceEvent> = ManagedVec<TraceEvent>.init(std.heap.page_allocator),
    record_trace: bool = false,
    max_trace_events: usize = 4096,

    pub static fn init(record_trace: bool): VmProfiler {
        return VmProfiler{
            record_trace: record_trace,
        };
    }

    /// Records execution of a single instruction.
    pub fn recordStep(
        *_,
        alloc: std.mem.Allocator,
        ip: u32,
        kind: InstructionKind,
        symbol: []const u8,
        stack_depth: usize,
        frame_depth: usize,
    )! {
        _.total_steps += 1;
        if (stack_depth > _.peak_stack_depth) _.peak_stack_depth = stack_depth;
        if (frame_depth > _.peak_frame_depth) _.peak_frame_depth = frame_depth;

        switch (kind) {
            .EmitRaw => _.emit_raw_bytes += u64(symbol.len),
            .Emit => _.emit_expr_count += 1,
            .ApplyFilter => incrementCounter(alloc, *_.filter_calls, symbol, 1)?,
            .CallBlock => incrementCounter(alloc, *_.block_calls, symbol, 1)?,
            .CallFunction => incrementCounter(alloc, *_.function_calls, symbol, 1)?,
            else => {},
        }

        if (_.record_trace && _.trace_events.items.len < _.max_trace_events) {
            if (_.trace_events.len == 0 && _.trace_events.buf.len == 0) _.trace_events.alloc = alloc;
            _.trace_events.push(TraceEvent{
                step: _.total_steps,
                ip: ip,
                kind: kind,
                symbol: symbol,
                stack_depth: stack_depth,
            })?;
        }
    }

    /// Formats a human-readable profiling report.
    pub fn formatReportAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);

        const hdr = std.fmt.allocPrint(
            alloc,
            "MiniJinja Profile Report\n  total_steps: {d}\n  peak_stack_depth: {d}\n  peak_frame_depth: {d}\n  emit_raw_bytes: {d}\n  emit_expr_count: {d}\n",
            .{ _.total_steps, _.peak_stack_depth, _.peak_frame_depth, _.emit_raw_bytes, _.emit_expr_count },
        )?;
        defer { unsafe { alloc.free(hdr); } }
        out.appendSlice(hdr)?;

        if (_.filter_calls.items.len > 0) {
            out.appendSlice("  filters:\n")?;
            let i: usize = 0;
            while (i < _.filter_calls.items.len) : (i += 1) {
                const c = _.filter_calls.items[i];
                const line = std.fmt.allocPrint(alloc, "    - {s}: {d}\n", .{ c.name, c.calls })?;
                defer { unsafe { alloc.free(line); } }
                out.appendSlice(line)?;
            }
        }
        if (_.block_calls.items.len > 0) {
            out.appendSlice("  blocks:\n")?;
            let i: usize = 0;
            while (i < _.block_calls.items.len) : (i += 1) {
                const c = _.block_calls.items[i];
                const line = std.fmt.allocPrint(alloc, "    - {s}: {d}\n", .{ c.name, c.calls })?;
                defer { unsafe { alloc.free(line); } }
                out.appendSlice(line)?;
            }
        }
        if (_.function_calls.items.len > 0) {
            out.appendSlice("  functions:\n")?;
            let i: usize = 0;
            while (i < _.function_calls.items.len) : (i += 1) {
                const c = _.function_calls.items[i];
                const line = std.fmt.allocPrint(alloc, "    - {s}: {d}\n", .{ c.name, c.calls })?;
                defer { unsafe { alloc.free(line); } }
                out.appendSlice(line)?;
            }
        }
        return out.toOwnedSlice();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.filter_calls.items.len) : (i += 1) _.filter_calls.items[i].deinit(alloc);
        _.filter_calls.deinit();
        let j: usize = 0;
        while (j < _.block_calls.items.len) : (j += 1) _.block_calls.items[j].deinit(alloc);
        _.block_calls.deinit();
        let k: usize = 0;
        while (k < _.function_calls.items.len) : (k += 1) _.function_calls.items[k].deinit(alloc);
        _.function_calls.deinit();
        _.trace_events.deinit();
    }
}

fn incrementCounter(
    alloc: std.mem.Allocator,
    list: *ManagedVec<SymbolCounter>,
    sym: []const u8,
    delta: u64,
)! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (bytesEq(list.items[i].name, sym)) {
            list.items[i].calls += delta;
            return;
        }
    }
    if (list.len == 0 && list.buf.len == 0) list.alloc = alloc;
    list.push(SymbolCounter{
        name: unsafe { alloc.dupe(u8, sym) }?,
        calls: delta,
        instructions: 0,
    })?;
}

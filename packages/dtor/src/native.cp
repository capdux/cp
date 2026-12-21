// dtor::native — Native OS exit hook shims (__cxa_atexit, atexit, __dso_handle, PE/ELF/Mach-O section tables)
const std = @import("std");
import { DtorError } from "./attrs.cp";

/// Function pointer type matching C `atexit(void (*)(void))`.
pub const CExitFn = *const fn () void;

/// Function pointer type matching Itanium C++ ABI `__cxa_atexit(void (*)(void *), void *, void *)`.
pub const CxaExitFn = *const fn (*anyopaque) void;

/// Opaque DSO handle token mirroring `__dso_handle` in ELF/Mach-O shared objects.
pub struct DsoHandle {
    pub id: usize,
    pub name: []u8,
    pub unloaded: bool,

    pub static fn init(allocator: std.mem.Allocator, id: usize, name: []const u8): !DsoHandle {
        return .{
            .id = id,
            .name = try unsafe { allocator.dupe(u8, name) },
            .unloaded = false,
        };
    }

    pub fn isMainExecutable(): bool {
        return _.id == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Entry stored in the Itanium ABI `__cxa_atexit` table.
pub struct CxaAtexitEntry {
    pub func: CxaExitFn?,
    pub arg: (*anyopaque)?,
    pub dso_id: usize,
    pub label: []u8,
    pub called: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
    }
}

/// Portable implementation of the Itanium C++ ABI `__cxa_atexit` / `__cxa_finalize` table
/// (`dtor::native::__support::cxa_atexit`).
pub struct CxaAtexitTable {
    pub entries: std.ArrayList(CxaAtexitEntry),
    pub call_log: std.ArrayList([]u8),

    pub static fn init(): CxaAtexitTable {
        return .{
            .entries = .empty,
            .call_log = .empty,
        };
    }

    pub fn register(*_, allocator: std.mem.Allocator, label: []const u8, func: CxaExitFn?, arg: (*anyopaque)?, dso_id: usize): !void {
        try _.entries.append(allocator, .{
            .func = func,
            .arg = arg,
            .dso_id = dso_id,
            .label = try unsafe { allocator.dupe(u8, label) },
            .called = false,
        });
    }

    /// Mirror `__cxa_finalize(dso_handle)`:
    /// - If `dso_id_opt` is non-null, finalize all entries registered for that DSO in reverse (LIFO) order.
    /// - If `dso_id_opt` is null, finalize all remaining entries across all DSOs in LIFO order.
    pub fn finalize(*_, allocator: std.mem.Allocator, dso_id_opt: usize?): !usize {
        let ran: usize = 0;
        let idx = _.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            let e = &_.entries.items[idx];
            if (e.called) continue;
            if (target_dso := dso_id_opt) {
                if (e.dso_id != target_dso) continue;
            }
            e.called = true;
            if (f := e.func) {
                if (a := e.arg) f(a);
            }
            try _.call_log.append(allocator, try unsafe { allocator.dupe(u8, e.label) });
            ran += 1;
        }
        return ran;
    }

    pub fn pendingCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (!e.called) count += 1;
        }
        return count;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
        for (s of _.call_log.items) unsafe { allocator.free(s); }
        _.call_log.deinit(allocator);
    }
}

/// Entry inside a simulated ELF `.fini_array` / Mach-O `__mod_term_func` / PE `.CRT$XPU` section.
pub struct SectionSlot {
    pub section: []u8,
    pub symbol: []u8,
    pub priority: u16,
    pub func: CExitFn?,
    pub ran: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.section); }
        unsafe { allocator.free(_.symbol); }
    }
}

/// Simulated binary linker section walker supporting ELF `.fini_array` (reverse walk),
/// Mach-O `__DATA,__mod_term_func` (reverse walk), and Windows PE `.CRT$XPU` (forward walk).
pub struct LinkerSectionRunner {
    pub slots: std.ArrayList(SectionSlot),
    pub reverse_walk: bool,
    pub executed_symbols: std.ArrayList([]u8),

    pub static fn initElf(): LinkerSectionRunner {
        return .{ .slots = .empty, .reverse_walk = true, .executed_symbols = .empty };
    }

    pub static fn initMachO(): LinkerSectionRunner {
        return .{ .slots = .empty, .reverse_walk = true, .executed_symbols = .empty };
    }

    pub static fn initCoff(): LinkerSectionRunner {
        return .{ .slots = .empty, .reverse_walk = false, .executed_symbols = .empty };
    }

    pub fn appendSlot(*_, allocator: std.mem.Allocator, section: []const u8, symbol: []const u8, priority: u16, func: CExitFn?): !void {
        const dup_sec = try unsafe { allocator.dupe(u8, section) };
        errdefer { unsafe { allocator.free(dup_sec); } }
        const dup_sym = try unsafe { allocator.dupe(u8, symbol) };
        errdefer { unsafe { allocator.free(dup_sym); } }
        try _.slots.append(allocator, .{
            .section = dup_sec,
            .symbol = dup_sym,
            .priority = priority,
            .func = func,
            .ran = false,
        });
    }

    pub fn runSection(*_, allocator: std.mem.Allocator, section_filter: ([]const u8)?): !usize {
        let ran: usize = 0;
        if (_.reverse_walk) {
            let i = _.slots.items.len;
            while (i > 0) {
                i -= 1;
                let slot = &_.slots.items[i];
                if (slot.ran) continue;
                if (sf := section_filter) {
                    if (!std.mem.eql(u8, slot.section, sf)) continue;
                }
                slot.ran = true;
                if (f := slot.func) f();
                try _.executed_symbols.append(allocator, try unsafe { allocator.dupe(u8, slot.symbol) });
                ran += 1;
            }
        } else {
            let i: usize = 0;
            while (i < _.slots.items.len) : (i += 1) {
                let slot = &_.slots.items[i];
                if (slot.ran) continue;
                if (sf := section_filter) {
                    if (!std.mem.eql(u8, slot.section, sf)) continue;
                }
                slot.ran = true;
                if (f := slot.func) f();
                try _.executed_symbols.append(allocator, try unsafe { allocator.dupe(u8, slot.symbol) });
                ran += 1;
            }
        }
        return ran;
    }

    pub fn slotCount(): usize {
        return _.slots.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) _.slots.items[i].deinit(allocator);
        _.slots.deinit(allocator);
        for (s of _.executed_symbols.items) unsafe { allocator.free(s); }
        _.executed_symbols.deinit(allocator);
    }
}

/// Validate that a `CxaAtexitTable` has drained all entries cleanly before exit.
pub fn assertAllFinalized(table: *const CxaAtexitTable): !void {
    if (table.pendingCount() != 0) return DtorError.InvalidAttribute;
}

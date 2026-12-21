// goblin/src/mach/exports.cp — Mach-O Export Trie parser (ULEB128 prefix trie)

import { GoblinError } from "../error.cp";
import { greadU8, greadUleb128, greadCStr, checkedAdd } from "../container.cp";

pub const EXPORT_SYMBOL_FLAGS_KIND_MASK: u64 = 0x03;
pub const EXPORT_SYMBOL_FLAGS_KIND_REGULAR: u64 = 0x00;
pub const EXPORT_SYMBOL_FLAGS_KIND_THREAD_LOCAL: u64 = 0x01;
pub const EXPORT_SYMBOL_FLAGS_KIND_ABSOLUTE: u64 = 0x02;
pub const EXPORT_SYMBOL_FLAGS_WEAK_DEFINITION: u64 = 0x04;
pub const EXPORT_SYMBOL_FLAGS_REEXPORT: u64 = 0x08;
pub const EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER: u64 = 0x10;

pub enum ExportKind {
    Regular,
    ThreadLocal,
    Absolute,
}

pub struct MachExport {
    pub name: []u8;
    pub offset: u64;
    pub flags: u64;
    pub kind: ExportKind;
    pub is_weak: bool;
    pub is_reexport: bool;
    pub reexport_dylib_ordinal: u64;
    pub stub_resolver: u64;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

struct TrieFrame {
    pub offset: usize;
    pub prefix_len: usize;
}

/// Parses a Mach-O dyld export trie into a list of `MachExport` entries.
pub fn parseExports(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    export_off: usize,
    export_size: usize,
): !std.ArrayListUnmanaged(MachExport) {
    let out = std.ArrayListUnmanaged(MachExport).empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            out.items[k].deinit(allocator);
            k += 1;
        }
        out.deinit(allocator);
    }

    if (export_size == 0) return out;
    const end = try checkedAdd(export_off, export_size);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    const trie = bytes[export_off..end];

    let prefix_buf = std.ArrayListUnmanaged(u8).empty;
    defer prefix_buf.deinit(allocator);

    let stack = std.ArrayListUnmanaged(TrieFrame).empty;
    defer stack.deinit(allocator);

    // Recursive DFS via helper with depth guard to prevent cycles in malformed binaries
    try walkExportTrie(allocator, trie, 0, *prefix_buf, *out, 0);
    return out;
}

fn walkExportTrie(
    allocator: std.mem.Allocator,
    trie: []const u8,
    node_offset: usize,
    prefix: *std.ArrayListUnmanaged(u8),
    out: *std.ArrayListUnmanaged(MachExport),
    depth: usize,
): !void {
    if (depth > 256) return GoblinError.Malformed;
    if (node_offset >= trie.len) return GoblinError.BadOffset;

    let off: usize = node_offset + 0;
    const terminal_size = try greadUleb128(trie, *off);
    const children_start = try checkedAdd(off, @intCast(terminal_size));
    if (children_start > trie.len) return GoblinError.BufferTooShort;

    if (terminal_size != 0) {
        let term_off: usize = off + 0;
        const flags = try greadUleb128(trie, *term_off);
        const kind_bits = flags & EXPORT_SYMBOL_FLAGS_KIND_MASK;
        const kind: ExportKind = switch (kind_bits) {
            EXPORT_SYMBOL_FLAGS_KIND_THREAD_LOCAL => ExportKind.ThreadLocal,
            EXPORT_SYMBOL_FLAGS_KIND_ABSOLUTE => ExportKind.Absolute,
            else => ExportKind.Regular,
        };
        const is_weak = (flags & EXPORT_SYMBOL_FLAGS_WEAK_DEFINITION) != 0;
        const is_reexport = (flags & EXPORT_SYMBOL_FLAGS_REEXPORT) != 0;
        const is_stub = (flags & EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER) != 0;

        let sym_offset: u64 = 0;
        let reexport_ord: u64 = 0;
        let resolver: u64 = 0;

        if (is_reexport) {
            reexport_ord = try greadUleb128(trie, *term_off);
            * = try greadCStr(trie, *term_off);
        } else if (is_stub) {
            sym_offset = try greadUleb128(trie, *term_off);
            resolver = try greadUleb128(trie, *term_off);
        } else {
            sym_offset = try greadUleb128(trie, *term_off);
        }

        const name_copy = unsafe { allocator.alloc(u8, prefix.items.len) } catch return GoblinError.OutOfMemory;
        @memcpy(name_copy, prefix.items);

        out.append(allocator, MachExport{
            name: name_copy,
            offset: sym_offset,
            flags: flags,
            kind: kind,
            is_weak: is_weak,
            is_reexport: is_reexport,
            reexport_dylib_ordinal: reexport_ord,
            stub_resolver: resolver,
        }) catch {
            unsafe { allocator.free(name_copy); }
            return GoblinError.OutOfMemory;
        };
    }

    let child_off: usize = children_start + 0;
    if (child_off >= trie.len) return;
    const child_count = try greadU8(trie, *child_off);
    const saved_len = prefix.items.len;

    let i: u8 = 0;
    while (i < child_count) {
        const edge = try greadCStr(trie, *child_off);
        const next_node = try greadUleb128(trie, *child_off);
        prefix.appendSlice(allocator, edge) catch return GoblinError.OutOfMemory;
        try walkExportTrie(allocator, trie, @intCast(next_node), prefix, out, depth + 1);
        prefix.shrinkRetainingCapacity(saved_len);
        i += 1;
    }
}

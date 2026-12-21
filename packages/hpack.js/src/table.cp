// RFC 7541 Dynamic + Static HPACK Header Table (ported from hpack.js/lib/hpack/table.js)
const std = @import("std");
import { HpackError, entrySize } from "./utils.cp";
import { STATIC_TABLE, STATIC_TABLE_LEN, StaticEntry, reverseLookupStatic, findStaticNameIndex } from "./static_table.cp";

pub struct TableOptions {
    pub max_size: usize = 4096,
    pub lookup_depth: usize = 32,
}

pub struct DynamicEntry {
    pub name: []u8,
    pub value: []u8,
    pub name_size: usize,
    pub total_size: usize,
}

pub struct TableLookupResult {
    pub name: []const u8,
    pub value: []const u8,
    pub name_size: usize,
    pub total_size: usize,
}

pub struct Table {
    pub allocator: std.mem.Allocator,
    pub dynamic: std.ArrayList(DynamicEntry) = .empty,
    pub size: usize = 0,
    pub max_size: usize = 4096,
    pub protocol_max_size: usize = 4096,
    pub length: usize = STATIC_TABLE_LEN,
    pub lookup_depth: usize = 32,

    pub static fn init(allocator: std.mem.Allocator, options: TableOptions): Table {
        return Table{
            allocator: allocator,
            dynamic: .empty,
            size: 0,
            max_size: options.max_size,
            protocol_max_size: options.max_size,
            length: STATIC_TABLE_LEN,
            lookup_depth: if (options.lookup_depth == 0) 32 else options.lookup_depth,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.dynamic.items.len) {
            unsafe { _.allocator.free(_.dynamic.items[i].name); }
            unsafe { _.allocator.free(_.dynamic.items[i].value); }
        }
        _.dynamic.deinit(_.allocator);
    }

    /// Look up a 1-based HPACK index across static (1..=61) and dynamic (>61) tables.
    pub fn lookup(index: usize): HpackError!TableLookupResult {
        if (index == 0) return HpackError.ZeroIndexedField;
        if (index > _.length) return HpackError.IndexedFieldOob;

        if (index <= STATIC_TABLE_LEN) {
            const s = STATIC_TABLE[index - 1];
            return TableLookupResult{
                name: s.name,
                value: s.value,
                name_size: s.name_size,
                total_size: s.total_size,
            };
        }
        const dyn_idx = _.length - index;
        const d = _.dynamic.items[dyn_idx];
        return TableLookupResult{
            name: d.name,
            value: d.value,
            name_size: d.name_size,
            total_size: d.total_size,
        };
    }

    /// Reverse lookup (name, value) across static and dynamic tables.
    /// Positive = exact (name, value) match; Negative = name-only match; 0 = miss.
    pub fn reverseLookup(name: []const u8, value: []const u8): isize {
        const static_hit = reverseLookupStatic(name, value);
        if (static_hit > 0) return static_hit;

        const static_name_idx = findStaticNameIndex(name);
        const dyn_len = _.dynamic.items.len;
        const limit = if (dyn_len > _.lookup_depth) dyn_len - _.lookup_depth else 0;

        let i: usize = dyn_len;
        while (i > limit) {
            i -= 1;
            const entry = _.dynamic.items[i];
            if (std.mem.eql(u8, entry.name, name)) {
                if (std.mem.eql(u8, entry.value, value)) {
                    return (_.length - i) as isize;
                }
                if (static_name_idx > 0) break;
                return -((_.length - i) as isize);
            }
        }

        if (static_name_idx > 0) return -(static_name_idx as isize);
        return 0;
    }

    /// Add a new header entry to the dynamic table and evict oldest entries if over max_size.
    pub fn add(*_, name: []const u8, value: []const u8, name_size: usize, value_size: usize): HpackError!void {
        const total = entrySize(name_size, value_size);
        const name_copy = unsafe { _.allocator.dupe(u8, name) } catch return HpackError.OutOfMemory;
        errdefer { unsafe { _.allocator.free(name_copy); } }
        const value_copy = unsafe { _.allocator.dupe(u8, value) } catch return HpackError.OutOfMemory;
        errdefer { unsafe { _.allocator.free(value_copy); } }

        _.dynamic.append(_.allocator, DynamicEntry{
            name: name_copy,
            value: value_copy,
            name_size: name_size,
            total_size: total,
        }) catch return HpackError.OutOfMemory;
        _.size += total;
        _.length += 1;
        _.evict();
    }

    /// Evict oldest dynamic entries (FIFO) until `size <= max_size`.
    pub fn evict(*_) {
        while (_.size > _.max_size && _.dynamic.items.len > 0) {
            const evicted = _.dynamic.orderedRemove(0);
            _.size -= evicted.total_size;
            _.length -= 1;
            unsafe { _.allocator.free(evicted.name); }
            unsafe { _.allocator.free(evicted.value); }
        }
    }

    /// Update dynamic table maximum size (must not exceed `protocol_max_size`).
    pub fn updateSize(*_, new_size: usize): HpackError!void {
        if (new_size > _.protocol_max_size) return HpackError.TableSizeTooLarge;
        _.max_size = new_size;
        _.evict();
    }
}

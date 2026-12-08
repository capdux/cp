// metro-symbolicate/src/chromeHeapSnapshot.cp — Chrome DevTools heap snapshot string table, record accessor, iterator, and processor
const std = @import("std");
import { strEq } from "cap:ascii";

pub err HeapSnapshotError {
    InvalidRecordOffset,
    InvalidBufferSize,
    FieldNotFound,
    IndexOutOfRange,
    TypeMismatch,
    OutOfMemory,
}

/// Deduplicating string table backed by an array + O(1) lookup map (`ChromeHeapSnapshotStringTable`).
pub struct ChromeHeapSnapshotStringTable {
    allocator: std.mem.Allocator,
    strings: std.ArrayList([]const u8),
    index_cache: std.StringHashMap(usize),

    pub static fn init(allocator: std.mem.Allocator, initial: []const []const u8): !ChromeHeapSnapshotStringTable {
        let strings = std.ArrayList([]const u8).empty;
        errdefer strings.deinit(allocator);
        let index_cache = std.StringHashMap(usize).init(allocator);
        errdefer index_cache.deinit();
        for (s of initial) {
            const idx = strings.items.len;
            try strings.append(allocator, s);
            if (!index_cache.contains(s)) {
                try index_cache.put(s, idx);
            }
        }
        return ChromeHeapSnapshotStringTable{
            allocator: allocator,
            strings: strings,
            index_cache: index_cache,
        };
    }

    pub fn deinit(*_) {
        _.strings.deinit(_.allocator);
        _.index_cache.deinit();
    }

    pub fn add(*_, value: []const u8): !usize {
        if (existing := _.index_cache.get(value)) {
            return existing;
        }
        const idx = _.strings.items.len;
        try _.strings.append(_.allocator, value);
        try _.index_cache.put(value, idx);
        return idx;
    }

    pub fn get(index: usize): ![]const u8 {
        if (index >= _.strings.items.len) {
            return HeapSnapshotError.IndexOutOfRange;
        }
        return _.strings.items[index];
    }

    pub fn len(): usize {
        return _.strings.items.len;
    }

    pub fn items(): []const []const u8 {
        return _.strings.items;
    }
}

pub enum HeapFieldKind {
    Number,
    StringRef,
    EnumValue,
}

pub struct HeapFieldSpec {
    pub name: []const u8,
    pub kind: HeapFieldKind,
    pub enum_values: []const []const u8 = &.{},
}

/// Random-access view over a single fixed-stride record in a Chrome heap snapshot buffer.
pub struct ChromeHeapSnapshotRecordAccessor {
    buffer: []i64,
    fields: []const HeapFieldSpec,
    string_table: *ChromeHeapSnapshotStringTable,
    position: usize,

    pub static fn init(
        buffer: []i64,
        fields: []const HeapFieldSpec,
        string_table: *ChromeHeapSnapshotStringTable,
        position: usize,
    ): !ChromeHeapSnapshotRecordAccessor {
        if (fields.len == 0 || position % fields.len != 0) {
            return HeapSnapshotError.InvalidRecordOffset;
        }
        if (buffer.len % fields.len != 0) {
            return HeapSnapshotError.InvalidBufferSize;
        }
        return ChromeHeapSnapshotRecordAccessor{
            buffer: buffer,
            fields: fields,
            string_table: string_table,
            position: position,
        };
    }

    fn findField(field_name: []const u8): !usize {
        let i: usize = 0;
        while (i < _.fields.len) {
            if (strEq(_.fields[i].name, field_name)) {
                return i;
            }
            i += 1;
        }
        return HeapSnapshotError.FieldNotFound;
    }

    pub fn getNumber(field_name: []const u8): !i64 {
        const offset = try _.findField(field_name);
        if (_.fields[offset].kind != HeapFieldKind.Number) {
            return HeapSnapshotError.TypeMismatch;
        }
        return _.buffer[_.position + offset];
    }

    pub fn setNumber(*_, field_name: []const u8, value: i64): !void {
        const offset = try _.findField(field_name);
        if (_.fields[offset].kind != HeapFieldKind.Number) {
            return HeapSnapshotError.TypeMismatch;
        }
        _.buffer[_.position + offset] = value;
    }

    pub fn getString(field_name: []const u8): ![]const u8 {
        const offset = try _.findField(field_name);
        const raw = _.buffer[_.position + offset];
        if (raw < 0) { return HeapSnapshotError.IndexOutOfRange; }
        const idx: usize = @intCast(raw);
        if (_.fields[offset].kind == HeapFieldKind.StringRef) {
            return try _.string_table.get(idx);
        }
        if (_.fields[offset].kind == HeapFieldKind.EnumValue) {
            if (idx >= _.fields[offset].enum_values.len) {
                return HeapSnapshotError.IndexOutOfRange;
            }
            return _.fields[offset].enum_values[idx];
        }
        return HeapSnapshotError.TypeMismatch;
    }

    pub fn setString(*_, field_name: []const u8, value: []const u8): !void {
        const offset = try _.findField(field_name);
        if (_.fields[offset].kind == HeapFieldKind.StringRef) {
            const idx = try _.string_table.add(value);
            _.buffer[_.position + offset] = @intCast(idx);
            return;
        }
        if (_.fields[offset].kind == HeapFieldKind.EnumValue) {
            let i: usize = 0;
            while (i < _.fields[offset].enum_values.len) {
                if (strEq(_.fields[offset].enum_values[i], value)) {
                    _.buffer[_.position + offset] = @intCast(i);
                    return;
                }
                i += 1;
            }
            return HeapSnapshotError.IndexOutOfRange;
        }
        return HeapSnapshotError.TypeMismatch;
    }
}

/// Forward iterator over fixed-stride records in a Chrome heap snapshot section.
pub struct ChromeHeapSnapshotRecordIterator {
    buffer: []i64,
    fields: []const HeapFieldSpec,
    string_table: *ChromeHeapSnapshotStringTable,
    position: usize,

    pub static fn init(
        buffer: []i64,
        fields: []const HeapFieldSpec,
        string_table: *ChromeHeapSnapshotStringTable,
    ): !ChromeHeapSnapshotRecordIterator {
        if (fields.len == 0 || buffer.len % fields.len != 0) {
            return HeapSnapshotError.InvalidBufferSize;
        }
        return ChromeHeapSnapshotRecordIterator{
            buffer: buffer,
            fields: fields,
            string_table: string_table,
            position: 0,
        };
    }

    pub fn next(*_): !ChromeHeapSnapshotRecordAccessor? {
        if (_.position >= _.buffer.len) {
            return null;
        }
        const acc = try ChromeHeapSnapshotRecordAccessor.init(_.buffer, _.fields, _.string_table, _.position);
        _.position += _.fields.len;
        return acc;
    }

    pub fn count(): usize {
        if (_.fields.len == 0) { return 0; }
        return _.buffer.len / _.fields.len;
    }

    pub fn reset(*_) {
        _.position = 0;
    }
}

pub const TRACE_FUNCTION_INFO_FIELDS: [6]HeapFieldSpec = .{
    HeapFieldSpec{ name: "function_id", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "name", kind: HeapFieldKind.StringRef },
    HeapFieldSpec{ name: "script_name", kind: HeapFieldKind.StringRef },
    HeapFieldSpec{ name: "script_id", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "line", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "column", kind: HeapFieldKind.Number },
};

pub const LOCATION_FIELDS: [4]HeapFieldSpec = .{
    HeapFieldSpec{ name: "object_index", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "script_id", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "line", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "column", kind: HeapFieldKind.Number },
};

pub const NODE_FIELDS: [5]HeapFieldSpec = .{
    HeapFieldSpec{ name: "type", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "name", kind: HeapFieldKind.StringRef },
    HeapFieldSpec{ name: "id", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "self_size", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "edge_count", kind: HeapFieldKind.Number },
};

pub const EDGE_FIELDS: [3]HeapFieldSpec = .{
    HeapFieldSpec{ name: "type", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "name_or_index", kind: HeapFieldKind.Number },
    HeapFieldSpec{ name: "to_node", kind: HeapFieldKind.Number },
};

/// Top-level Chrome heap snapshot processor (`ChromeHeapSnapshotProcessor`).
pub struct ChromeHeapSnapshotProcessor {
    pub string_table: ChromeHeapSnapshotStringTable,
    pub trace_function_infos_buf: []i64,
    pub locations_buf: []i64,
    pub nodes_buf: []i64,
    pub edges_buf: []i64,

    pub static fn init(
        allocator: std.mem.Allocator,
        strings: []const []const u8,
        trace_function_infos_buf: []i64,
        locations_buf: []i64,
        nodes_buf: []i64,
        edges_buf: []i64,
    ): !ChromeHeapSnapshotProcessor {
        return ChromeHeapSnapshotProcessor{
            string_table: try ChromeHeapSnapshotStringTable.init(allocator, strings),
            trace_function_infos_buf: trace_function_infos_buf,
            locations_buf: locations_buf,
            nodes_buf: nodes_buf,
            edges_buf: edges_buf,
        };
    }

    pub fn deinit(*_) {
        _.string_table.deinit();
    }

    pub fn traceFunctionInfos(*_): !ChromeHeapSnapshotRecordIterator {
        return try ChromeHeapSnapshotRecordIterator.init(_.trace_function_infos_buf, &TRACE_FUNCTION_INFO_FIELDS, &_.string_table);
    }

    pub fn locations(*_): !ChromeHeapSnapshotRecordIterator {
        return try ChromeHeapSnapshotRecordIterator.init(_.locations_buf, &LOCATION_FIELDS, &_.string_table);
    }

    pub fn nodes(*_): !ChromeHeapSnapshotRecordIterator {
        return try ChromeHeapSnapshotRecordIterator.init(_.nodes_buf, &NODE_FIELDS, &_.string_table);
    }

    pub fn edges(*_): !ChromeHeapSnapshotRecordIterator {
        return try ChromeHeapSnapshotRecordIterator.init(_.edges_buf, &EDGE_FIELDS, &_.string_table);
    }
}

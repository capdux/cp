// RFC 7541 HPACK Header Decompressor (ported from hpack.js/lib/hpack/decompressor.js)
const std = @import("std");
import { HpackError } from "./utils.cp";
import { Decoder } from "./decoder.cp";
import { Table, TableOptions } from "./table.cp";

pub struct DecodedHeader {
    pub name: []u8,
    pub value: []u8,
    pub never_index: bool,
}

pub struct DecompressorOptions {
    pub table: TableOptions = TableOptions{},
}

pub struct Decompressor {
    pub allocator: std.mem.Allocator,
    pub decoder: Decoder,
    pub table: Table,
    pub headers: std.ArrayList(DecodedHeader) = .empty,

    pub static fn init(allocator: std.mem.Allocator, options: DecompressorOptions): Decompressor {
        return Decompressor{
            allocator: allocator,
            decoder: Decoder.init(allocator),
            table: Table.init(allocator, options.table),
            headers: .empty,
        };
    }

    pub fn deinit(*_) {
        _.clearHeaders();
        _.headers.deinit(_.allocator);
        _.decoder.deinit();
        _.table.deinit();
    }

    pub fn clearHeaders(*_) {
        for (i of 0.._.headers.items.len) {
            unsafe { _.allocator.free(_.headers.items[i].name); }
            unsafe { _.allocator.free(_.headers.items[i].value); }
        }
        _.headers.clearRetainingCapacity();
    }

    /// Feed compressed HPACK wire bytes into the decompressor.
    pub fn write(*_, data: []const u8): HpackError!void {
        try _.decoder.push(data);
    }

    /// Execute decoding loop until all buffered HPACK bytes are consumed.
    pub fn execute(*_): HpackError!void {
        while (!_.decoder.isEmpty()) {
            try _.executeOne();
        }
        _.decoder.compact();
    }

    /// Update maximum dynamic table size.
    pub fn updateTableSize(*_, new_size: usize): HpackError!void {
        try _.table.updateSize(new_size);
    }

    /// Read all decoded headers currently accumulated.
    pub fn readAll(): []const DecodedHeader {
        return _.headers.items;
    }

    fn executeOne(*_): HpackError!void {
        const is_indexed = try _.decoder.decodeBit();
        if (is_indexed != 0) {
            try _.processIndexed();
            return;
        }

        const is_incremental = try _.decoder.decodeBit();
        let never_index: u8 = 0;
        if (is_incremental == 0) {
            const is_update = try _.decoder.decodeBit();
            if (is_update != 0) {
                try _.processUpdate();
                return;
            }
            never_index = try _.decoder.decodeBit();
        }

        try _.processLiteral(is_incremental != 0, never_index != 0);
    }

    fn processIndexed(*_): HpackError!void {
        const index = try _.decoder.decodeInt();
        const entry = try _.table.lookup(index);

        const name_copy = unsafe { _.allocator.dupe(u8, entry.name) } catch return HpackError.OutOfMemory;
        errdefer { unsafe { _.allocator.free(name_copy); } }
        const value_copy = unsafe { _.allocator.dupe(u8, entry.value) } catch return HpackError.OutOfMemory;
        errdefer { unsafe { _.allocator.free(value_copy); } }

        _.headers.append(_.allocator, DecodedHeader{
            name: name_copy,
            value: value_copy,
            never_index: false,
        }) catch return HpackError.OutOfMemory;
    }

    fn processLiteral(*_, incremental: bool, never_index: bool): HpackError!void {
        const index = try _.decoder.decodeInt();

        let name: []u8 = undefined;
        let name_size: usize = 0;
        if (index == 0) {
            name = try _.decoder.decodeStr(_.allocator);
            name_size = name.len;
        } else {
            const entry = try _.table.lookup(index);
            name = unsafe { _.allocator.dupe(u8, entry.name) } catch return HpackError.OutOfMemory;
            name_size = entry.name_size;
        }
        errdefer { unsafe { _.allocator.free(name); } }

        const value = try _.decoder.decodeStr(_.allocator);
        errdefer { unsafe { _.allocator.free(value); } }
        const value_size = value.len;

        if (incremental) {
            try _.table.add(name, value, name_size, value_size);
        }

        _.headers.append(_.allocator, DecodedHeader{
            name: name,
            value: value,
            never_index: never_index,
        }) catch return HpackError.OutOfMemory;
    }

    fn processUpdate(*_): HpackError!void {
        const new_size = try _.decoder.decodeInt();
        try _.updateTableSize(new_size);
    }
}

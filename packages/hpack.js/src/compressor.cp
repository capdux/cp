// RFC 7541 HPACK Header Compressor (ported from hpack.js/lib/hpack/compressor.js)
const std = @import("std");
import { HpackError } from "./utils.cp";
import { Encoder } from "./encoder.cp";
import { Table, TableOptions } from "./table.cp";

pub struct HeaderInput {
    pub name: []const u8,
    pub value: []const u8,
    pub never_index: bool = false,
    pub incremental: bool = true,
    pub huffman: bool = true,
}

pub struct CompressorOptions {
    pub table: TableOptions = TableOptions{},
}

pub struct Compressor {
    pub allocator: std.mem.Allocator,
    pub table: Table,
    pub out_buffer: std.ArrayList(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, options: CompressorOptions): Compressor {
        return Compressor{
            allocator: allocator,
            table: Table.init(allocator, options.table),
            out_buffer: .empty,
        };
    }

    pub fn deinit(*_) {
        _.table.deinit();
        _.out_buffer.deinit(_.allocator);
    }

    /// Compress a list of headers and append the HPACK wire bytes to internal output buffer.
    pub fn write(*_, headers: []const HeaderInput): HpackError!void {
        let enc = Encoder.init(_.allocator);
        defer enc.deinit();

        for (i of 0..headers.len) {
            try _.encodeHeader(&enc, headers[i]);
        }
        _.out_buffer.appendSlice(_.allocator, enc.slice()) catch return HpackError.OutOfMemory;
    }

    /// Read and drain all compressed bytes accumulated so far.
    pub fn read(*_): HpackError![]u8 {
        return _.out_buffer.toOwnedSlice(_.allocator) catch return HpackError.OutOfMemory;
    }

    /// Emit a dynamic table size update (RFC 7541 §6.3) and update local table max size.
    pub fn updateTableSize(*_, new_size: usize): HpackError!void {
        let size = new_size;
        if (size >= _.table.protocol_max_size) {
            size = _.table.protocol_max_size;
        }
        let enc = Encoder.init(_.allocator);
        defer enc.deinit();
        // 001xxxxx Dynamic Table Size Update
        try enc.encodeBits(1, 3);
        try enc.encodeInt(size);
        _.out_buffer.appendSlice(_.allocator, enc.slice()) catch return HpackError.OutOfMemory;
        try _.table.updateSize(size);
    }

    /// Reset dynamic table by emitting size=0 update followed by restoring previous max_size.
    pub fn reset(*_): HpackError!void {
        let enc = Encoder.init(_.allocator);
        defer enc.deinit();
        const prev_size = _.table.max_size;

        // Evict all entries with size update to 0
        try enc.encodeBits(1, 3);
        try enc.encodeInt(0);
        try _.table.updateSize(0);

        // Restore previous max size
        try enc.encodeBits(1, 3);
        try enc.encodeInt(prev_size);
        try _.table.updateSize(prev_size);

        _.out_buffer.appendSlice(_.allocator, enc.slice()) catch return HpackError.OutOfMemory;
    }

    fn encodeHeader(*_, enc: *Encoder, header: HeaderInput): HpackError!void {
        let index: isize = 0;
        let is_indexed: u8 = 0;
        let is_incremental: u8 = 0;
        let never_index: u8 = 0;

        if (header.never_index) {
            never_index = 1;
        } else {
            index = _.table.reverseLookup(header.name, header.value);
            if (index > 0) is_indexed = 1;
            if (header.incremental) is_incremental = 1;
        }

        try enc.encodeBit(is_indexed);
        if (is_indexed != 0) {
            try enc.encodeInt(index as usize);
            return;
        }

        try enc.encodeBit(is_incremental);
        if (is_incremental != 0) {
            try _.table.add(header.name, header.value, header.name.len, header.value.len);
        } else {
            // Update = false (0), NeverIndexed = 0 or 1
            try enc.encodeBit(0);
            try enc.encodeBit(never_index);
        }

        // Negative index means name-only match
        const name_idx: usize = if (index < 0) ((-index) as usize) else 0;
        try enc.encodeInt(name_idx);
        if (name_idx == 0) {
            try enc.encodeStr(header.name, header.huffman);
        }
        try enc.encodeStr(header.value, header.huffman);
    }
}

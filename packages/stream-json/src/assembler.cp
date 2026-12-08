import { TokenName, Token, ValueKind, ObjectField, StreamValue } from "./tokens.cp";
const std = @import("std");

pub struct AssemblerOptions {
    pub number_as_string: bool = false,
}

enum FrameKind {
    object,
    array,
}

struct Frame {
    kind: FrameKind,
    obj_fields: std.ArrayList(ObjectField),
    arr_items: std.ArrayList(StreamValue),
    pending_key: ([]const u8)? = null,
}

pub struct Assembler {
    pub options: AssemblerOptions,
    pub stack: std.ArrayList(Frame),
    pub current: StreamValue? = null,
    pub done: bool = true,
    pub key_buf: std.ArrayList(u8),
    pub str_buf: std.ArrayList(u8),
    pub num_buf: std.ArrayList(u8),
    pub collecting_key: bool = false,
    pub collecting_str: bool = false,
    pub collecting_num: bool = false,

    pub static fn init(opts: AssemblerOptions): Assembler {
        return Assembler{
            .options = opts,
            .stack = .empty,
            .key_buf = .empty,
            .str_buf = .empty,
            .num_buf = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
        _.key_buf.deinit(alloc);
        _.str_buf.deinit(alloc);
        _.num_buf.deinit(alloc);
    }

    fn saveValue(*_, alloc: std.mem.Allocator, val: StreamValue): !void {
        if (_.stack.items.len == 0) {
            _.current = val;
            _.done = true;
            return;
        }
        let top = &_.stack.items[_.stack.items.len - 1];
        if (top.kind == FrameKind.array) {
            try top.arr_items.append(alloc, val);
        } else {
            const k = top.pending_key orelse "";
            try top.obj_fields.append(alloc, ObjectField{ .key = k, .value = val });
            top.pending_key = null;
        }
    }

    pub fn consume(*_, alloc: std.mem.Allocator, tok: Token): !StreamValue? {
        switch (tok.name) {
            .startObject => {
                _.done = false;
                try _.stack.append(alloc, Frame{
                    .kind = FrameKind.object,
                    .obj_fields = .empty,
                    .arr_items = .empty,
                });
            },
            .endObject => {
                if (_.stack.items.len == 0) return error.AssemblerStackUnderflow;
                let frame = _.stack.pop().?;
                const fields = try frame.obj_fields.toOwnedSlice(alloc);
                try _.saveValue(alloc, StreamValue.obj(fields));
                if (_.done) return _.current;
            },
            .startArray => {
                _.done = false;
                try _.stack.append(alloc, Frame{
                    .kind = FrameKind.array,
                    .obj_fields = .empty,
                    .arr_items = .empty,
                });
            },
            .endArray => {
                if (_.stack.items.len == 0) return error.AssemblerStackUnderflow;
                let frame = _.stack.pop().?;
                const items = try frame.arr_items.toOwnedSlice(alloc);
                try _.saveValue(alloc, StreamValue.arr(items));
                if (_.done) return _.current;
            },
            .startKey => {
                _.collecting_key = true;
                _.key_buf.clearRetainingCapacity();
            },
            .endKey => {
                _.collecting_key = false;
            },
            .keyValue => {
                if (_.stack.items.len > 0) {
                    _.stack.items[_.stack.items.len - 1].pending_key = tok.value;
                }
            },
            .startString => {
                _.collecting_str = true;
                _.str_buf.clearRetainingCapacity();
            },
            .stringChunk => {
                if (_.collecting_key) {
                    try _.key_buf.appendSlice(alloc, tok.value);
                } else if (_.collecting_str) {
                    try _.str_buf.appendSlice(alloc, tok.value);
                }
            },
            .endString => {
                _.collecting_str = false;
            },
            .stringValue => {
                try _.saveValue(alloc, StreamValue.str(tok.value));
                if (_.done) return _.current;
            },
            .startNumber => {
                _.collecting_num = true;
                _.num_buf.clearRetainingCapacity();
            },
            .numberChunk => {
                if (_.collecting_num) try _.num_buf.appendSlice(alloc, tok.value);
            },
            .endNumber => {
                _.collecting_num = false;
            },
            .numberValue => {
                if (_.options.number_as_string) {
                    try _.saveValue(alloc, StreamValue.str(tok.value));
                } else {
                    const num = std.fmt.parseFloat(f64, tok.value) catch 0.0;
                    try _.saveValue(alloc, StreamValue.number(num));
                }
                if (_.done) return _.current;
            },
            .nullValue => {
                try _.saveValue(alloc, StreamValue.nullVal());
                if (_.done) return _.current;
            },
            .trueValue => {
                try _.saveValue(alloc, StreamValue.boolean(true));
                if (_.done) return _.current;
            },
            .falseValue => {
                try _.saveValue(alloc, StreamValue.boolean(false));
                if (_.done) return _.current;
            },
            .comment => {},
        }
        return null;
    }

    pub fn depth(): usize {
        return _.stack.items.len;
    }
}

pub struct DisassemblerOptions {
    pub pack_keys: bool = true,
    pub pack_strings: bool = true,
    pub pack_numbers: bool = true,
    pub stream_keys: bool = true,
    pub stream_strings: bool = true,
    pub stream_numbers: bool = true,
}

pub struct Disassembler {
    pub options: DisassemblerOptions,

    pub static fn init(opts: DisassemblerOptions): Disassembler {
        return Disassembler{ .options = opts };
    }

    pub fn disassemble(alloc: std.mem.Allocator, val: StreamValue, out: *std.ArrayList(Token)): !void {
        switch (val.kind) {
            .null_val => try out.append(alloc, Token.withValue(TokenName.nullValue, "null")),
            .bool_val => {
                if (val.bool_v) try out.append(alloc, Token.withValue(TokenName.trueValue, "true"))
                else try out.append(alloc, Token.withValue(TokenName.falseValue, "false"));
            },
            .num_val => {
                const s = if (val.num_v == @trunc(val.num_v) and @abs(val.num_v) < 1e15)
                    try std.fmt.allocPrint(alloc, "{d}", .{@as(i64, @intFromFloat(val.num_v))})
                else
                    try std.fmt.allocPrint(alloc, "{d}", .{val.num_v});
                if (_.options.stream_numbers) {
                    try out.append(alloc, Token.simple(TokenName.startNumber));
                    try out.append(alloc, Token.withValue(TokenName.numberChunk, s));
                    try out.append(alloc, Token.simple(TokenName.endNumber));
                }
                if (_.options.pack_numbers) {
                    try out.append(alloc, Token.withValue(TokenName.numberValue, s));
                }
            },
            .str_val => {
                if (_.options.stream_strings) {
                    try out.append(alloc, Token.simple(TokenName.startString));
                    if (val.str_v.len > 0) try out.append(alloc, Token.withValue(TokenName.stringChunk, val.str_v));
                    try out.append(alloc, Token.simple(TokenName.endString));
                }
                if (_.options.pack_strings) {
                    try out.append(alloc, Token.withValue(TokenName.stringValue, val.str_v));
                }
            },
            .array_val => {
                try out.append(alloc, Token.simple(TokenName.startArray));
                for (item of val.arr_v) {
                    try _.disassemble(alloc, item, out);
                }
                try out.append(alloc, Token.simple(TokenName.endArray));
            },
            .object_val => {
                try out.append(alloc, Token.simple(TokenName.startObject));
                for (field of val.obj_v) {
                    if (_.options.stream_keys) {
                        try out.append(alloc, Token.simple(TokenName.startKey));
                        if (field.key.len > 0) try out.append(alloc, Token.withValue(TokenName.stringChunk, field.key));
                        try out.append(alloc, Token.simple(TokenName.endKey));
                    }
                    if (_.options.pack_keys) {
                        try out.append(alloc, Token.withValue(TokenName.keyValue, field.key));
                    }
                    try _.disassemble(alloc, field.value, out);
                }
                try out.append(alloc, Token.simple(TokenName.endObject));
            },
        }
    }
}

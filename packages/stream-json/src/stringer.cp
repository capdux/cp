import { TokenName, Token, writeJsonEscaped } from "./tokens.cp";
const std = @import("std");

pub struct StringerOptions {
    pub make_array: bool = false,
    pub use_values: bool = true,
    pub use_key_values: bool = true,
    pub use_string_values: bool = true,
    pub use_number_values: bool = true,
    pub json_streaming: bool = false,
    pub indent: usize = 0,
}

enum StrState {
    root,
    in_object_start,
    in_object_key_done,
    in_object_val_done,
    in_array_start,
    in_array_val_done,
}

pub struct Stringer {
    pub options: StringerOptions,
    pub stack: std.ArrayList(StrState),
    pub out: std.ArrayList(u8),
    pub depth: usize = 0,
    pub top_value_count: usize = 0,
    pub in_raw_key: bool = false,
    pub in_raw_str: bool = false,
    pub in_raw_num: bool = false,
    pub started_array: bool = false,

    pub static fn init(opts: StringerOptions): Stringer {
        return Stringer{
            .options = opts,
            .stack = .empty,
            .out = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
        _.out.deinit(alloc);
    }

    fn writeIndent(*_, alloc: std.mem.Allocator): !void {
        if (_.options.indent == 0) return;
        try _.out.append(alloc, '\n');
        const spaces = _.depth * _.options.indent;
        let k: usize = 0;
        while (k < spaces) {
            try _.out.append(alloc, ' ');
            k += 1;
        }
    }

    fn beforeValue(*_, alloc: std.mem.Allocator): !void {
        if (_.stack.items.len == 0) {
            if (_.options.make_array) {
                if (!_.started_array) {
                    try _.out.append(alloc, '[');
                    _.started_array = true;
                } else {
                    try _.out.append(alloc, ',');
                }
            } else if (_.options.json_streaming and _.top_value_count > 0) {
                try _.out.append(alloc, '\n');
            }
            return;
        }
        let top = &_.stack.items[_.stack.items.len - 1];
        switch (top.*) {
            .in_array_start => {
                top.* = StrState.in_array_val_done;
                try _.writeIndent(alloc);
            },
            .in_array_val_done => {
                try _.out.append(alloc, ',');
                try _.writeIndent(alloc);
            },
            .in_object_key_done => {
                try _.out.append(alloc, ':');
                if (_.options.indent > 0) try _.out.append(alloc, ' ');
                top.* = StrState.in_object_val_done;
            },
            else => {},
        }
    }

    fn afterValue(*_) {
        if (_.stack.items.len == 0) _.top_value_count += 1;
    }

    fn beforeKey(*_, alloc: std.mem.Allocator): !void {
        if (_.stack.items.len == 0) return;
        let top = &_.stack.items[_.stack.items.len - 1];
        if (top.* == StrState.in_object_val_done) {
            try _.out.append(alloc, ',');
        }
        try _.writeIndent(alloc);
        top.* = StrState.in_object_key_done;
    }

    pub fn consume(*_, alloc: std.mem.Allocator, tok: Token): !void {
        switch (tok.name) {
            .startObject => {
                try _.beforeValue(alloc);
                try _.out.append(alloc, '{');
                _.depth += 1;
                try _.stack.append(alloc, StrState.in_object_start);
            },
            .endObject => {
                const prev = if (_.stack.items.len > 0) _.stack.pop().? else StrState.root;
                if (_.depth > 0) _.depth -= 1;
                if (prev != StrState.in_object_start) try _.writeIndent(alloc);
                try _.out.append(alloc, '}');
                _.afterValue();
            },
            .startArray => {
                try _.beforeValue(alloc);
                try _.out.append(alloc, '[');
                _.depth += 1;
                try _.stack.append(alloc, StrState.in_array_start);
            },
            .endArray => {
                const prev = if (_.stack.items.len > 0) _.stack.pop().? else StrState.root;
                if (_.depth > 0) _.depth -= 1;
                if (prev != StrState.in_array_start) try _.writeIndent(alloc);
                try _.out.append(alloc, ']');
                _.afterValue();
            },
            .startKey => {
                if (!_.options.use_key_values) {
                    try _.beforeKey(alloc);
                    try _.out.append(alloc, '"');
                    _.in_raw_key = true;
                }
            },
            .endKey => {
                if (!_.options.use_key_values) {
                    try _.out.append(alloc, '"');
                    _.in_raw_key = false;
                }
            },
            .keyValue => {
                if (_.options.use_key_values) {
                    try _.beforeKey(alloc);
                    try writeJsonEscaped(alloc, &_.out, tok.value);
                }
            },
            .startString => {
                if (!_.options.use_string_values) {
                    try _.beforeValue(alloc);
                    try _.out.append(alloc, '"');
                    _.in_raw_str = true;
                }
            },
            .endString => {
                if (!_.options.use_string_values) {
                    try _.out.append(alloc, '"');
                    _.in_raw_str = false;
                    _.afterValue();
                }
            },
            .stringChunk => {
                if (_.in_raw_key or _.in_raw_str) {
                    for (c of tok.value) {
                        if (c == '"') try _.out.appendSlice(alloc, "\\\"")
                        else if (c == '\\') try _.out.appendSlice(alloc, "\\\\")
                        else try _.out.append(alloc, c);
                    }
                }
            },
            .stringValue => {
                if (_.options.use_string_values) {
                    try _.beforeValue(alloc);
                    try writeJsonEscaped(alloc, &_.out, tok.value);
                    _.afterValue();
                }
            },
            .startNumber => {
                if (!_.options.use_number_values) {
                    try _.beforeValue(alloc);
                    _.in_raw_num = true;
                }
            },
            .numberChunk => {
                if (_.in_raw_num) try _.out.appendSlice(alloc, tok.value);
            },
            .endNumber => {
                if (!_.options.use_number_values) {
                    _.in_raw_num = false;
                    _.afterValue();
                }
            },
            .numberValue => {
                if (_.options.use_number_values) {
                    try _.beforeValue(alloc);
                    try _.out.appendSlice(alloc, tok.value);
                    _.afterValue();
                }
            },
            .nullValue => {
                try _.beforeValue(alloc);
                try _.out.appendSlice(alloc, "null");
                _.afterValue();
            },
            .trueValue => {
                try _.beforeValue(alloc);
                try _.out.appendSlice(alloc, "true");
                _.afterValue();
            },
            .falseValue => {
                try _.beforeValue(alloc);
                try _.out.appendSlice(alloc, "false");
                _.afterValue();
            },
            .comment => {},
        }
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.options.make_array) {
            if (!_.started_array) try _.out.append(alloc, '[');
            try _.out.append(alloc, ']');
        }
        return _.out.toOwnedSlice(alloc);
    }
}

pub struct Batcher {
    pub batch_size: usize,
    pub buffer: std.ArrayList(Token),

    pub static fn init(batch_size: usize): Batcher {
        return Batcher{
            .batch_size = if (batch_size == 0) 100 else batch_size,
            .buffer = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buffer.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, tok: Token): !([]Token)? {
        try _.buffer.append(alloc, tok);
        if (_.buffer.items.len >= _.batch_size) {
            return try _.buffer.toOwnedSlice(alloc);
        }
        return null;
    }

    pub fn flush(*_, alloc: std.mem.Allocator): !([]Token)? {
        if (_.buffer.items.len == 0) return null;
        return try _.buffer.toOwnedSlice(alloc);
    }
}

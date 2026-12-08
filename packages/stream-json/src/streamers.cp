import { TokenName, Token, StreamValue } from "./tokens.cp";
import { Assembler, AssemblerOptions } from "./assembler.cp";
const std = @import("std");

pub struct StreamArrayItem {
    pub key: usize,
    pub value: StreamValue,
}

pub struct StreamObjectItem {
    pub key: []const u8,
    pub value: StreamValue,
}

pub struct StreamValueItem {
    pub key: usize,
    pub value: StreamValue,
}

pub struct StreamArray {
    pub assembler: Assembler,
    pub started: bool = false,
    pub level: usize = 0,
    pub index: usize = 0,

    pub static fn init(opts: AssemblerOptions): StreamArray {
        return StreamArray{ .assembler = Assembler.init(opts) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.assembler.deinit(alloc);
    }

    pub fn processTokens(*_, alloc: std.mem.Allocator, tokens: []const Token): ![]StreamArrayItem {
        let items: std.ArrayList(StreamArrayItem) = .empty;
        for (tok of tokens) {
            if (!_.started) {
                if (tok.name == TokenName.startArray) {
                    _.started = true;
                    _.level = 1;
                    continue;
                }
                return error.ExpectedTopLevelArray;
            }
            if (_.level == 1 and tok.name == TokenName.endArray) {
                _.level = 0;
                break;
            }
            if (tok.name == TokenName.startArray or tok.name == TokenName.startObject) {
                _.level += 1;
            } else if (tok.name == TokenName.endArray or tok.name == TokenName.endObject) {
                if (_.level > 0) _.level -= 1;
            }
            const res = try _.assembler.consume(alloc, tok);
            if (res != null and _.level == 1) {
                try items.append(alloc, StreamArrayItem{ .key = _.index, .value = res.? });
                _.index += 1;
            }
        }
        return items.toOwnedSlice(alloc);
    }
}

pub struct StreamObject {
    pub assembler: Assembler,
    pub started: bool = false,
    pub level: usize = 0,
    pub current_key: []const u8 = "",

    pub static fn init(opts: AssemblerOptions): StreamObject {
        return StreamObject{ .assembler = Assembler.init(opts) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.assembler.deinit(alloc);
    }

    pub fn processTokens(*_, alloc: std.mem.Allocator, tokens: []const Token): ![]StreamObjectItem {
        let items: std.ArrayList(StreamObjectItem) = .empty;
        for (tok of tokens) {
            if (!_.started) {
                if (tok.name == TokenName.startObject) {
                    _.started = true;
                    _.level = 1;
                    continue;
                }
                return error.ExpectedTopLevelObject;
            }
            if (_.level == 1 and tok.name == TokenName.endObject) {
                _.level = 0;
                break;
            }
            if (_.level == 1 and (tok.name == TokenName.startKey or tok.name == TokenName.endKey or tok.name == TokenName.stringChunk)) {
                continue;
            }
            if (_.level == 1 and tok.name == TokenName.keyValue) {
                _.current_key = tok.value;
                continue;
            }
            if (tok.name == TokenName.startArray or tok.name == TokenName.startObject) {
                _.level += 1;
            } else if (tok.name == TokenName.endArray or tok.name == TokenName.endObject) {
                if (_.level > 0) _.level -= 1;
            }
            const res = try _.assembler.consume(alloc, tok);
            if (res != null and _.level == 1) {
                try items.append(alloc, StreamObjectItem{ .key = _.current_key, .value = res.? });
            }
        }
        return items.toOwnedSlice(alloc);
    }
}

pub struct StreamValues {
    pub assembler: Assembler,
    pub index: usize = 0,

    pub static fn init(opts: AssemblerOptions): StreamValues {
        return StreamValues{ .assembler = Assembler.init(opts) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.assembler.deinit(alloc);
    }

    pub fn processTokens(*_, alloc: std.mem.Allocator, tokens: []const Token): ![]StreamValueItem {
        let items: std.ArrayList(StreamValueItem) = .empty;
        for (tok of tokens) {
            const res = try _.assembler.consume(alloc, tok);
            if (res != null and _.assembler.depth() == 0) {
                try items.append(alloc, StreamValueItem{ .key = _.index, .value = res.? });
                _.index += 1;
            }
        }
        return items.toOwnedSlice(alloc);
    }
}

pub struct TokenStats {
    pub total: usize = 0,
    pub objects: usize = 0,
    pub arrays: usize = 0,
    pub keys: usize = 0,
    pub strings: usize = 0,
    pub numbers: usize = 0,
    pub booleans: usize = 0,
    pub nulls: usize = 0,
    pub comments: usize = 0,
}

pub fn countTokenStats(tokens: []const Token): TokenStats {
    let st = TokenStats{};
    for (t of tokens) {
        st.total += 1;
        switch (t.name) {
            .startObject => st.objects += 1,
            .startArray => st.arrays += 1,
            .keyValue => st.keys += 1,
            .stringValue => st.strings += 1,
            .numberValue => st.numbers += 1,
            .trueValue, .falseValue => st.booleans += 1,
            .nullValue => st.nulls += 1,
            .comment => st.comments += 1,
            else => {},
        }
    }
    return st;
}

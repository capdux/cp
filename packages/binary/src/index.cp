// Source: npm/binary@0.3.0 (https://github.com/substack/node-binary, MIT) | Upstream LOC: 425 -> CP LOC: 449 (105.6%)
const std = @import("std");
import {
    readU16BE,
    readU16LE,
    readU32BE,
    readU32LE,
    readU64BE,
    readU64LE,
    indexOfBytes,
} from "cap:bin";

export { VarTag, VarValue, Vars } from "./vars.cp";
import { VarValue, Vars } from "./vars.cp";

pub type TapFn = *const fn (*BinaryParser, *Vars, usize): void;
pub type LoopFn = *const fn (*BinaryParser, *Vars, *bool, usize): void;

pub fn decodeLEu(bytes: []const u8): u64 {
    return switch (bytes.len) {
        1 => bytes[0],
        2 => readU16LE(bytes, 0) ?? 0,
        4 => readU32LE(bytes, 0) ?? 0,
        8 => readU64LE(bytes, 0) ?? 0,
        else => 0,
    };
}

pub fn decodeBEu(bytes: []const u8): u64 {
    return switch (bytes.len) {
        1 => bytes[0],
        2 => readU16BE(bytes, 0) ?? 0,
        4 => readU32BE(bytes, 0) ?? 0,
        8 => readU64BE(bytes, 0) ?? 0,
        else => 0,
    };
}

pub fn decodeLEs(bytes: []const u8): i64 {
    return switch (bytes.len) {
        1 => @as(i8, @bitCast(bytes[0])),
        2 => @as(i16, @bitCast(readU16LE(bytes, 0) ?? 0)),
        4 => @as(i32, @bitCast(readU32LE(bytes, 0) ?? 0)),
        8 => @as(i64, @bitCast(readU64LE(bytes, 0) ?? 0)),
        else => 0,
    };
}

pub fn decodeBEs(bytes: []const u8): i64 {
    return switch (bytes.len) {
        1 => @as(i8, @bitCast(bytes[0])),
        2 => @as(i16, @bitCast(readU16BE(bytes, 0) ?? 0)),
        4 => @as(i32, @bitCast(readU32BE(bytes, 0) ?? 0)),
        8 => @as(i64, @bitCast(readU64BE(bytes, 0) ?? 0)),
        else => 0,
    };
}

pub struct BinaryParser {
    alloc: std.mem.Allocator,
    pub data: []const u8,
    pub offset: usize = 0,
    root_vars: *Vars,
    pub vars: *Vars,
    pub last_err: anyerror? = null,

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): !BinaryParser {
        let root = try unsafe { alloc.create(Vars) };
        root.* = Vars.init(alloc);
        return BinaryParser {
            alloc: alloc,
            data: data,
            offset: 0,
            root_vars: root,
            vars: root,
        };
    }

    pub fn deinit(*_) {
        _.root_vars.deinit();
        unsafe { _.alloc.destroy(_.root_vars); }
    }

    fn setVar(*_, name: []const u8, val: VarValue) {
        _.vars.set(name, val) catch |e| {
            _.last_err = e;
        };
    }

    fn readUnsigned(*_, name: []const u8, bytes: usize, big_endian: bool): *BinaryParser {
        if (_.offset + bytes <= _.data.len) {
            const slice = _.data[_.offset.._.offset + bytes];
            _.offset += bytes;
            const v = if (big_endian) decodeBEu(slice) else decodeLEu(slice);
            _.setVar(name, VarValue.fromUint(v));
        } else {
            _.setVar(name, VarValue.nullVal());
        }
        return _;
    }

    fn readSigned(*_, name: []const u8, bytes: usize, big_endian: bool): *BinaryParser {
        if (_.offset + bytes <= _.data.len) {
            const slice = _.data[_.offset.._.offset + bytes];
            _.offset += bytes;
            const v = if (big_endian) decodeBEs(slice) else decodeLEs(slice);
            _.setVar(name, VarValue.fromInt(v));
        } else {
            _.setVar(name, VarValue.nullVal());
        }
        return _;
    }

    // 8-bit words
    pub fn word8(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, true); }
    pub fn word8u(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, true); }
    pub fn word8le(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, false); }
    pub fn word8lu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, false); }
    pub fn word8be(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, true); }
    pub fn word8bu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 1, true); }
    pub fn word8s(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 1, true); }
    pub fn word8ls(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 1, false); }
    pub fn word8bs(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 1, true); }

    // 16-bit words
    pub fn word16le(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 2, false); }
    pub fn word16lu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 2, false); }
    pub fn word16ls(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 2, false); }
    pub fn word16be(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 2, true); }
    pub fn word16bu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 2, true); }
    pub fn word16bs(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 2, true); }

    // 32-bit words
    pub fn word32le(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 4, false); }
    pub fn word32lu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 4, false); }
    pub fn word32ls(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 4, false); }
    pub fn word32be(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 4, true); }
    pub fn word32bu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 4, true); }
    pub fn word32bs(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 4, true); }

    // 64-bit words
    pub fn word64le(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 8, false); }
    pub fn word64lu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 8, false); }
    pub fn word64ls(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 8, false); }
    pub fn word64be(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 8, true); }
    pub fn word64bu(*_, name: []const u8): *BinaryParser { return _.readUnsigned(name, 8, true); }
    pub fn word64bs(*_, name: []const u8): *BinaryParser { return _.readSigned(name, 8, true); }

    pub fn buffer(*_, name: []const u8, size: usize): *BinaryParser {
        const start = @min(_.offset, _.data.len);
        const end = @min(_.data.len, start + size);
        _.offset += size;
        _.setVar(name, VarValue.fromBuffer(_.data[start..end]));
        return _;
    }

    pub fn bufferByVar(*_, name: []const u8, size_var: []const u8): *BinaryParser {
        const size = if (v := _.vars.get(size_var)) (v.asSize() ?? 0) else 0;
        return _.buffer(name, size);
    }

    pub fn skip(*_, bytes: usize): *BinaryParser {
        _.offset += bytes;
        return _;
    }

    pub fn skipByVar(*_, size_var: []const u8): *BinaryParser {
        const bytes = if (v := _.vars.get(size_var)) (v.asSize() ?? 0) else 0;
        _.offset += bytes;
        return _;
    }

    pub fn scan(*_, name: []const u8, search: []const u8): *BinaryParser {
        const start = @min(_.offset, _.data.len);
        if (search.len == 0) {
            _.setVar(name, VarValue.fromBuffer(_.data[start..start]));
            return _;
        }
        if (pos := indexOfBytes(_.data, search, start)) {
            _.setVar(name, VarValue.fromBuffer(_.data[start..pos]));
            _.offset = pos + search.len;
        } else {
            _.setVar(name, VarValue.fromBuffer(_.data[start.._.data.len]));
            _.offset = _.data.len + search.len;
        }
        return _;
    }

    pub fn tap(*_, cb: TapFn, ctx: usize): *BinaryParser {
        cb(_, _.vars, ctx);
        return _;
    }

    pub fn into(*_, key: []const u8, cb: TapFn, ctx: usize): *BinaryParser {
        const parent = _.vars;
        const child = parent.ensureSub(key) catch |e| {
            _.last_err = e;
            return _;
        };
        _.vars = child;
        cb(_, _.vars, ctx);
        _.vars = parent;
        return _;
    }

    pub fn peek(*_, cb: TapFn, ctx: usize): *BinaryParser {
        const was = _.offset;
        cb(_, _.vars, ctx);
        _.offset = was;
        return _;
    }

    pub fn loop(*_, cb: LoopFn, ctx: usize): *BinaryParser {
        let ended = false;
        while (!ended) {
            cb(_, _.vars, &ended, ctx);
        }
        return _;
    }

    pub fn flush(*_): *BinaryParser {
        _.vars.clear();
        return _;
    }

    pub fn eof(): bool {
        return _.offset >= _.data.len;
    }

    pub fn remaining(): usize {
        return if (_.offset < _.data.len) _.data.len - _.offset else 0;
    }
}

pub struct BinaryStream {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8) = .empty,
    pub ended: bool = false,

    pub static fn init(alloc: std.mem.Allocator): BinaryStream {
        return BinaryStream { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn write(*_, chunk: []const u8): !void {
        try _.buf.appendSlice(_.alloc, chunk);
    }

    pub fn end(*_) {
        _.ended = true;
    }

    pub fn length(): usize {
        return _.buf.items.len;
    }

    pub fn toParser(): !BinaryParser {
        return try BinaryParser.init(_.alloc, _.buf.items);
    }
}

pub fn parse(alloc: std.mem.Allocator, data: []const u8): !BinaryParser {
    return try BinaryParser.init(alloc, data);
}

pub fn stream(alloc: std.mem.Allocator): BinaryStream {
    return BinaryStream.init(alloc);
}

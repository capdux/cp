// Source: npm/minipass-sized@2.0.0 (https://github.com/isaacs/minipass-sized, ISC) | Upstream LOC: 64 -> CP LOC: 73 (114.1%)
const std = @import("std");
import { MinipassStream } from "../../minipass/src/index.cp";

pub const MAX_SAFE_SIZE: i64 = 9007199254740991;
pub const SizedError = error{ InvalidSize, BadSize, ObjectModeNotSupported };

pub struct SizeError {
    found: usize,
    expected: usize,
    code: string,
    name: string,

    pub static fn init(found: usize, expected: usize): SizeError {
        return SizeError{
            found: found,
            expected: expected,
            code: "EBADSIZE",
            name: "SizeError",
        };
    }

    pub fn formatMessage(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "Bad data size: expected {d} bytes, but got {d}",
            .{ _.expected, _.found },
        );
    }
}

pub struct MinipassSized {
    stream: MinipassStream,
    found: usize,
    expected: usize,
    last_err: (SizeError)?,

    pub static fn init(expected_size: i64, object_mode: bool): !MinipassSized {
        if (expected_size < 0 || expected_size > MAX_SAFE_SIZE) {
            return SizedError.InvalidSize;
        }
        if (object_mode) {
            return SizedError.ObjectModeNotSupported;
        }
        return MinipassSized{
            stream: MinipassStream.new(),
            found: 0,
            expected: @intCast(expected_size),
            last_err: null,
        };
    }

    pub fn write(*_, chunk: []const u8): !bool {
        _.found += chunk.len;
        if (_.found > _.expected) {
            _.last_err = SizeError.init(_.found, _.expected);
            return SizedError.BadSize;
        }
        return _.stream.write(chunk);
    }

    pub fn end(*_): !void {
        if (_.found != _.expected) {
            _.last_err = SizeError.init(_.found, _.expected);
            return SizedError.BadSize;
        }
        _.stream.end();
    }

    pub fn read(*_, out: []u8): usize { return _.stream.read(out); }
    pub fn isEnded(): bool { return _.stream.isEnded(); }
    pub fn lastSizeError(): (SizeError)? { return _.last_err; }
}

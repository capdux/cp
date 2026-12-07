// packages/gix-utils/src/progress.cp — Progress counters and I/O wrappers (mirrors gix_utils::progress)

const std = @import("std");
import { Vec } from "cap:collections";

/// Byte size wrapper (`gix_utils::progress::bytesize::ByteSize`).
pub struct ByteSize {
    pub bytes: u64 = 0;

    pub static fn new(n: u64): ByteSize { return ByteSize { bytes: n }; }

    pub fn format(alloc: std.mem.Allocator): string {
        return std.fmt.allocPrint(alloc, "{d}", .{ _.bytes }) catch "";
    }
}

/// Display mode flags for progress units.
pub struct ProgressUnit {
    pub label: string = "";
    pub decimals: usize = 0;
    pub show_throughput: bool = false;
    pub show_percentage: bool = false;
    pub is_range: bool = false;
}

/// Unit for displaying bytes with throughput and percentage.
pub fn bytesUnit(): ProgressUnit {
    return ProgressUnit { label: "B", decimals: 1, show_throughput: true, show_percentage: true };
}

/// Unit for displaying human-readable counts with `name` suffix and 1 decimal place.
pub fn countUnit(name: string): ProgressUnit {
    return countUnitWithDecimals(name, 1);
}

/// Unit for displaying human-readable counts with `name` suffix and `decimals` places.
pub fn countUnitWithDecimals(name: string, decimals: usize): ProgressUnit {
    return ProgressUnit { label: name, decimals: decimals, show_throughput: true, show_percentage: true };
}

/// Predefined unit for multi-step progress.
pub fn stepsUnit(): ProgressUnit {
    return ProgressUnit { label: "steps", is_range: true };
}

/// Lightweight progress counter tracking step increments and optional max target.
pub struct ProgressCounter {
    pub name: string = "";
    pub step: usize = 0;
    pub max: usize? = null;
    pub unit: ProgressUnit? = null;

    pub static fn new(name: string): ProgressCounter {
        return ProgressCounter { name: name };
    }

    pub fn init(*_, max_val: usize?, unit_val: ProgressUnit?) {
        _.max = max_val;
        _.unit = unit_val;
        _.step = 0;
    }

    pub fn incBy(*_, delta: usize) {
        _.step += delta;
    }

    pub fn inc(*_) {
        _.step += 1;
    }

    pub fn set(*_, value: usize) {
        _.step = value;
    }
}

/// Wrapper passing every read's byte count into a `ProgressCounter`.
pub struct ProgressReader {
    pub data: []const u8;
    pub pos: usize = 0;
    pub progress: *ProgressCounter;

    pub static fn new(data: []const u8, progress: *ProgressCounter): ProgressReader {
        return ProgressReader { data: data, pos: 0, progress: progress };
    }

    pub fn read(*_, out: []u8): usize {
        const avail = _.data.len - _.pos;
        const n = if (avail < out.len) avail else out.len;
        if (n > 0) {
            @memcpy(out[0..n], _.data[_.pos .. _.pos + n]);
            _.pos += n;
            _.progress.incBy(n);
        }
        return n;
    }
}

/// Wrapper passing every write's byte count into a `ProgressCounter`.
pub struct ProgressWriter {
    pub out: *Vec<u8>;
    pub progress: *ProgressCounter;

    pub static fn new(out: *Vec<u8>, progress: *ProgressCounter): ProgressWriter {
        return ProgressWriter { out: out, progress: progress };
    }

    pub fn write(*_, buf: []const u8): usize {
        for (i of 0..buf.len) {
            _.out.push(buf[i]);
        }
        _.progress.incBy(buf.len);
        return buf.len;
    }
}

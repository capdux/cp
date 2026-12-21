// Linux perf-map (`/tmp/perf-<pid>.map`) parser and JIT symbol resolver.
// Mirrors crates.io/pprof src/perfmap.rs.

const std = @import("std");
import { Symbol } from "./frames.cp";

/// A single entry parsed from a Linux perf map file (`<hex-addr> <hex-size> <symbol-name>`).
pub struct PerfMapEntry {
    pub startAddr: usize;
    pub size: usize;
    pub name: []u8;

    pub fn endAddr(): usize {
        return _.startAddr +| _.size;
    }

    pub fn contains(ip: usize): bool {
        return ip >= _.startAddr and ip < _.endAddr();
    }
}

/// Sorted in-memory Linux perf map symbol table for O(log N) JIT IP resolution.
pub struct PerfMap {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(PerfMapEntry);
    sorted: bool;

    pub static fn init(allocator: std.mem.Allocator): PerfMap {
        return PerfMap{
            .allocator = allocator,
            .entries = std.ArrayListUnmanaged(PerfMapEntry).empty,
            .sorted = true,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.entries.items[i].name); }
        }
        _.entries.deinit(_.allocator);
    }

    /// Parses standard perf-map text content (one `<hex-addr> <hex-size> <name>` per line).
    pub static fn parse(allocator: std.mem.Allocator, content: string): !PerfMap {
        let pm = PerfMap.init(allocator);
        errdefer pm.deinit();

        let pos: usize = 0;
        while (pos < content.len) {
            let lineEnd = pos;
            while (lineEnd < content.len and content[lineEnd] != '\n') {
                lineEnd += 1;
            }
            const rawLine = std.mem.trimEnd(u8, content[pos..lineEnd], "\r ");
            pos = if (lineEnd < content.len) lineEnd + 1 else content.len;

            const line = std.mem.trimStart(u8, rawLine, " \t");
            if (line.len == 0 or line[0] == '#') {
                continue;
            }
            // Split first two whitespace-delimited hex fields: addr and size
            const sp1 = std.mem.indexOfAny(u8, line, " \t") orelse continue;
            const addrStr = stripHexPrefix(line[0..sp1]);
            const after1 = std.mem.trimStart(u8, line[sp1..], " \t");
            const sp2 = std.mem.indexOfAny(u8, after1, " \t") orelse continue;
            const sizeStr = stripHexPrefix(after1[0..sp2]);
            const symName = std.mem.trimStart(u8, after1[sp2..], " \t");
            if (symName.len == 0) {
                continue;
            }
            const addr = std.fmt.parseInt(usize, addrStr, 16) catch continue;
            const sz = std.fmt.parseInt(usize, sizeStr, 16) catch continue;
            try pm.addEntry(addr, sz, symName);
        }
        pm.sortEntries();
        return pm;
    }

    /// Inserts a symbol range into the PerfMap.
    pub fn addEntry(*_, startAddr: usize, size: usize, name: string): !void {
        const owned = try unsafe { _.allocator.dupe(u8, name) };
        errdefer { unsafe { _.allocator.free(owned); } }
        try _.entries.append(_.allocator, PerfMapEntry{
            .startAddr = startAddr,
            .size = size,
            .name = owned,
        });
        _.sorted = false;
    }

    /// Sorts entries by `startAddr` ascending for binary search.
    pub fn sortEntries(*_) {
        if (_.sorted or _.entries.items.len <= 1) {
            _.sorted = true;
            return;
        }
        // Insertion sort / simple sort (fast for typical perf map sizes)
        let i: usize = 1;
        while (i < _.entries.items.len) : (i += 1) {
            const key = _.entries.items[i];
            let j = i;
            while (j > 0 and _.entries.items[j - 1].startAddr > key.startAddr) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = key;
        }
        _.sorted = true;
    }

    /// Resolves an instruction pointer `ip` via binary search over sorted entries.
    pub fn resolve(*_, ip: usize): Symbol? {
        if (!_.sorted) {
            _.sortEntries();
        }
        if (_.entries.items.len == 0) {
            return null;
        }
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = _.entries.items[mid];
            if (ip < entry.startAddr) {
                hi = mid;
            } else if (ip >= entry.endAddr()) {
                lo = mid + 1;
            } else {
                return Symbol.init(entry.name, entry.startAddr, null, null);
            }
        }
        return null;
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }
}

fn stripHexPrefix(s: string): string {
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) {
        return s[2..];
    }
    return s;
}

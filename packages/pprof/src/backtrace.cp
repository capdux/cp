// Stack unwinding abstraction, SymbolTable resolver, and FramePointerUnwinder.
// Mirrors crates.io/pprof src/backtrace/{mod,frame_pointer,framehop_unwinder}.rs.

const std = @import("std");
import { Symbol, RawFrame, UnresolvedFrames, Frames, MAX_DEPTH } from "./frames.cp";
import { AddressValidator } from "./addr_validate.cp";
import { PerfMap } from "./perfmap.cp";

pub enum UnwindMethod {
    FramePointer,
    Dwarf,
    Synthetic,
}

/// Configuration for stack unwinding.
pub struct UnwindConfig {
    pub method: UnwindMethod;
    pub maxDepth: usize;
    pub validateAddresses: bool;

    pub static fn default(): UnwindConfig {
        return UnwindConfig{
            .method = .FramePointer,
            .maxDepth = MAX_DEPTH,
            .validateAddresses = true,
        };
    }
}

/// An in-memory symbol range record for resolving instruction pointers to Symbols.
pub struct SymbolRange {
    pub startAddr: usize;
    pub endAddr: usize;
    pub name: string;
    pub filename: string?;
    pub lineno: u32?;

    pub fn contains(ip: usize): bool {
        return ip >= _.startAddr and ip < _.endAddr;
    }
}

/// Composite symbol resolver supporting static SymbolRanges and optional JIT PerfMap.
pub struct SymbolResolver {
    allocator: std.mem.Allocator;
    ranges: std.ArrayListUnmanaged(SymbolRange);
    pub perfMap: (*PerfMap)?;

    pub static fn init(allocator: std.mem.Allocator): SymbolResolver {
        return SymbolResolver{
            .allocator = allocator,
            .ranges = std.ArrayListUnmanaged(SymbolRange).empty,
            .perfMap = null,
        };
    }

    pub fn deinit(*_) {
        _.ranges.deinit(_.allocator);
    }

    pub fn registerSymbol(*_, startAddr: usize, size: usize, name: string, filename: string?, lineno: u32?): !void {
        try _.ranges.append(_.allocator, SymbolRange{
            .startAddr = startAddr,
            .endAddr = startAddr +| size,
            .name = name,
            .filename = filename,
            .lineno = lineno,
        });
    }

    pub fn attachPerfMap(*_, pm: *PerfMap) {
        _.perfMap = pm;
    }

    /// Resolves a single instruction pointer using registered symbols, then PerfMap fallback.
    pub fn resolveIp(ip: usize): Symbol {
        let i: usize = 0;
        while (i < _.ranges.items.len) : (i += 1) {
            const r = _.ranges.items[i];
            if (r.contains(ip)) {
                return Symbol.init(r.name, r.startAddr, r.lineno, r.filename);
            }
        }
        if (pm := _.perfMap) {
            if (sym := pm.resolve(ip)) {
                return sym;
            }
        }
        return Symbol.unknown(ip);
    }

    /// Resolves an entire UnresolvedFrames capture into a resolved Frames object.
    pub fn resolveFrames(allocator: std.mem.Allocator, uf: UnresolvedFrames): !Frames {
        let out = Frames.init(uf.threadNameStr(), uf.threadId);
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < uf.depth) : (i += 1) {
            const sym = _.resolveIp(uf.frames[i].ip);
            try out.pushSymbol(allocator, sym);
        }
        return out;
    }

    pub fn symbolCount(): usize {
        return _.ranges.items.len;
    }
}

/// Simulated/safe frame-pointer stack unwinder with address validation and cycle guard.
pub struct FramePointerUnwinder {
    pub config: UnwindConfig;

    pub static fn init(config: UnwindConfig): FramePointerUnwinder {
        return FramePointerUnwinder{ .config = config };
    }

    /// Unwinds a slice of raw instruction pointers into UnresolvedFrames, validating each address.
    pub fn captureIps(
        ips: []const usize,
        threadName: string,
        threadId: u64,
        validator: (*AddressValidator)?,
    ): UnresolvedFrames {
        let uf = UnresolvedFrames.init(threadName, threadId);
        const limit = @min(ips.len, @min(_.config.maxDepth, MAX_DEPTH));
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            const ip = ips[i];
            if (_.config.validateAddresses) {
                if (v := validator) {
                    if (!v.validate(ip)) {
                        break;
                    }
                } else if (ip < 0x1000) {
                    break;
                }
            }
            if (!uf.pushIp(ip)) {
                break;
            }
        }
        return uf;
    }
}

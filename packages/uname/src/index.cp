// Source: crates.io/uname@0.1.1 (https://github.com/icorderi/rust-uname, MIT/Apache-2.0) | Upstream LOC: 50 -> CP LOC: 54 (108.0%)
const std = @import("std");
import { uname as sysUname, UnameInfo } from "cap:sys";

/// Owned POSIX `uname(2)` system information mirroring `uname::Info`.
pub struct Info {
    pub sysname: []const u8,
    pub nodename: []const u8,
    pub release: []const u8,
    pub version: []const u8,
    pub machine: []const u8,
    allocator: std.mem.Allocator,

    /// Queries the host OS via `cap:sys` `uname()` and returns owned slices.
    pub static fn new(allocator: std.mem.Allocator): !Info {
        let raw = try sysUname();
        return try Info.fromUnameInfo(allocator, &raw);
    }

    /// Converts a stack-allocated `cap:sys` `UnameInfo` into an owned `Info`.
    pub static fn fromUnameInfo(allocator: std.mem.Allocator, raw: *UnameInfo): !Info {
        const sysname = try unsafe { allocator.dupe(u8, raw.sysnameStr()) };
        errdefer { unsafe { allocator.free(sysname); } }
        const nodename = try unsafe { allocator.dupe(u8, raw.nodenameStr()) };
        errdefer { unsafe { allocator.free(nodename); } }
        const release = try unsafe { allocator.dupe(u8, raw.releaseStr()) };
        errdefer { unsafe { allocator.free(release); } }
        const version = try unsafe { allocator.dupe(u8, raw.versionStr()) };
        errdefer { unsafe { allocator.free(version); } }
        const machine = try unsafe { allocator.dupe(u8, raw.machineStr()) };
        errdefer { unsafe { allocator.free(machine); } }
        return Info {
            sysname: sysname,
            nodename: nodename,
            release: release,
            version: version,
            machine: machine,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.sysname); }
        unsafe { _.allocator.free(_.nodename); }
        unsafe { _.allocator.free(_.release); }
        unsafe { _.allocator.free(_.version); }
        unsafe { _.allocator.free(_.machine); }
    }
}

/// Top-level convenience function matching `uname::uname()`.
pub fn uname(allocator: std.mem.Allocator): !Info {
    return try Info.new(allocator);
}

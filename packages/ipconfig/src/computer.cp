// Computer-wide DNS search list, domain, and round-robin settings mirroring `ipconfig::computer`.

const std = @import("std");
import { IpConfigError } from "./error.cp";
import { E_FILE_NOT_FOUND_HRESULT } from "./bindings.cp";

pub const REG_SEARCH_LIST_KEY: []const u8 = "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\SearchList";
pub const REG_DOMAIN_KEY: []const u8 = "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Domain";
pub const REG_ROUND_ROBIN_KEY: []const u8 = "SYSTEM\\CurrentControlSet\\Services\\DNS\\Parameters\\RoundRobin";

/// Computer-level TCP/IP & DNS configuration snapshot.
pub struct ComputerConfig {
    pub search_list: [][]u8,
    pub domain: ([]u8)?,
    pub round_robin_enabled: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.search_list.len) {
            unsafe { allocator.free(_.search_list[i]); }
            i += 1;
        }
        if (_.search_list.len > 0) unsafe { allocator.free(_.search_list); }
        if (d := _.domain) unsafe { allocator.free(d); }
    }
}

/// Parse a Windows comma-separated `SearchList` registry value into individual suffixes.
pub fn parseWindowsSearchList(allocator: std.mem.Allocator, raw: []const u8): ![][]u8 {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe { allocator.free(out.items[k]); }
            k += 1;
        }
        out.deinit(allocator);
    }

    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return out.toOwnedSlice(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= trimmed.len) {
        if (i == trimmed.len or trimmed[i] == ',') {
            const seg = std.mem.trim(u8, trimmed[start..i], " \t\r\n");
            if (seg.len > 0) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, seg) });
            }
            start = i + 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Parse `/etc/resolv.conf` contents for `search` and `domain` directives (POSIX fallback).
pub fn parseResolvConfComputer(allocator: std.mem.Allocator, resolv_text: []const u8): !ComputerConfig {
    let search_list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < search_list.items.len) {
            unsafe { allocator.free(search_list.items[k]); }
            k += 1;
        }
        search_list.deinit(allocator);
    }
    let domain: ([]u8)? = null;
    errdefer if (d := domain) unsafe { allocator.free(d); }

    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= resolv_text.len) {
        if (i == resolv_text.len or resolv_text[i] == '\n') {
            const line = std.mem.trim(u8, resolv_text[line_start..i], " \t\r");
            if (line.len > 0 and line[0] != '#' and line[0] != ';') {
                if (std.mem.startsWith(u8, line, "search ") or std.mem.startsWith(u8, line, "search\t")) {
                    const rest = std.mem.trim(u8, line[6..], " \t");
                    let tok_start: usize = 0;
                    let p: usize = 0;
                    while (p <= rest.len) {
                        if (p == rest.len or rest[p] == ' ' or rest[p] == '\t') {
                            if (p > tok_start) {
                                try search_list.append(allocator, try unsafe { allocator.dupe(u8, rest[tok_start..p]) });
                            }
                            tok_start = p + 1;
                        }
                        p += 1;
                    }
                } else if (std.mem.startsWith(u8, line, "domain ") or std.mem.startsWith(u8, line, "domain\t")) {
                    const rest = std.mem.trim(u8, line[6..], " \t");
                    if (rest.len > 0) {
                        if (old := domain) unsafe { allocator.free(old); }
                        domain = try unsafe { allocator.dupe(u8, rest) };
                    }
                }
            }
            line_start = i + 1;
        }
        i += 1;
    }

    return .{
        .search_list = try search_list.toOwnedSlice(allocator),
        .domain = domain,
        .round_robin_enabled = true,
    };
}

/// Evaluate Windows DNS `RoundRobin` registry DWORD value (`null` => default `true` per MSDN).
pub fn isRoundRobinFromRegistry(reg_value: u32?): bool {
    if (v := reg_value) return v != 0;
    return true;
}

/// Normalize Windows `Domain` registry string (`""` -> `null`).
pub fn normalizeDomainString(allocator: std.mem.Allocator, raw: []const u8): !(([]u8)?) {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (t.len == 0) return null;
    return try unsafe { allocator.dupe(u8, t) };
}

/// Check whether an HRESULT equals `E_FILE_NOT_FOUND` (`0x80070002`).
pub fn isFileNotFoundHResult(hr: i32): bool {
    return hr == E_FILE_NOT_FOUND_HRESULT;
}

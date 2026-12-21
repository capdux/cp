// packages/local-ip-address/src/procfs.cp — Linux /proc/net/* parsers reusing cap:fs

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readFileSync, exists } from "cap:fs";
import { Ipv4Addr, Ipv6Addr, IpAddr, NetIfa, NetIfaList, LocalIpError } from "./ip.cp";

/// Parsed row from `/proc/net/route`.
pub struct RouteEntry {
    pub iface: []u8,
    pub destination: Ipv4Addr,
    pub gateway: Ipv4Addr,
    pub flags: u32,
    pub metric: u32,
    pub mask: Ipv4Addr,

    pub fn isDefaultRoute(): bool {
        return _.destination.isUnspecified() && _.mask.isUnspecified();
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.iface); }
    }
}

/// Owned list of `RouteEntry` rows.
pub struct RouteTable {
    pub items: []RouteEntry,

    pub fn deinit(alloc: std.mem.Allocator) {
        for (r of _.items) {
            unsafe { alloc.free(r.iface); }
        }
        unsafe { alloc.free(_.items); }
    }
}

fn nextToken(line: []const u8, pos: *usize): ([]const u8)? {
    let i = pos.*;
    while (i < line.len && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) {
        i += 1;
    }
    if (i >= line.len) {
        pos.* = i;
        return null;
    }
    let start = i;
    while (i < line.len && line[i] != ' ' && line[i] != '\t' && line[i] != '\r') {
        i += 1;
    }
    pos.* = i;
    return line[start..i];
}

/// Parse `/proc/net/if_inet6` content into IPv6 `NetIfa` records.
/// Format per line: `<32-hex-addr> <if_index-hex> <prefix_len-hex> <scope-hex> <flags-hex> <ifname>`.
pub fn parseProcNetIfInet6(alloc: std.mem.Allocator, content: []const u8): LocalIpError!NetIfaList {
    let out = std.ArrayList(NetIfa).empty;
    errdefer {
        for (item of out.items) { unsafe { alloc.free(item.name); } }
        out.deinit(alloc);
    }

    let line_start: usize = 0;
    for (i of 0..(content.len + 1)) {
        if (i == content.len || content[i] == '\n') {
            let line = content[line_start..i];
            line_start = i + 1;
            if (line.len == 0) continue;

            let pos: usize = 0;
            let hex_addr = nextToken(line, &pos) orelse continue;
            let idx_tok = nextToken(line, &pos) orelse continue;
            let pfx_tok = nextToken(line, &pos) orelse continue;
            let scope_tok = nextToken(line, &pos) orelse continue;
            * = nextToken(line, &pos) orelse continue; // flags
            let ifname = nextToken(line, &pos) orelse continue;

            let v6 = Ipv6Addr.parseHex32(hex_addr) orelse continue;
            let if_index = std.fmt.parseInt(u32, idx_tok, 16) catch 0;
            let prefix_len = std.fmt.parseInt(u8, pfx_tok, 16) catch 0;
            let scope = std.fmt.parseInt(u8, scope_tok, 16) catch 0;
            let name_copy = unsafe { alloc.dupe(u8, ifname) } catch return error.OutOfMemory;

            out.append(alloc, NetIfa {
                name: name_copy,
                addr: IpAddr { .V6 = v6 },
                broadcast: null,
                prefix_len: prefix_len,
                scope: scope,
                if_index: if_index,
                is_loopback: v6.isLoopback() || std.mem.eql(u8, ifname, "lo"),
            }) catch return error.OutOfMemory;
        }
    }

    let owned = out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return NetIfaList { items: owned };
}

/// Parse `/proc/net/route` content into a `RouteTable`.
pub fn parseProcNetRoute(alloc: std.mem.Allocator, content: []const u8): LocalIpError!RouteTable {
    let out = std.ArrayList(RouteEntry).empty;
    errdefer {
        for (r of out.items) { unsafe { alloc.free(r.iface); } }
        out.deinit(alloc);
    }

    let line_start: usize = 0;
    let line_num: usize = 0;
    for (i of 0..(content.len + 1)) {
        if (i == content.len || content[i] == '\n') {
            let line = content[line_start..i];
            line_start = i + 1;
            let cur_line = line_num;
            line_num += 1;
            if (cur_line == 0 || line.len == 0) continue; // skip header

            let pos: usize = 0;
            let iface = nextToken(line, &pos) orelse continue;
            let dst_tok = nextToken(line, &pos) orelse continue;
            let gw_tok = nextToken(line, &pos) orelse continue;
            let flags_tok = nextToken(line, &pos) orelse continue;
            * = nextToken(line, &pos) orelse continue; // refcnt
            * = nextToken(line, &pos) orelse continue; // use
            let metric_tok = nextToken(line, &pos) orelse continue;
            let mask_tok = nextToken(line, &pos) orelse continue;

            let dst_le = std.fmt.parseInt(u32, dst_tok, 16) catch continue;
            let gw_le = std.fmt.parseInt(u32, gw_tok, 16) catch continue;
            let flags = std.fmt.parseInt(u32, flags_tok, 16) catch 0;
            let metric = std.fmt.parseInt(u32, metric_tok, 10) catch 0;
            let mask_le = std.fmt.parseInt(u32, mask_tok, 16) catch continue;
            let iface_copy = unsafe { alloc.dupe(u8, iface) } catch return error.OutOfMemory;

            out.append(alloc, RouteEntry {
                iface: iface_copy,
                destination: Ipv4Addr.fromLeU32(dst_le),
                gateway: Ipv4Addr.fromLeU32(gw_le),
                flags: flags,
                metric: metric,
                mask: Ipv4Addr.fromLeU32(mask_le),
            }) catch return error.OutOfMemory;
        }
    }

    let owned = out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return RouteTable { items: owned };
}

fn readProcFile(alloc: std.mem.Allocator, path: [*:0]const u8): LocalIpError![]u8 {
    const fd = std.c.open(path, .{}, @as(std.c.mode_t, 0));
    if (fd < 0) return error.StrategyError;
    defer { * = std.c.close(fd); }
    let out = OwnedBytes.init(alloc);
    let buf: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n <= 0) break;
        out.appendSlice(buf[0..@as(usize, @intCast(n))]) catch return error.OutOfMemory;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Read `/proc/net/if_inet6` and parse all IPv6 interfaces.
pub fn procfsReadIpv6Interfaces(alloc: std.mem.Allocator): LocalIpError!NetIfaList {
    let content = try readProcFile(alloc, "/proc/net/if_inet6");
    defer { unsafe { alloc.free(content); } }
    return parseProcNetIfInet6(alloc, content);
}

/// Read `/proc/net/route` and return the default route interface name (if present).
pub fn procfsDefaultRouteIface(alloc: std.mem.Allocator): LocalIpError!([]u8)? {
    let content = readProcFile(alloc, "/proc/net/route") catch return null;
    defer { unsafe { alloc.free(content); } }
    let table = try parseProcNetRoute(alloc, content);
    defer table.deinit(alloc);

    let best_idx: usize? = null;
    let best_metric: u32 = 0xFFFFFFFF;
    for (i of 0..table.items.len) {
        let r = table.items[i];
        if (r.isDefaultRoute() && r.metric <= best_metric) {
            best_metric = r.metric;
            best_idx = i;
        }
    }
    if (idx := best_idx) {
        return unsafe { alloc.dupe(u8, table.items[idx].iface) } catch return error.OutOfMemory;
    }
    return null;
}

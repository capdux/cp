// Ryuk resource reaper protocol codec and session cleanup coordinator (src/watchdog.rs).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerPort } from "./ports.cp";
import { ContainerRequest } from "./image.cp";
import { DockerClient, TC_LABEL_SESSION_ID, TC_LABEL_MANAGED } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const RYUK_IMAGE_NAME: []const u8 = "testcontainers/ryuk";
pub const RYUK_IMAGE_TAG: []const u8 = "0.11.0";
pub const RYUK_PORT: u16 = 8080;

/// Single filter key-value pair sent to the Ryuk reaper daemon over TCP 8080
/// (e.g. `label=org.testcontainers.sessionId=<uuid>`).
pub struct RyukFilter {
    key: []u8 = [],
    value: []u8 = [],

    pub static fn label(alloc: std.mem.Allocator, label_key: []const u8, label_val: []const u8): RyukFilter! {
        const k = dupeBytes(alloc, "label")?;
        errdefer freeBytes(alloc, k);
        return RyukFilter{
            key: k,
            value: std.fmt.allocPrint(alloc, "{s}={s}", .{ label_key, label_val })?,
        };
    }

    pub static fn containerId(alloc: std.mem.Allocator, cid: []const u8): RyukFilter! {
        const k = dupeBytes(alloc, "id")?;
        errdefer freeBytes(alloc, k);
        return RyukFilter{ key: k, value: dupeBytes(alloc, cid)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { freeBytes(alloc, _.key); _.key = []; }
        if (_.value.len > 0) { freeBytes(alloc, _.value); _.value = []; }
    }

    pub fn formatEncoded(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        appendPercentEncoded(&buf, _.key)?;
        buf.appendByte('=')?;
        appendPercentEncoded(&buf, _.value)?;
        return buf.toOwnedSlice();
    }
}

/// Wire protocol codec for the Ryuk TCP line protocol (`key=val&key2=val2\n` -> `ACK\n`).
pub struct RyukProtocolCodec {
    pub static fn encodeFilters(alloc: std.mem.Allocator, filters: []const RyukFilter): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        for (i of 0..filters.len) {
            if (i > 0) buf.appendByte('&')?;
            const part = filters[i].formatEncoded(alloc)?;
            defer freeBytes(alloc, part);
            buf.appendSlice(part)?;
        }
        buf.appendByte('\n')?;
        return buf.toOwnedSlice();
    }

    /// Check whether a response line received from Ryuk is a valid `ACK`.
    pub static fn isAckResponse(line: []const u8): bool {
        const trimmed = std.mem.trim(u8, line, " \t\r\n");
        return strEq(trimmed, "ACK");
    }

    /// Build a `ContainerRequest` for launching the Ryuk reaper container.
    pub static fn buildRyukContainerRequest(alloc: std.mem.Allocator, privileged: bool): ContainerRequest! {
        let req = ContainerRequest.init(alloc, RYUK_IMAGE_NAME, RYUK_IMAGE_TAG)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(RYUK_PORT))?;
        * = req.withPrivileged(privileged);
        req.addLabel(alloc, TC_LABEL_MANAGED, "true")?;
        return req;
    }
}

/// Summary report emitted when a Ryuk/Watchdog cleanup pass completes.
pub struct CleanupReport {
    containers_stopped: usize = 0,
    containers_removed: usize = 0,
    networks_removed: usize = 0,
    filters_acknowledged: usize = 0,
}

/// In-memory / protocol-level Ryuk reaper session tracking registered cleanup filters.
pub struct RyukSession {
    session_id: []u8 = [],
    filters: ManagedVec<RyukFilter> = ManagedVec<RyukFilter>.init(std.heap.page_allocator),
    acked_count: usize = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, session_id: []const u8): RyukSession! {
        let sess = RyukSession{
            session_id: dupeBytes(alloc, session_id)?,
            filters: ManagedVec<RyukFilter>.init(alloc),
        };
        errdefer sess.deinit(alloc);
        sess.filters.push(RyukFilter.label(alloc, TC_LABEL_SESSION_ID, session_id)?)?;
        return sess;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.session_id.len > 0) { freeBytes(alloc, _.session_id); _.session_id = []; }
        for (*f of _.filters.items) f.deinit(alloc);
        _.filters.deinit();
    }

    pub fn addFilter(*_, alloc: std.mem.Allocator, filter: RyukFilter): !void {
        if (_.filters.buf.len == 0) _.filters.alloc = alloc;
        _.filters.push(filter)?;
    }

    pub fn encodeRegistrationLine(alloc: std.mem.Allocator): ([]u8)! {
        return RyukProtocolCodec.encodeFilters(alloc, _.filters.items);
    }

    pub fn recordAck(*_, response_line: []const u8): bool {
        if (RyukProtocolCodec.isAckResponse(response_line)) {
            _.acked_count += 1;
            return true;
        }
        return false;
    }

    /// Execute local cleanup against `client` for all containers matching this session's filters.
    pub fn reapLocal(*_, alloc: std.mem.Allocator, client: *DockerClient): CleanupReport! {
        let report = CleanupReport{ filters_acknowledged: _.acked_count };
        let ids = ManagedVec<[]u8>.init(alloc);
        defer {
            for (cid of ids.items) freeBytes(alloc, cid);
            ids.deinit();
        }

        for (c of client.containers.items) {
            if (sid := c.getLabel(TC_LABEL_SESSION_ID)) {
                if (strEq(sid, _.session_id)) {
                    ids.push(dupeBytes(alloc, c.id)?)?;
                }
            }
        }
        for (cid of ids.items) {
            client.stopContainer(cid) catch {};
            report.containers_stopped += 1;
            client.removeContainer(alloc, cid) catch {};
            report.containers_removed += 1;
        }
        _.active = false;
        return report;
    }
}

fn appendPercentEncoded(buf: *OwnedBytes, s: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (c of s) {
        const unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~' || c == '=';
        if (unreserved) {
            buf.appendByte(c)?;
        } else {
            buf.appendByte('%')?;
            const hi: usize = @intCast((c >> 4) & 0xF);
            const lo: usize = @intCast(c & 0xF);
            buf.appendByte(hex[hi])?;
            buf.appendByte(hex[lo])?;
        }
    }
}

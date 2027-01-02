// Docker `ps`-style container table formatter and runtime state snapshot exporter.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { DockerClient, ContainerRecord } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Compact row representing one container in a `docker ps` table output.
pub struct PsTableRow {
    short_id: []u8 = [],
    image: []u8 = [],
    status: []u8 = [],
    name: []u8 = [],
    bridge_ip: []u8 = [],
    port_count: usize = 0,

    pub static fn fromRecord(alloc: std.mem.Allocator, rec: *const ContainerRecord): PsTableRow! {
        const sid_len = if (rec.id.len > 12) 12 else rec.id.len;
        const sid = dupeBytes(alloc, rec.id[0..sid_len])?;
        errdefer freeBytes(alloc, sid);
        const img = dupeBytes(alloc, rec.image_ref)?;
        errdefer freeBytes(alloc, img);
        const st = dupeBytes(alloc, rec.status.asStr())?;
        errdefer freeBytes(alloc, st);
        const nm = dupeBytes(alloc, rec.name)?;
        errdefer freeBytes(alloc, nm);
        return PsTableRow{
            short_id: sid,
            image: img,
            status: st,
            name: nm,
            bridge_ip: dupeBytes(alloc, rec.bridge_ip)?,
            port_count: rec.ports.len(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.short_id);
        freeBytes(alloc, _.image);
        freeBytes(alloc, _.status);
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.bridge_ip);
    }
}

/// Snapshot table of all containers currently registered in a `DockerClient`.
pub struct ContainerPsTable {
    rows: ManagedVec<PsTableRow> = ManagedVec<PsTableRow>.init(std.heap.page_allocator),

    pub static fn capture(alloc: std.mem.Allocator, client: *const DockerClient): ContainerPsTable! {
        let tbl = ContainerPsTable{ rows: ManagedVec<PsTableRow>.init(alloc) };
        errdefer tbl.deinit(alloc);
        for (i of 0..client.containers.items.len) {
            tbl.rows.push(PsTableRow.fromRecord(alloc, &client.containers.items[i])?)?;
        }
        return tbl;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rows.items) r.deinit(alloc);
        _.rows.deinit();
    }

    pub fn rowCount(): usize { return _.rows.items.len; }

    /// Render a human-readable `docker ps`-style ASCII table for debugging.
    pub fn formatTable(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendSlice("CONTAINER ID\tIMAGE\tSTATUS\tIP\tPORTS\tNAMES\n")?;
        for (r of _.rows.items) {
            const line = std.fmt.allocPrint(
                alloc,
                "{s}\t{s}\t{s}\t{s}\t{d}\t{s}\n",
                .{ r.short_id, r.image, r.status, r.bridge_ip, r.port_count, r.name },
            )?;
            defer freeBytes(alloc, line);
            buf.appendSlice(line)?;
        }
        return buf.toOwnedSlice();
    }
}

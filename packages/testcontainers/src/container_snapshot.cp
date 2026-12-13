// Docker `ps`-style container table formatter and runtime state snapshot exporter.

const std = @import("std");
import { DockerClient, ContainerRecord } from "./client.cp";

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
        const sid = alloc.dupe(u8, rec.id[0..sid_len])?;
        errdefer alloc.free(sid);
        const img = alloc.dupe(u8, rec.image_ref)?;
        errdefer alloc.free(img);
        const st = alloc.dupe(u8, rec.status.asStr())?;
        errdefer alloc.free(st);
        const nm = alloc.dupe(u8, rec.name)?;
        errdefer alloc.free(nm);
        return PsTableRow{
            short_id: sid,
            image: img,
            status: st,
            name: nm,
            bridge_ip: alloc.dupe(u8, rec.bridge_ip)?,
            port_count: rec.ports.len(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.short_id.len > 0) alloc.free(_.short_id);
        if (_.image.len > 0) alloc.free(_.image);
        if (_.status.len > 0) alloc.free(_.status);
        if (_.name.len > 0) alloc.free(_.name);
        if (_.bridge_ip.len > 0) alloc.free(_.bridge_ip);
    }
}

/// Snapshot table of all containers currently registered in a `DockerClient`.
pub struct ContainerPsTable {
    rows: std.ArrayList(PsTableRow) = std.ArrayList(PsTableRow).empty,

    pub static fn capture(alloc: std.mem.Allocator, client: *const DockerClient): ContainerPsTable! {
        let tbl = ContainerPsTable{};
        errdefer tbl.deinit(alloc);
        for (i of 0..client.containers.items.len) {
            tbl.rows.append(alloc, PsTableRow.fromRecord(alloc, &client.containers.items[i])?)?;
        }
        return tbl;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rows.items) r.deinit(alloc);
        _.rows.deinit(alloc);
    }

    pub fn rowCount(): usize { return _.rows.items.len; }

    /// Render a human-readable `docker ps`-style ASCII table for debugging.
    pub fn formatTable(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        buf.appendSlice(alloc, "CONTAINER ID\tIMAGE\tSTATUS\tIP\tPORTS\tNAMES\n")?;
        for (r of _.rows.items) {
            const line = std.fmt.allocPrint(
                alloc,
                "{s}\t{s}\t{s}\t{s}\t{d}\t{s}\n",
                .{ r.short_id, r.image, r.status, r.bridge_ip, r.port_count, r.name },
            )?;
            defer alloc.free(line);
            buf.appendSlice(alloc, line)?;
        }
        return buf.toOwnedSlice(alloc);
    }
}

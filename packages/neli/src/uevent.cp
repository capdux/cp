// Linux NETLINK_KOBJECT_UEVENT hotplug event parser, serializer, and subsystem filter.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { Buffer, NeliErr } from "./types.cp";

/// Standard Linux kobject uevent actions.
pub const UeventAction = enum(u8) {
    add,
    remove,
    change,
    move,
    online,
    offline,
    bind,
    unbind,
    unknown,

    pub static fn parse(s: []const u8): UeventAction {
        if (std.mem.eql(u8, s, "add")) return .add;
        if (std.mem.eql(u8, s, "remove")) return .remove;
        if (std.mem.eql(u8, s, "change")) return .change;
        if (std.mem.eql(u8, s, "move")) return .move;
        if (std.mem.eql(u8, s, "online")) return .online;
        if (std.mem.eql(u8, s, "offline")) return .offline;
        if (std.mem.eql(u8, s, "bind")) return .bind;
        if (std.mem.eql(u8, s, "unbind")) return .unbind;
        return .unknown;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .add => "add",
            .remove => "remove",
            .change => "change",
            .move => "move",
            .online => "online",
            .offline => "offline",
            .bind => "bind",
            .unbind => "unbind",
            .unknown => "unknown",
        };
    }
};

/// Key-value property inside a kobject uevent payload.
pub struct UeventProp {
    key: []u8;
    value: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Parsed Linux `NETLINK_KOBJECT_UEVENT` datagram (`"<action>@<devpath>\0KEY=VAL\0..."`).
pub struct KobjectUevent {
    allocator: std.mem.Allocator;
    header: []u8;
    action: UeventAction;
    devpath: []u8;
    subsystem: []u8;
    seqnum: u64;
    props: std.ArrayListUnmanaged(UeventProp);

    pub static fn init(allocator: std.mem.Allocator, action: UeventAction, devpath: []const u8, subsystem: []const u8, seqnum: u64): KobjectUevent! {
        const hdr = try std.fmt.allocPrint(allocator, "{s}@{s}", .{ action.asStr(), devpath });
        errdefer { unsafe { allocator.free(hdr); } }
        const dp = try unsafe { allocator.dupe(u8, devpath) };
        errdefer { unsafe { allocator.free(dp); } }
        const sub = try unsafe { allocator.dupe(u8, subsystem) };
        errdefer { unsafe { allocator.free(sub); } }

        return .{
            .allocator = allocator,
            .header = hdr,
            .action = action,
            .devpath = dp,
            .subsystem = sub,
            .seqnum = seqnum,
            .props = .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.header); }
        unsafe { _.allocator.free(_.devpath); }
        unsafe { _.allocator.free(_.subsystem); }
        let i: usize = 0;
        while (i < _.props.items.len) {
            _.props.items[i].deinit(_.allocator);
            i += 1;
        }
        _.props.deinit(_.allocator);
    }

    pub fn setProp(*_, key: []const u8, value: []const u8): void! {
        const k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.props.append(_.allocator, .{ .key = k, .value = v });
    }

    pub fn getProp(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.props.items.len) {
            if (std.mem.eql(u8, _.props.items[i].key, key)) {
                return _.props.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Serialize this uevent into NUL-delimited Linux kobject uevent wire format.
    pub fn serialize(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();

        try buf.appendCString(_.header);

        const act_line = try std.fmt.allocPrint(allocator, "ACTION={s}", .{_.action.asStr()});
        defer { unsafe { allocator.free(act_line); } }
        try buf.appendCString(act_line);

        const dp_line = try std.fmt.allocPrint(allocator, "DEVPATH={s}", .{_.devpath});
        defer { unsafe { allocator.free(dp_line); } }
        try buf.appendCString(dp_line);

        const sub_line = try std.fmt.allocPrint(allocator, "SUBSYSTEM={s}", .{_.subsystem});
        defer { unsafe { allocator.free(sub_line); } }
        try buf.appendCString(sub_line);

        const seq_line = try std.fmt.allocPrint(allocator, "SEQNUM={d}", .{_.seqnum});
        defer { unsafe { allocator.free(seq_line); } }
        try buf.appendCString(seq_line);

        let i: usize = 0;
        while (i < _.props.items.len) {
            const p = _.props.items[i];
            const kv = try std.fmt.allocPrint(allocator, "{s}={s}", .{ p.key, p.value });
            defer { unsafe { allocator.free(kv); } }
            try buf.appendCString(kv);
            i += 1;
        }
        return buf;
    }

    /// Parse a raw NUL-delimited `NETLINK_KOBJECT_UEVENT` datagram.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): KobjectUevent! {
        if (raw.len == 0) return NeliErr.UnexpectedEof;

        const first_nul = std.mem.indexOfScalar(u8, raw, 0) orelse raw.len;
        const header_slice = raw[0..first_nul];
        const at_idx = std.mem.indexOfScalar(u8, header_slice, '@') orelse return NeliErr.InvalidHeader;

        let action = UeventAction.parse(header_slice[0..at_idx]);
        let devpath_slice = header_slice[at_idx + 1..];
        let subsystem_slice: []const u8 = "";
        let seqnum: u64 = 0;

        let props = ManagedVec<UeventProp>.init(allocator);
        errdefer {
            let k: usize = 0;
            while (k < props.items.len) {
                props.items[k].deinit(allocator);
                k += 1;
            }
            props.deinit();
        }

        let pos: usize = if (first_nul < raw.len) first_nul + 1 else raw.len;
        while (pos < raw.len) {
            const next_nul = std.mem.indexOfScalarPos(u8, raw, pos, 0) orelse raw.len;
            const entry = raw[pos..next_nul];
            if (eq := std.mem.indexOfScalar(u8, entry, '=')) {
                const k = entry[0..eq];
                const v = entry[eq + 1..];
                if (std.mem.eql(u8, k, "ACTION")) {
                    action = UeventAction.parse(v);
                } else if (std.mem.eql(u8, k, "DEVPATH")) {
                    devpath_slice = v;
                } else if (std.mem.eql(u8, k, "SUBSYSTEM")) {
                    subsystem_slice = v;
                } else if (std.mem.eql(u8, k, "SEQNUM")) {
                    seqnum = std.fmt.parseInt(u64, v, 10) catch 0;
                } else {
                    try props.push(.{
                        .key = try unsafe { allocator.dupe(u8, k) },
                        .value = try unsafe { allocator.dupe(u8, v) },
                    });
                }
            }
            pos = if (next_nul < raw.len) next_nul + 1 else raw.len;
        }

        const hdr_dup = try unsafe { allocator.dupe(u8, header_slice) };
        errdefer { unsafe { allocator.free(hdr_dup); } }
        const dp_dup = try unsafe { allocator.dupe(u8, devpath_slice) };
        errdefer { unsafe { allocator.free(dp_dup); } }
        const sub_dup = try unsafe { allocator.dupe(u8, subsystem_slice) };
        errdefer { unsafe { allocator.free(sub_dup); } }

        return .{
            .allocator = allocator,
            .header = hdr_dup,
            .action = action,
            .devpath = dp_dup,
            .subsystem = sub_dup,
            .seqnum = seqnum,
            .props = props,
        };
    }
}

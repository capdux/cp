// Pure CP port of jsPDF 4.2.1 document outline (PDF bookmarks tree).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { JsPdfError } from "./types.cp";
import { pdfEscape } from "./utils.cp";

/// A single bookmark node in the PDF document outline tree.
pub struct OutlineItem {
    title: []u8,
    page_number: usize,
    parent: usize? = null,
    children: ManagedVec<usize>? = null,
    object_number: u32 = 0,
    /// Optional vertical offset in points on destination page (null = top of page).
    top_pt: f64? = null,
    /// Whether child bookmarks are collapsed by default.
    closed: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.title.len > 0) unsafe { alloc.free(_.title); }
        if (_.children != null) {
            _.children.?.deinit();
            _.children = null;
        }
    }
}

/// PDF Document Outline (Bookmarks) tree matching jsPDF `doc.outline`.
pub struct Outline {
    items: ManagedVec<OutlineItem>? = null,
    root_children: ManagedVec<usize>? = null,
    root_object_number: u32 = 0,

    pub static fn init(): Outline {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.items != null) {
            let i: usize = 0;
            while (i < _.items.?.items.len) {
                _.items.?.items[i].deinit(alloc);
                i += 1;
            }
            _.items.?.deinit();
            _.items = null;
        }
        if (_.root_children != null) {
            _.root_children.?.deinit();
            _.root_children = null;
        }
    }

    /// Add a bookmark node. Pass `parent = null` for a top-level bookmark, or an existing node index for a child.
    pub fn add(*_, alloc: std.mem.Allocator, parent: usize?, title: []const u8, page_number: usize): !usize {
        const cur_len: usize = if (_.items != null) _.items.?.items.len else 0;
        if (p := parent) {
            if (p >= cur_len) return JsPdfError.InvalidArgument;
        }
        const title_copy = try unsafe { alloc.dupe(u8, title) };
        errdefer { unsafe { alloc.free(title_copy); } }

        if (_.items == null) {
            _.items = ManagedVec<OutlineItem>.init(alloc);
        }
        const idx = _.items.?.items.len;
        try _.items.?.push(.{
            .title = title_copy,
            .page_number = page_number,
            .parent = parent,
        });

        if (p := parent) {
            if (_.items.?.items[p].children == null) {
                _.items.?.items[p].children = ManagedVec<usize>.init(alloc);
            }
            try _.items.?.items[p].children.?.push(idx);
        } else {
            if (_.root_children == null) {
                _.root_children = ManagedVec<usize>.init(alloc);
            }
            try _.root_children.?.push(idx);
        }
        return idx;
    }

    pub fn isEmpty(): bool {
        if (_.items == null) return true;
        return _.items.?.items.len == 0;
    }

    pub fn count(): usize {
        if (_.items == null) return 0;
        return _.items.?.items.len;
    }

    /// Recursively count total visible descendants of a node.
    pub fn countDescendants(idx: usize): usize {
        if (_.items == null) return 0;
        const node = &_.items.?.items[idx];
        if (node.children == null) return 0;
        let total: usize = node.children.?.items.len;
        for (child_idx of node.children.?.items) {
            if (!_.items.?.items[child_idx].closed) {
                total += _.countDescendants(child_idx);
            }
        }
        return total;
    }

    /// Assign sequential PDF object numbers to the root `/Outlines` dict and every outline item.
    /// Returns the next free object number.
    pub fn assignObjectNumbers(*_, start_obj_num: u32): u32 {
        if (_.isEmpty()) return start_obj_num;
        let next = start_obj_num;
        _.root_object_number = next;
        next += 1;
        let i: usize = 0;
        while (i < _.items.?.items.len) {
            _.items.?.items[i].object_number = next;
            next += 1;
            i += 1;
        }
        return next;
    }

    /// Serialize the root `/Outlines` dictionary.
    pub fn serializeRootDict(alloc: std.mem.Allocator): ![]u8 {
        if (_.root_children == null or _.root_children.?.items.len == 0) {
            return unsafe { alloc.dupe(u8, "<< /Type /Outlines /Count 0 >>") };
        }
        const rc = _.root_children.?.items;
        const first_obj = _.items.?.items[rc[0]].object_number;
        const last_obj = _.items.?.items[rc[rc.len - 1]].object_number;
        return std.fmt.allocPrint(
            alloc,
            "<< /Type /Outlines /First {d} 0 R /Last {d} 0 R /Count {d} >>",
            .{ first_obj, last_obj, _.items.?.items.len },
        );
    }

    /// Serialize a single outline item dictionary at `idx`.
    pub fn serializeItemDict(
        alloc: std.mem.Allocator,
        idx: usize,
        page_object_numbers: []const u32,
        page_heights_pt: []const f64,
    ): ![]u8 {
        const node = &_.items.?.items[idx];
        let out = OwnedBytes.init(alloc);

        const esc_title = try pdfEscape(alloc, node.title);
        defer { unsafe { alloc.free(esc_title); } }

        const parent_obj: u32 = if (p := node.parent) _.items.?.items[p].object_number else _.root_object_number;
        const siblings: []const usize = if (p := node.parent) (if (_.items.?.items[p].children != null) _.items.?.items[p].children.?.items else &.{}) else (if (_.root_children != null) _.root_children.?.items else &.{});

        let pos_in_siblings: usize = 0;
        let s_i: usize = 0;
        while (s_i < siblings.len) {
            if (siblings[s_i] == idx) {
                pos_in_siblings = s_i;
                break;
            }
            s_i += 1;
        }

        try out.appendSlice("<< /Title (");
        try out.appendSlice(esc_title);
        try out.appendSlice(") /Parent ");
        const ps = try std.fmt.allocPrint(alloc, "{d} 0 R", .{parent_obj});
        defer { unsafe { alloc.free(ps); } }
        try out.appendSlice(ps);

        if (pos_in_siblings > 0) {
            const prev_obj = _.items.?.items[siblings[pos_in_siblings - 1]].object_number;
            const prev_s = try std.fmt.allocPrint(alloc, " /Prev {d} 0 R", .{prev_obj});
            defer { unsafe { alloc.free(prev_s); } }
            try out.appendSlice(prev_s);
        }
        if (pos_in_siblings + 1 < siblings.len) {
            const next_obj = _.items.?.items[siblings[pos_in_siblings + 1]].object_number;
            const next_s = try std.fmt.allocPrint(alloc, " /Next {d} 0 R", .{next_obj});
            defer { unsafe { alloc.free(next_s); } }
            try out.appendSlice(next_s);
        }

        if (node.children != null and node.children.?.items.len > 0) {
            const ch = node.children.?.items;
            const first_child = _.items.?.items[ch[0]].object_number;
            const last_child = _.items.?.items[ch[ch.len - 1]].object_number;
            const desc_count: i64 = @intCast(_.countDescendants(idx));
            const signed_count: i64 = if (node.closed) -desc_count else desc_count;
            const cs = try std.fmt.allocPrint(
                alloc,
                " /First {d} 0 R /Last {d} 0 R /Count {d}",
                .{ first_child, last_child, signed_count },
            );
            defer { unsafe { alloc.free(cs); } }
            try out.appendSlice(cs);
        }

        if (node.page_number >= 1 and node.page_number <= page_object_numbers.len) {
            const p_idx = node.page_number - 1;
            const p_obj = page_object_numbers[p_idx];
            const top = node.top_pt orelse (if (p_idx < page_heights_pt.len) page_heights_pt[p_idx] else 841.89);
            const ds = try std.fmt.allocPrint(alloc, " /Dest [{d} 0 R /XYZ 0 {d:.2} 0]", .{ p_obj, top });
            defer { unsafe { alloc.free(ds); } }
            try out.appendSlice(ds);
        }

        try out.appendSlice(" >>");
        return out.toOwnedSlice();
    }
}

// packages/inferno/src/flamegraph/attrs.cp
// Custom per-function SVG frame attributes (`--nameattr`),
// mirroring `inferno::flamegraph::attrs`.

const std = @import("std");
import { isSpace } from "cap:ascii";
import {
    LineReader,
    trimAscii,
    trimAsciiStart,
    stripPrefix,
    splitOnceByte,
    readFileBytes,
} from "../collapse/common.cp";

pub struct AttrPair {
    pub name: []u8,
    pub value: []u8,
}

/// Attributes to set on the SVG elements (`<g>` / `<a>` / `<title>`) of a frame.
pub struct FrameAttrs {
    pub alloc: std.mem.Allocator,
    pub title: ([]u8)?,
    pub attrs: std.ArrayListUnmanaged(AttrPair),

    pub static fn init(alloc: std.mem.Allocator): FrameAttrs {
        return FrameAttrs {
            alloc: alloc,
            title: null,
            attrs: .empty,
        };
    }

    pub fn deinit(*_) {
        if (t := _.title) {
            unsafe { _.alloc.free(t); }
        }
        for (pair of _.attrs.items) {
            unsafe { _.alloc.free(pair.name); }
            unsafe { _.alloc.free(pair.value); }
        }
        _.attrs.deinit(_.alloc);
    }

    pub fn getAttr(name: []const u8): ([]const u8)? {
        for (pair of _.attrs.items) {
            if (std.mem.eql(u8, pair.name, name)) {
                return pair.value;
            }
        }
        return null;
    }

    pub fn containsAttr(name: []const u8): bool {
        return _.getAttr(name) != null;
    }

    pub fn setTitle(*_, val: []const u8)! {
        if (old := _.title) {
            unsafe { _.alloc.free(old); }
        }
        _.title = try unsafe { _.alloc.dupe(u8, val) };
    }

    pub fn addAttr(*_, name: []const u8, value: []const u8)! {
        for (*pair of _.attrs.items) {
            if (std.mem.eql(u8, pair.name, name)) {
                const new_val = try unsafe { _.alloc.dupe(u8, value) };
                unsafe { _.alloc.free(pair.value); }
                pair.value = new_val;
                return;
            }
        }
        const owned_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(owned_name); } }
        const owned_val = try unsafe { _.alloc.dupe(u8, value) };
        try _.attrs.append(_.alloc, AttrPair {
            name: owned_name,
            value: owned_val,
        });
    }

    pub fn parseExtraAttrs(*_, s_in: []const u8)! {
        let s = s_in;
        while (true) {
            const eq_split = splitOnceByte(s, '=') ?? break;
            const name_part = trimAscii(eq_split.left);
            if (name_part.len == 0) break;

            // Take the last whitespace-separated token before '=' as the attribute name.
            let name = name_part;
            let i = name_part.len;
            while (i > 0) {
                i -= 1;
                if (isSpace(name_part[i])) {
                    name = name_part[i + 1 ..];
                    break;
                }
            }
            if (name.len == 0) break;

            const rest = trimAsciiStart(eq_split.right);
            let value: []const u8 = "";
            let next_s: []const u8 = "";

            if (after_q := stripPrefix(rest, "\"")) {
                const close_q = std.mem.indexOfScalar(u8, after_q, '"') ?? break;
                value = after_q[0..close_q];
                next_s = after_q[close_q + 1 ..];
            } else {
                let ws_idx: usize? = null;
                let j: usize = 0;
                while (j < rest.len) : (j += 1) {
                    if (isSpace(rest[j])) {
                        ws_idx = j;
                        break;
                    }
                }
                if (w := ws_idx) {
                    value = rest[0..w];
                    next_s = rest[w + 1 ..];
                } else {
                    value = rest;
                    next_s = "";
                }
            }

            try _.addAttr(name, value);
            s = next_s;
        }
    }
}

/// Maps function names to custom SVG attributes (`--nameattr`).
pub struct FuncFrameAttrsMap {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMapUnmanaged(FrameAttrs),

    pub static fn init(alloc: std.mem.Allocator): FuncFrameAttrsMap {
        return FuncFrameAttrsMap {
            alloc: alloc,
            map: .empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            entry.value_ptr.deinit();
        }
        _.map.deinit(_.alloc);
    }

    /// Parse frame attributes from a byte slice.
    /// Each line: `<func>\t<name>=<value>[\t<name>=<value>...]`.
    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): FuncFrameAttrsMap! {
        let result = FuncFrameAttrsMap.init(alloc);
        errdefer result.deinit();

        let reader = LineReader.init(data);
        while (raw_line := reader.readLine()) {
            const trimmed = trimAscii(raw_line);
            const first_tab = splitOnceByte(trimmed, '\t') ?? continue;
            const func = first_tab.left;
            if (func.len == 0) continue;

            // Get or insert FrameAttrs for `func`.
            let attrs_ptr = result.map.getPtr(func);
            if (attrs_ptr == null) {
                const owned_func = try unsafe { alloc.dupe(u8, func) };
                errdefer { unsafe { alloc.free(owned_func); } }
                try result.map.put(alloc, owned_func, FrameAttrs.init(alloc));
                attrs_ptr = result.map.getPtr(func);
            }
            let fa = attrs_ptr.?;

            let it = std.mem.splitScalar(u8, first_tab.right, '\t');
            while (nameval := it.next()) {
                const nv = splitOnceByte(nameval, '=') ?? continue;
                const name = trimAscii(nv.left);
                if (name.len == 0) continue;
                let value = trimAscii(nv.right);
                if (value.len >= 2 && value[0] == '"' && value[value.len - 1] == '"') {
                    value = value[1 .. value.len - 1];
                }

                if (std.mem.eql(u8, name, "title")) {
                    try fa.setTitle(value);
                } else if (std.mem.eql(u8, name, "href")) {
                    try fa.addAttr("xlink:href", value);
                } else if (std.mem.eql(u8, name, "id")
                    || std.mem.eql(u8, name, "class")
                    || std.mem.eql(u8, name, "target"))
                {
                    try fa.addAttr(name, value);
                } else if (std.mem.eql(u8, name, "g_extra") || std.mem.eql(u8, name, "a_extra")) {
                    try fa.parseExtraAttrs(value);
                }
            }

            if (fa.containsAttr("xlink:href") && !fa.containsAttr("target")) {
                try fa.addAttr("target", "_top");
            }
        }

        return result;
    }

    /// Parse frame attributes from a file path on disk.
    pub static fn fromFile(alloc: std.mem.Allocator, path: []const u8): FuncFrameAttrsMap! {
        const data = try readFileBytes(alloc, path, 64 * 1024 * 1024);
        defer { unsafe { alloc.free(data); } }
        return FuncFrameAttrsMap.fromSlice(alloc, data);
    }

    pub fn frameattrsForFunc(func: []const u8): (*const FrameAttrs)? {
        return _.map.getPtr(func);
    }
}

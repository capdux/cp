// packages/inferno/src/flamegraph/color_palette_map.cp
// Persistent function-name-to-color mapping (`palette.map`),
// mirroring `inferno::flamegraph::color::palette_map`.

const std = @import("std");
import {
    LineReader,
    trimAscii,
    splitOnce,
    splitOnceByte,
    readFileBytes,
    writeFileBytes,
} from "../collapse/common.cp";
import { Color } from "./color_palettes.cp";

pub struct PaletteLine {
    pub name: []const u8,
    pub color: Color,
}

/// Parse an `"rgb(R, G, B)"` string into a `Color`.
pub fn parseRgbString(s_in: []const u8): Color? {
    const s = trimAscii(s_in);
    if (!std.mem.startsWith(u8, s, "rgb(") || !std.mem.endsWith(u8, s, ")")) {
        return null;
    }
    const inner = s[4 .. s.len - 1];
    const r_sp = splitOnceByte(inner, ',') ?? return null;
    const r = std.fmt.parseInt(u8, trimAscii(r_sp.left), 10) catch return null;

    const g_sp = splitOnceByte(r_sp.right, ',') ?? return null;
    const g = std.fmt.parseInt(u8, trimAscii(g_sp.left), 10) catch return null;
    const b = std.fmt.parseInt(u8, trimAscii(g_sp.right), 10) catch return null;

    return Color { r: r, g: g, b: b };
}

/// Parse a single palette map line of the form `"NAME->rgb(R,G,B)"`.
pub fn parsePaletteLine(line: []const u8): PaletteLine! {
    const sp = splitOnce(line, "->") ?? return error.InvalidData;
    // Reject lines containing more than one `->`.
    if (std.mem.indexOf(u8, sp.right, "->") != null) {
        return error.InvalidData;
    }
    const rgb_color = parseRgbString(sp.right) ?? return error.InvalidData;
    return PaletteLine {
        name: sp.left,
        color: rgb_color,
    };
}

struct PaletteEntry {
    name: []const u8,
    color: Color,
}

fn comparePaletteEntries(_ctx: void, a: PaletteEntry, b: PaletteEntry): bool {
    return std.mem.order(u8, a.name, b.name) == .lt;
}

/// Mapping between function names and consistent RGB colors (`palette.map`).
pub struct PaletteMap {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMapUnmanaged(Color),

    pub static fn init(alloc: std.mem.Allocator): PaletteMap {
        return PaletteMap {
            alloc: alloc,
            map: .empty,
        };
    }

    pub fn deinit(*_) {
        let kit = _.map.keyIterator();
        while (k := kit.next()) {
            unsafe { _.alloc.free(k.*); }
        }
        _.map.deinit(_.alloc);
    }

    /// Returns the color corresponding to `func`, if present.
    pub fn get(func: []const u8): Color? {
        return _.map.get(func);
    }

    /// Inserts a function name/color pair, returning the previous color if present.
    pub fn insert(*_, func: []const u8, color: Color): (Color?)! {
        if (ptr := _.map.getPtr(func)) {
            const old = ptr.*;
            ptr.* = color;
            return old;
        }
        const owned = try unsafe { _.alloc.dupe(u8, func) };
        errdefer { unsafe { _.alloc.free(owned); } }
        try _.map.put(_.alloc, owned, color);
        return null;
    }

    pub fn len(): usize {
        return _.map.count();
    }

    /// Parse a `PaletteMap` from text lines (`NAME->rgb(R,G,B)`), ignoring invalid lines.
    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): PaletteMap! {
        let pm = PaletteMap.init(alloc);
        errdefer pm.deinit();

        let reader = LineReader.init(data);
        while (line := reader.readLine()) {
            const parsed = parsePaletteLine(line) catch continue;
            * = try pm.insert(parsed.name, parsed.color);
        }
        return pm;
    }

    /// Serialize the `PaletteMap` sorted lexicographically by function name into `out`.
    pub fn toWriter(out: *std.ArrayListUnmanaged(u8))! {
        let entries: std.ArrayListUnmanaged(PaletteEntry) = .empty;
        defer entries.deinit(_.alloc);
        try entries.ensureTotalCapacity(_.alloc, _.map.count());

        let it = _.map.iterator();
        while (entry := it.next()) {
            entries.appendAssumeCapacity(PaletteEntry {
                name: entry.key_ptr.*,
                color: entry.value_ptr.*,
            });
        }
        std.mem.sort(PaletteEntry, entries.items, {}, comparePaletteEntries);

        let rgb_buf: [32]u8 = undefined;
        for (e of entries.items) {
            try out.appendSlice(_.alloc, e.name);
            try out.appendSlice(_.alloc, "->");
            const rgb_str = std.fmt.bufPrint(&rgb_buf, "rgb({d},{d},{d})\n", .{ e.color.r, e.color.g, e.color.b }) catch unreachable;
            try out.appendSlice(_.alloc, rgb_str);
        }
    }

    /// Load a `PaletteMap` from a file, or return an empty map if the file does not exist.
    pub static fn loadFromFileOrEmpty(alloc: std.mem.Allocator, path: []const u8): PaletteMap! {
        const data = readFileBytes(alloc, path, 64 * 1024 * 1024) catch {
            return PaletteMap.init(alloc);
        };
        defer { unsafe { alloc.free(data); } }
        return PaletteMap.fromSlice(alloc, data);
    }

    /// Save the `PaletteMap` to a file on disk.
    pub fn saveToFile(path: []const u8)! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(_.alloc);
        try _.toWriter(&buf);
        try writeFileBytes(path, buf.items);
    }
}

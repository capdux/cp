// Color maps and color lookup abstractions (`NoColor`, `NoColors`, `ColorMap`, `StaticColorMap`, `EntityColorMap`, `ColorsView`).
// Ported from `papergrid/src/colors/{mod.rs, nocolors.rs}`.

const std = @import("std");
import { ManagedAutoMap, ManagedVec, OwnedBytes } from "cap:col";
import { ANSIBuf, ANSIStr } from "./ansi.cp";
import { Entity, Position } from "./config_types.cp";

/// A no-op color that writes nothing for prefix or suffix.
/// Mirrors `papergrid::colors::NoColor`.
pub struct NoColor {
    pub static fn init(): NoColor {
        return NoColor {};
    }

    pub static fn default(): NoColor {
        return NoColor {};
    }

    pub fn isEmpty(): bool {
        return true;
    }

    pub fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        * = out;
    }

    pub fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        * = out;
    }

    pub fn asAnsiStr(): ANSIStr {
        return ANSIStr.empty();
    }
}

/// An empty color map that always returns `null` for any cell position.
/// Mirrors `papergrid::colors::NoColors`.
pub struct NoColors {
    pub static fn init(): NoColors {
        return NoColors {};
    }

    pub static fn default(): NoColors {
        return NoColors {};
    }

    pub fn getColor(pos: Position): ANSIStr? {
        * = pos;
        return null;
    }

    pub fn isEmpty(): bool {
        return true;
    }

    /// Returns a `ColorsView` backed by this empty color set.
    pub fn view(): ColorsView {
        return ColorsView.empty();
    }
}

/// HashMap-backed map of `Position -> ANSIBuf`.
/// Mirrors `impl<C: ANSIFmt> Colors for HashMap<Position, C>`.
pub struct ColorMap {
    pub map: ManagedAutoMap<Position, ANSIBuf> = ManagedAutoMap<Position, ANSIBuf>.init(std.heap.page_allocator),

    pub static fn init(): ColorMap {
        return ColorMap {};
    }

    pub static fn default(): ColorMap {
        return ColorMap {};
    }

    /// Releases all owned `ANSIBuf` entries and the underlying map storage.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.map.slotCount()) {
            defer i += 1;
            if (_.map.isOccupied(i)) {
                _.map.valuePtrAt(i).deinit(alloc);
            }
        }
        _.map.deinit();
    }

    /// Inserts or replaces an owned `ANSIBuf` at `pos`.
    pub fn insert(*_, alloc: std.mem.Allocator, pos: Position, color: ANSIBuf): !void {
        if (_.map.capacity() == 0) {
            _.map.alloc = alloc;
        }
        if (val_ptr := _.map.getPtr(pos)) {
            val_ptr.deinit(alloc);
            val_ptr.* = color;
            return;
        }
        try _.map.put(pos, color);
    }

    /// Inserts a color from `(prefix, suffix)` slices by cloning them into an owned `ANSIBuf`.
    pub fn insertStr(*_, alloc: std.mem.Allocator, pos: Position, prefix: []const u8, suffix: []const u8): !void {
        const buf = try ANSIBuf.init(alloc, prefix, suffix);
        try _.insert(alloc, pos, buf);
    }

    /// Removes the color at `pos`, freeing its owned buffers if present.
    pub fn remove(*_, alloc: std.mem.Allocator, pos: Position): bool {
        if (val := _.map.fetchRemove(pos)) {
            let v = val;
            v.deinit(alloc);
            return true;
        }
        return false;
    }

    /// Looks up the color for `pos` as an `ANSIStr?`.
    pub fn getColor(pos: Position): ANSIStr? {
        if (buf := _.map.get(pos)) {
            if (buf.isEmpty()) {
                return null;
            }
            return buf.asRef();
        }
        return null;
    }

    /// Looks up the raw `ANSIBuf?` for `pos`.
    pub fn get(pos: Position): ANSIBuf? {
        return _.map.get(pos);
    }

    /// Returns `true` if the map has no entries.
    pub fn isEmpty(): bool {
        return _.map.count() == 0;
    }

    /// Returns the number of entries in the map.
    pub fn count(): usize {
        return _.map.count();
    }

    /// Clears all entries and frees owned buffers.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.map.slotCount()) {
            defer i += 1;
            if (_.map.isOccupied(i)) {
                _.map.valuePtrAt(i).deinit(alloc);
            }
        }
        _.map.clearRetainingCapacity();
    }

    /// Creates a read-only `ColorsView` referencing this `ColorMap`.
    pub fn view(*_): ColorsView {
        return ColorsView.fromColorMap(_);
    }
}

/// HashMap-backed map of `Position -> ANSIStr` (non-owning, zero-copy static/borrowed colors).
pub struct StaticColorMap {
    pub map: ManagedAutoMap<Position, ANSIStr> = ManagedAutoMap<Position, ANSIStr>.init(std.heap.page_allocator),

    pub static fn init(): StaticColorMap {
        return StaticColorMap {};
    }

    pub static fn default(): StaticColorMap {
        return StaticColorMap {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.map.deinit();
    }

    pub fn insert(*_, alloc: std.mem.Allocator, pos: Position, color: ANSIStr): !void {
        if (_.map.capacity() == 0) {
            _.map.alloc = alloc;
        }
        try _.map.put(pos, color);
    }

    pub fn remove(*_, pos: Position): bool {
        return _.map.remove(pos);
    }

    pub fn getColor(pos: Position): ANSIStr? {
        if (c := _.map.get(pos)) {
            if (c.isEmpty()) {
                return null;
            }
            return c;
        }
        return null;
    }

    pub fn isEmpty(): bool {
        return _.map.count() == 0;
    }

    pub fn count(): usize {
        return _.map.count();
    }

    pub fn view(*_): ColorsView {
        return ColorsView.fromStaticColorMap(_);
    }
}

/// Entity-keyed color map supporting `Global`, `Column`, `Row`, and `Cell` color overrides.
/// Mirrors `impl<C: ANSIFmt> Colors for EntityMap<Option<C>>`.
pub struct EntityColorMap {
    pub global: ANSIBuf? = null,
    pub columns: ManagedAutoMap<usize, ANSIBuf?> = ManagedAutoMap<usize, ANSIBuf?>.init(std.heap.page_allocator),
    pub rows: ManagedAutoMap<usize, ANSIBuf?> = ManagedAutoMap<usize, ANSIBuf?>.init(std.heap.page_allocator),
    pub cells: ManagedAutoMap<Position, ANSIBuf?> = ManagedAutoMap<Position, ANSIBuf?>.init(std.heap.page_allocator),

    pub static fn init(): EntityColorMap {
        return EntityColorMap {};
    }

    pub static fn default(): EntityColorMap {
        return EntityColorMap {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.global != null) {
            _.global.?.deinit(alloc);
            _.global = null;
        }
        let ci: usize = 0;
        while (ci < _.columns.slotCount()) {
            defer ci += 1;
            if (_.columns.isOccupied(ci)) {
                const v = _.columns.valuePtrAt(ci);
                if (v.* != null) {
                    v.*.?.deinit(alloc);
                }
            }
        }
        _.columns.deinit();

        let ri: usize = 0;
        while (ri < _.rows.slotCount()) {
            defer ri += 1;
            if (_.rows.isOccupied(ri)) {
                const v = _.rows.valuePtrAt(ri);
                if (v.* != null) {
                    v.*.?.deinit(alloc);
                }
            }
        }
        _.rows.deinit();

        let cell_i: usize = 0;
        while (cell_i < _.cells.slotCount()) {
            defer cell_i += 1;
            if (_.cells.isOccupied(cell_i)) {
                const v = _.cells.valuePtrAt(cell_i);
                if (v.* != null) {
                    v.*.?.deinit(alloc);
                }
            }
        }
        _.cells.deinit();
    }

    /// Inserts a color for an `Entity` (`Global`, `Column`, `Row`, or `Cell`).
    /// Precedence matches `papergrid::config::spanned::EntityMap::insert`.
    pub fn insert(*_, alloc: std.mem.Allocator, entity: Entity, value: ANSIBuf?): !void {
        switch (entity) {
            .Column => |col| {
                let ri: usize = 0;
                while (ri < _.rows.slotCount()) {
                    defer ri += 1;
                    if (_.rows.isOccupied(ri)) {
                        const row_key = _.rows.keyAt(ri);
                        const cloned: ANSIBuf? = if (v := value) try v.clone(alloc) else null;
                        try _.putCell(alloc, Position.init(row_key, col), cloned);
                    }
                }
                if (_.columns.capacity() == 0) {
                    _.columns.alloc = alloc;
                }
                if (val_ptr := _.columns.getPtr(col)) {
                    if (val_ptr.* != null) {
                        val_ptr.*.?.deinit(alloc);
                    }
                    val_ptr.* = value;
                } else {
                    try _.columns.put(col, value);
                }
            },
            .Row => |row| {
                let ci: usize = 0;
                while (ci < _.columns.slotCount()) {
                    defer ci += 1;
                    if (_.columns.isOccupied(ci)) {
                        const col_key = _.columns.keyAt(ci);
                        const cloned: ANSIBuf? = if (v := value) try v.clone(alloc) else null;
                        try _.putCell(alloc, Position.init(row, col_key), cloned);
                    }
                }
                if (_.rows.capacity() == 0) {
                    _.rows.alloc = alloc;
                }
                if (val_ptr := _.rows.getPtr(row)) {
                    if (val_ptr.* != null) {
                        val_ptr.*.?.deinit(alloc);
                    }
                    val_ptr.* = value;
                } else {
                    try _.rows.put(row, value);
                }
            },
            .Cell => |pos| {
                try _.putCell(alloc, pos, value);
            },
            .Global => {
                _.remove(alloc, Entity.global());
                if (_.global != null) {
                    _.global.?.deinit(alloc);
                }
                _.global = value;
            },
        }
    }

    fn putCell(*_, alloc: std.mem.Allocator, pos: Position, value: ANSIBuf?): !void {
        if (_.cells.capacity() == 0) {
            _.cells.alloc = alloc;
        }
        if (val_ptr := _.cells.getPtr(pos)) {
            if (val_ptr.* != null) {
                val_ptr.*.?.deinit(alloc);
            }
            val_ptr.* = value;
            return;
        }
        try _.cells.put(pos, value);
    }

    /// Removes entries matching `entity`.
    pub fn remove(*_, alloc: std.mem.Allocator, entity: Entity) {
        switch (entity) {
            .Global => {
                let ci: usize = 0;
                while (ci < _.columns.slotCount()) {
                    defer ci += 1;
                    if (_.columns.isOccupied(ci)) {
                        const v = _.columns.valuePtrAt(ci);
                        if (v.* != null) v.*.?.deinit(alloc);
                    }
                }
                _.columns.clearRetainingCapacity();

                let ri: usize = 0;
                while (ri < _.rows.slotCount()) {
                    defer ri += 1;
                    if (_.rows.isOccupied(ri)) {
                        const v = _.rows.valuePtrAt(ri);
                        if (v.* != null) v.*.?.deinit(alloc);
                    }
                }
                _.rows.clearRetainingCapacity();

                let cell_i: usize = 0;
                while (cell_i < _.cells.slotCount()) {
                    defer cell_i += 1;
                    if (_.cells.isOccupied(cell_i)) {
                        const v = _.cells.valuePtrAt(cell_i);
                        if (v.* != null) v.*.?.deinit(alloc);
                    }
                }
                _.cells.clearRetainingCapacity();
            },
            .Column => |col| {
                let to_remove = ManagedVec<Position>.init(alloc);
                defer to_remove.deinit();
                let cell_i: usize = 0;
                while (cell_i < _.cells.slotCount()) {
                    defer cell_i += 1;
                    if (_.cells.isOccupied(cell_i)) {
                        const k = _.cells.keyAt(cell_i);
                        if (k.col == col) {
                            to_remove.push(k) catch {};
                        }
                    }
                }
                for (p of to_remove.items) {
                    if (val := _.cells.fetchRemove(p)) {
                        let v = val;
                        if (v != null) v.?.deinit(alloc);
                    }
                }
            },
            .Row => |row| {
                let to_remove = ManagedVec<Position>.init(alloc);
                defer to_remove.deinit();
                let cell_i: usize = 0;
                while (cell_i < _.cells.slotCount()) {
                    defer cell_i += 1;
                    if (_.cells.isOccupied(cell_i)) {
                        const k = _.cells.keyAt(cell_i);
                        if (k.row == row) {
                            to_remove.push(k) catch {};
                        }
                    }
                }
                for (p of to_remove.items) {
                    if (val := _.cells.fetchRemove(p)) {
                        let v = val;
                        if (v != null) v.?.deinit(alloc);
                    }
                }
            },
            .Cell => |pos| {
                if (val := _.cells.fetchRemove(pos)) {
                    let v = val;
                    if (v != null) v.?.deinit(alloc);
                }
            },
        }
    }

    /// Looks up the effective color for `pos` (cell > column > row > global).
    pub fn getColor(pos: Position): ANSIStr? {
        if (c_opt := _.cells.get(pos)) {
            return if (c := c_opt) (if (c.isEmpty()) null else c.asRef()) else null;
        }
        if (col_opt := _.columns.get(pos.col)) {
            return if (c := col_opt) (if (c.isEmpty()) null else c.asRef()) else null;
        }
        if (row_opt := _.rows.get(pos.row)) {
            return if (c := row_opt) (if (c.isEmpty()) null else c.asRef()) else null;
        }
        if (g := _.global) {
            return if (g.isEmpty()) null else g.asRef();
        }
        return null;
    }

    /// Returns `true` if no colors are set anywhere (including global).
    pub fn isEmpty(): bool {
        return _.global == null && _.columns.count() == 0 && _.rows.count() == 0 && _.cells.count() == 0;
    }

    pub fn view(*_): ColorsView {
        return ColorsView.fromEntityColorMap(_);
    }
}

/// Tag for `ColorsView`.
pub enum ColorsViewTag {
    Empty,
    Map,
    StaticMap,
    EntityMap,
}

/// Unified, zero-allocation polymorphic view over any `Colors` implementation.
pub const ColorsView = union(ColorsViewTag) {
    Empty: u8,
    Map: *const ColorMap,
    StaticMap: *const StaticColorMap,
    EntityMap: *const EntityColorMap,

    pub static fn empty(): ColorsView {
        return ColorsView { .Empty = 0 };
    }

    pub static fn fromColorMap(m: *const ColorMap): ColorsView {
        return ColorsView { .Map = m };
    }

    pub static fn fromStaticColorMap(m: *const StaticColorMap): ColorsView {
        return ColorsView { .StaticMap = m };
    }

    pub static fn fromEntityColorMap(m: *const EntityColorMap): ColorsView {
        return ColorsView { .EntityMap = m };
    }

    /// Returns the ANSI color for `pos`, or `null` if uncolored.
    pub fn getColor(pos: Position): ANSIStr? {
        return switch (_) {
            .Empty => null,
            .Map => |m| m.getColor(pos),
            .StaticMap => |m| m.getColor(pos),
            .EntityMap => |m| m.getColor(pos),
        };
    }

    /// Returns `true` if the underlying color map is empty.
    pub fn isEmpty(): bool {
        return switch (_) {
            .Empty => true,
            .Map => |m| m.isEmpty(),
            .StaticMap => |m| m.isEmpty(),
            .EntityMap => |m| m.isEmpty(),
        };
    }
};

// Color maps and color lookup abstractions (`NoColor`, `NoColors`, `ColorMap`, `StaticColorMap`, `EntityColorMap`, `ColorsView`).
// Ported from `papergrid/src/colors/{mod.rs, nocolors.rs}`.

const std = @import("std");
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

    pub fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        * = alloc;
        * = out;
    }

    pub fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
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
    pub map: std.AutoHashMapUnmanaged(Position, ANSIBuf) = .{},

    pub static fn init(): ColorMap {
        return ColorMap {};
    }

    pub static fn default(): ColorMap {
        return ColorMap {};
    }

    /// Releases all owned `ANSIBuf` entries and the underlying map storage.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.map.valueIterator();
        while (val_ptr := it.next()) {
            val_ptr.deinit(alloc);
        }
        _.map.deinit(alloc);
    }

    /// Inserts or replaces an owned `ANSIBuf` at `pos`.
    pub fn insert(*_, alloc: std.mem.Allocator, pos: Position, color: ANSIBuf): !void {
        const gop = try _.map.getOrPut(alloc, pos);
        if (gop.found_existing) {
            gop.value_ptr.deinit(alloc);
        }
        gop.value_ptr.* = color;
    }

    /// Inserts a color from `(prefix, suffix)` slices by cloning them into an owned `ANSIBuf`.
    pub fn insertStr(*_, alloc: std.mem.Allocator, pos: Position, prefix: []const u8, suffix: []const u8): !void {
        const buf = try ANSIBuf.init(alloc, prefix, suffix);
        try _.insert(alloc, pos, buf);
    }

    /// Removes the color at `pos`, freeing its owned buffers if present.
    pub fn remove(*_, alloc: std.mem.Allocator, pos: Position): bool {
        if (kv := _.map.fetchRemove(pos)) {
            let v = kv.value;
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
        let it = _.map.valueIterator();
        while (val_ptr := it.next()) {
            val_ptr.deinit(alloc);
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
    pub map: std.AutoHashMapUnmanaged(Position, ANSIStr) = .{},

    pub static fn init(): StaticColorMap {
        return StaticColorMap {};
    }

    pub static fn default(): StaticColorMap {
        return StaticColorMap {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.map.deinit(alloc);
    }

    pub fn insert(*_, alloc: std.mem.Allocator, pos: Position, color: ANSIStr): !void {
        try _.map.put(alloc, pos, color);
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
    pub columns: std.AutoHashMapUnmanaged(usize, ANSIBuf?) = .{},
    pub rows: std.AutoHashMapUnmanaged(usize, ANSIBuf?) = .{},
    pub cells: std.AutoHashMapUnmanaged(Position, ANSIBuf?) = .{},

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
        let col_it = _.columns.valueIterator();
        while (v := col_it.next()) {
            if (v.* != null) {
                v.*.?.deinit(alloc);
            }
        }
        _.columns.deinit(alloc);

        let row_it = _.rows.valueIterator();
        while (v := row_it.next()) {
            if (v.* != null) {
                v.*.?.deinit(alloc);
            }
        }
        _.rows.deinit(alloc);

        let cell_it = _.cells.valueIterator();
        while (v := cell_it.next()) {
            if (v.* != null) {
                v.*.?.deinit(alloc);
            }
        }
        _.cells.deinit(alloc);
    }

    /// Inserts a color for an `Entity` (`Global`, `Column`, `Row`, or `Cell`).
    /// Precedence matches `papergrid::config::spanned::EntityMap::insert`.
    pub fn insert(*_, alloc: std.mem.Allocator, entity: Entity, value: ANSIBuf?): !void {
        switch (entity) {
            .Column => |col| {
                let rit = _.rows.keyIterator();
                while (row_ptr := rit.next()) {
                    const cloned: ANSIBuf? = if (v := value) try v.clone(alloc) else null;
                    try _.putCell(alloc, Position.init(row_ptr.*, col), cloned);
                }
                const gop = try _.columns.getOrPut(alloc, col);
                if (gop.found_existing) {
                    if (gop.value_ptr.* != null) {
                        gop.value_ptr.*.?.deinit(alloc);
                    }
                }
                gop.value_ptr.* = value;
            },
            .Row => |row| {
                let cit = _.columns.keyIterator();
                while (col_ptr := cit.next()) {
                    const cloned: ANSIBuf? = if (v := value) try v.clone(alloc) else null;
                    try _.putCell(alloc, Position.init(row, col_ptr.*), cloned);
                }
                const gop = try _.rows.getOrPut(alloc, row);
                if (gop.found_existing) {
                    if (gop.value_ptr.* != null) {
                        gop.value_ptr.*.?.deinit(alloc);
                    }
                }
                gop.value_ptr.* = value;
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
        const gop = try _.cells.getOrPut(alloc, pos);
        if (gop.found_existing) {
            if (gop.value_ptr.* != null) {
                gop.value_ptr.*.?.deinit(alloc);
            }
        }
        gop.value_ptr.* = value;
    }

    /// Removes entries matching `entity`.
    pub fn remove(*_, alloc: std.mem.Allocator, entity: Entity) {
        switch (entity) {
            .Global => {
                let col_it = _.columns.valueIterator();
                while (v := col_it.next()) {
                    if (v.* != null) v.*.?.deinit(alloc);
                }
                _.columns.clearRetainingCapacity();

                let row_it = _.rows.valueIterator();
                while (v := row_it.next()) {
                    if (v.* != null) v.*.?.deinit(alloc);
                }
                _.rows.clearRetainingCapacity();

                let cell_it = _.cells.valueIterator();
                while (v := cell_it.next()) {
                    if (v.* != null) v.*.?.deinit(alloc);
                }
                _.cells.clearRetainingCapacity();
            },
            .Column => |col| {
                let to_remove: std.ArrayList(Position) = .empty;
                defer to_remove.deinit(alloc);
                let kit = _.cells.keyIterator();
                while (k := kit.next()) {
                    if (k.col == col) {
                        to_remove.append(alloc, k.*) catch {};
                    }
                }
                for (p of to_remove.items) {
                    if (kv := _.cells.fetchRemove(p)) {
                        let v = kv.value;
                        if (v != null) v.?.deinit(alloc);
                    }
                }
            },
            .Row => |row| {
                let to_remove: std.ArrayList(Position) = .empty;
                defer to_remove.deinit(alloc);
                let kit = _.cells.keyIterator();
                while (k := kit.next()) {
                    if (k.row == row) {
                        to_remove.append(alloc, k.*) catch {};
                    }
                }
                for (p of to_remove.items) {
                    if (kv := _.cells.fetchRemove(p)) {
                        let v = kv.value;
                        if (v != null) v.?.deinit(alloc);
                    }
                }
            },
            .Cell => |pos| {
                if (kv := _.cells.fetchRemove(pos)) {
                    let v = kv.value;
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

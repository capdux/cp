// Composable `Settings` / `SettingsList` option pipeline, extended `Object` helpers
// (even/odd rows/cols, exclusions, predicates), and extended `Locator` queries.
// Ported from `tabled/src/settings/{settings_list.rs, mod.rs, object/*, location/*}`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Entity, Position, VecRecords } from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { BorderColor, Color, Colorization } from "./color.cp";
import { AlignmentStrategy, Format, Justification, TabSize, TrimStrategy } from "./formatting.cp";
import { Height } from "./height.cp";
import { Concat, Dup, Highlight, Panel, Shadow, Split } from "./layout_ext.cp";
import { CellOption, Disable, Extract, Merge, Modify, Remove, Reverse, Rotate, Span } from "./layout_ops.cp";
import { Columns, IndexRange, Object, Rows, Segment } from "./object.cp";
import { Style } from "./style.cp";
import { Table, TableOption } from "./tables.cp";
import { Theme } from "./themes.cp";
import { Width } from "./width.cp";

/// Composable dynamic list of `TableOption`s that can be built once and applied to
/// any number of `Table` instances via `settings.apply(alloc, &table)`.
/// Mirrors `tabled::settings::Settings` (`Settings::empty().with(...).with(...)`).
pub struct Settings {
    pub options: ManagedVec<TableOption>? = null,

    pub static fn empty(): Settings {
        return Settings {};
    }

    fn ensureOptions(*_, alloc: std.mem.Allocator): *ManagedVec<TableOption> {
        if (_.options == null) {
            _.options = ManagedVec<TableOption>.init(alloc);
        }
        return &_.options.?;
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, opts: []const TableOption): !Settings {
        let s = Settings.empty();
        errdefer s.deinit(alloc);
        try s.ensureOptions(alloc).appendSlice(opts);
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.options != null) {
            _.options.?.deinit();
            _.options = null;
        }
    }

    pub fn len(): usize {
        if (os := _.options) return os.items.len;
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn clear(*_) {
        if (_.options != null) {
            _.options.?.clearRetainingCapacity();
        }
    }

    /// Appends a `TableOption` to this settings list.
    pub fn with(*_, alloc: std.mem.Allocator, opt: TableOption): !*Settings {
        try _.ensureOptions(alloc).push(opt);
        return _;
    }

    /// Appends all options from another `Settings` list.
    pub fn extend(*_, alloc: std.mem.Allocator, other: *const Settings): !*Settings {
        if (os := other.options) {
            try _.ensureOptions(alloc).appendSlice(os.items);
        }
        return _;
    }

    /// Convenience builder methods matching `Table.with*`.
    pub fn withStyle(*_, alloc: std.mem.Allocator, s: Style): !*Settings {
        return try _.with(alloc, TableOption.style(s));
    }

    pub fn withAlignment(*_, alloc: std.mem.Allocator, a: Alignment): !*Settings {
        return try _.with(alloc, TableOption.alignment(a));
    }

    pub fn withPadding(*_, alloc: std.mem.Allocator, p: Padding): !*Settings {
        return try _.with(alloc, TableOption.padding(p));
    }

    pub fn withMargin(*_, alloc: std.mem.Allocator, m: Margin): !*Settings {
        return try _.with(alloc, TableOption.margin(m));
    }

    pub fn withColor(*_, alloc: std.mem.Allocator, c: Color): !*Settings {
        return try _.with(alloc, TableOption.color(c));
    }

    pub fn withBorderColor(*_, alloc: std.mem.Allocator, bc: BorderColor): !*Settings {
        return try _.with(alloc, TableOption.borderColor(bc));
    }

    pub fn withColorization(*_, alloc: std.mem.Allocator, cz: Colorization): !*Settings {
        return try _.with(alloc, TableOption.colorization(cz));
    }

    pub fn withWidth(*_, alloc: std.mem.Allocator, w: Width): !*Settings {
        return try _.with(alloc, TableOption.width(w));
    }

    pub fn withHeight(*_, alloc: std.mem.Allocator, h: Height): !*Settings {
        return try _.with(alloc, TableOption.height(h));
    }

    pub fn withModify(*_, alloc: std.mem.Allocator, m: Modify): !*Settings {
        return try _.with(alloc, TableOption.modify(m));
    }

    pub fn withPanel(*_, alloc: std.mem.Allocator, p: Panel): !*Settings {
        return try _.with(alloc, TableOption.panel(p));
    }

    pub fn withShadow(*_, alloc: std.mem.Allocator, sh: Shadow): !*Settings {
        return try _.with(alloc, TableOption.shadow(sh));
    }

    pub fn withHighlight(*_, alloc: std.mem.Allocator, hi: Highlight): !*Settings {
        return try _.with(alloc, TableOption.highlight(hi));
    }

    pub fn withTheme(*_, alloc: std.mem.Allocator, th: Theme): !*Settings {
        return try _.with(alloc, TableOption.theme(th));
    }

    /// Applies every queued option in order to `table`.
    pub fn apply(alloc: std.mem.Allocator, table: *Table): !void {
        if (os := _.options) {
            * = try table.withAll(alloc, os.items);
        }
    }
}

/// Alias for `Settings` matching upstream `SettingsList`.
pub type SettingsList = Settings;

/// Extended selector helpers for common table selection patterns.
pub struct Selectors {
    /// Selects all data rows (everything except header row 0).
    pub static fn dataRows(): Object {
        return Rows.from(1).toObject();
    }

    /// Selects the header row (row 0).
    pub static fn headerRow(): Object {
        return Rows.first().toObject();
    }

    /// Selects the footer/last row.
    pub static fn footerRow(): Object {
        return Rows.last().toObject();
    }

    /// Selects all even-indexed rows (0, 2, 4, ...).
    pub static fn evenRows(): Object {
        return Rows.stepBy(2).toObject();
    }

    /// Selects all odd-indexed rows (1, 3, 5, ...).
    pub static fn oddRows(): Object {
        return Rows.new(IndexRange.from(1).withStep(2)).toObject();
    }

    /// Selects all even-indexed columns (0, 2, 4, ...).
    pub static fn evenColumns(): Object {
        return Columns.stepBy(2).toObject();
    }

    /// Selects all odd-indexed columns (1, 3, 5, ...).
    pub static fn oddColumns(): Object {
        return Columns.new(IndexRange.from(1).withStep(2)).toObject();
    }

    /// Selects all cells inside a specific column excluding the header row.
    pub static fn columnBody(col: usize): Object {
        return Segment.new(IndexRange.from(1), IndexRange.single(col)).toObject();
    }

    /// Selects the interior body of the table (excluding row 0 and col 0).
    pub static fn bodyWithoutHeaderAndFirstCol(): Object {
        return Segment.new(IndexRange.from(1), IndexRange.from(1)).toObject();
    }
}

/// Extended cell query criteria for dynamic table filtering and styling.
pub enum CellQueryKind {
    StartsWith,
    EndsWith,
    ContainsIgnoreCase,
    LengthGreaterThan,
    LengthLessThan,
    NumericGreaterThan,
    NumericLessThan,
    NumericBetween,
    MatchesGlob,
}

/// Dynamic cell locator supporting prefix/suffix, case-insensitive substring, length bounds,
/// numeric comparisons, and simple `*`/`?` glob matching.
pub struct CellQuery {
    pub kind: CellQueryKind,
    pub pattern: []const u8 = "",
    pub num_a: f64 = 0.0,
    pub num_b: f64 = 0.0,
    pub len_bound: usize = 0,

    pub static fn startsWith(prefix: []const u8): CellQuery {
        return CellQuery { .kind = .StartsWith, .pattern = prefix };
    }

    pub static fn endsWith(suffix: []const u8): CellQuery {
        return CellQuery { .kind = .EndsWith, .pattern = suffix };
    }

    pub static fn containsIgnoreCase(needle: []const u8): CellQuery {
        return CellQuery { .kind = .ContainsIgnoreCase, .pattern = needle };
    }

    pub static fn lengthGt(n: usize): CellQuery {
        return CellQuery { .kind = .LengthGreaterThan, .len_bound = n };
    }

    pub static fn lengthLt(n: usize): CellQuery {
        return CellQuery { .kind = .LengthLessThan, .len_bound = n };
    }

    pub static fn numericGt(threshold: f64): CellQuery {
        return CellQuery { .kind = .NumericGreaterThan, .num_a = threshold };
    }

    pub static fn numericLt(threshold: f64): CellQuery {
        return CellQuery { .kind = .NumericLessThan, .num_a = threshold };
    }

    pub static fn numericBetween(lo: f64, hi: f64): CellQuery {
        return CellQuery { .kind = .NumericBetween, .num_a = lo, .num_b = hi };
    }

    pub static fn glob(pattern: []const u8): CellQuery {
        return CellQuery { .kind = .MatchesGlob, .pattern = pattern };
    }

    /// Evaluates this query against a single cell string `text`.
    pub fn matches(text: []const u8): bool {
        switch (_.kind) {
            .StartsWith => return std.mem.startsWith(u8, text, _.pattern),
            .EndsWith => return std.mem.endsWith(u8, text, _.pattern),
            .ContainsIgnoreCase => return containsAsciiIgnoreCase(text, _.pattern),
            .LengthGreaterThan => return text.len > _.len_bound,
            .LengthLessThan => return text.len < _.len_bound,
            .NumericGreaterThan => {
                const v = parseLooseFloat(text) ?? return false;
                return v > _.num_a;
            },
            .NumericLessThan => {
                const v = parseLooseFloat(text) ?? return false;
                return v < _.num_a;
            },
            .NumericBetween => {
                const v = parseLooseFloat(text) ?? return false;
                return v >= _.num_a && v <= _.num_b;
            },
            .MatchesGlob => return globMatch(_.pattern, text),
        }
    }

    /// Collects all `Position`s in `records` matching this query.
    pub fn collectPositions(alloc: std.mem.Allocator, records: *const VecRecords): !ManagedVec<Position> {
        let out = ManagedVec<Position>.init(alloc);
        errdefer out.deinit();
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                if (_.matches(records.getText(pos))) {
                    try out.push(pos);
                }
            }
        }
        return out;
    }

    /// Applies a `CellOption` to every cell in `table` matching this query.
    pub fn modifyTable(alloc: std.mem.Allocator, table: *Table, option: CellOption): !usize {
        let positions = try _.collectPositions(alloc, table.records.asVecRecords());
        for (pos of positions.items) {
            try option.applyEntity(alloc, &table.records, &table.cfg, &table.dims, Entity.cell(pos.row, pos.col));
        }
        return positions.items.len;
    }
}

/// Parses a trimmed numeric string (ignoring optional leading `$` or trailing `%`) as `f64`.
pub fn parseLooseFloat(text: []const u8): f64? {
    let s = std.mem.trim(u8, text, " \t\r\n");
    if (s.len == 0) return null;
    if (s[0] == '$') s = s[1..];
    if (s.len > 0 && s[s.len - 1] == '%') s = s[0..s.len - 1];
    if (s.len == 0) return null;
    return std.fmt.parseFloat(f64, s) catch null;
}

/// Case-insensitive ASCII substring search.
pub fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len + 1;
    while (i < limit) {
        defer i += 1;
        if (std.ascii.eqlIgnoreCase(haystack[i..i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

/// Simple wildcard glob matcher supporting `*` (zero or more chars) and `?` (single char).
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }

    while (pi < pattern.len && pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

// Pure CP port of jsPDF 4.2.1 cell() & table() layout engine with auto-sizing, headers, padding, borders, and pagination.
const std = @import("std");
import { Color, PaintStyle, TextAlign, TextOptions, JsPdfError } from "./types.cp";
import { JsPDF } from "./pdfCore.cp";

/// Column definition for `table()`.
pub struct TableHeader {
    name: []const u8,
    prompt: []const u8 = "",
    width: f64 = 0.0,
    align: TextAlign = TextAlign.Left,
    padding: f64 = 0.0,
}

/// Configuration options for `table()`.
pub struct TableConfig {
    auto_size: bool = false,
    print_headers: bool = true,
    font_size: f64 = 12.0,
    padding: f64 = 3.0,
    margins_top: f64 = 10.0,
    margins_bottom: f64 = 10.0,
    margins_left: f64 = 10.0,
    margins_right: f64 = 10.0,
    header_background_color: Color = Color.rgb(200, 200, 200),
    header_text_color: Color = Color.black(),
    row_background_color: Color? = null,
    alt_row_background_color: Color? = Color.rgb(245, 245, 245),
    border_color: Color = Color.rgb(180, 180, 180),
    border_width: f64 = 0.2,
    css_font_size_px_ratio: f64 = 1.0,
}

/// Internal cell cursor state matching jsPDF cell module.
pub struct CellLayoutState {
    last_cell_x: f64 = 0.0,
    last_cell_y: f64 = 0.0,
    last_cell_w: f64 = 0.0,
    last_cell_h: f64 = 0.0,
    last_cell_ln: usize = 0,
    table_x: f64 = 10.0,
    table_y: f64 = 10.0,
    margin_top: f64 = 10.0,
    margin_bottom: f64 = 10.0,
    margin_left: f64 = 10.0,
    margin_right: f64 = 10.0,
    padding: f64 = 3.0,
    font_size: f64 = 12.0,
    printing_header_row: bool = false,
    header_row_height: f64 = 0.0,
    header_bg: Color = Color.rgb(200, 200, 200),
    header_fg: Color = Color.black(),
    border_color: Color = Color.rgb(180, 180, 180),
    border_width: f64 = 0.2,
    headers: []const TableHeader = EMPTY_HEADERS,

    pub static fn init(): CellLayoutState {
        return .{};
    }

    pub fn reset(*_) {
        _.last_cell_x = 0.0;
        _.last_cell_y = 0.0;
        _.last_cell_w = 0.0;
        _.last_cell_h = 0.0;
        _.last_cell_ln = 0;
        _.printing_header_row = false;
    }

    /// Initialize cell engine margins & cursor (jsPDF `cellInitialize`).
    pub fn cellInitialize(*_, x: f64, y: f64, config: TableConfig) {
        _.reset();
        _.table_x = x;
        _.table_y = y;
        _.margin_top = config.margins_top;
        _.margin_bottom = config.margins_bottom;
        _.margin_left = config.margins_left;
        _.margin_right = config.margins_right;
        _.padding = config.padding;
        _.font_size = config.font_size;
        _.header_bg = config.header_background_color;
        _.header_fg = config.header_text_color;
        _.border_color = config.border_color;
        _.border_width = config.border_width;
    }

    /// Register table header columns for automatic header repetition on page breaks.
    pub fn setTableHeaderRow(*_, headers: []const TableHeader) {
        _.headers = headers;
    }

    /// Add a new page during table/cell rendering and re-print headers if configured (jsPDF `cellAddPage`).
    pub fn cellAddPage(*_, doc: *JsPDF, col_widths: []const f64, print_headers: bool): !void {
        try doc.addPage();
        _.last_cell_x = _.table_x;
        _.last_cell_y = _.margin_top;
        _.last_cell_w = 0.0;
        _.last_cell_h = 0.0;
        if (print_headers and _.headers.len > 0) {
            try _.printHeaderRow(doc, col_widths, 0);
        }
    }

    /// Render the table header row at current Y (jsPDF `printHeaderRow`).
    pub fn printHeaderRow(*_, doc: *JsPDF, col_widths: []const f64, line_number: usize): !void {
        if (_.headers.len == 0) return;
        _.printing_header_row = true;
        defer _.printing_header_row = false;

        let cur_x = _.table_x;
        const cur_y = if (_.last_cell_h > 0.0) _.last_cell_y else _.table_y;
        const row_h = _.calculateHeaderHeight(doc, col_widths);
        _.header_row_height = row_h;

        const saved_size = doc.getFontSize();
        doc.setFontSize(_.font_size);
        * = doc.setFont("helvetica", "bold");

        let i: usize = 0;
        while (i < _.headers.len) {
            const h_col = _.headers[i];
            const w = if (i < col_widths.len) col_widths[i] else 30.0;
            const label = if (h_col.prompt.len > 0) h_col.prompt else h_col.name;
            try _.renderCellBox(doc, cur_x, cur_y, w, row_h, label, line_number, h_col.align, _.header_bg, _.header_fg);
            cur_x += w;
            i += 1;
        }

        _.last_cell_x = _.table_x;
        _.last_cell_y = cur_y + row_h;
        _.last_cell_w = 0.0;
        _.last_cell_h = row_h;
        _.last_cell_ln = line_number + 1;

        * = doc.setFont("helvetica", "normal");
        doc.setFontSize(saved_size);
    }

    /// Render a single cell at (x, y, w, h) with border, optional fill, and wrapped text (jsPDF `cell`).
    pub fn cell(
        *_,
        doc: *JsPDF,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        txt: []const u8,
        ln: usize,
        align: TextAlign,
    ): !void {
        try _.renderCellBox(doc, x, y, w, h, txt, ln, align, null, Color.black());
        _.last_cell_x = x;
        _.last_cell_y = y;
        _.last_cell_w = w;
        _.last_cell_h = h;
        _.last_cell_ln = ln;
    }

    fn renderCellBox(
        *_,
        doc: *JsPDF,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        txt: []const u8,
        ln: usize,
        align: TextAlign,
        bg_color: Color?,
        text_color: Color,
    ): !void {
        * = ln;
        try doc.setDrawColor(_.border_color);
        try doc.setLineWidth(_.border_width);

        if (bg := bg_color) {
            try doc.setFillColor(bg);
            try doc.rect(x, y, w, h, PaintStyle.FillThenStroke);
        } else {
            try doc.rect(x, y, w, h, PaintStyle.Stroke);
        }

        doc.setTextColor(text_color);
        const inner_w = @max(w - _.padding * 2.0, 1.0);
        const lines = try doc.splitTextToSize(txt, inner_w);
        defer {
            for (l of lines) unsafe { doc.alloc.free(l); }
            unsafe { doc.alloc.free(lines); }
        }

        const line_h = doc.getLineHeight() / doc.scale_factor;
        let text_x = x + _.padding;
        if (align == .Center) {
            text_x = x + w / 2.0;
        } else if (align == .Right) {
            text_x = x + w - _.padding;
        }

        let opts = TextOptions{};
        opts.align = align;
        opts.baseline = .Top;

        let idx: usize = 0;
        while (idx < lines.len) {
            const ty = y + _.padding + @as(f64, @floatFromInt(idx)) * line_h;
            try doc.text(lines[idx], text_x, ty, opts);
            idx += 1;
        }
    }

    fn calculateHeaderHeight(doc: *JsPDF, col_widths: []const f64): f64 {
        const line_h = _.font_size * doc.getLineHeightFactor() / doc.scale_factor;
        let max_lines: usize = 1;
        let i: usize = 0;
        while (i < _.headers.len) {
            const label = if (_.headers[i].prompt.len > 0) _.headers[i].prompt else _.headers[i].name;
            const w = if (i < col_widths.len) col_widths[i] else 30.0;
            const inner_w = @max(w - _.padding * 2.0, 1.0);
            const wrapped = doc.splitTextToSize(label, inner_w) catch continue;
            if (wrapped.len > max_lines) max_lines = wrapped.len;
            for (l of wrapped) unsafe { doc.alloc.free(l); }
            unsafe { doc.alloc.free(wrapped); }
            i += 1;
        }
        return @as(f64, @floatFromInt(max_lines)) * line_h + _.padding * 2.0;
    }

    /// Compute optimal column widths across header labels and all data rows (jsPDF `calculateLineHeight` / `autoSize`).
    pub static fn computeColumnWidths(
        alloc: std.mem.Allocator,
        doc: *JsPDF,
        headers: []const TableHeader,
        rows: []const []const []const u8,
        config: TableConfig,
    ): ![]f64 {
        let widths = try unsafe { alloc.alloc(f64, headers.len) };
        const saved_size = doc.getFontSize();
        doc.setFontSize(config.font_size);
        defer doc.setFontSize(saved_size);

        const usable_w = @max(doc.getPageWidth() - config.margins_left - config.margins_right, 20.0);
        const default_col_w = if (headers.len > 0) usable_w / @as(f64, @floatFromInt(headers.len)) else usable_w;

        let i: usize = 0;
        while (i < headers.len) {
            if (!config.auto_size and headers[i].width > 0.0) {
                widths[i] = headers[i].width;
            } else if (config.auto_size) {
                const label = if (headers[i].prompt.len > 0) headers[i].prompt else headers[i].name;
                let max_w = doc.getTextWidth(label) + config.padding * 2.5;
                for (row of rows) {
                    if (i < row.len) {
                        const cell_w = doc.getTextWidth(row[i]) + config.padding * 2.5;
                        if (cell_w > max_w) max_w = cell_w;
                    }
                }
                widths[i] = @max(max_w, 12.0);
            } else {
                widths[i] = default_col_w;
            }
            i += 1;
        }

        // Scale down proportionally if total exceeds usable page width
        let total_w: f64 = 0.0;
        for (w of widths) total_w += w;
        if (config.auto_size and total_w > usable_w and total_w > 0.0) {
            const ratio = usable_w / total_w;
            i = 0;
            while (i < widths.len) {
                widths[i] *= ratio;
                i += 1;
            }
        }
        return widths;
    }

    /// Render a complete multi-row, auto-paginated table (jsPDF `doc.table(x, y, data, headers, config)`).
    pub fn renderTable(
        *_,
        doc: *JsPDF,
        x: f64,
        y: f64,
        headers: []const TableHeader,
        rows: []const []const []const u8,
        config: TableConfig,
    ): !f64 {
        if (headers.len == 0) return y;
        _.cellInitialize(x, y, config);
        _.setTableHeaderRow(headers);

        const col_widths = try CellLayoutState.computeColumnWidths(doc.alloc, doc, headers, rows, config);
        defer { unsafe { doc.alloc.free(col_widths); } }

        const saved_size = doc.getFontSize();
        doc.setFontSize(config.font_size);
        defer doc.setFontSize(saved_size);

        _.last_cell_y = y;
        if (config.print_headers) {
            try _.printHeaderRow(doc, col_widths, 0);
        }

        const line_h = doc.getLineHeight() / doc.scale_factor;
        let row_idx: usize = 0;
        while (row_idx < rows.len) {
            const row = rows[row_idx];
            // Compute row height based on tallest wrapped cell
            let max_lines: usize = 1;
            let c_i: usize = 0;
            while (c_i < headers.len) {
                const cell_txt = if (c_i < row.len) row[c_i] else "";
                const inner_w = @max(col_widths[c_i] - _.padding * 2.0, 1.0);
                const wrapped = try doc.splitTextToSize(cell_txt, inner_w);
                if (wrapped.len > max_lines) max_lines = wrapped.len;
                for (l of wrapped) unsafe { doc.alloc.free(l); }
                unsafe { doc.alloc.free(wrapped); }
                c_i += 1;
            }
            const row_h = @as(f64, @floatFromInt(max_lines)) * line_h + _.padding * 2.0;

            // Check for page overflow
            const max_y = doc.getPageHeight() - _.margin_bottom;
            if (_.last_cell_y + row_h > max_y) {
                try _.cellAddPage(doc, col_widths, config.print_headers);
            }

            const bg_opt: Color? = if (row_idx % 2 == 1) config.alt_row_background_color else config.row_background_color;
            let cur_x = x;
            const cur_y = _.last_cell_y;
            c_i = 0;
            while (c_i < headers.len) {
                const cell_txt = if (c_i < row.len) row[c_i] else "";
                try _.renderCellBox(doc, cur_x, cur_y, col_widths[c_i], row_h, cell_txt, row_idx + 1, headers[c_i].align, bg_opt, Color.black());
                cur_x += col_widths[c_i];
                c_i += 1;
            }

            _.last_cell_x = x;
            _.last_cell_y = cur_y + row_h;
            _.last_cell_h = row_h;
            _.last_cell_ln = row_idx + 1;
            row_idx += 1;
        }
        return _.last_cell_y;
    }
}

const EMPTY_HEADERS_ARR: [0]TableHeader = [];
const EMPTY_HEADERS: []const TableHeader = &EMPTY_HEADERS_ARR;

/// Convenience top-level function matching `doc.table(x, y, data, headers, config)`.
pub fn renderTable(
    doc: *JsPDF,
    x: f64,
    y: f64,
    headers: []const TableHeader,
    rows: []const []const []const u8,
    config: TableConfig,
): !f64 {
    let state = CellLayoutState.init();
    return state.renderTable(doc, x, y, headers, rows, config);
}

// Display layer, structured logging, ANSI theme, table renderer, search stream formatter, and CLI-only flag checks.
// Ported from npm@12.2.3 (lib/utils/display.js, log-file.js, format.js, format-search-stream.js, output-error.js, cli-only-flag.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    LogLevel,
    OutputFormat,
    logLevelName,
    shouldLog,
} from "./types.cp";
import { SearchResultObject } from "./registry.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub const MAX_LOG_RECORDS: usize = 64;
pub const MAX_TABLE_COLS: usize = 8;
pub const MAX_TABLE_ROWS: usize = 32;

// ============================================================================
// ANSI Color Palette (mirrors npm chalk/colorize helpers)
// ============================================================================

pub const ANSI_RESET: []const u8 = "\x1b[0m";
pub const ANSI_BOLD: []const u8 = "\x1b[1m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";
pub const ANSI_RED: []const u8 = "\x1b[31m";
pub const ANSI_GREEN: []const u8 = "\x1b[32m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_BLUE: []const u8 = "\x1b[34m";
pub const ANSI_MAGENTA: []const u8 = "\x1b[35m";
pub const ANSI_CYAN: []const u8 = "\x1b[36m";

pub fn colorize(text: []const u8, ansi_code: []const u8, color_enabled: bool, out: *LongStr) {
    out.clear();
    if (color_enabled) out.append(ansi_code);
    out.append(text);
    if (color_enabled) out.append(ANSI_RESET);
}

// ============================================================================
// Display Logger (mirrors lib/utils/display.js + log-file.js)
// ============================================================================

pub struct LogRecord {
    pub seq: u32 = 0,
    pub level: LogLevel = .notice,
    pub prefix: TinyStr = TinyStr{},
    pub message: LongStr = LongStr{},
}

pub struct DisplayLogger {
    pub level: LogLevel = .notice,
    pub heading: TinyStr = TinyStr.from("npm"),
    pub color: bool = false,
    pub json_mode: bool = false,
    pub progress_enabled: bool = true,
    pub records: [MAX_LOG_RECORDS]LogRecord = std.mem.zeroes([MAX_LOG_RECORDS]LogRecord),
    pub record_count: usize = 0,
    pub next_seq: u32 = 0,
    pub stdout_buf: HugeStr = HugeStr{},
    pub stderr_buf: HugeStr = HugeStr{},

    pub static fn init(level: LogLevel): DisplayLogger {
        let d = DisplayLogger{};
        d.level = level;
        return d;
    }

    pub fn log(*_, lvl: LogLevel, prefix: []const u8, msg: []const u8) {
        _.next_seq += 1;
        if (_.record_count < MAX_LOG_RECORDS) {
            let rec = LogRecord{};
            rec.seq = _.next_seq;
            rec.level = lvl;
            rec.prefix.set(prefix);
            rec.message.set(msg);
            _.records[_.record_count] = rec;
            _.record_count += 1;
        }
        if (!shouldLog(_.level, lvl)) return;
        if (!_.stderr_buf.isEmpty()) _.stderr_buf.appendByte('\n');
        _.stderr_buf.append(_.heading.slice());
        _.stderr_buf.appendByte(' ');
        _.stderr_buf.append(logLevelName(lvl));
        if (prefix.len > 0) {
            _.stderr_buf.appendByte(' ');
            _.stderr_buf.append(prefix);
        }
        _.stderr_buf.appendByte(' ');
        _.stderr_buf.append(msg);
    }

    pub fn info(*_, prefix: []const u8, msg: []const u8) {
        _.log(.info, prefix, msg);
    }

    pub fn notice(*_, prefix: []const u8, msg: []const u8) {
        _.log(.notice, prefix, msg);
    }

    pub fn warn(*_, prefix: []const u8, msg: []const u8) {
        _.log(.warn, prefix, msg);
    }

    pub fn err(*_, prefix: []const u8, msg: []const u8) {
        _.log(.err, prefix, msg);
    }

    pub fn verbose(*_, prefix: []const u8, msg: []const u8) {
        _.log(.verbose, prefix, msg);
    }

    pub fn http(*_, method: []const u8, status: u16, url: []const u8) {
        let line = LongStr.from(method);
        line.appendByte(' ');
        line.appendU64(status);
        line.appendByte(' ');
        line.append(url);
        _.log(.http, "fetch", line.slice());
    }

    pub fn output(*_, line: []const u8) {
        if (!_.stdout_buf.isEmpty()) _.stdout_buf.appendByte('\n');
        _.stdout_buf.append(line);
    }

    pub fn countByLevel(lvl: LogLevel): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.record_count) {
            if (_.records[i].level == lvl) c += 1;
            i += 1;
        }
        return c;
    }

    /// Formats the debug log file content (`YYYY-MM-DD-debug-0.log`).
    pub fn formatDebugLog(out: *HugeStr) {
        out.clear();
        let i: usize = 0;
        while (i < _.record_count) {
            const r = _.records[i];
            if (i > 0) out.appendByte('\n');
            out.appendU64(r.seq);
            out.appendByte(' ');
            out.append(logLevelName(r.level));
            if (!r.prefix.isEmpty()) {
                out.appendByte(' ');
                out.append(r.prefix.slice());
            }
            out.appendByte(' ');
            out.append(r.message.slice());
            i += 1;
        }
    }
}

// ============================================================================
// Columnar Table Renderer (for outdated, search, token list, org ls)
// ============================================================================

pub struct TableRow {
    pub cells: [MAX_TABLE_COLS]SmallStr = std.mem.zeroes([MAX_TABLE_COLS]SmallStr),
    pub col_count: usize = 0,
}

pub struct TableBuilder {
    pub headers: TableRow = TableRow{},
    pub rows: [MAX_TABLE_ROWS]TableRow = std.mem.zeroes([MAX_TABLE_ROWS]TableRow),
    pub row_count: usize = 0,
    pub col_widths: [MAX_TABLE_COLS]usize = std.mem.zeroes([MAX_TABLE_COLS]usize),

    pub fn setHeaders(*_, cols: []const []const u8) {
        const n = if (cols.len > MAX_TABLE_COLS) MAX_TABLE_COLS else cols.len;
        _.headers.col_count = n;
        let i: usize = 0;
        while (i < n) {
            _.headers.cells[i] = SmallStr.from(cols[i]);
            if (cols[i].len > _.col_widths[i]) _.col_widths[i] = cols[i].len;
            i += 1;
        }
    }

    pub fn addRow(*_, cols: []const []const u8): bool {
        if (_.row_count >= MAX_TABLE_ROWS) return false;
        const n = if (cols.len > MAX_TABLE_COLS) MAX_TABLE_COLS else cols.len;
        let r = TableRow{};
        r.col_count = n;
        let i: usize = 0;
        while (i < n) {
            r.cells[i] = SmallStr.from(cols[i]);
            if (cols[i].len > _.col_widths[i]) _.col_widths[i] = cols[i].len;
            i += 1;
        }
        _.rows[_.row_count] = r;
        _.row_count += 1;
        return true;
    }

    pub fn render(out: *HugeStr) {
        out.clear();
        _.renderRow(_.headers, out);
        let i: usize = 0;
        while (i < _.row_count) {
            out.appendByte('\n');
            _.renderRow(_.rows[i], out);
            i += 1;
        }
    }

    fn renderRow(row: TableRow, out: *HugeStr) {
        let c: usize = 0;
        while (c < row.col_count) {
            if (c > 0) out.append("  ");
            const txt = row.cells[c].slice();
            out.append(txt);
            if (c + 1 < row.col_count and _.col_widths[c] > txt.len) {
                let pad = _.col_widths[c] - txt.len;
                while (pad > 0) {
                    out.appendByte(' ');
                    pad -= 1;
                }
            }
            c += 1;
        }
    }
}

// ============================================================================
// Search Stream Formatter (lib/utils/format-search-stream.js)
// ============================================================================

pub fn formatSearchResults(results: []const SearchResultObject, format: OutputFormat, out: *HugeStr) {
    out.clear();
    if (format == .json) {
        out.appendByte('[');
        let i: usize = 0;
        while (i < results.len) {
            if (i > 0) out.appendByte(',');
            const r = results[i];
            out.append("{\"name\":\"");
            jsonEscapeAppend(r.name.slice(), out);
            out.append("\",\"version\":\"");
            jsonEscapeAppend(r.version.slice(), out);
            out.append("\",\"description\":\"");
            jsonEscapeAppend(r.description.slice(), out);
            out.append("\"}");
            i += 1;
        }
        out.appendByte(']');
        return;
    }

    if (format == .parseable) {
        let i: usize = 0;
        while (i < results.len) {
            if (i > 0) out.appendByte('\n');
            const r = results[i];
            out.append(r.name.slice());
            out.appendByte('\t');
            out.append(r.description.slice());
            out.appendByte('\t');
            out.append(r.author.slice());
            out.appendByte('\t');
            out.append(r.date.slice());
            out.appendByte('\t');
            out.append(r.version.slice());
            i += 1;
        }
        return;
    }

    let tbl = TableBuilder{};
    const hdrs: [5][]const u8 = .{ "NAME", "DESCRIPTION", "AUTHOR", "DATE", "VERSION" };
    tbl.setHeaders(&hdrs);
    let i: usize = 0;
    while (i < results.len) {
        const r = results[i];
        const cols: [5][]const u8 = .{
            r.name.slice(),
            r.description.slice(),
            r.author.slice(),
            r.date.slice(),
            r.version.slice(),
        };
        * = tbl.addRow(&cols);
        i += 1;
    }
    tbl.render(out);
}

// ============================================================================
// CLI-Only Flag Validation (lib/utils/cli-only-flag.js)
// ============================================================================

/// Checks whether a config flag is restricted to CLI usage only (cannot be set in .npmrc).
pub fn isCliOnlyFlag(key: []const u8): bool {
    const restricted: [6][]const u8 = .{
        "dry-run", "otp", "workspace", "workspaces", "include-workspace-root", "call",
    };
    let i: usize = 0;
    while (i < restricted.len) {
        if (std.mem.eql(u8, restricted[i], key)) return true;
        i += 1;
    }
    return false;
}

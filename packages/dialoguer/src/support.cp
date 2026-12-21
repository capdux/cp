// Support modules: History, BasicHistory, Paging, Completion, Validator, PasswordValidator, Editor
// Ported from crates.io/dialoguer@0.12.1 (src/{history,paging,completion,validate,edit}.rs)

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace, startsWith, strEq } from "cap:ascii";
import { Term, TermSize } from "./term.cp";
import { PagingInfo } from "./theme.cp";

// ============================================================================
// History & BasicHistory (src/history.rs)
// ============================================================================

/// FIFO history storage supporting optional maximum entry cap and deduplication.
/// Mirrors `dialoguer::BasicHistory`.
pub struct BasicHistory {
    alloc: std.mem.Allocator,
    max_entries: usize? = null,
    entries: std.ArrayList([]u8),
    no_duplicates: bool = false,

    pub static fn new(alloc: std.mem.Allocator): BasicHistory {
        return BasicHistory{
            alloc: alloc,
            max_entries: null,
            entries: std.ArrayList([]u8).empty,
            no_duplicates: false,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i]); }
        }
        _.entries.deinit(_.alloc);
    }

    /// Limits the number of entries stored in history.
    pub fn maxEntries(val: usize): BasicHistory {
        return BasicHistory{
            alloc: _.alloc, max_entries: val, entries: _.entries, no_duplicates: _.no_duplicates,
        };
    }

    /// Prevents duplicate entries by removing any matching older entry before inserting.
    pub fn noDuplicates(val: bool): BasicHistory {
        return BasicHistory{
            alloc: _.alloc, max_entries: _.max_entries, entries: _.entries, no_duplicates: val,
        };
    }

    /// Reads the history entry at `pos` (0 = most recent), or `null` if out of bounds.
    pub fn read(pos: usize): ([]const u8)? {
        if (pos >= _.entries.items.len) return null;
        return _.entries.items[pos];
    }

    /// Inserts `val` at position 0 (most recent), applying deduplication and `max_entries` truncation.
    pub fn write(*_, val: []const u8): !void {
        if (_.no_duplicates) {
            let i: usize = 0;
            while (i < _.entries.items.len) {
                if (strEq(_.entries.items[i], val)) {
                    const removed = _.entries.orderedRemove(i);
                    unsafe { _.alloc.free(removed); }
                } else {
                    i += 1;
                }
            }
        }

        const owned = try unsafe { _.alloc.dupe(u8, val) };
        errdefer { unsafe { _.alloc.free(owned); } }
        try _.entries.insert(_.alloc, 0, owned);

        if (limit := _.max_entries) {
            while (_.entries.items.len > limit) {
                if (tail := _.entries.pop()) {
                    unsafe { _.alloc.free(tail); }
                }
            }
        }
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i]); }
        }
        _.entries.clearRetainingCapacity();
    }
}

/// Callback interface for custom history backends (mirrors `dialoguer::History`).
pub type HistoryReadFn = *const fn (ctx: (*anyopaque)?, pos: usize): ([]const u8)?;
pub type HistoryWriteFn = *const fn (ctx: (*anyopaque)?, val: []const u8): anyerror!void;

pub struct History {
    basic: (*BasicHistory)? = null,
    ctx: (*anyopaque)? = null,
    read_fn: HistoryReadFn? = null,
    write_fn: HistoryWriteFn? = null,

    pub static fn fromBasic(basic: *BasicHistory): History {
        return History{ basic: basic };
    }

    pub static fn custom(ctx: (*anyopaque)?, read_fn: HistoryReadFn, write_fn: HistoryWriteFn): History {
        return History{
            ctx: ctx,
            read_fn: read_fn,
            write_fn: write_fn,
        };
    }

    pub fn read(pos: usize): ([]const u8)? {
        if (b := _.basic) {
            return b.read(pos);
        }
        if (f := _.read_fn) {
            return f(_.ctx, pos);
        }
        return null;
    }

    pub fn write(val: []const u8): !void {
        if (b := _.basic) {
            try b.write(val);
            return;
        }
        if (f := _.write_fn) {
            try f(_.ctx, val);
        }
    }
}

// ============================================================================
// Paging (src/paging.rs)
// ============================================================================

pub const NO_SELECTION: usize = std.math.maxInt(usize);

fn computeCapacity(term_rows: u16, max_capacity: usize?): usize {
    const rows = usize(term_rows);
    let raw: usize = std.math.maxInt(usize);
    if (mc := max_capacity) {
        raw = mc;
    }
    const upper = if (rows < 3) 3 else rows;
    const clamped = if (raw < 3) 3 else if (raw > upper) upper else raw;
    return clamped - 2;
}

fn computePages(items_len: usize, capacity: usize): usize {
    if (items_len == 0 || capacity == 0) return 0;
    return (items_len + capacity - 1) / capacity;
}

/// Tracking structure for paged selection menus that automatically adapts to terminal resizes.
/// Mirrors `dialoguer::Paging`.
pub struct Paging {
    pages: usize,
    current_page: usize,
    capacity: usize,
    active: bool,
    max_capacity: usize?,
    term: *Term,
    current_term_size: TermSize,
    items_len: usize,
    activity_transition: bool,

    pub static fn new(term: *Term, items_len: usize, max_capacity: usize?): Paging {
        const term_size = term.size();
        const cap = computeCapacity(term_size.rows, max_capacity);
        const total_pages = computePages(items_len, cap);

        return Paging{
            pages: total_pages,
            current_page: 0,
            capacity: cap,
            active: total_pages > 1,
            max_capacity: max_capacity,
            term: term,
            current_term_size: term_size,
            items_len: items_len,
            activity_transition: true,
        };
    }

    pub fn updatePage(*_, cursor_pos: usize) {
        if (cursor_pos != NO_SELECTION && _.capacity > 0) {
            if (cursor_pos < _.current_page * _.capacity || cursor_pos >= (_.current_page + 1) * _.capacity) {
                _.current_page = cursor_pos / _.capacity;
            }
        }
    }

    /// Updates capacity, page count, active state, and current page based on terminal size & cursor.
    pub fn update(*_, cursor_pos: usize): !void {
        const new_term_size = _.term.size();
        if (!_.current_term_size.equals(new_term_size)) {
            _.current_term_size = new_term_size;
            _.capacity = computeCapacity(new_term_size.rows, _.max_capacity);
            _.pages = computePages(_.items_len, _.capacity);
        }

        const should_be_active = _.pages > 1;
        if (_.active == should_be_active) {
            _.activity_transition = false;
        } else {
            _.active = should_be_active;
            _.activity_transition = true;
            try _.term.clearLastLines(_.capacity);
        }

        _.updatePage(cursor_pos);
    }

    /// Returns whether the prompt header should be re-rendered on this loop iteration.
    pub fn shouldRenderPrompt(): bool {
        return _.active || _.activity_transition;
    }

    /// Returns the 1-based paging info when paging is active, or `null` otherwise.
    pub fn pagingInfo(): PagingInfo? {
        if (_.active) {
            return PagingInfo{
                current_page: _.current_page + 1,
                total_pages: _.pages,
            };
        }
        return null;
    }

    /// Navigates to the next page (wrapping around) and returns the first item index on that page.
    pub fn nextPage(*_): usize {
        if (_.pages == 0) return 0;
        if (_.current_page + 1 >= _.pages) {
            _.current_page = 0;
        } else {
            _.current_page += 1;
        }
        return _.current_page * _.capacity;
    }

    /// Navigates to the previous page (wrapping around) and returns the first item index on that page.
    pub fn previousPage(*_): usize {
        if (_.pages == 0) return 0;
        if (_.current_page == 0) {
            _.current_page = _.pages - 1;
        } else {
            _.current_page -= 1;
        }
        return _.current_page * _.capacity;
    }

    /// Returns the inclusive start index of items visible on the current page.
    pub fn pageStart(): usize {
        return _.current_page * _.capacity;
    }

    /// Returns the exclusive end index of items visible on the current page.
    pub fn pageEnd(): usize {
        const end = (_.current_page + 1) * _.capacity;
        return if (end < _.items_len) end else _.items_len;
    }
}

// ============================================================================
// Completion (src/completion.rs)
// ============================================================================

/// Callback signature for custom tab-completion providers.
pub type CompletionFn = *const fn (ctx: (*anyopaque)?, input: []const u8): ([]const u8)?;

/// Completion provider interface (mirrors `dialoguer::Completion`).
pub struct Completion {
    prefix: (*PrefixCompletion)? = null,
    ctx: (*anyopaque)? = null,
    get_fn: CompletionFn? = null,

    pub static fn custom(ctx: (*anyopaque)?, get_fn: CompletionFn): Completion {
        return Completion{ ctx: ctx, get_fn: get_fn };
    }

    pub static fn fromPrefix(provider: *PrefixCompletion): Completion {
        return Completion{ prefix: provider };
    }

    pub fn get(input: []const u8): ([]const u8)? {
        if (p := _.prefix) {
            return p.get(input);
        }
        if (f := _.get_fn) {
            return f(_.ctx, input);
        }
        return null;
    }
}

/// Convenient built-in prefix completion provider backed by a list of candidate strings.
pub struct PrefixCompletion {
    candidates: []const []const u8,

    pub static fn new(candidates: []const []const u8): PrefixCompletion {
        return PrefixCompletion{ candidates: candidates };
    }

    pub fn get(input: []const u8): ([]const u8)? {
        for (i of 0.._.candidates.len) {
            if (startsWith(_.candidates[i], input)) {
                return _.candidates[i];
            }
        }
        return null;
    }
}

// ============================================================================
// Input & Password Validation (src/validate.rs)
// ============================================================================

/// Callback returning `null` if valid, or an error message string if invalid.
pub type InputValidatorFn = *const fn (ctx: (*anyopaque)?, input: []const u8): ([]const u8)?;
pub type PasswordValidatorFn = *const fn (ctx: (*anyopaque)?, input: []const u8): ([]const u8)?;

/// Input validator wrapper (mirrors `dialoguer::InputValidator`).
pub struct Validator {
    ctx: (*anyopaque)? = null,
    validate_fn: InputValidatorFn,

    pub static fn fromFn(validate_fn: InputValidatorFn): Validator {
        return Validator{ ctx: null, validate_fn: validate_fn };
    }

    pub static fn withCtx(ctx: (*anyopaque)?, validate_fn: InputValidatorFn): Validator {
        return Validator{ ctx: ctx, validate_fn: validate_fn };
    }

    pub fn validate(input: []const u8): ([]const u8)? {
        return _.validate_fn(_.ctx, input);
    }
}

/// Password validator wrapper (mirrors `dialoguer::PasswordValidator`).
pub struct PasswordValidator {
    ctx: (*anyopaque)? = null,
    validate_fn: PasswordValidatorFn,

    pub static fn fromFn(validate_fn: PasswordValidatorFn): PasswordValidator {
        return PasswordValidator{ ctx: null, validate_fn: validate_fn };
    }

    pub static fn withCtx(ctx: (*anyopaque)?, validate_fn: PasswordValidatorFn): PasswordValidator {
        return PasswordValidator{ ctx: ctx, validate_fn: validate_fn };
    }

    pub fn validate(input: []const u8): ([]const u8)? {
        return _.validate_fn(_.ctx, input);
    }
}

// ============================================================================
// External Editor (src/edit.rs)
// ============================================================================

/// Launches an external editor (or a test hook) to edit a temporary file containing a string.
/// Mirrors `dialoguer::Editor`.
pub struct Editor {
    editor_cmd: []const u8,
    file_extension: []const u8,
    require_save_flag: bool,
    trim_newlines_flag: bool,

    pub static fn new(): Editor {
        return Editor.default();
    }

    pub static fn default(): Editor {
        let default_editor: []const u8 = "vi";
        if (v := std.c.getenv("VISUAL")) {
            const s = std.mem.span(v);
            if (s.len > 0) default_editor = s;
        } else if (e := std.c.getenv("EDITOR")) {
            const s = std.mem.span(e);
            if (s.len > 0) default_editor = s;
        }

        return Editor{
            editor_cmd: default_editor,
            file_extension: ".txt",
            require_save_flag: true,
            trim_newlines_flag: true,
        };
    }

    /// Sets a specific editor executable command string (may include arguments).
    pub fn executable(*_, val: []const u8): *Editor {
        _.editor_cmd = val;
        return _;
    }

    /// Sets the temporary file extension (default `".txt"`).
    pub fn extension(*_, val: []const u8): *Editor {
        _.file_extension = val;
        return _;
    }

    /// Enables or disables requiring the file to be saved/modified before returning text.
    pub fn requireSave(*_, val: bool): *Editor {
        _.require_save_flag = val;
        return _;
    }

    /// Enables or disables stripping trailing `\r` and `\n` characters (default `true`).
    pub fn trimNewlines(*_, val: bool): *Editor {
        _.trim_newlines_flag = val;
        return _;
    }

    pub fn editorCommand(): []const u8 {
        return _.editor_cmd;
    }

    pub fn fileExtension(): []const u8 {
        return _.file_extension;
    }

    /// Launches the configured external editor on a temporary file seeded with `initial`.
    /// Returns `null` if `require_save` is true and the file was not modified, otherwise
    /// returns an allocated string with the edited contents.
    pub fn edit(alloc: std.mem.Allocator, initial: []const u8): !([]u8)? {
        const pid = std.c.getpid();
        const tmp_path = try std.fmt.allocPrintSentinel(alloc, "/tmp/edit-{d}{s}", .{ pid, _.file_extension }, 0);
        defer { unsafe { alloc.free(tmp_path); } }

        // Write initial content via POSIX open/write/close
        const wfd = std.c.open(tmp_path.ptr, std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true }, @as(std.c.mode_t, 0o600));
        if (wfd < 0) return error.IoError;
        {
            defer * = std.c.close(wfd);
            let written: usize = 0;
            while (written < initial.len) {
                const rem = initial[written..initial.len];
                const n = std.c.write(wfd, rem.ptr, rem.len);
                if (n < 0) return error.IoError;
                if (n == 0) break;
                written += @as(usize, @intCast(n));
            }
        }
        defer * = std.c.unlink(tmp_path.ptr);

        // Invoke editor via POSIX shell command
        const cmd_line = try std.fmt.allocPrintSentinel(alloc, "{s} '{s}'", .{ _.editor_cmd, tmp_path }, 0);
        defer { unsafe { alloc.free(cmd_line); } }
        const rc = std.c.system(cmd_line.ptr);
        if (rc != 0) return error.EditorFailed;

        // Read back edited file
        const rfd = std.c.open(tmp_path.ptr, std.c.O{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
        if (rfd < 0) return error.IoError;
        defer * = std.c.close(rfd);

        let raw_buf = OwnedBytes.init(alloc);
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = std.c.read(rfd, &chunk, chunk.len);
            if (n < 0) return error.IoError;
            if (n == 0) break;
            const got: usize = @intCast(n);
            try raw_buf.appendSlice(chunk[0..got]);
        }

        if (_.require_save_flag && strEq(raw_buf.items, initial)) {
            raw_buf.deinit();
            return null;
        }

        if (_.trim_newlines_flag) {
            const trimmed = trimTrailingNewlines(raw_buf.items);
            raw_buf.shrinkRetainingCapacity(trimmed.len);
        }
        return try raw_buf.toOwnedSlice();
    }

    /// Deterministic offline helper for unit-testing editor behavior without spawning a subprocess.
    pub fn editSimulated(
        alloc: std.mem.Allocator,
        initial: []const u8,
        replacement: ([]const u8)?,
        was_saved: bool,
    ): !([]u8)? {
        if (_.require_save_flag && !was_saved) {
            return null;
        }
        let source: []const u8 = initial;
        if (rep := replacement) {
            source = rep;
        }
        const result_slice = if (_.trim_newlines_flag) trimTrailingNewlines(source) else source;
        return try unsafe { alloc.dupe(u8, result_slice) };
    }
}

/// Strips trailing `\n` and `\r` bytes from `s`.
pub fn trimTrailingNewlines(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && (s[end - 1] == '\n' || s[end - 1] == '\r')) {
        end -= 1;
    }
    return s[0..end];
}

/// Minimal POSIX shell-word splitter supporting single quotes, double quotes, and backslash escapes.
pub fn splitShellWords(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList([]u8) {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (i of 0..out.items.len) {
            unsafe { alloc.free(out.items[i]); }
        }
        out.deinit(alloc);
    }

    let cur = std.ArrayList(u8).empty;
    defer cur.deinit(alloc);
    let in_single = false;
    let in_double = false;
    let has_token = false;
    let i: usize = 0;

    while (i < input.len) {
        const ch = input[i];
        if (in_single) {
            if (ch == '\'') {
                in_single = false;
            } else {
                try cur.append(alloc, ch);
            }
            i += 1;
            continue;
        }
        if (in_double) {
            if (ch == '"') {
                in_double = false;
                i += 1;
            } else if (ch == '\\' && i + 1 < input.len) {
                try cur.append(alloc, input[i + 1]);
                i += 2;
            } else {
                try cur.append(alloc, ch);
                i += 1;
            }
            continue;
        }

        if (isSpace(ch)) {
            if (has_token) {
                const tok = try cur.toOwnedSlice(alloc);
                try out.append(alloc, tok);
                has_token = false;
            }
            i += 1;
        } else if (ch == '\'') {
            in_single = true;
            has_token = true;
            i += 1;
        } else if (ch == '"') {
            in_double = true;
            has_token = true;
            i += 1;
        } else if (ch == '\\' && i + 1 < input.len) {
            try cur.append(alloc, input[i + 1]);
            has_token = true;
            i += 2;
        } else {
            try cur.append(alloc, ch);
            has_token = true;
            i += 1;
        }
    }

    if (has_token) {
        const tok = try cur.toOwnedSlice(alloc);
        try out.append(alloc, tok);
    }

    return out;
}

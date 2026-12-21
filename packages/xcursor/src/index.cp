// Source: crates.io/xcursor@0.3.12 (https://github.com/esposm03/xcursor-rs, MIT) | Upstream LOC: 597 -> CP LOC: 675 (113.1%)
//
// X11 Cursor Theme resolver & XCursor binary file format parser.
// Ported from Rust `xcursor` v0.3.12 (`src/lib.rs` and `src/parser.rs`).
// Reuses `cap:bin` (`readU32LE`, `bytesEq`) and `cap:sys` (`stat`, `kindFromMode`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { stat as sysStat, kindFromMode } from "cap:sys";

export {
    MAX_IMAGE_BYTES,
    MAX_PREALLOC_BYTES,
    READ_CHUNK_BYTES,
    MAX_INITIAL_IMAGES,
    XCURSOR_MAGIC,
    CHUNK_TYPE_COMMENT,
    CHUNK_TYPE_IMAGE,
    COMMENT_HEADER_SIZE,
    IMAGE_HEADER_SIZE,
    COMMENT_VERSION,
    IMAGE_VERSION,
    COMMENT_SUBTYPE_COPYRIGHT,
    COMMENT_SUBTYPE_LICENSE,
    COMMENT_SUBTYPE_OTHER,
    MAX_IMAGE_DIM,
    MAX_COMMENT_LENGTH,
    XcursorError,
    FileHeader,
    Toc,
    CommentChunk,
    Image,
    CursorReader,
    parseHeader,
    parseToc,
    rgbaToArgb,
    parseImg,
    parseComment,
    parseXcursorStream,
    parseXcursor,
    parseXcursorComments,
    freeImages,
    freeComments,
} from "./parser";

/// The on-disk format of a cursor within a theme directory.
pub enum CursorFormat: u8 {
    xcursor,
    scalable,

    pub fn subdir(): []const u8 {
        switch (_) {
            .xcursor => return "cursors",
            .scalable => return "cursors_scalable",
        }
    }

    pub fn matches(path: []const u8): bool {
        const meta = sysStat(path) catch return false;
        const kind = kindFromMode(meta.mode);
        switch (_) {
            .xcursor => return kind == .file,
            .scalable => return kind == .directory,
        }
    }
}

/// Result of resolving a cursor icon together with its theme inheritance depth.
pub struct IconWithDepth {
    path: []u8,
    depth: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }
}

/// Environment variables controlling XDG / XCursor theme search paths.
pub struct SearchPathsEnvironment {
    home: ([]const u8)? = null,
    xcursor_path: ([]const u8)? = null,
    xdg_data_home: ([]const u8)? = null,
    xdg_data_dirs: ([]const u8)? = null,

    pub static fn get(): SearchPathsEnvironment {
        return SearchPathsEnvironment {
            home: getNonEmptyEnv("HOME"),
            xcursor_path: getNonEmptyEnv("XCURSOR_PATH"),
            xdg_data_home: getNonEmptyEnv("XDG_DATA_HOME"),
            xdg_data_dirs: getNonEmptyEnv("XDG_DATA_DIRS"),
        };
    }
}

fn getNonEmptyEnv(name: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(name) orelse return null;
    const slice = std.mem.span(raw);
    if (slice.len == 0) return null;
    return slice;
}

fn joinTwo(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ![]u8 {
    if (a.len == 0) return unsafe { alloc.dupe(u8, b) };
    if (b.len == 0) return unsafe { alloc.dupe(u8, a) };
    if (a[a.len - 1] == '/') return std.fmt.allocPrint(alloc, "{s}{s}", .{ a, b });
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ a, b });
}

fn joinThree(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): ![]u8 {
    const ab = try joinTwo(alloc, a, b);
    defer { unsafe { alloc.free(ab); } }
    return joinTwo(alloc, ab, c);
}

fn isDirPath(path: []const u8): bool {
    const meta = sysStat(path) catch return false;
    return kindFromMode(meta.mode) == .directory;
}

/// Replace leading `~` with `home_dir`. Returns `null` if `home_dir` is `null`.
pub fn expandHomeDir(alloc: std.mem.Allocator, path: []const u8, home_dir: ([]const u8)?): !([]u8)? {
    if (std.mem.eql(u8, path, "~")) {
        const home = home_dir orelse return null;
        return try unsafe { alloc.dupe(u8, home) };
    }
    if (std.mem.startsWith(u8, path, "~/")) {
        const home = home_dir orelse return null;
        return try joinTwo(alloc, home, path[2..]);
    }
    return try unsafe { alloc.dupe(u8, path) };
}

/// Compute the ordered list of theme search directories per the XDG Icon Theme spec.
pub fn themeSearchPaths(alloc: std.mem.Allocator, environment: SearchPathsEnvironment): ![][]u8 {
    let paths = std.ArrayList([]u8).empty;
    errdefer {
        for (p of paths.items) unsafe { alloc.free(p); }
        paths.deinit(alloc);
    }

    if (xcursor_path := environment.xcursor_path) {
        let it = std.mem.splitScalar(u8, xcursor_path, ':');
        while (entry := it.next()) {
            if (entry.len == 0) continue;
            if (expanded := try expandHomeDir(alloc, entry, environment.home)) {
                try paths.append(alloc, expanded);
            }
        }
        return paths.toOwnedSlice(alloc);
    }

    if (xdg_data_home := environment.xdg_data_home) {
        if (base := try expandHomeDir(alloc, xdg_data_home, environment.home)) {
            defer { unsafe { alloc.free(base); } }
            try paths.append(alloc, try joinTwo(alloc, base, "icons"));
        }
    } else if (home_dir := environment.home) {
        try paths.append(alloc, try joinTwo(alloc, home_dir, ".local/share/icons"));
    }

    if (home_dir := environment.home) {
        try paths.append(alloc, try joinTwo(alloc, home_dir, ".icons"));
    }

    if (xdg_data_dirs := environment.xdg_data_dirs) {
        let it = std.mem.splitScalar(u8, xdg_data_dirs, ':');
        while (entry := it.next()) {
            if (entry.len == 0) continue;
            if (base := try expandHomeDir(alloc, entry, environment.home)) {
                defer { unsafe { alloc.free(base); } }
                try paths.append(alloc, try joinTwo(alloc, base, "icons"));
            }
        }
    } else {
        try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/local/share/icons") });
        try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/share/icons") });
    }

    try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/share/pixmaps") });
    if (home_dir := environment.home) {
        try paths.append(alloc, try joinTwo(alloc, home_dir, ".cursors"));
    }
    try paths.append(alloc, try unsafe { alloc.dupe(u8, "/usr/share/cursors/xorg-x11") });
    return paths.toOwnedSlice(alloc);
}

/// Free a search path slice returned by `themeSearchPaths`.
pub fn freeSearchPaths(alloc: std.mem.Allocator, paths: [][]u8) {
    for (p of paths) unsafe { alloc.free(p); }
    unsafe { alloc.free(paths); }
}

fn isXcursorSpaceOrSep(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n' or ch == ';' or ch == ',';
}

/// Parse an `index.theme` file body and return its first `Inherits` value.
pub fn parseTheme(alloc: std.mem.Allocator, content: []const u8): !([]u8)? {
    const pattern = "Inherits";
    let it = std.mem.splitScalar(u8, content, '\n');
    while (raw_line := it.next()) {
        const line = if (raw_line.len > 0 and raw_line[raw_line.len - 1] == '\r')
            raw_line[0..raw_line.len - 1]
        else
            raw_line;

        if (!std.mem.startsWith(u8, line, pattern)) continue;
        let idx: usize = pattern.len;
        while (idx < line.len and (line[idx] == ' ' or line[idx] == '\t')) idx += 1;
        if (idx >= line.len or line[idx] != '=') continue;
        idx += 1;
        while (idx < line.len and isXcursorSpaceOrSep(line[idx])) idx += 1;
        const start = idx;
        while (idx < line.len and !isXcursorSpaceOrSep(line[idx])) idx += 1;
        if (idx > start) return try unsafe { alloc.dupe(u8, line[start..idx]) };
    }
    return null;
}

/// Read an `index.theme` file from disk and return its `Inherits` value.
pub fn themeInherits(alloc: std.mem.Allocator, file_path: []const u8): ([]u8)? {
    const path_z = alloc.dupeSentinel(u8, file_path, 0) catch return null;
    defer { unsafe { alloc.free(path_z); } }

    const fd = std.c.open(path_z, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return null;
    defer * = std.c.close(fd);

    let buf = OwnedBytes.init(alloc);
    let tmp: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &tmp, tmp.len);
        if (n <= 0) break;
        buf.appendSlice(tmp[0..@intCast(n)]) catch return null;
        if (buf.items.len > 256 * 1024) break;
    }
    return parseTheme(alloc, buf.items) catch null;
}

const ThemeDirEntry = struct {
    dir: []u8,
    inherits: ([]u8)?,
};

fn collectThemeEntries(
    alloc: std.mem.Allocator,
    name: []const u8,
    search_paths: []const []u8,
): ![]ThemeDirEntry {
    let entries = std.ArrayList(ThemeDirEntry).empty;
    errdefer {
        for (e of entries.items) {
            unsafe { alloc.free(e.dir); }
            if (inh := e.inherits) unsafe { alloc.free(inh); }
        }
        entries.deinit(alloc);
    }

    for (sp of search_paths) {
        const theme_dir = try joinTwo(alloc, sp, name);
        if (isDirPath(theme_dir)) {
            const index_path = try joinTwo(alloc, theme_dir, "index.theme");
            defer { unsafe { alloc.free(index_path); } }
            let inh = themeInherits(alloc, index_path);
            if (inh == null and !std.mem.eql(u8, name, "default")) {
                inh = try unsafe { alloc.dupe(u8, "default") };
            }
            try entries.append(alloc, ThemeDirEntry { dir: theme_dir, inherits: inh });
        } else {
            unsafe { alloc.free(theme_dir); }
        }
    }
    return entries.toOwnedSlice(alloc);
}

fn freeThemeEntries(alloc: std.mem.Allocator, entries: []ThemeDirEntry) {
    for (e of entries) {
        unsafe { alloc.free(e.dir); }
        if (inh := e.inherits) unsafe { alloc.free(inh); }
    }
    unsafe { alloc.free(entries); }
}

/// A resolved X11 cursor theme capable of loading raster and scalable icons.
pub struct CursorTheme {
    name: []u8,
    entries: []ThemeDirEntry,
    search_paths: [][]u8,

    pub static fn load(alloc: std.mem.Allocator, name: []const u8): !CursorTheme {
        const paths = try themeSearchPaths(alloc, SearchPathsEnvironment.get());
        return loadWithSearchPaths(alloc, name, paths);
    }

    pub static fn loadWithSearchPaths(
        alloc: std.mem.Allocator,
        name: []const u8,
        search_paths: [][]u8,
    ): !CursorTheme {
        const entries = try collectThemeEntries(alloc, name, search_paths);
        return CursorTheme {
            name: try unsafe { alloc.dupe(u8, name) },
            entries: entries,
            search_paths: search_paths,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        freeThemeEntries(alloc, _.entries);
        freeSearchPaths(alloc, _.search_paths);
    }

    pub fn loadIcon(alloc: std.mem.Allocator, icon_name: []const u8): !([]u8)? {
        if (res := try _.loadIconWithDepth(alloc, icon_name)) return res.path;
        return null;
    }

    pub fn loadIconWithDepth(alloc: std.mem.Allocator, icon_name: []const u8): !IconWithDepth? {
        return _.loadFormatWithDepth(alloc, icon_name, .xcursor);
    }

    pub fn loadScalable(alloc: std.mem.Allocator, icon_name: []const u8): !([]u8)? {
        if (res := try _.loadScalableWithDepth(alloc, icon_name)) return res.path;
        return null;
    }

    pub fn loadScalableWithDepth(alloc: std.mem.Allocator, icon_name: []const u8): !IconWithDepth? {
        return _.loadFormatWithDepth(alloc, icon_name, .scalable);
    }

    fn loadFormatWithDepth(
        alloc: std.mem.Allocator,
        icon_name: []const u8,
        format: CursorFormat,
    ): !IconWithDepth? {
        let walked = std.StringHashMap(void).init(alloc);
        defer {
            let kit = walked.keyIterator();
            while (k := kit.next()) unsafe { alloc.free(k.*); }
            walked.deinit();
        }
        return loadFromTheme(alloc, _.name, _.entries, icon_name, format, _.search_paths, &walked);
    }
}

fn loadFromTheme(
    alloc: std.mem.Allocator,
    theme_name: []const u8,
    entries: []const ThemeDirEntry,
    icon_name: []const u8,
    format: CursorFormat,
    search_paths: []const []u8,
    walked: *std.StringHashMap(void),
): !IconWithDepth? {
    for (entry of entries) {
        const candidate = try joinThree(alloc, entry.dir, format.subdir(), icon_name);
        if (format.matches(candidate)) {
            return IconWithDepth { path: candidate, depth: 0 };
        }
        unsafe { alloc.free(candidate); }
    }

    if (!walked.contains(theme_name)) {
        try walked.put(try unsafe { alloc.dupe(u8, theme_name) }, {});
    }

    for (entry of entries) {
        const inh = entry.inherits orelse continue;
        if (walked.contains(inh)) continue;

        const sub_entries = try collectThemeEntries(alloc, inh, search_paths);
        defer freeThemeEntries(alloc, sub_entries);
        if (found := try loadFromTheme(alloc, inh, sub_entries, icon_name, format, search_paths, walked)) {
            return IconWithDepth { path: found.path, depth: found.depth + 1 };
        }
    }
    return null;
}

// Source: npm/launch-editor@2.14.2 (https://github.com/vitejs/launch-editor, MIT) | Upstream LOC: 541 -> CP LOC: 595 (110.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, trim, eqIgnoreCase } from "cap:ascii";
import { startsWithBytes, endsWithBytes } from "cap:bin";

pub error LaunchEditorError {
    UncPathNotSupported,
    LineBreakInArg,
    PercentSignInArg,
    EditorNotFound,
    EditorExitedWithError,
    SpawnFailed,
    OutOfMemory,
}

pub struct EditorMapping {
    pub process_name: []const u8,
    pub command: []const u8,
}

pub const COMMON_EDITORS_LINUX: [28]EditorMapping = [
    EditorMapping{ process_name: "atom", command: "atom" },
    EditorMapping{ process_name: "Brackets", command: "brackets" },
    EditorMapping{ process_name: "code-insiders", command: "code-insiders" },
    EditorMapping{ process_name: "code", command: "code" },
    EditorMapping{ process_name: "vscodium", command: "vscodium" },
    EditorMapping{ process_name: "codium", command: "codium" },
    EditorMapping{ process_name: "cursor", command: "cursor" },
    EditorMapping{ process_name: "trae", command: "trae" },
    EditorMapping{ process_name: "antigravity", command: "antigravity" },
    EditorMapping{ process_name: "emacs", command: "emacs" },
    EditorMapping{ process_name: "gvim", command: "gvim" },
    EditorMapping{ process_name: "idea", command: "idea" },
    EditorMapping{ process_name: "idea.sh", command: "idea" },
    EditorMapping{ process_name: "phpstorm", command: "phpstorm" },
    EditorMapping{ process_name: "phpstorm.sh", command: "phpstorm" },
    EditorMapping{ process_name: "pycharm", command: "pycharm" },
    EditorMapping{ process_name: "pycharm.sh", command: "pycharm" },
    EditorMapping{ process_name: "rubymine", command: "rubymine" },
    EditorMapping{ process_name: "rubymine.sh", command: "rubymine" },
    EditorMapping{ process_name: "sublime_text", command: "subl" },
    EditorMapping{ process_name: "vim", command: "vim" },
    EditorMapping{ process_name: "webstorm", command: "webstorm" },
    EditorMapping{ process_name: "webstorm.sh", command: "webstorm" },
    EditorMapping{ process_name: "goland", command: "goland" },
    EditorMapping{ process_name: "goland.sh", command: "goland" },
    EditorMapping{ process_name: "rider", command: "rider" },
    EditorMapping{ process_name: "rider.sh", command: "rider" },
    EditorMapping{ process_name: "zed", command: "zed" },
];

pub const COMMON_EDITORS_MACOS: [29]EditorMapping = [
    EditorMapping{ process_name: "/Applications/Atom.app/Contents/MacOS/Atom", command: "atom" },
    EditorMapping{ process_name: "/Applications/Atom Beta.app/Contents/MacOS/Atom Beta", command: "/Applications/Atom Beta.app/Contents/MacOS/Atom Beta" },
    EditorMapping{ process_name: "/Applications/Brackets.app/Contents/MacOS/Brackets", command: "brackets" },
    EditorMapping{ process_name: "/Applications/Sublime Text.app/Contents/MacOS/Sublime Text", command: "/Applications/Sublime Text.app/Contents/SharedSupport/bin/subl" },
    EditorMapping{ process_name: "/Applications/Sublime Text.app/Contents/MacOS/sublime_text", command: "/Applications/Sublime Text.app/Contents/SharedSupport/bin/subl" },
    EditorMapping{ process_name: "/Applications/Sublime Text 2.app/Contents/MacOS/Sublime Text 2", command: "/Applications/Sublime Text 2.app/Contents/SharedSupport/bin/subl" },
    EditorMapping{ process_name: "/Applications/Sublime Text Dev.app/Contents/MacOS/Sublime Text", command: "/Applications/Sublime Text Dev.app/Contents/SharedSupport/bin/subl" },
    EditorMapping{ process_name: "/Applications/Visual Studio Code.app/Contents/MacOS/Code", command: "code" },
    EditorMapping{ process_name: "/Applications/Visual Studio Code.app/Contents/MacOS/Electron", command: "code" },
    EditorMapping{ process_name: "/Applications/Visual Studio Code - Insiders.app/Contents/MacOS/Code - Insiders", command: "code-insiders" },
    EditorMapping{ process_name: "/Applications/Visual Studio Code - Insiders.app/Contents/MacOS/Electron", command: "code-insiders" },
    EditorMapping{ process_name: "/Applications/VSCodium.app/Contents/MacOS/Electron", command: "codium" },
    EditorMapping{ process_name: "/Applications/Cursor.app/Contents/MacOS/Cursor", command: "cursor" },
    EditorMapping{ process_name: "/Applications/Trae.app/Contents/MacOS/Electron", command: "trae" },
    EditorMapping{ process_name: "/Applications/Antigravity.app/Contents/MacOS/Electron", command: "antigravity" },
    EditorMapping{ process_name: "/Applications/AppCode.app/Contents/MacOS/appcode", command: "/Applications/AppCode.app/Contents/MacOS/appcode" },
    EditorMapping{ process_name: "/Applications/CLion.app/Contents/MacOS/clion", command: "/Applications/CLion.app/Contents/MacOS/clion" },
    EditorMapping{ process_name: "/Applications/IntelliJ IDEA.app/Contents/MacOS/idea", command: "/Applications/IntelliJ IDEA.app/Contents/MacOS/idea" },
    EditorMapping{ process_name: "/Applications/IntelliJ IDEA Ultimate.app/Contents/MacOS/idea", command: "/Applications/IntelliJ IDEA Ultimate.app/Contents/MacOS/idea" },
    EditorMapping{ process_name: "/Applications/IntelliJ IDEA Community Edition.app/Contents/MacOS/idea", command: "/Applications/IntelliJ IDEA Community Edition.app/Contents/MacOS/idea" },
    EditorMapping{ process_name: "/Applications/PhpStorm.app/Contents/MacOS/phpstorm", command: "/Applications/PhpStorm.app/Contents/MacOS/phpstorm" },
    EditorMapping{ process_name: "/Applications/PyCharm.app/Contents/MacOS/pycharm", command: "/Applications/PyCharm.app/Contents/MacOS/pycharm" },
    EditorMapping{ process_name: "/Applications/PyCharm CE.app/Contents/MacOS/pycharm", command: "/Applications/PyCharm CE.app/Contents/MacOS/pycharm" },
    EditorMapping{ process_name: "/Applications/RubyMine.app/Contents/MacOS/rubymine", command: "/Applications/RubyMine.app/Contents/MacOS/rubymine" },
    EditorMapping{ process_name: "/Applications/WebStorm.app/Contents/MacOS/webstorm", command: "/Applications/WebStorm.app/Contents/MacOS/webstorm" },
    EditorMapping{ process_name: "/Applications/MacVim.app/Contents/MacOS/MacVim", command: "mvim" },
    EditorMapping{ process_name: "/Applications/GoLand.app/Contents/MacOS/goland", command: "/Applications/GoLand.app/Contents/MacOS/goland" },
    EditorMapping{ process_name: "/Applications/Rider.app/Contents/MacOS/rider", command: "/Applications/Rider.app/Contents/MacOS/rider" },
    EditorMapping{ process_name: "/Applications/Zed.app/Contents/MacOS/zed", command: "zed" },
];

pub const COMMON_EDITORS_WIN: [27][]const u8 = [
    "Brackets.exe",
    "Code.exe",
    "Code - Insiders.exe",
    "VSCodium.exe",
    "Cursor.exe",
    "atom.exe",
    "sublime_text.exe",
    "notepad++.exe",
    "clion.exe",
    "clion64.exe",
    "idea.exe",
    "idea64.exe",
    "phpstorm.exe",
    "phpstorm64.exe",
    "pycharm.exe",
    "pycharm64.exe",
    "rubymine.exe",
    "rubymine64.exe",
    "webstorm.exe",
    "webstorm64.exe",
    "goland.exe",
    "goland64.exe",
    "rider.exe",
    "rider64.exe",
    "Trae.exe",
    "zed.exe",
    "Antigravity.exe",
];

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(key)) {
        const s = std.mem.span(ptr);
        if (s.len > 0) return s;
    }
    return null;
}

// ============================================================================
// parse-file.js: Parse file[:line[:column]] and file:// URLs
// ============================================================================

pub struct ParsedFile {
    pub file_name: []u8,
    pub line_number: ([]u8)? = null,
    pub column_number: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.file_name.len > 0) unsafe { alloc.free(_.file_name); }
        if (ln := _.line_number) unsafe { alloc.free(ln); }
        if (cn := _.column_number) unsafe { alloc.free(cn); }
        _.file_name = "";
        _.line_number = null;
        _.column_number = null;
    }
}

fn allDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

pub fn parseFile(alloc: std.mem.Allocator, raw_input: []const u8): ParsedFile!LaunchEditorError {
    let file = raw_input;
    if (startsWithBytes(file, "file://")) {
        file = file[7..];
        if (startsWithBytes(file, "localhost/")) {
            file = file[9..];
        }
    }

    let base_end = file.len;
    let line_slice: ([]const u8)? = null;
    let col_slice: ([]const u8)? = null;

    if (last_colon := std.mem.lastIndexOfScalar(u8, file, ':')) {
        const tail1 = file[last_colon + 1 ..];
        if (allDigits(tail1)) {
            const before1 = file[0..last_colon];
            if (prev_colon := std.mem.lastIndexOfScalar(u8, before1, ':')) {
                const mid = before1[prev_colon + 1 ..];
                if (allDigits(mid)) {
                    base_end = prev_colon;
                    line_slice = mid;
                    col_slice = tail1;
                } else {
                    base_end = last_colon;
                    line_slice = tail1;
                }
            } else {
                base_end = last_colon;
                line_slice = tail1;
            }
        }
    }

    const unresolved = file[0..base_end];
    const resolved = if (unresolved.len == 0)
        (unsafe { alloc.alloc(u8, 0) } catch return LaunchEditorError.OutOfMemory)
    else
        (std.fs.path.resolve(alloc, &.{unresolved}) catch return LaunchEditorError.OutOfMemory);
    errdefer { unsafe { alloc.free(resolved); } }

    const owned_line: ([]u8)? = if (ls := line_slice) (unsafe { alloc.dupe(u8, ls) } catch return LaunchEditorError.OutOfMemory) else null;
    errdefer if (ol := owned_line) unsafe { alloc.free(ol); }
    const owned_col: ([]u8)? = if (cs := col_slice) (unsafe { alloc.dupe(u8, cs) } catch return LaunchEditorError.OutOfMemory) else null;

    return ParsedFile{
        file_name: resolved,
        line_number: owned_line,
        column_number: owned_col,
    };
}

// ============================================================================
// construct-windows-launch-command.js: CMD.exe safe escaping & quoting
// ============================================================================

fn isCmdSpecial(c: u8): bool {
    return c == '&' || c == '|' || c == '<' || c == '>' || c == ',' || c == ';' || c == '=' || c == '^';
}

pub fn escapeCmdArgs(alloc: std.mem.Allocator, cmd_arg: []const u8): ([]u8)!LaunchEditorError {
    let out = OwnedBytes.init(alloc);
    for (i of 0..cmd_arg.len) {
        const c = cmd_arg[i];
        if (isCmdSpecial(c)) {
            out.appendByte('^') catch return LaunchEditorError.OutOfMemory;
        }
        out.appendByte(c) catch return LaunchEditorError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return LaunchEditorError.OutOfMemory;
}

pub fn doubleQuoteIfNeeded(alloc: std.mem.Allocator, s: []const u8): ([]u8)!LaunchEditorError {
    if (std.mem.indexOfScalar(u8, s, '^') != null) {
        return std.fmt.allocPrint(alloc, "^\"{s}^\"", .{s}) catch return LaunchEditorError.OutOfMemory;
    }
    if (std.mem.indexOfScalar(u8, s, ' ') != null) {
        return std.fmt.allocPrint(alloc, "\"{s}\"", .{s}) catch return LaunchEditorError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, s) } catch return LaunchEditorError.OutOfMemory;
}

pub fn constructWindowsLaunchCommand(
    alloc: std.mem.Allocator,
    editor: []const u8,
    args: []const []const u8,
): ([]u8)!LaunchEditorError {
    for (i of 0..args.len) {
        const arg = args[i];
        for (j of 0..arg.len) {
            if (arg[j] == '\r' || arg[j] == '\n') {
                return LaunchEditorError.LineBreakInArg;
            }
            if (arg[j] == '%') {
                return LaunchEditorError.PercentSignInArg;
            }
        }
    }

    let out = OwnedBytes.init(alloc);

    const quoted_editor = try doubleQuoteIfNeeded(alloc, editor);
    defer { unsafe { alloc.free(quoted_editor); } }
    out.appendSlice(quoted_editor) catch return LaunchEditorError.OutOfMemory;

    for (i of 0..args.len) {
        out.appendByte(' ') catch return LaunchEditorError.OutOfMemory;
        const escaped = try escapeCmdArgs(alloc, args[i]);
        defer { unsafe { alloc.free(escaped); } }
        const quoted = try doubleQuoteIfNeeded(alloc, escaped);
        defer { unsafe { alloc.free(quoted); } }
        out.appendSlice(quoted) catch return LaunchEditorError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return LaunchEditorError.OutOfMemory;
}

// ============================================================================
// get-args.js: Editor-specific CLI argument formatting
// ============================================================================

fn stripWindowsExeSuffix(name: []const u8): []const u8 {
    if (name.len >= 4) {
        const ext = name[name.len - 4 ..];
        if (eqIgnoreCase(ext, ".exe") || eqIgnoreCase(ext, ".cmd") || eqIgnoreCase(ext, ".bat")) {
            return name[0 .. name.len - 4];
        }
    }
    return name;
}

fn editorBasenameOf(editor: []const u8): []const u8 {
    let start: usize = 0;
    for (i of 0..editor.len) {
        if (editor[i] == '/' || editor[i] == '\\') {
            start = (i as usize) + 1;
        }
    }
    return stripWindowsExeSuffix(editor[start..]);
}

fn isColonStyleEditor(name: []const u8): bool {
    return std.mem.eql(u8, name, "atom") || std.mem.eql(u8, name, "Atom") ||
        std.mem.eql(u8, name, "Atom Beta") || std.mem.eql(u8, name, "subl") ||
        std.mem.eql(u8, name, "sublime") || std.mem.eql(u8, name, "sublime_text") ||
        std.mem.eql(u8, name, "wstorm") || std.mem.eql(u8, name, "charm") ||
        std.mem.eql(u8, name, "zed");
}

fn isVscodeStyleEditor(name: []const u8): bool {
    return std.mem.eql(u8, name, "code") || std.mem.eql(u8, name, "Code") ||
        std.mem.eql(u8, name, "code-insiders") || std.mem.eql(u8, name, "Code - Insiders") ||
        std.mem.eql(u8, name, "codium") || std.mem.eql(u8, name, "trae") ||
        std.mem.eql(u8, name, "antigravity") || std.mem.eql(u8, name, "cursor") ||
        std.mem.eql(u8, name, "vscodium") || std.mem.eql(u8, name, "VSCodium");
}

fn isJetbrainsEditor(name: []const u8): bool {
    return std.mem.eql(u8, name, "appcode") || std.mem.eql(u8, name, "clion") ||
        std.mem.eql(u8, name, "clion64") || std.mem.eql(u8, name, "idea") ||
        std.mem.eql(u8, name, "idea64") || std.mem.eql(u8, name, "phpstorm") ||
        std.mem.eql(u8, name, "phpstorm64") || std.mem.eql(u8, name, "pycharm") ||
        std.mem.eql(u8, name, "pycharm64") || std.mem.eql(u8, name, "rubymine") ||
        std.mem.eql(u8, name, "rubymine64") || std.mem.eql(u8, name, "webstorm") ||
        std.mem.eql(u8, name, "webstorm64") || std.mem.eql(u8, name, "goland") ||
        std.mem.eql(u8, name, "goland64") || std.mem.eql(u8, name, "rider") ||
        std.mem.eql(u8, name, "rider64");
}

fn pushOwnedArg(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8), s: []const u8): void!LaunchEditorError {
    const owned = unsafe { alloc.dupe(u8, s) } catch return LaunchEditorError.OutOfMemory;
    list.append(alloc, owned) catch {
        unsafe { alloc.free(owned); }
        return LaunchEditorError.OutOfMemory;
    };
}

pub fn freeStringSlice(alloc: std.mem.Allocator, items: [][]u8) {
    for (i of 0..items.len) {
        unsafe { alloc.free(items[i]); }
    }
    unsafe { alloc.free(items); }
}

pub fn getArgumentsForFile(
    alloc: std.mem.Allocator,
    editor: []const u8,
    raw_file_name: []const u8,
    line_number: ([]const u8)?,
    column_number: ([]const u8)?,
): ([][]u8)!LaunchEditorError {
    const file_name = std.fs.path.resolve(alloc, &.{raw_file_name}) catch return LaunchEditorError.OutOfMemory;
    defer { unsafe { alloc.free(file_name); } }

    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { alloc.free(out.items[i]); }
        out.deinit(alloc);
    }

    const line = line_number orelse {
        try pushOwnedArg(alloc, &out, file_name);
        return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
    };
    const col = column_number orelse "1";
    const base = editorBasenameOf(editor);

    if (isColonStyleEditor(base)) {
        const spec = std.fmt.allocPrint(alloc, "{s}:{s}:{s}", .{ file_name, line, col }) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, spec) catch { unsafe { alloc.free(spec); } return LaunchEditorError.OutOfMemory; };
    } else if (std.mem.eql(u8, base, "notepad++")) {
        const a1 = std.fmt.allocPrint(alloc, "-n{s}", .{line}) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, a1) catch { unsafe { alloc.free(a1); } return LaunchEditorError.OutOfMemory; };
        const a2 = std.fmt.allocPrint(alloc, "-c{s}", .{col}) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, a2) catch { unsafe { alloc.free(a2); } return LaunchEditorError.OutOfMemory; };
        try pushOwnedArg(alloc, &out, file_name);
    } else if (std.mem.eql(u8, base, "vim") || std.mem.eql(u8, base, "mvim")) {
        const a1 = std.fmt.allocPrint(alloc, "+call cursor({s}, {s})", .{ line, col }) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, a1) catch { unsafe { alloc.free(a1); } return LaunchEditorError.OutOfMemory; };
        try pushOwnedArg(alloc, &out, file_name);
    } else if (std.mem.eql(u8, base, "joe") || std.mem.eql(u8, base, "gvim")) {
        const a1 = std.fmt.allocPrint(alloc, "+{s}", .{line}) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, a1) catch { unsafe { alloc.free(a1); } return LaunchEditorError.OutOfMemory; };
        try pushOwnedArg(alloc, &out, file_name);
    } else if (std.mem.eql(u8, base, "emacs") || std.mem.eql(u8, base, "emacsclient")) {
        const a1 = std.fmt.allocPrint(alloc, "+{s}:{s}", .{ line, col }) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, a1) catch { unsafe { alloc.free(a1); } return LaunchEditorError.OutOfMemory; };
        try pushOwnedArg(alloc, &out, file_name);
    } else if (std.mem.eql(u8, base, "rmate") || std.mem.eql(u8, base, "mate") || std.mem.eql(u8, base, "mine")) {
        try pushOwnedArg(alloc, &out, "--line");
        try pushOwnedArg(alloc, &out, line);
        try pushOwnedArg(alloc, &out, file_name);
    } else if (isVscodeStyleEditor(base)) {
        try pushOwnedArg(alloc, &out, "-r");
        try pushOwnedArg(alloc, &out, "-g");
        const spec = std.fmt.allocPrint(alloc, "{s}:{s}:{s}", .{ file_name, line, col }) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, spec) catch { unsafe { alloc.free(spec); } return LaunchEditorError.OutOfMemory; };
    } else if (isJetbrainsEditor(base)) {
        try pushOwnedArg(alloc, &out, "--line");
        try pushOwnedArg(alloc, &out, line);
        try pushOwnedArg(alloc, &out, "--column");
        try pushOwnedArg(alloc, &out, col);
        try pushOwnedArg(alloc, &out, file_name);
    } else if (getEnvSlice("LAUNCH_EDITOR") != null) {
        try pushOwnedArg(alloc, &out, file_name);
        try pushOwnedArg(alloc, &out, line);
        try pushOwnedArg(alloc, &out, col);
    } else {
        try pushOwnedArg(alloc, &out, file_name);
    }
    return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
}

// ============================================================================
// guess.js: Detect running editor on Linux / macOS / Windows
// ============================================================================

pub fn getEditorFromMacProcesses(output: []const u8): ([]const u8)? {
    for (i of 0..COMMON_EDITORS_MACOS.len) {
        const entry = COMMON_EDITORS_MACOS[i];
        let it = std.mem.splitScalar(u8, output, '\n');
        while (proc := it.next()) {
            if (std.mem.eql(u8, proc, entry.process_name)) {
                return entry.command;
            }
        }
        const without_apps = if (startsWithBytes(entry.process_name, "/Applications"))
            entry.process_name[13..]
        else
            entry.process_name;
        if (std.mem.indexOf(u8, output, without_apps) != null) {
            if (!std.mem.eql(u8, entry.process_name, entry.command)) {
                return entry.command;
            }
            let it2 = std.mem.splitScalar(u8, output, '\n');
            while (proc := it2.next()) {
                if (endsWithBytes(proc, without_apps)) {
                    return proc;
                }
            }
        }
    }
    return null;
}

pub fn getEditorFromWindowsProcesses(output: []const u8): ([]const u8)? {
    let it = std.mem.splitSequence(u8, output, "\r\n");
    while (raw_line := it.next()) {
        const full_path = trim(raw_line);
        if (full_path.len == 0) continue;
        let base_start: usize = 0;
        for (j of 0..full_path.len) {
            if (full_path[j] == '\\' || full_path[j] == '/') {
                base_start = (j as usize) + 1;
            }
        }
        const short_name = full_path[base_start..];
        for (k of 0..COMMON_EDITORS_WIN.len) {
            if (std.mem.eql(u8, short_name, COMMON_EDITORS_WIN[k])) {
                return full_path;
            }
        }
    }
    return null;
}

pub fn getEditorFromLinuxProcesses(output: []const u8): ([]const u8)? {
    for (i of 0..COMMON_EDITORS_LINUX.len) {
        if (std.mem.indexOf(u8, output, COMMON_EDITORS_LINUX[i].process_name) != null) {
            return COMMON_EDITORS_LINUX[i].command;
        }
    }
    return null;
}

pub fn shellQuoteParse(alloc: std.mem.Allocator, input: []const u8): ([][]u8)!LaunchEditorError {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { alloc.free(out.items[i]); }
        out.deinit(alloc);
    }
    let cur: std.ArrayListUnmanaged(u8) = .empty;
    defer cur.deinit(alloc);

    let in_single = false;
    let in_double = false;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        if (c == '\\' && !in_single && i + 1 < input.len) {
            i += 1;
            cur.append(alloc, input[i]) catch return LaunchEditorError.OutOfMemory;
        } else if (c == '\'' && !in_double) {
            in_single = !in_single;
        } else if (c == '"' && !in_single) {
            in_double = !in_double;
        } else if ((c == ' ' || c == '\t') && !in_single && !in_double) {
            if (cur.items.len > 0) {
                const owned = cur.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
                out.append(alloc, owned) catch { unsafe { alloc.free(owned); } return LaunchEditorError.OutOfMemory; };
            }
        } else {
            cur.append(alloc, c) catch return LaunchEditorError.OutOfMemory;
        }
    }
    if (cur.items.len > 0) {
        const owned = cur.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
        out.append(alloc, owned) catch { unsafe { alloc.free(owned); } return LaunchEditorError.OutOfMemory; };
    }
    return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
}

pub fn guessEditor(alloc: std.mem.Allocator, specified_editor: ([]const u8)?): ([][]u8)!LaunchEditorError {
    if (spec := specified_editor) {
        if (spec.len > 0) {
            return shellQuoteParse(alloc, spec);
        }
    }
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..out.items.len) unsafe { alloc.free(out.items[i]); }
        out.deinit(alloc);
    }
    if (le := getEnvSlice("LAUNCH_EDITOR")) {
        try pushOwnedArg(alloc, &out, le);
        return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
    }

    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const ps_argv: [5][]const u8 = [ "ps", "x", "--no-heading", "-o", "comm" ];
    if (res := std.process.run(alloc, io, .{ .argv = &ps_argv }) catch null) {
        defer { unsafe { alloc.free(res.stdout); } }
        defer { unsafe { alloc.free(res.stderr); } }
        if (found := getEditorFromLinuxProcesses(res.stdout)) {
            try pushOwnedArg(alloc, &out, found);
            return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
        }
    }

    if (vis := getEnvSlice("VISUAL")) {
        try pushOwnedArg(alloc, &out, vis);
    } else if (ed := getEnvSlice("EDITOR")) {
        try pushOwnedArg(alloc, &out, ed);
    }
    return out.toOwnedSlice(alloc) catch return LaunchEditorError.OutOfMemory;
}

// ============================================================================
// index.js: Main launchEditor entry point
// ============================================================================

pub fn isTerminalEditor(editor: []const u8): bool {
    return std.mem.eql(u8, editor, "vim") ||
        std.mem.eql(u8, editor, "emacs") ||
        std.mem.eql(u8, editor, "nano");
}

pub fn launchEditor(alloc: std.mem.Allocator, file: []const u8, specified_editor: ([]const u8)?): i32!LaunchEditorError {
    let parsed = try parseFile(alloc, file);
    defer parsed.deinit(alloc);

    const builtin = @import("builtin");
    if (builtin.os.tag == .windows && startsWithBytes(parsed.file_name, "\\\\")) {
        return LaunchEditorError.UncPathNotSupported;
    }

    const io_check = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.cwd().access(io_check, parsed.file_name, .{}) catch {
        return 0;
    };

    const guessed = try guessEditor(alloc, specified_editor);
    defer freeStringSlice(alloc, guessed);
    if (guessed.len == 0) {
        return LaunchEditorError.EditorNotFound;
    }

    const editor = guessed[0];
    const extra_args = try getArgumentsForFile(alloc, editor, parsed.file_name, parsed.line_number, parsed.column_number);
    defer freeStringSlice(alloc, extra_args);

    let argv = unsafe { alloc.alloc([]const u8, guessed.len + extra_args.len) } catch return LaunchEditorError.OutOfMemory;
    defer { unsafe { alloc.free(argv); } }
    for (i of 0..guessed.len) {
        argv[i] = guessed[i];
    }
    for (i of 0..extra_args.len) {
        argv[guessed.len + (i as usize)] = extra_args[i];
    }

    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const res = std.process.run(alloc, io, .{ .argv = argv }) catch {
        return LaunchEditorError.SpawnFailed;
    };
    defer { unsafe { alloc.free(res.stdout); } }
    defer { unsafe { alloc.free(res.stderr); } }

    return switch (res.term) {
        .exited => |code| if (code == 0) (0 as i32) else return LaunchEditorError.EditorExitedWithError,
        else => LaunchEditorError.EditorExitedWithError,
    };
}

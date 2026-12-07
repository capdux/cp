// Source: npm/help-me@5.0.0 (https://github.com/mcollina/help-me, MIT) | Upstream LOC: 134 -> CP LOC: 159 (118.7%)
const std = @import("std");
import { endsWith, isAlnum, strEq } from "cap:ascii";
import { DirIterator, readFile, write, FD } from "cap:sys";

pub const DEFAULT_EXT: []const u8 = ".txt";
pub const DEFAULT_HELP: []const u8 = "help";
pub const HelpMeError = error { MissingDir, NotADirectory, NoSuchHelpFile, OutOfMemory, IoError };

pub struct HelpMeOptions {
    pub dir: []const u8 = "",
    pub ext: []const u8 = DEFAULT_EXT,
    pub help_name: []const u8 = DEFAULT_HELP,
    pub platform: []const u8 = "linux",
}

pub struct HelpFileEntry {
    pub file: []u8, pub relative: []u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) { alloc.free(_.file); alloc.free(_.relative); }
}

pub fn isDirectory(path: []const u8): bool {
    if (path.len == 0) return false;
    let it = DirIterator.open(path) catch return false;
    it.close();
    return true;
}

/// Matches `relative` against `args.map(a => a + '[a-zA-Z0-9]*').join('[ /]+')`.
pub fn matchHelpPattern(relative: []const u8, args: []const []const u8): bool {
    if (args.len == 0) return true;
    for (start of 0..relative.len) { if (matchFrom(relative, @intCast(start), args, 0)) return true; }
    return false;
}

fn matchFrom(s: []const u8, pos: usize, args: []const []const u8, arg_idx: usize): bool {
    const arg = args[arg_idx];
    if (pos + arg.len > s.len || !std.mem.eql(u8, s[pos .. pos + arg.len], arg)) return false;
    const after_arg = pos + arg.len;
    let max_alnum = after_arg;
    while (max_alnum < s.len && isAlnum(s[max_alnum])) { max_alnum += 1; }
    if (arg_idx + 1 == args.len) return true;
    let cur = max_alnum;
    while (true) {
        if (cur < s.len && (s[cur] == ' ' || s[cur] == '/')) {
            let sep_end = cur;
            while (sep_end < s.len && (s[sep_end] == ' ' || s[sep_end] == '/')) {
                sep_end += 1;
                if (matchFrom(s, sep_end, args, arg_idx + 1)) return true;
            }
        }
        if (cur == after_arg) break;
        cur -= 1;
    }
    return false;
}

fn normalizeDir(alloc: std.mem.Allocator, dir: []const u8, platform: []const u8): HelpMeError![]u8 {
    let out = alloc.dupe(u8, dir) catch return HelpMeError.OutOfMemory;
    if (strEq(platform, "win32")) { for (i of 0..out.len) { if (out[i] == '\\') out[i] = '/'; } }
    return out;
}

pub struct HelpMe {
    pub dir: []const u8, pub ext: []const u8, pub help_name: []const u8, pub platform: []const u8,

    pub static fn init(opts: HelpMeOptions): HelpMeError!HelpMe {
        if (opts.dir.len == 0) return HelpMeError.MissingDir;
        if (!isDirectory(opts.dir)) return HelpMeError.NotADirectory;
        return HelpMe { dir: opts.dir, ext: if (opts.ext.len > 0) opts.ext else DEFAULT_EXT, help_name: if (opts.help_name.len > 0) opts.help_name else DEFAULT_HELP, platform: opts.platform };
    }

    pub fn createOutput(alloc: std.mem.Allocator, args: []const []const u8): HelpMeError![]u8 {
        const default_args: [1][]const u8 = [_.help_name];
        const eff_args = if (args.len == 0) default_args[0..1] else args;
        const norm_dir = try normalizeDir(alloc, _.dir, _.platform);
        defer alloc.free(norm_dir);
        let it = DirIterator.open(norm_dir) catch return HelpMeError.IoError;
        defer it.close();

        let matches: std.ArrayListUnmanaged(HelpFileEntry) = .empty;
        defer { for (i of 0..matches.items.len) { matches.items[i].deinit(alloc); } matches.deinit(alloc); }

        while (entry := it.next() catch return HelpMeError.IoError) {
            if (!endsWith(entry.name, _.ext) || !matchHelpPattern(entry.name, eff_args)) continue;
            const parts: [2][]const u8 = [norm_dir, entry.name];
            const full = std.fs.path.join(alloc, &parts) catch return HelpMeError.OutOfMemory;
            errdefer alloc.free(full);
            const rel = alloc.dupe(u8, entry.name) catch return HelpMeError.OutOfMemory;
            errdefer alloc.free(rel);
            matches.append(alloc, HelpFileEntry { file: full, relative: rel }) catch return HelpMeError.OutOfMemory;
        }
        if (matches.items.len == 0) return HelpMeError.NoSuchHelpFile;

        let chosen_idx: usize = 0;
        if (matches.items.len > 1) {
            const exact_name = std.fmt.allocPrint(alloc, "{s}{s}", .{ eff_args[0], _.ext }) catch return HelpMeError.OutOfMemory;
            defer alloc.free(exact_name);
            let found_exact: usize? = null;
            for (i of 0..matches.items.len) { if (strEq(matches.items[i].relative, exact_name)) { found_exact = @intCast(i); break; } }
            if (idx := found_exact) {
                chosen_idx = idx;
            } else {
                let buf: std.ArrayListUnmanaged(u8) = .empty;
                errdefer buf.deinit(alloc);
                const hdr = std.fmt.allocPrint(alloc, "There are {d} help pages that matches the given request, please disambiguate:\n", .{matches.items.len}) catch return HelpMeError.OutOfMemory;
                defer alloc.free(hdr);
                buf.appendSlice(alloc, hdr) catch return HelpMeError.OutOfMemory;
                for (m of matches.items) {
                    buf.appendSlice(alloc, "  * ") catch return HelpMeError.OutOfMemory;
                    buf.appendSlice(alloc, m.relative[0 .. m.relative.len - _.ext.len]) catch return HelpMeError.OutOfMemory;
                    buf.append(alloc, '\n') catch return HelpMeError.OutOfMemory;
                }
                return buf.toOwnedSlice(alloc) catch return HelpMeError.OutOfMemory;
            }
        }
        return readFile(alloc, matches.items[chosen_idx].file) catch return HelpMeError.IoError;
    }

    pub fn createOutputFromStr(alloc: std.mem.Allocator, arg_str: []const u8): HelpMeError![]u8 {
        if (arg_str.len == 0) { const empty: [0][]const u8 = []; return _.createOutput(alloc, empty[0..0]); }
        let parts: std.ArrayListUnmanaged([]const u8) = .empty;
        defer parts.deinit(alloc);
        let it = std.mem.splitScalar(u8, arg_str, ' ');
        while (tok := it.next()) { parts.append(alloc, tok) catch return HelpMeError.OutOfMemory; }
        return _.createOutput(alloc, parts.items);
    }

    pub fn toString(alloc: std.mem.Allocator, args: []const []const u8): HelpMeError![]u8 {
        return _.createOutput(alloc, args) catch |e| {
            if (e != HelpMeError.NoSuchHelpFile) return e;
            let buf: std.ArrayListUnmanaged(u8) = .empty;
            errdefer buf.deinit(alloc);
            buf.appendSlice(alloc, "no such help file: ") catch return HelpMeError.OutOfMemory;
            for (i of 0..args.len) {
                if (i > 0) buf.append(alloc, ' ') catch return HelpMeError.OutOfMemory;
                buf.appendSlice(alloc, args[i]) catch return HelpMeError.OutOfMemory;
            }
            buf.appendSlice(alloc, ".\n\n") catch return HelpMeError.OutOfMemory;
            const empty: [0][]const u8 = [];
            if (fallback := _.createOutput(alloc, empty[0..0]) catch null) {
                defer alloc.free(fallback);
                buf.appendSlice(alloc, fallback) catch return HelpMeError.OutOfMemory;
            }
            return buf.toOwnedSlice(alloc) catch return HelpMeError.OutOfMemory;
        };
    }

    pub fn toStdout(alloc: std.mem.Allocator, args: []const []const u8): HelpMeError!void {
        const text = try _.toString(alloc, args);
        defer alloc.free(text);
        * = write(FD.stdout, text) catch return HelpMeError.IoError;
    }
}

pub fn helpMe(opts: HelpMeOptions): HelpMeError!HelpMe { return HelpMe.init(opts); }
pub fn help(alloc: std.mem.Allocator, opts: HelpMeOptions, args: []const []const u8): HelpMeError![]u8 {
    return (try HelpMe.init(opts)).toString(alloc, args);
}

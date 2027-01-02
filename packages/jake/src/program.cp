import { OptDef, ParsedArgs, ArgParser, EnvAssignment } from "./parseargs.cp";
import { ParsedPrereq, parsePrereqName } from "./task.cp";
import { ManagedVec, OwnedBytes } from "cap:col";
const std = @import("std");

pub const JAKE_VERSION: []const u8 = "13.0.3";

pub const AVAILABLE_OPTS: [13]OptDef = [
    OptDef{ full: "jakefile", abbr: "f", expect_value: true },
    OptDef{ full: "quiet", abbr: "q", expect_value: false },
    OptDef{ full: "directory", abbr: "C", expect_value: true },
    OptDef{ full: "always-make", abbr: "B", expect_value: false },
    OptDef{ full: "tasks", abbr: "T", expect_value: false, allow_value: true },
    OptDef{ full: "ls", abbr: "ls", expect_value: false, allow_value: true },
    OptDef{ full: "trace", abbr: "t", expect_value: false },
    OptDef{ full: "help", abbr: "h", expect_value: false },
    OptDef{ full: "version", abbr: "V", expect_value: false },
    OptDef{ full: "allow-rejection", abbr: "ar", expect_value: false },
    OptDef{ full: "jakelibdir", abbr: "J", expect_value: true },
    OptDef{ full: "autocomplete-no-abbreviations", abbr: "", expect_value: false },
    OptDef{ full: "autocomplete-tasks", abbr: "", expect_value: false },
];

pub struct ProgramOptions {
    pub jakefile: []u8 = "",
    pub directory: []u8 = "",
    pub jakelibdir: []u8 = "",
    pub tasks_filter: []u8 = "",
    pub list_tasks: bool = false,
    pub quiet: bool = false,
    pub always_make: bool = false,
    pub trace: bool = false,
    pub help: bool = false,
    pub version: bool = false,
    pub allow_rejection: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.jakefile.len > 0) unsafe { allocator.free(_.jakefile); }
        if (_.directory.len > 0) unsafe { allocator.free(_.directory); }
        if (_.jakelibdir.len > 0) unsafe { allocator.free(_.jakelibdir); }
        if (_.tasks_filter.len > 0) unsafe { allocator.free(_.tasks_filter); }
    }
}

pub struct Program {
    pub opts: ProgramOptions = ProgramOptions{},
    pub task_names: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub env_vars: ManagedVec<EnvAssignment> = ManagedVec<EnvAssignment>.init(std.heap.page_allocator),

    pub static fn init(): Program {
        return Program{
            opts: ProgramOptions{},
            task_names: ManagedVec<[]u8>.init(std.heap.page_allocator),
            env_vars: ManagedVec<EnvAssignment>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.opts.deinit(allocator);
        for (t of _.task_names.items) unsafe { allocator.free(t); }
        _.task_names.deinit();
        for (e of _.env_vars.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.value); }
        }
        _.env_vars.deinit();
    }

    pub fn parseArgs(*_, allocator: std.mem.Allocator, argv: []const []const u8): !void {
        const parser = ArgParser.init(&AVAILABLE_OPTS);
        let parsed = try parser.parse(allocator, argv);
        defer parsed.deinit(allocator);

        if (jf := parsed.getOpt("jakefile")) {
            if (_.opts.jakefile.len > 0) unsafe { allocator.free(_.opts.jakefile); }
            _.opts.jakefile = try unsafe { allocator.dupe(u8, jf) };
        }
        if (dir := parsed.getOpt("directory")) {
            if (_.opts.directory.len > 0) unsafe { allocator.free(_.opts.directory); }
            _.opts.directory = try unsafe { allocator.dupe(u8, dir) };
        }
        if (jlib := parsed.getOpt("jakelibdir")) {
            if (_.opts.jakelibdir.len > 0) unsafe { allocator.free(_.opts.jakelibdir); }
            _.opts.jakelibdir = try unsafe { allocator.dupe(u8, jlib) };
        }
        if (parsed.hasOpt("tasks") || parsed.hasOpt("ls")) {
            _.opts.list_tasks = true;
            const filter = parsed.getOpt("tasks") orelse (parsed.getOpt("ls") orelse "");
            if (filter.len > 0 && !std.mem.eql(u8, filter, "true")) {
                if (_.opts.tasks_filter.len > 0) unsafe { allocator.free(_.opts.tasks_filter); }
                _.opts.tasks_filter = try unsafe { allocator.dupe(u8, filter) };
            }
        }
        _.opts.quiet = parsed.hasOpt("quiet");
        _.opts.always_make = parsed.hasOpt("always-make");
        _.opts.trace = parsed.hasOpt("trace");
        _.opts.help = parsed.hasOpt("help");
        _.opts.version = parsed.hasOpt("version");
        _.opts.allow_rejection = parsed.hasOpt("allow-rejection");

        if (_.task_names.buf.len == 0) _.task_names.alloc = allocator;
        if (_.env_vars.buf.len == 0) _.env_vars.alloc = allocator;
        for (t of parsed.task_names.items) {
            try _.task_names.push(try unsafe { allocator.dupe(u8, t) });
        }
        if (_.task_names.items.len == 0) {
            try _.task_names.push(try unsafe { allocator.dupe(u8, "default") });
        }
        for (ev of parsed.env_vars.items) {
            try _.env_vars.push(EnvAssignment{
                key: try unsafe { allocator.dupe(u8, ev.key) },
                value: try unsafe { allocator.dupe(u8, ev.value) },
            });
        }
    }

    pub fn formatVersion(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}\n", .{JAKE_VERSION});
    }

    pub fn formatHelp(allocator: std.mem.Allocator): ![]u8 {
        let out = try OwnedBytes.fromSlice(allocator,
            "Usage: jake [options ...] [env variables ...] target\n" ++
            "Options:\n" ++
            "  -f, --jakefile FILE        Use FILE as the Jakefile\n" ++
            "  -C, --directory DIRECTORY  Change to DIRECTORY before running tasks\n" ++
            "  -q, --quiet                Do not log messages to standard output\n" ++
            "  -B, --always-make          Unconditionally make all targets\n" ++
            "  -T, --tasks [PATTERN]      Display the tasks with descriptions matching PATTERN\n" ++
            "  -J, --jakelibdir DIR       Auto-import any .jake files in DIR\n" ++
            "  -t, --trace                Enable full backtrace\n" ++
            "  -h, --help                 Display this help message\n" ++
            "  -V, --version              Display the Jake version\n"
        );
        return try out.toOwnedSlice();
    }

    /// Return task names matching prefix `cur` for shell tab-completion.
    pub fn autocompletions(allocator: std.mem.Allocator, all_tasks: []const []const u8, cur: []const u8): ![][]u8 {
        let out = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (s of out.items) unsafe { allocator.free(s); }
            out.deinit();
        }
        for (t of all_tasks) {
            if (cur.len == 0 || std.mem.startsWith(u8, t, cur)) {
                try out.push(try unsafe { allocator.dupe(u8, t) });
            }
        }
        return try out.toOwnedSlice();
    }
}

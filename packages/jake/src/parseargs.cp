import { JakeError } from "./logger.cp";
import { ManagedVec } from "cap:col";
const std = @import("std");

pub struct OptDef {
    pub full: []const u8 = "",
    pub abbr: []const u8 = "",
    pub expect_value: bool = false,
    pub allow_value: bool = false,
}

pub struct ParsedOpt {
    pub name: []u8 = "",
    pub value: []u8 = "",
    pub is_flag: bool = false,
}

pub struct EnvAssignment {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct ParsedArgs {
    pub opts: ManagedVec<ParsedOpt> = ManagedVec<ParsedOpt>.init(std.heap.page_allocator),
    pub task_names: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub env_vars: ManagedVec<EnvAssignment> = ManagedVec<EnvAssignment>.init(std.heap.page_allocator),

    pub static fn init(): ParsedArgs {
        return ParsedArgs{
            opts: ManagedVec<ParsedOpt>.init(std.heap.page_allocator),
            task_names: ManagedVec<[]u8>.init(std.heap.page_allocator),
            env_vars: ManagedVec<EnvAssignment>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (o of _.opts.items) {
            unsafe { allocator.free(o.name); }
            unsafe { allocator.free(o.value); }
        }
        _.opts.deinit();
        for (t of _.task_names.items) unsafe { allocator.free(t); }
        _.task_names.deinit();
        for (e of _.env_vars.items) {
            unsafe { allocator.free(e.key); }
            unsafe { allocator.free(e.value); }
        }
        _.env_vars.deinit();
    }

    pub fn getOpt(name: []const u8): ([]const u8)? {
        for (o of _.opts.items) {
            if (std.mem.eql(u8, o.name, name)) return o.value;
        }
        return null;
    }

    pub fn hasOpt(name: []const u8): bool {
        for (o of _.opts.items) {
            if (std.mem.eql(u8, o.name, name)) return true;
        }
        return false;
    }

    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (e of _.env_vars.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn setOpt(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8, is_flag: bool): !void {
        if (_.opts.buf.len == 0) _.opts.alloc = allocator;
        for (i of 0.._.opts.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.opts.items[idx].name, name)) {
                unsafe { allocator.free(_.opts.items[idx].value); }
                _.opts.items[idx].value = try unsafe { allocator.dupe(u8, value) };
                _.opts.items[idx].is_flag = is_flag;
                return;
            }
        }
        const n = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(n); } }
        const v = try unsafe { allocator.dupe(u8, value) };
        try _.opts.push(ParsedOpt{ name: n, value: v, is_flag: is_flag });
    }
}

pub fn isOpt(arg: []const u8): bool {
    return arg.len >= 2 && arg[0] == '-';
}

pub fn removeOptPrefix(opt: []const u8): []const u8 {
    if (std.mem.startsWith(u8, opt, "--")) return opt[2..];
    if (std.mem.startsWith(u8, opt, "-")) return opt[1..];
    return opt;
}

pub struct ArgParser {
    pub defs: []const OptDef = [],

    pub static fn init(defs: []const OptDef): ArgParser {
        return ArgParser{ defs: defs };
    }

    fn findDef(raw_name: []const u8): OptDef? {
        for (d of _.defs) {
            if (d.full.len > 0 && std.mem.eql(u8, d.full, raw_name)) return d;
            if (d.abbr.len > 0 && std.mem.eql(u8, d.abbr, raw_name)) return d;
        }
        return null;
    }

    /// Parse Jake CLI arguments into options, environment assignments (`FOO=bar`), and task invocations.
    pub fn parse(allocator: std.mem.Allocator, args: []const []const u8): !ParsedArgs {
        let res = ParsedArgs.init();
        res.opts.alloc = allocator;
        res.task_names.alloc = allocator;
        res.env_vars.alloc = allocator;
        errdefer res.deinit(allocator);

        let i: usize = 0;
        while (i < args.len) {
            const arg = args[i];
            if (isOpt(arg)) {
                const stripped = removeOptPrefix(arg);
                // Handle --key=value or -k=value
                if (eq := std.mem.indexOfScalar(u8, stripped, '=')) {
                    const key = stripped[0..eq];
                    const val = stripped[eq + 1 ..];
                    const canonical = if (d := _.findDef(key)) (if (d.full.len > 0) d.full else key) else key;
                    try res.setOpt(allocator, canonical, val, false);
                } else if (d := _.findDef(stripped)) {
                    const canonical = if (d.full.len > 0) d.full else stripped;
                    if (d.expect_value) {
                        if (i + 1 >= args.len) return JakeError.InvalidArgument;
                        i += 1;
                        try res.setOpt(allocator, canonical, args[i], false);
                    } else if (d.allow_value && i + 1 < args.len && !isOpt(args[i + 1]) && std.mem.indexOfScalar(u8, args[i + 1], '=') == null) {
                        i += 1;
                        try res.setOpt(allocator, canonical, args[i], false);
                    } else {
                        try res.setOpt(allocator, canonical, "true", true);
                    }
                } else {
                    // Unknown flag: record as boolean flag
                    try res.setOpt(allocator, stripped, "true", true);
                }
            } else if (eq := std.mem.indexOfScalar(u8, arg, '=')) {
                // Environment variable assignment KEY=VAL (not inside task[arg=val])
                const bracket = std.mem.indexOfScalar(u8, arg, '[');
                if (bracket == null || eq < bracket.?) {
                    const k = try unsafe { allocator.dupe(u8, arg[0..eq]) };
                    errdefer { unsafe { allocator.free(k); } }
                    const v = try unsafe { allocator.dupe(u8, arg[eq + 1 ..]) };
                    try res.env_vars.push(EnvAssignment{ key: k, value: v });
                } else {
                    try res.task_names.push(try unsafe { allocator.dupe(u8, arg) });
                }
            } else {
                try res.task_names.push(try unsafe { allocator.dupe(u8, arg) });
            }
            i += 1;
        }
        return res;
    }
}

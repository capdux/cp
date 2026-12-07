// Source: npm/dashdash@2.0.0 (https://github.com/trentm/node-dashdash, MIT) | Upstream LOC: 1123 -> CP LOC: 1108 (98.7%)
const std = @import("std");
export {
    DashdashError,
    OptionTypeKind,
    OptionTypeInfo,
    OptValKind,
    OptVal,
    OptionSpec,
    EnvEntry,
    ValueSource,
    OrderItem,
    ParsedOptEntry,
    ParsedOpts,
    ParserConfig,
    ParseInputs,
    HelpConfig,
    BashCompletionArgs,
    getOptionTypeInfo,
    optionTypeFromName,
    optionKeyFromName,
    parseBool,
    parseString,
    parseNumber,
    parseInteger,
    parsePositiveInteger,
    parseDate,
} from "./types.cp";

import {
    DashdashError,
    OptionTypeKind,
    OptionTypeInfo,
    OptValKind,
    OptVal,
    OptionSpec,
    EnvEntry,
    ValueSource,
    OrderItem,
    ParsedOptEntry,
    ParsedOpts,
    ParserConfig,
    ParseInputs,
    HelpConfig,
    BashCompletionArgs,
    getOptionTypeInfo,
    optionKeyFromName,
    parseBool,
    parseString,
    parseNumber,
    parseInteger,
    parsePositiveInteger,
    parseDate,
} from "./types.cp";

/// Wrap text on whitespace to `width` columns without breaking single long tokens.
pub fn textwrap(allocator: std.mem.Allocator, input: []const u8, width: usize): ![][]u8 {
    let lines: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (ln of lines.items) allocator.free(ln);
        lines.deinit(allocator);
    }
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    if (trimmed.len == 0) {
        try lines.append(allocator, try allocator.dupe(u8, ""));
        return lines.toOwnedSlice(allocator);
    }

    let cur: std.ArrayListUnmanaged(u8) = .empty;
    defer cur.deinit(allocator);

    let it = std.mem.tokenizeAny(u8, trimmed, " \t\r\n");
    while (word := it.next()) {
        const needed = cur.items.len + word.len + (if (cur.items.len > 0) @as(usize, 1) else @as(usize, 0));
        if (needed > width and cur.items.len > 0) {
            try lines.append(allocator, try allocator.dupe(u8, cur.items));
            cur.clearRetainingCapacity();
        }
        if (cur.items.len > 0) try cur.append(allocator, ' ');
        try cur.appendSlice(allocator, word);
    }
    try lines.append(allocator, try allocator.dupe(u8, cur.items));
    return lines.toOwnedSlice(allocator);
}

fn appendSpaces(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), count: usize): !void {
    for (_i of 0..count) {
        * = _i;
        try buf.append(allocator, ' ');
    }
}

fn sortStringsLex(_ctx: void, a: []u8, b: []u8): bool {
    * = _ctx;
    return std.mem.order(u8, a, b) == .lt;
}

fn sortNamesByLen(_ctx: void, a: []const u8, b: []const u8): bool {
    * = _ctx;
    return a.len < b.len;
}

/// Render {{key}} template variables from a list of key-value pairs.
pub fn renderTemplate(allocator: std.mem.Allocator, tmpl: []const u8, vars: []const EnvEntry): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < tmpl.len) {
        if (i + 3 < tmpl.len and tmpl[i] == '{' and tmpl[i + 1] == '{') {
            if (end_rel := std.mem.indexOf(u8, tmpl[i + 2 ..], "}}")) {
                const key = tmpl[i + 2 .. i + 2 + end_rel];
                let replaced = false;
                for (v of vars) {
                    if (std.mem.eql(u8, v.key, key)) {
                        try out.appendSlice(allocator, v.value);
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) {
                    try out.appendSlice(allocator, tmpl[i .. i + 2 + end_rel + 2]);
                }
                i = i + 2 + end_rel + 2;
                continue;
            }
        }
        try out.append(allocator, tmpl[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

struct NameBinding {
    name: []const u8,
    opt_idx: usize,
}

pub struct OptionParser {
    pub options: []const OptionSpec,
    pub allow_unknown: bool,
    pub interspersed: bool,
    name_bindings: std.ArrayListUnmanaged(NameBinding) = .empty,
    env_bindings: std.ArrayListUnmanaged(NameBinding) = .empty,

    pub static fn init(allocator: std.mem.Allocator, config: ParserConfig): !OptionParser {
        let parser = OptionParser {
            options: config.options,
            allow_unknown: config.allow_unknown,
            interspersed: config.interspersed,
        };
        errdefer parser.deinit(allocator);

        for (i of 0..config.options.len) {
            const o = config.options[i];
            if (o.group != null) continue;
            if (o.names.len == 0) return DashdashError.InvalidOptionSpec;

            for (nm of o.names) {
                for (existing of parser.name_bindings.items) {
                    if (std.mem.eql(u8, existing.name, nm)) return DashdashError.OptionNameCollision;
                }
                try parser.name_bindings.append(allocator, NameBinding { name: nm, opt_idx: i });
            }
            for (ev of o.env) {
                for (existing of parser.env_bindings.items) {
                    if (std.mem.eql(u8, existing.name, ev)) return DashdashError.OptionEnvCollision;
                }
                try parser.env_bindings.append(allocator, NameBinding { name: ev, opt_idx: i });
            }
        }
        return parser;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name_bindings.deinit(allocator);
        _.env_bindings.deinit(allocator);
    }

    pub fn optionTakesArg(opt: OptionSpec): bool {
        return getOptionTypeInfo(opt.opt_type).takes_arg;
    }

    fn findOptionByName(name: []const u8): usize? {
        for (b of _.name_bindings.items) {
            if (std.mem.eql(u8, b.name, name)) return b.opt_idx;
        }
        return null;
    }

    static fn findEntryIndex(opts: *ParsedOpts, key: []const u8): usize? {
        for (i of 0..opts.entries.items.len) {
            if (std.mem.eql(u8, opts.entries.items[i].key, key)) return i;
        }
        return null;
    }

    static fn addOpt(
        allocator: std.mem.Allocator,
        opts: *ParsedOpts,
        spec: OptionSpec,
        raw_str: ([]const u8)?,
        bool_v: bool,
        src: ValueSource,
    ): !void {
        const key = try optionKeyFromName(allocator, spec.names[0]);
        errdefer allocator.free(key);
        const tinfo = getOptionTypeInfo(spec.opt_type);

        let single_val = OptVal {};
        switch (spec.opt_type) {
            .bool_t, .array_of_bool_t => {
                single_val = OptVal.makeBool(parseBool(bool_v));
            },
            .string_t, .array_of_string_t => {
                single_val = OptVal.makeStr(parseString(raw_str orelse ""));
            },
            .number_t, .array_of_number_t => {
                single_val = OptVal.makeNum(try parseNumber(raw_str orelse ""));
            },
            .integer_t, .array_of_integer_t => {
                single_val = OptVal.makeInt(try parseInteger(raw_str orelse ""));
            },
            .positive_integer_t, .array_of_positive_integer_t => {
                single_val = OptVal.makeInt(try parsePositiveInteger(raw_str orelse ""));
            },
            .date_t, .array_of_date_t => {
                single_val = OptVal.makeDate(try parseDate(raw_str orelse ""));
            },
        }

        const order_key = try allocator.dupe(u8, key);
        try opts.order.append(allocator, OrderItem { key: order_key, value: single_val, source: src });

        if (!tinfo.is_array) {
            if (idx := findEntryIndex(opts, key)) {
                allocator.free(key);
                opts.entries.items[idx].value.deinit(allocator);
                opts.entries.items[idx].value = single_val;
            } else {
                try opts.entries.append(allocator, ParsedOptEntry { key: key, value: single_val });
            }
            return;
        }

        // Array option accumulation
        let entry_idx: usize = 0;
        if (idx := findEntryIndex(opts, key)) {
            allocator.free(key);
            entry_idx = idx;
        } else {
            let init_arr = OptVal {};
            switch (spec.opt_type) {
                .array_of_bool_t => { init_arr.kind = OptValKind.bool_arr_v; },
                .array_of_string_t => { init_arr.kind = OptValKind.str_arr_v; },
                .array_of_number_t => { init_arr.kind = OptValKind.num_arr_v; },
                .array_of_integer_t, .array_of_positive_integer_t => { init_arr.kind = OptValKind.int_arr_v; },
                .array_of_date_t => { init_arr.kind = OptValKind.date_arr_v; },
                else => {},
            }
            entry_idx = opts.entries.items.len;
            try opts.entries.append(allocator, ParsedOptEntry { key: key, value: init_arr });
        }

        switch (spec.opt_type) {
            .array_of_bool_t => try opts.entries.items[entry_idx].value.bool_arr.append(allocator, single_val.bool_val),
            .array_of_string_t => try opts.entries.items[entry_idx].value.str_arr.append(allocator, single_val.str_val),
            .array_of_number_t => try opts.entries.items[entry_idx].value.num_arr.append(allocator, single_val.num_val),
            .array_of_integer_t, .array_of_positive_integer_t => try opts.entries.items[entry_idx].value.int_arr.append(allocator, single_val.int_val),
            .array_of_date_t => try opts.entries.items[entry_idx].value.date_arr.append(allocator, single_val.date_val),
            else => {},
        }
    }

    /// Parse CLI arguments and environment bindings according to the configured option specs.
    pub fn parse(allocator: std.mem.Allocator, inputs: ParseInputs): !ParsedOpts {
        let opts = ParsedOpts {};
        errdefer opts.deinit(allocator);

        const start_slice = if (inputs.slice <= inputs.argv.len) inputs.slice else inputs.argv.len;
        const args = inputs.argv[start_slice..];

        let i: usize = 0;
        let stop_outer = false;
        while (i < args.len and !stop_outer) {
            const arg = args[i];

            if (std.mem.eql(u8, arg, "--")) {
                i += 1;
                break;
            } else if (std.mem.startsWith(u8, arg, "--")) {
                let name = arg[2..];
                let eq_val: ([]const u8)? = null;
                if (eq_idx := std.mem.indexOfScalar(u8, name, '=')) {
                    eq_val = name[eq_idx + 1 ..];
                    name = name[0..eq_idx];
                }
                if (opt_idx := _.findOptionByName(name)) {
                    const spec = _.options[opt_idx];
                    const takes_arg = _.optionTakesArg(spec);
                    if (eq_val != null and !takes_arg) {
                        return DashdashError.UnexpectedArgument;
                    }
                    if (!takes_arg) {
                        try addOpt(allocator, &opts, spec, null, true, ValueSource.argv);
                    } else if (val := eq_val) {
                        try addOpt(allocator, &opts, spec, val, false, ValueSource.argv);
                    } else if (i + 1 >= args.len) {
                        return DashdashError.MissingArgument;
                    } else {
                        try addOpt(allocator, &opts, spec, args[i + 1], false, ValueSource.argv);
                        i += 1;
                    }
                } else {
                    if (!_.allow_unknown) {
                        return DashdashError.UnknownOption;
                    } else if (_.interspersed) {
                        try opts.args.append(allocator, arg);
                    } else {
                        stop_outer = true;
                        continue;
                    }
                }
            } else if (arg.len > 1 and arg[0] == '-') {
                let j: usize = 1;
                let all_found = true;
                while (j < arg.len) {
                    const short_name = arg[j .. j + 1];
                    if (opt_idx := _.findOptionByName(short_name)) {
                        if (_.optionTakesArg(_.options[opt_idx])) break;
                    } else {
                        all_found = false;
                        if (_.allow_unknown) {
                            if (_.interspersed) {
                                try opts.args.append(allocator, arg);
                                break;
                            } else {
                                stop_outer = true;
                                break;
                            }
                        } else {
                            return DashdashError.UnknownOption;
                        }
                    }
                    j += 1;
                }
                if (stop_outer) continue;

                j = 1;
                while (all_found and j < arg.len) {
                    const short_name = arg[j .. j + 1];
                    const rest = arg[j + 1 ..];
                    const opt_idx = _.findOptionByName(short_name).?;
                    const spec = _.options[opt_idx];
                    if (!_.optionTakesArg(spec)) {
                        try addOpt(allocator, &opts, spec, null, true, ValueSource.argv);
                    } else if (rest.len > 0) {
                        try addOpt(allocator, &opts, spec, rest, false, ValueSource.argv);
                        break;
                    } else {
                        if (i + 1 >= args.len) return DashdashError.MissingArgument;
                        try addOpt(allocator, &opts, spec, args[i + 1], false, ValueSource.argv);
                        i += 1;
                        break;
                    }
                    j += 1;
                }
            } else if (_.interspersed) {
                try opts.args.append(allocator, arg);
            } else {
                break;
            }
            i += 1;
        }

        while (i < args.len) {
            try opts.args.append(allocator, args[i]);
            i += 1;
        }

        // Apply environment variables for options not yet set from argv.
        for (binding of _.env_bindings.items) {
            let env_val: ([]const u8)? = null;
            for (ev of inputs.env) {
                if (std.mem.eql(u8, ev.key, binding.name)) {
                    env_val = ev.value;
                    break;
                }
            }
            const val = env_val orelse continue;
            const spec = _.options[binding.opt_idx];
            const key = try optionKeyFromName(allocator, spec.names[0]);
            defer allocator.free(key);
            if (findEntryIndex(&opts, key) != null) continue;

            if (_.optionTakesArg(spec)) {
                try addOpt(allocator, &opts, spec, val, false, ValueSource.env);
            } else if (val.len > 0) {
                const bool_val = !std.mem.eql(u8, val, "0");
                try addOpt(allocator, &opts, spec, null, bool_val, ValueSource.env);
            }
        }

        // Apply defaults for unset options.
        for (spec of _.options) {
            if (spec.group != null or spec.names.len == 0) continue;
            if (def := spec.default_val) {
                const key = try optionKeyFromName(allocator, spec.names[0]);
                if (findEntryIndex(&opts, key) != null) {
                    allocator.free(key);
                } else {
                    try opts.entries.append(allocator, ParsedOptEntry { key: key, value: def });
                }
            }
        }

        return opts;
    }

    /// Format aligned CLI help output with wrapping, groups, environment variables, and defaults.
    pub fn help(allocator: std.mem.Allocator, cfg: HelpConfig): ![]u8 {
        const heading_indent = cfg.heading_indent orelse ((cfg.indent + 1) / 2);

        let left_cols: std.ArrayListUnmanaged(([]u8)?) = .empty;
        defer {
            for (item of left_cols.items) {
                if (s := item) allocator.free(s);
            }
            left_cols.deinit(allocator);
        }

        let max_width: usize = 0;
        for (o of _.options) {
            if (o.hidden) continue;
            if (o.group != null) {
                try left_cols.append(allocator, null);
                continue;
            }
            const tinfo = getOptionTypeInfo(o.opt_type);
            const arg_label = o.help_arg orelse (if (tinfo.help_arg.len > 0) tinfo.help_arg else "ARG");

            let sorted_names = try allocator.dupe([]const u8, o.names);
            defer allocator.free(sorted_names);
            if (cfg.sort_by_length) {
                std.mem.sort([]const u8, sorted_names, {}, sortNamesByLen);
            }

            let col: std.ArrayListUnmanaged(u8) = .empty;
            errdefer col.deinit(allocator);
            for (ni of 0..sorted_names.len) {
                if (ni > 0) try col.appendSlice(allocator, ", ");
                const nm = sorted_names[ni];
                if (nm.len == 1) {
                    try col.append(allocator, '-');
                    try col.appendSlice(allocator, nm);
                    if (tinfo.takes_arg) {
                        try col.append(allocator, ' ');
                        try col.appendSlice(allocator, arg_label);
                    }
                } else {
                    try col.appendSlice(allocator, "--");
                    try col.appendSlice(allocator, nm);
                    if (tinfo.takes_arg) {
                        try col.append(allocator, '=');
                        try col.appendSlice(allocator, arg_label);
                    }
                }
            }
            if (col.items.len > max_width) max_width = col.items.len;
            try left_cols.append(allocator, try col.toOwnedSlice(allocator));
        }

        let help_col: usize = 0;
        if (hc := cfg.help_col) {
            help_col = hc;
        } else {
            let computed = max_width + cfg.indent + 2;
            if (computed < cfg.min_help_col) computed = cfg.min_help_col;
            if (computed > cfg.max_help_col) computed = cfg.max_help_col;
            help_col = computed;
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let vis_idx: usize = 0;

        for (o of _.options) {
            if (o.hidden) continue;
            const cur_idx = vis_idx;
            vis_idx += 1;

            if (grp := o.group) {
                if (grp.len > 0) {
                    if (cur_idx > 0) try out.append(allocator, '\n');
                    try appendSpaces(allocator, &out, heading_indent);
                    try out.appendSlice(allocator, grp);
                    try out.append(allocator, ':');
                }
                try out.append(allocator, '\n');
                continue;
            }

            const left_str = left_cols.items[cur_idx].?;
            try appendSpaces(allocator, &out, cfg.indent);
            try out.appendSlice(allocator, left_str);
            const cur_len = cfg.indent + left_str.len;

            const has_env = cfg.include_env and o.env.len > 0;
            const has_def = cfg.include_default and o.default_val != null;
            if (o.help.len == 0 and !has_env and !has_def) {
                try out.append(allocator, '\n');
                continue;
            }

            if (help_col >= cur_len) {
                try appendSpaces(allocator, &out, help_col - cur_len);
            } else {
                try out.append(allocator, '\n');
                try appendSpaces(allocator, &out, help_col);
            }

            let desc: std.ArrayListUnmanaged(u8) = .empty;
            defer desc.deinit(allocator);
            const trimmed_help = std.mem.trim(u8, o.help, " \t\r\n");
            if (trimmed_help.len > 0) {
                try desc.appendSlice(allocator, trimmed_help);
            }
            if (has_env) {
                if (desc.items.len > 0) try desc.append(allocator, ' ');
                try desc.appendSlice(allocator, "Environment: ");
                const tinfo = getOptionTypeInfo(o.opt_type);
                const arg_label = o.help_arg orelse (if (tinfo.help_arg.len > 0) tinfo.help_arg else "ARG");
                for (ei of 0..o.env.len) {
                    if (ei > 0) try desc.appendSlice(allocator, ", ");
                    try desc.appendSlice(allocator, o.env[ei]);
                    if (tinfo.takes_arg) {
                        try desc.append(allocator, '=');
                        try desc.appendSlice(allocator, arg_label);
                    } else {
                        try desc.appendSlice(allocator, "=1");
                    }
                }
            }
            if (has_def) {
                if (desc.items.len > 0) try desc.append(allocator, ' ');
                const dv = o.default_val.?;
                switch (dv.kind) {
                    .bool_v => try desc.appendSlice(allocator, if (dv.bool_val) "Default: true" else "Default: false"),
                    .str_v => {
                        const s = try std.fmt.allocPrint(allocator, "Default: \"{s}\"", .{dv.str_val});
                        defer allocator.free(s);
                        try desc.appendSlice(allocator, s);
                    },
                    .int_v => {
                        const s = try std.fmt.allocPrint(allocator, "Default: {d}", .{dv.int_val});
                        defer allocator.free(s);
                        try desc.appendSlice(allocator, s);
                    },
                    .num_v => {
                        const s = try std.fmt.allocPrint(allocator, "Default: {d}", .{dv.num_val});
                        defer allocator.free(s);
                        try desc.appendSlice(allocator, s);
                    },
                    else => {},
                }
            }

            if (o.help_wrap and cfg.help_wrap and cfg.max_col > help_col) {
                const wrapped = try textwrap(allocator, desc.items, cfg.max_col - help_col);
                defer {
                    for (w of wrapped) allocator.free(w);
                    allocator.free(wrapped);
                }
                for (wi of 0..wrapped.len) {
                    if (wi > 0) {
                        try out.append(allocator, '\n');
                        try appendSpaces(allocator, &out, help_col);
                    }
                    try out.appendSlice(allocator, wrapped[wi]);
                }
            } else {
                try out.appendSlice(allocator, desc.items);
            }
            try out.append(allocator, '\n');
        }

        return out.toOwnedSlice(allocator);
    }

    /// Generate a Bash completion script for this parser's options.
    pub fn bashCompletion(allocator: std.mem.Allocator, args: BashCompletionArgs): ![]u8 {
        return bashCompletionFromOptions(allocator, _.options, args);
    }
}

pub const Parser = OptionParser;

pub fn createParser(allocator: std.mem.Allocator, config: ParserConfig): !OptionParser {
    return OptionParser.init(allocator, config);
}

/// Convenience one-shot parse function.
pub fn parse(allocator: std.mem.Allocator, config: ParserConfig, inputs: ParseInputs): !ParsedOpts {
    let parser = try OptionParser.init(allocator, config);
    defer parser.deinit(allocator);
    return parser.parse(allocator, inputs);
}

/// Return a synopsis string for a single option spec, e.g. "[ --help | -h ]".
pub fn synopsisFromOpt(allocator: std.mem.Allocator, o: OptionSpec): !([]u8)? {
    if (o.group != null) return null;
    const tinfo = getOptionTypeInfo(o.opt_type);
    const help_arg = o.help_arg orelse (if (tinfo.help_arg.len > 0) tinfo.help_arg else "ARG");

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "[ ");
    for (i of 0..o.names.len) {
        if (i > 0) try out.appendSlice(allocator, " | ");
        const nm = o.names[i];
        if (nm.len == 1) {
            try out.append(allocator, '-');
            try out.appendSlice(allocator, nm);
            if (tinfo.takes_arg) {
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, help_arg);
            }
        } else {
            try out.appendSlice(allocator, "--");
            try out.appendSlice(allocator, nm);
            if (tinfo.takes_arg) {
                try out.append(allocator, '=');
                try out.appendSlice(allocator, help_arg);
            }
        }
    }
    try out.appendSlice(allocator, " ]");
    return try out.toOwnedSlice(allocator);
}

/// Build the Bash completion spec block (`local cmd_shortopts=...`, `cmd_longopts`, `cmd_optargs`).
pub fn bashCompletionSpecFromOptions(
    allocator: std.mem.Allocator,
    options: []const OptionSpec,
    args: BashCompletionArgs,
): ![]u8 {
    let shortopts: std.ArrayListUnmanaged([]u8) = .empty;
    defer {
        for (s of shortopts.items) allocator.free(s);
        shortopts.deinit(allocator);
    }
    let longopts: std.ArrayListUnmanaged([]u8) = .empty;
    defer {
        for (s of longopts.items) allocator.free(s);
        longopts.deinit(allocator);
    }
    let optargs: std.ArrayListUnmanaged([]u8) = .empty;
    defer {
        for (s of optargs.items) allocator.free(s);
        optargs.deinit(allocator);
    }

    for (o of options) {
        if (o.group != null) continue;
        const tinfo = getOptionTypeInfo(o.opt_type);
        const comp_type = o.completion_type orelse tinfo.completion_type;
        for (nm of o.names) {
            if (nm.len == 1) {
                if (args.include_hidden or !o.hidden) {
                    try shortopts.append(allocator, try std.fmt.allocPrint(allocator, "-{s}", .{nm}));
                }
                if (tinfo.takes_arg) {
                    try optargs.append(allocator, try std.fmt.allocPrint(allocator, "-{s}={s}", .{ nm, comp_type }));
                }
            } else {
                if (args.include_hidden or !o.hidden) {
                    try longopts.append(allocator, try std.fmt.allocPrint(allocator, "--{s}", .{nm}));
                }
                if (tinfo.takes_arg) {
                    try optargs.append(allocator, try std.fmt.allocPrint(allocator, "--{s}={s}", .{ nm, comp_type }));
                }
            }
        }
    }

    std.mem.sort([]u8, shortopts.items, {}, sortStringsLex);
    std.mem.sort([]u8, longopts.items, {}, sortStringsLex);
    std.mem.sort([]u8, optargs.items, {}, sortStringsLex);

    const s_joined = try std.mem.join(allocator, " ", shortopts.items);
    defer allocator.free(s_joined);
    const l_joined = try std.mem.join(allocator, " ", longopts.items);
    defer allocator.free(l_joined);
    const a_joined = try std.mem.join(allocator, " ", optargs.items);
    defer allocator.free(a_joined);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    const l1 = try std.fmt.allocPrint(allocator, "local cmd{s}_shortopts=\"{s}\"\n", .{ args.context, s_joined });
    defer allocator.free(l1);
    try out.appendSlice(allocator, l1);
    const l2 = try std.fmt.allocPrint(allocator, "local cmd{s}_longopts=\"{s}\"\n", .{ args.context, l_joined });
    defer allocator.free(l2);
    try out.appendSlice(allocator, l2);
    const l3 = try std.fmt.allocPrint(allocator, "local cmd{s}_optargs=\"{s}\"", .{ args.context, a_joined });
    defer allocator.free(l3);
    try out.appendSlice(allocator, l3);

    if (args.argtypes.len > 0) {
        const at_joined = try std.mem.join(allocator, " ", args.argtypes);
        defer allocator.free(at_joined);
        const l4 = try std.fmt.allocPrint(allocator, "\nlocal cmd{s}_argtypes=\"{s}\"", .{ args.context, at_joined });
        defer allocator.free(l4);
        try out.appendSlice(allocator, l4);
    }

    return out.toOwnedSlice(allocator);
}

const BASH_COMPLETION_TEMPLATE =
    \\# Bash completion for '{{name}}' generated by dashdash
    \\function _{{name}}_completion {
    \\{{spec}}
    \\    local cur="${COMP_WORDS[COMP_CWORD]}"
    \\    if [[ "$cur" == --* ]]; then
    \\        COMPREPLY=($(compgen -W "$cmd_longopts" -- "$cur"))
    \\    elif [[ "$cur" == -* ]]; then
    \\        COMPREPLY=($(compgen -W "$cmd_shortopts $cmd_longopts" -- "$cur"))
    \\    fi
    \\}
    \\complete -o default -F _{{name}}_completion {{name}}
    \\
;

/// Generate a complete Bash completion script from an option spec slice.
pub fn bashCompletionFromOptions(
    allocator: std.mem.Allocator,
    options: []const OptionSpec,
    args: BashCompletionArgs,
): ![]u8 {
    const base_spec = try bashCompletionSpecFromOptions(allocator, options, args);
    defer allocator.free(base_spec);

    let full_spec: []u8 = undefined;
    if (extra := args.spec_extra) {
        full_spec = try std.fmt.allocPrint(allocator, "{s}\n\n{s}", .{ base_spec, extra });
    } else {
        full_spec = try allocator.dupe(u8, base_spec);
    }
    defer allocator.free(full_spec);

    const vars: [2]EnvEntry = [
        EnvEntry { key: "name", value: args.name },
        EnvEntry { key: "spec", value: full_spec },
    ];
    return renderTemplate(allocator, BASH_COMPLETION_TEMPLATE, &vars);
}

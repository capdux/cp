// Source: npm/pretty-error@4.0.0 (https://github.com/AriaMinaei/pretty-error, MIT) | Upstream LOC: 865 -> CP LOC: 884 (102.2%)
const std = @import("std");
import { hasAnsi, stripAnsi } from "cap:ansi";
import { NODE_PATHS, isNodePath } from "./nodePaths.cp";
import { PrettyStyle, parseColorName, appendStyled, appendSpaces } from "./defaultStyle.cp";
import { ErrorInput, TraceItem, RectifiedPath, ParsedError, fixPath, rectifyPath } from "./parsedError.cp";

export { NODE_PATHS, isNodePath } from "./nodePaths.cp";
export { PrettyStyle, parseColorName, appendStyled } from "./defaultStyle.cp";
export { ErrorInput, TraceItem, RectifiedPath, ParsedError, fixPath, rectifyPath } from "./parsedError.cp";
export { hasAnsi, stripAnsi } from "cap:ansi";

pub struct AliasRule {
    pattern: []const u8,
    replacement: []const u8,
}

pub struct PrettyErrorConfig {
    max_items: usize? = null,
    use_colors: bool? = null,
    skip_node_files: bool? = null,
    skip_packages: ([]const []const u8)? = null,
    skip_paths: ([]const []const u8)? = null,
    aliases: ([]const AliasRule)? = null,
}

/// Built-in trace filter matching `PrettyError._filters['module.exports']`.
pub fn stripModuleExportsFilter(alloc: std.mem.Allocator, item: *TraceItem, idx: usize) {
    * = idx;
    const what = item.what ?? return;
    const needle = ".module.exports.";
    if (std.mem.indexOf(u8, what, needle) == null) return;
    const replaced = std.mem.replaceOwned(u8, alloc, what, needle, " - ") catch return;
    item.what = replaced;
}

fn replaceFirst(
    alloc: std.mem.Allocator,
    haystack: []const u8,
    needle: []const u8,
    replacement: []const u8,
): anyerror![]u8 {
    if (needle.len == 0) return unsafe { alloc.dupe(u8, haystack) };
    const pos = std.mem.indexOf(u8, haystack, needle) ?? return unsafe { alloc.dupe(u8, haystack) };
    let out = try unsafe { alloc.alloc(u8, haystack.len - needle.len + replacement.len) };
    std.mem.copyForwards(u8, out[0..pos], haystack[0..pos]);
    std.mem.copyForwards(u8, out[pos..(pos + replacement.len)], replacement);
    std.mem.copyForwards(u8, out[(pos + replacement.len)..], haystack[(pos + needle.len)..]);
    return out;
}

/// Configurable ANSI stack-trace & error formatter with skip, alias, and filter rules.
pub struct PrettyError {
    alloc: std.mem.Allocator,
    use_colors: bool = true,
    max_items: usize = 50,
    style: PrettyStyle,
    packages_to_skip: std.ArrayListUnmanaged([]const u8) = .empty,
    paths_to_skip: std.ArrayListUnmanaged([]const u8) = .empty,
    aliases: std.ArrayListUnmanaged(AliasRule) = .empty,
    skip_callbacks: std.ArrayListUnmanaged(*const fn (*const TraceItem, usize) bool) = .empty,
    filter_callbacks: std.ArrayListUnmanaged(*const fn (std.mem.Allocator, *TraceItem, usize) void) = .empty,
    parsed_error_filters: std.ArrayListUnmanaged(*const fn (*ParsedError) void) = .empty,

    pub static fn init(alloc: std.mem.Allocator): PrettyError {
        return PrettyError {
            alloc: alloc,
            style: PrettyStyle.defaults(),
        };
    }

    pub fn deinit(*_) {
        _.packages_to_skip.deinit(_.alloc);
        _.paths_to_skip.deinit(_.alloc);
        _.aliases.deinit(_.alloc);
        _.skip_callbacks.deinit(_.alloc);
        _.filter_callbacks.deinit(_.alloc);
        _.parsed_error_filters.deinit(_.alloc);
    }

    pub fn withoutColors(*_): *PrettyError {
        _.use_colors = false;
        return _;
    }

    pub fn withColors(*_): *PrettyError {
        _.use_colors = true;
        return _;
    }

    pub fn setMaxItems(*_, max_items: usize): *PrettyError {
        _.max_items = if (max_items == 0) 50 else max_items;
        return _;
    }

    pub fn setStyle(*_, style: PrettyStyle): *PrettyError {
        _.style = style;
        return _;
    }

    pub fn skipPackage(*_, pkg: []const u8): anyerror!*PrettyError {
        try _.packages_to_skip.append(_.alloc, pkg);
        return _;
    }

    pub fn unskipPackage(*_, pkg: []const u8): *PrettyError {
        let i: usize = 0;
        while (i < _.packages_to_skip.items.len) {
            if (std.mem.eql(u8, _.packages_to_skip.items[i], pkg)) {
                * = _.packages_to_skip.orderedRemove(i);
                break;
            }
            i += 1;
        }
        return _;
    }

    pub fn unskipAllPackages(*_): *PrettyError {
        _.packages_to_skip.clearRetainingCapacity();
        return _;
    }

    pub fn skipPath(*_, path: []const u8): anyerror!*PrettyError {
        try _.paths_to_skip.append(_.alloc, path);
        return _;
    }

    pub fn unskipPath(*_, path: []const u8): *PrettyError {
        let i: usize = 0;
        while (i < _.paths_to_skip.items.len) {
            if (std.mem.eql(u8, _.paths_to_skip.items[i], path)) {
                * = _.paths_to_skip.orderedRemove(i);
                break;
            }
            i += 1;
        }
        return _;
    }

    pub fn unskipAllPaths(*_): *PrettyError {
        _.paths_to_skip.clearRetainingCapacity();
        return _;
    }

    pub fn skipNodeFiles(*_): anyerror!*PrettyError {
        for (np of NODE_PATHS) {
            try _.paths_to_skip.append(_.alloc, np);
        }
        return _;
    }

    pub fn unskipNodeFiles(*_): *PrettyError {
        for (np of NODE_PATHS) {
            * = _.unskipPath(np);
        }
        return _;
    }

    pub fn skip(*_, cb: *const fn (*const TraceItem, usize) bool): anyerror!*PrettyError {
        try _.skip_callbacks.append(_.alloc, cb);
        return _;
    }

    pub fn unskipAll(*_): *PrettyError {
        _.skip_callbacks.clearRetainingCapacity();
        return _;
    }

    pub fn filter(*_, cb: *const fn (std.mem.Allocator, *TraceItem, usize) void): anyerror!*PrettyError {
        try _.filter_callbacks.append(_.alloc, cb);
        return _;
    }

    pub fn removeAllFilters(*_): *PrettyError {
        _.filter_callbacks.clearRetainingCapacity();
        return _;
    }

    pub fn filterParsedError(*_, cb: *const fn (*ParsedError) void): anyerror!*PrettyError {
        try _.parsed_error_filters.append(_.alloc, cb);
        return _;
    }

    pub fn removeAllParsedErrorFilters(*_): *PrettyError {
        _.parsed_error_filters.clearRetainingCapacity();
        return _;
    }

    pub fn alias(*_, pattern: []const u8, replacement: []const u8): anyerror!*PrettyError {
        try _.aliases.append(_.alloc, AliasRule {
            pattern: pattern,
            replacement: replacement,
        });
        return _;
    }

    pub fn removeAlias(*_, pattern: []const u8): *PrettyError {
        let i: usize = 0;
        while (i < _.aliases.items.len) {
            if (std.mem.eql(u8, _.aliases.items[i].pattern, pattern)) {
                * = _.aliases.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        return _;
    }

    pub fn removeAllAliases(*_): *PrettyError {
        _.aliases.clearRetainingCapacity();
        return _;
    }

    pub fn config(*_, cfg: PrettyErrorConfig): anyerror!*PrettyError {
        if (m := cfg.max_items) * = _.setMaxItems(m);
        if (c := cfg.use_colors) _.use_colors = c;
        if (sn := cfg.skip_node_files) {
            if (sn) {
                * = try _.skipNodeFiles();
            } else {
                * = _.unskipNodeFiles();
            }
        }
        if (pkgs := cfg.skip_packages) {
            for (p of pkgs) * = try _.skipPackage(p);
        }
        if (paths := cfg.skip_paths) {
            for (p of paths) * = try _.skipPath(p);
        }
        if (al := cfg.aliases) {
            for (rule of al) * = try _.alias(rule.pattern, rule.replacement);
        }
        return _;
    }

    fn shouldSkipOrFilter(pe_alloc: std.mem.Allocator, item: *TraceItem, item_num: usize): anyerror!bool {
        if (!item.is_custom) {
            for (skip_pkg of _.packages_to_skip.items) {
                if (std.mem.eql(u8, item.package_name, skip_pkg)) return true;
                for (p of item.packages) {
                    if (std.mem.eql(u8, p, skip_pkg)) return true;
                }
            }
            if (item_path := item.path) {
                for (skip_p of _.paths_to_skip.items) {
                    if (std.mem.eql(u8, item_path, skip_p)) return true;
                }
            }
            if (addr := item.shortened_addr) {
                let current_addr = addr;
                for (rule of _.aliases.items) {
                    current_addr = try replaceFirst(pe_alloc, current_addr, rule.pattern, rule.replacement);
                }
                item.shortened_addr = current_addr;
            }
        }

        for (cb of _.skip_callbacks.items) {
            if (cb(item, item_num)) return true;
        }
        for (cb of _.filter_callbacks.items) {
            cb(pe_alloc, item, item_num);
        }
        return false;
    }

    /// Renders an `ErrorInput` into a formatted (optionally ANSI-styled) string.
    pub fn render(input: ErrorInput): anyerror![]u8 {
        let pe = try ParsedError.init(_.alloc, input);
        defer pe.deinit();
        return _.renderParsed(&pe, _.use_colors);
    }

    /// Renders a raw V8 / Node.js stack trace string.
    pub fn renderStack(stack_text: []const u8): anyerror![]u8 {
        let pe = try ParsedError.initFromStack(_.alloc, stack_text);
        defer pe.deinit();
        return _.renderParsed(&pe, _.use_colors);
    }

    /// Renders a pre-parsed `ParsedError` with explicit color control.
    pub fn renderParsed(pe: *ParsedError, use_colors: bool): anyerror![]u8 {
        for (cb of _.parsed_error_filters.items) {
            cb(pe);
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(_.alloc);

        // Header line: [margin] [wrapper ] [kind][: ] [message]
        try appendSpaces(_.alloc, &out, _.style.margin_left);
        if (pe.wrapper.len > 0) {
            try appendStyled(_.alloc, &out, pe.wrapper, _.style.wrapper_style, use_colors);
            try out.append(_.alloc, ' ');
        }
        try appendStyled(_.alloc, &out, pe.kind, _.style.kind_style, use_colors);
        try appendStyled(_.alloc, &out, ":", _.style.colon_style, use_colors);
        const trimmed_msg = std.mem.trim(u8, pe.message, " \t\r\n");
        if (trimmed_msg.len > 0) {
            try out.append(_.alloc, ' ');
            try appendStyled(_.alloc, &out, trimmed_msg, _.style.message_style, use_colors);
        }
        try out.append(_.alloc, '\n');

        let shown: usize = 0;
        let line_buf: [32]u8 = undefined;
        const pe_alloc = pe.allocator();

        for (idx of 0..pe.trace.items.len) {
            let item = &pe.trace.items[idx];
            if (try _.shouldSkipOrFilter(pe_alloc, item, idx)) continue;
            if (shown >= _.max_items) break;

            if (shown == 0) {
                try out.append(_.alloc, '\n');
            }
            shown += 1;

            try appendSpaces(_.alloc, &out, _.style.margin_left + _.style.item_margin_left);
            try appendStyled(_.alloc, &out, _.style.bullet, _.style.bullet_style, use_colors);
            try out.append(_.alloc, ' ');

            if (item.is_custom) {
                try appendStyled(_.alloc, &out, item.custom_text, _.style.what_style, use_colors);
                try out.append(_.alloc, '\n');
                continue;
            }

            if (file := item.file) {
                try appendStyled(_.alloc, &out, file, _.style.file_style, use_colors);
                if (ln := item.line) {
                    try appendStyled(_.alloc, &out, ":", _.style.colon_style, use_colors);
                    const ln_str = std.fmt.bufPrint(&line_buf, "{d}", .{ln}) catch "";
                    try appendStyled(_.alloc, &out, ln_str, _.style.line_style, use_colors);
                }
                try out.append(_.alloc, ' ');
            }

            if (what := item.what) {
                const trimmed_what = std.mem.trim(u8, what, " \t\r\n");
                if (trimmed_what.len > 0) {
                    try appendStyled(_.alloc, &out, trimmed_what, _.style.what_style, use_colors);
                }
            }
            try out.append(_.alloc, '\n');

            if (addr := item.shortened_addr) {
                try appendSpaces(_.alloc, &out, _.style.margin_left + _.style.item_margin_left + 2);
                try appendStyled(_.alloc, &out, addr, _.style.addr_style, use_colors);
                try out.append(_.alloc, '\n');
            }
            if (extra := item.extra) {
                try appendSpaces(_.alloc, &out, _.style.margin_left + _.style.item_margin_left + 2);
                try appendStyled(_.alloc, &out, extra, _.style.extra_style, use_colors);
                try out.append(_.alloc, '\n');
            }
            try out.append(_.alloc, '\n');
        }

        return out.toOwnedSlice(_.alloc);
    }
}

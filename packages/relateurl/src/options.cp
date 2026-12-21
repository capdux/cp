// Options and option merging (1:1 port of lib/options.js)
const std = @import("std");
import { Output } from "./constants.cp";
import { PortEntry } from "./types.cp";

pub const DEFAULT_PORTS: [3]PortEntry = [
    PortEntry { scheme: "ftp", port: 21 },
    PortEntry { scheme: "http", port: 80 },
    PortEntry { scheme: "https", port: 443 },
];

pub const DEFAULT_DIRECTORY_INDEXES: [1][]const u8 = ["index.html"];
pub const DEFAULT_REJECTED_SCHEMES: [3][]const u8 = ["data", "javascript", "mailto"];

pub struct Options {
    pub default_ports: []const PortEntry = &DEFAULT_PORTS,
    pub directory_indexes: []const []const u8 = &DEFAULT_DIRECTORY_INDEXES,
    pub ignore_www: bool = false,
    pub output: Output = .shortest,
    pub rejected_schemes: []const []const u8 = &DEFAULT_REJECTED_SCHEMES,
    pub remove_auth: bool = false,
    pub remove_directory_indexes: bool = true,
    pub remove_empty_queries: bool = false,
    pub remove_root_trailing_slash: bool = true,
    pub scheme_relative: bool = true,
    pub site: ([]const u8)? = null,
    pub slashes_denote_host: bool = true,
}

pub struct OptionsPatch {
    pub default_ports: ([]const PortEntry)? = null,
    pub directory_indexes: ([]const []const u8)? = null,
    pub ignore_www: bool? = null,
    pub output: Output? = null,
    pub rejected_schemes: ([]const []const u8)? = null,
    pub remove_auth: bool? = null,
    pub remove_directory_indexes: bool? = null,
    pub remove_empty_queries: bool? = null,
    pub remove_root_trailing_slash: bool? = null,
    pub scheme_relative: bool? = null,
    pub site: ([]const u8)? = null,
    pub slashes_denote_host: bool? = null,
}

fn concatStringSlices(
    alloc: std.mem.Allocator,
    base: []const []const u8,
    extra: []const []const u8,
): ![]const []const u8 {
    let out = try unsafe { alloc.alloc([]const u8, base.len + extra.len) };
    for (i of 0..base.len) {
        out[i] = base[i];
    }
    for (j of 0..extra.len) {
        out[base.len + j] = extra[j];
    }
    return out;
}

fn mergePorts(
    alloc: std.mem.Allocator,
    base: []const PortEntry,
    overrides: []const PortEntry,
): ![]const PortEntry {
    let list: std.ArrayList(PortEntry) = .empty;
    for (i of 0..overrides.len) {
        try list.append(alloc, overrides[i]);
    }
    for (i of 0..base.len) {
        let found = false;
        for (j of 0..overrides.len) {
            if (std.mem.eql(u8, base[i].scheme, overrides[j].scheme)) {
                found = true;
                break;
            }
        }
        if (!found) {
            try list.append(alloc, base[i]);
        }
    }
    return list.toOwnedSlice(alloc);
}

pub fn mergeOptions(
    alloc: std.mem.Allocator,
    patch: OptionsPatch?,
    defaults: Options,
): !Options {
    const p = patch orelse return defaults;

    return Options {
        default_ports: if (dp := p.default_ports) try mergePorts(alloc, defaults.default_ports, dp) else defaults.default_ports,
        directory_indexes: if (di := p.directory_indexes) try concatStringSlices(alloc, defaults.directory_indexes, di) else defaults.directory_indexes,
        ignore_www: p.ignore_www orelse defaults.ignore_www,
        output: p.output orelse defaults.output,
        rejected_schemes: if (rs := p.rejected_schemes) try concatStringSlices(alloc, defaults.rejected_schemes, rs) else defaults.rejected_schemes,
        remove_auth: p.remove_auth orelse defaults.remove_auth,
        remove_directory_indexes: p.remove_directory_indexes orelse defaults.remove_directory_indexes,
        remove_empty_queries: p.remove_empty_queries orelse defaults.remove_empty_queries,
        remove_root_trailing_slash: p.remove_root_trailing_slash orelse defaults.remove_root_trailing_slash,
        scheme_relative: p.scheme_relative orelse defaults.scheme_relative,
        site: p.site orelse defaults.site,
        slashes_denote_host: p.slashes_denote_host orelse defaults.slashes_denote_host,
    };
}

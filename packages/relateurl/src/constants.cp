// relateurl output mode constants (1:1 port of lib/constants.js)
const std = @import("std");

pub const Output = enum {
    absolute,
    path_relative,
    root_relative,
    shortest,
};

pub const ABSOLUTE: []const u8 = "absolute";
pub const PATH_RELATIVE: []const u8 = "pathRelative";
pub const ROOT_RELATIVE: []const u8 = "rootRelative";
pub const SHORTEST: []const u8 = "shortest";

pub fn parseOutput(name: []const u8): Output? {
    if (std.mem.eql(u8, name, ABSOLUTE)) return .absolute;
    if (std.mem.eql(u8, name, PATH_RELATIVE)) return .path_relative;
    if (std.mem.eql(u8, name, ROOT_RELATIVE)) return .root_relative;
    if (std.mem.eql(u8, name, SHORTEST)) return .shortest;
    return null;
}

pub fn outputToString(out: Output): []const u8 {
    switch (out) {
        .absolute => return ABSOLUTE,
        .path_relative => return PATH_RELATIVE,
        .root_relative => return ROOT_RELATIVE,
        .shortest => return SHORTEST,
    }
}

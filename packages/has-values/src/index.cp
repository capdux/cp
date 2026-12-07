// Source: npm/has-values@2.0.1 (https://github.com/jonschlinkert/has-values, MIT) | Upstream LOC: 49 -> CP LOC: 53 (108.2%)
const std = @import("std");
import { strEq } from "cap:ascii";

pub const Value = union(enum) {
    undefined_val,
    null_val,
    boolean: bool,
    number: f64,
    date: i64,
    function,
    string: string,
    regexp: string,
    buffer: []const u8,
    err_msg: string,
    file_size: usize,
    map_size: usize,
    set_size: usize,
    json: std.json.Value,
};

pub fn has(val: std.json.Value): bool {
    switch (val) {
        .bool, .null, .integer, .float, .number_string => return true,
        .string => |s| return s.len != 0,
        .array => |arr| {
            for (item of arr.items) {
                if (has(item)) return true;
            }
            return false;
        },
        .object => |obj| {
            let it = obj.iterator();
            while (entry := it.next()) {
                if (has(entry.value_ptr.*)) return true;
            }
            return false;
        },
    }
}

pub fn hasValue(val: Value): bool {
    switch (val) {
        .boolean, .date, .function, .null_val, .number => return true,
        .undefined_val => return false,
        .regexp => |src| return src.len != 0 && !strEq(src, "(?:)"),
        .buffer => |buf| return buf.len != 0,
        .err_msg => |msg| return msg.len != 0,
        .string => |s| return s.len != 0,
        .file_size, .map_size, .set_size => |sz| return sz != 0,
        .json => |j| return has(j),
    }
}

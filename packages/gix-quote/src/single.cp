const std = @import("std");
import { CpVec } from "cap:col";

pub fn single(value: []const u8): CpVec<u8> {
    let quoted: CpVec<u8> = CpVec<u8>.new();
    quoted.push('\'');
    let rem = value;
    while (pos := std.mem.indexOfAny(u8, rem, "'!")) {
        for (b of rem[0..pos]) quoted.push(b);
        quoted.push('\'');
        quoted.push('\\');
        quoted.push(rem[pos]);
        quoted.push('\'');
        rem = rem[(pos + 1)..];
    }
    for (b of rem) quoted.push(b);
    quoted.push('\'');
    return quoted;
}

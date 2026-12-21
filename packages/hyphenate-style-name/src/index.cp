// Source: npm/hyphenate-style-name@1.1.0 (https://github.com/rexxars/hyphenate-style-name, BSD-3-Clause) | Upstream LOC: 19 -> CP LOC: 21 (110.5%)
const std = @import("std");
import { toLowerByte } from "cap:ascii";

pub fn hyphenateStyleName(alloc: std.mem.Allocator, name: string): ![]u8 {
    let extra: usize = 0;
    for (i of 0..name.len) { if (name[i] >= 'A' && name[i] <= 'Z') extra += 1; }
    const ms = name.len >= 3 && name[0] == 'm' && name[1] == 's' && (name[2] == '-' || (name[2] >= 'A' && name[2] <= 'Z'));
    let out = try unsafe { alloc.alloc(u8, name.len + extra + (if (ms) 1 else 0)) };
    let w: usize = if (ms) 1 else 0;
    if (ms) out[0] = '-';
    for (i of 0..name.len) {
        const ch = name[i];
        if (ch >= 'A' && ch <= 'Z') {
            out[w] = '-'; out[w + 1] = toLowerByte(ch); w += 2;
        } else {
            out[w] = ch; w += 1;
        }
    }
    return out;
}

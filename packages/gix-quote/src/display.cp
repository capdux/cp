const std = @import("std");
import { CpVec } from "cap:col";

fn pushHexEscape(scratch: *CpVec<u8>, b: u8) {
    const hex = "0123456789abcdef";
    scratch.push('\\');
    scratch.push('x');
    scratch.push(hex[@as(usize, @intCast((b >> 4) & 0x0f))]);
    scratch.push(hex[@as(usize, @intCast(b & 0x0f))]);
}

fn pushDebugByte(scratch: *CpVec<u8>, b: u8) {
    switch (b) {
        '\t' => { scratch.push('\\'); scratch.push('t'); },
        '\r' => { scratch.push('\\'); scratch.push('r'); },
        '\n' => { scratch.push('\\'); scratch.push('n'); },
        '\\' => { scratch.push('\\'); scratch.push('\\'); },
        '"' => { scratch.push('\\'); scratch.push('"'); },
        0 => { scratch.push('\\'); scratch.push('0'); },
        0x20...0x21, 0x23...0x5b, 0x5d...0x7e => scratch.push(b),
        else => pushHexEscape(scratch, b),
    }
}

fn writeBstrDebug(scratch: *CpVec<u8>, input: []const u8) {
    scratch.push('"');
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x80) {
            pushDebugByte(scratch, b);
            i += 1;
        } else {
            const seqLen = std.unicode.utf8ByteSequenceLength(b) catch 0;
            if (seqLen > 0 && i + seqLen <= input.len && std.unicode.utf8ValidateSlice(input[i..(i + seqLen)])) {
                for (c of input[i..(i + seqLen)]) scratch.push(c);
                i += seqLen;
            } else {
                pushHexEscape(scratch, b);
                i += 1;
            }
        }
    }
    scratch.push('"');
}

pub fn forDisplay(input: []const u8, scratch: *CpVec<u8>): []const u8 {
    scratch.clear();
    writeBstrDebug(scratch, input);
    const dbg = scratch.asSlice();
    if (dbg.len >= 2 && dbg[0] == '"' && dbg[dbg.len - 1] == '"' && std.mem.eql(u8, dbg[1..(dbg.len - 1)], input)) {
        return input;
    }
    return dbg;
}

pub fn for_display(input: []const u8, scratch: *CpVec<u8>): []const u8 {
    return forDisplay(input, scratch);
}

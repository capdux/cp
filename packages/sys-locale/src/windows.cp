// Windows MUI locale provider and UTF-16 multi-string parser.
// 1:1 port of `sys-locale/src/windows.rs` + `src/windows_sys.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import { LocaleString, LocaleList } from "./unix.cp";

pub const MUI_LANGUAGE_NAME: u32 = 8;
pub const WIN_TRUE: i32 = 1;

/// Decodes a Windows double-NUL-terminated UTF-16 (`GetUserPreferredUILanguages`) buffer
/// into a `LocaleList` of UTF-8 BCP 47 language tags.
pub fn parseWindowsLanguageBuffer(buffer: []const u16): LocaleList {
    let result = LocaleList.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= buffer.len) {
        const at_end = (i == buffer.len);
        if (at_end || buffer[i] == 0) {
            if (i > start) {
                const part = buffer[start..i];
                let bytes: CpVec<u8> = CpVec<u8>.new();
                let valid = true;
                let j: usize = 0;
                while (j < part.len) {
                    const unit = part[j];
                    let cp: u21 = 0;
                    if (unit >= 0xD800 && unit <= 0xDBFF) {
                        if (j + 1 >= part.len) {
                            valid = false;
                            break;
                        }
                        const low = part[j + 1];
                        if (low < 0xDC00 || low > 0xDFFF) {
                            valid = false;
                            break;
                        }
                        const hi_v = (unit - 0xD800) as u32;
                        const lo_v = (low - 0xDC00) as u32;
                        cp = (0x10000 + (hi_v << 10) + lo_v) as u21;
                        j += 2;
                    } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
                        valid = false;
                        break;
                    } else {
                        cp = unit as u21;
                        j += 1;
                    }
                    let enc: [4]u8 = [0; 4];
                    const n = encodeUtf8(cp, &enc);
                    for (k of 0..n) bytes.push(enc[k]);
                }
                if (valid && bytes.len > 0) {
                    result.pushUniqueSlice(bytes.asSlice());
                }
                bytes.deinit();
            }
            start = i + 1;
        }
        i += 1;
    }
    return result;
}

fn encodeUtf8(cp: u21, out: *[4]u8): usize {
    const v = cp as u32;
    if (v < 0x80) {
        out.*[0] = v as u8;
        return 1;
    } else if (v < 0x800) {
        out.*[0] = (0xC0 | (v >> 6)) as u8;
        out.*[1] = (0x80 | (v & 0x3F)) as u8;
        return 2;
    } else if (v < 0x10000) {
        out.*[0] = (0xE0 | (v >> 12)) as u8;
        out.*[1] = (0x80 | ((v >> 6) & 0x3F)) as u8;
        out.*[2] = (0x80 | (v & 0x3F)) as u8;
        return 3;
    } else {
        out.*[0] = (0xF0 | (v >> 18)) as u8;
        out.*[1] = (0x80 | ((v >> 12) & 0x3F)) as u8;
        out.*[2] = (0x80 | ((v >> 6) & 0x3F)) as u8;
        out.*[3] = (0x80 | (v & 0x3F)) as u8;
        return 4;
    }
}

/// Encodes an ASCII/UTF-8 list of locales into a Windows double-NUL UTF-16 buffer (helper/testing).
pub fn encodeWindowsLanguageBuffer(locales: []const []const u8): CpVec<u16> {
    let buf: CpVec<u16> = CpVec<u16>.new();
    for (idx of 0..locales.len) {
        const loc = locales[idx];
        for (i of 0..loc.len) {
            buf.push(loc[i] as u16);
        }
        buf.push(0);
    }
    buf.push(0);
    return buf;
}

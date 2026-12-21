// Compact Font Format (CFF 1.0 & CFF2) parser:
// CFFIndex, CFFOperand, CFFDict, CFFTopDict, CFFPrivateDict, CFFFont.
// Ported from fontkit@3.0.0 src/cff/*.js.

const std = @import("std");
import { DecodeStream, EncodeStream } from "./utils.cp";
import { CFF_STANDARD_STRINGS } from "./standard_names.cp";
import {
    CFF_STANDARD_ENCODING,
    CFF_EXPERT_ENCODING,
    CFF_ISO_ADOBE_CHARSET,
    CFF_EXPERT_CHARSET,
    CFF_EXPERT_SUBSET_CHARSET,
} from "./cff_data.cp";

pub struct CFFIndex {
    pub count: usize,
    pub offSize: u8,
    pub offsets: []u32,
    pub dataStart: usize,
    pub endOffset: usize,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8, offset: usize, isCFF2: bool): !CFFIndex {
        let s = DecodeStream.initAt(data, offset);
        const count: usize = if (isCFF2) @as(usize, try s.readU32()) else @as(usize, try s.readU16());
        if (count == 0) {
            return CFFIndex {
                count: 0,
                offSize: 0,
                offsets: try unsafe { allocator.alloc(u32, 0) },
                dataStart: s.pos,
                endOffset: s.pos,
                allocator: allocator,
            };
        }
        const offSize = try s.readU8();
        if (offSize < 1 or offSize > 4) return error.InvalidFormat;

        let offsets = try unsafe { allocator.alloc(u32, count + 1) };
        errdefer { unsafe { allocator.free(offsets); } }
        let i: usize = 0;
        while (i <= count) {
            let val: u32 = 0;
            if (offSize == 1) {
                val = @as(u32, try s.readU8());
            } else if (offSize == 2) {
                val = @as(u32, try s.readU16());
            } else if (offSize == 3) {
                val = try s.readU24();
            } else {
                val = try s.readU32();
            }
            offsets[i] = val;
            i += 1;
        }
        // CFF offsets are 1-based relative to the byte preceding the object data
        const dataStart = s.pos - 1;
        const endOffset = dataStart + @as(usize, offsets[count]);
        return CFFIndex {
            count: count,
            offSize: offSize,
            offsets: offsets,
            dataStart: dataStart,
            endOffset: if (endOffset <= data.len) endOffset else data.len,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.offsets); }
    }

    pub fn getItem(data: []const u8, index: usize): ([]const u8)? {
        if (index >= _.count) return null;
        const start = _.dataStart + @as(usize, _.offsets[index]);
        const end = _.dataStart + @as(usize, _.offsets[index + 1]);
        if (start > end or end > data.len) return null;
        return data[start..end];
    }
}

/// Decode a single CFF DICT operand (integer or real float) from a DecodeStream.
pub fn decodeCFFOperand(s: *DecodeStream, b0: u8): !f64 {
    if (b0 == 28) {
        const v = try s.readI16();
        return @as(f64, @floatFromInt(v));
    }
    if (b0 == 29) {
        const v = try s.readI32();
        return @as(f64, @floatFromInt(v));
    }
    if (b0 == 30) {
        return try decodeCFFFloat(s);
    }
    if (b0 >= 32 and b0 <= 246) {
        return @as(f64, @floatFromInt(@as(i32, b0) - 139));
    }
    if (b0 >= 247 and b0 <= 250) {
        const b1 = try s.readU8();
        return @as(f64, @floatFromInt((@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108));
    }
    if (b0 >= 251 and b0 <= 254) {
        const b1 = try s.readU8();
        return @as(f64, @floatFromInt(-(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108));
    }
    return 0.0;
}

fn decodeCFFFloat(s: *DecodeStream): !f64 {
    let buf: [64]u8 = undefined;
    let len: usize = 0;
    const nibLookup: [15][]const u8 = [
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
        ".", "E", "E-", "", "-",
    ];
    while (s.remaining() > 0) {
        const byte = try s.readU8();
        const hi = @as(usize, byte >> 4);
        const lo = @as(usize, byte & 0x0F);
        if (hi == 15) break;
        const sh = nibLookup[hi];
        if (len + sh.len < 64) {
            @memcpy(buf[len..(len + sh.len)], sh);
            len += sh.len;
        }
        if (lo == 15) break;
        const sl = nibLookup[lo];
        if (len + sl.len < 64) {
            @memcpy(buf[len..(len + sl.len)], sl);
            len += sl.len;
        }
    }
    if (len == 0) return 0.0;
    return std.fmt.parseFloat(f64, buf[0..len]) catch 0.0;
}

/// Parsed CFF Top DICT fields.
pub struct CFFTopDict {
    pub version: u32,
    pub notice: u32,
    pub fullName: u32,
    pub familyName: u32,
    pub weight: u32,
    pub isFixedPitch: bool,
    pub italicAngle: f64,
    pub underlinePosition: f64,
    pub underlineThickness: f64,
    pub fontBBox: [4]f64,
    pub fontMatrix: [6]f64,
    pub charsetOffset: usize,
    pub encodingOffset: usize,
    pub charStringsOffset: usize,
    pub privateSize: usize,
    pub privateOffset: usize,
    pub fdArrayOffset: usize,
    pub fdSelectOffset: usize,
    pub vstoreOffset: usize,
    pub isCIDFont: bool,

    pub static fn defaults(): CFFTopDict {
        return CFFTopDict {
            version: 0,
            notice: 0,
            fullName: 0,
            familyName: 0,
            weight: 0,
            isFixedPitch: false,
            italicAngle: 0.0,
            underlinePosition: -100.0,
            underlineThickness: 50.0,
            fontBBox: [0.0, 0.0, 0.0, 0.0],
            fontMatrix: [0.001, 0.0, 0.0, 0.001, 0.0, 0.0],
            charsetOffset: 0,
            encodingOffset: 0,
            charStringsOffset: 0,
            privateSize: 0,
            privateOffset: 0,
            fdArrayOffset: 0,
            fdSelectOffset: 0,
            vstoreOffset: 0,
            isCIDFont: false,
        };
    }

    pub static fn parse(data: []const u8): !CFFTopDict {
        let dict = CFFTopDict.defaults();
        let s = DecodeStream.init(data);
        let operands: [48]f64 = undefined;
        let opCount: usize = 0;

        while (s.remaining() > 0) {
            const b0 = try s.readU8();
            if (b0 <= 21) {
                let op: u16 = @as(u16, b0);
                if (b0 == 12 and s.remaining() > 0) {
                    const b1 = try s.readU8();
                    op = (12 << 8) | @as(u16, b1);
                }
                if (op == 0 and opCount >= 1) dict.version = @as(u32, @intFromFloat(operands[0]));
                if (op == 1 and opCount >= 1) dict.notice = @as(u32, @intFromFloat(operands[0]));
                if (op == 2 and opCount >= 1) dict.fullName = @as(u32, @intFromFloat(operands[0]));
                if (op == 3 and opCount >= 1) dict.familyName = @as(u32, @intFromFloat(operands[0]));
                if (op == 4 and opCount >= 1) dict.weight = @as(u32, @intFromFloat(operands[0]));
                if (op == 5 and opCount >= 4) {
                    dict.fontBBox[0] = operands[0];
                    dict.fontBBox[1] = operands[1];
                    dict.fontBBox[2] = operands[2];
                    dict.fontBBox[3] = operands[3];
                }
                if (op == 15 and opCount >= 1) dict.charsetOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == 16 and opCount >= 1) dict.encodingOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == 17 and opCount >= 1) dict.charStringsOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == 18 and opCount >= 2) {
                    dict.privateSize = @as(usize, @intFromFloat(operands[0]));
                    dict.privateOffset = @as(usize, @intFromFloat(operands[1]));
                }
                if (op == 24 and opCount >= 1) dict.vstoreOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == ((12 << 8) | 1) and opCount >= 1) dict.isFixedPitch = operands[0] != 0.0;
                if (op == ((12 << 8) | 2) and opCount >= 1) dict.italicAngle = operands[0];
                if (op == ((12 << 8) | 3) and opCount >= 1) dict.underlinePosition = operands[0];
                if (op == ((12 << 8) | 4) and opCount >= 1) dict.underlineThickness = operands[0];
                if (op == ((12 << 8) | 7) and opCount >= 6) {
                    dict.fontMatrix[0] = operands[0];
                    dict.fontMatrix[1] = operands[1];
                    dict.fontMatrix[2] = operands[2];
                    dict.fontMatrix[3] = operands[3];
                    dict.fontMatrix[4] = operands[4];
                    dict.fontMatrix[5] = operands[5];
                }
                if (op == ((12 << 8) | 30)) dict.isCIDFont = true;
                if (op == ((12 << 8) | 36) and opCount >= 1) dict.fdArrayOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == ((12 << 8) | 37) and opCount >= 1) dict.fdSelectOffset = @as(usize, @intFromFloat(operands[0]));
                opCount = 0;
            } else {
                const val = try decodeCFFOperand(&s, b0);
                if (opCount < 48) {
                    operands[opCount] = val;
                    opCount += 1;
                }
            }
        }
        return dict;
    }
}

/// Parsed CFF Private DICT fields.
pub struct CFFPrivateDict {
    pub defaultWidthX: f64,
    pub nominalWidthX: f64,
    pub subrsOffset: usize,

    pub static fn defaults(): CFFPrivateDict {
        return CFFPrivateDict {
            defaultWidthX: 0.0,
            nominalWidthX: 0.0,
            subrsOffset: 0,
        };
    }

    pub static fn parse(data: []const u8): !CFFPrivateDict {
        let dict = CFFPrivateDict.defaults();
        let s = DecodeStream.init(data);
        let operands: [48]f64 = undefined;
        let opCount: usize = 0;

        while (s.remaining() > 0) {
            const b0 = try s.readU8();
            if (b0 <= 21) {
                let op: u16 = @as(u16, b0);
                if (b0 == 12 and s.remaining() > 0) {
                    const b1 = try s.readU8();
                    op = (12 << 8) | @as(u16, b1);
                }
                if (op == 19 and opCount >= 1) dict.subrsOffset = @as(usize, @intFromFloat(operands[0]));
                if (op == 20 and opCount >= 1) dict.defaultWidthX = operands[0];
                if (op == 21 and opCount >= 1) dict.nominalWidthX = operands[0];
                opCount = 0;
            } else {
                const val = try decodeCFFOperand(&s, b0);
                if (opCount < 48) {
                    operands[opCount] = val;
                    opCount += 1;
                }
            }
        }
        return dict;
    }
}

/// Complete parsed CFF 1.0 / CFF2 font table.
pub struct CFFFont {
    pub majorVersion: u8,
    pub minorVersion: u8,
    pub hdrSize: u8,
    pub isCFF2: bool,
    pub rawData: []const u8,
    pub nameIndex: CFFIndex,
    pub topDictIndex: CFFIndex,
    pub stringIndex: CFFIndex,
    pub globalSubrIndex: CFFIndex,
    pub charStringsIndex: CFFIndex,
    pub localSubrIndex: CFFIndex,
    pub topDict: CFFTopDict,
    pub privateDict: CFFPrivateDict,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !CFFFont {
        let s = DecodeStream.init(data);
        const major = try s.readU8();
        const minor = try s.readU8();
        const hdrSize = try s.readU8();
        const isCFF2 = major >= 2;

        let nameIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let topDictIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let stringIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let globalSubrIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let charStringsIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let localSubrIndex = CFFIndex { count: 0, offSize: 0, offsets: try unsafe { allocator.alloc(u32, 0) }, dataStart: 0, endOffset: 0, allocator: allocator };
        let topDict = CFFTopDict.defaults();
        let privateDict = CFFPrivateDict.defaults();

        if (isCFF2) {
            const topDictLen = @as(usize, try s.readU16());
            const tdStart = @as(usize, hdrSize);
            if (tdStart + topDictLen <= data.len) {
                topDict = try CFFTopDict.parse(data[tdStart..(tdStart + topDictLen)]);
            }
            globalSubrIndex.deinit();
            globalSubrIndex = try CFFIndex.parse(allocator, data, tdStart + topDictLen, true);
        } else {
            nameIndex.deinit();
            nameIndex = try CFFIndex.parse(allocator, data, @as(usize, hdrSize), false);
            topDictIndex.deinit();
            topDictIndex = try CFFIndex.parse(allocator, data, nameIndex.endOffset, false);
            stringIndex.deinit();
            stringIndex = try CFFIndex.parse(allocator, data, topDictIndex.endOffset, false);
            globalSubrIndex.deinit();
            globalSubrIndex = try CFFIndex.parse(allocator, data, stringIndex.endOffset, false);

            if (tdBytes := topDictIndex.getItem(data, 0)) {
                topDict = try CFFTopDict.parse(tdBytes);
            }
        }

        if (topDict.charStringsOffset > 0 and topDict.charStringsOffset < data.len) {
            charStringsIndex.deinit();
            charStringsIndex = try CFFIndex.parse(allocator, data, topDict.charStringsOffset, isCFF2);
        }

        if (topDict.privateSize > 0 and topDict.privateOffset + topDict.privateSize <= data.len) {
            const privBytes = data[topDict.privateOffset..(topDict.privateOffset + topDict.privateSize)];
            privateDict = try CFFPrivateDict.parse(privBytes);
            if (privateDict.subrsOffset > 0 and topDict.privateOffset + privateDict.subrsOffset < data.len) {
                localSubrIndex.deinit();
                localSubrIndex = try CFFIndex.parse(allocator, data, topDict.privateOffset + privateDict.subrsOffset, isCFF2);
            }
        }

        return CFFFont {
            majorVersion: major,
            minorVersion: minor,
            hdrSize: hdrSize,
            isCFF2: isCFF2,
            rawData: data,
            nameIndex: nameIndex,
            topDictIndex: topDictIndex,
            stringIndex: stringIndex,
            globalSubrIndex: globalSubrIndex,
            charStringsIndex: charStringsIndex,
            localSubrIndex: localSubrIndex,
            topDict: topDict,
            privateDict: privateDict,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.nameIndex.deinit();
        _.topDictIndex.deinit();
        _.stringIndex.deinit();
        _.globalSubrIndex.deinit();
        _.charStringsIndex.deinit();
        _.localSubrIndex.deinit();
    }

    pub fn getString(sid: usize): ([]const u8)? {
        if (sid < CFF_STANDARD_STRINGS.len) {
            return CFF_STANDARD_STRINGS[sid];
        }
        const customIdx = sid - CFF_STANDARD_STRINGS.len;
        return _.stringIndex.getItem(_.rawData, customIdx);
    }

    pub fn getCharString(gid: usize): ([]const u8)? {
        return _.charStringsIndex.getItem(_.rawData, gid);
    }

    pub fn nGlyphs(): usize {
        return _.charStringsIndex.count;
    }

    /// Compute CFF subroutine bias per CFF specification.
    pub static fn subrBias(count: usize, isCFF2: bool): i32 {
        * = isCFF2;
        if (count < 1240) return 107;
        if (count < 33900) return 1131;
        return 32768;
    }

    pub fn getCharsetName(gid: usize): ([]const u8)? {
        if (_.topDict.charsetOffset == 0) {
            if (gid < CFF_ISO_ADOBE_CHARSET.len) return CFF_ISO_ADOBE_CHARSET[gid];
        } else if (_.topDict.charsetOffset == 1) {
            if (gid < CFF_EXPERT_CHARSET.len) return CFF_EXPERT_CHARSET[gid];
        } else if (_.topDict.charsetOffset == 2) {
            if (gid < CFF_EXPERT_SUBSET_CHARSET.len) return CFF_EXPERT_SUBSET_CHARSET[gid];
        }
        return null;
    }

    pub fn getEncodingGlyph(code: usize): u16 {
        if (_.topDict.encodingOffset == 0 and code < CFF_STANDARD_ENCODING.len) {
            return CFF_STANDARD_ENCODING[code];
        }
        if (_.topDict.encodingOffset == 1 and code < CFF_EXPERT_ENCODING.len) {
            return CFF_EXPERT_ENCODING[code];
        }
        return 0;
    }
}

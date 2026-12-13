// finl-unicode/src/grapheme_clusters.cp — UAX #29 Extended Grapheme Cluster segmentation state machine.
// Ported 1:1 from crates.io/finl_unicode@1.5.1 (`src/grapheme_clusters.rs`).

import { Vec } from "cap:collections";
import { lookupGpValue } from "./gp_data.cp";

pub const GP_EXTEND: u8 = 0x01;
pub const GP_SPACING_MARK: u8 = 0x02;
pub const GP_ZWJ: u8 = 0x03;
pub const GP_CONTROL: u8 = 0x04;
pub const GP_PREPEND: u8 = 0x05;
pub const GP_EXTENDED_GRAPHEME: u8 = 0x06;
pub const GP_REGIONAL_INDICATOR: u8 = 0x07;
pub const GP_L: u8 = 0x0C;
pub const GP_V: u8 = 0x08;
pub const GP_T: u8 = 0x09;
pub const GP_LV: u8 = 0x0D;
pub const GP_LVT: u8 = 0x0E;
pub const GP_IN_CONSONANT: u8 = 0x20;
pub const GP_IN_LINKER_BIT: u8 = 0x10;
pub const GP_IN_EXTEND_BIT: u8 = 0x40;
pub const GP_INCB_BITS: u8 = 0x70;

pub fn getGraphemeProperty(cp: u32): u8 {
    return lookupGpValue(cp);
}

fn isIncbLinker(prop: u8): bool {
    return (prop & GP_IN_LINKER_BIT) != 0;
}

fn isIncbExtend(prop: u8): bool {
    return (prop & GP_IN_EXTEND_BIT) != 0;
}

fn baseProperty(prop: u8): u8 {
    return prop & (~GP_INCB_BITS);
}

fn isExtendLike(prop: u8): bool {
    const b = baseProperty(prop);
    return b == GP_EXTEND || b == GP_SPACING_MARK || b == GP_ZWJ;
}

pub enum ClusterMachineState {
    Start,
    Precore,
    CcsBase,
    CrLf,
    HangulSyllableL,
    HangulSyllableV,
    HangulSyllableT,
    CcsExtend,
    Flag,
    Emoji,
    EmojiZWJ,
    IndicClusterStart,
    EmojiIndic,
    EmojiZWJIndic,
    Other,
}

pub enum ClusterBreak {
    None,
    Before,
    After,
}

pub struct ClusterMachine {
    state: ClusterMachineState = ClusterMachineState.Start;

    pub static fn new(): ClusterMachine {
        return ClusterMachine{ state: ClusterMachineState.Start };
    }

    pub fn findCluster(*_, c: u32): ClusterBreak {
        if (_.state == ClusterMachineState.Start) {
            return _.firstCharacter(c);
        }
        const prop = getGraphemeProperty(c);

        if (prop == 0 && _.state != ClusterMachineState.Precore) {
            return ClusterBreak.Before;
        }
        const base = baseProperty(prop);

        if (prop == GP_CONTROL) {
            if (_.state == ClusterMachineState.CrLf && c == 0x0A) {
                _.state = ClusterMachineState.Start;
                return ClusterBreak.After;
            }
            if (c == 0x0D) {
                _.state = ClusterMachineState.CrLf;
            } else {
                _.state = ClusterMachineState.Start;
            }
            return ClusterBreak.Before;
        }

        match (_.state) {
            ClusterMachineState.Start => return _.firstCharacter(c),
            ClusterMachineState.Precore => {
                * = _.firstCharacter(c);
                return ClusterBreak.None;
            },
            ClusterMachineState.HangulSyllableL => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_L) {
                    return ClusterBreak.None;
                }
                if (base == GP_V || base == GP_LV) {
                    _.state = ClusterMachineState.HangulSyllableV;
                    return ClusterBreak.None;
                }
                if (base == GP_LVT) {
                    _.state = ClusterMachineState.HangulSyllableT;
                    return ClusterBreak.None;
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    _.state = ClusterMachineState.CcsBase;
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.HangulSyllableV => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_V) {
                    return ClusterBreak.None;
                }
                if (base == GP_T) {
                    _.state = ClusterMachineState.HangulSyllableT;
                    return ClusterBreak.None;
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    _.state = ClusterMachineState.CcsBase;
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.HangulSyllableT => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_T) {
                    return ClusterBreak.None;
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    _.state = ClusterMachineState.CcsBase;
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.CcsExtend => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.Flag => {
                _.state = ClusterMachineState.Start;
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_REGIONAL_INDICATOR) {
                    _.state = ClusterMachineState.Other;
                    return ClusterBreak.None;
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    _.state = ClusterMachineState.CcsBase;
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.CrLf => {
                _.state = ClusterMachineState.Start;
                return ClusterBreak.Before;
            },
            ClusterMachineState.Emoji => return _.continueEmojiOrIndic(prop, base),
            ClusterMachineState.EmojiZWJ => return _.continueEmojiOrIndic(prop, base),
            ClusterMachineState.IndicClusterStart => return _.continueEmojiOrIndic(prop, base),
            ClusterMachineState.EmojiIndic => return _.continueEmojiOrIndic(prop, base),
            ClusterMachineState.EmojiZWJIndic => return _.continueEmojiOrIndic(prop, base),
            ClusterMachineState.CcsBase => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
            ClusterMachineState.Other => {
                if (isIncbLinker(prop)) {
                    return _.handleLinker(prop);
                }
                if (base == GP_EXTEND || base == GP_SPACING_MARK || base == GP_ZWJ) {
                    _.state = ClusterMachineState.CcsBase;
                    return ClusterBreak.None;
                }
                return ClusterBreak.Before;
            },
        }
    }

    fn continueEmojiOrIndic(*_, prop: u8, base: u8): ClusterBreak {
        const after_pict = _.state == ClusterMachineState.Emoji || _.state == ClusterMachineState.EmojiIndic;
        const armed = _.state == ClusterMachineState.IndicClusterStart ||
            _.state == ClusterMachineState.EmojiIndic ||
            _.state == ClusterMachineState.EmojiZWJIndic;

        if (armed && prop == GP_IN_CONSONANT) {
            _.state = ClusterMachineState.Other;
            return ClusterBreak.None;
        }
        if (base == GP_EXTENDED_GRAPHEME) {
            if (_.state == ClusterMachineState.EmojiZWJ || _.state == ClusterMachineState.EmojiZWJIndic) {
                _.state = ClusterMachineState.Emoji;
                return ClusterBreak.None;
            }
            return ClusterBreak.Before;
        }
        if (!isExtendLike(prop)) {
            return ClusterBreak.Before;
        }

        const next_armed = isIncbLinker(prop) || (armed && isIncbExtend(prop));
        const is_pict_ext = after_pict && base == GP_EXTEND;
        const is_pict_zwj = after_pict && base == GP_ZWJ;

        if (is_pict_ext && !next_armed) {
            _.state = ClusterMachineState.Emoji;
        } else if (is_pict_ext && next_armed) {
            _.state = ClusterMachineState.EmojiIndic;
        } else if (is_pict_zwj && !next_armed) {
            _.state = ClusterMachineState.EmojiZWJ;
        } else if (is_pict_zwj && next_armed) {
            _.state = ClusterMachineState.EmojiZWJIndic;
        } else if (next_armed) {
            _.state = ClusterMachineState.IndicClusterStart;
        } else {
            _.state = ClusterMachineState.Other;
        }
        return ClusterBreak.None;
    }

    fn handleLinker(*_, prop: u8): ClusterBreak {
        if (isExtendLike(prop)) {
            _.state = ClusterMachineState.IndicClusterStart;
            return ClusterBreak.None;
        }
        return ClusterBreak.Before;
    }

    fn firstCharacter(*_, c: u32): ClusterBreak {
        if (c == 0x0D) {
            _.state = ClusterMachineState.CrLf;
            return ClusterBreak.None;
        }
        const prop = getGraphemeProperty(c);
        if (prop == 0) {
            _.state = ClusterMachineState.Other;
            return ClusterBreak.None;
        }
        if (prop == GP_CONTROL) {
            _.state = ClusterMachineState.Start;
            return ClusterBreak.After;
        }
        if (isIncbLinker(prop)) {
            _.state = ClusterMachineState.IndicClusterStart;
            return ClusterBreak.None;
        }
        const base = baseProperty(prop);
        match (base) {
            GP_PREPEND => _.state = ClusterMachineState.Precore,
            GP_EXTEND => _.state = ClusterMachineState.CcsExtend,
            GP_SPACING_MARK => _.state = ClusterMachineState.CcsExtend,
            GP_L => _.state = ClusterMachineState.HangulSyllableL,
            GP_V => _.state = ClusterMachineState.HangulSyllableV,
            GP_T => _.state = ClusterMachineState.HangulSyllableT,
            GP_LV => _.state = ClusterMachineState.HangulSyllableV,
            GP_LVT => _.state = ClusterMachineState.HangulSyllableT,
            GP_EXTENDED_GRAPHEME => _.state = ClusterMachineState.Emoji,
            GP_REGIONAL_INDICATOR => _.state = ClusterMachineState.Flag,
            _ => _.state = ClusterMachineState.Other,
        }
        return ClusterBreak.None;
    }
}

// ============================================================================
// UTF-8 Decoding & Graphemes Zero-Copy Iterator
// ============================================================================

pub struct DecodedUtf8 {
    cp: u32 = 0;
    byte_len: usize = 0;
}

pub fn decodeUtf8At(s: []const u8, pos: usize): DecodedUtf8? {
    if (pos >= s.len) {
        return null;
    }
    const b0 = s[pos];
    if (b0 < 0x80) {
        return DecodedUtf8{ cp: u32(b0), byte_len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len) {
        const cp = (u32(b0 & 0x1F) << 6) | u32(s[pos + 1] & 0x3F);
        return DecodedUtf8{ cp: cp, byte_len: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len) {
        const cp = (u32(b0 & 0x0F) << 12) | (u32(s[pos + 1] & 0x3F) << 6) | u32(s[pos + 2] & 0x3F);
        return DecodedUtf8{ cp: cp, byte_len: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len) {
        const cp = (u32(b0 & 0x07) << 18) | (u32(s[pos + 1] & 0x3F) << 12) | (u32(s[pos + 2] & 0x3F) << 6) | u32(s[pos + 3] & 0x3F);
        return DecodedUtf8{ cp: cp, byte_len: 4 };
    }
    return DecodedUtf8{ cp: 0xFFFD, byte_len: 1 };
}

pub struct Graphemes {
    input: []const u8 = "";
    pos: usize = 0;

    pub static fn new(input: []const u8): Graphemes {
        return Graphemes{ input: input, pos: 0 };
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.input.len;
    }

    pub fn remaining(): []const u8 {
        if (_.pos >= _.input.len) {
            return "";
        }
        return _.input[_.pos .. _.input.len];
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.input.len) {
            return null;
        }
        const start = _.pos;
        let machine = ClusterMachine.new();
        while (_.pos < _.input.len) {
            const decoded_opt = decodeUtf8At(_.input, _.pos);
            if (d := decoded_opt) {
                const brk = machine.findCluster(d.cp);
                match (brk) {
                    ClusterBreak.None => {
                        _.pos += d.byte_len;
                    },
                    ClusterBreak.Before => {
                        return _.input[start .. _.pos];
                    },
                    ClusterBreak.After => {
                        _.pos += d.byte_len;
                        return _.input[start .. _.pos];
                    },
                }
            } else {
                break;
            }
        }
        return _.input[start .. _.pos];
    }
}

pub fn countGraphemes(input: []const u8): usize {
    let it = Graphemes.new(input);
    let count: usize = 0;
    while (it.next() != null) {
        count += 1;
    }
    return count;
}

pub fn collectGraphemes(input: []const u8): Vec<[]const u8> {
    let it = Graphemes.new(input);
    let out = Vec<[]const u8>.new();
    while (g := it.next()) {
        out.push(g);
    }
    return out;
}

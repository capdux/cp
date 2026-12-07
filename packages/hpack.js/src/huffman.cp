// RFC 7541 Appendix B Huffman Code Table & Codec (ported from hpack.js/lib/hpack/huffman.js)
const std = @import("std");
import { HpackError } from "./utils.cp";

pub struct HuffmanCode {
    pub bit_len: u8,
    pub code: u32,
}

pub const HUFFMAN_EOS_SYMBOL: usize = 256;

pub const HUFFMAN_ENCODE: [257]HuffmanCode = [
    HuffmanCode{ bit_len: 13, code: 0x1ff8 }, // 0
    HuffmanCode{ bit_len: 23, code: 0x7fffd8 }, // 1
    HuffmanCode{ bit_len: 28, code: 0xfffffe2 }, // 2
    HuffmanCode{ bit_len: 28, code: 0xfffffe3 }, // 3
    HuffmanCode{ bit_len: 28, code: 0xfffffe4 }, // 4
    HuffmanCode{ bit_len: 28, code: 0xfffffe5 }, // 5
    HuffmanCode{ bit_len: 28, code: 0xfffffe6 }, // 6
    HuffmanCode{ bit_len: 28, code: 0xfffffe7 }, // 7
    HuffmanCode{ bit_len: 28, code: 0xfffffe8 }, // 8
    HuffmanCode{ bit_len: 24, code: 0xffffea }, // 9
    HuffmanCode{ bit_len: 30, code: 0x3ffffffc }, // 10
    HuffmanCode{ bit_len: 28, code: 0xfffffe9 }, // 11
    HuffmanCode{ bit_len: 28, code: 0xfffffea }, // 12
    HuffmanCode{ bit_len: 30, code: 0x3ffffffd }, // 13
    HuffmanCode{ bit_len: 28, code: 0xfffffeb }, // 14
    HuffmanCode{ bit_len: 28, code: 0xfffffec }, // 15
    HuffmanCode{ bit_len: 28, code: 0xfffffed }, // 16
    HuffmanCode{ bit_len: 28, code: 0xfffffee }, // 17
    HuffmanCode{ bit_len: 28, code: 0xfffffef }, // 18
    HuffmanCode{ bit_len: 28, code: 0xffffff0 }, // 19
    HuffmanCode{ bit_len: 28, code: 0xffffff1 }, // 20
    HuffmanCode{ bit_len: 28, code: 0xffffff2 }, // 21
    HuffmanCode{ bit_len: 30, code: 0x3ffffffe }, // 22
    HuffmanCode{ bit_len: 28, code: 0xffffff3 }, // 23
    HuffmanCode{ bit_len: 28, code: 0xffffff4 }, // 24
    HuffmanCode{ bit_len: 28, code: 0xffffff5 }, // 25
    HuffmanCode{ bit_len: 28, code: 0xffffff6 }, // 26
    HuffmanCode{ bit_len: 28, code: 0xffffff7 }, // 27
    HuffmanCode{ bit_len: 28, code: 0xffffff8 }, // 28
    HuffmanCode{ bit_len: 28, code: 0xffffff9 }, // 29
    HuffmanCode{ bit_len: 28, code: 0xffffffa }, // 30
    HuffmanCode{ bit_len: 28, code: 0xffffffb }, // 31
    HuffmanCode{ bit_len: 6, code: 0x14 }, // 32
    HuffmanCode{ bit_len: 10, code: 0x3f8 }, // 33
    HuffmanCode{ bit_len: 10, code: 0x3f9 }, // 34
    HuffmanCode{ bit_len: 12, code: 0xffa }, // 35
    HuffmanCode{ bit_len: 13, code: 0x1ff9 }, // 36
    HuffmanCode{ bit_len: 6, code: 0x15 }, // 37
    HuffmanCode{ bit_len: 8, code: 0xf8 }, // 38
    HuffmanCode{ bit_len: 11, code: 0x7fa }, // 39
    HuffmanCode{ bit_len: 10, code: 0x3fa }, // 40
    HuffmanCode{ bit_len: 10, code: 0x3fb }, // 41
    HuffmanCode{ bit_len: 8, code: 0xf9 }, // 42
    HuffmanCode{ bit_len: 11, code: 0x7fb }, // 43
    HuffmanCode{ bit_len: 8, code: 0xfa }, // 44
    HuffmanCode{ bit_len: 6, code: 0x16 }, // 45
    HuffmanCode{ bit_len: 6, code: 0x17 }, // 46
    HuffmanCode{ bit_len: 6, code: 0x18 }, // 47
    HuffmanCode{ bit_len: 5, code: 0x0 }, // 48
    HuffmanCode{ bit_len: 5, code: 0x1 }, // 49
    HuffmanCode{ bit_len: 5, code: 0x2 }, // 50
    HuffmanCode{ bit_len: 6, code: 0x19 }, // 51
    HuffmanCode{ bit_len: 6, code: 0x1a }, // 52
    HuffmanCode{ bit_len: 6, code: 0x1b }, // 53
    HuffmanCode{ bit_len: 6, code: 0x1c }, // 54
    HuffmanCode{ bit_len: 6, code: 0x1d }, // 55
    HuffmanCode{ bit_len: 6, code: 0x1e }, // 56
    HuffmanCode{ bit_len: 6, code: 0x1f }, // 57
    HuffmanCode{ bit_len: 7, code: 0x5c }, // 58
    HuffmanCode{ bit_len: 8, code: 0xfb }, // 59
    HuffmanCode{ bit_len: 15, code: 0x7ffc }, // 60
    HuffmanCode{ bit_len: 6, code: 0x20 }, // 61
    HuffmanCode{ bit_len: 12, code: 0xffb }, // 62
    HuffmanCode{ bit_len: 10, code: 0x3fc }, // 63
    HuffmanCode{ bit_len: 13, code: 0x1ffa }, // 64
    HuffmanCode{ bit_len: 6, code: 0x21 }, // 65
    HuffmanCode{ bit_len: 7, code: 0x5d }, // 66
    HuffmanCode{ bit_len: 7, code: 0x5e }, // 67
    HuffmanCode{ bit_len: 7, code: 0x5f }, // 68
    HuffmanCode{ bit_len: 7, code: 0x60 }, // 69
    HuffmanCode{ bit_len: 7, code: 0x61 }, // 70
    HuffmanCode{ bit_len: 7, code: 0x62 }, // 71
    HuffmanCode{ bit_len: 7, code: 0x63 }, // 72
    HuffmanCode{ bit_len: 7, code: 0x64 }, // 73
    HuffmanCode{ bit_len: 7, code: 0x65 }, // 74
    HuffmanCode{ bit_len: 7, code: 0x66 }, // 75
    HuffmanCode{ bit_len: 7, code: 0x67 }, // 76
    HuffmanCode{ bit_len: 7, code: 0x68 }, // 77
    HuffmanCode{ bit_len: 7, code: 0x69 }, // 78
    HuffmanCode{ bit_len: 7, code: 0x6a }, // 79
    HuffmanCode{ bit_len: 7, code: 0x6b }, // 80
    HuffmanCode{ bit_len: 7, code: 0x6c }, // 81
    HuffmanCode{ bit_len: 7, code: 0x6d }, // 82
    HuffmanCode{ bit_len: 7, code: 0x6e }, // 83
    HuffmanCode{ bit_len: 7, code: 0x6f }, // 84
    HuffmanCode{ bit_len: 7, code: 0x70 }, // 85
    HuffmanCode{ bit_len: 7, code: 0x71 }, // 86
    HuffmanCode{ bit_len: 7, code: 0x72 }, // 87
    HuffmanCode{ bit_len: 8, code: 0xfc }, // 88
    HuffmanCode{ bit_len: 7, code: 0x73 }, // 89
    HuffmanCode{ bit_len: 8, code: 0xfd }, // 90
    HuffmanCode{ bit_len: 13, code: 0x1ffb }, // 91
    HuffmanCode{ bit_len: 19, code: 0x7fff0 }, // 92
    HuffmanCode{ bit_len: 13, code: 0x1ffc }, // 93
    HuffmanCode{ bit_len: 14, code: 0x3ffc }, // 94
    HuffmanCode{ bit_len: 6, code: 0x22 }, // 95
    HuffmanCode{ bit_len: 15, code: 0x7ffd }, // 96
    HuffmanCode{ bit_len: 5, code: 0x3 }, // 97
    HuffmanCode{ bit_len: 6, code: 0x23 }, // 98
    HuffmanCode{ bit_len: 5, code: 0x4 }, // 99
    HuffmanCode{ bit_len: 6, code: 0x24 }, // 100
    HuffmanCode{ bit_len: 5, code: 0x5 }, // 101
    HuffmanCode{ bit_len: 6, code: 0x25 }, // 102
    HuffmanCode{ bit_len: 6, code: 0x26 }, // 103
    HuffmanCode{ bit_len: 6, code: 0x27 }, // 104
    HuffmanCode{ bit_len: 5, code: 0x6 }, // 105
    HuffmanCode{ bit_len: 7, code: 0x74 }, // 106
    HuffmanCode{ bit_len: 7, code: 0x75 }, // 107
    HuffmanCode{ bit_len: 6, code: 0x28 }, // 108
    HuffmanCode{ bit_len: 6, code: 0x29 }, // 109
    HuffmanCode{ bit_len: 6, code: 0x2a }, // 110
    HuffmanCode{ bit_len: 5, code: 0x7 }, // 111
    HuffmanCode{ bit_len: 6, code: 0x2b }, // 112
    HuffmanCode{ bit_len: 7, code: 0x76 }, // 113
    HuffmanCode{ bit_len: 6, code: 0x2c }, // 114
    HuffmanCode{ bit_len: 5, code: 0x8 }, // 115
    HuffmanCode{ bit_len: 5, code: 0x9 }, // 116
    HuffmanCode{ bit_len: 6, code: 0x2d }, // 117
    HuffmanCode{ bit_len: 7, code: 0x77 }, // 118
    HuffmanCode{ bit_len: 7, code: 0x78 }, // 119
    HuffmanCode{ bit_len: 7, code: 0x79 }, // 120
    HuffmanCode{ bit_len: 7, code: 0x7a }, // 121
    HuffmanCode{ bit_len: 7, code: 0x7b }, // 122
    HuffmanCode{ bit_len: 15, code: 0x7ffe }, // 123
    HuffmanCode{ bit_len: 11, code: 0x7fc }, // 124
    HuffmanCode{ bit_len: 14, code: 0x3ffd }, // 125
    HuffmanCode{ bit_len: 13, code: 0x1ffd }, // 126
    HuffmanCode{ bit_len: 28, code: 0xffffffc }, // 127
    HuffmanCode{ bit_len: 20, code: 0xfffe6 }, // 128
    HuffmanCode{ bit_len: 22, code: 0x3fffd2 }, // 129
    HuffmanCode{ bit_len: 20, code: 0xfffe7 }, // 130
    HuffmanCode{ bit_len: 20, code: 0xfffe8 }, // 131
    HuffmanCode{ bit_len: 22, code: 0x3fffd3 }, // 132
    HuffmanCode{ bit_len: 22, code: 0x3fffd4 }, // 133
    HuffmanCode{ bit_len: 22, code: 0x3fffd5 }, // 134
    HuffmanCode{ bit_len: 23, code: 0x7fffd9 }, // 135
    HuffmanCode{ bit_len: 22, code: 0x3fffd6 }, // 136
    HuffmanCode{ bit_len: 23, code: 0x7fffda }, // 137
    HuffmanCode{ bit_len: 23, code: 0x7fffdb }, // 138
    HuffmanCode{ bit_len: 23, code: 0x7fffdc }, // 139
    HuffmanCode{ bit_len: 23, code: 0x7fffdd }, // 140
    HuffmanCode{ bit_len: 23, code: 0x7fffde }, // 141
    HuffmanCode{ bit_len: 24, code: 0xffffeb }, // 142
    HuffmanCode{ bit_len: 23, code: 0x7fffdf }, // 143
    HuffmanCode{ bit_len: 24, code: 0xffffec }, // 144
    HuffmanCode{ bit_len: 24, code: 0xffffed }, // 145
    HuffmanCode{ bit_len: 22, code: 0x3fffd7 }, // 146
    HuffmanCode{ bit_len: 23, code: 0x7fffe0 }, // 147
    HuffmanCode{ bit_len: 24, code: 0xffffee }, // 148
    HuffmanCode{ bit_len: 23, code: 0x7fffe1 }, // 149
    HuffmanCode{ bit_len: 23, code: 0x7fffe2 }, // 150
    HuffmanCode{ bit_len: 23, code: 0x7fffe3 }, // 151
    HuffmanCode{ bit_len: 23, code: 0x7fffe4 }, // 152
    HuffmanCode{ bit_len: 21, code: 0x1fffdc }, // 153
    HuffmanCode{ bit_len: 22, code: 0x3fffd8 }, // 154
    HuffmanCode{ bit_len: 23, code: 0x7fffe5 }, // 155
    HuffmanCode{ bit_len: 22, code: 0x3fffd9 }, // 156
    HuffmanCode{ bit_len: 23, code: 0x7fffe6 }, // 157
    HuffmanCode{ bit_len: 23, code: 0x7fffe7 }, // 158
    HuffmanCode{ bit_len: 24, code: 0xffffef }, // 159
    HuffmanCode{ bit_len: 22, code: 0x3fffda }, // 160
    HuffmanCode{ bit_len: 21, code: 0x1fffdd }, // 161
    HuffmanCode{ bit_len: 20, code: 0xfffe9 }, // 162
    HuffmanCode{ bit_len: 22, code: 0x3fffdb }, // 163
    HuffmanCode{ bit_len: 22, code: 0x3fffdc }, // 164
    HuffmanCode{ bit_len: 23, code: 0x7fffe8 }, // 165
    HuffmanCode{ bit_len: 23, code: 0x7fffe9 }, // 166
    HuffmanCode{ bit_len: 21, code: 0x1fffde }, // 167
    HuffmanCode{ bit_len: 23, code: 0x7fffea }, // 168
    HuffmanCode{ bit_len: 22, code: 0x3fffdd }, // 169
    HuffmanCode{ bit_len: 22, code: 0x3fffde }, // 170
    HuffmanCode{ bit_len: 24, code: 0xfffff0 }, // 171
    HuffmanCode{ bit_len: 21, code: 0x1fffdf }, // 172
    HuffmanCode{ bit_len: 22, code: 0x3fffdf }, // 173
    HuffmanCode{ bit_len: 23, code: 0x7fffeb }, // 174
    HuffmanCode{ bit_len: 23, code: 0x7fffec }, // 175
    HuffmanCode{ bit_len: 21, code: 0x1fffe0 }, // 176
    HuffmanCode{ bit_len: 21, code: 0x1fffe1 }, // 177
    HuffmanCode{ bit_len: 22, code: 0x3fffe0 }, // 178
    HuffmanCode{ bit_len: 21, code: 0x1fffe2 }, // 179
    HuffmanCode{ bit_len: 23, code: 0x7fffed }, // 180
    HuffmanCode{ bit_len: 22, code: 0x3fffe1 }, // 181
    HuffmanCode{ bit_len: 23, code: 0x7fffee }, // 182
    HuffmanCode{ bit_len: 23, code: 0x7fffef }, // 183
    HuffmanCode{ bit_len: 20, code: 0xfffea }, // 184
    HuffmanCode{ bit_len: 22, code: 0x3fffe2 }, // 185
    HuffmanCode{ bit_len: 22, code: 0x3fffe3 }, // 186
    HuffmanCode{ bit_len: 22, code: 0x3fffe4 }, // 187
    HuffmanCode{ bit_len: 23, code: 0x7ffff0 }, // 188
    HuffmanCode{ bit_len: 22, code: 0x3fffe5 }, // 189
    HuffmanCode{ bit_len: 22, code: 0x3fffe6 }, // 190
    HuffmanCode{ bit_len: 23, code: 0x7ffff1 }, // 191
    HuffmanCode{ bit_len: 26, code: 0x3ffffe0 }, // 192
    HuffmanCode{ bit_len: 26, code: 0x3ffffe1 }, // 193
    HuffmanCode{ bit_len: 20, code: 0xfffeb }, // 194
    HuffmanCode{ bit_len: 19, code: 0x7fff1 }, // 195
    HuffmanCode{ bit_len: 22, code: 0x3fffe7 }, // 196
    HuffmanCode{ bit_len: 23, code: 0x7ffff2 }, // 197
    HuffmanCode{ bit_len: 22, code: 0x3fffe8 }, // 198
    HuffmanCode{ bit_len: 25, code: 0x1ffffec }, // 199
    HuffmanCode{ bit_len: 26, code: 0x3ffffe2 }, // 200
    HuffmanCode{ bit_len: 26, code: 0x3ffffe3 }, // 201
    HuffmanCode{ bit_len: 26, code: 0x3ffffe4 }, // 202
    HuffmanCode{ bit_len: 27, code: 0x7ffffde }, // 203
    HuffmanCode{ bit_len: 27, code: 0x7ffffdf }, // 204
    HuffmanCode{ bit_len: 26, code: 0x3ffffe5 }, // 205
    HuffmanCode{ bit_len: 24, code: 0xfffff1 }, // 206
    HuffmanCode{ bit_len: 25, code: 0x1ffffed }, // 207
    HuffmanCode{ bit_len: 19, code: 0x7fff2 }, // 208
    HuffmanCode{ bit_len: 21, code: 0x1fffe3 }, // 209
    HuffmanCode{ bit_len: 26, code: 0x3ffffe6 }, // 210
    HuffmanCode{ bit_len: 27, code: 0x7ffffe0 }, // 211
    HuffmanCode{ bit_len: 27, code: 0x7ffffe1 }, // 212
    HuffmanCode{ bit_len: 26, code: 0x3ffffe7 }, // 213
    HuffmanCode{ bit_len: 27, code: 0x7ffffe2 }, // 214
    HuffmanCode{ bit_len: 24, code: 0xfffff2 }, // 215
    HuffmanCode{ bit_len: 21, code: 0x1fffe4 }, // 216
    HuffmanCode{ bit_len: 21, code: 0x1fffe5 }, // 217
    HuffmanCode{ bit_len: 26, code: 0x3ffffe8 }, // 218
    HuffmanCode{ bit_len: 26, code: 0x3ffffe9 }, // 219
    HuffmanCode{ bit_len: 28, code: 0xffffffd }, // 220
    HuffmanCode{ bit_len: 27, code: 0x7ffffe3 }, // 221
    HuffmanCode{ bit_len: 27, code: 0x7ffffe4 }, // 222
    HuffmanCode{ bit_len: 27, code: 0x7ffffe5 }, // 223
    HuffmanCode{ bit_len: 20, code: 0xfffec }, // 224
    HuffmanCode{ bit_len: 24, code: 0xfffff3 }, // 225
    HuffmanCode{ bit_len: 20, code: 0xfffed }, // 226
    HuffmanCode{ bit_len: 21, code: 0x1fffe6 }, // 227
    HuffmanCode{ bit_len: 22, code: 0x3fffe9 }, // 228
    HuffmanCode{ bit_len: 21, code: 0x1fffe7 }, // 229
    HuffmanCode{ bit_len: 21, code: 0x1fffe8 }, // 230
    HuffmanCode{ bit_len: 23, code: 0x7ffff3 }, // 231
    HuffmanCode{ bit_len: 22, code: 0x3fffea }, // 232
    HuffmanCode{ bit_len: 22, code: 0x3fffeb }, // 233
    HuffmanCode{ bit_len: 25, code: 0x1ffffee }, // 234
    HuffmanCode{ bit_len: 25, code: 0x1ffffef }, // 235
    HuffmanCode{ bit_len: 24, code: 0xfffff4 }, // 236
    HuffmanCode{ bit_len: 24, code: 0xfffff5 }, // 237
    HuffmanCode{ bit_len: 26, code: 0x3ffffea }, // 238
    HuffmanCode{ bit_len: 23, code: 0x7ffff4 }, // 239
    HuffmanCode{ bit_len: 26, code: 0x3ffffeb }, // 240
    HuffmanCode{ bit_len: 27, code: 0x7ffffe6 }, // 241
    HuffmanCode{ bit_len: 26, code: 0x3ffffec }, // 242
    HuffmanCode{ bit_len: 26, code: 0x3ffffed }, // 243
    HuffmanCode{ bit_len: 27, code: 0x7ffffe7 }, // 244
    HuffmanCode{ bit_len: 27, code: 0x7ffffe8 }, // 245
    HuffmanCode{ bit_len: 27, code: 0x7ffffe9 }, // 246
    HuffmanCode{ bit_len: 27, code: 0x7ffffea }, // 247
    HuffmanCode{ bit_len: 27, code: 0x7ffffeb }, // 248
    HuffmanCode{ bit_len: 28, code: 0xffffffe }, // 249
    HuffmanCode{ bit_len: 27, code: 0x7ffffec }, // 250
    HuffmanCode{ bit_len: 27, code: 0x7ffffed }, // 251
    HuffmanCode{ bit_len: 27, code: 0x7ffffee }, // 252
    HuffmanCode{ bit_len: 27, code: 0x7ffffef }, // 253
    HuffmanCode{ bit_len: 27, code: 0x7fffff0 }, // 254
    HuffmanCode{ bit_len: 26, code: 0x3ffffee }, // 255
    HuffmanCode{ bit_len: 30, code: 0x3fffffff }, // 256
];

pub struct HuffmanNode {
    pub left: u16 = 0,
    pub right: u16 = 0,
    pub sym: i16 = -1,
}

pub const HUFFMAN_MAX_NODES: usize = 520;

pub struct HuffmanTrie {
    pub nodes: [HUFFMAN_MAX_NODES]HuffmanNode = undefined,
    pub count: usize = 1,

    pub static fn build(): HuffmanTrie {
        let trie = HuffmanTrie{};
        trie.nodes[0] = HuffmanNode{};
        trie.count = 1;
        for (sym of 0..257) {
            const entry = HUFFMAN_ENCODE[sym];
            let cur: usize = 0;
            let b: usize = entry.bit_len as usize;
            while (b > 0) {
                b -= 1;
                const shift: u5 = b as u5;
                const bit = (entry.code >> shift) & 1;
                if (bit == 0) {
                    if (trie.nodes[cur].left == 0) {
                        const next = trie.count;
                        trie.nodes[next] = HuffmanNode{};
                        trie.nodes[cur].left = next as u16;
                        trie.count += 1;
                    }
                    cur = trie.nodes[cur].left as usize;
                } else {
                    if (trie.nodes[cur].right == 0) {
                        const next = trie.count;
                        trie.nodes[next] = HuffmanNode{};
                        trie.nodes[cur].right = next as u16;
                        trie.count += 1;
                    }
                    cur = trie.nodes[cur].right as usize;
                }
            }
            trie.nodes[cur].sym = sym as i16;
        }
        return trie;
    }
}

/// Compute encoded byte length for a byte slice using RFC 7541 Huffman coding.
pub fn encodedHuffmanLen(input: []const u8): usize {
    let bits: usize = 0;
    for (i of 0..input.len) {
        bits += HUFFMAN_ENCODE[input[i]].bit_len as usize;
    }
    return (bits + 7) / 8;
}

/// Encode `input` bytes using RFC 7541 Huffman coding with 1-bit EOS padding.
pub fn encodeHuffman(allocator: std.mem.Allocator, input: []const u8): HpackError![]u8 {
    const out_len = encodedHuffmanLen(input);
    let out = allocator.alloc(u8, out_len) catch return HpackError.OutOfMemory;
    let out_idx: usize = 0;
    let acc: u64 = 0;
    let acc_bits: usize = 0;
    for (i of 0..input.len) {
        const entry = HUFFMAN_ENCODE[input[i]];
        const blen = entry.bit_len as usize;
        const shift: u6 = blen as u6;
        acc = (acc << shift) | (entry.code as u64);
        acc_bits += blen;
        while (acc_bits >= 8) {
            acc_bits -= 8;
            const s: u6 = acc_bits as u6;
            out[out_idx] = ((acc >> s) & 0xff) as u8;
            out_idx += 1;
        }
    }
    if (acc_bits > 0) {
        const pad = 8 - acc_bits;
        const ps: u6 = pad as u6;
        const pad_mask: u64 = (@as(u64, 1) << ps) - 1;
        out[out_idx] = (((acc << ps) | pad_mask) & 0xff) as u8;
        out_idx += 1;
    }
    return out[0..out_idx];
}

/// Decode RFC 7541 Huffman-encoded bytes with strict EOS & padding validation.
pub fn decodeHuffman(allocator: std.mem.Allocator, input: []const u8): HpackError![]u8 {
    const trie = HuffmanTrie.build();
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let cur: usize = 0;
    let pending_bits: usize = 0;
    let pending_all_ones = true;
    for (i of 0..input.len) {
        const byte = input[i];
        let bit_idx: usize = 8;
        while (bit_idx > 0) {
            bit_idx -= 1;
            const shift: u3 = bit_idx as u3;
            const bit = (byte >> shift) & 1;
            if (bit == 0) {
                pending_all_ones = false;
                const next = trie.nodes[cur].left;
                if (next == 0) return HpackError.InvalidHuffmanCode;
                cur = next as usize;
            } else {
                const next = trie.nodes[cur].right;
                if (next == 0) return HpackError.InvalidHuffmanCode;
                cur = next as usize;
            }
            pending_bits += 1;
            const sym = trie.nodes[cur].sym;
            if (sym >= 0) {
                if ((sym as usize) == HUFFMAN_EOS_SYMBOL) return HpackError.EosInEncoding;
                out.append(allocator, sym as u8) catch return HpackError.OutOfMemory;
                cur = 0;
                pending_bits = 0;
                pending_all_ones = true;
            }
        }
    }
    if (pending_bits > 7) return HpackError.InvalidHuffmanPadding;
    if (pending_bits > 0 && !pending_all_ones) return HpackError.InvalidHuffmanPadding;
    return out.toOwnedSlice(allocator) catch return HpackError.OutOfMemory;
}

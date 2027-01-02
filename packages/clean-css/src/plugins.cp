// clean-css/src/plugins.cp — Plugin hooks, VLQ source-map helpers & batch minification
// Mirrors lib/options/plugins.js, lib/reader/apply-source-maps.js, and batch helpers in lib/clean.js
import { strEq, eqIgnoreCase, trim } from "cap:ascii";
import { TokenKind, CssToken } from "./utils.cp";
import { CleanCssOptions, MinifyOutput } from "./options.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// Plugin Hook Registry (mirrors lib/options/plugins.js)
// ---------------------------------------------------------------------------
pub struct PluginDescriptor {
    pub name: string = "",
    pub level1_value: bool = false,
    pub level1_property: bool = false,
    pub level2_block: bool = false,
}

pub struct PluginRegistry {
    pub plugins: ManagedVec<PluginDescriptor> = ManagedVec<PluginDescriptor>.init(std.heap.page_allocator),

    pub static fn init(): PluginRegistry {
        return PluginRegistry{
            plugins: ManagedVec<PluginDescriptor>.init(std.heap.page_allocator),
        };
    }

    pub fn register(*_, allocator: std.mem.Allocator, plugin: PluginDescriptor)! {
        if (_.plugins.buf.len == 0) _.plugins.alloc = allocator;
        _.plugins.push(plugin)?;
    }

    pub fn count(): usize {
        return _.plugins.items.len;
    }

    pub fn hasLevel1Plugins(): bool {
        let i: usize = 0;
        while (i < _.plugins.items.len) {
            if (_.plugins.items[i].level1_value || _.plugins.items[i].level1_property) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn hasLevel2Plugins(): bool {
        let i: usize = 0;
        while (i < _.plugins.items.len) {
            if (_.plugins.items[i].level2_block) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.plugins.deinit();
    }
}

// ---------------------------------------------------------------------------
// Base64 VLQ Codec for CSS Source Maps (mirrors source-maps.js / apply-source-maps.js)
// ---------------------------------------------------------------------------
pub const VLQ_BASE64_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

pub fn encodeVlqValue(allocator: std.mem.Allocator, value: i64, out: *OwnedBytes)! {
    * = allocator;
    let vlq: u64 = if (value < 0)
        (((-value) as u64) << 1) | 1
    else
        ((value as u64) << 1);

    let cont = true;
    while (cont) {
        let digit: u8 = (vlq & 0x1F) as u8;
        vlq = vlq >> 5;
        if (vlq > 0) {
            digit = digit | 0x20;
        } else {
            cont = false;
        }
        out.appendByte(VLQ_BASE64_CHARS[digit as usize])?;
    }
}

pub struct VlqDecodeResult {
    pub value: i64 = 0,
    pub next_pos: usize = 0,
    pub valid: bool = false,
}

pub fn decodeVlqValue(input: string, start: usize): VlqDecodeResult {
    let result: u64 = 0;
    let shift: u6 = 0;
    let pos = start;

    while (pos < input.len) {
        let idx = base64Index(input[pos]) ?? return VlqDecodeResult{ valid: false };
        pos += 1;
        let cont = (idx & 0x20) != 0;
        let digit: u64 = (idx & 0x1F) as u64;
        result = result | (digit << shift);
        if (!cont) {
            let is_neg = (result & 1) == 1;
            let mag = (result >> 1) as i64;
            let signed_val = if (is_neg) -mag else mag;
            return VlqDecodeResult{
                value: signed_val,
                next_pos: pos,
                valid: true,
            };
        }
        if (shift >= 55) return VlqDecodeResult{ valid: false };
        shift += 5;
    }

    return VlqDecodeResult{ valid: false };
}

fn base64Index(ch: u8): u8? {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return null;
}

// ---------------------------------------------------------------------------
// Source Map Mapping Entry & Generator
// ---------------------------------------------------------------------------
pub struct SourceMapping {
    pub gen_line: i64 = 0,
    pub gen_col: i64 = 0,
    pub src_idx: i64 = 0,
    pub orig_line: i64 = 0,
    pub orig_col: i64 = 0,
}

pub struct SourceMapBuilder {
    pub mappings: ManagedVec<SourceMapping> = ManagedVec<SourceMapping>.init(std.heap.page_allocator),

    pub static fn init(): SourceMapBuilder {
        return SourceMapBuilder{
            mappings: ManagedVec<SourceMapping>.init(std.heap.page_allocator),
        };
    }

    pub fn addMapping(*_, allocator: std.mem.Allocator, m: SourceMapping)! {
        if (_.mappings.buf.len == 0) _.mappings.alloc = allocator;
        _.mappings.push(m)?;
    }

    pub fn encodeMappings(allocator: std.mem.Allocator): string! {
        let out = OwnedBytes.init(allocator);

        let prev_gen_line: i64 = 0;
        let prev_gen_col: i64 = 0;
        let prev_src_idx: i64 = 0;
        let prev_orig_line: i64 = 0;
        let prev_orig_col: i64 = 0;

        let i: usize = 0;
        while (i < _.mappings.items.len) {
            let m = _.mappings.items[i];
            if (m.gen_line > prev_gen_line) {
                let diff = m.gen_line - prev_gen_line;
                let k: i64 = 0;
                while (k < diff) {
                    out.appendByte(';')?;
                    k += 1;
                }
                prev_gen_line = m.gen_line;
                prev_gen_col = 0;
            } else if (i > 0) {
                out.appendByte(',')?;
            }

            encodeVlqValue(allocator, m.gen_col - prev_gen_col, *out)?;
            encodeVlqValue(allocator, m.src_idx - prev_src_idx, *out)?;
            encodeVlqValue(allocator, m.orig_line - prev_orig_line, *out)?;
            encodeVlqValue(allocator, m.orig_col - prev_orig_col, *out)?;

            prev_gen_col = m.gen_col;
            prev_src_idx = m.src_idx;
            prev_orig_line = m.orig_line;
            prev_orig_col = m.orig_col;
            i += 1;
        }

        return out.toOwnedSlice();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.mappings.deinit();
    }
}

// ---------------------------------------------------------------------------
// Batch Minification Entry & Result (mirrors minifyInBatchesFromHash in lib/clean.js)
// ---------------------------------------------------------------------------
pub struct BatchInput {
    pub key: string,
    pub styles: string,
}

pub struct BatchOutputEntry {
    pub key: string,
    pub output: MinifyOutput,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { allocator.free(_.key); }
        _.key = "";
        _.output.deinit(allocator);
    }
}

pub struct BatchOutput {
    pub entries: ManagedVec<BatchOutputEntry> = ManagedVec<BatchOutputEntry>.init(std.heap.page_allocator),

    pub static fn init(): BatchOutput {
        return BatchOutput{
            entries: ManagedVec<BatchOutputEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn get(key: string): MinifyOutput? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                return _.entries.items[i].output;
            }
            i += 1;
        }
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }
}

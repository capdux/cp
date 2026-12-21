// Source: npm/hmac-drbg@1.0.1 (https://github.com/indutny/hmac-drbg, MIT) | Upstream LOC: 113 -> CP LOC: 125 (110.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { HashAlg, StreamingHmac, MAX_DIGEST_LEN, digestLen, digestHex } from "cap:crypto";

pub enum Encoding { raw, hex, utf8 }
pub const DrbgError = error{ NotEnoughEntropy, ReseedRequired, InvalidHex };

pub struct Options {
    pub hash: HashAlg = .Sha256,
    pub predResist: bool = false,
    pub minEntropy: usize = 0,
    pub entropy: []const u8,
    pub entropyEnc: Encoding = .hex,
    pub nonce: ([]const u8)? = null,
    pub nonceEnc: Encoding = .hex,
    pub pers: ([]const u8)? = null,
    pub persEnc: Encoding = .hex,
}

pub fn hmacStrength(alg: HashAlg): usize {
    return switch (alg) {
        .Sha1 => 128,
        .Sha224, .Sha256 => 192,
        .Sha384, .Sha512, .Blake2b256, .Blake2s256 => 256,
    };
}

fn hexNibble(c: u8): !u8 {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return DrbgError.InvalidHex;
}

pub fn decodeInput(alloc: std.mem.Allocator, data: []const u8, enc: Encoding): ![]u8 {
    if (enc != .hex) return unsafe { alloc.dupe(u8, data) };
    if ((data.len & 1) != 0) return DrbgError.InvalidHex;
    let out = try unsafe { alloc.alloc(u8, data.len / 2) };
    errdefer { unsafe { alloc.free(out); } }
    for (i of 0..out.len) { out[i] = ((try hexNibble(data[i * 2])) << 4) | (try hexNibble(data[i * 2 + 1])); }
    return out;
}

pub struct HmacDRBG {
    pub hash: HashAlg,
    pub predResist: bool,
    pub outLen: usize,
    pub minEntropy: usize,
    pub reseedCount: u64,
    pub reseedInterval: u64,
    k_buf: [MAX_DIGEST_LEN]u8,
    v_buf: [MAX_DIGEST_LEN]u8,

    pub static fn init(alloc: std.mem.Allocator, options: Options): !HmacDRBG {
        const dlen = digestLen(options.hash);
        const min_ent = if (options.minEntropy > 0) options.minEntropy else hmacStrength(options.hash);
        const entropy = try decodeInput(alloc, options.entropy, options.entropyEnc); defer unsafe { alloc.free(entropy); }
        if (entropy.len < min_ent / 8) return DrbgError.NotEnoughEntropy;
        const nonce = if (n := options.nonce) try decodeInput(alloc, n, options.nonceEnc) else try unsafe { alloc.alloc(u8, 0) }; defer unsafe { alloc.free(nonce); }
        const pers = if (p := options.pers) try decodeInput(alloc, p, options.persEnc) else try unsafe { alloc.alloc(u8, 0) }; defer unsafe { alloc.free(pers); }
        let self = HmacDRBG{
            .hash = options.hash, .predResist = options.predResist, .outLen = dlen * 8,
            .minEntropy = min_ent, .reseedCount = 1, .reseedInterval = 0x1000000000000,
            .k_buf = undefined, .v_buf = undefined,
        };
        @memset(&self.k_buf, 0x00);
        @memset(&self.v_buf, 0x01);
        let seed = OwnedBytes.init(alloc); defer seed.deinit();
        try seed.appendSlice(entropy);
        try seed.appendSlice(nonce);
        try seed.appendSlice(pers);
        self.update(seed.items);
        return self;
    }

    pub fn update(*_, seed: ([]const u8)?) {
        const n = _.outLen / 8;
        let kmac = StreamingHmac.init(_.hash, _.k_buf[0..n]);
        kmac.update(_.v_buf[0..n]); kmac.update("\x00");
        if (s := seed) kmac.update(s);
        * = kmac.final(_.k_buf[0..n]) catch unreachable;
        let vmac = StreamingHmac.init(_.hash, _.k_buf[0..n]);
        vmac.update(_.v_buf[0..n]); * = vmac.final(_.v_buf[0..n]) catch unreachable;
        const s = seed orelse return;
        let kmac2 = StreamingHmac.init(_.hash, _.k_buf[0..n]);
        kmac2.update(_.v_buf[0..n]); kmac2.update("\x01"); kmac2.update(s);
        * = kmac2.final(_.k_buf[0..n]) catch unreachable;
        let vmac2 = StreamingHmac.init(_.hash, _.k_buf[0..n]);
        vmac2.update(_.v_buf[0..n]); * = vmac2.final(_.v_buf[0..n]) catch unreachable;
    }

    pub fn reseed(*_, alloc: std.mem.Allocator, entropy: []const u8, entropyEnc: Encoding, add: ([]const u8)?, addEnc: Encoding): !void {
        const ent = try decodeInput(alloc, entropy, entropyEnc); defer unsafe { alloc.free(ent); }
        if (ent.len < _.minEntropy / 8) return DrbgError.NotEnoughEntropy;
        let seed = OwnedBytes.init(alloc); defer seed.deinit();
        try seed.appendSlice(ent);
        if (a := add) { const extra = try decodeInput(alloc, a, addEnc); defer unsafe { alloc.free(extra); } try seed.appendSlice(extra); }
        _.update(seed.items);
        _.reseedCount = 1;
    }

    pub fn generate(*_, alloc: std.mem.Allocator, len: usize, add: ([]const u8)?, addEnc: Encoding): ![]u8 {
        if (_.reseedCount > _.reseedInterval) return DrbgError.ReseedRequired;
        const extra: ([]u8)? = if (a := add) try decodeInput(alloc, a, addEnc) else null;
        defer if (e := extra) unsafe { alloc.free(e); }
        if (e := extra) _.update(e);
        const n = _.outLen / 8;
        let out = try unsafe { alloc.alloc(u8, len) }; errdefer unsafe { alloc.free(out); }
        let pos: usize = 0;
        while (pos < len) {
            let vmac = StreamingHmac.init(_.hash, _.k_buf[0..n]);
            vmac.update(_.v_buf[0..n]); * = vmac.final(_.v_buf[0..n]) catch unreachable;
            const take = @min(n, len - pos);
            @memcpy(out[pos .. pos + take], _.v_buf[0..take]);
            pos += take;
        }
        _.update(if (e := extra) e else null);
        _.reseedCount += 1;
        return out;
    }

    pub fn generateHex(*_, alloc: std.mem.Allocator, len: usize, add: ([]const u8)?, addEnc: Encoding): ![]u8 {
        const raw = try _.generate(alloc, len, add, addEnc); defer unsafe { alloc.free(raw); } return digestHex(alloc, raw);
    }
}

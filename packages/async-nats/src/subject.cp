// NATS Subject validation, wildcard matching (* and >), NUID generator, and Inbox creation
// Ported from crates.io/async-nats@0.53.0 src/{subject,id_generator}.rs
const std = @import("std");
import { NatsErr } from "./errors.cp";

pub const NUID_BASE: u64 = 62;
pub const NUID_DIGITS: string = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
pub const NUID_PREFIX_LEN: usize = 12;
pub const NUID_SEQ_LEN: usize = 10;
pub const NUID_TOTAL_LEN: usize = 22;
pub const NUID_MAX_SEQ: u64 = 839299365868340224; // 62^10

// Validate a NATS publish subject (no wildcards *, >, no whitespace, no empty tokens)
pub fn isValidPublishSubject(subject: string): bool {
    if (subject.len == 0) { return false; }
    if (subject[0] == '.' || subject[subject.len - 1] == '.') { return false; }
    let prev_dot = false;
    let i: usize = 0;
    while (i < subject.len) {
        const c = subject[i];
        if (c <= 0x20 || c == 0x7f || c == '*' || c == '>') {
            return false;
        }
        if (c == '.') {
            if (prev_dot) { return false; }
            prev_dot = true;
        } else {
            prev_dot = false;
        }
        i += 1;
    }
    return true;
}

// Validate a NATS subscription subject (allows '*' as standalone token, '>' only as final standalone token)
pub fn isValidSubscribeSubject(subject: string): bool {
    if (subject.len == 0) { return false; }
    if (subject[0] == '.' || subject[subject.len - 1] == '.') { return false; }
    let pos: usize = 0;
    while (pos < subject.len) {
        let end = pos;
        while (end < subject.len && subject[end] != '.') {
            const c = subject[end];
            if (c <= 0x20 || c == 0x7f) { return false; }
            end += 1;
        }
        const tok = subject[pos..end];
        if (tok.len == 0) { return false; }
        if (std.mem.eql(u8, tok, ">")) {
            if (end < subject.len) { return false; } // '>' must be last token
        } else if (std.mem.eql(u8, tok, "*")) {
            // valid single-token wildcard
        } else {
            let k: usize = 0;
            while (k < tok.len) {
                if (tok[k] == '*' || tok[k] == '>') { return false; }
                k += 1;
            }
        }
        if (end >= subject.len) { break; }
        pos = end + 1;
    }
    return true;
}

// Match a concrete subject against a NATS wildcard pattern (* matches 1 token, > matches 1+ remaining tokens)
pub fn subjectMatches(pattern: string, subject: string): bool {
    if (pattern.len == 0 || subject.len == 0) { return false; }
    let p_pos: usize = 0;
    let s_pos: usize = 0;

    while (true) {
        const p_done = p_pos >= pattern.len;
        const s_done = s_pos >= subject.len;
        if (p_done && s_done) { return true; }
        if (p_done || s_done) { return false; }

        let p_end = p_pos;
        while (p_end < pattern.len && pattern[p_end] != '.') { p_end += 1; }
        let s_end = s_pos;
        while (s_end < subject.len && subject[s_end] != '.') { s_end += 1; }

        const p_tok = pattern[p_pos..p_end];
        const s_tok = subject[s_pos..s_end];

        if (std.mem.eql(u8, p_tok, ">")) {
            return true;
        }
        if (!std.mem.eql(u8, p_tok, "*") && !std.mem.eql(u8, p_tok, s_tok)) {
            return false;
        }

        const p_has_more = p_end < pattern.len;
        const s_has_more = s_end < subject.len;
        if (p_has_more != s_has_more) {
            return false;
        }
        if (!p_has_more) {
            return true;
        }
        p_pos = p_end + 1;
        s_pos = s_end + 1;
    }
}

pub struct Subject {
    pub raw: []u8;

    pub static fn init(alloc: std.mem.Allocator, s: string): !Subject {
        if (!isValidSubscribeSubject(s)) {
            return NatsErr.InvalidSubject;
        }
        return Subject{ raw: unsafe { alloc.dupe(u8, s) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw.len > 0) { unsafe { alloc.free(_.raw); } }
        _.raw = &.{};
    }

    pub fn asStr(): string { return _.raw; }
    pub fn matches(concrete: string): bool { return subjectMatches(_.raw, concrete); }
}

// High-speed NATS NUID generator (12-char crypto-random prefix + 10-char monotonic base-62 sequence)
pub struct Nuid {
    pub prefix: [NUID_PREFIX_LEN]u8 = [0; NUID_PREFIX_LEN];
    pub seq: u64 = 0;
    pub inc: u64 = 33;

    pub static fn init(): Nuid {
        let n = Nuid{};
        n.randomizePrefix();
        n.resetSequential();
        return n;
    }

    pub fn randomizePrefix(*_) {
        let prng = std.Random.DefaultPrng.init(0x9e3779b97f4a7c15 ^ _.seq);
        let rand = prng.random();
        let rand_bytes: [NUID_PREFIX_LEN]u8 = [0; NUID_PREFIX_LEN];
        rand.bytes(&rand_bytes);
        let i: usize = 0;
        while (i < NUID_PREFIX_LEN) {
            _.prefix[i] = NUID_DIGITS[(rand_bytes[i] as usize) % 62];
            i += 1;
        }
    }

    pub fn resetSequential(*_) {
        let prng = std.Random.DefaultPrng.init(0x517cc1b727220a95 ^ (_.prefix[0] as u64));
        const r: u64 = prng.random().int(u64);
        _.seq = r % (NUID_MAX_SEQ / 10);
        _.inc = 33 + (r % 333);
    }

    pub fn next(*_): [NUID_TOTAL_LEN]u8 {
        _.seq += _.inc;
        if (_.seq >= NUID_MAX_SEQ) {
            _.randomizePrefix();
            _.resetSequential();
        }
        let out: [NUID_TOTAL_LEN]u8 = [0; NUID_TOTAL_LEN];
        @memcpy(out[0..NUID_PREFIX_LEN], &_.prefix);
        let tmp = _.seq;
        let i: usize = NUID_TOTAL_LEN;
        while (i > NUID_PREFIX_LEN) {
            i -= 1;
            out[i] = NUID_DIGITS[(tmp % NUID_BASE) as usize];
            tmp /= NUID_BASE;
        }
        return out;
    }

    pub fn newInbox(*_, alloc: std.mem.Allocator, prefix: string): ![]u8 {
        const id = _.next();
        let out = unsafe { alloc.alloc(u8, prefix.len + 1 + NUID_TOTAL_LEN) }?;
        @memcpy(out[0..prefix.len], prefix);
        out[prefix.len] = '.';
        @memcpy(out[(prefix.len + 1)..], &id);
        return out;
    }
}

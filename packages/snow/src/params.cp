// Noise Protocol parameter definitions and handshake pattern token expansion.
// Ported 1:1 from `snow/src/params/mod.rs` and `snow/src/params/patterns.rs`.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { MAX_HANDSHAKE_MESSAGES, MAX_TOKENS_PER_MSG, MAX_MODIFIERS } from "./constants.cp";
import { SnowError, PatternProblem } from "./error.cp";

pub enum BaseChoice {
    Noise,

    pub static fn parse(s: []const u8): BaseChoice? {
        if (std.mem.eql(u8, s, "Noise")) return BaseChoice.Noise;
        return null;
    }
    pub fn toStr(): []const u8 { return "Noise"; }
}

pub enum DHChoice {
    Curve25519,
    Curve448,

    pub static fn parse(s: []const u8): DHChoice? {
        if (std.mem.eql(u8, s, "25519")) return DHChoice.Curve25519;
        if (std.mem.eql(u8, s, "448")) return DHChoice.Curve448;
        return null;
    }
    pub fn toStr(): []const u8 {
        return switch (_) { .Curve25519 => "25519", .Curve448 => "448" };
    }
}

pub enum CipherChoice {
    ChaChaPoly,
    AESGCM,

    pub static fn parse(s: []const u8): CipherChoice? {
        if (std.mem.eql(u8, s, "ChaChaPoly")) return CipherChoice.ChaChaPoly;
        if (std.mem.eql(u8, s, "AESGCM")) return CipherChoice.AESGCM;
        return null;
    }
    pub fn toStr(): []const u8 {
        return switch (_) { .ChaChaPoly => "ChaChaPoly", .AESGCM => "AESGCM" };
    }
}

pub enum HashChoice {
    SHA256,
    SHA512,
    Blake2s,
    Blake2b,

    pub static fn parse(s: []const u8): HashChoice? {
        if (std.mem.eql(u8, s, "SHA256")) return HashChoice.SHA256;
        if (std.mem.eql(u8, s, "SHA512")) return HashChoice.SHA512;
        if (std.mem.eql(u8, s, "BLAKE2s")) return HashChoice.Blake2s;
        if (std.mem.eql(u8, s, "BLAKE2b")) return HashChoice.Blake2b;
        return null;
    }
    pub fn toStr(): []const u8 {
        return switch (_) {
            .SHA256 => "SHA256",
            .SHA512 => "SHA512",
            .Blake2s => "BLAKE2s",
            .Blake2b => "BLAKE2b",
        };
    }
}

/// All 15 fundamental Noise handshake patterns (3 one-way + 12 interactive).
pub enum HandshakePattern {
    N, K, X,
    NN, NK, NX,
    XN, XK, XX,
    KN, KK, KX,
    IN, IK, IX,

    pub fn isOneWay(): bool {
        return switch (_) { .N, .K, .X => true, else => false };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .N => "N", .K => "K", .X => "X",
            .NN => "NN", .NK => "NK", .NX => "NX",
            .XN => "XN", .XK => "XK", .XX => "XX",
            .KN => "KN", .KK => "KK", .KX => "KX",
            .IN => "IN", .IK => "IK", .IX => "IX",
        };
    }

    pub static fn parse(s: []const u8): HandshakePattern? {
        if (std.mem.eql(u8, s, "N")) return HandshakePattern.N;
        if (std.mem.eql(u8, s, "K")) return HandshakePattern.K;
        if (std.mem.eql(u8, s, "X")) return HandshakePattern.X;
        if (std.mem.eql(u8, s, "NN")) return HandshakePattern.NN;
        if (std.mem.eql(u8, s, "NK")) return HandshakePattern.NK;
        if (std.mem.eql(u8, s, "NX")) return HandshakePattern.NX;
        if (std.mem.eql(u8, s, "XN")) return HandshakePattern.XN;
        if (std.mem.eql(u8, s, "XK")) return HandshakePattern.XK;
        if (std.mem.eql(u8, s, "XX")) return HandshakePattern.XX;
        if (std.mem.eql(u8, s, "KN")) return HandshakePattern.KN;
        if (std.mem.eql(u8, s, "KK")) return HandshakePattern.KK;
        if (std.mem.eql(u8, s, "KX")) return HandshakePattern.KX;
        if (std.mem.eql(u8, s, "IN")) return HandshakePattern.IN;
        if (std.mem.eql(u8, s, "IK")) return HandshakePattern.IK;
        if (std.mem.eql(u8, s, "IX")) return HandshakePattern.IX;
        return null;
    }
}

pub const SUPPORTED_HANDSHAKE_PATTERNS: [15]HandshakePattern = [
    HandshakePattern.N, HandshakePattern.K, HandshakePattern.X,
    HandshakePattern.NN, HandshakePattern.NK, HandshakePattern.NX,
    HandshakePattern.XN, HandshakePattern.XK, HandshakePattern.XX,
    HandshakePattern.KN, HandshakePattern.KK, HandshakePattern.KX,
    HandshakePattern.IN, HandshakePattern.IK, HandshakePattern.IX,
];

pub enum HandshakeModifierTag { Fallback, Psk }

pub const HandshakeModifier = union(HandshakeModifierTag) {
    Fallback: u8,
    Psk: u8,

    pub static fn fallback(): HandshakeModifier { return HandshakeModifier { Fallback: 0 }; }
    pub static fn psk(pos: u8): HandshakeModifier { return HandshakeModifier { Psk: pos }; }

    pub fn eql(other: HandshakeModifier): bool {
        return switch (_) {
            .Fallback => switch (other) { .Fallback => true, .Psk => false },
            .Psk => |a| switch (other) { .Fallback => false, .Psk => |b| a == b },
        };
    }

    pub static fn parse(s: []const u8): HandshakeModifierResult {
        if (std.mem.eql(u8, s, "fallback")) {
            return HandshakeModifierResult { ok: true, value: HandshakeModifier.fallback() };
        }
        if (std.mem.startsWith(u8, s, "psk")) {
            const rest = s[3..s.len];
            if (rest.len == 0) {
                return HandshakeModifierResult { err: SnowError.fromPattern(PatternProblem.InvalidPsk) };
            }
            for (b of rest) {
                if (!isDigit(b)) return HandshakeModifierResult { err: SnowError.fromPattern(PatternProblem.InvalidPsk) };
            }
            const num = std.fmt.parseInt(u8, rest, 10) catch {
                return HandshakeModifierResult { err: SnowError.fromPattern(PatternProblem.InvalidPsk) };
            };
            return HandshakeModifierResult { ok: true, value: HandshakeModifier.psk(num) };
        }
        return HandshakeModifierResult { err: SnowError.fromPattern(PatternProblem.UnsupportedModifier) };
    }
};

pub struct HandshakeModifierResult {
    pub ok: bool = false,
    pub value: HandshakeModifier = HandshakeModifier { Fallback: 0 },
    pub err: SnowError = SnowError.ok(),
}

pub struct HandshakeModifierList {
    pub items: [MAX_MODIFIERS]HandshakeModifier = undefined,
    pub len: usize = 0,

    pub static fn empty(): HandshakeModifierList { return HandshakeModifierList { len: 0 }; }

    pub fn slice(): []const HandshakeModifier { return _.items[0.._.len]; }

    pub fn contains(m: HandshakeModifier): bool {
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].eql(m)) return true;
            i += 1;
        }
        return false;
    }

    pub fn hasFallback(): bool { return _.contains(HandshakeModifier.fallback()); }

    pub fn hasPsk(): bool {
        let i: usize = 0;
        while (i < _.len) {
            switch (_.items[i]) {
                .Psk => return true,
                .Fallback => {},
            }
            i += 1;
        }
        return false;
    }

    pub fn push(*_, m: HandshakeModifier): SnowError {
        if (_.contains(m)) return SnowError.fromPattern(PatternProblem.DuplicateModifier);
        if (_.len >= MAX_MODIFIERS) return SnowError.fromPattern(PatternProblem.TooManyParameters);
        _.items[_.len] = m;
        _.len += 1;
        return SnowError.ok();
    }

    pub fn eql(other: HandshakeModifierList): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (!_.items[i].eql(other.items[i])) return false;
            i += 1;
        }
        return true;
    }

    pub static fn parse(s: []const u8): ModifierListResult {
        let list = HandshakeModifierList.empty();
        if (s.len == 0) return ModifierListResult { ok: true, value: list };
        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != '+') end += 1;
            const part = s[start..end];
            const mr = HandshakeModifier.parse(part);
            if (!mr.ok) return ModifierListResult { err: mr.err };
            const perr = list.push(mr.value);
            if (perr.isErr()) return ModifierListResult { err: perr };
            if (end == s.len) break;
            start = end + 1;
        }
        return ModifierListResult { ok: true, value: list };
    }
}

pub struct ModifierListResult {
    pub ok: bool = false,
    pub value: HandshakeModifierList = HandshakeModifierList {},
    pub err: SnowError = SnowError.ok(),
}

pub struct HandshakeChoice {
    pub pattern: HandshakePattern,
    pub modifiers: HandshakeModifierList,

    pub fn isOneWay(): bool { return _.pattern.isOneWay(); }
    pub fn isFallback(): bool { return _.modifiers.hasFallback(); }
    pub fn hasPsk(): bool { return _.modifiers.hasPsk(); }

    pub fn eql(other: HandshakeChoice): bool {
        return _.pattern == other.pattern && _.modifiers.eql(other.modifiers);
    }

    pub static fn parse(s: []const u8): HandshakeChoiceResult {
        if (s.len == 0) return HandshakeChoiceResult { err: SnowError.fromPattern(PatternProblem.UnsupportedHandshakeType) };
        // Longest prefix match: 2-char patterns first, then 1-char patterns.
        let pat_len: usize = 0;
        let found_pat: HandshakePattern? = null;
        if (s.len >= 2) {
            if (p := HandshakePattern.parse(s[0..2])) {
                found_pat = p;
                pat_len = 2;
            }
        }
        if (found_pat == null) {
            if (p := HandshakePattern.parse(s[0..1])) {
                found_pat = p;
                pat_len = 1;
            }
        }
        const pat = found_pat orelse return HandshakeChoiceResult {
            err: SnowError.fromPattern(PatternProblem.UnsupportedHandshakeType),
        };
        const rest = s[pat_len..s.len];
        const mlr = HandshakeModifierList.parse(rest);
        if (!mlr.ok) return HandshakeChoiceResult { err: mlr.err };
        return HandshakeChoiceResult {
            ok: true,
            value: HandshakeChoice { pattern: pat, modifiers: mlr.value },
        };
    }
}

pub struct HandshakeChoiceResult {
    pub ok: bool = false,
    pub value: HandshakeChoice = HandshakeChoice { pattern: HandshakePattern.NN, modifiers: HandshakeModifierList {} },
    pub err: SnowError = SnowError.ok(),
}

/// Diffie-Hellman token pair.
pub enum DhToken { Ee, Es, Se, Ss }

pub enum TokenTag { E, S, Dhee, Dhes, Dhse, Dhss, Psk }

/// Individual Noise handshake message token.
pub const Token = union(TokenTag) {
    E: u8,
    S: u8,
    Dhee: u8,
    Dhes: u8,
    Dhse: u8,
    Dhss: u8,
    Psk: u8,

    pub static fn e(): Token { return Token { E: 0 }; }
    pub static fn s(): Token { return Token { S: 0 }; }
    pub static fn ee(): Token { return Token { Dhee: 0 }; }
    pub static fn es(): Token { return Token { Dhes: 0 }; }
    pub static fn se(): Token { return Token { Dhse: 0 }; }
    pub static fn ss(): Token { return Token { Dhss: 0 }; }
    pub static fn psk(pos: u8): Token { return Token { Psk: pos }; }
};

pub struct TokenList {
    pub items: [MAX_TOKENS_PER_MSG]Token = undefined,
    pub len: usize = 0,

    pub static fn empty(): TokenList { return TokenList { len: 0 }; }
    pub fn slice(): []const Token { return _.items[0.._.len]; }
    pub fn push(*_, t: Token) {
        if (_.len < MAX_TOKENS_PER_MSG) {
            _.items[_.len] = t;
            _.len += 1;
        }
    }
    pub fn pushFront(*_, t: Token) {
        if (_.len < MAX_TOKENS_PER_MSG) {
            let i = _.len;
            while (i > 0) {
                _.items[i] = _.items[i - 1];
                i -= 1;
            }
            _.items[0] = t;
            _.len += 1;
        }
    }
}

/// Expanded pre-message and message token patterns for a `HandshakeChoice`.
pub struct HandshakeTokens {
    pub premsg_pattern_i: TokenList = TokenList.empty(),
    pub premsg_pattern_r: TokenList = TokenList.empty(),
    pub msg_patterns: [MAX_HANDSHAKE_MESSAGES]TokenList = undefined,
    pub msg_count: usize = 0,

    pub fn messages(): []const TokenList { return _.msg_patterns[0.._.msg_count]; }

    pub fn addMsg(*_, list: TokenList) {
        if (_.msg_count < MAX_HANDSHAKE_MESSAGES) {
            _.msg_patterns[_.msg_count] = list;
            _.msg_count += 1;
        }
    }

    pub static fn fromChoice(choice: HandshakeChoice): HandshakeTokensResult {
        let out = HandshakeTokens {};
        let m0 = TokenList.empty();
        let m1 = TokenList.empty();
        let m2 = TokenList.empty();

        switch (choice.pattern) {
            .N => {
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es());
                out.addMsg(m0);
            },
            .K => {
                out.premsg_pattern_i.push(Token.s());
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es()); m0.push(Token.ss());
                out.addMsg(m0);
            },
            .X => {
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es()); m0.push(Token.s()); m0.push(Token.ss());
                out.addMsg(m0);
            },
            .NN => {
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee());
                out.addMsg(m0); out.addMsg(m1);
            },
            .NK => {
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es());
                m1.push(Token.e()); m1.push(Token.ee());
                out.addMsg(m0); out.addMsg(m1);
            },
            .NX => {
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.s()); m1.push(Token.es());
                out.addMsg(m0); out.addMsg(m1);
            },
            .XN => {
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee());
                m2.push(Token.s()); m2.push(Token.se());
                out.addMsg(m0); out.addMsg(m1); out.addMsg(m2);
            },
            .XK => {
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es());
                m1.push(Token.e()); m1.push(Token.ee());
                m2.push(Token.s()); m2.push(Token.se());
                out.addMsg(m0); out.addMsg(m1); out.addMsg(m2);
            },
            .XX => {
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.s()); m1.push(Token.es());
                m2.push(Token.s()); m2.push(Token.se());
                out.addMsg(m0); out.addMsg(m1); out.addMsg(m2);
            },
            .KN => {
                out.premsg_pattern_i.push(Token.s());
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se());
                out.addMsg(m0); out.addMsg(m1);
            },
            .KK => {
                out.premsg_pattern_i.push(Token.s());
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es()); m0.push(Token.ss());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se());
                out.addMsg(m0); out.addMsg(m1);
            },
            .KX => {
                out.premsg_pattern_i.push(Token.s());
                m0.push(Token.e());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se()); m1.push(Token.s()); m1.push(Token.es());
                out.addMsg(m0); out.addMsg(m1);
            },
            .IN => {
                m0.push(Token.e()); m0.push(Token.s());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se());
                out.addMsg(m0); out.addMsg(m1);
            },
            .IK => {
                out.premsg_pattern_r.push(Token.s());
                m0.push(Token.e()); m0.push(Token.es()); m0.push(Token.s()); m0.push(Token.ss());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se());
                out.addMsg(m0); out.addMsg(m1);
            },
            .IX => {
                m0.push(Token.e()); m0.push(Token.s());
                m1.push(Token.e()); m1.push(Token.ee()); m1.push(Token.se()); m1.push(Token.s()); m1.push(Token.es());
                out.addMsg(m0); out.addMsg(m1);
            },
        }

        // Apply modifiers in order (fallback, pskN).
        let mi: usize = 0;
        while (mi < choice.modifiers.len) {
            const mod = choice.modifiers.items[mi];
            switch (mod) {
                .Fallback => {
                    // Noise spec §10.2: fallback moves first message into responder's pre-message,
                    // swapping initiator and responder pre-messages.
                    if (out.msg_count < 2) {
                        return HandshakeTokensResult { err: SnowError.fromPattern(PatternProblem.UnsupportedModifier) };
                    }
                    const first_msg = out.msg_patterns[0];
                    // Validate first message only contains E and/or S.
                    let ti: usize = 0;
                    while (ti < first_msg.len) {
                        switch (first_msg.items[ti]) {
                            .E, .S => {},
                            else => return HandshakeTokensResult { err: SnowError.fromPattern(PatternProblem.UnsupportedModifier) },
                        }
                        ti += 1;
                    }
                    const old_pre_i = out.premsg_pattern_i;
                    out.premsg_pattern_i = out.premsg_pattern_r;
                    out.premsg_pattern_r = old_pre_i;
                    ti = 0;
                    while (ti < first_msg.len) {
                        out.premsg_pattern_r.push(first_msg.items[ti]);
                        ti += 1;
                    }
                    // Shift remaining messages left by 1.
                    let sh: usize = 1;
                    while (sh < out.msg_count) {
                        out.msg_patterns[sh - 1] = out.msg_patterns[sh];
                        sh += 1;
                    }
                    out.msg_count -= 1;
                },
                .Psk => |pos| {
                    if (pos == 0) {
                        out.msg_patterns[0].pushFront(Token.psk(0));
                    } else {
                        const msg_idx: usize = @intCast(pos - 1);
                        if (msg_idx >= out.msg_count) {
                            return HandshakeTokensResult { err: SnowError.fromPattern(PatternProblem.InvalidPsk) };
                        }
                        out.msg_patterns[msg_idx].push(Token.psk(pos));
                    }
                },
            }
            mi += 1;
        }

        return HandshakeTokensResult { ok: true, value: out };
    }
}

pub struct HandshakeTokensResult {
    pub ok: bool = false,
    pub value: HandshakeTokens = HandshakeTokens {},
    pub err: SnowError = SnowError.ok(),
}

/// Complete Noise protocol parameter set parsed from e.g. `"Noise_XX_25519_ChaChaPoly_BLAKE2s"`.
pub struct NoiseParams {
    pub name_buf: [128]u8 = [0; 128],
    pub name_len: usize = 0,
    pub base: BaseChoice = BaseChoice.Noise,
    pub handshake: HandshakeChoice = HandshakeChoice { pattern: HandshakePattern.XX, modifiers: HandshakeModifierList {} },
    pub dh: DHChoice = DHChoice.Curve25519,
    pub cipher: CipherChoice = CipherChoice.ChaChaPoly,
    pub hash: HashChoice = HashChoice.Blake2s,

    pub fn name(): []const u8 { return _.name_buf[0.._.name_len]; }

    pub static fn new(
        pattern_name: []const u8,
        base: BaseChoice,
        handshake: HandshakeChoice,
        dh: DHChoice,
        cipher: CipherChoice,
        hash: HashChoice,
    ): NoiseParams {
        let p = NoiseParams {
            base: base,
            handshake: handshake,
            dh: dh,
            cipher: cipher,
            hash: hash,
        };
        const copy_len = @min(pattern_name.len, p.name_buf.len);
        @memcpy(p.name_buf[0..copy_len], pattern_name[0..copy_len]);
        p.name_len = copy_len;
        return p;
    }

    pub static fn parse(s: []const u8): NoiseParamsResult {
        let parts: [6][]const u8 = undefined;
        let count: usize = 0;
        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != '_') end += 1;
            if (count >= 6) return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.TooManyParameters) };
            parts[count] = s[start..end];
            count += 1;
            if (end == s.len) break;
            start = end + 1;
        }
        if (count < 5) return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.TooFewParameters) };
        if (count > 5) return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.TooManyParameters) };

        const base = BaseChoice.parse(parts[0]) orelse
            return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.UnsupportedBaseType) };
        const hcr = HandshakeChoice.parse(parts[1]);
        if (!hcr.ok) return NoiseParamsResult { err: hcr.err };
        const dh = DHChoice.parse(parts[2]) orelse
            return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.UnsupportedDhType) };
        const cipher = CipherChoice.parse(parts[3]) orelse
            return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.UnsupportedCipherType) };
        const hash = HashChoice.parse(parts[4]) orelse
            return NoiseParamsResult { err: SnowError.fromPattern(PatternProblem.UnsupportedHashType) };

        return NoiseParamsResult {
            ok: true,
            value: NoiseParams.new(s, base, hcr.value, dh, cipher, hash),
        };
    }

    pub fn eql(other: NoiseParams): bool {
        return _.base == other.base && _.handshake.eql(other.handshake) &&
            _.dh == other.dh && _.cipher == other.cipher && _.hash == other.hash &&
            std.mem.eql(u8, _.name(), other.name());
    }
}

pub struct NoiseParamsResult {
    pub ok: bool = false,
    pub value: NoiseParams = NoiseParams {},
    pub err: SnowError = SnowError.ok(),
}

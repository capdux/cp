// GPG --status-fd parser, SSH allowed_signers parser, and verification policy (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjList } from "./list.cp";
import { ObjectError, ObjectErrorKind } from "./kind.cp";
import { SignatureFormat, SignatureTrust, SignatureStatus } from "./signature.cp";

pub const GPG_STATUS_PREFIX: []const u8 = "[GNUPG:] ";

/// Recognized GPG `--status-fd` status keywords (mirrors `signature/verify.rs`).
pub enum GpgStatusKind {
    GoodSig,
    BadSig,
    ExpSig,
    ExpKeySig,
    RevKeySig,
    ErrSig,
    ValidSig,
    NoPubKey,
    TrustUltimate,
    TrustFully,
    TrustMarginal,
    TrustNever,
    TrustUndefined,
    Other,
}

/// Parsed line from GPG `--status-fd` output.
pub struct GpgStatusLine {
    pub kind: GpgStatusKind,
    pub keyword: []const u8,
    pub args: []const u8,

    pub static fn parse(line: []const u8): GpgStatusLine? {
        let clean = line;
        if (clean.len > 0 && clean[clean.len - 1] == '\r') {
            clean = clean[0 .. clean.len - 1];
        }
        if (!std.mem.startsWith(u8, clean, GPG_STATUS_PREFIX)) return null;
        const body = clean[GPG_STATUS_PREFIX.len..clean.len];
        let kw = body;
        let args: []const u8 = "";
        if (sp := std.mem.indexOfScalar(u8, body, ' ')) {
            kw = body[0..sp];
            args = body[sp + 1 .. body.len];
        }
        return GpgStatusLine{
            kind: classifyGpgKeyword(kw),
            keyword: kw,
            args: args,
        };
    }
}

pub fn classifyGpgKeyword(kw: []const u8): GpgStatusKind {
    if (std.mem.eql(u8, kw, "GOODSIG")) return GpgStatusKind.GoodSig;
    if (std.mem.eql(u8, kw, "BADSIG")) return GpgStatusKind.BadSig;
    if (std.mem.eql(u8, kw, "EXPSIG")) return GpgStatusKind.ExpSig;
    if (std.mem.eql(u8, kw, "EXPKEYSIG")) return GpgStatusKind.ExpKeySig;
    if (std.mem.eql(u8, kw, "REVKEYSIG")) return GpgStatusKind.RevKeySig;
    if (std.mem.eql(u8, kw, "ERRSIG")) return GpgStatusKind.ErrSig;
    if (std.mem.eql(u8, kw, "VALIDSIG")) return GpgStatusKind.ValidSig;
    if (std.mem.eql(u8, kw, "NO_PUBKEY")) return GpgStatusKind.NoPubKey;
    if (std.mem.eql(u8, kw, "TRUST_ULTIMATE")) return GpgStatusKind.TrustUltimate;
    if (std.mem.eql(u8, kw, "TRUST_FULLY")) return GpgStatusKind.TrustFully;
    if (std.mem.eql(u8, kw, "TRUST_MARGINAL")) return GpgStatusKind.TrustMarginal;
    if (std.mem.eql(u8, kw, "TRUST_NEVER")) return GpgStatusKind.TrustNever;
    if (std.mem.eql(u8, kw, "TRUST_UNDEFINED")) return GpgStatusKind.TrustUndefined;
    return GpgStatusKind.Other;
}

/// Aggregated summary produced by parsing a complete GPG `--status-fd` transcript.
pub struct GpgVerifySummary {
    pub status: SignatureStatus,
    pub trust: SignatureTrust,
    pub key_id: []const u8,
    pub signer: []const u8,
    pub primary_fingerprint: []const u8,
    pub has_valid_sig: bool,

    pub static fn empty(): GpgVerifySummary {
        return GpgVerifySummary{
            status: SignatureStatus.NoSignature,
            trust: SignatureTrust.Undefined,
            key_id: "",
            signer: "",
            primary_fingerprint: "",
            has_valid_sig: false,
        };
    }

    pub fn isTrusted(): bool {
        return _.status == SignatureStatus.Good &&
            (_.trust == SignatureTrust.Ultimate || _.trust == SignatureTrust.Fully);
    }
}

/// Parse a full multi-line GPG `--status-fd` output transcript into a `GpgVerifySummary`.
pub fn parseGpgStatusOutput(output: []const u8): GpgVerifySummary {
    let sum = GpgVerifySummary.empty();
    let pos: usize = 0;
    while (pos < output.len) {
        const nl = std.mem.indexOfScalarPos(u8, output, pos, '\n') ?? output.len;
        const line = output[pos..nl];
        pos = if (nl < output.len) nl + 1 else output.len;

        if (parsed := GpgStatusLine.parse(line)) {
            if (parsed.kind == GpgStatusKind.GoodSig) {
                sum.status = SignatureStatus.Good;
                if (sp := std.mem.indexOfScalar(u8, parsed.args, ' ')) {
                    sum.key_id = parsed.args[0..sp];
                    sum.signer = parsed.args[sp + 1 .. parsed.args.len];
                } else {
                    sum.key_id = parsed.args;
                }
            } else if (parsed.kind == GpgStatusKind.BadSig) {
                sum.status = SignatureStatus.Bad;
                if (sp := std.mem.indexOfScalar(u8, parsed.args, ' ')) {
                    sum.key_id = parsed.args[0..sp];
                    sum.signer = parsed.args[sp + 1 .. parsed.args.len];
                }
            } else if (parsed.kind == GpgStatusKind.ExpSig) {
                sum.status = SignatureStatus.GoodExpired;
            } else if (parsed.kind == GpgStatusKind.ExpKeySig) {
                sum.status = SignatureStatus.GoodExpiredKey;
            } else if (parsed.kind == GpgStatusKind.RevKeySig) {
                sum.status = SignatureStatus.GoodRevokedKey;
            } else if (parsed.kind == GpgStatusKind.ErrSig || parsed.kind == GpgStatusKind.NoPubKey) {
                sum.status = SignatureStatus.ErrorChecking;
            } else if (parsed.kind == GpgStatusKind.ValidSig) {
                sum.has_valid_sig = true;
                if (sp := std.mem.indexOfScalar(u8, parsed.args, ' ')) {
                    sum.primary_fingerprint = parsed.args[0..sp];
                } else {
                    sum.primary_fingerprint = parsed.args;
                }
            } else if (parsed.kind == GpgStatusKind.TrustUltimate) {
                sum.trust = SignatureTrust.Ultimate;
            } else if (parsed.kind == GpgStatusKind.TrustFully) {
                sum.trust = SignatureTrust.Fully;
            } else if (parsed.kind == GpgStatusKind.TrustMarginal) {
                sum.trust = SignatureTrust.Marginal;
            } else if (parsed.kind == GpgStatusKind.TrustNever) {
                sum.trust = SignatureTrust.Never;
            } else if (parsed.kind == GpgStatusKind.TrustUndefined) {
                sum.trust = SignatureTrust.Undefined;
            }
        }
    }

    // Downgrade Good -> GoodUntrusted if trust is Undefined/Never/Marginal
    if (sum.status == SignatureStatus.Good &&
        sum.trust != SignatureTrust.Ultimate &&
        sum.trust != SignatureTrust.Fully)
    {
        sum.status = SignatureStatus.GoodUntrusted;
    }
    return sum;
}

/// Entry parsed from an OpenSSH `allowed_signers` file (`<principals> [options] <key-type> <base64-key>`).
pub struct AllowedSignerEntry {
    pub principals: []const u8,
    pub key_type: []const u8,
    pub public_key: []const u8,
    pub namespaces: []const u8,

    pub static fn parseLine(line: []const u8): AllowedSignerEntry? {
        const trimmed = std.mem.trim(u8, line, " \t\r\n");
        if (trimmed.len == 0 || trimmed[0] == '#') return null;

        // First token: principals
        const sp1 = std.mem.indexOfAny(u8, trimmed, " \t") ?? return null;
        const principals = trimmed[0..sp1];
        let rest = std.mem.trimStart(u8, trimmed[sp1..trimmed.len], " \t");
        if (rest.len == 0) return null;

        // Optional `namespaces="..."` option before key type
        let namespaces: []const u8 = "";
        if (std.mem.startsWith(u8, rest, "namespaces=\"")) {
            const after_q = rest[12..rest.len];
            const close_q = std.mem.indexOfScalar(u8, after_q, '"') ?? return null;
            namespaces = after_q[0..close_q];
            rest = std.mem.trimStart(u8, after_q[close_q + 1 .. after_q.len], " \t");
        }

        const sp2 = std.mem.indexOfAny(u8, rest, " \t") ?? return null;
        const key_type = rest[0..sp2];
        const key_rest = std.mem.trimStart(u8, rest[sp2..rest.len], " \t");
        if (key_rest.len == 0) return null;
        const sp3 = std.mem.indexOfAny(u8, key_rest, " \t") ?? key_rest.len;
        const pub_key = key_rest[0..sp3];

        return AllowedSignerEntry{
            principals: principals,
            key_type: key_type,
            public_key: pub_key,
            namespaces: namespaces,
        };
    }

    pub fn matchesPrincipal(identity: []const u8): bool {
        let start: usize = 0;
        let i: usize = 0;
        while (i <= _.principals.len) {
            if (i == _.principals.len || _.principals[i] == ',') {
                const p = _.principals[start..i];
                if (std.mem.eql(u8, p, identity) || std.mem.eql(u8, p, "*")) return true;
                start = i + 1;
            }
            i += 1;
        }
        return false;
    }
}

/// Configuration for signing Git commits and tags (mirrors `signature::sign::Config`).
pub struct SigningConfig {
    pub format: SignatureFormat,
    pub signing_key: []const u8,
    pub program: []const u8,
    pub armor: bool,

    pub static fn gpg(signing_key: []const u8): SigningConfig {
        return SigningConfig{
            format: SignatureFormat.OpenPgp,
            signing_key: signing_key,
            program: "gpg",
            armor: true,
        };
    }

    pub static fn ssh(signing_key: []const u8): SigningConfig {
        return SigningConfig{
            format: SignatureFormat.Ssh,
            signing_key: signing_key,
            program: "ssh-keygen",
            armor: true,
        };
    }

    pub fn isConfigured(): bool {
        return _.signing_key.len > 0 && _.format != SignatureFormat.Unknown;
    }
}

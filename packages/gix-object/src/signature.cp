// Git object cryptographic signature extraction, armor validation, and payload builder (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjList } from "./list.cp";
import { ObjectError, ObjectErrorKind, writeHeaderFieldMultiLine } from "./kind.cp";
import { parseAnyHeaderFieldMultiLine, unfoldHeaderValue } from "./parse.cp";
import { PGP_SIG_BEGIN, SSH_SIG_BEGIN, X509_SIG_BEGIN, splitTagSignature } from "./tag.cp";

pub const PGP_SIG_END: []const u8 = "-----END PGP SIGNATURE-----";
pub const SSH_SIG_END: []const u8 = "-----END SSH SIGNATURE-----";
pub const X509_SIG_END: []const u8 = "-----END SIGNED MESSAGE-----";

/// Recognized Git signature armor format (mirrors `gix_object::signature::Format`).
pub enum SignatureFormat {
    OpenPgp,
    Ssh,
    X509,
    Unknown,

    pub fn label(): []const u8 {
        if (_ == SignatureFormat.OpenPgp) return "openpgp";
        if (_ == SignatureFormat.Ssh) return "ssh";
        if (_ == SignatureFormat.X509) return "x509";
        return "unknown";
    }

    pub fn beginMarker(): []const u8 {
        if (_ == SignatureFormat.OpenPgp) return PGP_SIG_BEGIN;
        if (_ == SignatureFormat.Ssh) return SSH_SIG_BEGIN;
        if (_ == SignatureFormat.X509) return X509_SIG_BEGIN;
        return "";
    }

    pub fn endMarker(): []const u8 {
        if (_ == SignatureFormat.OpenPgp) return PGP_SIG_END;
        if (_ == SignatureFormat.Ssh) return SSH_SIG_END;
        if (_ == SignatureFormat.X509) return X509_SIG_END;
        return "";
    }
}

/// Trust level reported for a verified signature (mirrors Git's `%G?` trust levels).
pub enum SignatureTrust {
    Ultimate,
    Fully,
    Marginal,
    Never,
    Undefined,
}

/// Verification outcome code mirroring Git's `%G?` status codes (`G`, `B`, `U`, `X`, `Y`, `R`, `E`, `N`).
pub enum SignatureStatus {
    Good,
    Bad,
    GoodUntrusted,
    GoodExpired,
    GoodExpiredKey,
    GoodRevokedKey,
    ErrorChecking,
    NoSignature,

    pub fn gitCode(): u8 {
        if (_ == SignatureStatus.Good) return 'G';
        if (_ == SignatureStatus.Bad) return 'B';
        if (_ == SignatureStatus.GoodUntrusted) return 'U';
        if (_ == SignatureStatus.GoodExpired) return 'X';
        if (_ == SignatureStatus.GoodExpiredKey) return 'Y';
        if (_ == SignatureStatus.GoodRevokedKey) return 'R';
        if (_ == SignatureStatus.ErrorChecking) return 'E';
        return 'N';
    }
}

/// Detect the armor format (`OpenPgp`, `Ssh`, `X509`, or `Unknown`) of a signature block.
pub fn detectSignatureFormat(sig: []const u8): SignatureFormat {
    const trimmed = std.mem.trim(u8, sig, " \t\r\n");
    if (std.mem.startsWith(u8, trimmed, PGP_SIG_BEGIN)) return SignatureFormat.OpenPgp;
    if (std.mem.startsWith(u8, trimmed, SSH_SIG_BEGIN)) return SignatureFormat.Ssh;
    if (std.mem.startsWith(u8, trimmed, X509_SIG_BEGIN)) return SignatureFormat.X509;
    return SignatureFormat.Unknown;
}

/// Validate that `sig` has matching BEGIN/END armor markers and non-empty Base64 payload lines.
pub fn validateSignatureArmor(sig: []const u8): ObjectError {
    const fmt = detectSignatureFormat(sig);
    if (fmt == SignatureFormat.Unknown) {
        return ObjectError.fail(ObjectErrorKind.InvalidSignature, "unrecognized signature armor header");
    }
    const begin_m = fmt.beginMarker();
    const end_m = fmt.endMarker();
    const start_pos = std.mem.indexOf(u8, sig, begin_m) ??
        return ObjectError.fail(ObjectErrorKind.InvalidSignature, "missing signature begin marker");
    const end_pos = std.mem.indexOf(u8, sig, end_m) ??
        return ObjectError.fail(ObjectErrorKind.InvalidSignature, "missing signature end marker");
    if (end_pos <= start_pos + begin_m.len) {
        return ObjectError.fail(ObjectErrorKind.InvalidSignature, "empty signature armor body");
    }
    const inner = std.mem.trim(u8, sig[start_pos + begin_m.len .. end_pos], " \t\r\n");
    if (inner.len == 0) {
        return ObjectError.fail(ObjectErrorKind.InvalidSignature, "signature armor contains no payload");
    }
    return ObjectError.ok();
}

/// Result of extracting an embedded signature and its canonical signed payload from a commit or tag.
pub struct ExtractedSignature {
    pub has_signature: bool,
    pub format: SignatureFormat,
    pub header_name: []const u8,
    pub signature: ObjList<u8>,
    pub signed_payload: ObjList<u8>,

    pub static fn none(): ExtractedSignature {
        return ExtractedSignature{
            has_signature: false,
            format: SignatureFormat.Unknown,
            header_name: "",
            signature: ObjList<u8>.new(),
            signed_payload: ObjList<u8>.new(),
        };
    }

    pub fn deinit(*_) {
        _.signature.deinit();
        _.signed_payload.deinit();
    }

    pub fn signatureBytes(): []const u8 {
        return _.signature.asSlice();
    }

    pub fn payloadBytes(): []const u8 {
        return _.signed_payload.asSlice();
    }
}

/// Extract `gpgsig` (or `gpgsig-sha256`) from raw commit bytes and reconstruct the exact
/// unsigned payload bytes over which the signature was computed.
pub fn extractCommitSignature(raw_commit: []const u8): ExtractedSignature {
    let res = ExtractedSignature.none();
    let pos: usize = 0;

    while (pos < raw_commit.len) {
        if (raw_commit[pos] == '\n') {
            // End of headers; append the blank line and entire message body verbatim
            res.signed_payload.pushSlice(raw_commit[pos..raw_commit.len]);
            break;
        }
        const slice = raw_commit[pos..raw_commit.len];
        const hdr = parseAnyHeaderFieldMultiLine(slice);
        if (!hdr.ok) {
            res.signed_payload.pushSlice(slice);
            break;
        }
        const consumed = slice.len - hdr.rest.len;
        if (!res.has_signature && (std.mem.eql(u8, hdr.name, "gpgsig") || std.mem.eql(u8, hdr.name, "gpgsig-sha256"))) {
            res.has_signature = true;
            res.header_name = hdr.name;
            unfoldHeaderValue(hdr.value, &res.signature);
            res.format = detectSignatureFormat(res.signature.asSlice());
        } else {
            res.signed_payload.pushSlice(raw_commit[pos .. pos + consumed]);
        }
        pos += consumed;
    }

    return res;
}

/// Extract an embedded PGP/SSH/X509 signature from raw annotated tag bytes and return
/// the exact unsigned tag bytes over which the signature was computed.
pub fn extractTagSignature(raw_tag: []const u8): ExtractedSignature {
    let res = ExtractedSignature.none();
    const split = splitTagSignature(raw_tag);
    if (sig := split.pgp_signature) {
        res.has_signature = true;
        res.header_name = "tag-signature";
        res.signature.pushSlice(sig);
        res.signed_payload.pushSlice(split.message_text);
        res.format = detectSignatureFormat(sig);
    } else {
        res.signed_payload.pushSlice(raw_tag);
    }
    return res;
}

/// Attach a detached armored signature to an unsigned commit payload by inserting a `gpgsig`
/// multi-line header right before the blank line separating headers and message body.
pub fn attachCommitSignature(unsigned_commit: []const u8, signature: []const u8, out: *ObjList<u8>): ObjectError {
    const verr = validateSignatureArmor(signature);
    if (verr.isErr()) return verr;

    out.clear();
    // Find the blank line `\n\n` separating headers from body
    const sep = std.mem.indexOf(u8, unsigned_commit, "\n\n") ??
        return ObjectError.fail(ObjectErrorKind.InvalidHeader, "commit missing header/body blank line");

    // Copy headers including final `\n`
    out.pushSlice(unsigned_commit[0 .. sep + 1]);
    // Insert `gpgsig` multi-line header
    const werr = writeHeaderFieldMultiLine(out, "gpgsig", signature);
    if (werr.isErr()) return werr;
    // Copy separating `\n` and message body
    out.pushSlice(unsigned_commit[sep + 1 .. unsigned_commit.len]);
    return ObjectError.ok();
}

/// Attach a detached armored signature to an unsigned annotated tag payload.
pub fn attachTagSignature(unsigned_tag: []const u8, signature: []const u8, out: *ObjList<u8>): ObjectError {
    const verr = validateSignatureArmor(signature);
    if (verr.isErr()) return verr;

    out.clear();
    out.pushSlice(unsigned_tag);
    if (unsigned_tag.len > 0 && unsigned_tag[unsigned_tag.len - 1] != '\n') {
        out.push('\n');
    }
    out.pushSlice(signature);
    return ObjectError.ok();
}

/// Structured result of verifying a signature's armor and metadata.
pub struct SignatureVerification {
    pub status: SignatureStatus,
    pub format: SignatureFormat,
    pub trust: SignatureTrust,
    pub payload_size: usize,
    pub detail: []const u8,

    pub static fn checkCommitArmor(raw_commit: []const u8): SignatureVerification {
        let ext = extractCommitSignature(raw_commit);
        defer ext.deinit();
        if (!ext.has_signature) {
            return SignatureVerification{
                status: SignatureStatus.NoSignature,
                format: SignatureFormat.Unknown,
                trust: SignatureTrust.Undefined,
                payload_size: ext.payloadBytes().len,
                detail: "commit is not signed",
            };
        }
        const verr = validateSignatureArmor(ext.signatureBytes());
        if (verr.isErr()) {
            return SignatureVerification{
                status: SignatureStatus.Bad,
                format: ext.format,
                trust: SignatureTrust.Never,
                payload_size: ext.payloadBytes().len,
                detail: verr.detail,
            };
        }
        return SignatureVerification{
            status: SignatureStatus.GoodUntrusted,
            format: ext.format,
            trust: SignatureTrust.Undefined,
            payload_size: ext.payloadBytes().len,
            detail: "valid signature armor extracted",
        };
    }
}

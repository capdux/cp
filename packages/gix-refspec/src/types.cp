// Core types, instructions, byte utilities, and ref-name validation for `gix-refspec`.
// 1:1 port of `gix-refspec/src/types.rs`, `instruction.rs`, `write.rs`, and `lib.rs` structs.

import { Vec } from "cap:collections";

/// Owned byte buffer alias (avoids nested `>>` token ambiguity in `Vec<ByteBuf>`).
pub type ByteBuf = Vec<u8>;

/// Define how the parsed refspec should be used (`gix_refspec::parse::Operation`).
pub enum Operation {
    /// The `src` side is local and the `dst` side is remote.
    Push,
    /// The `src` side is remote and the `dst` side is local.
    Fetch,
}

/// The way to interpret a refspec (`gix_refspec::types::Mode`).
pub enum Mode {
    /// Standard rules for refspecs including refs with fast-forward checks.
    Normal,
    /// Force non-fast-forward updates (`+` prefix).
    Force,
    /// Exclude matching refs (`^` prefix, source side only).
    Negative,
}

/// Discriminant for `PushInstruction` (`gix_refspec::instruction::Push`).
pub enum PushKind {
    /// Push all local branches to matching remote destinations (`:` or `+:`).
    AllMatchingBranches,
    /// Delete the destination ref on the remote (`:<dst>`).
    Delete,
    /// Push `src` to `dst` (`<src>:<dst>` or `<src>`).
    Matching,
    /// Exclude a ref or pattern (`^<src>`).
    Exclude,
}

/// Push instruction payload mirroring `gix_refspec::instruction::Push<'a>`.
pub struct PushInstruction {
    pub kind: PushKind;
    pub src: []const u8;
    pub dst: []const u8;
    pub ref_or_pattern: []const u8;
    pub allow_non_fast_forward: bool;

    pub static fn allMatchingBranches(allow_nff: bool): PushInstruction {
        return PushInstruction {
            kind: PushKind.AllMatchingBranches,
            src: "",
            dst: "",
            ref_or_pattern: "",
            allow_non_fast_forward: allow_nff,
        };
    }

    pub static fn deleteRef(ref_or_pattern: []const u8): PushInstruction {
        return PushInstruction {
            kind: PushKind.Delete,
            src: "",
            dst: "",
            ref_or_pattern: ref_or_pattern,
            allow_non_fast_forward: false,
        };
    }

    pub static fn matching(src: []const u8, dst: []const u8, allow_nff: bool): PushInstruction {
        return PushInstruction {
            kind: PushKind.Matching,
            src: src,
            dst: dst,
            ref_or_pattern: "",
            allow_non_fast_forward: allow_nff,
        };
    }

    pub static fn exclude(src: []const u8): PushInstruction {
        return PushInstruction {
            kind: PushKind.Exclude,
            src: src,
            dst: "",
            ref_or_pattern: "",
            allow_non_fast_forward: false,
        };
    }

    pub fn eq(other: PushInstruction): bool {
        if (_.kind != other.kind) {
            return false;
        }
        return bytesEq(_.src, other.src)
            && bytesEq(_.dst, other.dst)
            && bytesEq(_.ref_or_pattern, other.ref_or_pattern)
            && _.allow_non_fast_forward == other.allow_non_fast_forward;
    }
}

/// Discriminant for `FetchInstruction` (`gix_refspec::instruction::Fetch`).
pub enum FetchKind {
    /// Fetch a ref without updating local branches.
    Only,
    /// Exclude a ref or pattern (`^<src>`).
    Exclude,
    /// Fetch from `src` and update `dst`.
    AndUpdate,
}

/// Fetch instruction payload mirroring `gix_refspec::instruction::Fetch<'a>`.
pub struct FetchInstruction {
    pub kind: FetchKind;
    pub src: []const u8;
    pub dst: []const u8;
    pub allow_non_fast_forward: bool;

    pub static fn only(src: []const u8): FetchInstruction {
        return FetchInstruction {
            kind: FetchKind.Only,
            src: src,
            dst: "",
            allow_non_fast_forward: false,
        };
    }

    pub static fn exclude(src: []const u8): FetchInstruction {
        return FetchInstruction {
            kind: FetchKind.Exclude,
            src: src,
            dst: "",
            allow_non_fast_forward: false,
        };
    }

    pub static fn andUpdate(src: []const u8, dst: []const u8, allow_nff: bool): FetchInstruction {
        return FetchInstruction {
            kind: FetchKind.AndUpdate,
            src: src,
            dst: dst,
            allow_non_fast_forward: allow_nff,
        };
    }

    pub fn eq(other: FetchInstruction): bool {
        if (_.kind != other.kind) {
            return false;
        }
        return bytesEq(_.src, other.src)
            && bytesEq(_.dst, other.dst)
            && _.allow_non_fast_forward == other.allow_non_fast_forward;
    }
}

/// Discriminant for `Instruction`.
pub enum InstructionKind {
    Push,
    Fetch,
}

/// Tells what to do and is derived from a `RefSpecRef` (`gix_refspec::Instruction`).
pub struct Instruction {
    pub kind: InstructionKind;
    pub push: PushInstruction;
    pub fetch: FetchInstruction;

    pub static fn fromPush(p: PushInstruction): Instruction {
        return Instruction {
            kind: InstructionKind.Push,
            push: p,
            fetch: FetchInstruction.only(""),
        };
    }

    pub static fn fromFetch(f: FetchInstruction): Instruction {
        return Instruction {
            kind: InstructionKind.Fetch,
            push: PushInstruction.allMatchingBranches(false),
            fetch: f,
        };
    }

    /// Derive the mode of operation from this instruction.
    pub fn operation(): Operation {
        if (_.kind == InstructionKind.Push) {
            return Operation.Push;
        }
        return Operation.Fetch;
    }

    /// Serialize this instruction in refspec syntax into `out`.
    pub fn writeTo(out: *Vec<u8>) {
        if (_.kind == InstructionKind.Push) {
            if (_.push.kind == PushKind.Matching) {
                if (_.push.allow_non_fast_forward) {
                    out.push('+');
                }
                appendBytes(out, _.push.src);
                out.push(':');
                appendBytes(out, _.push.dst);
            } else if (_.push.kind == PushKind.AllMatchingBranches) {
                if (_.push.allow_non_fast_forward) {
                    out.push('+');
                }
                out.push(':');
            } else if (_.push.kind == PushKind.Delete) {
                out.push(':');
                appendBytes(out, _.push.ref_or_pattern);
            } else if (_.push.kind == PushKind.Exclude) {
                out.push('^');
                appendBytes(out, _.push.src);
            }
        } else {
            if (_.fetch.kind == FetchKind.Only) {
                appendBytes(out, _.fetch.src);
            } else if (_.fetch.kind == FetchKind.Exclude) {
                out.push('^');
                appendBytes(out, _.fetch.src);
            } else if (_.fetch.kind == FetchKind.AndUpdate) {
                if (_.fetch.allow_non_fast_forward) {
                    out.push('+');
                }
                appendBytes(out, _.fetch.src);
                out.push(':');
                appendBytes(out, _.fetch.dst);
            }
        }
    }

    /// Reproduce this instruction in refspec syntax as an owned `Vec<u8>`.
    pub fn toBString(): Vec<u8> {
        let buf: Vec<u8> = Vec.new();
        _.writeTo(&buf);
        return buf;
    }

    /// Compare two instructions for structural equality.
    pub fn eq(other: Instruction): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == InstructionKind.Push) {
            return _.push.eq(other.push);
        }
        return _.fetch.eq(other.fetch);
    }
}

// --- Shared byte-slice utilities ---

/// Append all bytes from `src` to `out`.
pub fn appendBytes(out: *Vec<u8>, src: []const u8) {
    let i: usize = 0;
    while (i < src.len) {
        out.push(src[i]);
        i += 1;
    }
}

/// Clone a byte slice into a freshly allocated `Vec<u8>`.
pub fn cloneBytes(src: []const u8): Vec<u8> {
    let out: Vec<u8> = Vec.new();
    appendBytes(&out, src);
    return out;
}

/// Compare two byte slices for exact equality.
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return true if `haystack` starts with `prefix`.
pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        if (haystack[i] != prefix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return true if `haystack` ends with `suffix`.
pub fn bytesEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) {
        return false;
    }
    const offset = haystack.len - suffix.len;
    let i: usize = 0;
    while (i < suffix.len) {
        if (haystack[offset + i] != suffix[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Find the first occurrence of `needle` in `haystack`.
pub fn findByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Find the last occurrence of `needle` in `haystack`.
pub fn rfindByte(haystack: []const u8, needle: u8): usize? {
    if (haystack.len == 0) {
        return null;
    }
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) {
            return i;
        }
    }
    return null;
}

/// Return true if `b` is an ASCII hexadecimal digit (`0-9`, `a-f`, `A-F`).
pub fn isAsciiHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

/// Return true if `spec` looks like a Git object hash (40 or 64 hex chars for SHA-1 / SHA-256).
pub fn isFullObjectHash(spec: []const u8): bool {
    if (spec.len != 40 && spec.len != 64) {
        return false;
    }
    let i: usize = 0;
    while (i < spec.len) {
        if (!isAsciiHexDigit(spec[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return true if `spec` looks like a hex object hash of at least SHA-1 length (>= 40 hex chars).
pub fn looksLikeObjectHash(spec: []const u8): bool {
    if (spec.len < 40) {
        return false;
    }
    let i: usize = 0;
    while (i < spec.len) {
        if (!isAsciiHexDigit(spec[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return true if `oid` is all-zero hex (`0000...`).
pub fn isNullObjectHash(oid: []const u8): bool {
    if (oid.len == 0) {
        return true;
    }
    let i: usize = 0;
    while (i < oid.len) {
        if (oid[i] != '0') {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validate a Git partial reference name following `git-check-ref-format` rules
/// (mirroring `gix_validate::reference::name_partial`).
pub fn isValidPartialRefName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    if (name.len == 1 && name[0] == '@') {
        return false;
    }
    if (name[0] == '/' || name[name.len - 1] == '/' || name[name.len - 1] == '.') {
        return false;
    }
    let prev: u8 = 0;
    let segStart: usize = 0;
    let i: usize = 0;
    while (i < name.len) {
        const b = name[i];
        // Control chars, DEL, space, ~, ^, :, ?, *, [, \
        if (b < 0x20 || b == 0x7f || b == ' ' || b == '~' || b == '^' || b == ':' || b == '?' || b == '*' || b == '[' || b == '\\') {
            return false;
        }
        if (b == '/' && prev == '/') {
            return false;
        }
        if (b == '.' && prev == '.') {
            return false;
        }
        if (b == '{' && prev == '@') {
            return false;
        }
        if (b == '/') {
            const seg = name[segStart..i];
            if (seg.len == 0 || seg[0] == '.' || bytesEndsWith(seg, ".lock")) {
                return false;
            }
            segStart = i + 1;
        }
        prev = b;
        i += 1;
    }
    const lastSeg = name[segStart..];
    if (lastSeg.len == 0 || lastSeg[0] == '.' || bytesEndsWith(lastSeg, ".lock")) {
        return false;
    }
    return true;
}

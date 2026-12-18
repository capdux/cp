// Core types, instructions, byte utilities, and ref-name validation for `gix-refspec`.
const std = @import("std");
import { CpVec } from "cap:col";

/// Owned byte buffer alias (avoids nested `>>` token ambiguity in `CpVec<ByteBuf>`).
pub type ByteBuf = CpVec<u8>;

/// Define how the parsed refspec should be used (`gix_refspec::parse::Operation`).
pub enum Operation {
    Push,
    Fetch,
}

/// The way to interpret a refspec (`gix_refspec::types::Mode`).
pub enum Mode {
    Normal,
    Force,
    Negative,
}

/// Discriminant for `PushInstruction` (`gix_refspec::instruction::Push`).
pub enum PushKind {
    AllMatchingBranches,
    Delete,
    Matching,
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
        if (_.kind != other.kind) return false;
        return bytesEq(_.src, other.src)
            && bytesEq(_.dst, other.dst)
            && bytesEq(_.ref_or_pattern, other.ref_or_pattern)
            && _.allow_non_fast_forward == other.allow_non_fast_forward;
    }
}

/// Discriminant for `FetchInstruction` (`gix_refspec::instruction::Fetch`).
pub enum FetchKind {
    Only,
    Exclude,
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
        if (_.kind != other.kind) return false;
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

    pub fn operation(): Operation {
        return if (_.kind == InstructionKind.Push) Operation.Push else Operation.Fetch;
    }

    pub fn writeTo(out: *CpVec<u8>) {
        if (_.kind == InstructionKind.Push) {
            if (_.push.kind == PushKind.Matching) {
                if (_.push.allow_non_fast_forward) out.push('+');
                appendBytes(out, _.push.src);
                out.push(':');
                appendBytes(out, _.push.dst);
            } else if (_.push.kind == PushKind.AllMatchingBranches) {
                if (_.push.allow_non_fast_forward) out.push('+');
                out.push(':');
            } else if (_.push.kind == PushKind.Delete) {
                out.push(':');
                appendBytes(out, _.push.ref_or_pattern);
            } else {
                out.push('^');
                appendBytes(out, _.push.src);
            }
        } else {
            if (_.fetch.kind == FetchKind.Only) {
                appendBytes(out, _.fetch.src);
            } else if (_.fetch.kind == FetchKind.Exclude) {
                out.push('^');
                appendBytes(out, _.fetch.src);
            } else {
                if (_.fetch.allow_non_fast_forward) out.push('+');
                appendBytes(out, _.fetch.src);
                out.push(':');
                appendBytes(out, _.fetch.dst);
            }
        }
    }

    pub fn toBString(): CpVec<u8> {
        let buf: CpVec<u8> = CpVec<u8>.new();
        _.writeTo(&buf);
        return buf;
    }

    pub fn eq(other: Instruction): bool {
        if (_.kind != other.kind) return false;
        return if (_.kind == InstructionKind.Push) _.push.eq(other.push) else _.fetch.eq(other.fetch);
    }
}

pub fn appendBytes(out: *CpVec<u8>, src: []const u8) {
    for (b of src) out.push(b);
}

pub fn cloneBytes(src: []const u8): CpVec<u8> {
    let out: CpVec<u8> = CpVec<u8>.new();
    appendBytes(&out, src);
    return out;
}

pub fn bytesEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

pub fn bytesEndsWith(haystack: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

pub fn findByte(haystack: []const u8, needle: u8): usize? {
    return std.mem.indexOfScalar(u8, haystack, needle);
}

pub fn rfindByte(haystack: []const u8, needle: u8): usize? {
    return std.mem.lastIndexOfScalar(u8, haystack, needle);
}

pub fn isAsciiHexDigit(b: u8): bool {
    return std.ascii.isHex(b);
}

pub fn isFullObjectHash(spec: []const u8): bool {
    if (spec.len != 40 && spec.len != 64) return false;
    for (b of spec) {
        if (!std.ascii.isHex(b)) return false;
    }
    return true;
}

pub fn looksLikeObjectHash(spec: []const u8): bool {
    if (spec.len < 40) return false;
    for (b of spec) {
        if (!std.ascii.isHex(b)) return false;
    }
    return true;
}

pub fn isNullObjectHash(oid: []const u8): bool {
    for (b of oid) {
        if (b != '0') return false;
    }
    return true;
}

/// Validate a Git partial reference name following `git-check-ref-format` rules.
pub fn isValidPartialRefName(name: []const u8): bool {
    if (name.len == 0 || (name.len == 1 && name[0] == '@')) return false;
    if (name[0] == '/' || name[name.len - 1] == '/' || name[name.len - 1] == '.') return false;
    let prev: u8 = 0;
    let segStart: usize = 0;
    let i: usize = 0;
    while (i < name.len) {
        const b = name[i];
        if (b < 0x20 || b == 0x7f || b == ' ' || b == '~' || b == '^' || b == ':' || b == '?' || b == '*' || b == '[' || b == '\\') {
            return false;
        }
        if ((b == '/' && prev == '/') || (b == '.' && prev == '.') || (b == '{' && prev == '@')) {
            return false;
        }
        if (b == '/') {
            const seg = name[segStart..i];
            if (seg.len == 0 || seg[0] == '.' || bytesEndsWith(seg, ".lock")) return false;
            segStart = i + 1;
        }
        prev = b;
        i += 1;
    }
    const lastSeg = name[segStart..];
    return !(lastSeg.len == 0 || lastSeg[0] == '.' || bytesEndsWith(lastSeg, ".lock"));
}

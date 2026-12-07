// `RefSpecRef` and owned `RefSpec` types, accessors, prefix expansion, and instruction conversion.
// 1:1 port of `gix-refspec/src/spec.rs` and `write.rs`.

import { Vec } from "cap:collections";
import {
    ByteBuf,
    Operation,
    Mode,
    PushInstruction,
    FetchInstruction,
    Instruction,
    appendBytes,
    cloneBytes,
    bytesEq,
    bytesStartsWith,
    findByte,
    isFullObjectHash,
} from "./types.cp";

/// Append all 6 Git partial-name expansion candidates for `name` into `out`:
/// `name`, `refs/<name>`, `refs/tags/<name>`, `refs/heads/<name>`,
/// `refs/remotes/<name>`, `refs/remotes/<name>/HEAD`.
pub fn expandPartialNameCandidates(name: []const u8, out: *Vec<ByteBuf>) {
    const bases: [6][]const u8 = [
        "",
        "refs/",
        "refs/tags/",
        "refs/heads/",
        "refs/remotes/",
        "refs/remotes/",
    ];
    let i: usize = 0;
    while (i < 6) {
        let buf: Vec<u8> = Vec.new();
        appendBytes(&buf, bases[i]);
        appendBytes(&buf, name);
        if (i == 5) {
            appendBytes(&buf, "/HEAD");
        }
        out.push(buf);
        i += 1;
    }
}

/// Check whether `fullRefName` matches any of the 6 Git partial-name expansions of `partial`.
pub fn matchesPartialName(partial: []const u8, fullRefName: []const u8): bool {
    const bases: [6][]const u8 = [
        "",
        "refs/",
        "refs/tags/",
        "refs/heads/",
        "refs/remotes/",
        "refs/remotes/",
    ];
    let buf: Vec<u8> = Vec.new();
    defer buf.deinit();

    let i: usize = 0;
    while (i < 6) {
        buf.clear();
        appendBytes(&buf, bases[i]);
        appendBytes(&buf, partial);
        if (i == 5) {
            appendBytes(&buf, "/HEAD");
        }
        if (bytesEq(buf.asSlice(), fullRefName)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// An owned refspec (`gix_refspec::RefSpec`).
pub struct RefSpec {
    pub mode: Mode;
    pub op: Operation;
    pub has_src: bool;
    pub src: Vec<u8>;
    pub has_dst: bool;
    pub dst: Vec<u8>;

    /// Return ourselves as a borrowed `RefSpecRef`.
    pub fn toRef(): RefSpecRef {
        const s: ([]const u8)? = if (_.has_src) _.src.asSlice() else null;
        const d: ([]const u8)? = if (_.has_dst) _.dst.asSlice() else null;
        return RefSpecRef {
            mode: _.mode,
            op: _.op,
            src: s,
            dst: d,
        };
    }

    /// Return true if the spec starts with a `+` and thus forces setting the reference.
    pub fn allowNonFastForward(): bool {
        return _.mode == Mode.Force;
    }

    /// Snake-case alias matching Rust `RefSpec::allow_non_fast_forward`.
    pub fn allow_non_fast_forward(): bool {
        return _.mode == Mode.Force;
    }

    /// Structural equality via `toRef().eq(...)`.
    pub fn eq(other: RefSpec): bool {
        return _.toRef().eq(other.toRef());
    }

    /// Release owned buffers.
    pub fn deinit(*_) {
        _.src.deinit();
        _.dst.deinit();
    }
}

/// A refspec with references to the memory it was parsed from (`gix_refspec::RefSpecRef`).
pub struct RefSpecRef {
    pub mode: Mode;
    pub op: Operation;
    pub src: ([]const u8)?;
    pub dst: ([]const u8)?;

    /// Return the left-hand side of the spec, typically the source.
    /// It is `null` in case of deletions (`:<dst>`).
    pub fn source(): ([]const u8)? {
        return _.src;
    }

    /// Return the right-hand side of the spec, typically the destination ref name or pattern.
    /// It is `null` in case of source-only specs.
    pub fn destination(): ([]const u8)? {
        return _.dst;
    }

    /// Return the explicitly stored remote side, whose position depends on how the refspec was parsed.
    pub fn remote(): ([]const u8)? {
        if (_.op == Operation.Push) {
            return _.dst;
        }
        return _.src;
    }

    /// Return the explicitly stored local side, whose position depends on how the refspec was parsed.
    pub fn local(): ([]const u8)? {
        if (_.op == Operation.Push) {
            return _.src;
        }
        return _.dst;
    }

    /// Return true if the spec starts with `+`.
    pub fn allowNonFastForward(): bool {
        return _.mode == Mode.Force;
    }

    /// Derive the unambiguous remote-ref prefix from the fetch source or push destination.
    ///
    /// Exact refs starting with `refs/` or `HEAD` are returned unchanged.
    /// Patterns like `refs/heads/*` or `refs/heads/*/suffix` yield `refs/heads/`.
    /// Negative refspecs and one-sided push refspecs return `null`.
    pub fn prefix(): ([]const u8)? {
        if (_.mode == Mode.Negative) {
            return null;
        }
        const sideOpt = if (_.op == Operation.Fetch) _.source() else _.destination();
        if (src_side := sideOpt) {
            if (bytesEq(src_side, "HEAD")) {
                return src_side;
            }
            if (!bytesStartsWith(src_side, "refs/")) {
                return null;
            }
            const sansRefs = src_side[5..];
            const starOpt = findByte(sansRefs, '*');
            if (starPos := starOpt) {
                if (starPos == 0) {
                    return null;
                }
                // Check for extra `*` or glob metacharacters `?`, `[`, `]`, `\`
                let k: usize = 0;
                while (k < sansRefs.len) {
                    const ch = sansRefs[k];
                    if (ch == '?' || ch == '[' || ch == ']' || ch == '\\') {
                        return null;
                    }
                    if (k > starPos && ch == '*') {
                        return null;
                    }
                    k += 1;
                }
                const pref = src_side[0..(5 + starPos)];
                if (pref.len > 0) {
                    return pref;
                }
                return null;
            }
            return src_side;
        }
        return null;
    }

    /// Append the remote-ref prefixes represented by this refspec to `out`.
    /// Partial names without an unambiguous prefix expand to all 6 Git ref-name candidates.
    /// Negative refspecs produce no prefixes.
    pub fn expandPrefixes(out: *Vec<ByteBuf>) {
        if (_.mode == Mode.Negative) {
            return;
        }
        const prefOpt = _.prefix();
        if (pref := prefOpt) {
            out.push(cloneBytes(pref));
            return;
        }
        const sideOpt = if (_.op == Operation.Fetch) _.source() else _.destination();
        if (src_side := sideOpt) {
            if (bytesStartsWith(src_side, "refs/")) {
                const rest = src_side[5..];
                if (findByte(rest, '/') == null) {
                    out.push(cloneBytes(src_side));
                }
                return;
            }
            if (isFullObjectHash(src_side)) {
                return;
            }
            expandPartialNameCandidates(src_side, out);
        }
    }

    /// Snake-case alias matching Rust `RefSpecRef::expand_prefixes`.
    pub fn expand_prefixes(out: *Vec<ByteBuf>) {
        _.expandPrefixes(out);
    }

    /// Transform the state of the refspec into an `Instruction` making clear what to do with it.
    pub fn instruction(): Instruction {
        if (_.op == Operation.Fetch) {
            if (_.mode == Mode.Negative) {
                if (s := _.src) {
                    return Instruction.fromFetch(FetchInstruction.exclude(s));
                }
                return Instruction.fromFetch(FetchInstruction.exclude(""));
            }
            const allowNff = _.mode == Mode.Force;
            if (s := _.src) {
                if (d := _.dst) {
                    return Instruction.fromFetch(FetchInstruction.andUpdate(s, d, allowNff));
                }
                return Instruction.fromFetch(FetchInstruction.only(s));
            }
            return Instruction.fromFetch(FetchInstruction.only("HEAD"));
        } else {
            if (_.mode == Mode.Negative) {
                if (s := _.src) {
                    return Instruction.fromPush(PushInstruction.exclude(s));
                }
                return Instruction.fromPush(PushInstruction.exclude(""));
            }
            const allowNff = _.mode == Mode.Force;
            if (s := _.src) {
                if (d := _.dst) {
                    return Instruction.fromPush(PushInstruction.matching(s, d, allowNff));
                }
                return Instruction.fromPush(PushInstruction.matching(s, s, allowNff));
            } else {
                if (d := _.dst) {
                    return Instruction.fromPush(PushInstruction.deleteRef(d));
                }
                return Instruction.fromPush(PushInstruction.allMatchingBranches(allowNff));
            }
        }
    }

    /// Serialize ourselves in parseable refspec format to `out`.
    pub fn writeTo(out: *Vec<u8>) {
        _.instruction().writeTo(out);
    }

    /// Reproduce ourselves in parseable form as an owned `Vec<u8>`.
    pub fn toBString(): Vec<u8> {
        return _.instruction().toBString();
    }

    /// Snake-case alias matching Rust `RefSpecRef::to_bstring`.
    pub fn to_bstring(): Vec<u8> {
        return _.toBString();
    }

    /// Convert this borrowed refspec into a standalone, owned `RefSpec`.
    pub fn toOwned(): RefSpec {
        let hasSrc = false;
        let srcVec: Vec<u8> = Vec.new();
        if (s := _.src) {
            hasSrc = true;
            appendBytes(&srcVec, s);
        }
        let hasDst = false;
        let dstVec: Vec<u8> = Vec.new();
        if (d := _.dst) {
            hasDst = true;
            appendBytes(&dstVec, d);
        }
        return RefSpec {
            mode: _.mode,
            op: _.op,
            has_src: hasSrc,
            src: srcVec,
            has_dst: hasDst,
            dst: dstVec,
        };
    }

    /// Snake-case alias matching Rust `RefSpecRef::to_owned`.
    pub fn to_owned(): RefSpec {
        return _.toOwned();
    }

    /// Structural equality via `instruction().eq(...)`.
    pub fn eq(other: RefSpecRef): bool {
        return _.instruction().eq(other.instruction());
    }
}

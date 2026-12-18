// `RefSpecRef` and owned `RefSpec` types, accessors, prefix expansion, and instruction conversion.
import { CpVec } from "cap:col";
import {
    ByteBuf, Operation, Mode, PushInstruction, FetchInstruction, Instruction,
    appendBytes, cloneBytes, bytesEq, bytesStartsWith, findByte, isFullObjectHash,
} from "./types.cp";

const PARTIAL_BASES: [6][]const u8 = ["", "refs/", "refs/tags/", "refs/heads/", "refs/remotes/", "refs/remotes/"];

pub fn expandPartialNameCandidates(name: []const u8, out: *CpVec<ByteBuf>) {
    let i: usize = 0;
    while (i < 6) {
        let buf: CpVec<u8> = CpVec<u8>.new();
        appendBytes(&buf, PARTIAL_BASES[i]);
        appendBytes(&buf, name);
        if (i == 5) appendBytes(&buf, "/HEAD");
        out.push(buf);
        i += 1;
    }
}

pub fn matchesPartialName(partial: []const u8, fullRefName: []const u8): bool {
    let buf: CpVec<u8> = CpVec<u8>.new();
    defer buf.deinit();
    let i: usize = 0;
    while (i < 6) {
        buf.clear();
        appendBytes(&buf, PARTIAL_BASES[i]);
        appendBytes(&buf, partial);
        if (i == 5) appendBytes(&buf, "/HEAD");
        if (bytesEq(buf.asSlice(), fullRefName)) return true;
        i += 1;
    }
    return false;
}

pub struct RefSpec {
    pub mode: Mode;
    pub op: Operation;
    pub has_src: bool;
    pub src: CpVec<u8>;
    pub has_dst: bool;
    pub dst: CpVec<u8>;

    pub fn toRef(): RefSpecRef {
        return RefSpecRef {
            mode: _.mode,
            op: _.op,
            src: if (_.has_src) _.src.asSlice() else null,
            dst: if (_.has_dst) _.dst.asSlice() else null,
        };
    }

    pub fn allowNonFastForward(): bool { return _.mode == Mode.Force; }
    pub fn allow_non_fast_forward(): bool { return _.mode == Mode.Force; }
    pub fn eq(other: RefSpec): bool { return _.toRef().eq(other.toRef()); }
    pub fn deinit(*_) { _.src.deinit(); _.dst.deinit(); }
}

pub struct RefSpecRef {
    pub mode: Mode;
    pub op: Operation;
    pub src: ([]const u8)?;
    pub dst: ([]const u8)?;

    pub fn source(): ([]const u8)? { return _.src; }
    pub fn destination(): ([]const u8)? { return _.dst; }
    pub fn remote(): ([]const u8)? { return if (_.op == Operation.Push) _.dst else _.src; }
    pub fn local(): ([]const u8)? { return if (_.op == Operation.Push) _.src else _.dst; }
    pub fn allowNonFastForward(): bool { return _.mode == Mode.Force; }

    pub fn prefix(): ([]const u8)? {
        if (_.mode == Mode.Negative) return null;
        const sideOpt = if (_.op == Operation.Fetch) _.source() else _.destination();
        if (src_side := sideOpt) {
            if (bytesEq(src_side, "HEAD")) return src_side;
            if (!bytesStartsWith(src_side, "refs/")) return null;
            const sansRefs = src_side[5..];
            if (starPos := findByte(sansRefs, '*')) {
                if (starPos == 0) return null;
                let k: usize = 0;
                while (k < sansRefs.len) {
                    const ch = sansRefs[k];
                    if (ch == '?' || ch == '[' || ch == ']' || ch == '\\' || (k > starPos && ch == '*')) return null;
                    k += 1;
                }
                const pref = src_side[0..(5 + starPos)];
                return if (pref.len > 0) pref else null;
            }
            return src_side;
        }
        return null;
    }

    pub fn expandPrefixes(out: *CpVec<ByteBuf>) {
        if (_.mode == Mode.Negative) return;
        if (pref := _.prefix()) {
            out.push(cloneBytes(pref));
            return;
        }
        const sideOpt = if (_.op == Operation.Fetch) _.source() else _.destination();
        if (src_side := sideOpt) {
            if (bytesStartsWith(src_side, "refs/")) {
                if (findByte(src_side[5..], '/') == null) out.push(cloneBytes(src_side));
                return;
            }
            if (isFullObjectHash(src_side)) return;
            expandPartialNameCandidates(src_side, out);
        }
    }

    pub fn expand_prefixes(out: *CpVec<ByteBuf>) { _.expandPrefixes(out); }

    pub fn instruction(): Instruction {
        if (_.op == Operation.Fetch) {
            if (_.mode == Mode.Negative) return Instruction.fromFetch(FetchInstruction.exclude(_.src ?? ""));
            const allowNff = _.mode == Mode.Force;
            if (s := _.src) {
                if (d := _.dst) return Instruction.fromFetch(FetchInstruction.andUpdate(s, d, allowNff));
                return Instruction.fromFetch(FetchInstruction.only(s));
            }
            return Instruction.fromFetch(FetchInstruction.only("HEAD"));
        }
        if (_.mode == Mode.Negative) return Instruction.fromPush(PushInstruction.exclude(_.src ?? ""));
        const allowNff = _.mode == Mode.Force;
        if (s := _.src) {
            return Instruction.fromPush(PushInstruction.matching(s, _.dst ?? s, allowNff));
        }
        if (d := _.dst) return Instruction.fromPush(PushInstruction.deleteRef(d));
        return Instruction.fromPush(PushInstruction.allMatchingBranches(allowNff));
    }

    pub fn writeTo(out: *CpVec<u8>) { _.instruction().writeTo(out); }
    pub fn toBString(): CpVec<u8> { return _.instruction().toBString(); }
    pub fn to_bstring(): CpVec<u8> { return _.toBString(); }

    pub fn toOwned(): RefSpec {
        let hasSrc = false;
        let srcVec: CpVec<u8> = CpVec<u8>.new();
        if (s := _.src) { hasSrc = true; appendBytes(&srcVec, s); }
        let hasDst = false;
        let dstVec: CpVec<u8> = CpVec<u8>.new();
        if (d := _.dst) { hasDst = true; appendBytes(&dstVec, d); }
        return RefSpec { mode: _.mode, op: _.op, has_src: hasSrc, src: srcVec, has_dst: hasDst, dst: dstVec };
    }

    pub fn to_owned(): RefSpec { return _.toOwned(); }
    pub fn eq(other: RefSpecRef): bool { return _.instruction().eq(other.instruction()); }
}

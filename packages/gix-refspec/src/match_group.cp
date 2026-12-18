// Refspec `MatchGroup`, `Matcher`, `Needle`, `Mapping`, and outcome validation.
import { CpVec } from "cap:col";
import {
    ByteBuf,
    Operation,
    Mode,
    appendBytes,
    cloneBytes,
    bytesEq,
    bytesStartsWith,
    bytesEndsWith,
    findByte,
    isFullObjectHash,
    isNullObjectHash,
} from "./types.cp";
import { RefSpec, RefSpecRef, matchesPartialName } from "./spec.cp";

/// An item to match against a `MatchGroup` (`gix_refspec::match_group::Item`).
pub struct Item {
    pub full_ref_name: []const u8;
    pub target: ([]const u8)?;
    pub object: ([]const u8)?;

    pub static fn create(full_ref_name: []const u8, target: ([]const u8)?, object: ([]const u8)?): Item {
        return Item {
            full_ref_name: full_ref_name,
            target: target,
            object: object,
        };
    }

    pub static fn fromName(full_ref_name: []const u8): Item {
        return Item {
            full_ref_name: full_ref_name,
            target: null,
            object: null,
        };
    }
}

/// Discriminant for `SourceRef` (`gix_refspec::match_group::SourceRef`).
pub enum SourceKind {
    FullName,
    ObjectId,
}

/// The source (or left-hand) side of a mapping (`gix_refspec::match_group::SourceRef`).
pub struct SourceRef {
    pub kind: SourceKind;
    pub value: CpVec<u8>;

    pub static fn fullName(name: []const u8): SourceRef {
        return SourceRef {
            kind: SourceKind.FullName,
            value: cloneBytes(name),
        };
    }

    pub static fn objectId(oidHex: []const u8): SourceRef {
        return SourceRef {
            kind: SourceKind.ObjectId,
            value: cloneBytes(oidHex),
        };
    }

    pub fn asSlice(): []const u8 {
        return _.value.asSlice();
    }

    pub fn clone(): SourceRef {
        return SourceRef {
            kind: _.kind,
            value: cloneBytes(_.value.asSlice()),
        };
    }

    pub fn eq(other: SourceRef): bool {
        return _.kind == other.kind && bytesEq(_.value.asSlice(), other.value.asSlice());
    }

    pub fn deinit(*_) {
        _.value.deinit();
    }
}

/// A mapping from a remote ref to a local ref for fetches, or local to remote for pushes.
pub struct Mapping {
    pub item_index: usize?;
    pub lhs: SourceRef;
    pub has_rhs: bool;
    pub rhs: CpVec<u8>;
    pub spec_index: usize;

    pub fn rhsSlice(): ([]const u8)? {
        return if (_.has_rhs) _.rhs.asSlice() else null;
    }

    pub fn sameEndpoints(other: Mapping): bool {
        if (!_.lhs.eq(other.lhs) || _.has_rhs != other.has_rhs) return false;
        return if (_.has_rhs) bytesEq(_.rhs.asSlice(), other.rhs.asSlice()) else true;
    }

    pub fn clone(): Mapping {
        return Mapping {
            item_index: _.item_index,
            lhs: _.lhs.clone(),
            has_rhs: _.has_rhs,
            rhs: cloneBytes(_.rhs.asSlice()),
            spec_index: _.spec_index,
        };
    }

    pub fn deinit(*_) {
        _.lhs.deinit();
        _.rhs.deinit();
    }
}

pub enum NeedleKind {
    FullName,
    PartialName,
    Glob,
    Object,
}

/// Compiled pattern/literal matcher needle (`match_group::util::Needle`).
pub struct Needle {
    pub kind: NeedleKind;
    pub name: []const u8;
    pub asterisk_pos: usize;

    pub static fn fromSlice(v: []const u8): Needle {
        if (pos := findByte(v, '*')) {
            return Needle { kind: NeedleKind.Glob, name: v, asterisk_pos: pos };
        }
        if (bytesStartsWith(v, "refs/")) {
            return Needle { kind: NeedleKind.FullName, name: v, asterisk_pos: 0 };
        }
        if (isFullObjectHash(v)) {
            return Needle { kind: NeedleKind.Object, name: v, asterisk_pos: 0 };
        }
        return Needle { kind: NeedleKind.PartialName, name: v, asterisk_pos: 0 };
    }

    pub static fn literalOrGlob(v: []const u8): Needle {
        if (pos := findByte(v, '*')) {
            return Needle { kind: NeedleKind.Glob, name: v, asterisk_pos: pos };
        }
        return Needle { kind: NeedleKind.FullName, name: v, asterisk_pos: 0 };
    }

    pub fn toBStringReplace(has_capture: bool, captured: []const u8): CpVec<u8> {
        let out: CpVec<u8> = CpVec<u8>.new();
        if (_.kind == NeedleKind.FullName) {
            appendBytes(&out, _.name);
        } else if (_.kind == NeedleKind.PartialName) {
            appendBytes(&out, "refs/");
            if (!bytesStartsWith(_.name, "tags/") && !bytesStartsWith(_.name, "remotes/")) {
                appendBytes(&out, "heads/");
            }
            appendBytes(&out, _.name);
        } else if (_.kind == NeedleKind.Glob) {
            appendBytes(&out, _.name[0.._.asterisk_pos]);
            if (has_capture) appendBytes(&out, captured);
            appendBytes(&out, _.name[(_.asterisk_pos + 1)..]);
        } else {
            appendBytes(&out, "refs/heads/");
            appendBytes(&out, _.name);
        }
        return out;
    }

    pub fn toBString(): CpVec<u8> {
        return _.toBStringReplace(false, "");
    }
}

struct NeedleMatch {
    pub matched: bool;
    pub has_glob: bool;
    pub glob_start: usize;
    pub glob_end: usize;
}

fn noNeedleMatch(): NeedleMatch {
    return NeedleMatch { matched: false, has_glob: false, glob_start: 0, glob_end: 0 };
}

fn matchNeedle(n: Needle, item: Item): NeedleMatch {
    if (n.kind == NeedleKind.FullName) {
        return NeedleMatch { matched: bytesEq(n.name, item.full_ref_name), has_glob: false, glob_start: 0, glob_end: 0 };
    }
    if (n.kind == NeedleKind.PartialName) {
        return NeedleMatch { matched: matchesPartialName(n.name, item.full_ref_name), has_glob: false, glob_start: 0, glob_end: 0 };
    }
    if (n.kind == NeedleKind.Glob) {
        if (item.full_ref_name.len < n.asterisk_pos) return noNeedleMatch();
        if (!bytesEq(item.full_ref_name[0..n.asterisk_pos], n.name[0..n.asterisk_pos])) return noNeedleMatch();
        const tail = n.name[(n.asterisk_pos + 1)..];
        if (item.full_ref_name.len < n.asterisk_pos + tail.len || !bytesEndsWith(item.full_ref_name, tail)) {
            return noNeedleMatch();
        }
        return NeedleMatch {
            matched: true,
            has_glob: true,
            glob_start: n.asterisk_pos,
            glob_end: item.full_ref_name.len - tail.len,
        };
    }
    if (tgt := item.target) {
        if (!isNullObjectHash(tgt) && bytesEq(n.name, tgt)) {
            return NeedleMatch { matched: true, has_glob: false, glob_start: 0, glob_end: 0 };
        }
    }
    if (obj := item.object) {
        if (!isNullObjectHash(obj) && bytesEq(n.name, obj)) {
            return NeedleMatch { matched: true, has_glob: false, glob_start: 0, glob_end: 0 };
        }
    }
    return noNeedleMatch();
}

/// Result of `Matcher.matchesLhs` or `Matcher.matchesRhs`.
pub struct MatchStep {
    pub matched: bool;
    pub has_mapped: bool;
    pub mapped: CpVec<u8>;

    pub fn deinit(*_) {
        _.mapped.deinit();
    }
}

fn matchPair(hasFrom: bool, fromNeedle: Needle, hasTo: bool, toNeedle: Needle, item: Item): MatchStep {
    if (!hasFrom) return MatchStep { matched: false, has_mapped: false, mapped: .{} };
    const m = matchNeedle(fromNeedle, item);
    if (!m.matched) return MatchStep { matched: false, has_mapped: false, mapped: .{} };
    if (!hasTo) return MatchStep { matched: true, has_mapped: false, mapped: .{} };
    const captured = if (m.has_glob) item.full_ref_name[m.glob_start..m.glob_end] else "";
    return MatchStep {
        matched: true,
        has_mapped: true,
        mapped: toNeedle.toBStringReplace(m.has_glob, captured),
    };
}

/// Compiled refspec matcher (`gix_refspec::match_group::util::Matcher`).
pub struct Matcher {
    pub has_lhs: bool;
    pub lhs: Needle;
    pub has_rhs: bool;
    pub rhs: Needle;
    pub active: bool;

    pub static fn fromSpec(v: RefSpecRef): Matcher {
        let hasLhs = false;
        let lhsNeedle = Needle.fromSlice("");
        if (s := v.src) {
            hasLhs = true;
            if (v.mode == Mode.Negative && findByte(s, '*') == null) {
                lhsNeedle = Needle { kind: NeedleKind.FullName, name: s, asterisk_pos: 0 };
            } else {
                lhsNeedle = Needle.fromSlice(s);
            }
        }
        let hasRhs = false;
        let rhsNeedle = Needle.fromSlice("");
        if (d := v.dst) {
            hasRhs = true;
            rhsNeedle = Needle.fromSlice(d);
        }
        return Matcher {
            has_lhs: hasLhs,
            lhs: lhsNeedle,
            has_rhs: hasRhs,
            rhs: rhsNeedle,
            active: true,
        };
    }

    pub static fn forReverseMapping(v: RefSpecRef): Matcher {
        let hasLhs = false;
        let lhsNeedle = Needle.literalOrGlob("");
        if (s := v.src) {
            hasLhs = true;
            lhsNeedle = Needle.literalOrGlob(s);
        }
        let hasRhs = false;
        let rhsNeedle = Needle.literalOrGlob("");
        if (d := v.dst) {
            hasRhs = true;
            rhsNeedle = Needle.literalOrGlob(d);
        }
        return Matcher {
            has_lhs: hasLhs,
            lhs: lhsNeedle,
            has_rhs: hasRhs,
            rhs: rhsNeedle,
            active: true,
        };
    }

    pub fn matchesLhs(item: Item): MatchStep {
        return matchPair(_.has_lhs, _.lhs, _.has_rhs, _.rhs, item);
    }

    pub fn matchesRhs(item: Item): MatchStep {
        return matchPair(_.has_rhs, _.rhs, _.has_lhs, _.lhs, item);
    }
}

/// Validation issue: multiple distinct sources try to write the same destination ref.
pub struct ConflictIssue {
    pub destination_full_ref_name: CpVec<u8>;
    pub sources: CpVec<SourceRef>;
    pub specs: CpVec<ByteBuf>;

    pub fn deinit(*_) {
        _.destination_full_ref_name.deinit();
        let srcSlice = _.sources.asSlice();
        let i: usize = 0;
        while (i < srcSlice.len) {
            let s = srcSlice[i];
            s.deinit();
            i += 1;
        }
        _.sources.deinit();
        let spSlice = _.specs.asSlice();
        let j: usize = 0;
        while (j < spSlice.len) {
            let sp = spSlice[j];
            sp.deinit();
            j += 1;
        }
        _.specs.deinit();
    }
}

/// Fix applied during validation: a mapping with a partial destination was removed.
pub struct ValidationFix {
    pub name: CpVec<u8>;
    pub spec: RefSpec;

    pub fn deinit(*_) {
        _.name.deinit();
        _.spec.deinit();
    }
}

/// Error returned when `MatchOutcome.validated()` discovers conflicts.
pub struct ValidationError {
    pub issues: CpVec<ConflictIssue>;

    pub fn deinit(*_) {
        let sl = _.issues.asSlice();
        let i: usize = 0;
        while (i < sl.len) {
            let item = sl[i];
            item.deinit();
            i += 1;
        }
        _.issues.deinit();
    }
}

/// Result of `MatchOutcome.validated()`.
pub struct ValidationResult {
    pub ok: bool;
    pub mappings: CpVec<Mapping>;
    pub fixes: CpVec<ValidationFix>;
    pub err: ValidationError;

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }

    pub fn deinit(*_) {
        let mSl = _.mappings.asSlice();
        let i: usize = 0;
        while (i < mSl.len) {
            let m = mSl[i];
            m.deinit();
            i += 1;
        }
        _.mappings.deinit();

        let fSl = _.fixes.asSlice();
        let j: usize = 0;
        while (j < fSl.len) {
            let fx = fSl[j];
            fx.deinit();
            j += 1;
        }
        _.fixes.deinit();
        _.err.deinit();
    }
}

/// Outcome of `MatchGroup.matchLhs` or `MatchGroup.matchRhs`.
pub struct MatchOutcome {
    pub specs: CpVec<RefSpecRef>;
    pub mappings: CpVec<Mapping>;

    pub fn validated(): ValidationResult {
        const mapSlice = _.mappings.asSlice();
        const specSlice = _.specs.asSlice();

        let uniqueDsts: CpVec<[]const u8> = CpVec<[]const u8>.new();
        defer uniqueDsts.deinit();

        for (m of mapSlice) {
            if (m.has_rhs) {
                const dst = m.rhs.asSlice();
                let seenDst = false;
                for (d of uniqueDsts.asSlice()) {
                    if (bytesEq(d, dst)) {
                        seenDst = true;
                        break;
                    }
                }
                if (!seenDst) uniqueDsts.push(dst);
            }
        }

        let issues: CpVec<ConflictIssue> = CpVec<ConflictIssue>.new();
        for (dst of uniqueDsts.asSlice()) {
            let sources: CpVec<SourceRef> = CpVec<SourceRef>.new();
            let specStrs: CpVec<ByteBuf> = CpVec<ByteBuf>.new();

            for (m of mapSlice) {
                if (m.has_rhs && bytesEq(m.rhs.asSlice(), dst)) {
                    let dupSrc = false;
                    for (s of sources.asSlice()) {
                        if (s.eq(m.lhs)) {
                            dupSrc = true;
                            break;
                        }
                    }
                    if (!dupSrc) {
                        sources.push(m.lhs.clone());
                        specStrs.push(specSlice[m.spec_index].toBString());
                    }
                }
            }

            if (sources.asSlice().len > 1) {
                issues.push(ConflictIssue {
                    destination_full_ref_name: cloneBytes(dst),
                    sources: sources,
                    specs: specStrs,
                });
            } else {
                const sSl = sources.asSlice();
                let sIdx: usize = 0;
                while (sIdx < sSl.len) {
                    let s = sSl[sIdx];
                    s.deinit();
                    sIdx += 1;
                }
                sources.deinit();
                const spSl = specStrs.asSlice();
                let spIdx: usize = 0;
                while (spIdx < spSl.len) {
                    let sp = spSl[spIdx];
                    sp.deinit();
                    spIdx += 1;
                }
                specStrs.deinit();
            }
        }

        if (issues.asSlice().len > 0) {
            return ValidationResult {
                ok: false,
                mappings: .{},
                fixes: .{},
                err: ValidationError { issues: issues },
            };
        }

        let kept: CpVec<Mapping> = CpVec<Mapping>.new();
        let fixes: CpVec<ValidationFix> = CpVec<ValidationFix>.new();
        for (m of mapSlice) {
            if (m.has_rhs) {
                const dst = m.rhs.asSlice();
                if (bytesStartsWith(dst, "refs/") || bytesEq(dst, "HEAD")) {
                    kept.push(m.clone());
                } else {
                    fixes.push(ValidationFix {
                        name: cloneBytes(dst),
                        spec: specSlice[m.spec_index].toOwned(),
                    });
                }
            } else {
                kept.push(m.clone());
            }
        }
        return ValidationResult {
            ok: true,
            mappings: kept,
            fixes: fixes,
            err: ValidationError { issues: issues },
        };
    }

    pub fn deinit(*_) {
        _.specs.deinit();
        let mSl = _.mappings.asSlice();
        let i: usize = 0;
        while (i < mSl.len) {
            let m = mSl[i];
            m.deinit();
            i += 1;
        }
        _.mappings.deinit();
    }
}

fn freeMappingVal(m: Mapping) {
    let mut_m = Mapping {
        item_index: m.item_index,
        lhs: m.lhs,
        has_rhs: m.has_rhs,
        rhs: m.rhs,
        spec_index: m.spec_index,
    };
    mut_m.deinit();
}

fn pushUniqueMapping(out: *CpVec<Mapping>, candidate: Mapping) {
    for (existing of out.asSlice()) {
        if (existing.sameEndpoints(candidate)) {
            freeMappingVal(candidate);
            return;
        }
    }
    out.push(candidate);
}

fn applyNegations(out: *CpVec<Mapping>, specSlice: []const RefSpecRef, matcherSlice: []const Matcher, checkActive: bool): CpVec<Mapping> {
    let finalMappings: CpVec<Mapping> = CpVec<Mapping>.new();
    const curSlice = out.asSlice();
    let mIdx: usize = 0;
    while (mIdx < curSlice.len) {
        let excluded = false;
        if (curSlice[mIdx].lhs.kind == SourceKind.FullName) {
            const checkItem = Item.fromName(curSlice[mIdx].lhs.asSlice());
            let nIdx: usize = 0;
            while (nIdx < specSlice.len) {
                if (specSlice[nIdx].mode == Mode.Negative && (!checkActive || matcherSlice[nIdx].active)) {
                    let step = matcherSlice[nIdx].matchesLhs(checkItem);
                    const hit = step.matched;
                    step.deinit();
                    if (hit) {
                        excluded = true;
                        break;
                    }
                }
                nIdx += 1;
            }
        }
        if (!excluded) {
            finalMappings.push(curSlice[mIdx].clone());
        }
        freeMappingVal(curSlice[mIdx]);
        mIdx += 1;
    }
    out.deinit();
    return finalMappings;
}

fn cloneSpecs(specSlice: []const RefSpecRef): CpVec<RefSpecRef> {
    let copy: CpVec<RefSpecRef> = CpVec<RefSpecRef>.new();
    for (s of specSlice) copy.push(s);
    return copy;
}

/// Match a list of refspecs in order while handling negation, conflicts, and one-to-many mappings.
pub struct MatchGroup {
    pub specs: CpVec<RefSpecRef>;

    pub static fn empty(): MatchGroup {
        return MatchGroup { specs: .{} };
    }

    pub static fn fromFetchSpecs(inputSpecs: []const RefSpecRef): MatchGroup {
        let specs: CpVec<RefSpecRef> = CpVec<RefSpecRef>.new();
        for (s of inputSpecs) {
            if (s.op == Operation.Fetch) specs.push(s);
        }
        return MatchGroup { specs: specs };
    }

    pub static fn from_fetch_specs(inputSpecs: []const RefSpecRef): MatchGroup {
        return MatchGroup.fromFetchSpecs(inputSpecs);
    }

    pub static fn fromPushSpecs(inputSpecs: []const RefSpecRef): MatchGroup {
        let specs: CpVec<RefSpecRef> = CpVec<RefSpecRef>.new();
        for (s of inputSpecs) {
            if (s.op == Operation.Push) specs.push(s);
        }
        return MatchGroup { specs: specs };
    }

    pub static fn from_push_specs(inputSpecs: []const RefSpecRef): MatchGroup {
        return MatchGroup.fromPushSpecs(inputSpecs);
    }

    pub fn matchLhs(items: []const Item): MatchOutcome {
        const specSlice = _.specs.asSlice();
        let out: CpVec<Mapping> = CpVec<Mapping>.new();
        let matchers: CpVec<Matcher> = CpVec<Matcher>.new();
        defer matchers.deinit();

        let idx: usize = 0;
        while (idx < specSlice.len) {
            let m = Matcher.fromSpec(specSlice[idx]);
            if (m.has_lhs && m.lhs.kind == NeedleKind.Object) {
                const rhsVec = if (m.has_rhs) m.rhs.toBString() else CpVec<u8>.new();
                pushUniqueMapping(&out, Mapping {
                    item_index: null,
                    lhs: SourceRef.objectId(m.lhs.name),
                    has_rhs: m.has_rhs,
                    rhs: rhsVec,
                    spec_index: idx,
                });
                m.active = false;
            }
            matchers.push(m);
            idx += 1;
        }

        const matcherSlice = matchers.asSlice();
        let hasNegation = false;
        let sIdx: usize = 0;
        while (sIdx < specSlice.len) {
            if (specSlice[sIdx].mode == Mode.Negative) {
                hasNegation = true;
                sIdx += 1;
                continue;
            }
            if (!matcherSlice[sIdx].active) {
                sIdx += 1;
                continue;
            }
            let itemIdx: usize = 0;
            while (itemIdx < items.len) {
                let step = matcherSlice[sIdx].matchesLhs(items[itemIdx]);
                if (step.matched) {
                    pushUniqueMapping(&out, Mapping {
                        item_index: itemIdx,
                        lhs: SourceRef.fullName(items[itemIdx].full_ref_name),
                        has_rhs: step.has_mapped,
                        rhs: step.mapped,
                        spec_index: sIdx,
                    });
                } else {
                    step.deinit();
                }
                itemIdx += 1;
            }
            sIdx += 1;
        }

        const finalMappings = if (hasNegation) applyNegations(&out, specSlice, matcherSlice, true) else out;
        return MatchOutcome { specs: cloneSpecs(specSlice), mappings: finalMappings };
    }

    pub fn match_lhs(items: []const Item): MatchOutcome {
        return _.matchLhs(items);
    }

    pub fn matchRhs(items: []const Item): MatchOutcome {
        const specSlice = _.specs.asSlice();
        let out: CpVec<Mapping> = CpVec<Mapping>.new();
        let matchers: CpVec<Matcher> = CpVec<Matcher>.new();
        defer matchers.deinit();

        for (sp of specSlice) matchers.push(Matcher.forReverseMapping(sp));

        const matcherSlice = matchers.asSlice();
        let hasNegation = false;
        let sIdx: usize = 0;
        while (sIdx < specSlice.len) {
            if (specSlice[sIdx].mode == Mode.Negative) {
                hasNegation = true;
                sIdx += 1;
                continue;
            }
            let itemIdx: usize = 0;
            while (itemIdx < items.len) {
                let step = matcherSlice[sIdx].matchesRhs(items[itemIdx]);
                if (step.matched && step.has_mapped) {
                    pushUniqueMapping(&out, Mapping {
                        item_index: itemIdx,
                        lhs: SourceRef {
                            kind: SourceKind.FullName,
                            value: step.mapped,
                        },
                        has_rhs: true,
                        rhs: cloneBytes(items[itemIdx].full_ref_name),
                        spec_index: sIdx,
                    });
                } else {
                    step.deinit();
                }
                itemIdx += 1;
            }
            sIdx += 1;
        }

        const finalMappings = if (hasNegation) applyNegations(&out, specSlice, matcherSlice, false) else out;
        return MatchOutcome { specs: cloneSpecs(specSlice), mappings: finalMappings };
    }

    pub fn match_rhs(items: []const Item): MatchOutcome {
        return _.matchRhs(items);
    }

    pub fn deinit(*_) {
        _.specs.deinit();
    }
}

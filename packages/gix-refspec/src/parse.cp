// Refspec parser (`gix_refspec::parse`).
import { CpVec } from "cap:col";
import { Operation, Mode, bytesEq, rfindByte, looksLikeObjectHash, isValidPartialRefName } from "./types.cp";
import { RefSpecRef } from "./spec.cp";

pub enum ParseErrorKind {
    None,
    EmptyPushSpec,
    NegativeHasDestination,
    PushEmptyDestination,
    MismatchedPattern,
    NegativeObjectHash,
    NegativeEmpty,
    MultipleGlobs,
    InvalidRefName,
}

pub struct ParseError {
    pub kind: ParseErrorKind;
    pub message: string;
    pub input: []const u8;

    pub static fn none(): ParseError {
        return ParseError { kind: ParseErrorKind.None, message: "", input: "" };
    }
    pub static fn create(kind: ParseErrorKind, message: string, input: []const u8): ParseError {
        return ParseError { kind: kind, message: message, input: input };
    }
}

pub struct ParseResult {
    pub ok: bool;
    pub value: RefSpecRef;
    pub err: ParseError;

    pub static fn fromOk(spec: RefSpecRef): ParseResult {
        return ParseResult { ok: true, value: spec, err: ParseError.none() };
    }
    pub static fn fromErr(err: ParseError): ParseResult {
        return ParseResult {
            ok: false,
            value: RefSpecRef { mode: Mode.Normal, op: Operation.Fetch, src: null, dst: null },
            err: err,
        };
    }
    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

struct SideCheck {
    pub ok: bool;
    pub has_glob: bool;
    pub err: ParseError;
}

fn validatePartialNameWithSingleGlob(spec: []const u8): bool {
    let buf: CpVec<u8> = CpVec<u8>.new();
    defer buf.deinit();
    for (b of spec) buf.push(if (b == '*') 'a' else b);
    return isValidPartialRefName(buf.asSlice());
}

fn validateSide(sideOpt: ([]const u8)?, anyName: bool): SideCheck {
    if (spec := sideOpt) {
        let globCount: usize = 0;
        for (b of spec) {
            if (b == '*') {
                globCount += 1;
                if (globCount > 1) {
                    return SideCheck { ok: false, has_glob: false, err: ParseError.create(ParseErrorKind.MultipleGlobs, "refspec patterns may only contain a single '*' character", spec) };
                }
            }
        }
        const hasGlobs = globCount > 0;
        if (hasGlobs) {
            if (!validatePartialNameWithSingleGlob(spec)) {
                return SideCheck { ok: false, has_glob: true, err: ParseError.create(ParseErrorKind.InvalidRefName, "Invalid partial reference name in glob refspec", spec) };
            }
        } else if (!anyName && !isValidPartialRefName(spec)) {
            return SideCheck { ok: false, has_glob: false, err: ParseError.create(ParseErrorKind.InvalidRefName, "Invalid partial reference name in refspec", spec) };
        }
        return SideCheck { ok: true, has_glob: hasGlobs, err: ParseError.none() };
    }
    return SideCheck { ok: true, has_glob: false, err: ParseError.none() };
}

fn fetchHeadOnly(mode: Mode): RefSpecRef {
    return RefSpecRef { mode: mode, op: Operation.Fetch, src: "HEAD", dst: null };
}

pub fn parse(inputSpec: []const u8, operation: Operation): ParseResult {
    let spec = inputSpec;
    let mode = Mode.Normal;

    if (spec.len == 0) {
        if (operation == Operation.Push) {
            return ParseResult.fromErr(ParseError.create(ParseErrorKind.EmptyPushSpec, "Empty refspecs are invalid", inputSpec));
        }
        return ParseResult.fromOk(fetchHeadOnly(Mode.Normal));
    }

    if (spec[0] == '^') {
        spec = spec[1..];
        mode = Mode.Negative;
    } else if (spec[0] == '+') {
        spec = spec[1..];
        mode = Mode.Force;
    }

    let src: ([]const u8)? = null;
    let dst: ([]const u8)? = null;

    if (pos := rfindByte(spec, ':')) {
        if (mode == Mode.Negative) {
            return ParseResult.fromErr(ParseError.create(ParseErrorKind.NegativeHasDestination, "Negative refspecs cannot have destinations as they exclude sources", inputSpec));
        }
        const left = spec[0..pos];
        const right = spec[(pos + 1)..];
        if (left.len == 0 && right.len == 0) {
            src = if (operation == Operation.Push) null else "HEAD";
        } else if (left.len == 0) {
            src = if (operation == Operation.Push) null else "HEAD";
            dst = right;
        } else if (right.len == 0) {
            if (operation == Operation.Push) {
                return ParseResult.fromErr(ParseError.create(ParseErrorKind.PushEmptyDestination, "Cannot push into an empty destination", inputSpec));
            }
            src = left;
        } else {
            src = left;
            dst = right;
        }
    } else {
        src = if (spec.len > 0) spec else null;
        if (operation == Operation.Fetch && mode != Mode.Negative && src == null) {
            return ParseResult.fromOk(fetchHeadOnly(mode));
        }
    }

    if (s := src) { if (bytesEq(s, "@")) src = "HEAD"; }

    const srcCheck = validateSide(src, operation == Operation.Push && dst != null);
    if (!srcCheck.ok) return ParseResult.fromErr(srcCheck.err);
    const dstCheck = validateSide(dst, false);
    if (!dstCheck.ok) return ParseResult.fromErr(dstCheck.err);

    if (mode != Mode.Negative && srcCheck.has_glob != dstCheck.has_glob && !(operation == Operation.Push && dst == null)) {
        return ParseResult.fromErr(ParseError.create(ParseErrorKind.MismatchedPattern, "Both sides of a two-sided specification need a pattern, like 'a/*:b/*'", inputSpec));
    }

    if (mode == Mode.Negative) {
        if (s := src) {
            if (looksLikeObjectHash(s)) {
                return ParseResult.fromErr(ParseError.create(ParseErrorKind.NegativeObjectHash, "Negative specs must not be object hashes", s));
            }
        } else {
            return ParseResult.fromErr(ParseError.create(ParseErrorKind.NegativeEmpty, "Negative specs must not be empty", inputSpec));
        }
    }

    return ParseResult.fromOk(RefSpecRef { mode: mode, op: operation, src: src, dst: dst });
}

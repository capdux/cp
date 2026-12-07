// UAX #14 pair decision table (linebreak@2.2.0)
import {
    AL, HL, QU, CB, HY, HH, BA, NS, BB, SY, IN, NU, PR, PO, OP, IS, CL, CP,
    ID, EB, EM, JL, JV, JT, H2, H3, AP, AK, AS, VF, VI, RI,
    CLASS_COUNT, isAlphabetic
} from "./classes.cp";

pub const NO_BREAK: u8 = 0;
pub const BREAK: u8 = 1;
pub const QUOTE_CONTEXT: u8 = 1 << 1;
pub const HYPHEN_CONTEXT: u8 = 1 << 2;
pub const NUMERIC_CONTEXT: u8 = 1 << 3;
pub const AKSARA_CONTEXT: u8 = 1 << 4;
pub const BRACKET_CONTEXT: u8 = 1 << 5;
pub const RI_CONTEXT: u8 = 1 << 6;
pub const EMOJI_CONTEXT: u8 = 1 << 7;

fn isHangul(c: u8): bool { return c == JL || c == JV || c == JT || c == H2 || c == H3; }
fn isIdeographic(c: u8): bool { return c == ID || c == EB || c == EM; }
fn isPrefixPostfix(c: u8): bool { return c == PR || c == PO; }
fn isLetterNumber(c: u8): bool { return c == AL || c == HL || c == NU; }
fn isJamoAfterL(c: u8): bool { return c == JL || c == JV || c == H2 || c == H3; }
fn isJamoV(c: u8): bool { return c == JV || c == H2; }
fn isJamoVT(c: u8): bool { return c == JV || c == JT; }
fn isJamoT(c: u8): bool { return c == JT || c == H3; }
fn isAksaraClass(c: u8): bool { return c == AK || c == AS || c == AL; }
fn isNumericContextEnd(c: u8): bool { return c == SY || c == IS || c == CL || c == CP; }

pub fn getPairDecision(left: u8, right: u8): u8 {
    let decision: u8 = BREAK;

    // LB19/LB19a
    if (left == QU || right == QU) {
        decision |= QUOTE_CONTEXT;
    }

    // LB20
    if (left == CB || right == CB) {
        return decision;
    }

    // LB20a/LB21a
    if (left == HY || left == HH) {
        decision |= HYPHEN_CONTEXT;
    }

    // LB21/LB21b/LB22
    if (right == BA || right == HY || right == HH || right == NS || left == BB ||
        (left == SY && right == HL) || right == IN) {
        return NO_BREAK;
    }

    const left_alpha = isAlphabetic(left);
    const right_alpha = isAlphabetic(right);
    const left_affix = isPrefixPostfix(left);
    const right_affix = isPrefixPostfix(right);

    // LB23/LB23a/LB24
    if ((left_alpha && right == NU) || (left == NU && right_alpha) ||
        (left == PR && isIdeographic(right)) ||
        (isIdeographic(left) && right == PO) ||
        (left_affix && right_alpha) || (left_alpha && right_affix)) {
        return NO_BREAK;
    }

    // LB25
    if ((left == NU && right_affix) ||
        (right == NU && (left_affix || left == HY || left == IS || left == NU))) {
        return NO_BREAK;
    }
    if ((right_affix && isNumericContextEnd(left)) ||
        (left_affix && right == OP) || (left == SY && right == NU)) {
        decision |= NUMERIC_CONTEXT;
    }

    // LB26/LB27
    if ((left == JL && isJamoAfterL(right)) ||
        (isJamoV(left) && isJamoVT(right)) ||
        (isJamoT(left) && right == JT) ||
        (isHangul(left) && right == PO) ||
        (left == PR && isHangul(right))) {
        return NO_BREAK;
    }

    // LB28/LB28a/LB29
    if ((left_alpha && right_alpha) ||
        (left == AP && (right == AK || right == AS)) ||
        ((left == AK || left == AS) && (right == VF || right == VI)) ||
        (left == IS && right_alpha)) {
        return NO_BREAK;
    }
    if ((left == AP && right == AL) ||
        (left == AL && (right == VF || right == VI)) ||
        (left == VI && (right == AK || right == AL)) ||
        (isAksaraClass(left) && isAksaraClass(right))) {
        decision |= AKSARA_CONTEXT;
    }

    // LB30/LB30a/LB30b
    if ((right == OP && isLetterNumber(left)) ||
        (left == CP && isLetterNumber(right))) {
        decision |= BRACKET_CONTEXT;
    }
    if (left == RI && right == RI) {
        decision |= RI_CONTEXT;
    }
    if (right == EM) {
        if (left == EB) return NO_BREAK;
        decision |= EMOJI_CONTEXT;
    }

    return decision;
}

pub fn lookupPairDecision(left: u8, right: u8): u8 {
    if ((left as usize) >= CLASS_COUNT || (right as usize) >= CLASS_COUNT) return BREAK;
    return getPairDecision(left, right);
}

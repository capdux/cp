const std = @import("std");
import { Change, ChangeList, changePush, changeSlice } from "./change";

pub const MAX_DIFF_TOKENS: usize = 128;
pub const MAX_DIFF_STEPS: usize = 64;

pub fn minUnchanged(sizeA: usize, sizeB: usize): usize {
    const bigger = if (sizeA > sizeB) sizeA else sizeB;
    const tenth = bigger / 10;
    const clampedLo = if (tenth < 2) 2 else tenth;
    return if (clampedLo > 15) 15 else clampedLo;
}

pub fn computeDiff(docA: string, docB: string, range: Change): ChangeList {
    let out = ChangeList {};
    if (range.toA > docA.len || range.toB > docB.len || range.fromA > range.toA || range.fromB > range.toB) {
        changePush(&out, range);
        return out;
    }
    const tokA = docA[range.fromA .. range.toA];
    const tokB = docB[range.fromB .. range.toB];
    return diffBytes(tokA, tokB, range);
}

pub fn diffBytes(tokA: string, tokB: string, range: Change): ChangeList {
    let out = ChangeList {};
    let start: usize = 0;
    let endA: usize = tokA.len;
    let endB: usize = tokB.len;

    while (start < tokA.len && start < tokB.len && tokA[start] == tokB[start]) {
        start += 1;
    }
    if (start == tokA.len && start == tokB.len) return out;

    while (endA > start && endB > start && tokA[endA - 1] == tokB[endB - 1]) {
        endA -= 1;
        endB -= 1;
    }
    if (endA == start && endB == start) return out;

    const lenA = endA - start;
    const lenB = endB - start;
    if (lenA == 0 || lenB == 0 || (lenA == 1 && lenB == 1) || lenA > MAX_DIFF_TOKENS || lenB > MAX_DIFF_TOKENS) {
        changePush(&out, changeSlice(range, start, endA, start, endB));
        return out;
    }

    const maxSum = lenA + lenB;
    const maxD = if (maxSum > MAX_DIFF_STEPS) MAX_DIFF_STEPS else maxSum;
    const offD: i32 = (maxD as i32) + 1;
    const stride = (MAX_DIFF_STEPS + 2) * 2;
    let history: [MAX_DIFF_STEPS + 1][stride]i32 = undefined;
    let frontier: [stride]i32 = [-1; stride];

    let size: usize = 0;
    while (size <= maxD) : (size += 1) {
        const sI: i32 = size as i32;
        let diag: i32 = -sI;
        while (diag <= sI) : (diag += 2) {
            const idxNext: usize = (diag + 1 + offD) as usize;
            const idxPrev: usize = (diag - 1 + offD) as usize;
            const nextV = frontier[idxNext];
            const prevV = frontier[idxPrev];
            let x: i32 = if (size == 0) 0 else (if (nextV < prevV) prevV else nextV + 1);
            let y: i32 = x + diag;
            while (x >= 0 && y >= 0 && (x as usize) < lenA && (y as usize) < lenB &&
                tokA[start + (x as usize)] == tokB[start + (y as usize)])
            {
                x += 1;
                y += 1;
            }
            frontier[(diag + offD) as usize] = x;

            if ((x as usize) >= lenA && (y as usize) >= lenB) {
                let raw = ChangeList {};
                const minSpan = minUnchanged(lenA, lenB);
                let hasAcc = false;
                let fromA: usize = 0;
                let toA: usize = 0;
                let fromB: usize = 0;
                let toB: usize = 0;

                let curDiag = diag;
                let step = size;
                while (step > 0) {
                    step -= 1;
                    const prevFrontier = history[step];
                    const nV = prevFrontier[(curDiag + 1 + offD) as usize];
                    const pV = prevFrontier[(curDiag - 1 + offD) as usize];
                    let fA: usize = 0;
                    let tA: usize = 0;
                    let fB: usize = 0;
                    let tB: usize = 0;
                    if (nV < pV) {
                        curDiag -= 1;
                        const px: usize = (pV as usize) + start;
                        const py: usize = ((pV + curDiag) as usize) + start;
                        fA = px;
                        tA = px;
                        fB = py;
                        tB = py + 1;
                    } else {
                        curDiag += 1;
                        const nx: usize = (nV as usize) + start;
                        const ny: usize = ((nV + curDiag) as usize) + start;
                        fA = nx;
                        tA = nx + 1;
                        fB = ny;
                        tB = ny;
                    }
                    if (hasAcc && fromA < tA + minSpan) {
                        fromA = fA;
                        fromB = fB;
                    } else {
                        if (hasAcc) changePush(&raw, changeSlice(range, fromA, toA, fromB, toB));
                        fromA = fA;
                        toA = tA;
                        fromB = fB;
                        toB = tB;
                        hasAcc = true;
                    }
                }
                if (hasAcc) changePush(&raw, changeSlice(range, fromA, toA, fromB, toB));
                // Reverse into out
                let r: usize = raw.len;
                while (r > 0) {
                    r -= 1;
                    changePush(&out, raw.items[r]);
                }
                return out;
            }
        }
        history[size] = frontier;
    }

    changePush(&out, changeSlice(range, start, endA, start, endB));
    return out;
}

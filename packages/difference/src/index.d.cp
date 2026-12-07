// Type definitions for CP

import { Vec } from "cap:collections";
import { LcsResult, strsplit, joinSlices, lcs } from "./lcs.cp";
import { DifferenceKind, Difference, merge } from "./merge.cp";
export fn appendBytes(out: &mut []u8, s: &[]u8);
export class Changeset {
    diffs: []Difference,
    split: []u8,
    distance: i32,
    fn new(orig: &[]u8, edit: &[]u8, split: &[]u8): Changeset;
    fn formatDisplay(out: &mut []u8);
    fn toDisplayString(): []u8;
    fn len(): usize;
    fn deinit(_: auto);
}

export fn diff(orig: &[]u8, edit: &[]u8, split: &[]u8): Changeset;
export fn checkDiffDistance(orig: &[]u8, edit: &[]u8, split: &[]u8, expected: i32): bool;
export fn splitFromMode(mode: &[]u8): &[]u8;

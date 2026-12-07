// Type definitions for CP

export fn ascending(a: f64, b: f64): i8;
export fn descending(a: f64, b: f64): i8;
export class ChordSubgroup {
    index: usize,
    startAngle: f64,
    endAngle: f64,
    value: f64,
}

export class Chord {
    source: ChordSubgroup,
    target: ChordSubgroup,
}

export class ChordGroup {
    index: usize,
    startAngle: f64,
    endAngle: f64,
    value: f64,
}

export class Chords {
    chords: []Chord,
    groups: []ChordGroup,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ChordSlot {
    source: ChordSubgroup?,
    target: ChordSubgroup?,
}

export fn sortIndexByValue(indices: []usize, values: &[]f64, cmp: Comparator);
export fn sortDirectedSubgroups(indices: []isize, row: usize, n: usize, m: &[]f64, cmp: Comparator);
export fn sortChordsBySum(items: []Chord, cmp: Comparator);
export class ChordLayout {
    directed: bool,
    transpose: bool,
    pad_angle: f64,
    sort_groups: Comparator?,
    sort_subgroups: Comparator?,
    sort_chords: Comparator?,
    fn padAngle(_: auto, angle: f64): &mut ChordLayout;
    fn sortGroups(_: auto, cmp: Comparator?): &mut ChordLayout;
    fn sortSubgroups(_: auto, cmp: Comparator?): &mut ChordLayout;
    fn sortChords(_: auto, cmp: Comparator?): &mut ChordLayout;
    fn compute(allocator: std.mem.Allocator, matrix: &[]f64, n: usize): !Chords;
}

export fn chord(): ChordLayout;
export fn chordTranspose(): ChordLayout;
export fn chordDirected(): ChordLayout;
export fn appendFmt(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), comptime fmt: string, args: auto): !void;
export fn appendArc(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), r: f64, a0: f64, a1: f64): !void;
export class RibbonGenerator {
    source_radius: f64,
    target_radius: f64,
    pad_angle: f64,
    has_head: bool,
    head_radius: f64,
    fn radius(_: auto, r: f64): &mut RibbonGenerator;
    fn sourceRadius(_: auto, r: f64): &mut RibbonGenerator;
    fn targetRadius(_: auto, r: f64): &mut RibbonGenerator;
    fn padAngle(_: auto, a: f64): &mut RibbonGenerator;
    fn headRadius(_: auto, r: f64): &mut RibbonGenerator;
    fn path(allocator: std.mem.Allocator, c: Chord): ![]u8;
}

export fn ribbon(): RibbonGenerator;
export fn ribbonArrow(): RibbonGenerator;

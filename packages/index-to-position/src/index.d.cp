// Type definitions for CP

export class Options {
    oneBased: bool,
    oneBasedLine: bool?,
    oneBasedColumn: bool?,
}

export class Position {
    line: usize,
    column: usize,
}

export class Offsets {
    lineOffset: usize,
    columnOffset: usize,
}

export fn getOffsets(options: Options): Offsets;
export fn getPosition(text: &[]u8, textIndex: usize, options: Options): Position;
export fn indexToPosition(text: &[]u8, textIndex: i64, options: Options): Position ! IndexToPositionError;

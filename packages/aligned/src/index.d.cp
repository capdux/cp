// Type definitions for CP

export error AlignedError { UnalignedStartIndex, OutOfBounds }

export class A1 {
    _marker: u0,
}

export class A2 {
    _marker: u0,
}

export class A4 {
    _marker: u0,
}

export class A8 {
    _marker: u0,
}

export class A16 {
    _marker: u0,
}

export class A32 {
    _marker: u0,
}

export class A64 {
    _marker: u0,
}

export fn isAlignmentMarker(comptime A: type): bool;
export fn alignmentOf(comptime A: type): usize;
export fn effectiveAlignment(comptime A: type, comptime T: type): usize;
export fn isIndexAlignedFor(comptime A: type, comptime T: type, index: usize): bool;
export fn isAddrAligned(comptime A: type, addr: usize): bool;
export fn ArrayElemType(comptime T: type): type;
export fn isArrayType(comptime T: type): bool;
export fn AlignedSlice(comptime A: type, comptime T: type): type;
export fn AlignedSliceMut(comptime A: type, comptime T: type): type;
export fn Aligned(comptime A: type, comptime T: type): type;
export fn aligned(comptime A: type, comptime T: type, value: T): Aligned(A, T);

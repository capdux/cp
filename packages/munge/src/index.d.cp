// Type definitions for CP

import {  } from "../../maybe-uninit/src/index.cp";
export enum DestructuringMode {
    Borrow,
    Move
}

export class Borrow {
    fn mode(): DestructuringMode;
}

export class Move {
    fn mode(): DestructuringMode;
}

export fn Cell(comptime T: type): type;
export fn UnsafeCell(comptime T: type): type;
export fn ManuallyDrop(comptime T: type): type;
export fn BorrowDestructurer(comptime T: type): type;
export fn MoveDestructurer(comptime T: type): type;
export fn FieldType(comptime Container: type, comptime field_name: &[]u8): type;
export fn fieldOffset(comptime Container: type, comptime field_name: &[]u8): usize;
export fn projectPtrMut(comptime Container: type, comptime field_name: &[]u8, base: &mut Container): &mut FieldType(Container, field_name);
export fn projectPtrConst(comptime Container: type, comptime field_name: &[]u8, base: &Container): &FieldType(Container, field_name);
export fn projectMaybeUninitMut(comptime Container: type, comptime field_name: &[]u8, mu: &mut MaybeUninit(Container)): &mut MaybeUninit(FieldType(Container, field_name));
export fn projectMaybeUninitConst(comptime Container: type, comptime field_name: &[]u8, mu: &MaybeUninit(Container)): &MaybeUninit(FieldType(Container, field_name));
export fn moveMaybeUninitField(comptime Container: type, comptime field_name: &[]u8, mu: &MaybeUninit(Container)): MaybeUninit(FieldType(Container, field_name));
export fn writeMaybeUninitField(comptime Container: type, comptime field_name: &[]u8, mu: &mut MaybeUninit(Container), val: FieldType(Container, field_name)): &mut FieldType(Container, field_name);
export fn projectMaybeUninitIndexMut(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem), index: usize): &mut MaybeUninit(Elem);
export fn projectMaybeUninitIndexConst(comptime Elem: type, comptime N: usize, mu: &MaybeUninit([N]Elem), index: usize): &MaybeUninit(Elem);
export fn destructureMaybeUninitArrayMut(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem)): [N]&mut MaybeUninit(Elem);
export fn projectCellMut(comptime Container: type, comptime field_name: &[]u8, cell: &mut Cell(Container)): &mut Cell(FieldType(Container, field_name));
export fn projectCellConst(comptime Container: type, comptime field_name: &[]u8, cell: &Cell(Container)): &Cell(FieldType(Container, field_name));
export fn moveCellField(comptime Container: type, comptime field_name: &[]u8, cell: &Cell(Container)): Cell(FieldType(Container, field_name));
export fn projectCellIndexMut(comptime Elem: type, comptime N: usize, cell: &mut Cell([N]Elem), index: usize): &mut Cell(Elem);
export fn destructureCellArrayMut(comptime Elem: type, comptime N: usize, cell: &mut Cell([N]Elem)): [N]&mut Cell(Elem);
export fn projectUnsafeCellMut(comptime Container: type, comptime field_name: &[]u8, cell: &mut UnsafeCell(Container)): &mut UnsafeCell(FieldType(Container, field_name));
export fn projectUnsafeCellConst(comptime Container: type, comptime field_name: &[]u8, cell: &UnsafeCell(Container)): &UnsafeCell(FieldType(Container, field_name));
export fn moveUnsafeCellField(comptime Container: type, comptime field_name: &[]u8, cell: &UnsafeCell(Container)): UnsafeCell(FieldType(Container, field_name));
export fn projectManuallyDropMut(comptime Container: type, comptime field_name: &[]u8, md: &mut ManuallyDrop(Container)): &mut FieldType(Container, field_name);
export fn projectManuallyDropConst(comptime Container: type, comptime field_name: &[]u8, md: &ManuallyDrop(Container)): &FieldType(Container, field_name);
export fn moveManuallyDropField(comptime Container: type, comptime field_name: &[]u8, md: &ManuallyDrop(Container)): ManuallyDrop(FieldType(Container, field_name));
export fn splitMaybeUninitSliceMut(comptime T: type, slice: []MaybeUninit(T), mid: usize): [2][]MaybeUninit(T);
export fn splitCellSliceMut(comptime T: type, slice: []Cell(T), mid: usize): [2][]Cell(T);
export fn fieldsAreDisjoint(comptime Container: type, comptime field_a: &[]u8, comptime field_b: &[]u8): bool;
export fn Pair(comptime A: type, comptime B: type): type;
export fn initMaybeUninitPair(comptime A: type, comptime B: type, mu: &mut MaybeUninit(Pair(A, B)), a: A, b: B): Pair(A, B);
export fn Triple(comptime A: type, comptime B: type, comptime C: type): type;
export fn initMaybeUninitTriple(comptime A: type, comptime B: type, comptime C: type, mu: &mut MaybeUninit(Triple(A, B, C)), a: A, b: B, c: C): Triple(A, B, C);
export fn isTransparentLayout(comptime Wrapper: type, comptime Inner: type): bool;
export fn readMaybeUninitField(comptime Container: type, comptime field_name: &[]u8, mu: &MaybeUninit(Container)): FieldType(Container, field_name);
export fn writeMaybeUninitIndex(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem), index: usize, val: Elem): &mut Elem;
export fn readMaybeUninitIndex(comptime Elem: type, comptime N: usize, mu: &MaybeUninit([N]Elem), index: usize): Elem;
export fn replaceCellField(comptime Container: type, comptime field_name: &[]u8, cell: &mut Cell(Container), new_val: FieldType(Container, field_name)): FieldType(Container, field_name);
export fn getCellField(comptime Container: type, comptime field_name: &[]u8, cell: &Cell(Container)): FieldType(Container, field_name);
export fn writeUnsafeCellField(comptime Container: type, comptime field_name: &[]u8, cell: &mut UnsafeCell(Container), val: FieldType(Container, field_name));
export fn readUnsafeCellField(comptime Container: type, comptime field_name: &[]u8, cell: &UnsafeCell(Container)): FieldType(Container, field_name);
export fn fillMaybeUninitArray(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem), val: Elem): [N]Elem;
export fn fillCellArray(comptime Elem: type, comptime N: usize, cell: &mut Cell([N]Elem), val: Elem);
export fn moveCellArray(comptime Elem: type, comptime N: usize, cell: Cell([N]Elem)): [N]Cell(Elem);
export fn moveManuallyDropArray(comptime Elem: type, comptime N: usize, md: ManuallyDrop([N]Elem)): [N]ManuallyDrop(Elem);
export fn fieldByteRange(comptime Container: type, comptime field_name: &[]u8): [2]usize;
export fn isZeroSized(comptime Container: type): bool;
export fn structFieldCount(comptime Container: type): usize;
export fn borrowUnderlying(comptime T: type, d: &mut BorrowDestructurer(T)): &mut T;
export fn moveUnderlying(comptime T: type, d: &mut MoveDestructurer(T)): &mut T;
export fn swapCellFields(comptime Container: type, comptime field_a: &[]u8, comptime field_b: &[]u8, cell: &mut Cell(Container));
export fn zeroInitMaybeUninit(comptime Container: type): MaybeUninit(Container);
export fn projectInitFieldConst(comptime Container: type, comptime field_name: &[]u8, val: Container): FieldType(Container, field_name);
export fn projectInitCellField(comptime Container: type, comptime field_name: &[]u8, val: Container): FieldType(Container, field_name);

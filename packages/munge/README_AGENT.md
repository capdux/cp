# munge@0.4.7 (Agent Quickref)

> Safe field destructuring and restructuring for MaybeUninit, Cell, UnsafeCell, ManuallyDrop, tuples, and arrays (migrated from crates.io/munge) | License: MIT
> Import: `import { ... } from "munge";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DestructuringMode`

## Functions
- `export fn Cell(comptime T: type): type;`
- `export fn UnsafeCell(comptime T: type): type;`
- `export fn ManuallyDrop(comptime T: type): type;`
- `export fn BorrowDestructurer(comptime T: type): type;`
- `export fn MoveDestructurer(comptime T: type): type;`
- `export fn FieldType(comptime Container: type, comptime field_name: &[]u8): type;`
- `export fn fieldOffset(comptime Container: type, comptime field_name: &[]u8): usize;`
- `export fn projectPtrMut(comptime Container: type, comptime field_name: &[]u8, base: &mut Container): &mut FieldType(Container, field_name);`
- `export fn projectPtrConst(comptime Container: type, comptime field_name: &[]u8, base: &Container): &FieldType(Container, field_name);`
- `export fn projectMaybeUninitMut(comptime Container: type, comptime field_name: &[]u8, mu: &mut MaybeUninit(Container)): &mut MaybeUninit(FieldType(Container, field_name));`
- `export fn projectMaybeUninitConst(comptime Container: type, comptime field_name: &[]u8, mu: &MaybeUninit(Container)): &MaybeUninit(FieldType(Container, field_name));`
- `export fn moveMaybeUninitField(comptime Container: type, comptime field_name: &[]u8, mu: &MaybeUninit(Container)): MaybeUninit(FieldType(Container, field_name));`
- `export fn writeMaybeUninitField(comptime Container: type, comptime field_name: &[]u8, mu: &mut MaybeUninit(Container), val: FieldType(Container, field_name)): &mut FieldType(Container, field_name);`
- `export fn projectMaybeUninitIndexMut(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem), index: usize): &mut MaybeUninit(Elem);`
- `export fn projectMaybeUninitIndexConst(comptime Elem: type, comptime N: usize, mu: &MaybeUninit([N]Elem), index: usize): &MaybeUninit(Elem);`
- `export fn destructureMaybeUninitArrayMut(comptime Elem: type, comptime N: usize, mu: &mut MaybeUninit([N]Elem)): [N]&mut MaybeUninit(Elem);`
- `export fn projectCellMut(comptime Container: type, comptime field_name: &[]u8, cell: &mut Cell(Container)): &mut Cell(FieldType(Container, field_name));`
- `export fn projectCellConst(comptime Container: type, comptime field_name: &[]u8, cell: &Cell(Container)): &Cell(FieldType(Container, field_name));`
- `export fn moveCellField(comptime Container: type, comptime field_name: &[]u8, cell: &Cell(Container)): Cell(FieldType(Container, field_name));`
- `export fn projectCellIndexMut(comptime Elem: type, comptime N: usize, cell: &mut Cell([N]Elem), index: usize): &mut Cell(Elem);`
- `export fn destructureCellArrayMut(comptime Elem: type, comptime N: usize, cell: &mut Cell([N]Elem)): [N]&mut Cell(Elem);`
- `export fn projectUnsafeCellMut(comptime Container: type, comptime field_name: &[]u8, cell: &mut UnsafeCell(Container)): &mut UnsafeCell(FieldType(Container, field_name));`
- `export fn projectUnsafeCellConst(comptime Container: type, comptime field_name: &[]u8, cell: &UnsafeCell(Container)): &UnsafeCell(FieldType(Container, field_name));`
- `export fn moveUnsafeCellField(comptime Container: type, comptime field_name: &[]u8, cell: &UnsafeCell(Container)): UnsafeCell(FieldType(Container, field_name));`
- *(+31 more in `src/index.d.cp`)*

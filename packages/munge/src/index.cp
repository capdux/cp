// Source: crates.io/munge@0.4.7 (https://github.com/djkoloski/munge, MIT) | Upstream LOC: 755 -> CP LOC: 723 (95.8%)
// Safe field destructuring and restructuring for `MaybeUninit`, `Cell`, `UnsafeCell`, `ManuallyDrop`, and raw pointers.

const std = @import("std");
import * as mu_pkg from "../../maybe-uninit/src/index.cp";

pub const MaybeUninit = mu_pkg.MaybeUninit;

/// Destructuring mode tag: `Borrow` leaves the source container intact; `Move` consumes/moves fields out.
pub enum DestructuringMode {
    Borrow,
    Move,
}

/// Marker type for borrow destructuring (mirrors `munge::Borrow`).
pub struct Borrow {
    pub static fn mode(): DestructuringMode {
        return DestructuringMode.Borrow;
    }
}

/// Marker type for move destructuring (mirrors `munge::Move`).
pub struct Move {
    pub static fn mode(): DestructuringMode {
        return DestructuringMode.Move;
    }
}

/// Interior-mutable copyable container mirroring `core::cell::Cell<T>`.
pub fn Cell(comptime T: type): type {
    return struct {
        pub value: T,

        pub static fn init(val: T): @This() {
            return @This(){ .value = val };
        }

        pub fn get(): T {
            return _.value;
        }

        pub fn set(*_, val: T) {
            _.value = val;
        }

        pub fn replace(*_, val: T): T {
            const old = _.value;
            _.value = val;
            return old;
        }

        pub fn intoInner(): T {
            return _.value;
        }

        pub fn asPtr(*_): *T {
            return &_.value;
        }

        pub fn asConstPtr(): *const T {
            return &_.value;
        }

        pub fn swap(*_, other: *@This()) {
            const tmp = _.value;
            _.value = other.value;
            other.value = tmp;
        }
    };
}

/// Low-level interior-mutability wrapper mirroring `core::cell::UnsafeCell<T>`.
pub fn UnsafeCell(comptime T: type): type {
    return struct {
        pub value: T,

        pub static fn init(val: T): @This() {
            return @This(){ .value = val };
        }

        pub fn get(*_): *T {
            return &_.value;
        }

        pub fn getConst(): *const T {
            return &_.value;
        }

        pub fn intoInner(): T {
            return _.value;
        }
    };
}

/// Wrapper inhibiting automatic destruction mirroring `core::mem::ManuallyDrop<T>`.
pub fn ManuallyDrop(comptime T: type): type {
    return struct {
        pub value: T,
        pub dropped: bool,

        pub static fn init(val: T): @This() {
            return @This(){ .value = val, .dropped = false };
        }

        pub fn intoInner(): T {
            return _.value;
        }

        pub fn asPtr(*_): *T {
            return &_.value;
        }

        pub fn asConstPtr(): *const T {
            return &_.value;
        }

        pub fn markDropped(*_) {
            _.dropped = true;
        }

        pub fn isDropped(): bool {
            return _.dropped;
        }
    };
}

/// Borrow destructurer wrapper mirroring `munge::internal::Borrow<T>`.
pub fn BorrowDestructurer(comptime T: type): type {
    return struct {
        pub inner_ptr: *T,

        pub static fn init(ptr_val: *T): @This() {
            return @This(){ .inner_ptr = ptr_val };
        }

        pub fn mode(): DestructuringMode {
            return DestructuringMode.Borrow;
        }

        pub fn inner(): *const T {
            return _.inner_ptr;
        }

        pub fn innerMut(): *T {
            return _.inner_ptr;
        }
    };
}

/// Move destructurer wrapper mirroring `munge::internal::Move<T>`.
pub fn MoveDestructurer(comptime T: type): type {
    return struct {
        pub inner_val: ManuallyDrop(T),

        pub static fn init(val: T): @This() {
            return @This(){ .inner_val = ManuallyDrop(T).init(val) };
        }

        pub fn mode(): DestructuringMode {
            return DestructuringMode.Move;
        }

        pub fn inner(): *const T {
            return &_.inner_val.value;
        }

        pub fn innerMut(*_): *T {
            return &_.inner_val.value;
        }
    };
}

// ============================================================================
// Comptime Field Type & Offset Introspection Helpers
// ============================================================================

/// Resolve the type of struct field `field_name` inside `Container`.
pub fn FieldType(comptime Container: type, comptime field_name: []const u8): type {
    return @FieldType(Container, field_name);
}

/// Compute the byte offset of `field_name` inside `Container`.
pub fn fieldOffset(comptime Container: type, comptime field_name: []const u8): usize {
    return @offsetOf(Container, field_name);
}

/// Compute a mutable subfield pointer from a base mutable pointer `*Container`.
pub fn projectPtrMut(
    comptime Container: type,
    comptime field_name: []const u8,
    base: *Container,
): *FieldType(Container, field_name) {
    return &@field(base.*, field_name);
}

/// Compute a const subfield pointer from a base const pointer `*const Container`.
pub fn projectPtrConst(
    comptime Container: type,
    comptime field_name: []const u8,
    base: *const Container,
): *const FieldType(Container, field_name) {
    return &@field(base.*, field_name);
}

// ============================================================================
// MaybeUninit<T> Destructuring & Restructuring (`impls.rs` parity)
// ============================================================================

/// Project a mutable pointer to a `MaybeUninit<Field>` inside a `*MaybeUninit<Container>`.
/// Mirrors `munge!(let Container { field } = &mut mu)` for `&mut MaybeUninit<T>`.
pub fn projectMaybeUninitMut(
    comptime Container: type,
    comptime field_name: []const u8,
    mu: *MaybeUninit(Container),
): *MaybeUninit(FieldType(Container, field_name)) {
    const F = FieldType(Container, field_name);
    const base_bytes: [*]u8 = unsafe { @ptrCast(mu.asMutPtr()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Project a const pointer to a `MaybeUninit<Field>` inside a `*const MaybeUninit<Container>`.
/// Mirrors `munge!(let Container { field } = &mu)` for `&MaybeUninit<T>`.
pub fn projectMaybeUninitConst(
    comptime Container: type,
    comptime field_name: []const u8,
    mu: *const MaybeUninit(Container),
): *const MaybeUninit(FieldType(Container, field_name)) {
    const F = FieldType(Container, field_name);
    const base_bytes: [*]const u8 = unsafe { @ptrCast(mu.asPtr()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Move-destructure a single field out of a `MaybeUninit<Container>` by value.
/// Mirrors `Restructure<U> for MaybeUninit<T>`.
pub fn moveMaybeUninitField(
    comptime Container: type,
    comptime field_name: []const u8,
    mu: *const MaybeUninit(Container),
): MaybeUninit(FieldType(Container, field_name)) {
    const field_ptr = projectMaybeUninitConst(Container, field_name, mu);
    return field_ptr.*;
}

/// Write a field directly into an uninitialized `MaybeUninit<Container>` and return a mutable pointer to it.
pub fn writeMaybeUninitField(
    comptime Container: type,
    comptime field_name: []const u8,
    mu: *MaybeUninit(Container),
    val: FieldType(Container, field_name),
): *FieldType(Container, field_name) {
    const field_mu = projectMaybeUninitMut(Container, field_name, mu);
    return field_mu.write(val);
}

/// Project a mutable element pointer `*MaybeUninit<Elem>` from a `*MaybeUninit([N]Elem)`.
/// Mirrors `munge!(let [a, b] = &mut mu)` for fixed-size arrays.
pub fn projectMaybeUninitIndexMut(
    comptime Elem: type,
    comptime N: usize,
    mu: *MaybeUninit([N]Elem),
    index: usize,
): *MaybeUninit(Elem) {
    const base_bytes: [*]u8 = unsafe { @ptrCast(mu.asMutPtr()) };
    const off = index * @sizeOf(Elem);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Project a const element pointer `*const MaybeUninit<Elem>` from a `*const MaybeUninit([N]Elem)`.
pub fn projectMaybeUninitIndexConst(
    comptime Elem: type,
    comptime N: usize,
    mu: *const MaybeUninit([N]Elem),
    index: usize,
): *const MaybeUninit(Elem) {
    const base_bytes: [*]const u8 = unsafe { @ptrCast(mu.asPtr()) };
    const off = index * @sizeOf(Elem);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Transpose a `*MaybeUninit([N]Elem)` into an array of `[N]*MaybeUninit(Elem)` pointers.
pub fn destructureMaybeUninitArrayMut(
    comptime Elem: type,
    comptime N: usize,
    mu: *MaybeUninit([N]Elem),
): [N]*MaybeUninit(Elem) {
    let out: [N]*MaybeUninit(Elem) = undefined;
    let i: usize = 0;
    while (i < N) {
        out[i] = projectMaybeUninitIndexMut(Elem, N, mu, i);
        i += 1;
    }
    return out;
}

// ============================================================================
// Cell<T> Destructuring & Restructuring (`impls.rs` parity)
// ============================================================================

/// Project a mutable `*Cell<Field>` from a `*Cell<Container>`.
pub fn projectCellMut(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *Cell(Container),
): *Cell(FieldType(Container, field_name)) {
    const base_bytes: [*]u8 = unsafe { @ptrCast(cell.asPtr()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Project a const `*const Cell<Field>` from a `*const Cell<Container>`.
pub fn projectCellConst(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const Cell(Container),
): *const Cell(FieldType(Container, field_name)) {
    const base_bytes: [*]const u8 = unsafe { @ptrCast(cell.asConstPtr()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Move-destructure a single field out of a `Cell<Container>` into a `Cell<Field>`.
pub fn moveCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const Cell(Container),
): Cell(FieldType(Container, field_name)) {
    return Cell(FieldType(Container, field_name)).init(@field(cell.value, field_name));
}

/// Project an element `*Cell<Elem>` from a `*Cell([N]Elem)`.
pub fn projectCellIndexMut(
    comptime Elem: type,
    comptime N: usize,
    cell: *Cell([N]Elem),
    index: usize,
): *Cell(Elem) {
    const base_bytes: [*]u8 = unsafe { @ptrCast(cell.asPtr()) };
    const off = index * @sizeOf(Elem);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Transpose a `*Cell([N]Elem)` into `[N]*Cell(Elem)` disjoint element pointers.
pub fn destructureCellArrayMut(
    comptime Elem: type,
    comptime N: usize,
    cell: *Cell([N]Elem),
): [N]*Cell(Elem) {
    let out: [N]*Cell(Elem) = undefined;
    let i: usize = 0;
    while (i < N) {
        out[i] = projectCellIndexMut(Elem, N, cell, i);
        i += 1;
    }
    return out;
}

// ============================================================================
// UnsafeCell<T> Destructuring & Restructuring (`impls.rs` parity)
// ============================================================================

/// Project a mutable `*UnsafeCell<Field>` from a `*UnsafeCell<Container>`.
pub fn projectUnsafeCellMut(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *UnsafeCell(Container),
): *UnsafeCell(FieldType(Container, field_name)) {
    const base_bytes: [*]u8 = unsafe { @ptrCast(cell.get()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Project a const `*const UnsafeCell<Field>` from a `*const UnsafeCell<Container>`.
pub fn projectUnsafeCellConst(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const UnsafeCell(Container),
): *const UnsafeCell(FieldType(Container, field_name)) {
    const base_bytes: [*]const u8 = unsafe { @ptrCast(cell.getConst()) };
    const off = @offsetOf(Container, field_name);
    return unsafe { @ptrCast(@alignCast(base_bytes + off)) };
}

/// Move-destructure a single field out of an `UnsafeCell<Container>`.
pub fn moveUnsafeCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const UnsafeCell(Container),
): UnsafeCell(FieldType(Container, field_name)) {
    return UnsafeCell(FieldType(Container, field_name)).init(@field(cell.value, field_name));
}

// ============================================================================
// ManuallyDrop<T> Destructuring & Restructuring (`impls.rs` parity)
// ============================================================================

/// Project a mutable `*Field` inside a `*ManuallyDrop<Container>`.
pub fn projectManuallyDropMut(
    comptime Container: type,
    comptime field_name: []const u8,
    md: *ManuallyDrop(Container),
): *FieldType(Container, field_name) {
    return &@field(md.value, field_name);
}

/// Project a const `*const Field` inside a `*const ManuallyDrop<Container>`.
pub fn projectManuallyDropConst(
    comptime Container: type,
    comptime field_name: []const u8,
    md: *const ManuallyDrop(Container),
): *const FieldType(Container, field_name) {
    return &@field(md.value, field_name);
}

/// Move-destructure a single field out of a `ManuallyDrop<Container>` into a `ManuallyDrop<Field>`.
pub fn moveManuallyDropField(
    comptime Container: type,
    comptime field_name: []const u8,
    md: *const ManuallyDrop(Container),
): ManuallyDrop(FieldType(Container, field_name)) {
    return ManuallyDrop(FieldType(Container, field_name)).init(@field(md.value, field_name));
}

// ============================================================================
// Slice & Pair Projection Utilities
// ============================================================================

/// Split a mutable slice of `MaybeUninit<T>` at `mid` into two disjoint subslices.
pub fn splitMaybeUninitSliceMut(
    comptime T: type,
    slice: []MaybeUninit(T),
    mid: usize,
): [2][]MaybeUninit(T) {
    const clamped = if (mid > slice.len) slice.len else mid;
    return .{ slice[0..clamped], slice[clamped..] };
}

/// Split a mutable slice of `Cell<T>` at `mid` into two disjoint subslices.
pub fn splitCellSliceMut(
    comptime T: type,
    slice: []Cell(T),
    mid: usize,
): [2][]Cell(T) {
    const clamped = if (mid > slice.len) slice.len else mid;
    return .{ slice[0..clamped], slice[clamped..] };
}

/// Check at comptime whether two distinct fields of `Container` occupy non-overlapping byte ranges.
pub fn fieldsAreDisjoint(
    comptime Container: type,
    comptime field_a: []const u8,
    comptime field_b: []const u8,
): bool {
    const off_a = @offsetOf(Container, field_a);
    const end_a = off_a + @sizeOf(FieldType(Container, field_a));
    const off_b = @offsetOf(Container, field_b);
    const end_b = off_b + @sizeOf(FieldType(Container, field_b));
    return end_a <= off_b or end_b <= off_a;
}

/// Generic tuple-pair container for convenient destructuring tests and 2-field projections.
pub fn Pair(comptime A: type, comptime B: type): type {
    return struct {
        pub first: A,
        pub second: B,

        pub static fn init(a: A, b: B): @This() {
            return @This(){ .first = a, .second = b };
        }
    };
}

/// Initialize both fields of a `MaybeUninit(Pair(A, B))` via disjoint field projections and assume initialized.
pub fn initMaybeUninitPair(
    comptime A: type,
    comptime B: type,
    mu: *MaybeUninit(Pair(A, B)),
    a: A,
    b: B,
): Pair(A, B) {
    * = projectMaybeUninitMut(Pair(A, B), "first", mu).write(a);
    * = projectMaybeUninitMut(Pair(A, B), "second", mu).write(b);
    return mu.assumeInit();
}

/// Generic 3-element tuple container for 3-field projections.
pub fn Triple(comptime A: type, comptime B: type, comptime C: type): type {
    return struct {
        pub first: A,
        pub second: B,
        pub third: C,

        pub static fn init(a: A, b: B, c: C): @This() {
            return @This(){ .first = a, .second = b, .third = c };
        }
    };
}

/// Initialize all three fields of a `MaybeUninit(Triple(A, B, C))` via disjoint field projections.
pub fn initMaybeUninitTriple(
    comptime A: type,
    comptime B: type,
    comptime C: type,
    mu: *MaybeUninit(Triple(A, B, C)),
    a: A,
    b: B,
    c: C,
): Triple(A, B, C) {
    * = projectMaybeUninitMut(Triple(A, B, C), "first", mu).write(a);
    * = projectMaybeUninitMut(Triple(A, B, C), "second", mu).write(b);
    * = projectMaybeUninitMut(Triple(A, B, C), "third", mu).write(c);
    return mu.assumeInit();
}

/// Verify that `Wrapper` has identical size and alignment to `Inner` (transparent layout guarantee).
pub fn isTransparentLayout(comptime Wrapper: type, comptime Inner: type): bool {
    return @sizeOf(Wrapper) == @sizeOf(Inner) and @alignOf(Wrapper) == @alignOf(Inner);
}

/// Copy bytes of an initialized `MaybeUninit<Container>` field into an output `Field` value.
pub fn readMaybeUninitField(
    comptime Container: type,
    comptime field_name: []const u8,
    mu: *const MaybeUninit(Container),
): FieldType(Container, field_name) {
    const fptr = projectMaybeUninitConst(Container, field_name, mu);
    return fptr.assumeInitRead();
}

/// Write an array element directly into a `*MaybeUninit([N]Elem)` at `index`.
pub fn writeMaybeUninitIndex(
    comptime Elem: type,
    comptime N: usize,
    mu: *MaybeUninit([N]Elem),
    index: usize,
    val: Elem,
): *Elem {
    const elem_mu = projectMaybeUninitIndexMut(Elem, N, mu, index);
    return elem_mu.write(val);
}

/// Read an array element from an initialized `*const MaybeUninit([N]Elem)` at `index`.
pub fn readMaybeUninitIndex(
    comptime Elem: type,
    comptime N: usize,
    mu: *const MaybeUninit([N]Elem),
    index: usize,
): Elem {
    const elem_mu = projectMaybeUninitIndexConst(Elem, N, mu, index);
    return elem_mu.assumeInitRead();
}

/// Update a field of a `Cell<Container>` in-place via field projection, returning the previous value.
pub fn replaceCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *Cell(Container),
    new_val: FieldType(Container, field_name),
): FieldType(Container, field_name) {
    const fcell = projectCellMut(Container, field_name, cell);
    return fcell.replace(new_val);
}

/// Read a field of a `Cell<Container>` via const field projection.
pub fn getCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const Cell(Container),
): FieldType(Container, field_name) {
    const fcell = projectCellConst(Container, field_name, cell);
    return fcell.get();
}

/// Update a field of an `UnsafeCell<Container>` via projection.
pub fn writeUnsafeCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *UnsafeCell(Container),
    val: FieldType(Container, field_name),
) {
    const fcell = projectUnsafeCellMut(Container, field_name, cell);
    fcell.get().* = val;
}

/// Read a field of an `UnsafeCell<Container>` via const projection.
pub fn readUnsafeCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    cell: *const UnsafeCell(Container),
): FieldType(Container, field_name) {
    const fcell = projectUnsafeCellConst(Container, field_name, cell);
    return fcell.getConst().*;
}

/// Check that every element of a `MaybeUninit([N]Elem)` array can be initialized via `destructureMaybeUninitArrayMut`.
pub fn fillMaybeUninitArray(
    comptime Elem: type,
    comptime N: usize,
    mu: *MaybeUninit([N]Elem),
    val: Elem,
): [N]Elem {
    const ptrs = destructureMaybeUninitArrayMut(Elem, N, mu);
    let i: usize = 0;
    while (i < N) {
        * = ptrs[i].write(val);
        i += 1;
    }
    return mu.assumeInit();
}

/// Check that every element of a `Cell([N]Elem)` array can be updated via `destructureCellArrayMut`.
pub fn fillCellArray(
    comptime Elem: type,
    comptime N: usize,
    cell: *Cell([N]Elem),
    val: Elem,
) {
    const ptrs = destructureCellArrayMut(Elem, N, cell);
    let i: usize = 0;
    while (i < N) {
        ptrs[i].set(val);
        i += 1;
    }
}

/// Move-destructure an entire `Cell([N]Elem)` into `[N]Cell(Elem)`.
pub fn moveCellArray(
    comptime Elem: type,
    comptime N: usize,
    cell: Cell([N]Elem),
): [N]Cell(Elem) {
    const arr = cell.intoInner();
    let out: [N]Cell(Elem) = undefined;
    let i: usize = 0;
    while (i < N) {
        out[i] = Cell(Elem).init(arr[i]);
        i += 1;
    }
    return out;
}

/// Move-destructure an entire `ManuallyDrop([N]Elem)` into `[N]ManuallyDrop(Elem)`.
pub fn moveManuallyDropArray(
    comptime Elem: type,
    comptime N: usize,
    md: ManuallyDrop([N]Elem),
): [N]ManuallyDrop(Elem) {
    const arr = md.intoInner();
    let out: [N]ManuallyDrop(Elem) = undefined;
    let i: usize = 0;
    while (i < N) {
        out[i] = ManuallyDrop(Elem).init(arr[i]);
        i += 1;
    }
    return out;
}

/// Compute the byte span `(offset, size)` of a field inside `Container`.
pub fn fieldByteRange(comptime Container: type, comptime field_name: []const u8): [2]usize {
    return .{
        @offsetOf(Container, field_name),
        @sizeOf(FieldType(Container, field_name)),
    };
}

/// Return true if `Container` has zero-size (ZST).
pub fn isZeroSized(comptime Container: type): bool {
    return @sizeOf(Container) == 0;
}

/// Return the number of fields in struct type `Container`.
pub fn structFieldCount(comptime Container: type): usize {
    return @typeInfo(Container).@"struct".field_names.len;
}

/// Destructure a `BorrowDestructurer` into its underlying mutable pointer.
pub fn borrowUnderlying(comptime T: type, d: *BorrowDestructurer(T)): *T {
    return d.innerMut();
}

/// Destructure a `MoveDestructurer` into its underlying mutable pointer.
pub fn moveUnderlying(comptime T: type, d: *MoveDestructurer(T)): *T {
    return d.innerMut();
}

/// Swap two projected fields of the same type inside a `Cell<Container>`.
pub fn swapCellFields(
    comptime Container: type,
    comptime field_a: []const u8,
    comptime field_b: []const u8,
    cell: *Cell(Container),
) {
    const va = getCellField(Container, field_a, cell);
    const vb = getCellField(Container, field_b, cell);
    projectCellMut(Container, field_a, cell).set(vb);
    projectCellMut(Container, field_b, cell).set(va);
}

/// Initialize a `MaybeUninit<Container>` by zeroing all bytes first, then returning a mutable pointer.
pub fn zeroInitMaybeUninit(comptime Container: type): MaybeUninit(Container) {
    return MaybeUninit(Container).zeroed();
}

/// Wrap an already-initialized value in `MaybeUninit<Container>` and project a const field.
pub fn projectInitFieldConst(
    comptime Container: type,
    comptime field_name: []const u8,
    val: Container,
): FieldType(Container, field_name) {
    const mu = MaybeUninit(Container).init(val);
    return readMaybeUninitField(Container, field_name, &mu);
}

/// Wrap an already-initialized value in `Cell<Container>` and read a field through `Cell` projection.
pub fn projectInitCellField(
    comptime Container: type,
    comptime field_name: []const u8,
    val: Container,
): FieldType(Container, field_name) {
    const cell = Cell(Container).init(val);
    return getCellField(Container, field_name, &cell);
}

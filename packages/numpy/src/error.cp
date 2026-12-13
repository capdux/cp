// packages/numpy/src/error.cp — NumPy Error Types (BorrowError, NotContiguousError, FromVecError, ShapeError)

const std = @import("std");

pub enum NumpyErrorKind: u8 {
    None = 0,
    NotContiguous = 1,
    FromVecLengthMismatch = 2,
    BorrowAlreadyBorrowed = 3,
    BorrowAlreadyBorrowedMut = 4,
    BorrowNotWriteable = 5,
    BorrowTableFull = 6,
    ShapeMismatch = 7,
    DimensionMismatch = 8,
    BroadcastFailed = 9,
    IndexOutOfBounds = 10,
    InvalidAxis = 11,
    DTypeMismatch = 12,
    InvalidCast = 13,
    InvalidEinsumSubscripts = 14,
    SingularMatrix = 15,
    OutOfMemory = 16,
    InvalidValue = 17,
}

pub enum BorrowErrorKind: u8 {
    AlreadyBorrowed = 0,
    AlreadyBorrowedMut = 1,
    NotWriteable = 2,
    TableFull = 3,
}

pub struct BorrowError {
    pub kind: BorrowErrorKind;
    pub address: usize;

    pub static fn alreadyBorrowed(addr: usize): BorrowError {
        return BorrowError { kind: BorrowErrorKind.AlreadyBorrowed, address: addr };
    }

    pub static fn alreadyBorrowedMut(addr: usize): BorrowError {
        return BorrowError { kind: BorrowErrorKind.AlreadyBorrowedMut, address: addr };
    }

    pub static fn notWriteable(addr: usize): BorrowError {
        return BorrowError { kind: BorrowErrorKind.NotWriteable, address: addr };
    }

    pub static fn tableFull(addr: usize): BorrowError {
        return BorrowError { kind: BorrowErrorKind.TableFull, address: addr };
    }

    pub fn message(): []const u8 {
        switch (_.kind) {
            BorrowErrorKind.AlreadyBorrowed => return "array is already borrowed immutably",
            BorrowErrorKind.AlreadyBorrowedMut => return "array is already borrowed mutably",
            BorrowErrorKind.NotWriteable => return "array is not writeable (WRITEABLE flag unset)",
            BorrowErrorKind.TableFull => return "borrow registry capacity exceeded",
        }
    }
}

pub struct NotContiguousError {
    pub ndim: usize;
    pub required_order: u8;

    pub static fn init(ndim: usize, order_char: u8): NotContiguousError {
        return NotContiguousError { ndim: ndim, required_order: order_char };
    }

    pub fn message(): []const u8 {
        if (_.required_order == 'F') {
            return "array is not Fortran-contiguous";
        }
        return "array is not C-contiguous";
    }
}

pub struct FromVecError {
    pub expected_len: usize;
    pub actual_len: usize;

    pub static fn init(expected_len: usize, actual_len: usize): FromVecError {
        return FromVecError { expected_len: expected_len, actual_len: actual_len };
    }

    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "FromVecError: expected {d} elements, got {d}", .{ _.expected_len, _.actual_len }) catch "FromVecError";
    }
}

pub struct ShapeError {
    pub expected_size: usize;
    pub actual_size: usize;
    pub axis: isize;

    pub static fn sizeMismatch(expected: usize, actual: usize): ShapeError {
        return ShapeError { expected_size: expected, actual_size: actual, axis: -1 };
    }

    pub static fn invalidAxis(axis: isize, ndim: usize): ShapeError {
        return ShapeError { expected_size: ndim, actual_size: 0, axis: axis };
    }

    pub fn format(buf: []u8): []const u8 {
        if (_.axis >= 0) {
            return std.fmt.bufPrint(buf, "ShapeError: axis {d} out of bounds for ndim {d}", .{ _.axis, _.expected_size }) catch "ShapeError";
        }
        return std.fmt.bufPrint(buf, "ShapeError: cannot reshape size {d} into size {d}", .{ _.actual_size, _.expected_size }) catch "ShapeError";
    }
}

pub struct NumpyError {
    pub kind: NumpyErrorKind;
    pub detail: []const u8;
    pub code: i32;

    pub static fn ok(): NumpyError {
        return NumpyError { kind: NumpyErrorKind.None, detail: "", code: 0 };
    }

    pub static fn init(kind: NumpyErrorKind, detail: []const u8): NumpyError {
        return NumpyError { kind: kind, detail: detail, code: @intFromEnum(kind) };
    }

    pub static fn fromBorrow(err: BorrowError): NumpyError {
        switch (err.kind) {
            BorrowErrorKind.AlreadyBorrowed => return NumpyError.init(NumpyErrorKind.BorrowAlreadyBorrowed, err.message()),
            BorrowErrorKind.AlreadyBorrowedMut => return NumpyError.init(NumpyErrorKind.BorrowAlreadyBorrowedMut, err.message()),
            BorrowErrorKind.NotWriteable => return NumpyError.init(NumpyErrorKind.BorrowNotWriteable, err.message()),
            BorrowErrorKind.TableFull => return NumpyError.init(NumpyErrorKind.BorrowTableFull, err.message()),
        }
    }

    pub fn isOk(): bool {
        return _.kind == NumpyErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != NumpyErrorKind.None;
    }
}

pub const NumpyErr = error{
    NotContiguous,
    ShapeMismatch,
    DimensionMismatch,
    BroadcastFailed,
    IndexOutOfBounds,
    InvalidAxis,
    DTypeMismatch,
    InvalidCast,
    BorrowConflict,
    NotWriteable,
    InvalidEinsumSubscripts,
    SingularMatrix,
    InvalidValue,
    OutOfMemory,
};

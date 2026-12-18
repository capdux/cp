// packages/cxx/src/exception.cp — C++ std::exception wrapper, FFI Result bridge, and unwind guard
// Ported 1:1 from crates.io/cxx@1.0.206 (src/exception.rs, src/result.rs, src/unwind.rs, src/symbols/exception.rs)

import { CpVec } from "cap:collections";

/// Wire-level `(ptr, len)` pair returned across the C++ exception FFI boundary (mirrors `cxx::private::PtrLen`).
pub struct PtrLen {
    pub ptr_offset: usize;
    pub len: usize;

    pub static fn empty(): PtrLen {
        return PtrLen { ptr_offset: 0, len: 0 };
    }

    pub static fn create(offset: usize, len: usize): PtrLen {
        return PtrLen { ptr_offset: offset, len: len };
    }

    pub fn isNull(): bool {
        return _.ptr_offset == 0 && _.len == 0;
    }
}

/// Exception thrown from an `extern "C++"` function (mirrors `cxx::Exception`).
pub struct CxxException {
    pub what_buf: CpVec<u8>;
    pub code: i32;

    /// Creates a new `CxxException` copying the message bytes.
    pub static fn new(msg: string): CxxException {
        let buf = CpVec<u8>.withCapacity(msg.len);
        let i: usize = 0;
        while (i < msg.len) {
            buf.push(msg[i]);
            i += 1;
        }
        return CxxException {
            what_buf: buf,
            code: -1,
        };
    }

    /// Creates a `CxxException` with an explicit C++ error code.
    pub static fn withCode(code: i32, msg: string): CxxException {
        let ex = CxxException.new(msg);
        ex.code = code;
        return ex;
    }

    /// Creates an empty exception (`""`).
    pub static fn empty(): CxxException {
        return CxxException {
            what_buf: CpVec<u8>.new(),
            code: 0,
        };
    }

    pub fn deinit(*_) {
        _.what_buf.deinit();
    }

    /// Returns the `std::exception::what()` message string.
    pub fn what(): string {
        return _.what_buf.asSlice();
    }

    /// Returns the length in bytes of the exception message.
    pub fn len(): usize {
        return _.what_buf.len;
    }

    /// Returns true if the exception message is empty.
    pub fn isEmpty(): bool {
        return _.what_buf.len == 0;
    }

    /// Clones this exception into an independent owned copy.
    pub fn clone(): CxxException {
        return CxxException.withCode(_.code, _.what());
    }

    /// Compares two exceptions by their `what()` message bytes.
    pub fn eq(other: CxxException): bool {
        const a = _.what();
        const b = other.what();
        if (a.len != b.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            if (a[i] != b[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// FFI result envelope carrying either a value `T` or a `CxxException` (mirrors `cxx::private::Result`).
pub struct CxxResult<T> {
    pub is_ok: bool;
    pub value: T?;
    pub err: CxxException;

    pub static fn ok(val: T): CxxResult<T> {
        return CxxResult<T> {
            is_ok: true,
            value: val,
            err: CxxException.empty(),
        };
    }

    pub static fn fromException(ex: CxxException): CxxResult<T> {
        return CxxResult<T> {
            is_ok: false,
            value: null,
            err: ex,
        };
    }

    pub static fn errMsg(msg: string): CxxResult<T> {
        return CxxResult<T> {
            is_ok: false,
            value: null,
            err: CxxException.new(msg),
        };
    }

    pub fn deinit(*_) {
        _.err.deinit();
    }

    pub fn isOk(): bool {
        return _.is_ok;
    }

    pub fn isErr(): bool {
        return !_.is_ok;
    }

    pub fn unwrapOr(fallback: T): T {
        if (_.is_ok) {
            if (v := _.value) {
                return v;
            }
        }
        return fallback;
    }

    pub fn errorMessage(): string {
        return _.err.what();
    }
}

/// Low-level FFI status descriptor matching `cxx::private::r#try` ABI bridge.
pub struct FfiExceptionSlot {
    pub has_exception: bool;
    pub message: string;
    pub symbol_name: string;

    pub static fn ok(): FfiExceptionSlot {
        return FfiExceptionSlot {
            has_exception: false,
            message: "",
            symbol_name: "",
        };
    }

    pub static fn caught(symbol_name: string, message: string): FfiExceptionSlot {
        return FfiExceptionSlot {
            has_exception: true,
            message: message,
            symbol_name: symbol_name,
        };
    }

    pub fn toException(): CxxException? {
        if (!_.has_exception) {
            return null;
        }
        return CxxException.new(_.message);
    }
}

/// Guard tracking whether an `extern "C"` FFI boundary completed cleanly without unwinding
/// (mirrors `cxx::private::prevent_unwind` in `src/unwind.rs`).
pub struct UnwindGuard {
    pub label: string;
    pub disarmed: bool;
    pub unwind_detected: bool;

    pub static fn arm(label: string): UnwindGuard {
        return UnwindGuard {
            label: label,
            disarmed: false,
            unwind_detected: false,
        };
    }

    /// Marks the FFI call as completed normally without unwinding.
    pub fn disarm(*_) {
        _.disarmed = true;
    }

    /// Checks whether the guard is still armed (meaning an unexpected unwind occurred).
    pub fn checkUnwind(*_): bool {
        if (!_.disarmed) {
            _.unwind_detected = true;
            return true;
        }
        return false;
    }

    pub fn isArmed(): bool {
        return !_.disarmed;
    }
}

/// Executes a fallible callback inside an `UnwindGuard` boundary.
pub fn preventUnwindI64(label: string, f: fn(): i64): i64 {
    let guard = UnwindGuard.arm(label);
    const res = f();
    guard.disarm();
    return res;
}

// nan::errors_trycatch — Nan::Error, TypeError, RangeError, ErrnoException & Nan::TryCatch
const std = @import("std");
import { NanValue } from "./value.cp";

/// JavaScript/V8 error class enum matching `Nan::Error` / `Nan::Throw*Error`.
pub enum NanErrorKind {
    generic_error,
    type_error,
    range_error,
    reference_error,
    syntax_error,
    uri_error,
    errno_error,
}

/// Structured exception payload matching `v8::Exception` + Node `ErrnoException`.
pub struct NanError {
    pub kind: NanErrorKind,
    pub message: []const u8,
    pub errno_code: i32,
    pub syscall: []const u8,
    pub path: []const u8,

    pub static fn generic(msg: []const u8): NanError {
        return NanError{ kind: .generic_error, message: msg, errno_code: 0, syscall: "", path: "" };
    }

    pub static fn typeError(msg: []const u8): NanError {
        return NanError{ kind: .type_error, message: msg, errno_code: 0, syscall: "", path: "" };
    }

    pub static fn rangeError(msg: []const u8): NanError {
        return NanError{ kind: .range_error, message: msg, errno_code: 0, syscall: "", path: "" };
    }

    pub static fn referenceError(msg: []const u8): NanError {
        return NanError{ kind: .reference_error, message: msg, errno_code: 0, syscall: "", path: "" };
    }

    pub static fn syntaxError(msg: []const u8): NanError {
        return NanError{ kind: .syntax_error, message: msg, errno_code: 0, syscall: "", path: "" };
    }

    pub static fn errnoException(code: i32, syscall: []const u8, msg: []const u8, path: []const u8): NanError {
        return NanError{
            kind: .errno_error,
            message: msg,
            errno_code: code,
            syscall: syscall,
            path: path,
        };
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .generic_error => "Error",
            .type_error => "TypeError",
            .range_error => "RangeError",
            .reference_error => "ReferenceError",
            .syntax_error => "SyntaxError",
            .uri_error => "URIError",
            .errno_error => "SystemError",
        };
    }

    pub fn toValue(): NanValue {
        return NanValue{
            kind: .error_val,
            bool_val: true,
            i32_val: _.errno_code,
            u32_val: 0,
            f64_val: 0.0,
            str_val: _.message,
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == .errno_error and _.syscall.len > 0) {
            if (_.path.len > 0) {
                return try std.fmt.allocPrint(allocator, "{s}: {s}, {s} '{s}' (errno={d})", .{ _.kindName(), _.message, _.syscall, _.path, _.errno_code });
            }
            return try std.fmt.allocPrint(allocator, "{s}: {s}, {s} (errno={d})", .{ _.kindName(), _.message, _.syscall, _.errno_code });
        }
        return try std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.kindName(), _.message });
    }
}

/// Source location metadata attached to a V8 exception (`v8::Message`).
pub struct NanMessage {
    pub message: []const u8,
    pub resource_name: []const u8,
    pub line_number: i32,
    pub start_column: i32,
    pub end_column: i32,

    pub static fn init(msg: []const u8, resource: []const u8, line: i32, col: i32): NanMessage {
        return NanMessage{
            message: msg,
            resource_name: resource,
            line_number: line,
            start_column: col,
            end_column: col + 1,
        };
    }
}

/// `Nan::TryCatch` exception capture scope with `HasCaught`, `Exception`, `ReThrow`, `Reset`, `SetVerbose`.
pub struct NanTryCatch {
    pub caught: bool,
    pub error_val: NanError,
    pub msg: NanMessage,
    pub verbose: bool,
    pub capture_message: bool,
    pub rethrown: bool,

    pub static fn init(): NanTryCatch {
        return NanTryCatch{
            caught: false,
            error_val: NanError.generic(""),
            msg: NanMessage.init("", "<anonymous>", 1, 0),
            verbose: false,
            capture_message: true,
            rethrown: false,
        };
    }

    pub fn hasCaught(): bool {
        return _.caught;
    }

    pub fn canContinue(): bool {
        return !_.caught or !_.rethrown;
    }

    pub fn exception(): NanValue {
        if (!_.caught) return NanValue.undefinedVal();
        return _.error_val.toValue();
    }

    pub fn message(): NanMessage? {
        if (!_.caught or !_.capture_message) return null;
        return _.msg;
    }

    pub fn throwError(*_, err: NanError) {
        _.caught = true;
        _.error_val = err;
        _.msg = NanMessage.init(err.message, "<native>", 1, 0);
        _.rethrown = false;
    }

    pub fn throwGeneric(*_, msg: []const u8) {
        _.throwError(NanError.generic(msg));
    }

    pub fn throwTypeError(*_, msg: []const u8) {
        _.throwError(NanError.typeError(msg));
    }

    pub fn throwRangeError(*_, msg: []const u8) {
        _.throwError(NanError.rangeError(msg));
    }

    pub fn throwReferenceError(*_, msg: []const u8) {
        _.throwError(NanError.referenceError(msg));
    }

    pub fn throwSyntaxError(*_, msg: []const u8) {
        _.throwError(NanError.syntaxError(msg));
    }

    pub fn reThrow(*_): NanValue {
        _.rethrown = true;
        return _.exception();
    }

    pub fn reset(*_) {
        _.caught = false;
        _.rethrown = false;
        _.error_val = NanError.generic("");
    }

    pub fn setVerbose(*_, v: bool) {
        _.verbose = v;
    }

    pub fn setCaptureMessage(*_, v: bool) {
        _.capture_message = v;
    }
}

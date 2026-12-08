// Source: crates.io/as-raw-xcb-connection@1.0.1 (https://github.com/psychon/as-raw-xcb-connection, MIT OR Apache-2.0) | Upstream LOC: 109 -> CP LOC: 93 (85.3%)
// Interoperability types for passing raw `xcb_connection_t` pointers across X11/XCB libraries.

const std = @import("std");

/// Opaque C XCB connection type (`xcb_connection_t`).
pub const xcb_connection_t = opaque {};

pub const XcbConnectionError = error{
    NullConnection,
};

/// Assertion wrapper guaranteeing a non-null `xcb_connection_t` pointer valid for the lifetime of the connection.
pub struct ValidConnection {
    pub raw_ptr: *xcb_connection_t,

    pub static fn init(raw_ptr: *xcb_connection_t): ValidConnection {
        return ValidConnection{ .raw_ptr = raw_ptr };
    }

    pub static fn fromNullable(opt_ptr: (*xcb_connection_t)?): !ValidConnection {
        if (p := opt_ptr) {
            return ValidConnection{ .raw_ptr = p };
        }
        return XcbConnectionError.NullConnection;
    }

    pub fn asRawXcbConnection(): *xcb_connection_t {
        return _.raw_ptr;
    }

    pub fn asOpaquePtr(): *anyopaque {
        return unsafe { @ptrCast(_.raw_ptr) };
    }

    pub fn address(): usize {
        return unsafe { @intFromPtr(_.raw_ptr) };
    }

    pub fn eql(other: ValidConnection): bool {
        return _.address() == other.address();
    }
}

/// Generic helper to extract `*xcb_connection_t` from any connection wrapper providing
/// `asRawXcbConnection()` or directly from a pointer-to-wrapper.
pub fn asRawXcbConnection(conn: anytype): *xcb_connection_t {
    const T = @TypeOf(conn);
    if (comptime T == *xcb_connection_t) {
        return conn;
    }
    const info = @typeInfo(T);
    if (comptime info == .pointer and info.pointer.size == .one) {
        if (comptime @hasDecl(info.pointer.child, "asRawXcbConnection")) {
            return conn.asRawXcbConnection();
        }
    }
    if (comptime @hasDecl(T, "asRawXcbConnection")) {
        return conn.asRawXcbConnection();
    }
    @compileError("type does not implement asRawXcbConnection");
}

/// Compile-time check whether type `T` supports `asRawXcbConnection`.
pub fn supportsAsRawXcbConnection(comptime T: type): bool {
    if (T == *xcb_connection_t) return true;
    const info = @typeInfo(T);
    if (info == .pointer and info.pointer.size == .one) {
        const child = info.pointer.child;
        const cinfo = @typeInfo(child);
        if (cinfo == .@"struct" or cinfo == .@"union" or cinfo == .@"enum") {
            return @hasDecl(child, "asRawXcbConnection");
        }
        return false;
    }
    if (info == .@"struct" or info == .@"union" or info == .@"enum") {
        return @hasDecl(T, "asRawXcbConnection");
    }
    return false;
}

/// Borrowed reference wrapper around a `ValidConnection` (mirroring `&T`, `Box<T>`, `Rc<T>`, `Arc<T>` impls).
pub struct BorrowedConnection {
    pub inner: *const ValidConnection,

    pub static fn init(inner: *const ValidConnection): BorrowedConnection {
        return BorrowedConnection{ .inner = inner };
    }

    pub fn asRawXcbConnection(): *xcb_connection_t {
        return _.inner.asRawXcbConnection();
    }
}

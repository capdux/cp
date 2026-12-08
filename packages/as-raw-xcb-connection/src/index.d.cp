// Type definitions for CP

export class ValidConnection {
    raw_ptr: &mut xcb_connection_t,
    fn init(raw_ptr: &mut xcb_connection_t): ValidConnection;
    fn fromNullable(opt_ptr: (&mut xcb_connection_t)?): !ValidConnection;
    fn asRawXcbConnection(): &mut xcb_connection_t;
    fn asOpaquePtr(): &mut anyopaque;
    fn address(): usize;
    fn eql(other: ValidConnection): bool;
}

export fn asRawXcbConnection(conn: auto): &mut xcb_connection_t;
export fn supportsAsRawXcbConnection(comptime T: type): bool;
export class BorrowedConnection {
    inner: &ValidConnection,
    fn init(inner: &ValidConnection): BorrowedConnection;
    fn asRawXcbConnection(): &mut xcb_connection_t;
}


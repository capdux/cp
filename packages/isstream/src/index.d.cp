// Type definitions for CP

export class StreamObject {
    is_stream: bool,
    has_read_fn: bool,
    has_readable_state: bool,
    has_write_fn: bool,
    has_writable_state: bool,
}

export fn isStream(obj: StreamObject): bool;
export fn isReadable(obj: StreamObject): bool;
export fn isWritable(obj: StreamObject): bool;
export fn isDuplex(obj: StreamObject): bool;

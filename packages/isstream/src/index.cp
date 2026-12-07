// Source: npm/isstream@0.1.2 (https://github.com/rvagg/isstream.git, MIT) | Upstream LOC: 27 -> CP LOC: 27 (100.0%)

pub struct StreamObject {
    is_stream: bool = false,
    has_read_fn: bool = false,
    has_readable_state: bool = false,
    has_write_fn: bool = false,
    has_writable_state: bool = false,
}

pub fn isStream(obj: StreamObject): bool {
    return obj.is_stream;
}

pub fn isReadable(obj: StreamObject): bool {
    return isStream(obj) && obj.has_read_fn && obj.has_readable_state;
}

pub fn isWritable(obj: StreamObject): bool {
    return isStream(obj) && obj.has_write_fn && obj.has_writable_state;
}

pub fn isDuplex(obj: StreamObject): bool {
    return isReadable(obj) && isWritable(obj);
}

pub const default = isStream;

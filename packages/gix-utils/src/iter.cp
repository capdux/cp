// packages/gix-utils/src/iter.cp — Iterator chunking utilities (mirrors gix_utils::iter)

/// An iterator over fixed-size chunks of a slice, with the last chunk containing any remainder.
pub struct Chunks<T> {
    pub items: []const T;
    pub size: usize;
    pos: usize = 0;

    pub static fn new(items: []const T, chunk_size: usize): Chunks<T> {
        return Chunks<T> {
            items: items,
            size: if (chunk_size == 0) 1 else chunk_size,
            pos: 0,
        };
    }

    pub fn next(*_): ([]const T)? {
        if (_.pos >= _.items.len) return null;
        const remaining = _.items.len - _.pos;
        const take = if (remaining < _.size) remaining else _.size;
        const slice = _.items[_.pos .. _.pos + take];
        _.pos += take;
        return slice;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

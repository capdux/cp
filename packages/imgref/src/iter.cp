// imgref/src/iter.cp — Row and pixel iterators for ImgRef, ImgRefMut, and ImgVec.

pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,
}

pub struct RowsIter<T> {
    pub data: []const T,
    pub row_width: usize,
    pub row_stride: usize,
    pub front_row: usize,
    pub back_row: usize,

    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): RowsIter<T> {
        return RowsIter<T> { data: valid_data, row_width: w, row_stride: s, front_row: 0, back_row: h };
    }
    pub fn len(): usize { return if (_.back_row <= _.front_row) 0 else _.back_row - _.front_row; }
    pub fn isEmpty(): bool { return _.front_row >= _.back_row; }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn next(*_): ([]const T)? {
        if (_.front_row >= _.back_row) return null;
        const start = _.front_row * _.row_stride;
        _.front_row += 1;
        return _.data[start .. start + _.row_width];
    }
    pub fn nextBack(*_): ([]const T)? {
        if (_.front_row >= _.back_row) return null;
        _.back_row -= 1;
        const start = _.back_row * _.row_stride;
        return _.data[start .. start + _.row_width];
    }
    pub fn nth(*_, n: usize): ([]const T)? {
        if (n >= _.len()) { _.front_row = _.back_row; return null; }
        _.front_row += n;
        return _.next();
    }
    pub fn nthBack(*_, n: usize): ([]const T)? {
        if (n >= _.len()) { _.back_row = _.front_row; return null; }
        _.back_row -= n;
        return _.nextBack();
    }
    pub fn count(*_): usize { const rem = _.len(); _.front_row = _.back_row; return rem; }
}

pub struct RowsIterMut<T> {
    pub data: []T,
    pub row_width: usize,
    pub row_stride: usize,
    pub front_row: usize,
    pub back_row: usize,

    pub static fn init(valid_data: []T, w: usize, h: usize, s: usize): RowsIterMut<T> {
        return RowsIterMut<T> { data: valid_data, row_width: w, row_stride: s, front_row: 0, back_row: h };
    }
    pub fn len(): usize { return if (_.back_row <= _.front_row) 0 else _.back_row - _.front_row; }
    pub fn isEmpty(): bool { return _.front_row >= _.back_row; }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn next(*_): ([]T)? {
        if (_.front_row >= _.back_row) return null;
        const start = _.front_row * _.row_stride;
        _.front_row += 1;
        return _.data[start .. start + _.row_width];
    }
    pub fn nextBack(*_): ([]T)? {
        if (_.front_row >= _.back_row) return null;
        _.back_row -= 1;
        const start = _.back_row * _.row_stride;
        return _.data[start .. start + _.row_width];
    }
    pub fn nth(*_, n: usize): ([]T)? {
        if (n >= _.len()) { _.front_row = _.back_row; return null; }
        _.front_row += n;
        return _.next();
    }
    pub fn nthBack(*_, n: usize): ([]T)? {
        if (n >= _.len()) { _.back_row = _.front_row; return null; }
        _.back_row -= n;
        return _.nextBack();
    }
    pub fn count(*_): usize { const rem = _.len(); _.front_row = _.back_row; return rem; }
}

pub struct RowsPaddedIter<T> {
    pub data: []const T,
    pub chunk_stride: usize,
    pub pos: usize,

    pub static fn init(buf_data: []const T, s: usize): RowsPaddedIter<T> {
        if (s == 0) @panic("Invalid ImgRef params: stride cannot be 0");
        return RowsPaddedIter<T> { data: buf_data, chunk_stride: s, pos: 0 };
    }
    pub fn len(): usize {
        if (_.pos >= _.data.len) return 0;
        return (_.data.len - _.pos + _.chunk_stride - 1) / _.chunk_stride;
    }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn next(*_): ([]const T)? {
        if (_.pos >= _.data.len) return null;
        const start = _.pos;
        const end = @min(start + _.chunk_stride, _.data.len);
        _.pos = end;
        return _.data[start..end];
    }
    pub fn count(*_): usize { const rem = _.len(); _.pos = _.data.len; return rem; }
}

pub struct RowsPaddedIterMut<T> {
    pub data: []T,
    pub chunk_stride: usize,
    pub pos: usize,

    pub static fn init(buf_data: []T, s: usize): RowsPaddedIterMut<T> {
        if (s == 0) @panic("Invalid ImgRef params: stride cannot be 0");
        return RowsPaddedIterMut<T> { data: buf_data, chunk_stride: s, pos: 0 };
    }
    pub fn len(): usize {
        if (_.pos >= _.data.len) return 0;
        return (_.data.len - _.pos + _.chunk_stride - 1) / _.chunk_stride;
    }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn next(*_): ([]T)? {
        if (_.pos >= _.data.len) return null;
        const start = _.pos;
        const end = @min(start + _.chunk_stride, _.data.len);
        _.pos = end;
        return _.data[start..end];
    }
    pub fn count(*_): usize { const rem = _.len(); _.pos = _.data.len; return rem; }
}

pub struct PixelsRefIter<T> {
    pub data: []const T,
    pub current: usize,
    pub current_line_end: usize,
    pub rows_left: usize,
    pub row_width: usize,
    pub pad: usize,

    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): PixelsRefIter<T> {
        if (w > 0 && h > 0) {
            return PixelsRefIter<T> { data: valid_data, current: 0, current_line_end: w, rows_left: h - 1, row_width: w, pad: s - w };
        }
        return PixelsRefIter<T> { data: valid_data, current: 0, current_line_end: 0, rows_left: 0, row_width: 1, pad: 0 };
    }
    pub fn next(*_): (*const T)? {
        if (_.current >= _.current_line_end) {
            if (_.rows_left == 0) return null;
            _.rows_left -= 1;
            _.current = _.current_line_end + _.pad;
            _.current_line_end = _.current + _.row_width;
        }
        const px: *const T = &_.data[_.current];
        _.current += 1;
        return px;
    }
    pub fn len(): usize {
        const this_line = if (_.current_line_end >= _.current) _.current_line_end - _.current else 0;
        return this_line + _.rows_left * _.row_width;
    }
    pub fn isEmpty(): bool { return _.len() == 0; }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn count(*_): usize { const rem = _.len(); _.current = _.current_line_end; _.rows_left = 0; return rem; }
}

pub struct PixelsIter<T> {
    pub inner: PixelsRefIter<T>,
    pub static fn init(valid_data: []const T, w: usize, h: usize, s: usize): PixelsIter<T> {
        return PixelsIter<T> { inner: PixelsRefIter<T>.init(valid_data, w, h, s) };
    }
    pub fn next(*_): T? { if (p := _.inner.next()) { return p.*; } return null; }
    pub fn len(): usize { return _.inner.len(); }
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    pub fn sizeHint(): SizeHint { return _.inner.sizeHint(); }
    pub fn count(*_): usize { return _.inner.count(); }
}

pub struct PixelsIterMut<T> {
    pub data: []T,
    pub current: usize,
    pub current_line_end: usize,
    pub rows_left: usize,
    pub row_width: usize,
    pub pad: usize,

    pub static fn init(valid_data: []T, w: usize, h: usize, s: usize): PixelsIterMut<T> {
        if (w > 0 && h > 0) {
            return PixelsIterMut<T> { data: valid_data, current: 0, current_line_end: w, rows_left: h - 1, row_width: w, pad: s - w };
        }
        return PixelsIterMut<T> { data: valid_data, current: 0, current_line_end: 0, rows_left: 0, row_width: 1, pad: 0 };
    }
    pub fn next(*_): (*T)? {
        if (_.current >= _.current_line_end) {
            if (_.rows_left == 0) return null;
            _.rows_left -= 1;
            _.current = _.current_line_end + _.pad;
            _.current_line_end = _.current + _.row_width;
        }
        const px: *T = &_.data[_.current];
        _.current += 1;
        return px;
    }
    pub fn len(): usize {
        const this_line = if (_.current_line_end >= _.current) _.current_line_end - _.current else 0;
        return this_line + _.rows_left * _.row_width;
    }
    pub fn isEmpty(): bool { return _.len() == 0; }
    pub fn sizeHint(): SizeHint { const rem = _.len(); return SizeHint { lower: rem, upper: rem }; }
    pub fn count(*_): usize { const rem = _.len(); _.current = _.current_line_end; _.rows_left = 0; return rem; }
}

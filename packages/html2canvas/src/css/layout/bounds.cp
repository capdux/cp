// Layout bounding rectangle (port of css/layout/bounds.ts)

pub struct Bounds {
    pub left: f64,
    pub top: f64,
    pub width: f64,
    pub height: f64,

    pub static fn init(x: f64, y: f64, w: f64, h: f64): Bounds {
        return Bounds { left: x, top: y, width: w, height: h };
    }

    pub static fn empty(): Bounds {
        return Bounds { left: 0.0, top: 0.0, width: 0.0, height: 0.0 };
    }

    pub fn add(x: f64, y: f64, w: f64, h: f64): Bounds {
        return Bounds {
            left: _.left + x,
            top: _.top + y,
            width: _.width + w,
            height: _.height + h,
        };
    }

    pub fn right(): f64 {
        return _.left + _.width;
    }

    pub fn bottom(): f64 {
        return _.top + _.height;
    }

    pub fn isEmpty(): bool {
        return _.width <= 0.0 || _.height <= 0.0;
    }

    pub fn containsPoint(x: f64, y: f64): bool {
        return x >= _.left && x <= _.left + _.width && y >= _.top && y <= _.top + _.height;
    }

    pub fn intersect(other: Bounds): Bounds {
        const x1 = if (_.left > other.left) _.left else other.left;
        const y1 = if (_.top > other.top) _.top else other.top;
        const x2 = if (_.right() < other.right()) _.right() else other.right();
        const y2 = if (_.bottom() < other.bottom()) _.bottom() else other.bottom();
        const w = if (x2 > x1) x2 - x1 else 0.0;
        const h = if (y2 > y1) y2 - y1 else 0.0;
        return Bounds { left: x1, top: y1, width: w, height: h };
    }

    pub fn unionBounds(other: Bounds): Bounds {
        if (_.isEmpty()) return other;
        if (other.isEmpty()) return _;
        const x1 = if (_.left < other.left) _.left else other.left;
        const y1 = if (_.top < other.top) _.top else other.top;
        const x2 = if (_.right() > other.right()) _.right() else other.right();
        const y2 = if (_.bottom() > other.bottom()) _.bottom() else other.bottom();
        return Bounds { left: x1, top: y1, width: x2 - x1, height: y2 - y1 };
    }

    pub static fn fromClientRect(client_left: f64, client_top: f64, client_width: f64, client_height: f64, scroll_x: f64, scroll_y: f64): Bounds {
        return Bounds {
            left: client_left + scroll_x,
            top: client_top + scroll_y,
            width: client_width,
            height: client_height,
        };
    }
}

pub fn parseDocumentSize(body_scroll_w: f64, doc_scroll_w: f64, body_offset_w: f64, doc_offset_w: f64, body_scroll_h: f64, doc_scroll_h: f64, body_offset_h: f64, doc_offset_h: f64): Bounds {
    let w = body_scroll_w;
    if (doc_scroll_w > w) w = doc_scroll_w;
    if (body_offset_w > w) w = body_offset_w;
    if (doc_offset_w > w) w = doc_offset_w;

    let h = body_scroll_h;
    if (doc_scroll_h > h) h = doc_scroll_h;
    if (body_offset_h > h) h = body_offset_h;
    if (doc_offset_h > h) h = doc_offset_h;

    return Bounds.init(0.0, 0.0, w, h);
}

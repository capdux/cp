// Source: npm/dezalgo@1.0.4 (https://github.com/npm/dezalgo, ISC) | Upstream LOC: 22 -> CP LOC: 26 (118.2%)
pub const CtxPtr = (*anyopaque)?;
pub const Callback = *const fn (CtxPtr) void;

pub struct Dezalgo {
    pub sync: bool,
    pub cb: Callback,
    pub pending: bool,
    pub pending_ctx: CtxPtr,

    pub static fn wrap(cb: Callback): Dezalgo {
        return Dezalgo { sync: true, cb: cb, pending: false, pending_ctx: null };
    }

    pub fn invoke(*_, ctx: CtxPtr) {
        if (_.sync) { _.pending = true; _.pending_ctx = ctx; } else { _.cb(ctx); }
    }

    pub fn flush(*_): bool {
        _.sync = false;
        if (!_.pending) return false;
        _.pending = false;
        _.cb(_.pending_ctx);
        return true;
    }
}

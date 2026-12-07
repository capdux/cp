// Source: npm/call-me-maybe@1.0.2 (https://github.com/limulus/call-me-maybe, MIT) | Upstream LOC: 33 -> CP LOC: 32 (97.0%)
pub type Callback = *const fn (([]const u8)?, ([]const u8)?) void;

pub struct SettledResult {
    ok: bool,
    value: string,
    err_msg: string,

    pub static fn fulfilled(value: string): SettledResult {
        return SettledResult{ ok: true, value: value, err_msg: "" };
    }

    pub static fn rejected(err_msg: string): SettledResult {
        return SettledResult{ ok: false, value: "", err_msg: err_msg };
    }
}

pub fn next(cb: Callback, err_msg: ([]const u8)?, value: ([]const u8)?) {
    cb(err_msg, value);
}

pub fn maybe(cb: Callback?, settled: SettledResult): SettledResult? {
    if (handler := cb) {
        if (settled.ok) {
            next(handler, null, settled.value);
        } else {
            next(handler, settled.err_msg, null);
        }
        return null;
    }
    return settled;
}

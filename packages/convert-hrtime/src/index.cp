// Source: npm/convert-hrtime@5.0.0 (https://github.com/sindresorhus/convert-hrtime, MIT) | Upstream LOC: 12 -> CP LOC: 13 (108.3%)
pub struct Hrtime {
    pub seconds: f64,
    pub milliseconds: f64,
    pub nanoseconds: i128,
}

pub fn convertHrtime(nanoseconds: i128): Hrtime {
    const number: f64 = @floatFromInt(nanoseconds);
    const milliseconds = number / 1_000_000.0;
    const seconds = number / 1_000_000_000.0;
    return Hrtime { seconds: seconds, milliseconds: milliseconds, nanoseconds: nanoseconds };
}

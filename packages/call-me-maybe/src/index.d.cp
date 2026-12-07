// Type definitions for CP

export class SettledResult {
    ok: bool,
    value: string,
    err_msg: string,
    fn fulfilled(value: string): SettledResult;
    fn rejected(err_msg: string): SettledResult;
}

export fn next(cb: Callback, err_msg: (&[]u8)?, value: (&[]u8)?);
export fn maybe(cb: Callback?, settled: SettledResult): SettledResult?;

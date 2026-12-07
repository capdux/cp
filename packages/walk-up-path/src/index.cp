// Source: npm/walk-up-path@4.0.0 (https://github.com/isaacs/walk-up-path, ISC) | Upstream LOC: 14 -> CP LOC: 16 (114.3%)
import { Path, WindowsPath, isDriveLetter } from "cap:path";
pub struct WalkUpIterator {
    buf: [4096]u8 = undefined, len: usize = 0, done: bool = false, win: bool = false,
    pub fn next(*_): ([]const u8)? {
        if (_.done) return null;
        const p = _.buf[0.._.len];
        const pp = if (_.win) { WindowsPath.dirname(p) } else { Path.dirname(p) };
        if (pp.len == p.len) { _.done = true; } else { _.len = pp.len; }
        return p;
    }
}
pub fn walkUp(input: []const u8): WalkUpIterator {
    let it = WalkUpIterator{ .win = input.len >= 2 && isDriveLetter(input[0]) && input[1] == ':' };
    it.len = (if (it.win) { WindowsPath.resolve(&.{input}, &it.buf) } else { Path.resolve(&.{input}, &it.buf) }).len; return it;
}

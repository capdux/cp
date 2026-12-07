// Source: npm/stdin-discarder@0.3.2 (https://github.com/sindresorhus/stdin-discarder, MIT) | Upstream LOC: 84 -> CP LOC: 91 (108.3%)
// Reference-counted stdin input discarder with raw-mode save/restore and Ctrl+C (ETX) forwarding.

const builtin = @import("builtin");

pub const ASCII_ETX_CODE: u8 = 0x03;

pub struct StdinState {
    pub is_tty: bool;
    pub is_raw: bool;
    pub is_paused: bool;
    pub is_windows: bool;
    pub listener_attached: bool;
    pub sigint_count: usize;

    pub static fn init(is_tty: bool, is_raw: bool, is_paused: bool): StdinState {
        return StdinState{
            is_tty: is_tty,
            is_raw: is_raw,
            is_paused: is_paused,
            is_windows: builtin.os.tag == .windows,
            listener_attached: false,
            sigint_count: 0,
        };
    }

    pub fn setRawMode(*_, raw: bool) { if (_.is_tty) _.is_raw = raw; }
    pub fn pause(*_) { _.is_paused = true; }
    pub fn resumeStream(*_) { _.is_paused = false; }
}

pub struct StdinDiscarder {
    active_count: usize;
    stdin_ref: (*StdinState)?;
    stdin_was_paused: bool;
    stdin_was_raw: bool;

    pub static fn init(): StdinDiscarder {
        return StdinDiscarder{
            active_count: 0,
            stdin_ref: null,
            stdin_was_paused: false,
            stdin_was_raw: false,
        };
    }

    pub fn start(*_, stdin: *StdinState) {
        _.active_count += 1;
        if (_.active_count == 1) _.realStart(stdin);
    }

    pub fn stop(*_) {
        if (_.active_count == 0) return;
        _.active_count -= 1;
        if (_.active_count == 0) _.realStop();
    }

    pub fn handleInput(*_, chunk: []const u8): bool {
        if (chunk.len == 0) return false;
        if (chunk[0] == ASCII_ETX_CODE) {
            if (st := _.stdin_ref) st.sigint_count += 1;
            return true;
        }
        return false;
    }

    pub fn activeCount(): usize { return _.active_count; }

    fn realStart(*_, stdin: *StdinState) {
        if (stdin.is_windows || !stdin.is_tty) {
            _.stdin_ref = null;
            return;
        }
        _.stdin_ref = stdin;
        _.stdin_was_paused = stdin.is_paused;
        _.stdin_was_raw = stdin.is_raw;
        stdin.setRawMode(true);
        stdin.listener_attached = true;
        if (_.stdin_was_paused) stdin.resumeStream();
    }

    fn realStop(*_) {
        const stdin = _.stdin_ref orelse return;
        stdin.listener_attached = false;
        if (stdin.is_tty) stdin.setRawMode(_.stdin_was_raw);
        if (_.stdin_was_paused) stdin.pause();
        _.stdin_ref = null;
        _.stdin_was_paused = false;
        _.stdin_was_raw = false;
    }
}

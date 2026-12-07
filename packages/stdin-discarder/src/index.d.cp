// Type definitions for CP

export class StdinState {
    is_tty: bool,
    is_raw: bool,
    is_paused: bool,
    is_windows: bool,
    listener_attached: bool,
    sigint_count: usize,
    fn init(is_tty: bool, is_raw: bool, is_paused: bool): StdinState;
    fn setRawMode(_: auto, raw: bool);
    fn pause(_: auto);
    fn resumeStream(_: auto);
}

export class StdinDiscarder {
    active_count: usize,
    stdin_ref: (&mut StdinState)?,
    stdin_was_paused: bool,
    stdin_was_raw: bool,
    fn init(): StdinDiscarder;
    fn start(_: auto, stdin: &mut StdinState);
    fn stop(_: auto);
    fn handleInput(_: auto, chunk: &[]u8): bool;
    fn activeCount(): usize;
    fn realStart(_: auto, stdin: &mut StdinState);
    fn realStop(_: auto);
}


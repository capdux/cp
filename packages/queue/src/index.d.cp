// Type definitions for CP

export class QueueEvent {
    kind: EventKind,
    job_id: u64,
    result: i64,
    err_msg: (&[]u8)?,
}

export class JobResult {
    kind: JobResultKind,
    value: i64,
    err_msg: (&[]u8)?,
    fn ok(v: i64): JobResult;
    fn fail(msg: &[]u8): JobResult;
    fn pending(): JobResult;
}

export class Job {
    id: u64,
    run: JobFn,
    ctx: usize,
    timeout: u64?,
}

export class QueueOptions {
    concurrency: usize,
    timeout: u64,
    autostart: bool,
    collect_results: bool,
}

export class ActiveJob {
    job_id: u64,
    session: u64,
    result_index: usize?,
    deadline_ms: u64?,
}

export class Queue {
    alloc: std.mem.Allocator,
    concurrency: usize,
    timeout: u64,
    autostart: bool,
    collect_results: bool,
    pending: usize,
    session: u64,
    running: bool,
    now_ms: u64,
    last_error: (&[]u8)?,
    jobs: std.ArrayListUnmanaged(Job),
    active: std.ArrayListUnmanaged(ActiveJob),
    results: std.ArrayListUnmanaged(i64?),
    events: std.ArrayListUnmanaged(QueueEvent),
    fn init(alloc: std.mem.Allocator, opts: QueueOptions): Queue;
    fn deinit(_: auto);
    fn length(): usize;
    fn pop(_: auto): Job?;
    fn shift(_: auto): Job?;
    fn indexOf(job_id: u64, from_index: usize): isize;
    fn lastIndexOf(job_id: u64, from_index: usize?): isize;
    fn slice(_: auto, start_idx: usize, end_idx: usize?): !void;
    fn reverse(_: auto);
    fn push(_: auto, job: Job): !usize;
    fn unshift(_: auto, job: Job): !usize;
    fn splice(_: auto, start_idx: usize, delete_count: usize, items: &[]Job): !void;
    fn start(_: auto): void ! QueueError;
    fn stop(_: auto);
    fn clearTimers(_: auto);
    fn end(_: auto, err_msg: (&[]u8)?): !void;
    fn done(_: auto, err_msg: (&[]u8)?): !void;
    fn startInternal(_: auto): !void;
    fn completeJob(_: auto, job_id: u64, outcome: JobResult): !bool;
    fn advanceTime(_: auto, delta_ms: u64): !void;
    fn finishJob(_: auto, job_id: u64, cur_session: u64, outcome: JobResult, did_timeout: bool): !void;
}


// Type definitions for CP

export class ThreadPoolBuilder {
    requested_threads: usize,
    fn new(): ThreadPoolBuilder;
    fn default(): ThreadPoolBuilder;
    fn numThreads(num_threads: usize): ThreadPoolBuilder;
    fn build(): ThreadPool;
}

export class ThreadPool {
    threads: usize,
    fn install(comptime R: type, op: () => R): R;
    fn installWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: (Ctx) => R): R;
    fn currentNumThreads(): usize;
}

export class Scope {
    spawned: usize,
    fn new(): Scope;
    fn spawn(_: auto, body: (&mut Scope) => void);
    fn spawnWith(_: auto, comptime Ctx: type, ctx: Ctx, body: (&mut Scope, Ctx) => void);
}

export fn scope(comptime R: type, op: (&mut Scope) => R): R;
export fn scopeWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: (&mut Scope, Ctx) => R): R;
export class JoinPair {
    first: RA,
    second: RB,
    fn run(oper_a: () => RA, oper_b: () => RB): JoinPair<RA, RB>;
    fn runWith(comptime CA: type, comptime CB: type, ctx_a: CA, oper_a: (CA) => RA, ctx_b: CB, oper_b: (CB) => RB): JoinPair<RA, RB>;
}

export class ParSliceIter {
    slice: &[]T,
    index: usize,
    fn fromSlice(slice: &[]T): ParSliceIter<T>;
    fn next(_: auto): T?;
    fn len(): usize;
}

export class ParSliceIterMut {
    slice: []T,
    index: usize,
    fn fromSlice(slice: []T): ParSliceIterMut<T>;
    fn next(_: auto): (&mut T)?;
    fn len(): usize;
}

export class ParChunksExact {
    slice: &[]T,
    chunk_size: usize,
    offset: usize,
    fn fromSlice(slice: &[]T, chunk_size: usize): ParChunksExact<T>;
    fn next(_: auto): (&[]T)?;
    fn remainder(): &[]T;
    fn len(): usize;
}

export fn parForEach(comptime T: type, slice: &[]T, f: (T) => void);
export fn parMap(comptime T: type, comptime U: type, slice: &[]T, out: []U, f: (T) => U): usize;

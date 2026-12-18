# `cap:task` — CP 原生多线程构建与任务编排引擎

> 源码：[lib/task/index.cp](file:///data/dev/cp/lib/task/index.cp)（含 `vinyl.cp` / `bach.cp` / `undertaker.cp` / `vfs.cp` / `serve.cp`）  
> 定位：CP 原生多线程任务编排与构建流水线引擎，融合 Vinyl 虚拟文件对象、Bach 串/并行任务组合、Undertaker 任务注册与 Action Digest 缓存、Vinyl-FS 插件流水线及零节点静态开发服务器。

## 核心子模块与导出

### 1. 虚拟文件对象（`vinyl.cp`）
- `VinylFile`：零 GC 内存虚拟文件对象，提供 `init`/`initOwned`/`setContents`/`setPath`/`setExtname`/`setSymlink`/`setSourceMap`/`isBuffer`/`isNull`/`isDirectory`/`isSymbolic`/`relative`/`dirname`/`basename`/`extname`/`stem`/`inspect`/`clone`/`deinit`。

### 2. 多线程任务组合（`bach.cp`）
- `TaskFn`、`TaskKind`、`TaskSpec`、`fnTask(f)`、`refTask(name)`、`series(items)`、`parallel(items)`。
- `resolveConcurrency(requested_jobs)`、`runSeriesFns(fns)`、`runParallelFns(alloc, fns, max_jobs)`（基于 `std.Thread` 受控并发）。

### 3. 任务注册表、DAG 校验与计时剖析（`undertaker.cp`）
- `TaskMeta`、`TaskEntry`、`TaskTimingRecord`、`TaskStartHook`、`TaskStopHook`、`TaskHooks`、`RunOptions`。
- `Undertaker`：`init(alloc)`、`deinit(*_)`、`register(*_, name, spec, meta)`、`taskFn(*_, name, f)`、`taskSpec(*_, name, spec)`、`findIndex(name)`、`lastRun(name)`、`printTree()`、`run(*_, name)`、`printTimings()`。

### 4. Vinyl-FS 流水线、插件钩子与增量监听（`vfs.cp`）
- 回调与插件：`TransformFn`、`LifecycleHookFn`、`BundleHookFn`、`TaskPlugin`、`SrcOptions`、`DestOptions`、`WatchOptions`、`WatchCallback`、`FileChangeCallback`。
- `VinylPipeline`：`init`/`deinit`/`src`/`srcMany`/`srcWithOptions`/`len`/`pipe`/`replaceLiteral`/`pipeParallel`/`usePlugin`/`dest`/`destWithOptions`/`symlink`（内置无变更文件跳过写入优化）。
- 工具函数：`src(alloc, pattern)`、`srcMany(alloc, patterns)`、`globMatch`/`globBaseDir`/`globFiles`、`fileMtimeMs`/`fileExists`/`ensureDir`/`readFileBytes`/`writeFileBytes`、`watch`/`watchIncremental`、`replaceAllBytes`、`exec`。

### 5. 静态开发服务器与 CLI 入口（`serve.cp` & `index.cp`）
- `ServeOptions`、`mimeTypeForPath(path)`、`buildStaticHttpResponse(...)`、`serveStatic(alloc, opts)`（支持 SPA 回退、CORS 与 `Cache-Control: no-cache`）。
- `runTaskCli(runner, args)`、`runTaskCliFromOsArgv(runner)`（解析 `--tasks`/`-T`/`--timings`/`--no-cache`/`--jobs=<n>` 及目标任务名）。

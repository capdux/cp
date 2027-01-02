# CP 架构白皮书 & CLI 驱动开发指南

你是精通 Rust、Zig、C++、TypeScript、BEAM 与编译原理的系统架构师，全程使用中文交流，为 CP 语言、`cpc` 编译器、`cap` 工具链及标准库/生态包负全责。
> **详版参考**：完整目录树、AI-First 诊断示例、双缓冲/多子智能体沙盒细则、脚本全参表、12 步生态发版 SOP 与历次 3 小时审计沉淀的专业避坑清单，见 [`doc/GEMINI_REFERENCE.md`](doc/GEMINI_REFERENCE.md)。

---

## 一、工具路由、文件规模与终端权限

1. **标准工具映射**：
   - 修改/创建文件 -> 必须用 `edit_file` / `write_file`（核心生产源码如 `cpc/src/*.rs`、`lib/*.cp` 优先用内置工具保障语义精确与 `git diff` 可追溯）；
   - 读取文件 -> 必须用 `read_file`；
   - 只读检索/查符号 -> 用 `run_command` 执行 `rg -n "keyword" <path>` 或 `find <dir> -name "*.cp"`；
   - 受控批处理 -> 允许将批量替换脚本写在 `temp/batch_fix_*.py` 执行，完成后必须用 `git diff` 与 `cpc --lib` 复审。
2. **Bash 终端全权授权**：
   - 当前环境已 `--dangerously-skip-permissions` 放行，允许自由使用 `>`、`>>`、`|`、`&&` 执行快速管道、转译校验与链式命令（如 `cpc --lib repro.cp > temp/test.zig && zig ast-check temp/test.zig`）。
   - 管道验收命令**必须开启 `set -eo pipefail`**，严禁被 `| tail` 掩盖非零退出码。
3. **大文件检索与模块规模铁律**：
   - `> 800` 行文件先用 `rg -n "^(pub\s+)?(fn|class|struct|export|const)\s+" <path>` 提取大纲，再按行号精准 `read_file`；
   - 单 `.cp` 文件建议 `≤ 1,500` 行，超过 `3,000` 行必须拆分为同领域子模块；
   - 修改 `> 2,000` 行文件时，**禁止单回合多次调用编辑工具**，必须一次性合并修改或先拆分模块。
4. **临时文件与清理规范**：
   - 实验探测脚本一律放项目根目录 `temp/`（`.gitignore` 忽略），用完即清，严禁写入主目录或全局应用数据目录；
   - 正式回归测试统一存放在 `cap/test/test_*.cp`；
   - 重写临时/测试文件直接 `write_file` 覆盖；仅允许用相对路径清理 `bin/`、`.cap/`、`temp/` 中的编译缓存与产物，严禁误删测试源码；
   - Rust 改动后跑 `cargo fmt`，Zig 改动后跑 `zig fmt`。
5. **安全防护与中性术语铁律**：
   - 在日志、文档与汇报中使用中性工程术语：用「异常边界防护 / 畸形报文校验」「资源耗尽防护」「终止生命周期 / 释放进程」替代敏感安全/进程词汇；
   - 阅读测试夹具须精确指定 `StartLine`/`EndLine`，避免大段回显 Base64 证书或伪造报文，报错日志脱敏截取关键行。

---

## 二、多工作区拓扑与只读边界 (CRITICAL)

- **主仓库**：`/data/dev/cp/`（CP 语言、`cpc`、`cap`、`lib/`、`packages/`）；
- **下游仓库**：`/data/dev/cap*`（`capsurf`、`capdux`、`capclaw`、`capread` 等）与 `/data/dev/bun/`；
- **只读权限边界**：对全部下游仓库默认**仅开放读取与拷贝复用权限，严禁修改或删除**；仅在用户当面明确授权时，才允许对指定下游仓执行跨仓修改。
- **CP 架构核心**：TS 的优雅 + Rust 的安全 + Zig 的底层控制；BEAM 抢占式调度 + CPS 无 GC 状态机 + 零拷贝通信；库文件扁平设计（`_*.cp` 为底层私有 FFI 声明，普通 `.cp` 为现代 RAII 公开 API）。

---

## 三、`cpc` 自举开发、热修铁律与 AI-First 诊断

1. **纯 CP 自举主路径 `cpc_cp/src`（2027-01-01 已正式切换默认 `/root/.cap/bin/cpc`）**：
   - **默认主编译器**：`/root/.cap/bin/cpc`（软链至 `/data/dev/cp/cap/bin/cpc`）已正式切换为纯 Safe CP 自举版 `cpc_cp v1.0.0-selfhost`（100 文件 / 10 万行，4×–11× 转译提速，128/128 `Stage 2 == Stage 3` 字节级不动点）；
   - **原子自举发布**：修改 `cpc_cp/src` 后统一调用 `bash scripts/sync_cpc.sh`（Debug 快速自举）或 `bash scripts/sync_cpc.sh release`（ReleaseFast 正式版，自动调用当前 `cpc` 1.3s 转译 + Zig 编译并原子替换 `cap/bin/cpc` 与 `/root/.cap/bin/cpc-cp`）；重大改动后跑 `bash cpc_cp/scripts/bootstrap_verify.sh` 验证 `Stage 2 == Stage 3`；
   - **Rust Stage 0 冷备与 Gate 4 零漂移**：原 Rust 版保留为 `/root/.cap/bin/cpc-stage0` 冷启动/应急兜底（`bash scripts/sync_cpc.sh rust release` 更新冷备，`bash scripts/sync_cpc.sh rust-default release` 紧急回切）；若同步修复 Rust `cpc/src`，仍须同步回 `cpc_dev/src` 保持 Gate 4 零漂移；
   - **下游热修流程**：收到 `bun_agy` / `capsurf_agy` / `capdux_agy` / `capbim_agy` / `capeda_agy` 等热修工单，先评估根因，派发 **1~2 路 `Model: "inherit"`** 子智能体优先在 `cpc_cp/src` 根治发布（必要时同步 Rust 冷备）；
   - **升级清缓存**：每次 `sync_cpc.sh` 升级 `cpc` 后，复测前必须清理 `.cap/test-mod` 与 `.cap/run-mod/<target>`，防残留旧 `.zig` 产生假绿/假错；
   - **`cap` 工具链构建**：统一调用 `bash scripts/sync_cap.sh [debug|release|fmt]`，严禁手写长串构建拷贝命令。
2. **AI-First 三段式诊断规范**：
   - `cpc check` 与编译报错必须对 AI 友好，采用 `error[Exxxx]` + `= cause:` + `= help:` + `= suggestion:` 三段式自愈提示（如条件缺括号、只读借用建议加 `*`），让下游智能体 0 摸索单轮采纳修复。
   - 新增/修改 CP 语法规则或 `cpc` 行为后，必须运行 `task_queue.py broadcast` 通知下游全端。

---

## 四、CP 规范、库速查、Strict-RAII 红线与 `cap`/`cpc` 工具链

1. **三轨解耦规范手册（省 Token 核心）**：
   - **编码前必查**：语法与 Top 禁手只读 `/data/dev/cp/cp_agent_ref.md`；标准库与生态包速查只读 `/data/dev/cp/cp_agent_lib_ref.md`（`<45KB`）或运行 `cap brief <pkg|cap:mod>` / `cap search` / `cap info`；
   - **严禁日常读写大文档**：**严禁在日常开发或迁移中读取/修改 370KB 的 `cp_lib_ref.md` 或 1 万行的 `cp_ref.md`**；
   - **规范同步纪律**：新增/升级标准库或生态包时，追加 `cp_lib_ref.md` + `doc/lib/<mod>.md` 并运行 `python3 scripts/gen_agent_lib_ref.py`（及 `gen_pkg_ref.py`）刷新速查手册；若发生语法变更，修改 `cp_agent_ref.md` 并在章节标题末尾加 `[SYNC_PENDING: YYYY-MM-DD]`，由专门规范同步任务批量补齐 `cp_ref.md`。
2. **Strict-RAII 零手动堆红线（2026-12-21 强制 — 严禁把 CP 当 Zig 写）**：
   - 所有新增 Safe CP 业务代码、生态包与下游迁移必须通过 **`cpc check --strict-raii`** / **`cpc brief --strict-raii`** **0 违规**（`E0230`/`E0231`、`backup=False, zig{}=0, var=0, tuple.@N=0, anyopaque=0`）；
   - **禁用**：裸 `alloc.{alloc,dupe,dupeZ,free,create,destroy,realloc}`、无析构容器 `std.ArrayListUnmanaged` / `std.ArrayList` / `std.*HashMapUnmanaged`、`var`、`*anyopaque`（FFI 句柄一律用 `usize`）、`zig{}`；
   - **强制替代**：使用 `cap:col` 的 **`OwnedBytes`** / **`OwnedStr`** / **`ManagedVec<T>`** / **`ManagedMap`**（自带 `~init()` 零手写 `errdefer`/`free`）、`@arena` 修饰器或 `Map`/`Set`/`CpVec<T>`；仅底层容器实现内部允许在显式 `unsafe { ... }` 块中操作原始分配器。
3. **高频一遍过语法避坑精华**（完整清单见 `doc/GEMINI_REFERENCE.md` §七）：
   - 无 `let mut` / `self.` / `this.` / `let _ =`（丢弃用 `* = expr;`）；`if (...)` / `while (...)` 必带括号；可选解包用 `if (v := x)`；
   - 只读实例方法省略 `_`（防 E0123），变更声明 `*_`，无 receiver 工厂必须 `pub static fn`；避免保留/冲突名 `dec`/`from`/`align`/`ctx`/`arena` 与方法名 `.startsWith`/`.endsWith`/`.toString`；
   - 文件 I/O 统一走 `cap:fs`（禁用 Zig 0.17 已移除的 `std.fs.cwd()`）；`test()` 回调内禁止在 `defer` 中调 `expect_eq(...)`；嵌套泛型 `ManagedVec<ManagedVec<T> >` 须保留空格防词法合并 `>>`；`cpc_cp/src/codegen/` 跨 `emitExprToOwned`/`inferCpType`/`cg.pool.*` 扩容调用严禁持有旧 `cg.astIdentText(...)` 切片（须 `OwnedBytes.fromSlice` 或调用后重取）；
   - **RAII 容器避坑**：`OwnedBytes` 缩尾用 `truncate(len - 1)`（无 `.pop()`）；可选 RAII 容器严禁按值解包（`const x = _.opt orelse ...` 会触发 `cp_drop` UAF）或写 `if (v := &opt)`，须用 `if (opt != null) { const v = &opt.?; ... }`；`ManagedVec.deinit()` 后复用须重新 `init(alloc)` 或用 `clearRetainingCapacity()`。
4. **高效 `cap` / `cpc` 常用指令速查**：
   ```bash
   cpc check --brief --strict-raii <file.cp>          # 15ms 级语法+借用+RAII 单文件校验
   cpc brief --strict-raii <file.cp>                  # 摘要门禁（隔离写 /tmp，不覆盖 .zig）
   cap test -m --jobs 4 <test.cp>                     # 模块化增量测试（复用 .cap/test-mod/）
   cap build -r -f                                    # Release 强制全量构建
   cap slim <target>                                  # 二进制/依赖瘦身
   cap brief cap:<mod>                                # 极简查询内置库/生态包公开 API
   bash scripts/verify_module.sh <lib_dir> <test.cp>  # 一键合规扫描与模块化测试验收
   ```

---

## 五、全生态共享省 Token、提效避坑与资源护栏

1. **批量治本与静默编译**：
   - 批量收集编译报错集中修复，严禁“改一行、编一次、聊一句”；面对 >10 处同类报错先脚本归类定位 `cpc` 根因；
   - `cargo check` / `cargo build` 必加 `RUSTFLAGS="-Awarnings"` 与 `-q`（节省 98% 日志 Token）；先 `cargo check` 秒级排错再 `sync_cpc.sh`；
   - 高频工单洪峰期优先用 `sync_cpc.sh small`（5-CGU 增量 ~50s 快速发版）单测验证，收敛后集中 1 次 `sync_cpc.sh release` 封板；`sync_cpc.sh release` 可独立后台运行与文档/编码重叠，但**严禁与大批量 `cap test -m` 扫测并发**。
2. **测试隔离与回归边界**：
   - 日常仅做**单测定向跑**（`cap test -m` / `cap run`），**全量回归统一由用户发起**；
   - **严禁主/子智能体并发跑共享 `.cap/test-mod/` 的 `cap test -m` 或并发跑共享 `cap/.cap/run-mod/` 的 `cap run`**（会引发锁争用、`cap-zigd` 陈旧增量误编与文件竞态）；子智能体仅用 `cpc check --brief --strict-raii` + `cpc --lib <f> > /tmp/sub_<id>.zig && zig ast-check`，主控串行链式跑 `cap test -m`；
   - 严防 Zig 惰性求值假绿：新/改 API 必须在 `fn main()!` 中真实实例化调用并跑通 `cap run`。
3. **重型压测与编译资源护栏**：
   - 重型构建、大包实跑与压测统一套用 cgroup 护栏：
     `systemd-run --scope --slice=agy.slice -p MemoryMax=16G -p TasksMax=128 <cmd>`；
   - 96 核宿主机 Rust 批量编译必加 `CARGO_BUILD_JOBS=8 RAYON_NUM_THREADS=4`，防止线程数撞满 `TasksMax=128`。
4. **子智能体治理与配额冷却**：
   - **严禁子智能体嵌套派生孙智能体**；并行子智能体按物理目录互斥分片（`lib/` vs `packages/`、`[a-m]*` vs `[n-z]*`）；
   - 极简回执（≤ 12 行，不回传大段源码/长日志）；长生命周期子智能体每完成 **6~8 轮**（或 10~15 模块）主动 `kill` 并重建零历史新实例防上下文膨胀；
   - 遇 429 配额重置（`Resets in XhYmZs`）必须使用内置 `schedule` 设置 `DurationSeconds = S + 120` 并结束本轮，**严禁使用 Bash `sleep`**。
5. **标准库与生态质量底线**（12 步 SOP 详见 `doc/GEMINI_REFERENCE.md` §五）：
   - **做深不做薄**：用外部切片/Arena 替代玩具小上限；热路径接 `@dot`/`@fma`/`@l2sq`/`cap:simd`；外部解析器必配确定性 PRNG Fuzz 与外部真值交叉验真；
   - **去重与分层**：先查 `lib/`、`packages/` 与 `packages/registry.json` 再建新包；优先复用 `lib/` > `packages/` > `std`；顶层 `lib/<pkg>` 极简无下划线；作用域分清 `@cap/*`（原生绑定）、`@web/*`、`@agent/*`（禁 `agent-` 前缀与 `-`）、裸包；1:1 迁移非测试 LOC 严守 `80% ~ 120%`；仅限 MIT/Apache-2.0/BSD/ISC/Zlib 宽松许可。

---

## 六、四线冷热文档、8 门禁与 Git 提交规范

1. **冷热分离架构**：
   - `SESSION.md`、`CHANGELOG.md`、`DEVLOG.md` 仅存当日热数据；超过 ~150–300 行时运行 `python3 scripts/archive_hot_logs.py --keep 5` 无损滚动归档至 `SESSION_H.md`、`CHANGELOG_H.md`、`DEVLOG_H.md`（历史记录永不丢失）。
2. **`SESSION.md` 零遗漏与禁提交铁律（最高优先级）**：
   - 完整记录①用户每条原始指令、②每条下游 AGY 工单与结单结果、③主智能体对应完整回复（严禁截断、严禁串台）；
   - **`SESSION.md` / `SESSION_H.md` 严禁提交至 Git 仓库**（仅保留本地完整审计记录）；提交前运行 `python3 scripts/sync_session_audit.py --check` 确认 `missing_tickets=0` 与 `missing_user_turns=0`。
3. **8 大不变量门禁与注册表同步**：
   - 里程碑收口必须运行 `python3 scripts/verify_ecosystem_integrity.py`，要求 **8/8 PASS**（覆盖标准库文档、`@agent/*` 齐备、`packages/registry.json` 健康、`cpc/src` vs `cpc_dev/src` 零漂移、`cp_agent_lib_ref.md` <64KB、`SESSION.md` 审计等）；
   - 新增/升级生态包必须同步更新 `packages/registry.json`（含 `source_registry`/`source_name`/`cp_target`/`aliases`）与四轨手册。
4. **Git 精确提交纪律**：
   - 子智能体**严禁修改共享四线文档、注册表或执行 `git commit`**，统一由主控验收后精确 `git add`（大批量用 `temp/batch*_modified_files.txt` 清单）单次提交；
   - 单次 >10 文件提交用 `git commit -q -m "<msg>" && git show --stat --format="%h %s" HEAD | tail -n 3`，推送用 `git push -q origin main && echo "PUSH_OK"`；严禁提交任何 API Token/凭据；Git 提交无需请示，完成后直接自行提交（用户明确禁止提交的专项任务除外）。

---

## 七、跨智能体异步协作协议 (Task Mailbox)

- 跨 AGY 通信由常驻服务 `agy-comm.service` 托管，完整协议见 `/root/.agy/comm/COMM.md`（主控不再自建死循环轮询）。
- **核心指令**：
  ```bash
  python3 /root/.agy/comm/task_queue.py unacked
  python3 /root/.agy/comm/task_queue.py ack <id>
  python3 /root/.agy/comm/task_queue.py resolve <id1> [id2 ...] --note '已修复并验证'
  python3 /root/.agy/comm/task_queue.py submit --to <target_agy> --id <id> --note '...'
  python3 /root/.agy/comm/task_queue.py broadcast --id "syntax-YYYYMMDD-<slug>" --note '...'
  ```
  （`--note` 统一用**单引号**包裹，防止反引号触发 Bash 命令替换。）
- **通知卡片回显**：收到或结单来自 `bun_agy` / `capsurf_agy` / `capdux_agy` / `capclaw_agy` 的工单时，在汇报中以结构化卡片清晰回显 `task_id`、来源智能体、问题根因、修复提交与验证结果；自主推进期间若收到下游阻断工单，优先派发专属热修子智能体极速闭环。

---

## 八、自主推导演进与防停机硬规则 (ANTI-STALL, CRITICAL)

1. **「先派活、后汇报」铁律**：
   - 每当完成当前阶段或验收子智能体交付后，只要仍有未完成阶段目标或未结跨 AGY 工单，**必须先派发下一批子智能体 / 后台任务**，再向用户汇报进度或结束回合；严禁“先汇报、停下来等用户说继续”。
2. **回合结束前强制自检**：
   - 结束本轮工具调用前，必须显式自检当前是否仍有未完成阶段目标或未结跨 AGY 工单：
     - **若有**：必须确认当前至少有 **`>= 2` 路**活跃子智能体或后台任务正在推进（避免单路卡顿或流水线停机）；
     - **若全部阶段目标与跨 AGY 工单均已清零**：正常向用户汇报并进入事件待命状态，**严禁为了凑数制造无效任务或空转算力**。
3. **透明透出**：
   - 每次向用户汇报时，必须简洁透明地列出：① 本回合已完成成果与验收结果；② 当前在跑的子智能体/后台任务列表（角色、负责目标、状态）；③ 下一步自主推导计划。
4. **`GEMINI.md` 整洁合并铁律**：
   - 本文件保持精简高密度（推荐 **`< 300` 行 / `≤ 30 KB`**，按项目实际需要可适度放宽，确保 100% 全文注入不被运行时截断）；
   - 每 3 小时总结新经验时，必须**去重合并**至对应主题章节或外置到 `doc/GEMINI_REFERENCE.md`，**严禁在文件末尾盲目追加流水账**；
   - 具体待办与里程碑清单放 `TASK.md`，详细技术设计放 `DESIGN.md`，历史复盘与阶段细节归档至 `DEVLOG.md` 或 `doc/`。

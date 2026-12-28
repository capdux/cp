# Blood → CP UI 模块映射与行数对等台账 (`MODULE_MAP.md`)

> **上游仓库**: `https://github.com/anomalyco/blood` (MIT License)  
> **基准提交**: `302a713fa5f2`（本地镜像：`_ref/blood`）  
> **同步规则**: 上游更新时，按本表逐文件比对 `git diff 302a713fa5f2..HEAD -- pkg/motion pkg/ui` 并同步至对应 CP 文件；每个 CP 文件头已强制写入 `// Origin: Ported from _ref/blood/... (MIT, anomalyco/blood, commit 302a713fa5f2)`。  
> **对等红线**: 严格遵循「做厚不做薄」，子系统与总计非测试行数（LOC）控制在 **80%–120%**；任何单行偏差超过 ±20% 的模块均在最右列给出完整技术说明。

---

## 一、独立沉淀包：`packages/@cap/motion` ← `_ref/blood/pkg/motion`（Phase 1 已完成）

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/motion/ease.blood` | 347 | `packages/@cap/motion/src/ease.cp` | ✅ 完成 | 326 | 93.9% | 1:1 完整对等（23 缓动曲线+导数+贝塞尔根求解） |
| `pkg/motion/spring.blood` | 402 | `packages/@cap/motion/src/spring.cp` | ✅ 完成 | 450 | 111.9% | 1:1 完整对等（欠/临界/过阻尼+C2收尾+重目标） |
| `pkg/motion/odometer.blood` | 260 | `packages/@cap/motion/src/odometer.cp` | ✅ 完成 | 294 | 113.1% | 1:1 完整对等（进位/反转/Hermite制动） |
| `pkg/motion/flow.blood` | 168 | `packages/@cap/motion/src/flow.cp` | ✅ 完成 | 200 | 119.0% | 1:1 完整对等（路径/分叉/Pulse可逆变换） |
| `pkg/motion/motion.blood` + `motion_tokens.blood` | 102 | `packages/@cap/motion/src/tokens.cp` (48) + `index.cp` (29) | ✅ 完成 | 77 | 75.5% | **偏差 -24.5%**：CP 模块导出用 `export * from` 替代 Blood 逐项显式 re-export，12 组 Token 与全部公开 API 100% 完整保留 |
| **小计 (`@cap/motion`)** | **1,279** | `packages/@cap/motion/src/*.cp` | ✅ 完成 | **1,347** | **105.3%** | **完全落入 80%–120% 对等区间，Strict-RAII 0 违规，0 泄漏** |

---

## 二、核心引擎：`packages/@cap/ui` ← `_ref/blood/pkg/ui`（Phase 1 已完成）

### 2.1 样式与两层六带 GPU 帧编码层 (`style` + `gpu/`)

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/style.blood` | 761 | `packages/@cap/ui/src/style.cp` | ✅ 完成 | 563 | 74.0% | **偏差 -26.0%**：① 色彩/sRGB 传输辅助直接复用 `cap:color` 消除重复代码；② 简化 Blood 重复 trait/derive 样板（`Box` 命名为 `BoxSpec` 避让 CP `Box<dyn>`），全部样式字段与构建方法完整保留 |
| `pkg/ui/abi.blood` + `pkg/ui/gpu/abi.blood` | 1,153 | `packages/@cap/ui/src/gpu/abi.cp` | ✅ 完成 | 1,015 | 88.0% | 1:1 对等（完整 `@c` 内存布局、6 类图元带、`ImageId.external`、`QUAD_GLASS`/`QUAD_FROST`） |
| `pkg/ui/gpu/clip_index.blood` | 103 | `packages/@cap/ui/src/gpu/clipIndex.cp` | ✅ 完成 | 201 | 195.1% | **偏差 +95.1%**：内含 32B `@c struct ClipRect` 显式布局定义、代际邮戳 `O(1)` 复用池与 Strict-RAII `~init()` 生命周期方法 |
| `pkg/ui/gpu/paint_rect.blood` + `paint_text.blood` | 301 | `packages/@cap/ui/src/gpu/paint.cp` | ✅ 完成 | 544 | 180.7% | **偏差 +80.7%**：除基础矩形/文字外，将原散落于 `encode.blood` 的圆角裁剪几何与 `stroke`/`tri` 绘制辅助下沉至此，使 `encode.cp` 保持在 1,500 行内 |
| `pkg/ui/gpu/render_queue.blood` (+ `render_plan/*.blood`) | 252 (+352) | `packages/@cap/ui/src/gpu/renderQueue.cp` | ✅ 完成 | 781 | 129.3% (合 `render_plan`) | **偏差说明**：合并了 Blood `pkg/ui/render_plan/{contract,plan}.blood`（352 LOC）的两层渲染 DAG 与 `ImageId.external` 租约追踪 `LeaseTracker`，按合计基线 604 LOC 为 129.3% |
| `pkg/ui/gpu/encode.blood` | 2,271 | `gpu/encodePrimitives.cp` (1,186) + `gpu/encode.cp` (794) + `gpu/index.cp` (10) | ✅ 完成 | 1,990 | 87.6% | 按单文件 ≤1,500 行拆为 2 子模块，严格对等（87.6%） |
| **小计 (Style + GPU)** | **4,841** | `packages/@cap/ui/src/{style,gpu/*}.cp` | ✅ 完成 | **5,094** | **105.2%** | **子系统总计 105.2% 精准落入 80%–120% 区间** |

### 2.2 虚拟列表、文本内核与单行编辑 (`slab/fenwick`, `text/`, `field/`)

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/slab/fenwick.blood` | 351 | `packages/@cap/ui/src/slab/fenwick.cp` | ✅ 完成 | 417 | 118.8% | 1:1 对等（`Pt64`、`Fenwick`、粘性锚点 `VList`） |
| `pkg/ui/text/{edit_core,measure_cache,metrics,slide,soft_breaks}.blood` | 825 | `text/editCore.cp` (335) + `measureCache.cp` (352) + `softBreaks.cp` (204) + `index.cp` (6) | ✅ 完成 | 897 | 108.7% | 1:1 对等（复用 `cap:unicode` 码点/UAX #29/CJK Kinsoku 软换行） |
| `pkg/ui/field/{field,host,input,layout,offsets}.blood` | 1,034 | `field/offsets.cp` (466) + `textField.cp` (762) + `index.cp` (5) | ✅ 完成 | 1,233 | 119.2% | 1:1 对等（UAX #9 BiDi 偏移、IME 预编辑+UTF-16 光标、750ms 撤销重做栈、密码脱敏） |
| **小计 (Fenwick + Text + Field)** | **2,210** | `packages/@cap/ui/src/{slab/fenwick,text/*,field/*}.cp` | ✅ 完成 | **2,547** | **115.2%** | **子系统总计 115.2% 精准落入 80%–120% 区间** |

### 2.3 四阶段 Retained Slab、布局与动效轨 (`slab/` + `motion/`)

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/slab/slab.blood` | 1,178 | `packages/@cap/ui/src/slab/slab.cp` | ✅ 完成 | 1,473 | 125.0% | **偏差 +25.0%**：显式实现 Strict-RAII `ManagedVec` 热帧零重分配复用池、稳定键索引与安全 `deinit()` 生命周期管理 |
| `pkg/ui/slab/layout.blood` | 1,333 | `packages/@cap/ui/src/slab/layout.cp` | ✅ 完成 | 1,499 | 112.5% | 1:1 对等；内置 `TaffyLayoutBridge` **直接复用 `packages/taffy` (`TaffyTree`)** 处理 Flexbox/Grid + 9-slot 缓存与 `VList` 粘性头 |
| `pkg/ui/slab/{memo,memo_layout}.blood` | 900 | `packages/@cap/ui/src/slab/memo.cp` (+ `slab/index.cp` 11) | ✅ 完成 | 1,100 | 122.2% | **偏差 +22.2%**：完整保留 `MemoBook` 脏位跳过与 1/64-pt 亚像素平移复用，额外包含显式 `Allocator` 注入与 RAII 清理代码 |
| `pkg/ui/slab/motion.blood` | 1,345 | `packages/@cap/ui/src/slab/motion.cp` | ✅ 完成 | 1,489 | 110.7% | 1:1 对等（直接复用 `@cap/motion` 闭式弹簧、退场幽灵与 `MotionTrace`） |
| `pkg/ui/motion/{book,morph,size,style,track}.blood` | 1,389 | `motion/track.cp` (732) + `book.cp` (270) + `morph.cp` (521) + `index.cp` (18) | ✅ 完成 | 1,541 | 110.9% | 1:1 对等（基于 `@cap/motion`，含 `SpringBook` 回滚与 `MorphSession` 热重载事务） |
| **小计 (Slab + Motion)** | **6,145** | `packages/@cap/ui/src/{slab/*,motion/*}.cp` | ✅ 完成 | **7,102** | **115.6%** | **子系统总计 115.6% 精准落入 80%–120% 区间** |

### 2.4 声明式视图、无头宿主与布局审计 (`view/`, `host/`, `inspect/`)

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/view.blood` | 3,554 | `view/events.cp` (1,123) + `node.cp` (1,215) + `builder.cp` (1,482) + `index.cp` (6) | ✅ 完成 | 3,826 | 107.7% | 按单文件 ≤1,500 行拆为 3 模块，1:1 完整对等 |
| `pkg/ui/host/{abi,layout,text}.blood` | 2,162 | `host/outlineText.cp` (1,391) + `fakeShell.cp` (1,382) + `index.cp` (5) | ✅ 完成 | 2,778 | 128.5% | **偏差 +28.5%**：包含完整无头 `HeadlessScene<Msg>` 驱动、`HostText` 折行省略缓存 `SpanCache`、`HostMemo` 及显式 `@c` 宿主 ABI 结构定义 |
| `pkg/ui/inspect/{audit,layout_lint,tape,test}.blood` | 2,645 | `inspect/tape.cp` (291) + `audit.cp` (869) + `layoutLint.cp` (1,487) + `index.cp` (6) | ✅ 完成 | 2,653 | 100.3% | **100.3% 极致对等**（全部 9 类 `AuditKind` + 18 类 `LayoutRule` + WCAG 2.1 对比度 + 布局不变式） |
| **小计 (View + Host + Inspect)** | **8,361** | `packages/@cap/ui/src/{view/*,host/*,inspect/*}.cp` | ✅ 完成 | **9,257** | **110.7%** | **子系统总计 110.7% 精准落入 80%–120% 区间** |

### 2.5 完整 25 件控件库 (`kit/`) + CP 独有 `@agent/a2ui` 原生渲染器

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/kit/{button,checkbox,controls,radio,segments_choice,slider,switch}.blood` | 817 | `packages/@cap/ui/src/kit/controls.cp` | ✅ 完成 | 945 | 115.7% | 7 个输入控件 1:1 完整对等（`slider`/`switch` 复用 `@cap/motion`） |
| `pkg/ui/kit/{dialog,drawer,menu,popover,tooltip}.blood` | 926 | `packages/@cap/ui/src/kit/overlays.cp` | ✅ 完成 | 846 | 91.4% | 5 个浮层/菜单控件 1:1 完整对等（含状态机与首字母跳转） |
| `pkg/ui/kit/{accordion,card,divider,select,surface,tabs}.blood` | 526 | `packages/@cap/ui/src/kit/navigation.cp` | ✅ 完成 | 1,081 | 205.5% | **偏差 +105.5%**：承载全部 25 控件共享的 `KitTree` 布局与 GPU `FrameBuffers` 编码器 + WCAG AA 对比度计算内核，避免在各控件文件重复编码 |
| `pkg/ui/kit/{avatar,badge,feedback,progress,rolling_number,skeleton,toast}.blood` | 911 | `packages/@cap/ui/src/kit/feedback.cp` (+ `kit/index.cp` 11) | ✅ 完成 | 914 | 100.3% | 7 个状态/反馈控件 100.3% 对等（`rolling_number` 直接复用 `@cap/motion` Odometer） |
| **小计 (Kit 25 控件)** | **3,180** | `packages/@cap/ui/src/kit/*.cp` | ✅ 完成 | **3,786** | **119.1%** | **25 件控件总计 119.1% 精准落入 80%–120% 区间** |
| *(CP 原生扩展 — 对接 `@agent/a2ui` v1.0)* | — | `packages/@cap/ui/src/a2uiRenderer.cp` (1,184) + `index.cp` (30) | ✅ 完成 | **1,214** | N/A | 复用 `packages/@agent/a2ui` 协议与 DataModel 双向绑定，直出 `@cap/ui` GPU 帧与 `UserAction` 闭环 |

### 2.6 Phase 1 总计对比

| 统计维度 | Blood 非测试 LOC | CP 实测非测试 LOC | 对等比例 |
| :--- | ---: | ---: | :---: |
| **Blood 直接移植部分（`@cap/motion` + `@cap/ui` 全部 5 大子系统）** | **26,016** | **29,133** | **112.0%** |
| **CP 原生扩展（`@agent/a2ui` 渲染器 + 统一入口 `index.cp`）** | — | **1,214** | N/A |
| **Phase 1 总交付代码量（49 个 `.cp` 源文件，单文件均 ≤1,499 行）** | — | **30,347** | **全量 Strict-RAII 0 违规 / 0 泄漏** |

---

## 三、Phase 2：原生 GPU 宿主 (`@cap/ui-host`) + 窗口/路由/无障碍/2D画布/令牌（已完成）

### 3.1 独立原生宿主包：`packages/@cap/ui-host` ← Blood C/ObjC/H 宿主 ABI

| Blood 参考来源 | CP 目标文件 | 状态 | CP / C 实测 LOC | 重点升级与说明 |
| :--- | :--- | :---: | ---: | :--- |
| `ui_host_abi.h` + `ui_host_abi_gen.h` + `mac/ui_types.h` + `ui_host_table.h` | `packages/@cap/ui-host/native/include/{cap_ui_host,cap_ui_types,cap_ui_host_table}.h` | ✅ 完成 | 640 (C/H) | 完整 43 符号跨平台扁平 C ABI + 16 槽位 ABA-safe 代际窗口表 |
| `pkg/ui/linux/{shell,wayland,x11,text}_linux.c` | `packages/@cap/ui-host/native/linux/cap_ui_host_linux.c` + `prebuilt/linux-x86_64/libcp_ui_host.so` (**72.8 KB**) | ✅ 完成 | 2,221 (C) + 101 (sh) | **两项超越 Blood 的 Linux 关键修复**：① 补齐 Wayland `zwp_text_input_manager_v3` CJK 输入法；② 补齐 Wayland + X11/XCB 横向滚动；内置 FreeType2+HarfBuzz+Fontconfig 真实排版、两层六带离屏 RGBA 合成器、像素回读与 **64 槽位 `ImageId.external` 外部纹理（赋能 `CapSurf`/`CapEDA`/`CapBIM`）**；另备齐 `build_macos.sh`（Metal）与 `build_windows.sh`（D3D12） |
| *(CP Strict-RAII FFI 包装与外部纹理桥)* | `packages/@cap/ui-host/src/{_consts,_sys,_bridge,host,externalSurface,index}.cp` | ✅ 完成 | 1,591 (CP) | `_`-prefix 严格隔离 FFI，公开 `NativeHostWindow` & `ExternalSurfaceBridge` Strict-RAII 0 违规 |

### 3.2 `@cap/ui` 窗口运行时、事件路由、无障碍、2D 矢量画布与令牌 (`window/`, `routing/`, `a11y`, `canvas`, `tokens/`)

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/window/caps.blood` | 288 | `packages/@cap/ui/src/window/caps.cp` | ✅ 完成 | 407 | 141.3% | **偏差 +41.3%**：新增与 `host.Capabilities` 双向互操作、冲突自检与审计辅助 |
| `pkg/ui/window/{display,live_box,surface}.blood` | 548 | `packages/@cap/ui/src/window/display.cp` | ✅ 完成 | 792 | 144.5% | **偏差 +44.5%**：合并 3 文件并包含 64B `WindowDisplayMetrics` 安全区、`SurfaceMode`、`LiveBoxTracker` 与零分配 `resolveTris` |
| `pkg/ui/window/reserve.blood` | 735 | `packages/@cap/ui/src/window/reserve.cp` | ✅ 完成 | 1,057 | 143.8% | **偏差 +43.8%**：显式 `Allocator` 注入、几何增长/裁剪 `WindowSidecarCaps` 与 `AccessReserveSlab`/`RoutingReserveSlab` Strict-RAII 封装 |
| `pkg/ui/window/core.blood` | 1,585 | `window/core.cp` (618) + `window/coreEvents.cp` (1,083) | ✅ 完成 | 1,701 | 107.3% | 按单文件 ≤1,500 行拆为 2 子模块，严格对等（107.3%） |
| `pkg/ui/window/{shell,run}.blood` | 1,649 | `window/shell.cp` (1,190) + `window/run.cp` (472) + `window/index.cp` (80) | ✅ 完成 | 1,742 | 105.6% | 1:1 完整对等（零 `anyopaque` `WindowHostVTable` 可直插 `@cap/ui-host`） |
| **小计 (`window/`)** | **4,805** | `packages/@cap/ui/src/window/*.cp` | ✅ 完成 | **5,699** | **118.6%** | **子系统总计 118.6% 精准落入 80%–120% 区间** |
| `pkg/ui/routing/authority.blood` | 759 | `packages/@cap/ui/src/routing/authority.cp` | ✅ 完成 | 1,295 | 170.6% | **偏差 +70.6%**：同时纳入 `pkg/ui/authority/{authority,contract,picking}.blood` 关键拾取/遮挡契约，消除重复循环依赖 |
| `pkg/ui/routing/ephemera.blood` | 993 | `packages/@cap/ui/src/routing/ephemera.cp` | ✅ 完成 | 1,186 | 119.4% | 1:1 对等（悬停/焦点/IME/弹层栈与焦点恢复） |
| `pkg/ui/routing/overscroll.blood` | 636 | `packages/@cap/ui/src/routing/overscroll.cp` | ✅ 完成 | 529 | 83.2% | 1:1 对等（直接复用 `@cap/motion` 闭式弹簧实现双轴橡皮筋/EdgeEffect） |
| `pkg/ui/routing/projection.blood` | 1,544 | `routing/projection.cp` (940) + `projectionHit.cp` (645) | ✅ 完成 | 1,585 | 102.7% | 按单文件 ≤1,500 行拆为 2 子模块，极致对等（102.7%） |
| `pkg/ui/routing/routes.blood` | 1,106 | `routing/routes.cp` (1,312) + `routing/index.cp` (12) | ✅ 完成 | 1,324 | 119.7% | 1:1 对等（指针/滚轮/键盘/IME/拖拽全路径分发） |
| **小计 (`routing/`)** | **5,038** | `packages/@cap/ui/src/routing/*.cp` | ✅ 完成 | **5,919** | **117.5%** | **子系统总计 117.5% 精准落入 80%–120% 区间** |
| `pkg/ui/a11y.blood` | 1,507 | `a11y.cp` (731) + `a11yTree.cp` (864) | ✅ 完成 | 1,595 | 105.8% | 按单文件 ≤1,500 行拆为 2 文件，105.8% 对等（14 角色+6 标志+AX/UIA/AT-SPI 增量 diff） |
| `pkg/ui/canvas.blood` | 792 | `packages/@cap/ui/src/canvas.cp` | ✅ 完成 | 718 | 90.7% | 1:1 对等（**复用 `cap:gfx.triangulate`** 耳切三角化 → `TriInst`/`StrokeInst`） |
| `pkg/ui/tokens/*.blood` (含 `bidi.blood` 630L) | 3,725 (非 bidi 3,095) | `tokens/types.cp` (949) + `theme.cp` (546) + `richText.cp` (1,222) + `index.cp` (9) | ✅ 完成 | 2,726 | 88.1% (非 bidi) / 73.2% (全量) | **偏差说明（复用零重复）**：① `lib/bidi` 为 WebDriver BiDi，UAX #9 双向算法直接委托给 Phase 1 已实现的 `field/offsets.cp`（零重复表）；② `Pt64` 复用 `slab/fenwick.cp`；③ WCAG 2.1 复用 `cap:color.Wcag`，SIMD 显示宽度复用 `cap:unicode` |
| **小计 (A11y + Canvas + Tokens)** | **5,394** (非 bidi) / **6,024** (全量) | `a11y*.cp` + `canvas.cp` + `tokens/*.cp` | ✅ 完成 | **5,039** | **93.4%** (83.6% 全量) | **完全落入 80%–120% 对等区间** |
| **Phase 2 CP 移植合计** | **15,237** (非 bidi) / **15,867** (全量) | `window/*` + `routing/*` + `a11y*` + `canvas` + `tokens/*` | ✅ 完成 | **16,657** | **109.3%** (105.0% 全量) | **Phase 1+2 纯 CP 累计 48,607 LOC（`@cap/motion` 1,347 + `@cap/ui` 45,669 + `@cap/ui-host` 1,591），全部 Strict-RAII 0 违规** |

---

## 四、Phase 3：真实 Vulkan 1.3 SPIR-V 管线 + 帧步进/多窗口 App/多行编辑器/桌面集成/嵌入式 GPU 终端（已完成 — v1.0.0 全量收官）

### 4.1 `@cap/ui-host` v0.2.0 — 真实 Vulkan 1.3 + SPIR-V 硬件渲染升级

| 组件 | 路径 | 状态 | 实测规模 | 说明 |
| :--- | :--- | :---: | ---: | :--- |
| **GLSL 450 → SPIR-V Shaders** | `packages/@cap/ui-host/native/linux/shaders/{quad,image}.{vert,frag}` → `shaders_spv.h` | ✅ 完成 | 4 SPIR-V 模块 | `glslangValidator -V` 编译内嵌：圆角/超椭圆 SDF + 线性渐变 + 毛玻璃 + `ClipRect` + `sampler2D` 外部纹理 |
| **Vulkan 1.3 原生渲染器** | `packages/@cap/ui-host/native/linux/vulkan_linux.{h,c}` + `prebuilt/linux-x86_64/libcp_ui_host.so` | ✅ 完成 | **130 KB / 45 符号** | `dlopen("libvulkan.so.1")` 动态加载（零第三方 `wgpu-native` 二进制膨胀，无 ICD 无缝回退 CPU）；实测 Mesa Lavapipe Vulkan 1.3 离屏 `VkImage` 渲染与 `vkCmdCopyImageToBuffer` 像素回读 0 泄漏 |
| **CP 安全包装更新** | `packages/@cap/ui-host/src/{_consts,_sys,_bridge,host,externalSurface,index}.cp` | ✅ 完成 | 1,632 CP LOC | 新增 `UI_CAP_VULKAN_GPU`、`hasVulkanGpu()`、`isVulkanActive()`、`gpuDeviceName(alloc)`，Strict-RAII 0 违规 |

### 4.2 `@cap/ui` v1.0.0 — `runtime/`、`app/`、`editor/`、`desktop/` 与完整 `terminal/`

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/{step,step_host,menu,memo,rev,choice,live_box,overscroll,reserve,app,ui}.blood` | 7,217 | `src/runtime/{helpers,menu,stepCore,stepLayout,stepPaint,stepInput,stepPost,index}.cp` | ✅ 完成 | **7,189** | **99.6%** | **99.6% 极致对等**（8 文件均 ≤1,346 行，4 阶段帧步进+级联菜单+顶层门面） |
| `pkg/ui/{app/*,session/*,handoff/*,doc/*,editor,desktop/*}.blood` | 5,914 | `src/app/*` (3,261) + `src/editor/*` (1,655) + `src/desktop/*` (1,808) | ✅ 完成 | **6,724** | **113.7%** | 1:1 完整对等（多窗口 `AppRunner` + BUI1 `Handoff` + O(log N) 多行 `SharedDocument` 编辑器 + 内存压力/暗色监听/凭据契约；最大文件 991 行） |
| `pkg/ui/terminal/{theme,input,links,shell_hooks,transport,workspaces,session}.blood` | 8,745 | `src/terminal/{theme,input,links,shellHooks,transport,workspaces,sessionState,sessionParser,sessionCore,sessionSelection}.cp` | ✅ 完成 | **10,322** | **118.0%** | 1:1 完整对等（VT500/CSI/OSC/DCS/滚动回流/CJK宽字符、Kitty CSI u/SGR 1006、OSC-8/URL、OSC-133、兼容 `caphostd` 的 `CaphostdRelayTransport`、分屏工作区） |
| `pkg/ui/terminal/{cell_art,glyph_raster,kitty_transfer,kitty_media,render}.blood` | 8,171 | `src/terminal/{cellArt,glyphRaster,kittyTransfer,kittyMediaCore,kittyMediaPlace,kittyMediaAnim,renderCore,renderDraw,renderOverlay,index}.cp` | ✅ 完成 | **9,500** | **116.3%** | 1:1 完整对等（复用 `cap:base64`/`cap:zlib`/`cap:image`/`cap:fs`/`tokens/types.cp`，像素对齐制表符/方块/盲文/Powerline、4x4 字形图集、完整 Kitty 图形协议与 120 FPS GPU 渲染器） |
| **Phase 3 CP 移植合计** | **30,047** | `runtime/` + `app/` + `editor/` + `desktop/` + `terminal/` | ✅ 完成 | **33,735** | **112.3%** | **全部 4 大子系统严格落入 99.6%–118.0% 对等区间** |

---

## 五、Phase 4：全端伴生壳补齐 — Android + iOS + Web WASM（已完成 — `@cap/ui` v1.1.0 / `@cap/ui-host` v0.3.0 六端大一统）

### 5.1 纯 CP 平台驱动层（`packages/@cap/ui/src/{android,ios,web}/`）

| Blood 源文件 | Blood 非测试 LOC | CP 目标文件 | 状态 | CP 实测 LOC | 比例 | 偏差说明（>20% 必填） |
| :--- | ---: | :--- | :---: | ---: | :---: | :--- |
| `pkg/ui/android/{android,access,editor,view}.blood` | 1,256 | `src/android/{android,access,editor,view,index}.cp` | ✅ 完成 | **1,415** | **112.7%** | 1:1 完整对等（`AndroidSurface`、安全区/软键盘、TalkBack 投影、IME/UTF-16 同步、预测性返回手势、状态快照） |
| `pkg/ui/ios/surface.blood` | 528 | `src/ios/{surface,index}.cp` | ✅ 完成 | **628** | **118.9%** | 1:1 完整对等（`IosSurface`、刘海/安全区、`EV_SELECT` UTF-16、VoiceOver、`UITextField` 镜像、FNV-1a 快照） |
| `pkg/ui/web/surface.blood` | 1,017 | `src/web/{surface,index}.cp` | ✅ 完成 | **1,204** | **118.4%** | 1:1 完整对等（零导入 wasm32 12-plane `WebFrameHeader`、Portal/A11y 投影、DOM 编辑器桥，经 `abi_check.js` 验证 0 ABI 漂移） |
| **Phase 4 CP 移植合计** | **2,801** | `android/` + `ios/` + `web/` | ✅ 完成 | **3,247** | **115.9%** | **三端全部严格落入 112.7%–118.9% 对等区间，Strict-RAII 0 违规** |

### 5.2 移动端 & 浏览器原生宿主层（`packages/@cap/ui-host/{native/android,native/ios,web}/`）

| 平台宿主 | 路径 | 状态 | 实测规模 | 说明与验证 |
| :--- | :--- | :---: | ---: | :--- |
| **Android NDK + Vulkan 1.1 + Java** | `packages/@cap/ui-host/native/android/`（`CapAndroidApp.h`、`host/` 17 文件、6 GLSL Shader、`java/org/caplang/ui/{CapView,CapEditor,CapAccessibility}.java`、`build_android.sh`） | ✅ 完成 | 28 文件 | 全部 6 组 GLSL Shader 通过 `/usr/bin/glslangValidator -V` 编译验证；完整 Vulkan 1.1 + JNI 文字/Emoji 图集 + TalkBack + IME |
| **iOS UIKit + Metal** | `packages/@cap/ui-host/native/ios/`（`CapViewController.{h,m}`、`CapIosApp.h`、`build_ios.sh`） | ✅ 完成 | 721 ObjC/H + 85 sh | 复用 macOS Metal 渲染核（`CAMetalLayer` + `CADisplayLink` + `UITextFieldDelegate` + VoiceOver） |
| **Web WASM + Canvas/DOM JS** | `packages/@cap/ui-host/web/`（`abi`, `abi_check`, `window`, `host`, `render`, `editor`, `trap` `.js` + `README.md`） | ✅ 完成 | 4,111 JS LOC | 对接 `cap build --wasm=lib`（`cap_web_*`）；`node/bun abi_check.js` 实跑 **0 ABI 漂移 PASS** |

---

## 六、全量总计（Phase 1–4 — 六端统一 `@cap/ui` v1.1.0 + `@cap/ui-host` v0.3.0 + `@cap/motion` v0.1.0）

| 包 / 统计维度 | 文件数 | Blood 非测试 LOC | CP 实测 LOC | 对等比例 | Strict-RAII & 实测状态 |
| :--- | ---: | ---: | ---: | :---: | :--- |
| **`@cap/motion` v0.1.0**（独立沉淀物理动效包） | 6 `.cp` | 1,279 | **1,347** | **105.3%** | 0 违规 / 0 泄漏 |
| **`@cap/ui` v1.1.0**（Blood 移植全部 15 大子系统：桌面+Android+iOS+Web） | 113 `.cp` | 73,452 (非 bidi) / 74,082 (全量) | **81,427** | **110.9%** (109.9% 全量) | 全部单文件 ≤1,499 行 / 0 违规 / 0 泄漏 |
| **`@cap/ui` CP 原生扩展**（`a2uiRenderer.cp` + `index.cp`） | 2 `.cp` | — | **1,237** | N/A | 原生 `@agent/a2ui` v1.0 GPU 渲染闭环 |
| **`@cap/ui-host` v0.3.0**（六端原生/WASM 宿主） | 6 `.cp` + Linux/macOS/Win/Android/iOS/Web 原生壳 | Blood 六端宿主 | **1,632 CP + ~11K C/ObjC/Java/JS/GLSL** | — | Linux 真 Vulkan 1.3 + 4 SPIR-V + Wayland CJK IME + 横向滚动 + `ExternalSurfaceBridge`；Android 6 Shader + iOS Metal + Web 0 漂移 JS |
| **全生态六端 GPU UI 总交付** | **127 `.cp` + 六端原生壳** | — | **85,643 CP LOC** | **Blood 移植部分 110.8%** | **20/20 模块化测试全绿、0 泄漏、10/10 CI 门禁 PASS** |

> 平台二进制备注：Linux `x86_64`（`libcp_ui_host.so` 130 KB，真 Vulkan 1.3 + SPIR-V）与 Web JS 宿主已在本机直接实跑验真；macOS（Metal `.dylib`）、Windows（D3D12 `.dll`）、Android（NDK `.so` + Java）与 iOS（UIKit + Metal `.xcframework`）全套源码与构建脚本均已落盘在 `packages/@cap/ui-host/native/`，在对应目标平台执行构建脚本即可一键产出二进制。

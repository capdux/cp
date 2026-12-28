# CP 原生桌面 GPU UI 架构设计 (`@cap/ui` / `@cap/ui-host` / `@cap/motion`)

> **状态**: 正式立项（Phase 1 启动）  
> **上游参考基准**: `_ref/blood` (`anomalyco/blood`, **MIT License**, commit `302a713fa5f2`)  
> **核心原则**: 做厚不做薄（80%–120% 功能与行数对等，偏差超 20% 必须在 [`MODULE_MAP.md`](./MODULE_MAP.md) 逐项说明）；100% Pure Safe CP Strict-RAII（零手动堆、`zig{}=0`、`var=0`、`anyopaque=0`）；优先复用 CP 现有成熟生态库，杜绝重复造轮子；文件头强制标注上游来源。

---

## 一、 全生态 UI 命名与四端分层矩阵

为彻底隔离 Web/DOM、终端 TUI 与桌面 GPU UI 命名空间，CP 全生态统一采用以下 4 个正交包域：

| 包名 | 所在仓库/路径 | 渲染目标 | 核心定位与复用关系 |
| :--- | :--- | :--- | :--- |
| **`@cap/motion`** | `cp/packages/@cap/motion` | 全端通用（零 OS 依赖） | **沉淀独立可安装包**：1:1 移植自 Blood `pkg/motion`（1,287 LOC），提供闭式弹簧物理、全套缓动曲线、滚动数字里程表与编排流；供 `@cap/ui`、`CapSurf`、`@cappage/ui`、`CapEDA`、`CapBIM` 复用 |
| **`@cap/ui-host`** | `cp/packages/@cap/ui-host` | 原生 GPU 窗口（Metal / D3D12 / Vulkan-wgpu） | **底层薄宿主（Phase 2）**：基于 Blood MIT C/ObjC 宿主层封装（`_`-prefix FFI + 预编译库，同 `@cap/opentui` 模式），**同时作为 `@cap/ui` 与 `CapSurf` 的共享原生窗口与 GPU 合成底座** |
| **`@cap/ui`** | `cp/packages/@cap/ui` | 桌面端原生 GPU UI | **纯 CP Strict-RAII 原生 UI 框架**：Retained 4 阶段 Slab 引擎 + `taffy` 布局 + `parley`/`skrifa` 排版 + `@cap/motion` 弹簧动效 + 25 件 `kit` 控件 + `FakeShell`/`Tape`/`LayoutLint` 无头测试 + `@agent/a2ui` 原生渲染器 |
| **`@cap/opentui`** | `cp/packages/@cap/opentui` | 终端 TUI | 已有原生终端界面库 |
| **`@cappage/ui`** | `cappage/packages/ui` | Web / DOM / `CapSurf` | 前端 Web UI 组件库（替代历史 `@wiajs/ui`，与 `@cap/ui` 零冲突） |

---

## 二、 架构分层与 CP 现有生态复用策略（杜绝重复造轮子）

Blood `pkg/ui` 共有 **78,501 LOC** 生产 `.blood` 代码（不含 143,983 LOC 测试）与 **90,524 LOC** C/ObjC/H 宿主层。因为 Blood 白手起家，不得不在 `pkg/ui` 内部重复实现双向文字、布局、字体光栅化与终端解析；而 CP 生态已拥有工业级现成底座，我们的复用与沉淀策略如下：

```mermaid
flowchart TB
    subgraph Apps["上层旗舰与生态应用"]
        CapCode["CapCode 桌面端 (对标 Rune)"]
        CapSurf["CapSurf 桌面浏览器外壳 + 网页视口"]
        CapChat["CapChat / CapClaw 托盘 & HUD 悬浮窗"]
        CapCad["CapEDA / CapBIM 2D/3D 原生视口外壳"]
    end

    subgraph Proto["统一生成式 UI 与设计系统协议"]
        A2UI["@agent/a2ui v1.0 + Express DSL"]
        Tokens["Design Tokens / Theme"]
    end

    subgraph CapUI["@cap/ui (100% Pure Safe CP Strict-RAII)"]
        Kit["kit/ (25 控件) + field/ (文本编辑) + a2uiRenderer"]
        View["view/ (声明式 Builder) + routing/ + a11y"]
        Slab["slab/ (4 阶段 Retained Slab + Fenwick VList + Memo)"]
        MotionTrack["motion/ (动画轨/尺寸变形) ← @cap/motion"]
        GpuEnc["gpu/ (2 层 6 带 @repr(C) 帧编码器 + 外部纹理槽)"]
        Headless["host/ (FakeShell/OutlineText) + inspect/ (Tape/Audit/LayoutLint)"]
    end

    subgraph Reuse["复用 CP 现有生产级生态库"]
        Taffy["packages/taffy (CSS Flexbox/Grid/Subgrid)"]
        Parley["packages/parley + skrifa + read-fonts"]
        StdLibs["cap:col / cap:color / cap:unicode / cap:bidi / cap:gfx / cap:conc / cap:verify"]
    end

    subgraph Host["@cap/ui-host (Phase 2 — 薄 C/ObjC GPU 宿主)"]
        ABI["ui_host_abi.h (扁平 C ABI + ImageId.external)"]
        Mac["mac/ Metal + AppKit"]
        Win["win/ D3D12 + DirectWrite + UIA"]
        Linux["linux/ Vulkan(wgpu) + Wayland(含 text-input-v3 CJK IME)/XCB"]
    end

    Apps --> A2UI
    Apps --> Kit
    A2UI --> Kit
    Kit --> View --> Slab --> GpuEnc
    Slab --> Taffy
    Slab --> MotionTrack
    View --> Parley
    CapUI --> StdLibs
    GpuEnc --> ABI
    CapSurf -. "零拷贝外部纹理 / DisplayList 加速" .-> ABI
    GpuEnc --> Headless
    ABI --> Mac & Win & Linux
```

### 生态库复用明细（避免重复实现）
1. **动画物理沉淀 → `packages/@cap/motion`**（独立可安装包）：1:1 完整迁入 Blood `pkg/motion`（1,287 LOC），消除所有项目各自手写缓动与弹簧。
2. **布局核心复用 → `packages/taffy`**：`slab/layout.cp` 将 `SlabNode` 样式映射至 `taffy` 工业级 Flexbox/Grid/Subgrid 求解器，同时完整保留 Blood 的 Fenwick 虚拟列表（`VList`）、滚动容器与 `memo_layout` 缓存语义。
3. **文字与双向排版复用 → `lib/unicode` + `lib/bidi` + `packages/parley` + `packages/skrifa`**：`tokens/bidi` 与字形测量/光栅化直接调用 CP 现有库，不在 `@cap/ui` 内重复实现 Unicode/BiDi 查表与字体解析。
4. **颜色与矢量辅助复用 → `lib/color` + `lib/gfx`**：色彩空间转换、sRGB/Linear/OKLCH 混合复用 `cap:color`。
5. **AI 生成式界面复用 → `packages/@agent/a2ui`**：`@cap/ui` 内置 `a2uiRenderer.cp`，直接将 A2UI v1.0 组件树与 DataModel 渲染为 Retained Slab 节点并回传 UserAction。
6. **并发与属性/模型验证复用 → `cap:conc` + `cap:verify` + `cap:test`**：无头测试与布局不变式直接接入 CP 原生 `ChoiceTape` / `DeterministicScheduler`。

---

## 三、 核心技术设计要点

### 1. 扁平 `@repr(C)` 两层六带 GPU 帧编码 ABI (`src/gpu/`)
- 与 Blood `gpu/abi.blood` & `ui_host_abi.h` 保持字段级与语义级对齐：
  - **两层渲染**：`Base`（主画布）+ `Overlay`（弹层/菜单/Tooltip/Toast/HUD）；
  - **六类图元带（固定绘制序）**：`Quad`（纯色/渐变/圆角/Squircle/毛玻璃 `QUAD_GLASS` & `QUAD_FROST`）→ `Tri`（矢量三角形网格）→ `Image`（纹理贴图，含 **`ImageId.external`** 供 `CapSurf` / `CapEDA` / `CapBIM` 零拷贝挂接外部 GPU Surface）→ `Stroke`（抗锯齿描边/矢量路径）→ `Icon`（SDF/矢量图标）→ `Glyph`（亚像素文字图集）；
  - **紧凑裁剪索引表（`ClipIndex`）**：所有图元通过 16-bit `clip_id` 引用嵌套圆角矩形裁剪栈，单次上传 GPU。

### 2. 四阶段 Retained Slab 帧引擎与暖帧零堆分配 (`src/slab/`)
- **Phase A（Build & Reconcile）**：声明式 `View` Builder 写入/复用稳定键（`NodeKey`）对应的 `SlabNode`，暖帧复用现有槽位容量（零额外堆分配）；
- **Phase B（Layout & Memo）**：通过脏位掩码（`DirtyFlags`）跳过未变更子树，变更子树交由 `taffy` + `FenwickTree`（`O(log N)` 变高虚拟列表）求解；
- **Phase C（Motion & Retarget）**：由 `@cap/motion` 闭式弹簧与 `MotionTrack` 推进位姿/尺寸/透明度，支持飞行中保留 `(x, v)` 无缝重定向及退场残影（Exit Ghost）；
- **Phase D（Encode & Audit）**：编码为扁平 `GpuFrame`，可同步交由 `inspect/audit.cp` & `inspect/layoutLint.cp` 检查文字截断、越界溢出与可访问性违规。

### 3. 无头确定性测试闭环 (`src/host/` + `src/inspect/`)
- `FakeShell` + `OutlineText` + `EventTape` 允许在不打开真实 OS 窗口的 Linux CI 环境中，完整驱动多帧布局、点击/输入/快捷键、弹簧推进、焦点切换与像素级/边界级溢出审计（`auditFramePanes`）。

---

## 四、 分期演进路线

| 阶段 | 目标与交付范围 | 验收标准 |
| :--- | :--- | :--- |
| **Phase 1（当前立即执行）** | 1. 独立沉淀 **`@cap/motion`**（100% 1:1 完整移植 `pkg/motion`）；<br>2. 落地 **`@cap/ui` 纯 CP 无头全栈核心**：`style`、`gpu/` 完整两层六带编码器、`slab/`（Fenwick + Retained Slab + `taffy` 桥接 + Memo + Motion）、`motion/` 动画轨、`text/` + `field/` 文本编辑器、`view/` 声明式构建器、`host/`（`FakeShell`/`OutlineText`）、`inspect/`（`Tape`/`Audit`/`LayoutLint`）、`kit/` **全部 25 个控件**、`a2uiRenderer`（对接 `@agent/a2ui`）。 | 1. 全量 100% Pure Safe CP Strict-RAII **0 违规**；<br>2. 对照 `MODULE_MAP.md` 满足 80%–120% 行数对等（复用库/拆分偏差逐条说明）；<br>3. `cap test -m` 全绿、0 字节内存泄漏；<br>4. 登记 `packages/registry.json`，10/10 CI 门禁 PASS。 |
| **Phase 2（原生 GPU 窗口与 CapSurf 加速）** | 封装 Blood MIT C/ObjC 宿主层为 **`@cap/ui-host`**（macOS Metal + Windows D3D12 + Linux Vulkan/`wgpu-native`），**优先补齐 Linux Wayland `text-input-unstable-v3`（CJK 输入法）与横向滚动**；同步为 `CapSurf` 提供共享原生窗口 + `ImageId.external` 硬件合成通道。 | Linux/macOS 真窗口 120 FPS Demo 跑通（中文输入、毛玻璃、外部纹理贴图、无头截图回归）。 |
| **Phase 3（旗舰落地）** | 吸收 `pkg/ui/terminal/`（复用 `caphostd` Headless VT Snapshot）+ `window/` + `routing/` + `a11y` + `app/runner`，交付 **CapCode 原生 GPU 桌面端（对标 Rune）**、**CapSurf 原生浏览器壳** 与 **CapChat 悬浮 HUD**。 | CapCode / CapSurf 桌面壳实机流畅运行，RSS < 25 MB（纯 `@cap/ui` 工具）。 |

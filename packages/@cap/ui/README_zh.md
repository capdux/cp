# @cap/ui

100% 纯 Safe CP（Strict-RAII 零手动堆、零 FFI、零 `unsafe`）原生桌面 GPU UI 框架，移植自 Blood `pkg/ui`（MIT，`anomalyco/blood`，commit `302a713fa5f2`），并内置 CP 独有的 **`@agent/a2ui` v1.0 原生 GPU 渲染器**。

## 核心模块

- **样式与两层六带 GPU 帧编码 ABI**（`src/style.cp`、`src/gpu/`）：`@c struct` 扁平图元带（`Quad` 含毛玻璃/渐变/Squircle、`Tri`、`Image` 含 `ImageId.external` 外部纹理槽、`Stroke`、`Icon`、`Glyph`）与 `ClipIndex` 紧凑裁剪表。
- **四阶段 Retained Slab 引擎与动效**（`src/slab/`、`src/motion/`、`src/view/`）：`FenwickTree` 变高虚拟列表、增量布局缓存、基于 `@cap/motion` 的闭式弹簧与无头 `FakeShell` / `Tape` / `LayoutLint`。
- **文本内核与单行编辑器**（`src/text/`、`src/field/`）：UTF-8 光标偏移、撤销/重做栈、IME 预编辑与密码掩码。
- **全部 25 件生产级 `kit` 控件**（`src/kit/`）：
  - **交互控件（`controls.cp`）**：`button`、`iconButton`、`checkbox`、`radioRow`/`radioGroup`、`segments`/`segmentsOf`、`field`、`slider`、`switchControl`/`switchCompact`（复用 `@cap/motion` 闭式弹簧与位姿时钟）。
  - **浮层与菜单（`overlays.cp`）**：`dialogBegin`/`dialogEnd`、`drawerBegin`/`drawerEnd`、`popoverBegin`/`popoverEnd`、`tooltipWith`（含悬停延迟/热冷却 FSM）、`menuWith`（含键盘导航与首字母联想 FSM）。
  - **导航与容器（`navigation.cp`）**：`KitTree`（声明式树 + 确定性布局 + GPU `FrameBuffers` 编码）、`dividerH`/`dividerV`/`dividerOriented`、`sectionHeading`、`cardBegin`/`panelBegin`、`cardTonedBegin`/`cardTitledBegin`、`accordionBegin`/`accordionSectionBegin`（64 位无分配 FSM）、`select`、`menu`、`tabs`。
  - **反馈与数据展示（`feedback.cp`）**：`avatarInitials`/`avatarImage`、`badge`/`kbd`、`callout`、`toast`、`emptyState`、`tooltip`、`progressBar`/`meter`/`spinner`、`rollingNumber`（直连 `@cap/motion` `Odometer` 滚轮）、`skeleton`/`skeletonLines`、`ToastQueue` 与 `toastStack`。
- **CP 原生 `@agent/a2ui` v1.0 GPU 渲染桥**（`src/a2uiRenderer.cp`）：直接消费 `@agent/a2ui` v1.0 JSONL 流、`SurfaceGroupModel`、`DataModel` `@path` 响应式绑定、`NodeResolver` 动态模板与 `ActionDispatcher`，渲染为 `@cap/ui` 控件树与 GPU `FrameBuffers`，并完整支持双向数据回写与 `userAction` 回环派发。

## 许可协议

MIT（基于 `anomalyco/blood` `pkg/ui` commit `302a713fa5f2` 移植）。

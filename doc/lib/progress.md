# `cap:progress` — 无闪烁分层终端实时进度条与节点树

> 源码：[lib/progress/index.cp](file:///data/dev/cp/lib/progress/index.cp)  
> 定位：线程安全、无闪烁的分层终端进度条与子任务节点树标准库，支持原子计数更新、多级进度汇总、缓冲区渲染及 RAII 生命周期管理。

## 核心导出

### 常量与配置
- `MAX_NAME_LEN` (`120`)：单个进度节点名称最大字节长度。
- `MAX_NODES` (`64`)：单棵进度树最大并发活跃节点槽位数。
- `ProgressOptions`：根进度条名称、预估总量与渲染配置项。

### 核心类型
- `ProgressNode`：分层子任务节点句柄，提供：
  - `ProgressNode.none()` — 空操作占位节点；
  - `start(name, estimated_total): ProgressNode` — 创建子进度节点；
  - `setCompleted(completed_items)`、`completeOne()`、`setEstimatedTotal(total)`、`increaseEstimatedTotal(delta)`、`setName(name)`；
  - `completed(): u32`、`estimatedTotal(): u32`、`percent(): u8`、`end(*_)`（及 RAII `~init` 自动结束）。
- `ProgressBar`：根进度条控制器，提供：
  - `ProgressBar.start(allocator, opts): ProgressBar!`、`startChild(name, estimated_total): ProgressNode`；
  - `setCompleted`、`completeOne`、`setEstimatedTotal`、`increaseEstimatedTotal`、`setName`；
  - `completed()`、`estimatedTotal()`、`percent()`、`activeCount(): usize`、`render(buf: []u8): usize`、`end(*_)`。
- 便捷入口：`startProgress(allocator: std.mem.Allocator, opts: ProgressOptions): ProgressBar!`。

## 最小示例

```typescript
import { startProgress, ProgressOptions } from "cap:progress";

pub fn runWithProgress(alloc: std.mem.Allocator) !void {
    let bar = startProgress(alloc, ProgressOptions { root_name: "Build", estimated_total_items: 10 })?;
    defer bar.end();

    let sub = bar.startChild("Compile", 3);
    sub.completeOne();
    sub.end();
    bar.completeOne();
}
```

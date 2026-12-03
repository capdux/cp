> [English](./README.md) | [中文](./README.zh-CN.md) | [AI Agent 速查卡](./README_AGENT.md)

# taffy

纯 CP 1:1 移植自 [DioxusLabs/taffy](https://github.com/DioxusLabs/taffy) 的高性能无 GC CSS 布局引擎，完整覆盖 **Block**、**Flexbox**、**CSS Grid**、**CSS Table** 与 **Float** 布局算法（20 个模块 / 26.4k 行 / 5,889 行 W3C 规范与 ASCII 注释 / 111 处 `@[Copy, Clone, PartialEq, Eq, Debug, Hash]` 派生宏 / 68 项 CSS `from_css` 解析器 / 10 项树抽象 Trait / 71 组官方夹具像素级对拍全绿）。

## 安装

```bash
cap add taffy
```

## 快速上手

```cp
import { TaffyTree, Style, AvailableSpace, parseDisplay } from "taffy";

fn main()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let st = Style.default();
    st.display = try parseDisplay("flex");
    const child = try tree.newLeaf(Style.default());
    const root = try tree.newWithChildren(st, &[child]);

    try tree.computeLayout(root, .{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.definite(200.0),
    });
    const lay = try tree.layout(root);
    std.debug.print("root: {d:.1}x{d:.1}\n", .{ lay.size.width, lay.size.height });
}
```

## 核心模块拓扑

- **五大布局引擎**：`block.cp`、`flexbox.cp`、`grid.cp`、`table.cp`、`float.cp`、`compute.cp`、`round.cp`
- **样式与 CSS 解析**：`style.cp`、`compact_length.cp`（64-bit NaN-boxing）、`sizing_keyword.cp`、`style_traits.cp`、`style_helpers.cp`、`style_parse.cp`（68 项 CSS 值解析器）
- **树抽象、缓存与运算符 Trait**：`tree.cp`（`TaffyTree`）、`store.cp`（9-slot 缓存）、`traits.cp`（10 项 Trait）、`geometry.cp`、`ops.cp`（10 泛型运算符 Trait + 71 `impl` + 65 `@cfg`）

## 完整参考

详见 [`doc/lib/taffy.md`](../../doc/lib/taffy.md) 与 [`src/index.d.cp`](./src/index.d.cp)。

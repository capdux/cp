# `taffy` — 纯 CP CSS 布局引擎参考手册

> **安装包名**：`taffy`（别名 `@cap/taffy`）  
> **源码路径**：`packages/taffy/src/`（20 个模块 / 26,391 行 / 5,889 行 W3C 规范与 ASCII 注释 / 111 处 `@[Copy, Clone, PartialEq, Eq, Debug, Hash]` 派生宏）  
> **上游对标**：`crates.io:taffy`（[DioxusLabs/taffy](https://github.com/DioxusLabs/taffy)，MIT）

---

## 1. 架构与模块清单

| 模块文件 | 核心职责 |
|---|---|
| `index.cp` | 统一公开导出入口 |
| `geometry.cp` | `Point`、`Size`、`Rect`、`Line`、`AvailableSpace`、`AbstractAxis`、`AbsoluteAxis`、`MinMax`、`FloatInsets` |
| `compact_length.cp` | 64-bit NaN-boxing 紧凑长度表示（`CompactLength`：`length`/`percent`/`auto`/`minContent`/`maxContent`/`fitContentPx`/`fitContentPercent`/`fr`/`calc`） |
| `sizing_keyword.cp` | `MinTrackSizingFunction`、`MaxTrackSizingFunction`、`TrackSizingFunction`、`NonRepeatedTrackSizingFunction`、`GridTrackRepetition` |
| `style.cp` | 全套 CSS 样式结构（`Style`、`Display`、`Position`、`BoxSizing`、`Overflow`、`FlexDirection`、`FlexWrap`、`AlignItems`、`JustifyContent`、`GridPlacement`、`Dimension`、`LengthPercentage`、`LengthPercentageAuto`，33 处派生宏） |
| `style_traits.cp` | 8 套零开销样式访问 Trait + `StyleView` |
| `style_helpers.cp` | 10 项便捷构造 Trait + 30 个 `impl`（`length`/`percent`/`auto`/`fr`/`line`/`span`/`minmax` 等） |
| `style_parse.cp` | 68 项全套 CSS `from_css` 解析器（`parseDisplay`、`parsePosition`、`parseFlexDirection`、`parseDimension`、`parseLengthPercentage`、`parseGridTrackSize` 等） |
| `store.cp` | 节点存储与 9-slot 高速布局缓存（`Cache`、`NodeStore`） |
| `tree.cp` | `TaffyTree` 完整节点树 API（`newLeaf`/`newWithChildren`/`setStyle`/`computeLayout`/`layout`/`printTree`） |
| `traits.cp` | 10 项树抽象 Trait（`TraversePartialTree`、`TraverseTree`、`LayoutPartialTree`、`LayoutContainingBlock`、`CacheTree`、`RoundTree`、`PrintTree`、`LayoutFlexboxContainer`、`LayoutGridContainer`、`LayoutBlockContainer`）、`roundLayoutTree`、`formatLayoutTree` |
| `ops.cp` | 10 个 `@cfg` 特性开关 + 10 项泛型/标准运算符 Trait（`From<T>`/`Add<Rhs>`/`Sub<Rhs>`/`Mul<Rhs>`/`Div<Rhs>` 等）+ 71 个 `impl` 块 + 65 处 `@cfg(...)` 门控 |
| `block.cp` | W3C CSS Block 块级布局（外边距折叠、内联/块混合、浮动协同） |
| `float.cp` | W3C CSS Float 浮动上下文（`FloatContext`、基于零开销 `.iter().position()`/`.iter().find()`） |
| `flexbox.cp` | W3C CSS Flexible Box Level 1 完整算法 |
| `grid.cp` | W3C CSS Grid Layout Level 1 完整算法（隐式网格、自动放置、轨道尺寸求解、对齐） |
| `table.cp` | CSS Table 布局算法 |
| `compute.cp` | 统一布局调度分发（`computeRootLayout`/`computeCachedLayout`/`computeLeafLayout`） |
| `round.cp` | 像素网格舍入（`roundLayout`） |

---

## 2. 快速使用示例

```cp
import {
    TaffyTree,
    Style,
    AvailableSpace,
    Display,
    CompactLength,
    parseDisplay,
    parseFlexDirection,
} from "taffy";

fn main()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let root_style = Style.default();
    root_style.display = try parseDisplay("flex");
    root_style.flex_direction = try parseFlexDirection("row");

    const leaf1 = try tree.newLeaf(Style.default());
    const leaf2 = try tree.newLeaf(Style.default());
    const root = try tree.newWithChildren(root_style, &[leaf1, leaf2]);

    try tree.computeLayout(root, .{
        width: AvailableSpace.definite(600.0),
        height: AvailableSpace.definite(300.0),
    });

    const lay = try tree.layout(root);
    const cl = CompactLength.length(24.0);
    std.debug.print("size={d:.1}x{d:.1} cl_eq={}\n", .{
        lay.size.width, lay.size.height, cl.eq(cl.clone()),
    });
}
```

---

## 3. 回归测试套件

- `cap test -m cap/test/testPkgTaffy.cp` — 核心 Block / Flexbox / Grid 回归
- `cap test -m cap/test/testPkgTaffyDeep.cp` — 深度嵌套、缓存与复杂属性回归
- `cap test -m cap/test/testPkgTaffyFixturesParity.cp` — 71 组官方夹具像素级对拍
- `cap test -m cap/test/testPkgTaffyOpsAndParse.cp` — 68 项 CSS 解析器、`ops.cp`、派生宏与 `FloatContext` 专项验证

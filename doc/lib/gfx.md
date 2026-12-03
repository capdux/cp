# CP 标准库：图形渲染、字体排版、计算几何与游戏引擎基础套件手册 (`cap:gfx`)

> 定位：纯 CP 零 C 依赖图形/字体/GPU 纹理/色彩/计算几何/碰撞检测/噪声/四元数/ECS/寻路/3D 资产解析统一标准库。

## 一、 架构总览

`cap:gfx` 将原本分散在根目录的 25 个纯 CP 图形与游戏引擎基础小模块统一收敛至 `lib/gfx/`，通过 `lib/gfx/index.cp` 提供零符号冲突的统一导出（`import { ... } from "cap:gfx"` 与 `import cap from "cap"; cap.gfx.*`）。

- **统一 2D 向量类型 (`Vec2`)**：`bezier.cp` 与 `gjk.cp` 共享同一 `Vec2` 结构体（含 `add`/`sub`/`scale`/`neg`/`dot`/`cross`/`lenSq`/`len`/`dist`/`lerp`/`normalize`/`perp`），支持贝塞尔曲线几何与 GJK/SAT 凸包碰撞检测无缝互操作。
- **零外部依赖、零 Bun 资产冲突**：全部为纯 CP 零分配或显式 Allocator 确定性实现。

---

## 二、 模块清单与核心 API 摘要

| 子模块文件 | 原目录 | 核心导出符号与职责 |
| :--- | :--- | :--- |
| `lib/gfx/ttf.cp` | `lib/ttf` | `SfntFlavor`, `SfntOffsetTable`, `SfntTableRecord`, `TtfHeadMetrics`, `TtcHeader`, `TtfHheaMetrics`, `TtfHorizontalMetrics`, `TtfOs2Metrics`, `TtfNameRecord`, `parseTtcHeader`, `getTtcFontOffset`, `parseSfntHeaderAt`, `parseSfntHeader`, `SfntTableIter`, `findSfntTableSimd`, `findSfntTable`, `findSfntTableAt`, `parseTtfHead`, `parseTtfNumGlyphs`, `parseTtfHhea`, `parseTtfHmtx`, `parseTtfOs2`, `lookupCmapFormat4`, `lookupCmapFormat12`, `lookupCmapGlyph`, `findTtfNameRecord`, `calcSfntChecksumSimd`, `calcSfntChecksum`, `computeTtfTableChecksum`（对标 `RazrFalcon/ttf-parser` MIT/Apache-2.0 加固：TTC 集合、cmap Format 4/12 全 Unicode、SIMD 校验和/扫描；测试：`cap/test/testGfxTtfRustRefSuite.cp`） |
| `lib/gfx/woff2.cp` | `lib/woff2` | `Woff2Header`, `Woff2TableEntry`, `decodeUIntBase128`, `isWoff2`, `parseWoff2Header`, `Woff2TableIter`（W3C WOFF2 字体头与表目录解析） |
| `lib/gfx/eot.cp` | `lib/eot` | `EotHeader`, `isEot`, `parseEot` 等（Microsoft Embedded OpenType `.eot` 字体解析） |
| `lib/gfx/bdf.cp` | `lib/bdf` | `BdfHeader`, `BdfGlyph`, `parseBdfHeader`, `BdfGlyphIter` 等（Adobe BDF 2.1/2.2 点阵字体解析） |
| `lib/gfx/pcf.cp` | `lib/pcf` | `PcfHeader`, `PcfTableEntry`, `parsePcfHeader`, `PcfTableIter` 等（X11 Portable Compiled Format `.pcf` 字体解析） |
| `lib/gfx/psf.cp` | `lib/psf` | `PsfHeader`, `PsfVersion`, `parsePsfHeader`, `psfGlyphBitmap` 等（Linux Console PSF1/PSF2 点阵字体解析） |
| `lib/gfx/dds.cp` | `lib/dds` | `DdsHeader`, `DdsPixelFormat`, `DdsHeaderDx10`, `parseDds` 等（DirectDraw Surface DDS GPU 纹理容器解析） |
| `lib/gfx/ktx.cp` | `lib/ktx` | `Ktx1Header`, `Ktx2Header`, `Ktx2LevelIndex`, `parseKtx1`, `parseKtx2` 等（Khronos KTX 1.1 / KTX2 GPU 纹理容器解析） |
| `lib/gfx/icc.cp` | `lib/icc` | `IccHeader`, `IccTagEntry`, `parseIccHeader`, `IccTagIter` 等（ICC 色彩配置文件解析） |
| `lib/gfx/bezier.cp` | `lib/bezier` | `Vec2`, `BBox2`, `QuadBezier`, `CubicBezier` 等（2D 二次/三次贝塞尔曲线求值、切线、细分、包围盒与弧长） |
| `lib/gfx/earcut.cp` | `lib/earcut` | `EARCUT_MAX_ITERATIONS`, `Point2D`, `TriangleIdx`, `PolyBounds2D`, `simdPolyBounds2d`/`scalarPolyBounds2d`, `signedArea`, `polygonArea`, `isConvex`, `pointInTriangle`, `pointInPolygon`, `triangulate`, `triangulateWithHoles`, `triangulationTotalArea`（对标 `donbright/earcutr` ISC 加固：带孔桥接消孔、NaN/Inf/退化/重复顶点防死循环与 4-lane `@Vector(4, f64)` SIMD AABB；测试：`cap/test/testGfxGeomRustRefSuite.cp`） |
| `lib/gfx/gjk.cp` | `lib/gjk` | `GJK_MAX_ITERATIONS`, `SatContact`, `GjkResult`, `simdGjkSupportIndex`/`scalarGjkSupportIndex`, `polygonCentroid`, `translatePolygon`, `polygonSupport`, `minkowskiSupport`, `gjkIntersects`, `satCollide`, `circlePolygonCollide`（对标 `dimforge/parry` Apache-2.0 加固：NaN/Inf/零方向/退化单纯形防死循环、对称性保证与 4-lane `@Vector(4, f64)` SIMD 支撑顶点检索；测试：`cap/test/testGfxGeomRustRefSuite.cp`） |
| `lib/gfx/perlin.cp` | `lib/perlin` | `PerlinNoise`, `perlin2d`, `perlin3d`, `fbm2d` 等（Perlin 程序化噪声与分形布朗运动） |
| `lib/gfx/quat.cp` | `lib/quat` | `Vec3`, `EulerAngles`, `Mat3`, `Quat`（3D 单位四元数旋转、欧拉角/矩阵互转与 SLERP 球面插值） |
| `lib/gfx/ecs.cp` | `lib/ecs` | `EcsError`, `Entity`, `World` 等（稀疏集 Sparse-Set Entity Component System） |
| `lib/gfx/astar.cp` | `lib/astar` | `GridPos`, `AstarResult`, `AstarWorkspace`, `manhattanHeuristic`, `octileHeuristic`, `astarFindPath`, `hasLineOfSight`（零分配 2D 网格 A* 寻路） |
| `lib/gfx/pathfinding.cp` | `lib/pathfinding` | `PathError`, `HeuristicKind`, `GridCoord`, `PathResult`, `GridMap`（动态 2D 网格地图、A* 搜索与 Dijkstra 距离场） |
| `lib/gfx/gltf.cp` | `lib/gltf` | `GlbHeader`, `GlbChunk`, `parseGlbHeader`, `GlbChunkIter` 等（glTF 2.0 / GLB 3D 资产容器解析） |
| `lib/gfx/fbx.cp` | `lib/fbx` | `FbxHeader`, `FbxNodeHeader`, `parseFbxHeader` 等（Autodesk FBX 7100-7700 二进制 3D 资产解析） |
| `lib/gfx/bvh.cp` | `lib/bvh` | `BvhHeader`, `BvhJoint`, `parseBvh` 等（Biovision Hierarchy BVH 骨骼动作捕捉解析） |
| `lib/gfx/dae.cp` | `lib/dae` | `DaeAsset`, `DaeGeometry`, `DaeFloatArray`, `DaeSceneNode`, `DaeStats`, `isCollada`, `parseDaeAsset`, `summarizeDae` 等（零分配 Khronos COLLADA 1.4/1.5 3D 资产 XML 解析） |
| `lib/gfx/usd.cp` | `lib/usd` | `UsdFormat`, `UsdcBootstrap`, `UsdcSection`, `UsdaHeader`, `detectUsdFormat`, `parseUsdcBootstrap`, `findUsdcSection`, `parseUsdaHeader` 等（零分配 Pixar OpenUSD `.usdc`/`.usda`/`.usdz` 解析） |
| `lib/gfx/vrml.cp` | `lib/vrml` | `VrmlFlavor`, `VrmlHeader`, `VrmlToken`, `VrmlNode`, `VrmlStats`, `VrmlLexer`, `VrmlNodeIter`, `summarizeVrml` 等（零分配 VRML97 & Classic X3D 场景解析） |
| `lib/gfx/x3d.cp` | `lib/x3d` | `X3dHeader`, `X3dMeta`, `X3dNode`, `X3dStats`, `isX3d`, `parseX3dHeader`, `X3dNodeIter`, `summarizeX3d` 等（零分配 Web3D X3D 3.x/4.0 XML 场景解析） |
| `lib/gfx/noise.cp` | `lib/noise` | `NoiseError`, `FractalConfig`, `NoiseGen`（确定性 2D/3D Perlin、fBm、Ridged、Worley 噪声与高度图网格生成） |
| `lib/gfx/raster2d.cp` | 新增内置 | `RasterError`, `ColorRgba`, `ClipRect`, `BlendMode`, `Point2F`, `QuadSegment`, `Canvas2D`, `GlyphBitmap`, `GlyphOutline`, `extractTtfGlyphOutline`, `extractTtfSimpleGlyphOutline`, `GlyphRasterizer`, `ShapedGlyph`, `ShapedRun`, `TextMetrics`, `WrappedLine`, `WrappedText`, `KernPair`, `TextShaper`（2D 软光栅画布、16 层 Clip 栈、6 种混合模式、TrueType 复合字形轮廓提取与文本换行排版） |
| `lib/gfx/raster2d_adv.cp` | 新增内置 | `SpreadMethod`, `GradientStop`, `LinearGradient`, `RadialGradient`, `ConicGradient`, `BrushKind`, `Brush`, `fillRectWithBrush`, `PathCmdKind`, `PathCmd`, `Path2D`, `FillRule`, `fillPath`, `fillPathWithBrush`, `LineCap`, `LineJoin`, `StrokeStyle`, `strokePath`, `strokePathWithBrush`, `BoxShadowStyle`, `drawBoxShadow`（线性/径向/锥形渐变笔刷、4x AA 矢量路径填充、虚线描边与高斯模糊盒阴影） |

---

## 三、 使用示例

```typescript
import {
    Vec2,
    CubicBezier,
    gjkIntersects,
    Quat,
    Vec3,
    PerlinNoise,
    GridMap,
} from "cap:gfx";

pub fn demoGfx() {
    // 1. 贝塞尔曲线与 GJK 碰撞共享同一 Vec2
    const curve = CubicBezier {
        p0: Vec2 { x: 0.0, y: 0.0 },
        p1: Vec2 { x: 1.0, y: 2.0 },
        p2: Vec2 { x: 3.0, y: 2.0 },
        p3: Vec2 { x: 4.0, y: 0.0 },
    };
    const mid = curve.eval(0.5);

    // 2. 四元数 3D 旋转
    const q = Quat.fromAxisAngle(Vec3 { x: 0.0, y: 1.0, z: 0.0 }, 1.5707963267948966);
    const v = q.rotateVec3(Vec3 { x: 1.0, y: 0.0, z: 0.0 });

    * = mid;
    * = v;
}
```

---

## 四、 2D 矢量光栅化、高级笔刷与文本排版引擎 (`raster2d.cp` / `raster2d_adv.cp`)

### 1. `Canvas2D`、16 层裁剪栈、混合模式与 TrueType 文本排版 (`lib/gfx/raster2d.cp`)

- **色彩、裁剪与混合模式**：
  - `ColorRgba`：`rgba(r, g, b, a)` / `rgb(r, g, b)` / `black()` / `white()` / `transparent()`；
  - `ClipRect`：`ClipRect.init(x, y, w, h)`；
  - `BlendMode`（6 种 W3C Compositing & Blending 模式）：`Normal`、`Multiply`、`Screen`、`Overlay`、`Darken`、`Lighten`。
- **2D 光栅画布 `Canvas2D`**：
  - 生命周期与像素访问：`Canvas2D.init(alloc, width, height): Canvas2D ! RasterError`、`deinit()`、`bytes(): []const u8`、`pixel(x, y): ColorRgba`、`clear(color)`、`blendPixel(x, y, color, coverage)`；
  - **16 层 Clip 栈与混合状态**：`setClip(x, y, w, h)`、`resetClip()`、`pushClip(rect): bool`（与当前栈顶裁剪矩形求交并压栈，最多 16 层）、`popClip(): bool`、`clipDepth(): usize`、`setBlendMode(mode)`、`getBlendMode(): BlendMode`；
  - **抗锯齿基础绘制**：`fillRect`、`fillRoundedRect`、`strokeRect`、`drawLineAA`（Xiaolin Wu 抗锯齿线段）、`fillCircleAA`、`fillPolygonAA(points, color)`、`blitAlphaMask(dst_x, dst_y, mask_w, mask_h, mask, color)`。
- **TrueType 复合字形与 `TextShaper`**：
  - 轮廓提取与光栅化：`Point2F`、`QuadSegment`、`GlyphOutline`（`init`/`deinit`/`addLine`/`addQuad`）、`extractTtfGlyphOutline(alloc, ttf_data, glyph_id)`（递归支持 TrueType 简单与复合字形组件仿射变换）、`extractTtfSimpleGlyphOutline(...)`、`GlyphBitmap`、`GlyphRasterizer`（`rasterizeOutline`、`rasterizeTtfGlyph`、`rasterizeFallbackGlyph`）；
  - 文本塑形与自动换行：`TextShaper`（`init(alloc)`、`initWithTtf(alloc, ttf_data)`、`deinit()`、`addKerning(left, right, adjustment_em)`、`shapeText(alloc, text, font_size): ShapedRun ! RasterError`、`measureText(text, font_size): TextMetrics`、`wrapText(alloc, text, max_width, font_size): WrappedText ! RasterError`（支持空白、连字符 `'-'`、CJK 字符边界、显式 `\n` 及超长词字符级回退换行）、`drawText(...)`），配套输出类型 `ShapedGlyph`、`ShapedRun`、`TextMetrics`、`WrappedLine`、`WrappedText`、`KernPair`。

### 2. 渐变笔刷、`Path2D` 4x AA 填充、描边与高斯盒阴影 (`lib/gfx/raster2d_adv.cp`)

| 类别 | 核心类型与函数签名 | 说明 |
| :--- | :--- | :--- |
| **渐变与笔刷** | `SpreadMethod`、`GradientStop.init(offset, color)`、`LinearGradient.init(...)`、`RadialGradient.init(...)`、`ConicGradient.init(...)`、`BrushKind`、`Brush`（`solidColor`/`linearGradient`/`radialGradient`/`conicGradient`/`sample(x, y)`）、`fillRectWithBrush(canvas, x, y, w, h, brush)` | 支持纯色与线性/径向/锥形渐变色标采样及 Pad/Reflect/Repeat 延展模式 |
| **矢量路径与 4x AA 填充** | `PathCmdKind`、`PathCmd`、`Path2D`（`init`/`deinit`/`clear`/`moveTo`/`lineTo`/`quadTo`/`cubicTo`/`closePath`/`rect`/`roundedRect`）、`FillRule`（`NonZero` / `EvenOdd`）、`fillPath(canvas, path, rule, color)`、`fillPathWithBrush(canvas, path, rule, brush)` | 自适应二次/三次贝塞尔曲线展平 + 4x 垂直超采样抗锯齿扫描线填充 |
| **矢量描边** | `LineCap`（`Butt`/`Round`/`Square`）、`LineJoin`（`Miter`/`Round`/`Bevel`）、`StrokeStyle`（`line_width`/`line_cap`/`line_join`/`miter_limit`/`dash_pattern`/`dash_offset`）、`strokePath(canvas, path, style, color)`、`strokePathWithBrush(canvas, path, style, brush)` | 完整路径轮廓扩展、尖角限制与虚线模式分段描边 |
| **高斯模糊盒阴影** | `BoxShadowStyle`（`offset_x`/`offset_y`/`blur_radius`/`spread_radius`/`border_radius`/`color`）、`drawBoxShadow(canvas, x, y, w, h, style)` | 基于圆角矩形有向距离场（SDF）覆盖率与可分离 1D 水平/垂直高斯卷积的 CSS 风格盒阴影 |

### 3. CP 使用示例

```cp
const std = @import("std");
import {
    Canvas2D, ClipRect, BlendMode, ColorRgba,
    Path2D, FillRule, StrokeStyle, LineCap, LineJoin,
    GradientStop, LinearGradient, Brush, SpreadMethod,
    BoxShadowStyle, fillPathWithBrush, strokePath, drawBoxShadow,
    TextShaper,
} from "cap:gfx";

pub fn demoRaster2d()! {
    const alloc = std.heap.page_allocator;
    let canvas = Canvas2D.init(alloc, 320, 200)?;
    defer canvas.deinit();
    canvas.clear(ColorRgba.white());

    // 1. 高斯模糊盒阴影 + Clip 栈 + 混合模式
    drawBoxShadow(&canvas, 32.0, 28.0, 240.0, 120.0, BoxShadowStyle{
        offset_x: 0.0, offset_y: 6.0, blur_radius: 12.0,
        border_radius: 12.0, color: ColorRgba.rgba(0, 0, 0, 96),
    })?;
    _ = canvas.pushClip(ClipRect.init(16, 16, 288, 168));
    canvas.setBlendMode(BlendMode.Multiply);

    // 2. 线性渐变填充 Path2D 与虚线描边
    let path = Path2D.init();
    defer path.deinit(alloc);
    path.roundedRect(alloc, 32.0, 28.0, 240.0, 120.0, 12.0)?;

    const stops: [2]GradientStop = [
        GradientStop.init(0.0, ColorRgba.rgb(66, 133, 244)),
        GradientStop.init(1.0, ColorRgba.rgb(52, 168, 83)),
    ];
    const brush = Brush.linearGradient(LinearGradient.init(32.0, 28.0, 272.0, 148.0, stops[0..], SpreadMethod.Pad));
    fillPathWithBrush(&canvas, &path, FillRule.NonZero, &brush)?;

    let st = StrokeStyle.init(2.0);
    st.line_cap = LineCap.Round;
    st.line_join = LineJoin.Round;
    strokePath(&canvas, &path, st, ColorRgba.rgb(25, 25, 25))?;
    _ = canvas.popClip();

    // 3. 文本自动换行
    let shaper = TextShaper.init(alloc);
    defer shaper.deinit();
    let wrapped = shaper.wrapText(alloc, "Hello CP 2D 光栅与自动换行引擎", 180.0, 14.0)?;
    defer wrapped.deinit(alloc);
}
```

---

## 收敛子模块深度文档

- [astar.md](gfx/astar.md)
- [bdf.md](gfx/bdf.md)
- [bezier.md](gfx/bezier.md)
- [bvh.md](gfx/bvh.md)
- [dae.md](gfx/dae.md)
- [dds.md](gfx/dds.md)
- [earcut.md](gfx/earcut.md)
- [ecs.md](gfx/ecs.md)
- [eot.md](gfx/eot.md)
- [fbx.md](gfx/fbx.md)
- [gjk.md](gfx/gjk.md)
- [gltf.md](gfx/gltf.md)
- [icc.md](gfx/icc.md)
- [ktx.md](gfx/ktx.md)
- [noise.md](gfx/noise.md)
- [pathfinding.md](gfx/pathfinding.md)
- [pcf.md](gfx/pcf.md)
- [perlin.md](gfx/perlin.md)
- [psf.md](gfx/psf.md)
- [quat.md](gfx/quat.md)
- [ttf.md](gfx/ttf.md)
- [usd.md](gfx/usd.md)
- [vrml.md](gfx/vrml.md)
- [woff2.md](gfx/woff2.md)
- [x3d.md](gfx/x3d.md)


### 十四、RGBA Blit 合成与扩展矢量路径（2026-12-03 增量同步）
- **`Canvas2D` 图像块合成**（`lib/gfx/raster2d.cp`）：
  - `blitRgba(dst_x, dst_y, src_pixels, src_w, src_h)`：1:1 Alpha 预乘/混合模式贴图；
  - `blitScaledRgba(dst_x, dst_y, dst_w, dst_h, src_pixels, src_w, src_h)`：缩放贴图合成；
  - `blitSubScaledRgba(dst_x, dst_y, dst_w, dst_h, src_pixels, src_w, src_h, src_x, src_y, sub_w, sub_h)`：精灵图/子矩形裁切缩放合成。
- **`Path2D` 扩展与画刷遮罩**（`lib/gfx/raster2d_adv.cp`）：
  - `Path2D.roundedRect4(x, y, w, h, tl, tr, br, bl)`：四角独立半径圆角矩形路径；
  - `Path2D.ellipse(cx, cy, rx, ry)`：椭圆闭合路径；
  - `Path2D.parseSvgPath(alloc, d, offset_x, offset_y, scale_x, scale_y)`：解析 SVG `d` 路径指令（`M/m/L/l/H/h/V/v/Q/q/C/c/A/a/Z/z`）；
  - `blitAlphaMaskWithBrush(canvas, dst_x, dst_y, mask_w, mask_h, mask, brush)`：以单通道 Alpha 遮罩驱动任意渐变/纯色画刷合成。

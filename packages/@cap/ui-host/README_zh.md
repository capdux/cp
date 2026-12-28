# `@cap/ui-host`

面向 `@cap/ui`、`CapSurf`、`CapEDA` 与 `CapBIM` 的跨平台原生 GPU 窗口与合成宿主包（MIT 许可，基于 `anomalyco/blood` commit `302a713fa5f2` 演进）。

## 核心能力

- **ABA 安全代数句柄表**：16 槽借用计数窗口表（`(gen << 32) | (slot + 1)`），彻底杜绝过期句柄复用。
- **Linux 原生宿主（`prebuilt/linux-x86_64/libcp_ui_host.so`）**：
  - 支持 **Wayland** / **X11 (XCB)** 实时显示探测与确定性 **Headless 离屏 RGBA8888** 渲染（`UI_WINDOW_HEADLESS_DAEMON`）。
  - 补齐 **Wayland `zwp_text_input_manager_v3` CJK 输入法支持**（`UI_EV_PREEDIT`、`UI_EV_COMMIT` + `UI_COMMIT_COMPOSED` 标志与光标矩形同步）。
  - 补齐 **Wayland (`WL_POINTER_AXIS_HORIZONTAL_SCROLL`) 与 X11/XCB（按钮 6/7）水平滚动支持**（`UI_EV_SCROLL` `a`/`b` 1/16 pt 定点增量）。
  - 完整 **2 层（Base + Overlay）× 6 带** 合成器，支持 `QuadInst`（圆角/超椭圆 SDF、渐变、毛玻璃模糊）、`TriInst`、`ImageInst`（含 `ImageId.external` 外部纹理槽）、`StrokeInst`、`TextRun` 与 `ClipRect` 裁剪，并提供 `readbackRgba` 像素回读。
  - 真实 **FreeType2 + HarfBuzz + Fontconfig** 文本测量、塑形与字形光栅化。
- **外部表面桥接（`ExternalSurfaceBridge`）**：提供 64 个 RGBA8888/BGRA8888 外部纹理槽（`UI_IMAGE_EXTERNAL | slot`），供 `CapSurf` 网页视口零拷贝合成进 `@cap/ui` 窗口。
- **Strict-RAII 纯安全 CP 封装**：`NativeHostWindow`、`ExternalSurfaceBridge`、`HostReadback`、`HostBytes`、`HostGlyphs` 全量自动 `~init()` 析构，零手动释放、零泄漏。

## 构建原生库

```bash
bash packages/@cap/ui-host/native/build_linux.sh
# macOS / Windows 交叉构建脚本：
# bash packages/@cap/ui-host/native/build_macos.sh
# bash packages/@cap/ui-host/native/build_windows.sh
```

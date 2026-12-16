# `@cap/edge-tts`

纯 CP 实现的 Microsoft Edge Neural TTS WebSocket 协议库（替代 `node-edge-tts` v1.2.12）。

- **零 C/FFI 依赖**：100% 纯 CP，零 `anyopaque`，确定性内存管理。
- **XML 转义与 SSML 构建**：`escapeXml` 完整转义 `&`、`<`、`>`、`"`、`'`，`buildSsml` 生成标准 `<speak><voice><prosody>` 文档。
- **精确 WebSocket 文本帧**：`buildSpeechConfigFrame` 与 `buildSsmlRequestFrame` 生成标准 CRLF 分隔的 `Path:speech.config` 与 `Path:ssml` 线协议帧。
- **真实 `Sec-MS-GEC` 令牌计算**：`computeSecMsGec` 通过 `cap:crypto` 的 `sha256Raw` 对 5 分钟向下取整的 Windows FileTime（100ns tick）拼接客户端令牌计算 64 位大写十六进制 SHA-256。
- **零拷贝二进制音频分帧**：`parseBinaryAudioFrame` 解析大端 2 字节头部长度与 `Path:audio` 头，零拷贝返回 MP3/Opus 音频切片；`isTurnEndFrame` 检测 `Path:turn.end`。

## 许可证

MIT

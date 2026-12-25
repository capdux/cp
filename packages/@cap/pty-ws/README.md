# `@cap/pty-ws`

Pure-CP Strict-RAII WebSocket PTY protocol, stream multiplexer, and Persistent PTY v9 environment layer.

## Modules

- **`src/ptySocket.cp`**: RFC 6455 WebSocket handshake & frame codec (`PtyWsProtocol`), PTY stream multiplexer with cursor/replay & backpressure (`PtyStreamMultiplexer`), `PersistentPtyHandoffCoordinator`, and `/api/rpc/:rpcID/:method` dispatcher (`RpcMethodDispatcher`).
- **`src/environmentPty.cp`**: Environment path parsing (`parseEnvPath`, `resolvePrefixedPath`), `MemoryFsDriver` with symlink-loop protection, Persistent PTY v9 binary framing (`encodeDaemonFrame`, `DaemonFrameDecoder`, `encodeBinaryOutputFrame`, `decodeBinaryOutputFrame`), `PersistentPtyService`, `InstanceState`, and `WorkspaceProviderRegistry`.
- **`src/index.cp`**: Unified zero-conflict re-export of both modules.

## Usage

```cp
import {
    PtyWsProtocol,
    PtyStreamMultiplexer,
    PersistentPtyService,
    MemoryFsDriver,
} from "@cap/pty-ws";
```

## Testing

```bash
cap test cap/test/testCapPtyWs.cp
```

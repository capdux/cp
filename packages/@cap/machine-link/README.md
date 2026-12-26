# `@cap/machine-link` (v0.2.0)

Pure-CP Strict-RAII cross-machine control plane, Orca-grade X25519 Relay splice & disconnect ring buffer, fail-closed RPC caller admission matrix, `pty-bridge-v1` live daemon handover protocol, signed one-time file tickets, and loopback SSRF-guarded preview tunnel router for Dux / Capdux Container edge nodes.

## Features

- **Cross-Machine Pairing & Heartbeat (`index.cp`)**: `MachineLinkManager` (`Direct`, `Relay`, `Iroh`, `Dux`), HMAC-SHA256 pairing handshake, remote workspace mounts (`isPathWithinRoot`, `hasPathTraversal`, `parseMachinePath`), `MachineFileTicketService`, and SSRF-guarded `BrowserTunnelRouter`.
- **X25519 Relay Pairing, Splice & Disconnect Ring (`relay.cp`)**: `X25519RelayPairing` (domain-separated SHA-256 transcript + X25519 ECDH + constant-time proof + 24h session key), 13-byte binary relay frame codec (`encodeRelayFrame`/`decodeRelayFrame`), `DisconnectRingBuffer` (evicts oldest non-critical frames first, never dropping `CriticalExit`/`CriticalInputClosed`/`CriticalApproval`/`CriticalClose`), and `RelaySpliceSession` with 0B idle hibernation (`canHibernate`).
- **Fail-Closed RPC Caller Admission (`callers.cp`)**: `CallerPolicyRegistry` enforcing per-role (`Owner`, `PairedDevice`, `WebWui`, `Cli`, `Phone`, `Teammate`, `Bot`) and per-scope (`Workspace`, `TerminalRead`, `TerminalWrite`, `ApprovalOnly`, `AccountAdmin`, `HostAdmin`) policies with `AccountWideRefused` protection.
- **`pty-bridge-v1` Live Daemon Handover & Atomic Socket Ownership (`ptyHandover.cp`)**: Binary PTY frame codec (`encode/decodePtyFrame`, `PtyWrite`, `PtyFencedWrite`, `PtyEvtData`), `PtyHandoverController` (4 MiB causal barrier + constant-time `claimController` + zero-loss `resumeStream`), and `.p<hex>` + `link` + atomic `rename` endpoint takeover invariants (`evaluateEndpointTakeover`).

## Testing

```bash
cap test -m cap/test/testCapcodeUpstreamPartB2.cp
cap test -m cap/test/testCapMachineLinkRelay.cp
```

// Source: crates.io/h2 (https://github.com/hyperium/h2)
// Unified public exports for pure CP `h2` HTTP/2 protocol library (aligned 1:1 with crates.io:h2 0.4.20).
// Preserves legacy HPACK static-table & prefixed-integer exports as thin wrappers.

// ===== Core HTTP/2 Frame Layer (`h2::frame`) =====
export * from "./frame_core.cp";
export * from "./frame_control.cp";
export * from "./frame_settings.cp";
export * from "./frame_headers.cp";
export * from "./frame_inspector.cp";

// ===== Error & Extended CONNECT (`h2::Error`, `h2::ext`, `proto_err!`, `ready!`) =====
export * from "./error.cp";

// ===== RFC 7541 HPACK Compression (`h2::hpack`) =====
export * from "./hpack_huffman_table.cp";
export * from "./hpack_huffman.cp";
export * from "./hpack_header.cp";
export * from "./hpack_table.cp";
export * from "./hpack_decoder.cp";
export * from "./hpack_encoder.cp";
export * from "./hpack_fixtures.cp";
export * from "./hpack_fast_table.cp";

// ===== Framed Wire Codec (`h2::codec`) =====
export * from "./codec_framed_read.cp";
export * from "./codec_framed_write.cp";

// ===== Protocol State Machines & Streams (`h2::proto`) =====
export * from "./proto_control.cp";
export * from "./proto_streams_core.cp";
export * from "./proto_streams_store.cp";
export * from "./proto_streams_prioritize.cp";
export * from "./proto_streams_recv.cp";
export * from "./proto_streams_send.cp";
export * from "./proto_streams_reset.cp";
export * from "./proto_priority_tree.cp";
export * from "./proto_streams.cp";
export * from "./proto_h2c_keepalive.cp";
export * from "./proto_window_pool.cp";

// ===== Public Shared, Client, Server & Conformance APIs (`h2::share`, `h2::client`, `h2::server`) =====
export * from "./share.cp";
export * from "./client.cp";
export * from "./client_push.cp";
export * from "./server.cp";
export * from "./server_handshake.cp";
export * from "./h2_conformance.cp";

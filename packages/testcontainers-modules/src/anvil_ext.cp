// Extended Foundry Anvil Ethereum node configuration, default test accounts, and JSON-RPC helpers (src/anvil/mod.rs).

const std = @import("std");
import {
    ContainerPort, WaitFor, ContainerRequest,
} from "../../testcontainers/src/index.cp";
import { ANVIL_IMAGE, ANVIL_TAG, ANVIL_PORT } from "./k8s_blockchain.cp";

pub const ANVIL_DEFAULT_CHAIN_ID: u64 = 31337;
pub const ANVIL_DEFAULT_MNEMONIC: []const u8 = "test test test test test test test test test test test junk";

/// Standard Anvil pre-funded deterministic test account address (index 0..4).
pub const ANVIL_DEFAULT_ADDRESSES: [5][]const u8 = [
    "0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266",
    "0x70997970C51812dc3A010C7d01b50e0d17dc79C8",
    "0x3C44CdDdB6a900fa2b585dd299e03d12FA4293BC",
    "0x90F79bf6EB2c4f870365E785982E1f101E93b906",
    "0x15d34AAf54267DB7D7c367839AAf71A00a2C6A65",
];

pub enum AnvilHardfork: u8 {
    London,
    Shanghai,
    Cancun,
    Prague,
    Latest,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .London => "london",
            .Shanghai => "shanghai",
            .Cancun => "cancun",
            .Prague => "prague",
            .Latest => "latest",
        };
    }
}

/// Full Anvil node configuration builder supporting fork, hardfork, gas price, and mining modes.
pub struct AnvilBuilder {
    tag: []const u8 = ANVIL_TAG,
    chain_id: u64 = ANVIL_DEFAULT_CHAIN_ID,
    accounts: u32 = 10,
    balance_eth: u64 = 10000,
    hardfork: AnvilHardfork = .Latest,
    gas_limit: u64? = null,
    gas_price: u64? = null,
    block_time_secs: u64? = null,
    fork_url: ([]const u8)? = null,
    fork_block_number: u64? = null,
    no_mining: bool = false,

    pub static fn init(): AnvilBuilder { return AnvilBuilder{}; }
    pub fn withChainId(*_, id: u64): *AnvilBuilder { _.chain_id = id; return _; }
    pub fn withAccounts(*_, n: u32): *AnvilBuilder { _.accounts = n; return _; }
    pub fn withBalanceEth(*_, eth: u64): *AnvilBuilder { _.balance_eth = eth; return _; }
    pub fn withHardfork(*_, hf: AnvilHardfork): *AnvilBuilder { _.hardfork = hf; return _; }
    pub fn withGasLimit(*_, limit: u64): *AnvilBuilder { _.gas_limit = limit; return _; }
    pub fn withBlockTimeSecs(*_, secs: u64): *AnvilBuilder { _.block_time_secs = secs; return _; }
    pub fn withFork(*_, url: []const u8, block: u64?): *AnvilBuilder {
        _.fork_url = url;
        _.fork_block_number = block;
        return _;
    }
    pub fn withNoMining(*_, no_mine: bool): *AnvilBuilder { _.no_mining = no_mine; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ANVIL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ANVIL_PORT))?;
        req.setEntrypoint(alloc, "anvil")?;
        req.addCmdArg(alloc, "--host")?;
        req.addCmdArg(alloc, "0.0.0.0")?;

        const cid_s = std.fmt.allocPrint(alloc, "{d}", .{_.chain_id})?;
        defer alloc.free(cid_s);
        req.addCmdArg(alloc, "--chain-id")?;
        req.addCmdArg(alloc, cid_s)?;

        const acc_s = std.fmt.allocPrint(alloc, "{d}", .{_.accounts})?;
        defer alloc.free(acc_s);
        req.addCmdArg(alloc, "--accounts")?;
        req.addCmdArg(alloc, acc_s)?;

        const bal_s = std.fmt.allocPrint(alloc, "{d}", .{_.balance_eth})?;
        defer alloc.free(bal_s);
        req.addCmdArg(alloc, "--balance")?;
        req.addCmdArg(alloc, bal_s)?;

        req.addCmdArg(alloc, "--hardfork")?;
        req.addCmdArg(alloc, _.hardfork.asStr())?;

        if (_.no_mining) req.addCmdArg(alloc, "--no-mining")?;
        if (bt := _.block_time_secs) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{bt})?;
            defer alloc.free(s);
            req.addCmdArg(alloc, "--block-time")?;
            req.addCmdArg(alloc, s)?;
        }
        if (fu := _.fork_url) {
            req.addCmdArg(alloc, "--fork-url")?;
            req.addCmdArg(alloc, fu)?;
        }
        if (fb := _.fork_block_number) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{fb})?;
            defer alloc.free(s);
            req.addCmdArg(alloc, "--fork-block-number")?;
            req.addCmdArg(alloc, s)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Listening on 0.0.0.0:8545")?)?;
        return req;
    }

    pub static fn buildJsonRpcCall(alloc: std.mem.Allocator, id: u64, method: []const u8, params_json: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"{s}\",\"params\":{s}}}",
            .{ id, method, params_json },
        );
    }
}

// ENS namehash (EIP-137), DNS-encoded ENS names, Ethereum Account state & EIP-1186 storage proof primitives,
// and EIP-681 payment URI builder/parser built on alloy-primitives
const std = @import("std");
import { AlloyErr } from "./errors.cp";
import { B256, keccak256 } from "./fixed_bytes.cp";
import { keccak256ConcatRaw, keccak256Raw } from "./keccak.cp";
import { Address } from "./address.cp";
import { Bytes } from "./bytes.cp";
import { U256 } from "./uint256.cp";
import { RlpEncoder, RlpDecoder } from "./rlp_codec.cp";
import { EMPTY_ROOT_HASH } from "./merkle.cp";
import { KECCAK256_EMPTY } from "./fixed_bytes.cp";

// EIP-137 ENS namehash:
// namehash("") = 0x00..00
// namehash(label.remainder) = keccak256(namehash(remainder) || keccak256(label))
pub fn ensNamehash(name: string): B256 {
    let node = B256.ZERO;
    if (name.len == 0) {
        return node;
    }
    // Walk labels from right to left
    let end = name.len;
    while (end > 0) {
        let start = end;
        while (start > 0 && name[start - 1] != '.') {
            start -= 1;
        }
        const label = name[start..end];
        if (label.len > 0) {
            const label_hash = keccak256Raw(label);
            node = B256.fromArray(keccak256ConcatRaw(&node.bytes, &label_hash));
        }
        if (start == 0) {
            break;
        }
        end = start - 1;
    }
    return node;
}

// Compute ENS labelhash: keccak256(label)
pub fn ensLabelhash(label: string): B256 {
    return keccak256(label);
}

// DNS wire-format encoding for ENS Universal Resolver (e.g. "vitalik.eth" -> "\x07vitalik\x03eth\x00")
pub fn ensDnsEncode(alloc: std.mem.Allocator, name: string): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    if (name.len == 0) {
        out.append(alloc, 0)?;
        return out.toOwnedSlice(alloc);
    }
    let pos: usize = 0;
    while (pos < name.len) {
        let end = pos;
        while (end < name.len && name[end] != '.') {
            end += 1;
        }
        const label_len = end - pos;
        if (label_len == 0 || label_len > 63) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        out.append(alloc, label_len as u8)?;
        out.appendSlice(alloc, name[pos..end])?;
        if (end >= name.len) {
            break;
        }
        pos = end + 1;
    }
    out.append(alloc, 0)?;
    return out.toOwnedSlice(alloc);
}

// Decode DNS wire-format ENS name back into dot-separated string
pub fn ensDnsDecode(alloc: std.mem.Allocator, wire: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    let first = true;
    while (pos < wire.len) {
        const label_len = wire[pos] as usize;
        pos += 1;
        if (label_len == 0) {
            break;
        }
        if (pos + label_len > wire.len) {
            return AlloyErr.OutOfBounds;
        }
        if (!first) {
            out.append(alloc, '.')?;
        }
        out.appendSlice(alloc, wire[pos..(pos + label_len)])?;
        pos += label_len;
        first = false;
    }
    return out.toOwnedSlice(alloc);
}

// Ethereum State Trie Account (Yellow Paper Section 4.1)
pub struct AccountState {
    pub nonce: u64 = 0;
    pub balance: U256 = U256.ZERO;
    pub storage_root: B256 = EMPTY_ROOT_HASH;
    pub code_hash: B256 = KECCAK256_EMPTY;

    pub static fn empty(): AccountState {
        return AccountState{};
    }

    pub fn isEmpty(): bool {
        return _.nonce == 0 &&
               _.balance.isZero() &&
               _.code_hash.eql(KECCAK256_EMPTY);
    }

    pub fn isContract(): bool {
        return !_.code_hash.eql(KECCAK256_EMPTY);
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let body = RlpEncoder.init(alloc);
        defer body.deinit();
        body.encodeU64(_.nonce)?;
        body.encodeU256(_.balance)?;
        body.encodeB256(_.storage_root)?;
        body.encodeB256(_.code_hash)?;
        let outer = RlpEncoder.init(alloc);
        errdefer outer.deinit();
        outer.encodeRawListPayload(body.asSlice())?;
        return outer.toOwnedSlice();
    }

    pub static fn rlpDecode(input: []const u8): !AccountState {
        let dec_root = RlpDecoder.init(input);
        let list = dec_root.enterList()?;
        const nonce = list.decodeU64()?;
        const balance = list.decodeU256()?;
        const storage_root = list.decodeB256()?;
        const code_hash = list.decodeB256()?;
        return AccountState{
            nonce: nonce,
            balance: balance,
            storage_root: storage_root,
            code_hash: code_hash,
        };
    }

    pub fn eql(other: AccountState): bool {
        return _.nonce == other.nonce &&
               _.balance.eql(other.balance) &&
               _.storage_root.eql(other.storage_root) &&
               _.code_hash.eql(other.code_hash);
    }
}

// EIP-681 Ethereum payment URI: ethereum:<address>[@<chain_id>][?value=<wei>&gas=<gas>]
pub struct Eip681Uri {
    pub target: Address;
    pub chain_id: u64? = null;
    pub value_wei: U256? = null;
    pub gas_limit: u64? = null;

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, "ethereum:")?;
        const cb = _.target.toChecksumBuffer(null);
        out.appendSlice(alloc, &cb.buf)?;
        if (cid := _.chain_id) {
            out.append(alloc, '@')?;
            const cid_s = U256.fromU64(cid).toDecString(alloc)?;
            defer { unsafe { alloc.free(cid_s); } }
            out.appendSlice(alloc, cid_s)?;
        }
        let has_q = false;
        if (val := _.value_wei) {
            out.append(alloc, if (has_q) '&' else '?')?;
            has_q = true;
            out.appendSlice(alloc, "value=")?;
            const val_s = val.toDecString(alloc)?;
            defer { unsafe { alloc.free(val_s); } }
            out.appendSlice(alloc, val_s)?;
        }
        if (gl := _.gas_limit) {
            out.append(alloc, if (has_q) '&' else '?')?;
            out.appendSlice(alloc, "gas=")?;
            const gl_s = U256.fromU64(gl).toDecString(alloc)?;
            defer { unsafe { alloc.free(gl_s); } }
            out.appendSlice(alloc, gl_s)?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub static fn parse(uri: string): !Eip681Uri {
        const prefix = "ethereum:";
        if (uri.len < prefix.len + 42 || !std.mem.eql(u8, uri[0..prefix.len], prefix)) {
            return AlloyErr.InvalidAddressLength;
        }
        let rest = uri[prefix.len..];
        let addr_end: usize = 0;
        while (addr_end < rest.len && rest[addr_end] != '@' && rest[addr_end] != '?' && rest[addr_end] != '/') {
            addr_end += 1;
        }
        const target = Address.fromHex(rest[0..addr_end])?;
        let res = Eip681Uri{ target: target };
        rest = rest[addr_end..];
        if (rest.len > 0 && rest[0] == '@') {
            rest = rest[1..];
            let cid_end: usize = 0;
            while (cid_end < rest.len && rest[cid_end] != '?' && rest[cid_end] != '/') {
                cid_end += 1;
            }
            const cid_u = U256.fromDecStr(rest[0..cid_end])?;
            res.chain_id = cid_u.toU64()?;
            rest = rest[cid_end..];
        }
        if (rest.len > 0 && rest[0] == '?') {
            rest = rest[1..];
            let pos: usize = 0;
            while (pos < rest.len) {
                let amp = pos;
                while (amp < rest.len && rest[amp] != '&') {
                    amp += 1;
                }
                const pair = rest[pos..amp];
                if (eq_idx := std.mem.indexOfScalar(u8, pair, '=')) {
                    const k = pair[0..eq_idx];
                    const v = pair[(eq_idx + 1)..];
                    if (std.mem.eql(u8, k, "value")) {
                        res.value_wei = U256.fromDecStr(v)?;
                    } else if (std.mem.eql(u8, k, "gas")) {
                        const gu = U256.fromDecStr(v)?;
                        res.gas_limit = gu.toU64()?;
                    }
                }
                if (amp >= rest.len) { break; }
                pos = amp + 1;
            }
        }
        return res;
    }
}

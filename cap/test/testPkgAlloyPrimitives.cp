// Comprehensive test suite for packages/alloy-primitives (alloy-primitives@1.7.3 pure-CP port)
const std = @import("std");
import {
    AlloyErr,
    hexEncodePrefixed,
    hexDecode,
    parseHexLiteral,
    keccak256,
    KECCAK256_EMPTY,
    eip191HashMessage,
    selectorFromSignature,
    KeccakCache,
    Bytes,
    BytesMut,
    B256,
    B64,
    Selector,
    Function,
    Address,
    Bloom,
    BloomInput,
    U256,
    U160,
    U192,
    I256,
    I160,
    Sign,
    Signature,
    normalizeV,
    toEip155V,
    SECP256K1N_ORDER,
    SECP256K1N_HALF,
    Log,
    LogData,
    logsBloom,
    bloomContainsLog,
    Unit,
    ParseUnits,
    parseEther,
    parseGwei,
    formatEther,
    formatUnits,
    TxKind,
    AddressMap,
    B256Map,
    AddressSet,
    B256Set,
    u256PowMod,
    u256InvMod,
    u256MulDiv,
    i256DivEuclid,
    i256RemEuclid,
    pgEncodeU256Numeric,
    pgDecodeU256Numeric,
    pgEncodeI256Numeric,
    pgDecodeI256Numeric,
    RlpEncoder,
    RlpDecoder,
    AbiEncoder,
    AbiDecoder,
    Eip712Domain,
    calcNextBlockBaseFee,
    calcBlobGasPrice,
    wadMulDown,
    MerkleTree,
    verifyMerkleProofSorted,
    hpEncode,
    hpDecode,
    kzgToVersionedHash,
    TxLegacy,
    TxEip1559,
    calcIntrinsicGas,
    formatQuantityU64,
    parseQuantityU64,
    BlockNumberOrTag,
    encodeEip7702Delegation,
    parseEip7702Delegation,
    Authorization,
    evmSignExtend,
    evmByte,
    evmSar,
    evmAddMod,
    evmMulMod,
    Withdrawal,
    ensNamehash,
    ensDnsEncode,
    ensDnsDecode,
    AccountState,
    Eip681Uri,
    ERC20_TRANSFER_SELECTOR,
    encodeErrorString,
    encodePanicCode,
    RevertReason,
    encodeErc20Transfer,
    Erc20TransferEvent,
} from "alloy-primitives";

fn assertEq(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Hex & Keccak-256
    const empty_h = keccak256("");
    assertEq(empty_h.eql(KECCAK256_EMPTY), "keccak256 empty");
    const hello_h = keccak256("hello");
    const hello_hex = hello_h.toHex(alloc)?;
    defer alloc.free(hello_hex);
    assertEq(
        std.mem.eql(u8, hello_hex, "0x1c8aff950685c2ed4bc3174f3472287b56d9517b9c948127319a09a7a36deac8"),
        "keccak256('hello')",
    );
    const sel = selectorFromSignature("transfer(address,uint256)");
    assertEq(sel.eql(ERC20_TRANSFER_SELECTOR), "ERC20 transfer selector");

    let kcache = KeccakCache.init(alloc, 64)?;
    defer kcache.deinit();
    const c1 = kcache.hash("alloy");
    const c2 = kcache.hash("alloy");
    assertEq(std.mem.eql(u8, &c1, &c2), "keccak cache digest match");
    assertEq(kcache.stats().hits == 1 && kcache.stats().misses == 1, "keccak cache stats");

    // 2. Address EIP-55 checksum, CREATE, CREATE2
    const vitalik = Address.fromHex("0xd8da6bf26964af9d7eed9e03e53415d37aa96045")?;
    let cbuf = vitalik.toChecksumBuffer(null);
    assertEq(
        std.mem.eql(u8, cbuf.asStr(), "0xd8dA6BF26964aF9D7eEd9e03E53415D37aA96045"),
        "EIP-55 vitalik checksum",
    );
    const parsed_v = Address.parseChecksummed("0xd8dA6BF26964aF9D7eEd9e03E53415D37aA96045", null)?;
    assertEq(parsed_v.eql(vitalik), "parseChecksummed valid");
    const bad_ck = Address.isValidChecksummed("0xd8da6bf26964af9d7eed9e03e53415d37aa96045", null);
    assertEq(!bad_ck, "lowercase fails strict EIP-55");

    // Known CREATE vector: sender 0x6ac7ea33f8831ea9dcc53393aaa88b25a785dbf0, nonce 0 -> 0xcd234a471b72ba2f1ccf0a70fcaba648a5eecd8d
    const deployer = Address.fromHex("0x6ac7ea33f8831ea9dcc53393aaa88b25a785dbf0")?;
    const created0 = deployer.create(0);
    const expected0 = Address.fromHex("0xcd234a471b72ba2f1ccf0a70fcaba648a5eecd8d")?;
    assertEq(created0.eql(expected0), "CREATE nonce=0");

    // Known EIP-1014 CREATE2 vector
    const c2_deployer = Address.zero();
    const c2_salt = B256.zero();
    const c2_addr = c2_deployer.create2FromCode(c2_salt, &.{ 0x00 });
    const c2_expected = Address.fromHex("0x4D1A2e2bB4F88F0250f26Ffff098B0b30B26BF38")?;
    assertEq(c2_addr.eql(c2_expected), "CREATE2 vector");

    // 3. U256 & I256 arithmetic, modular inverse, mulDiv
    const a = U256.fromDecStr("1000000000000000000000000000000000000")?;
    const b = U256.fromDecStr("250000000000000000000000000000000000")?;
    const sum = a.checkedAdd(b) orelse unreachable;
    const sum_str = sum.toDecString(alloc)?;
    defer alloc.free(sum_str);
    assertEq(std.mem.eql(u8, sum_str, "1250000000000000000000000000000000000"), "U256 add");
    const dr = a.divRem(b)?;
    assertEq(dr.quotient.eql(U256.fromU64(4)) && dr.remainder.isZero(), "U256 divRem");

    const inv = u256InvMod(U256.fromU64(3), U256.fromU64(11)) orelse unreachable;
    assertEq(inv.eql(U256.fromU64(4)), "u256InvMod(3, 11) == 4");
    const pm = u256PowMod(U256.fromU64(2), U256.fromU64(10), U256.fromU64(1000))?;
    assertEq(pm.eql(U256.fromU64(24)), "2^10 mod 1000 == 24");

    const md = u256MulDiv(U256.fromU64(1000), U256.fromU64(500), U256.fromU64(250))?;
    assertEq(md.eql(U256.fromU64(2000)), "u256MulDiv");

    const neg10 = I256.fromDecStr("-10")?;
    const pos3 = I256.fromDecStr("3")?;
    const euq = i256DivEuclid(neg10, pos3)?;
    const eur = i256RemEuclid(neg10, pos3)?;
    assertEq(euq.eql(I256.fromI64(-4)) && eur.eql(I256.fromI64(2)), "I256 euclid div/rem");

    // 4. Units (parseEther / formatEther / parseGwei)
    const one_half_eth = parseEther("1.5")?;
    const one_half_str = formatEther(alloc, one_half_eth)?;
    defer alloc.free(one_half_str);
    assertEq(std.mem.eql(u8, one_half_str, "1.500000000000000000"), "formatEther 1.5");
    const gwei_val = parseGwei("42")?;
    assertEq(gwei_val.eql(U256.fromU64(42000000000)), "parseGwei 42");

    // 5. Signature (EIP-155, EIP-2098, EIP-2 low-s)
    const sig = Signature.init(U256.fromU64(0x1234), U256.fromU64(0x5678), true);
    assertEq(sig.legacyV() == 28, "legacyV == 28");
    assertEq((sig.eip155V(1)?) == 38, "EIP-155 mainnet v == 38");
    const compact = sig.asErc2098();
    const sig_rt = Signature.fromErc2098(compact);
    assertEq(sig.eql(sig_rt), "EIP-2098 roundtrip");
    const high_s_sig = Signature.init(U256.fromU64(1), SECP256K1N_ORDER.wrappingSub(U256.fromU64(5)), false);
    assertEq(!high_s_sig.isLowS(), "high-s detected");
    const norm_sig = high_s_sig.intoNormalized();
    assertEq(norm_sig.isLowS() && norm_sig.y_parity == true && norm_sig.s.eql(U256.fromU64(5)), "EIP-2 normalizeS");

    // 6. Logs & Bloom Filter
    let log_data = Bytes.fromSlice(alloc, &.{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x64 })?;
    const t0 = Erc20TransferEvent.topic0();
    const topics_slice: [3]B256 = [t0, deployer.intoWord(), vitalik.intoWord()];
    let log_item = Log.init(vitalik, &topics_slice, log_data)?;
    defer log_item.deinit();
    const log_arr: [1]Log = [log_item];
    const bloom = logsBloom(&log_arr);
    assertEq(bloomContainsLog(bloom, log_item), "bloom contains log");
    const xfer = Erc20TransferEvent.decodeFromLog(log_item)?;
    assertEq(xfer.value.eql(U256.fromU64(100)) && xfer.to.eql(vitalik), "ERC-20 Transfer decode");

    // 7. RLP, ABI, Postgres NUMERIC, Maps, Merkle, ENS, EIP-7702, EVM words
    const pg_u = pgEncodeU256Numeric(alloc, sum)?;
    defer alloc.free(pg_u);
    const pg_u_dec = pgDecodeU256Numeric(pg_u)?;
    assertEq(pg_u_dec.eql(sum), "Postgres NUMERIC U256 roundtrip");

    const pg_i = pgEncodeI256Numeric(alloc, I256.fromDecStr("-98765432109876543210")?)?;
    defer alloc.free(pg_i);
    const pg_i_dec = pgDecodeI256Numeric(pg_i)?;
    assertEq(pg_i_dec.eql(I256.fromDecStr("-98765432109876543210")?), "Postgres NUMERIC I256 roundtrip");

    let amap = AddressMap(u64).init(alloc);
    defer amap.deinit();
    amap.put(vitalik, 777)?;
    assertEq((amap.get(vitalik) orelse 0) == 777, "AddressMap get/put");

    let mtree = MerkleTree.init(alloc, true);
    defer mtree.deinit();
    mtree.addRawLeaf("leaf0")?;
    mtree.addRawLeaf("leaf1")?;
    mtree.addRawLeaf("leaf2")?;
    mtree.addRawLeaf("leaf3")?;
    const mroot = mtree.computeRoot()?;
    const mproof = mtree.generateProof(alloc, 2)?;
    defer alloc.free(mproof);
    assertEq(verifyMerkleProofSorted(mroot, keccak256("leaf2"), mproof), "Merkle proof verify");

    const eth_nh = ensNamehash("eth");
    const eth_nh_hex = eth_nh.toHex(alloc)?;
    defer alloc.free(eth_nh_hex);
    assertEq(
        std.mem.eql(u8, eth_nh_hex, "0x93cdeb708b7545dc668eb9280176169d1c33cfd8ed6f04690a0bcc88a93fc4ae"),
        "ENS namehash('eth')",
    );

    const deleg = encodeEip7702Delegation(vitalik);
    const deleg_parsed = parseEip7702Delegation(&deleg) orelse unreachable;
    assertEq(deleg_parsed.eql(vitalik), "EIP-7702 delegation roundtrip");

    const rev_err = encodeErrorString(alloc, "insufficient balance")?;
    defer alloc.free(rev_err);
    const decoded_rev = RevertReason.decode(rev_err);
    assertEq(decoded_rev.kind == .ErrorString && std.mem.eql(u8, decoded_rev.message, "insufficient balance"), "RevertReason Error(string)");

    const bf = calcNextBlockBaseFee(30000000, 30000000, 1000000000);
    assertEq(bf == 1125000000, "EIP-1559 base fee +12.5%");

    const se = evmSignExtend(U256.ZERO, U256.fromU64(0xff));
    assertEq(se.eql(U256.MAX), "EVM SIGNEXTEND(0, 0xff) == MAX");

    std.debug.print("ALLOY_PRIMITIVES_TEST_PASS\n", .{});
}

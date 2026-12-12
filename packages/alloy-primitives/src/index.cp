// Source: crates.io/alloy-primitives@1.7.3 (https://github.com/alloy-rs/core, MIT OR Apache-2.0) | Upstream LOC: 13308 -> CP LOC: 10714 (80.5%)
// Complete pure-CP port of crates.io/alloy-primitives

export {
    AlloyErr, HexErrorKind, HexError, AddressErrorKind, AddressError,
    ParseSignedErrorKind, ParseSignedError, BigIntConversionError,
    SignatureErrorKind, SignatureError, UnitsErrorKind, UnitsError,
    RlpErrorKind, RlpError, Ordering, cmpU8, cmpU64, cmpUsize, cmpBytes,
    eqlBytes, ctEqlBytes, isZeroBytes, countLeadingZeroBytes,
    countTrailingZeroBytes, stripLeadingZeros,
    rlpEncodeLength, rlpEncodeBytes, rlpEncodeU64,
    RlpHeader, rlpDecodeHeader, RlpDecodedBytes, rlpDecodeBytes,
} from "./errors.cp";

export {
    HEX_DIGITS_LOWER, HEX_DIGITS_UPPER, hexVal, isHexDigit,
    stripHexPrefix, hasHexPrefix, hexCheck, hexCheckStrict, hexCheckPrefixed,
    hexEncodeToSlice, hexEncodePrefixedToSlice, hexEncode, hexEncodeUpper,
    hexEncodePrefixed, hexEncodePrefixedUpper, hexDecodeToSlice,
    hexDecodeToSliceLoose, hexDecode, hexDecodeStrict, parseHexLiteral,
    hexDecodeLeftPadded, hexEncodeQuantity, hexDecodeQuantity,
    hexEncodeTruncated, validateHexWithError, HexBuffer,
} from "./hex_codec.cp";

export {
    KECCAK256_EMPTY_BYTES, EIP191_PREFIX, Keccak256,
    keccak256Raw, keccak256UncachedRaw, keccak256ConcatRaw, keccak256Concat3Raw,
    selectorRaw, eip191HashMessageRaw, eip712HashStructRaw, eip191ValidatorHashRaw,
    KECCAK_CACHE_MAX_KEY_LEN, KeccakCacheEntry, KeccakCacheStats, KeccakCache, fnv1a64,
} from "./keccak.cp";

export {
    Bytes, BytesMut, ByteCursor,
} from "./bytes.cp";

export {
    FixedBytes, B8, B16, B32, B64, B96, B128, B160, B256, B512, B1024, B2048,
    Selector, BlockHash, TxHash, StorageKey, StorageValue,
    ChainId, BlockNumber, BlockTimestamp, TxIndex, TxNonce, TxNumber,
    KECCAK256_EMPTY, keccak256, keccak256Concat, eip191HashMessage,
    selectorFromSignature, concatFixed, flattenFixedBytes, unflattenFixedBytes,
    Function, b256FromU64, b256FromU128, b256LowU64, b256LowU128,
} from "./fixed_bytes.cp";

export {
    AddressChecksumBuffer, Address,
} from "./address.cp";

export {
    BLOOM_SIZE_BYTES, BLOOM_SIZE_BITS, BLOOM_BITS_PER_ITEM,
    BloomInputKind, BloomInput, BloomBitPos, bloomBitPositions, Bloom,
} from "./bloom.cp";

export {
    U256Overflow, U256DivRem, U512, U256, U8, U16, U32, U64, U128, U160,
} from "./uint256.cp";

export {
    Sign, I256SignAndAbs, I256Overflow, I256, I8, I16, I32, I64, I128,
} from "./signed.cp";

export {
    SECP256K1N_ORDER, SECP256K1N_HALF, normalizeV, toEip155V, extractChainIdFromV,
    Signature,
} from "./signature.cp";

export {
    MAX_LOG_TOPICS, LogData, Log, logsBloom, bloomContainsLog,
} from "./log.cp";

export {
    MAX_UNIT_DECIMALS, DecimalSeparator, Unit, ParseUnitsKind, ParseUnits,
    parseUnits, parseUnitsByName, parseEther, parseGwei,
    formatUnits, formatSignedUnits, formatEther, formatGwei,
} from "./units.cp";

export {
    TxKindTag, TxKind, Sealed, FbHasher, hashAddress, hashB256, hashSelector,
    AddressMap, B256Map, pgEncodeByteaHex, pgDecodeByteaHex,
} from "./common.cp";

export {
    I256DivRem, i256DivRemEuclid, i256DivEuclid, i256RemEuclid,
    i256CheckedPow, i256WrappingPow, i256SaturatingPow,
    i256Signum, i256Clamp, i256Midpoint, i256AbsDiff,
    i256CountOnes, i256CountZeros, i256LeadingZeros, i256TrailingZeros,
    i256LeadingOnes, i256TrailingOnes, i256Bit,
    i256RotateLeft, i256RotateRight, i256SwapBytes, i256ReverseBits,
    i256FromStrRadix, i256ToRadixString,
    i256BorshEncode, i256BorshDecode, i256ToJsonString, i256FromJsonString,
    I160, I24, i256TryToI128, i256TryToU64, i256TryToU128,
} from "./signed_ext.cp";

export {
    u256DivCeil, u256Midpoint, u256AbsDiff, u256Clamp,
    u256IsPowerOfTwo, u256NextPowerOfTwo, u256Log2, u256Log10,
    u256CheckedLcm, u256PowMod, u256InvMod,
    u256RotateLeft, u256RotateRight, u256SwapBytes, u256ReverseBits,
    u256ToRadixString, u256BorshEncode, u256BorshDecode,
    u256ToJsonHex, u256FromJson, u256MulDiv, u256MulDivCeil,
    u160CheckedAdd, u160CheckedSub, u160CheckedMul, u160Cmp,
    u512ToBeBytes, u512FromBeBytes,
} from "./uint_ext.cp";

export {
    b256HammingDistance, b256CommonPrefixBits, b256CommonPrefixNibbles,
    b256Nibble, b256ToNibbles, b256FromNibbles,
    b256CheckedInc, b256CheckedDec, B256Split, b256Split, b256Join,
    B512Split, b512Split, b512Join,
    b64FromU64Be, b64ToU64Be, b64FromU64Le, b64ToU64Le,
    selectorFromU32Be, selectorToU32Be, b256ToU64WordsBe, b256FromU64WordsBe,
    ArchivedAddress, ArchivedB256, SchemaDescriptor,
    schemaForAddress, schemaForB256, schemaForSelector, schemaForBytes, schemaForBloom,
    isAsciiPrintable, bytes32FromAscii, bytes32ToAsciiSlice,
} from "./bits_ext.cp";

export {
    PG_NUMERIC_POS, PG_NUMERIC_NEG, PG_NUMERIC_NAN, PG_NUMERIC_BASE,
    pgEncodeU256Numeric, pgDecodeU256Numeric,
    pgEncodeI256Numeric, pgDecodeI256Numeric,
    AddressSet, B256Set, SelectorMap,
} from "./db_wire.cp";

export {
    rlpBytesEncodedLen, rlpListEncodedLen, rlpU64EncodedLen,
    rlpU128EncodedLen, rlpU256EncodedLen, RlpEncoder, RlpDecoder,
} from "./rlp_codec.cp";

export {
    ABI_WORD_SIZE, abiPadLen, AbiEncoder, AbiPackedEncoder, AbiDecoder, Eip712Domain,
} from "./abi_codec.cp";

export {
    WAD_U64, BPS_DENOM, wadUnit, rayUnit, q96Unit,
    wadMulDown, wadMulUp, wadDivDown, wadDivUp, rayMulDown, rayDivDown, applyBps,
    EIP1559_BASE_FEE_MAX_CHANGE_DENOMINATOR, EIP1559_ELASTICITY_MULTIPLIER, EIP1559_INITIAL_BASE_FEE,
    calcNextBlockBaseFee,
    EIP4844_MIN_BLOB_GASPRICE, EIP4844_BLOB_GASPRICE_UPDATE_FRACTION,
    EIP4844_TARGET_BLOB_GAS_PER_BLOCK, EIP4844_MAX_BLOB_GAS_PER_BLOCK,
    fakeExponential, calcBlobGasPrice,
    BlockIdTag, BlockHashOrNumber, AccessListItem, LogFilter,
} from "./wide_ints.cp";

export {
    EMPTY_ROOT_HASH, EMPTY_OMMER_ROOT_HASH, VERSIONED_HASH_VERSION_KZG,
    kzgToVersionedHash, isValidKzgVersionedHash,
    bytesToNibbles, nibblesToBytes, hpEncode, HpDecoded, hpDecode,
    commonNibblePrefixLen, hashPairSorted, hashPairOrdered, MerkleTree,
    verifyMerkleProofSorted, verifyMerkleProofOrdered,
    mappingStorageSlot, arrayElementSlot,
} from "./merkle.cp";

export {
    TxType, TxLegacy, TxEip1559, calcIntrinsicGas,
} from "./tx_primitives.cp";

export {
    formatQuantityU64, parseQuantityU64, formatQuantityU128, parseQuantityU128,
    formatQuantityU256, parseQuantityU256, BlockTagKind, BlockNumberOrTag,
} from "./json_rpc.cp";

export {
    I192, I96, I48, sd59x18Mul, sd59x18Div, i256AvgTrunc,
} from "./signed_widths.cp";

export {
    U192, U96, U48, U24, PackedNonce,
} from "./uint_widths.cp";

export {
    EIP7702_MAGIC, EIP7702_DELEGATION_PREFIX, EIP7702_DELEGATION_LEN,
    isEip7702DelegationCode, parseEip7702Delegation, encodeEip7702Delegation,
    Authorization, SignedAuthorization, TxEip2930, GAS_PER_BLOB, TxEip4844,
} from "./eip7702.cp";

export {
    evmSignExtend, evmByte, evmSar, evmShl, evmShr, evmSdiv, evmSmod,
    evmAddMod, evmMulMod, evmExp, evmSlt, evmSgt, evmClz,
    Withdrawal, BlockHeader,
} from "./evm_words.cp";

export {
    ensNamehash, ensLabelhash, ensDnsEncode, ensDnsDecode,
    AccountState, Eip681Uri,
} from "./ens_crypto.cp";

export {
    ERROR_STRING_SELECTOR, PANIC_UINT256_SELECTOR,
    ERC20_TRANSFER_SELECTOR, ERC20_APPROVE_SELECTOR, ERC20_TRANSFER_FROM_SELECTOR,
    ERC20_BALANCE_OF_SELECTOR, ERC20_ALLOWANCE_SELECTOR, ERC20_TOTAL_SUPPLY_SELECTOR,
    ERC165_SUPPORTS_INTERFACE, ERC721_OWNER_OF_SELECTOR, ERC721_SAFE_TRANSFER_FROM,
    SolidityPanicCode, RevertReasonKind, RevertReason,
    encodeErrorString, encodePanicCode, encodeErc20Transfer, encodeErc20Approve,
    encodeErc20TransferFrom, encodeErc20BalanceOf,
    Erc20TransferEvent, Erc20ApprovalEvent, Erc721TransferEvent,
    Erc1155TransferSingleEvent, WethDepositEvent, WethWithdrawalEvent,
    extractCalldataSelector, computeErc165InterfaceId,
} from "./solidity_events.cp";

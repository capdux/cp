// Source: npm/hpack.js@2.1.6 (https://github.com/indutny/hpack.js, MIT) | Upstream LOC: 1513 -> CP LOC: 1626 (107.5%)
export { HpackError, stringify, toArray, bytesEqual, entrySize } from "./utils.cp";
export {
    StaticEntry,
    STATIC_TABLE_LEN,
    STATIC_TABLE,
    lookupStatic,
    reverseLookupStatic,
    findStaticNameIndex,
} from "./static_table.cp";
export {
    HuffmanCode,
    HuffmanNode,
    HuffmanTrie,
    HUFFMAN_EOS_SYMBOL,
    HUFFMAN_ENCODE,
    encodedHuffmanLen,
    encodeHuffman,
    decodeHuffman,
} from "./huffman.cp";
export { TableOptions, DynamicEntry, TableLookupResult, Table } from "./table.cp";
export { Encoder } from "./encoder.cp";
export { Decoder } from "./decoder.cp";
export { HeaderInput, CompressorOptions, Compressor } from "./compressor.cp";
export { DecodedHeader, DecompressorOptions, Decompressor } from "./decompressor.cp";

// Comprehensive test suite for packages/tokenizers (tokenizers@0.23.2 pure-CP port)
const std = @import("std");
import {
    Offsets,
    AddedToken,
    NormalizedString,
    Encoding,
    BertNormalizer,
    NormalizerStep,
    PreTokenizedString,
    PreTokenizer,
    byteLevelEncode,
    byteLevelDecode,
    Gpt2RegexSplitter,
    SplitPreTokenizer,
    SplitDelimiterBehavior,
    BPE,
    BpeTrainer,
    BpeParityTrainer,
    WordPiece,
    WordPieceTrainer,
    WordLevel,
    Unigram,
    UnigramTrainer,
    BertProcessing,
    SpecialTokenRef,
    TemplateProcessing,
    Decoder,
    decodeByteFallback,
    decodeCtc,
    PaddingParams,
    TruncationParams,
    Tokenizer,
    tokenizerToJson,
    StreamingDecoder,
    TokenCache,
    PrefixTrie,
    PrecompiledCharsmap,
    getScript,
    fixedScript,
    unicodeToLowerFull,
    normalizeNfkcString,
    normalizeNfcString,
    decomposeNfdString,
    expandNfkdMultiString,
    formatChatMlTurn,
} from "tokenizers";

fn assertEq(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Unicode Scripts, Case Folding, NFC/NFD/NFKC/NFKD
    assertEq(getScript('A') == .Latin, "Latin script");
    assertEq(getScript(0x4E2D) == .Han, "Han script");
    assertEq(fixedScript(0x3042) == .Han, "Hiragana -> Han in fixedScript");
    assertEq(unicodeToLowerFull('Z') == 'z', "ASCII lower");
    assertEq(unicodeToLowerFull(0x00C9) == 0x00E9, "Latin-1 É -> é");

    const nfkc_res = normalizeNfkcString(alloc, "\xef\xbc\xa1\xef\xbc\xa2")?; // Fullwidth AB
    defer alloc.free(nfkc_res);
    assertEq(std.mem.eql(u8, nfkc_res, "AB"), "NFKC fullwidth AB -> AB");

    const nfd_res = decomposeNfdString(alloc, "\xc3\xa9")?; // é -> e + combining acute
    defer alloc.free(nfd_res);
    assertEq(nfd_res.len == 3 && nfd_res[0] == 'e', "NFD é decompose");
    const nfc_res = normalizeNfcString(alloc, nfd_res)?;
    defer alloc.free(nfc_res);
    assertEq(std.mem.eql(u8, nfc_res, "\xc3\xa9"), "NFC roundtrip é");

    // 2. NormalizedString with offset alignment tracking
    let ns = NormalizedString.init(alloc, "  Caf\xc3\xa9 World!  ")?;
    defer ns.deinit();
    const bert_norm = BertNormalizer.default();
    bert_norm.normalize(&ns)?;
    ns.strip(true, true)?;
    assertEq(std.mem.eql(u8, ns.get(), "cafe world!"), "BertNormalizer + strip");
    const orig_w = ns.convertOffsets(Offsets.init(5, 10));
    assertEq(orig_w.start == 8 && orig_w.end == 13, "NormalizedString offset alignment");

    // 3. ByteLevel bijection & GPT-2 Regex Splitter
    const bl_enc = byteLevelEncode(alloc, "Hello, world!\n")?;
    defer alloc.free(bl_enc);
    const bl_dec = byteLevelDecode(alloc, bl_enc)?;
    defer alloc.free(bl_dec);
    assertEq(std.mem.eql(u8, bl_dec, "Hello, world!\n"), "ByteLevel roundtrip");

    const gpt2_split = Gpt2RegexSplitter.cl100k();
    const spans = gpt2_split.splitText(alloc, "I'm testing 12345!")?;
    defer alloc.free(spans);
    assertEq(spans.len >= 5, "GPT-2 cl100k splitter produces contraction + digit chunks");

    // 4. BPE Trainer + Parity Heap Trainer + Tokenizer full pipeline
    const corpus: [8]string = [
        "low", "low", "low", "lower", "lower", "newest", "newest", "widest",
    ];
    const trainer = BpeParityTrainer.init(32, 2);
    const trained_bpe = trainer.train(alloc, &corpus)?;
    let bpe_tok = Tokenizer.fromBpe(alloc, trained_bpe);
    defer bpe_tok.deinit();
    bpe_tok.setPreTokenizer(PreTokenizer.whitespace());
    bpe_tok.setDecoder(Decoder.bpe(""));
    * = bpe_tok.addSpecialTokens(&.{ "<|im_start|>", "<|im_end|>" })?;

    let enc = bpe_tok.encode(alloc, "<|im_start|> lowest newest <|im_end|>", true)?;
    defer enc.deinit();
    assertEq(enc.len() >= 4, "BPE encode produces tokens");
    assertEq(enc.getSpecialTokensMask()[0] == 1, "first token is special");
    const decoded = bpe_tok.decode(alloc, enc.getIds(), true)?;
    defer alloc.free(decoded);
    assertEq(decoded.len > 0, "BPE decode skip_special_tokens");

    // 5. WordPiece model & BertProcessing
    let wp = WordPiece.init(alloc)?;
    wp.addVocabToken("[PAD]", 0)?;
    wp.addVocabToken("[UNK]", 1)?;
    wp.addVocabToken("[CLS]", 2)?;
    wp.addVocabToken("[SEP]", 3)?;
    wp.addVocabToken("un", 4)?;
    wp.addVocabToken("##aff", 5)?;
    wp.addVocabToken("##able", 6)?;
    wp.addVocabToken("hello", 7)?;
    let wp_tok = Tokenizer.fromWordPiece(alloc, wp);
    defer wp_tok.deinit();
    wp_tok.addNormalizer(NormalizerStep.fromBert(BertNormalizer.default()))?;
    wp_tok.setPreTokenizer(PreTokenizer.bert());
    wp_tok.setBertPostProcessor(BertProcessing.init(
        SpecialTokenRef{ token: "[SEP]", id: 3 },
        SpecialTokenRef{ token: "[CLS]", id: 2 },
    ));
    wp_tok.setDecoder(Decoder.wordPiece("##", true));

    let wp_enc = wp_tok.encodePair(alloc, "Hello", "unaffable", true)?;
    defer wp_enc.deinit();
    // Expect: [CLS], hello, [SEP], un, ##aff, ##able, [SEP]
    assertEq(wp_enc.len() == 7, "BERT WordPiece pair encoding length == 7");
    assertEq(wp_enc.getIds()[0] == 2 && wp_enc.getIds()[1] == 7 && wp_enc.getIds()[2] == 3, "BERT seq A IDs");
    assertEq(wp_enc.getTypeIds()[3] == 1 && wp_enc.getIds()[3] == 4 && wp_enc.getIds()[4] == 5 && wp_enc.getIds()[5] == 6, "BERT seq B subwords");

    // 6. Unigram Lattice + Viterbi decoding
    let uni = Unigram.init(alloc);
    * = uni.addPiece("<unk>", 0.0)?;
    uni.setUnkId(0);
    * = uni.addPiece("h", -3.0)?;
    * = uni.addPiece("e", -3.0)?;
    * = uni.addPiece("l", -3.0)?;
    * = uni.addPiece("o", -3.0)?;
    * = uni.addPiece("he", -1.5)?;
    * = uni.addPiece("llo", -1.2)?;
    * = uni.addPiece("hello", -0.5)?;
    let uni_tok = Tokenizer.fromUnigram(alloc, uni);
    defer uni_tok.deinit();
    let uni_enc = uni_tok.encode(alloc, "hello", false)?;
    defer uni_enc.deinit();
    assertEq(uni_enc.len() == 1 && std.mem.eql(u8, uni_enc.getTokens()[0], "hello"), "Unigram Viterbi picks highest-score whole word");

    // 7. Decoders: ByteFallback & CTC & StreamingDecoder
    const bf_in: [3]string = [ "A", "<0xE4>", "<0xB8>" ];
    const bf_out = decodeByteFallback(alloc, &bf_in)?;
    defer alloc.free(bf_out);
    assertEq(bf_out.len == 3 && bf_out[0] == 'A' && bf_out[1] == 0xE4 && bf_out[2] == 0xB8, "ByteFallback decode");

    const ctc_in: [6]string = [ "h", "h", "<pad>", "i", "|", "!" ];
    const ctc_out = decodeCtc(alloc, &ctc_in, "<pad>", "|", false)?;
    defer alloc.free(ctc_out);
    assertEq(std.mem.eql(u8, ctc_out, "hi !"), "CTC decode deduplicates & strips pad");

    let sdec = StreamingDecoder.init(alloc);
    defer sdec.deinit();
    const part1 = sdec.step(alloc, "\xe4\xb8")?; // first 2 bytes of '中' (E4 B8 AD)
    defer alloc.free(part1);
    assertEq(part1.len == 0, "StreamingDecoder holds incomplete UTF-8");
    const part2 = sdec.step(alloc, "\xad!")?;
    defer alloc.free(part2);
    assertEq(std.mem.eql(u8, part2, "\xe4\xb8\xad!"), "StreamingDecoder emits complete UTF-8");

    // 8. PrefixTrie, PrecompiledCharsmap, TokenCache, JSON export
    let trie = PrefixTrie.init(alloc)?;
    defer trie.deinit();
    trie.insert("he", 1, -1.0)?;
    trie.insert("hello", 2, -0.5)?;
    const matches = trie.commonPrefixSearch(alloc, "hello world")?;
    defer alloc.free(matches);
    assertEq(matches.len == 2 && matches[1].value == 2, "PrefixTrie commonPrefixSearch");

    const json_out = tokenizerToJson(alloc, &wp_tok)?;
    defer alloc.free(json_out);
    assertEq(std.mem.indexOf(u8, json_out, "\"WordPiece\"") != null, "tokenizerToJson exports WordPiece");

    let cache = TokenCache.init(alloc, 64)?;
    defer cache.deinit();
    const sample_ids: [2]u32 = [4, 5];
    cache.put("unaff", &sample_ids)?;
    const hit = cache.get("unaff") orelse unreachable;
    assertEq(hit.len == 2 && hit[0] == 4 && hit[1] == 5, "TokenCache hit");

    std.debug.print("TOKENIZERS_TEST_PASS\n", .{});
}

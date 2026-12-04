// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Script dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/script.rs`).
const FEATURE_UNICODE_SCRIPT: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./script_p1.cp";
export * from "./script_p1.cp";
import * as p2 from "./script_p2.cp";
export * from "./script_p2.cp";

/// Looks up a `Unicode Script` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupScriptContains` to query across all parts.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn lookupScript(name: string): ([]const UcdRange)? {
    if (name == "Adlam") { return p1.SC_ADLAM[0..p1.SC_ADLAM.len]; }
    if (name == "Ahom") { return p1.SC_AHOM[0..p1.SC_AHOM.len]; }
    if (name == "Anatolian_Hieroglyphs") { return p1.SC_ANATOLIAN_HIEROGLYPHS[0..p1.SC_ANATOLIAN_HIEROGLYPHS.len]; }
    if (name == "Arabic") { return p1.SC_ARABIC[0..p1.SC_ARABIC.len]; }
    if (name == "Armenian") { return p1.SC_ARMENIAN[0..p1.SC_ARMENIAN.len]; }
    if (name == "Avestan") { return p1.SC_AVESTAN[0..p1.SC_AVESTAN.len]; }
    if (name == "Balinese") { return p1.SC_BALINESE[0..p1.SC_BALINESE.len]; }
    if (name == "Bamum") { return p1.SC_BAMUM[0..p1.SC_BAMUM.len]; }
    if (name == "Bassa_Vah") { return p1.SC_BASSA_VAH[0..p1.SC_BASSA_VAH.len]; }
    if (name == "Batak") { return p1.SC_BATAK[0..p1.SC_BATAK.len]; }
    if (name == "Bengali") { return p1.SC_BENGALI[0..p1.SC_BENGALI.len]; }
    if (name == "Bhaiksuki") { return p1.SC_BHAIKSUKI[0..p1.SC_BHAIKSUKI.len]; }
    if (name == "Bopomofo") { return p1.SC_BOPOMOFO[0..p1.SC_BOPOMOFO.len]; }
    if (name == "Brahmi") { return p1.SC_BRAHMI[0..p1.SC_BRAHMI.len]; }
    if (name == "Braille") { return p1.SC_BRAILLE[0..p1.SC_BRAILLE.len]; }
    if (name == "Buginese") { return p1.SC_BUGINESE[0..p1.SC_BUGINESE.len]; }
    if (name == "Buhid") { return p1.SC_BUHID[0..p1.SC_BUHID.len]; }
    if (name == "Canadian_Aboriginal") { return p1.SC_CANADIAN_ABORIGINAL[0..p1.SC_CANADIAN_ABORIGINAL.len]; }
    if (name == "Carian") { return p1.SC_CARIAN[0..p1.SC_CARIAN.len]; }
    if (name == "Caucasian_Albanian") { return p1.SC_CAUCASIAN_ALBANIAN[0..p1.SC_CAUCASIAN_ALBANIAN.len]; }
    if (name == "Chakma") { return p1.SC_CHAKMA[0..p1.SC_CHAKMA.len]; }
    if (name == "Cham") { return p1.SC_CHAM[0..p1.SC_CHAM.len]; }
    if (name == "Cherokee") { return p1.SC_CHEROKEE[0..p1.SC_CHEROKEE.len]; }
    if (name == "Chorasmian") { return p1.SC_CHORASMIAN[0..p1.SC_CHORASMIAN.len]; }
    if (name == "Common") { return p1.SC_COMMON[0..p1.SC_COMMON.len]; }
    if (name == "Coptic") { return p1.SC_COPTIC[0..p1.SC_COPTIC.len]; }
    if (name == "Cuneiform") { return p1.SC_CUNEIFORM[0..p1.SC_CUNEIFORM.len]; }
    if (name == "Cypriot") { return p1.SC_CYPRIOT[0..p1.SC_CYPRIOT.len]; }
    if (name == "Cypro_Minoan") { return p1.SC_CYPRO_MINOAN[0..p1.SC_CYPRO_MINOAN.len]; }
    if (name == "Cyrillic") { return p1.SC_CYRILLIC[0..p1.SC_CYRILLIC.len]; }
    if (name == "Deseret") { return p1.SC_DESERET[0..p1.SC_DESERET.len]; }
    if (name == "Devanagari") { return p1.SC_DEVANAGARI[0..p1.SC_DEVANAGARI.len]; }
    if (name == "Dives_Akuru") { return p1.SC_DIVES_AKURU[0..p1.SC_DIVES_AKURU.len]; }
    if (name == "Dogra") { return p1.SC_DOGRA[0..p1.SC_DOGRA.len]; }
    if (name == "Duployan") { return p1.SC_DUPLOYAN[0..p1.SC_DUPLOYAN.len]; }
    if (name == "Egyptian_Hieroglyphs") { return p1.SC_EGYPTIAN_HIEROGLYPHS[0..p1.SC_EGYPTIAN_HIEROGLYPHS.len]; }
    if (name == "Elbasan") { return p1.SC_ELBASAN[0..p1.SC_ELBASAN.len]; }
    if (name == "Elymaic") { return p1.SC_ELYMAIC[0..p1.SC_ELYMAIC.len]; }
    if (name == "Ethiopic") { return p1.SC_ETHIOPIC[0..p1.SC_ETHIOPIC.len]; }
    if (name == "Garay") { return p1.SC_GARAY[0..p1.SC_GARAY.len]; }
    if (name == "Georgian") { return p1.SC_GEORGIAN[0..p1.SC_GEORGIAN.len]; }
    if (name == "Glagolitic") { return p1.SC_GLAGOLITIC[0..p1.SC_GLAGOLITIC.len]; }
    if (name == "Gothic") { return p1.SC_GOTHIC[0..p1.SC_GOTHIC.len]; }
    if (name == "Grantha") { return p1.SC_GRANTHA[0..p1.SC_GRANTHA.len]; }
    if (name == "Greek") { return p1.SC_GREEK[0..p1.SC_GREEK.len]; }
    if (name == "Gujarati") { return p1.SC_GUJARATI[0..p1.SC_GUJARATI.len]; }
    if (name == "Gunjala_Gondi") { return p1.SC_GUNJALA_GONDI[0..p1.SC_GUNJALA_GONDI.len]; }
    if (name == "Gurmukhi") { return p1.SC_GURMUKHI[0..p1.SC_GURMUKHI.len]; }
    if (name == "Gurung_Khema") { return p1.SC_GURUNG_KHEMA[0..p1.SC_GURUNG_KHEMA.len]; }
    if (name == "Han") { return p1.SC_HAN[0..p1.SC_HAN.len]; }
    if (name == "Hangul") { return p1.SC_HANGUL[0..p1.SC_HANGUL.len]; }
    if (name == "Hanifi_Rohingya") { return p1.SC_HANIFI_ROHINGYA[0..p1.SC_HANIFI_ROHINGYA.len]; }
    if (name == "Hanunoo") { return p1.SC_HANUNOO[0..p1.SC_HANUNOO.len]; }
    if (name == "Hatran") { return p1.SC_HATRAN[0..p1.SC_HATRAN.len]; }
    if (name == "Hebrew") { return p1.SC_HEBREW[0..p1.SC_HEBREW.len]; }
    if (name == "Hiragana") { return p1.SC_HIRAGANA[0..p1.SC_HIRAGANA.len]; }
    if (name == "Imperial_Aramaic") { return p1.SC_IMPERIAL_ARAMAIC[0..p1.SC_IMPERIAL_ARAMAIC.len]; }
    if (name == "Inherited") { return p1.SC_INHERITED[0..p1.SC_INHERITED.len]; }
    if (name == "Inscriptional_Pahlavi") { return p1.SC_INSCRIPTIONAL_PAHLAVI[0..p1.SC_INSCRIPTIONAL_PAHLAVI.len]; }
    if (name == "Inscriptional_Parthian") { return p1.SC_INSCRIPTIONAL_PARTHIAN[0..p1.SC_INSCRIPTIONAL_PARTHIAN.len]; }
    if (name == "Javanese") { return p1.SC_JAVANESE[0..p1.SC_JAVANESE.len]; }
    if (name == "Kaithi") { return p1.SC_KAITHI[0..p1.SC_KAITHI.len]; }
    if (name == "Kannada") { return p1.SC_KANNADA[0..p1.SC_KANNADA.len]; }
    if (name == "Katakana") { return p1.SC_KATAKANA[0..p1.SC_KATAKANA.len]; }
    if (name == "Kawi") { return p1.SC_KAWI[0..p1.SC_KAWI.len]; }
    if (name == "Kayah_Li") { return p1.SC_KAYAH_LI[0..p1.SC_KAYAH_LI.len]; }
    if (name == "Kharoshthi") { return p1.SC_KHAROSHTHI[0..p1.SC_KHAROSHTHI.len]; }
    if (name == "Khitan_Small_Script") { return p1.SC_KHITAN_SMALL_SCRIPT[0..p1.SC_KHITAN_SMALL_SCRIPT.len]; }
    if (name == "Khmer") { return p1.SC_KHMER[0..p1.SC_KHMER.len]; }
    if (name == "Khojki") { return p1.SC_KHOJKI[0..p1.SC_KHOJKI.len]; }
    if (name == "Khudawadi") { return p1.SC_KHUDAWADI[0..p1.SC_KHUDAWADI.len]; }
    if (name == "Kirat_Rai") { return p1.SC_KIRAT_RAI[0..p1.SC_KIRAT_RAI.len]; }
    if (name == "Lao") { return p1.SC_LAO[0..p1.SC_LAO.len]; }
    if (name == "Latin") { return p1.SC_LATIN[0..p1.SC_LATIN.len]; }
    if (name == "Lepcha") { return p1.SC_LEPCHA[0..p1.SC_LEPCHA.len]; }
    if (name == "Limbu") { return p1.SC_LIMBU[0..p1.SC_LIMBU.len]; }
    if (name == "Linear_A") { return p1.SC_LINEAR_A[0..p1.SC_LINEAR_A.len]; }
    if (name == "Linear_B") { return p1.SC_LINEAR_B[0..p1.SC_LINEAR_B.len]; }
    if (name == "Lisu") { return p1.SC_LISU[0..p1.SC_LISU.len]; }
    if (name == "Lycian") { return p1.SC_LYCIAN[0..p1.SC_LYCIAN.len]; }
    if (name == "Lydian") { return p1.SC_LYDIAN[0..p1.SC_LYDIAN.len]; }
    if (name == "Mahajani") { return p1.SC_MAHAJANI[0..p1.SC_MAHAJANI.len]; }
    if (name == "Makasar") { return p1.SC_MAKASAR[0..p1.SC_MAKASAR.len]; }
    if (name == "Malayalam") { return p1.SC_MALAYALAM[0..p1.SC_MALAYALAM.len]; }
    if (name == "Mandaic") { return p1.SC_MANDAIC[0..p1.SC_MANDAIC.len]; }
    if (name == "Manichaean") { return p1.SC_MANICHAEAN[0..p1.SC_MANICHAEAN.len]; }
    if (name == "Marchen") { return p1.SC_MARCHEN[0..p1.SC_MARCHEN.len]; }
    if (name == "Masaram_Gondi") { return p1.SC_MASARAM_GONDI[0..p1.SC_MASARAM_GONDI.len]; }
    if (name == "Medefaidrin") { return p1.SC_MEDEFAIDRIN[0..p1.SC_MEDEFAIDRIN.len]; }
    if (name == "Meetei_Mayek") { return p1.SC_MEETEI_MAYEK[0..p1.SC_MEETEI_MAYEK.len]; }
    if (name == "Mende_Kikakui") { return p1.SC_MENDE_KIKAKUI[0..p1.SC_MENDE_KIKAKUI.len]; }
    if (name == "Meroitic_Cursive") { return p1.SC_MEROITIC_CURSIVE[0..p1.SC_MEROITIC_CURSIVE.len]; }
    if (name == "Meroitic_Hieroglyphs") { return p1.SC_MEROITIC_HIEROGLYPHS[0..p1.SC_MEROITIC_HIEROGLYPHS.len]; }
    if (name == "Miao") { return p1.SC_MIAO[0..p1.SC_MIAO.len]; }
    if (name == "Modi") { return p1.SC_MODI[0..p1.SC_MODI.len]; }
    if (name == "Mongolian") { return p1.SC_MONGOLIAN[0..p1.SC_MONGOLIAN.len]; }
    if (name == "Mro") { return p1.SC_MRO[0..p1.SC_MRO.len]; }
    if (name == "Multani") { return p1.SC_MULTANI[0..p1.SC_MULTANI.len]; }
    if (name == "Myanmar") { return p1.SC_MYANMAR[0..p1.SC_MYANMAR.len]; }
    if (name == "Nabataean") { return p1.SC_NABATAEAN[0..p1.SC_NABATAEAN.len]; }
    if (name == "Nag_Mundari") { return p1.SC_NAG_MUNDARI[0..p1.SC_NAG_MUNDARI.len]; }
    if (name == "Nandinagari") { return p1.SC_NANDINAGARI[0..p1.SC_NANDINAGARI.len]; }
    if (name == "New_Tai_Lue") { return p1.SC_NEW_TAI_LUE[0..p1.SC_NEW_TAI_LUE.len]; }
    if (name == "Newa") { return p1.SC_NEWA[0..p1.SC_NEWA.len]; }
    if (name == "Nko") { return p1.SC_NKO[0..p1.SC_NKO.len]; }
    if (name == "Nushu") { return p1.SC_NUSHU[0..p1.SC_NUSHU.len]; }
    if (name == "Nyiakeng_Puachue_Hmong") { return p1.SC_NYIAKENG_PUACHUE_HMONG[0..p1.SC_NYIAKENG_PUACHUE_HMONG.len]; }
    if (name == "Ogham") { return p1.SC_OGHAM[0..p1.SC_OGHAM.len]; }
    if (name == "Ol_Chiki") { return p1.SC_OL_CHIKI[0..p1.SC_OL_CHIKI.len]; }
    if (name == "Ol_Onal") { return p1.SC_OL_ONAL[0..p1.SC_OL_ONAL.len]; }
    if (name == "Old_Hungarian") { return p1.SC_OLD_HUNGARIAN[0..p1.SC_OLD_HUNGARIAN.len]; }
    if (name == "Old_Italic") { return p1.SC_OLD_ITALIC[0..p1.SC_OLD_ITALIC.len]; }
    if (name == "Old_North_Arabian") { return p1.SC_OLD_NORTH_ARABIAN[0..p1.SC_OLD_NORTH_ARABIAN.len]; }
    if (name == "Old_Permic") { return p1.SC_OLD_PERMIC[0..p1.SC_OLD_PERMIC.len]; }
    if (name == "Old_Persian") { return p1.SC_OLD_PERSIAN[0..p1.SC_OLD_PERSIAN.len]; }
    if (name == "Old_Sogdian") { return p1.SC_OLD_SOGDIAN[0..p1.SC_OLD_SOGDIAN.len]; }
    if (name == "Old_South_Arabian") { return p1.SC_OLD_SOUTH_ARABIAN[0..p1.SC_OLD_SOUTH_ARABIAN.len]; }
    if (name == "Old_Turkic") { return p1.SC_OLD_TURKIC[0..p1.SC_OLD_TURKIC.len]; }
    if (name == "Old_Uyghur") { return p1.SC_OLD_UYGHUR[0..p1.SC_OLD_UYGHUR.len]; }
    if (name == "Oriya") { return p1.SC_ORIYA[0..p1.SC_ORIYA.len]; }
    if (name == "Osage") { return p1.SC_OSAGE[0..p1.SC_OSAGE.len]; }
    if (name == "Osmanya") { return p1.SC_OSMANYA[0..p1.SC_OSMANYA.len]; }
    if (name == "Pahawh_Hmong") { return p1.SC_PAHAWH_HMONG[0..p1.SC_PAHAWH_HMONG.len]; }
    if (name == "Palmyrene") { return p1.SC_PALMYRENE[0..p1.SC_PALMYRENE.len]; }
    if (name == "Pau_Cin_Hau") { return p1.SC_PAU_CIN_HAU[0..p1.SC_PAU_CIN_HAU.len]; }
    if (name == "Phags_Pa") { return p1.SC_PHAGS_PA[0..p1.SC_PHAGS_PA.len]; }
    if (name == "Phoenician") { return p1.SC_PHOENICIAN[0..p1.SC_PHOENICIAN.len]; }
    if (name == "Psalter_Pahlavi") { return p1.SC_PSALTER_PAHLAVI[0..p1.SC_PSALTER_PAHLAVI.len]; }
    if (name == "Rejang") { return p1.SC_REJANG[0..p1.SC_REJANG.len]; }
    if (name == "Runic") { return p1.SC_RUNIC[0..p1.SC_RUNIC.len]; }
    if (name == "Samaritan") { return p1.SC_SAMARITAN[0..p1.SC_SAMARITAN.len]; }
    if (name == "Saurashtra") { return p1.SC_SAURASHTRA[0..p1.SC_SAURASHTRA.len]; }
    if (name == "Sharada") { return p1.SC_SHARADA[0..p1.SC_SHARADA.len]; }
    if (name == "Shavian") { return p1.SC_SHAVIAN[0..p1.SC_SHAVIAN.len]; }
    if (name == "Siddham") { return p1.SC_SIDDHAM[0..p1.SC_SIDDHAM.len]; }
    if (name == "SignWriting") { return p1.SC_SIGNWRITING[0..p1.SC_SIGNWRITING.len]; }
    if (name == "Sinhala") { return p1.SC_SINHALA[0..p1.SC_SINHALA.len]; }
    if (name == "Sogdian") { return p1.SC_SOGDIAN[0..p1.SC_SOGDIAN.len]; }
    if (name == "Sora_Sompeng") { return p1.SC_SORA_SOMPENG[0..p1.SC_SORA_SOMPENG.len]; }
    if (name == "Soyombo") { return p1.SC_SOYOMBO[0..p1.SC_SOYOMBO.len]; }
    if (name == "Sundanese") { return p2.SC_SUNDANESE[0..p2.SC_SUNDANESE.len]; }
    if (name == "Sunuwar") { return p2.SC_SUNUWAR[0..p2.SC_SUNUWAR.len]; }
    if (name == "Syloti_Nagri") { return p2.SC_SYLOTI_NAGRI[0..p2.SC_SYLOTI_NAGRI.len]; }
    if (name == "Syriac") { return p2.SC_SYRIAC[0..p2.SC_SYRIAC.len]; }
    if (name == "Tagalog") { return p2.SC_TAGALOG[0..p2.SC_TAGALOG.len]; }
    if (name == "Tagbanwa") { return p2.SC_TAGBANWA[0..p2.SC_TAGBANWA.len]; }
    if (name == "Tai_Le") { return p2.SC_TAI_LE[0..p2.SC_TAI_LE.len]; }
    if (name == "Tai_Tham") { return p2.SC_TAI_THAM[0..p2.SC_TAI_THAM.len]; }
    if (name == "Tai_Viet") { return p2.SC_TAI_VIET[0..p2.SC_TAI_VIET.len]; }
    if (name == "Takri") { return p2.SC_TAKRI[0..p2.SC_TAKRI.len]; }
    if (name == "Tamil") { return p2.SC_TAMIL[0..p2.SC_TAMIL.len]; }
    if (name == "Tangsa") { return p2.SC_TANGSA[0..p2.SC_TANGSA.len]; }
    if (name == "Tangut") { return p2.SC_TANGUT[0..p2.SC_TANGUT.len]; }
    if (name == "Telugu") { return p2.SC_TELUGU[0..p2.SC_TELUGU.len]; }
    if (name == "Thaana") { return p2.SC_THAANA[0..p2.SC_THAANA.len]; }
    if (name == "Thai") { return p2.SC_THAI[0..p2.SC_THAI.len]; }
    if (name == "Tibetan") { return p2.SC_TIBETAN[0..p2.SC_TIBETAN.len]; }
    if (name == "Tifinagh") { return p2.SC_TIFINAGH[0..p2.SC_TIFINAGH.len]; }
    if (name == "Tirhuta") { return p2.SC_TIRHUTA[0..p2.SC_TIRHUTA.len]; }
    if (name == "Todhri") { return p2.SC_TODHRI[0..p2.SC_TODHRI.len]; }
    if (name == "Toto") { return p2.SC_TOTO[0..p2.SC_TOTO.len]; }
    if (name == "Tulu_Tigalari") { return p2.SC_TULU_TIGALARI[0..p2.SC_TULU_TIGALARI.len]; }
    if (name == "Ugaritic") { return p2.SC_UGARITIC[0..p2.SC_UGARITIC.len]; }
    if (name == "Vai") { return p2.SC_VAI[0..p2.SC_VAI.len]; }
    if (name == "Vithkuqi") { return p2.SC_VITHKUQI[0..p2.SC_VITHKUQI.len]; }
    if (name == "Wancho") { return p2.SC_WANCHO[0..p2.SC_WANCHO.len]; }
    if (name == "Warang_Citi") { return p2.SC_WARANG_CITI[0..p2.SC_WARANG_CITI.len]; }
    if (name == "Yezidi") { return p2.SC_YEZIDI[0..p2.SC_YEZIDI.len]; }
    if (name == "Yi") { return p2.SC_YI[0..p2.SC_YI.len]; }
    if (name == "Zanabazar_Square") { return p2.SC_ZANABAZAR_SQUARE[0..p2.SC_ZANABAZAR_SQUARE.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Script` property value `name`.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn lookupScriptContains(name: string, cp: u32): bool {
    if (name == "Adlam") { return ucdRangeContains(p1.SC_ADLAM[0..p1.SC_ADLAM.len], cp); }
    if (name == "Ahom") { return ucdRangeContains(p1.SC_AHOM[0..p1.SC_AHOM.len], cp); }
    if (name == "Anatolian_Hieroglyphs") { return ucdRangeContains(p1.SC_ANATOLIAN_HIEROGLYPHS[0..p1.SC_ANATOLIAN_HIEROGLYPHS.len], cp); }
    if (name == "Arabic") { return ucdRangeContains(p1.SC_ARABIC[0..p1.SC_ARABIC.len], cp); }
    if (name == "Armenian") { return ucdRangeContains(p1.SC_ARMENIAN[0..p1.SC_ARMENIAN.len], cp); }
    if (name == "Avestan") { return ucdRangeContains(p1.SC_AVESTAN[0..p1.SC_AVESTAN.len], cp); }
    if (name == "Balinese") { return ucdRangeContains(p1.SC_BALINESE[0..p1.SC_BALINESE.len], cp); }
    if (name == "Bamum") { return ucdRangeContains(p1.SC_BAMUM[0..p1.SC_BAMUM.len], cp); }
    if (name == "Bassa_Vah") { return ucdRangeContains(p1.SC_BASSA_VAH[0..p1.SC_BASSA_VAH.len], cp); }
    if (name == "Batak") { return ucdRangeContains(p1.SC_BATAK[0..p1.SC_BATAK.len], cp); }
    if (name == "Bengali") { return ucdRangeContains(p1.SC_BENGALI[0..p1.SC_BENGALI.len], cp); }
    if (name == "Bhaiksuki") { return ucdRangeContains(p1.SC_BHAIKSUKI[0..p1.SC_BHAIKSUKI.len], cp); }
    if (name == "Bopomofo") { return ucdRangeContains(p1.SC_BOPOMOFO[0..p1.SC_BOPOMOFO.len], cp); }
    if (name == "Brahmi") { return ucdRangeContains(p1.SC_BRAHMI[0..p1.SC_BRAHMI.len], cp); }
    if (name == "Braille") { return ucdRangeContains(p1.SC_BRAILLE[0..p1.SC_BRAILLE.len], cp); }
    if (name == "Buginese") { return ucdRangeContains(p1.SC_BUGINESE[0..p1.SC_BUGINESE.len], cp); }
    if (name == "Buhid") { return ucdRangeContains(p1.SC_BUHID[0..p1.SC_BUHID.len], cp); }
    if (name == "Canadian_Aboriginal") { return ucdRangeContains(p1.SC_CANADIAN_ABORIGINAL[0..p1.SC_CANADIAN_ABORIGINAL.len], cp); }
    if (name == "Carian") { return ucdRangeContains(p1.SC_CARIAN[0..p1.SC_CARIAN.len], cp); }
    if (name == "Caucasian_Albanian") { return ucdRangeContains(p1.SC_CAUCASIAN_ALBANIAN[0..p1.SC_CAUCASIAN_ALBANIAN.len], cp); }
    if (name == "Chakma") { return ucdRangeContains(p1.SC_CHAKMA[0..p1.SC_CHAKMA.len], cp); }
    if (name == "Cham") { return ucdRangeContains(p1.SC_CHAM[0..p1.SC_CHAM.len], cp); }
    if (name == "Cherokee") { return ucdRangeContains(p1.SC_CHEROKEE[0..p1.SC_CHEROKEE.len], cp); }
    if (name == "Chorasmian") { return ucdRangeContains(p1.SC_CHORASMIAN[0..p1.SC_CHORASMIAN.len], cp); }
    if (name == "Common") { return ucdRangeContains(p1.SC_COMMON[0..p1.SC_COMMON.len], cp); }
    if (name == "Coptic") { return ucdRangeContains(p1.SC_COPTIC[0..p1.SC_COPTIC.len], cp); }
    if (name == "Cuneiform") { return ucdRangeContains(p1.SC_CUNEIFORM[0..p1.SC_CUNEIFORM.len], cp); }
    if (name == "Cypriot") { return ucdRangeContains(p1.SC_CYPRIOT[0..p1.SC_CYPRIOT.len], cp); }
    if (name == "Cypro_Minoan") { return ucdRangeContains(p1.SC_CYPRO_MINOAN[0..p1.SC_CYPRO_MINOAN.len], cp); }
    if (name == "Cyrillic") { return ucdRangeContains(p1.SC_CYRILLIC[0..p1.SC_CYRILLIC.len], cp); }
    if (name == "Deseret") { return ucdRangeContains(p1.SC_DESERET[0..p1.SC_DESERET.len], cp); }
    if (name == "Devanagari") { return ucdRangeContains(p1.SC_DEVANAGARI[0..p1.SC_DEVANAGARI.len], cp); }
    if (name == "Dives_Akuru") { return ucdRangeContains(p1.SC_DIVES_AKURU[0..p1.SC_DIVES_AKURU.len], cp); }
    if (name == "Dogra") { return ucdRangeContains(p1.SC_DOGRA[0..p1.SC_DOGRA.len], cp); }
    if (name == "Duployan") { return ucdRangeContains(p1.SC_DUPLOYAN[0..p1.SC_DUPLOYAN.len], cp); }
    if (name == "Egyptian_Hieroglyphs") { return ucdRangeContains(p1.SC_EGYPTIAN_HIEROGLYPHS[0..p1.SC_EGYPTIAN_HIEROGLYPHS.len], cp); }
    if (name == "Elbasan") { return ucdRangeContains(p1.SC_ELBASAN[0..p1.SC_ELBASAN.len], cp); }
    if (name == "Elymaic") { return ucdRangeContains(p1.SC_ELYMAIC[0..p1.SC_ELYMAIC.len], cp); }
    if (name == "Ethiopic") { return ucdRangeContains(p1.SC_ETHIOPIC[0..p1.SC_ETHIOPIC.len], cp); }
    if (name == "Garay") { return ucdRangeContains(p1.SC_GARAY[0..p1.SC_GARAY.len], cp); }
    if (name == "Georgian") { return ucdRangeContains(p1.SC_GEORGIAN[0..p1.SC_GEORGIAN.len], cp); }
    if (name == "Glagolitic") { return ucdRangeContains(p1.SC_GLAGOLITIC[0..p1.SC_GLAGOLITIC.len], cp); }
    if (name == "Gothic") { return ucdRangeContains(p1.SC_GOTHIC[0..p1.SC_GOTHIC.len], cp); }
    if (name == "Grantha") { return ucdRangeContains(p1.SC_GRANTHA[0..p1.SC_GRANTHA.len], cp); }
    if (name == "Greek") { return ucdRangeContains(p1.SC_GREEK[0..p1.SC_GREEK.len], cp); }
    if (name == "Gujarati") { return ucdRangeContains(p1.SC_GUJARATI[0..p1.SC_GUJARATI.len], cp); }
    if (name == "Gunjala_Gondi") { return ucdRangeContains(p1.SC_GUNJALA_GONDI[0..p1.SC_GUNJALA_GONDI.len], cp); }
    if (name == "Gurmukhi") { return ucdRangeContains(p1.SC_GURMUKHI[0..p1.SC_GURMUKHI.len], cp); }
    if (name == "Gurung_Khema") { return ucdRangeContains(p1.SC_GURUNG_KHEMA[0..p1.SC_GURUNG_KHEMA.len], cp); }
    if (name == "Han") { return ucdRangeContains(p1.SC_HAN[0..p1.SC_HAN.len], cp); }
    if (name == "Hangul") { return ucdRangeContains(p1.SC_HANGUL[0..p1.SC_HANGUL.len], cp); }
    if (name == "Hanifi_Rohingya") { return ucdRangeContains(p1.SC_HANIFI_ROHINGYA[0..p1.SC_HANIFI_ROHINGYA.len], cp); }
    if (name == "Hanunoo") { return ucdRangeContains(p1.SC_HANUNOO[0..p1.SC_HANUNOO.len], cp); }
    if (name == "Hatran") { return ucdRangeContains(p1.SC_HATRAN[0..p1.SC_HATRAN.len], cp); }
    if (name == "Hebrew") { return ucdRangeContains(p1.SC_HEBREW[0..p1.SC_HEBREW.len], cp); }
    if (name == "Hiragana") { return ucdRangeContains(p1.SC_HIRAGANA[0..p1.SC_HIRAGANA.len], cp); }
    if (name == "Imperial_Aramaic") { return ucdRangeContains(p1.SC_IMPERIAL_ARAMAIC[0..p1.SC_IMPERIAL_ARAMAIC.len], cp); }
    if (name == "Inherited") { return ucdRangeContains(p1.SC_INHERITED[0..p1.SC_INHERITED.len], cp); }
    if (name == "Inscriptional_Pahlavi") { return ucdRangeContains(p1.SC_INSCRIPTIONAL_PAHLAVI[0..p1.SC_INSCRIPTIONAL_PAHLAVI.len], cp); }
    if (name == "Inscriptional_Parthian") { return ucdRangeContains(p1.SC_INSCRIPTIONAL_PARTHIAN[0..p1.SC_INSCRIPTIONAL_PARTHIAN.len], cp); }
    if (name == "Javanese") { return ucdRangeContains(p1.SC_JAVANESE[0..p1.SC_JAVANESE.len], cp); }
    if (name == "Kaithi") { return ucdRangeContains(p1.SC_KAITHI[0..p1.SC_KAITHI.len], cp); }
    if (name == "Kannada") { return ucdRangeContains(p1.SC_KANNADA[0..p1.SC_KANNADA.len], cp); }
    if (name == "Katakana") { return ucdRangeContains(p1.SC_KATAKANA[0..p1.SC_KATAKANA.len], cp); }
    if (name == "Kawi") { return ucdRangeContains(p1.SC_KAWI[0..p1.SC_KAWI.len], cp); }
    if (name == "Kayah_Li") { return ucdRangeContains(p1.SC_KAYAH_LI[0..p1.SC_KAYAH_LI.len], cp); }
    if (name == "Kharoshthi") { return ucdRangeContains(p1.SC_KHAROSHTHI[0..p1.SC_KHAROSHTHI.len], cp); }
    if (name == "Khitan_Small_Script") { return ucdRangeContains(p1.SC_KHITAN_SMALL_SCRIPT[0..p1.SC_KHITAN_SMALL_SCRIPT.len], cp); }
    if (name == "Khmer") { return ucdRangeContains(p1.SC_KHMER[0..p1.SC_KHMER.len], cp); }
    if (name == "Khojki") { return ucdRangeContains(p1.SC_KHOJKI[0..p1.SC_KHOJKI.len], cp); }
    if (name == "Khudawadi") { return ucdRangeContains(p1.SC_KHUDAWADI[0..p1.SC_KHUDAWADI.len], cp); }
    if (name == "Kirat_Rai") { return ucdRangeContains(p1.SC_KIRAT_RAI[0..p1.SC_KIRAT_RAI.len], cp); }
    if (name == "Lao") { return ucdRangeContains(p1.SC_LAO[0..p1.SC_LAO.len], cp); }
    if (name == "Latin") { return ucdRangeContains(p1.SC_LATIN[0..p1.SC_LATIN.len], cp); }
    if (name == "Lepcha") { return ucdRangeContains(p1.SC_LEPCHA[0..p1.SC_LEPCHA.len], cp); }
    if (name == "Limbu") { return ucdRangeContains(p1.SC_LIMBU[0..p1.SC_LIMBU.len], cp); }
    if (name == "Linear_A") { return ucdRangeContains(p1.SC_LINEAR_A[0..p1.SC_LINEAR_A.len], cp); }
    if (name == "Linear_B") { return ucdRangeContains(p1.SC_LINEAR_B[0..p1.SC_LINEAR_B.len], cp); }
    if (name == "Lisu") { return ucdRangeContains(p1.SC_LISU[0..p1.SC_LISU.len], cp); }
    if (name == "Lycian") { return ucdRangeContains(p1.SC_LYCIAN[0..p1.SC_LYCIAN.len], cp); }
    if (name == "Lydian") { return ucdRangeContains(p1.SC_LYDIAN[0..p1.SC_LYDIAN.len], cp); }
    if (name == "Mahajani") { return ucdRangeContains(p1.SC_MAHAJANI[0..p1.SC_MAHAJANI.len], cp); }
    if (name == "Makasar") { return ucdRangeContains(p1.SC_MAKASAR[0..p1.SC_MAKASAR.len], cp); }
    if (name == "Malayalam") { return ucdRangeContains(p1.SC_MALAYALAM[0..p1.SC_MALAYALAM.len], cp); }
    if (name == "Mandaic") { return ucdRangeContains(p1.SC_MANDAIC[0..p1.SC_MANDAIC.len], cp); }
    if (name == "Manichaean") { return ucdRangeContains(p1.SC_MANICHAEAN[0..p1.SC_MANICHAEAN.len], cp); }
    if (name == "Marchen") { return ucdRangeContains(p1.SC_MARCHEN[0..p1.SC_MARCHEN.len], cp); }
    if (name == "Masaram_Gondi") { return ucdRangeContains(p1.SC_MASARAM_GONDI[0..p1.SC_MASARAM_GONDI.len], cp); }
    if (name == "Medefaidrin") { return ucdRangeContains(p1.SC_MEDEFAIDRIN[0..p1.SC_MEDEFAIDRIN.len], cp); }
    if (name == "Meetei_Mayek") { return ucdRangeContains(p1.SC_MEETEI_MAYEK[0..p1.SC_MEETEI_MAYEK.len], cp); }
    if (name == "Mende_Kikakui") { return ucdRangeContains(p1.SC_MENDE_KIKAKUI[0..p1.SC_MENDE_KIKAKUI.len], cp); }
    if (name == "Meroitic_Cursive") { return ucdRangeContains(p1.SC_MEROITIC_CURSIVE[0..p1.SC_MEROITIC_CURSIVE.len], cp); }
    if (name == "Meroitic_Hieroglyphs") { return ucdRangeContains(p1.SC_MEROITIC_HIEROGLYPHS[0..p1.SC_MEROITIC_HIEROGLYPHS.len], cp); }
    if (name == "Miao") { return ucdRangeContains(p1.SC_MIAO[0..p1.SC_MIAO.len], cp); }
    if (name == "Modi") { return ucdRangeContains(p1.SC_MODI[0..p1.SC_MODI.len], cp); }
    if (name == "Mongolian") { return ucdRangeContains(p1.SC_MONGOLIAN[0..p1.SC_MONGOLIAN.len], cp); }
    if (name == "Mro") { return ucdRangeContains(p1.SC_MRO[0..p1.SC_MRO.len], cp); }
    if (name == "Multani") { return ucdRangeContains(p1.SC_MULTANI[0..p1.SC_MULTANI.len], cp); }
    if (name == "Myanmar") { return ucdRangeContains(p1.SC_MYANMAR[0..p1.SC_MYANMAR.len], cp); }
    if (name == "Nabataean") { return ucdRangeContains(p1.SC_NABATAEAN[0..p1.SC_NABATAEAN.len], cp); }
    if (name == "Nag_Mundari") { return ucdRangeContains(p1.SC_NAG_MUNDARI[0..p1.SC_NAG_MUNDARI.len], cp); }
    if (name == "Nandinagari") { return ucdRangeContains(p1.SC_NANDINAGARI[0..p1.SC_NANDINAGARI.len], cp); }
    if (name == "New_Tai_Lue") { return ucdRangeContains(p1.SC_NEW_TAI_LUE[0..p1.SC_NEW_TAI_LUE.len], cp); }
    if (name == "Newa") { return ucdRangeContains(p1.SC_NEWA[0..p1.SC_NEWA.len], cp); }
    if (name == "Nko") { return ucdRangeContains(p1.SC_NKO[0..p1.SC_NKO.len], cp); }
    if (name == "Nushu") { return ucdRangeContains(p1.SC_NUSHU[0..p1.SC_NUSHU.len], cp); }
    if (name == "Nyiakeng_Puachue_Hmong") { return ucdRangeContains(p1.SC_NYIAKENG_PUACHUE_HMONG[0..p1.SC_NYIAKENG_PUACHUE_HMONG.len], cp); }
    if (name == "Ogham") { return ucdRangeContains(p1.SC_OGHAM[0..p1.SC_OGHAM.len], cp); }
    if (name == "Ol_Chiki") { return ucdRangeContains(p1.SC_OL_CHIKI[0..p1.SC_OL_CHIKI.len], cp); }
    if (name == "Ol_Onal") { return ucdRangeContains(p1.SC_OL_ONAL[0..p1.SC_OL_ONAL.len], cp); }
    if (name == "Old_Hungarian") { return ucdRangeContains(p1.SC_OLD_HUNGARIAN[0..p1.SC_OLD_HUNGARIAN.len], cp); }
    if (name == "Old_Italic") { return ucdRangeContains(p1.SC_OLD_ITALIC[0..p1.SC_OLD_ITALIC.len], cp); }
    if (name == "Old_North_Arabian") { return ucdRangeContains(p1.SC_OLD_NORTH_ARABIAN[0..p1.SC_OLD_NORTH_ARABIAN.len], cp); }
    if (name == "Old_Permic") { return ucdRangeContains(p1.SC_OLD_PERMIC[0..p1.SC_OLD_PERMIC.len], cp); }
    if (name == "Old_Persian") { return ucdRangeContains(p1.SC_OLD_PERSIAN[0..p1.SC_OLD_PERSIAN.len], cp); }
    if (name == "Old_Sogdian") { return ucdRangeContains(p1.SC_OLD_SOGDIAN[0..p1.SC_OLD_SOGDIAN.len], cp); }
    if (name == "Old_South_Arabian") { return ucdRangeContains(p1.SC_OLD_SOUTH_ARABIAN[0..p1.SC_OLD_SOUTH_ARABIAN.len], cp); }
    if (name == "Old_Turkic") { return ucdRangeContains(p1.SC_OLD_TURKIC[0..p1.SC_OLD_TURKIC.len], cp); }
    if (name == "Old_Uyghur") { return ucdRangeContains(p1.SC_OLD_UYGHUR[0..p1.SC_OLD_UYGHUR.len], cp); }
    if (name == "Oriya") { return ucdRangeContains(p1.SC_ORIYA[0..p1.SC_ORIYA.len], cp); }
    if (name == "Osage") { return ucdRangeContains(p1.SC_OSAGE[0..p1.SC_OSAGE.len], cp); }
    if (name == "Osmanya") { return ucdRangeContains(p1.SC_OSMANYA[0..p1.SC_OSMANYA.len], cp); }
    if (name == "Pahawh_Hmong") { return ucdRangeContains(p1.SC_PAHAWH_HMONG[0..p1.SC_PAHAWH_HMONG.len], cp); }
    if (name == "Palmyrene") { return ucdRangeContains(p1.SC_PALMYRENE[0..p1.SC_PALMYRENE.len], cp); }
    if (name == "Pau_Cin_Hau") { return ucdRangeContains(p1.SC_PAU_CIN_HAU[0..p1.SC_PAU_CIN_HAU.len], cp); }
    if (name == "Phags_Pa") { return ucdRangeContains(p1.SC_PHAGS_PA[0..p1.SC_PHAGS_PA.len], cp); }
    if (name == "Phoenician") { return ucdRangeContains(p1.SC_PHOENICIAN[0..p1.SC_PHOENICIAN.len], cp); }
    if (name == "Psalter_Pahlavi") { return ucdRangeContains(p1.SC_PSALTER_PAHLAVI[0..p1.SC_PSALTER_PAHLAVI.len], cp); }
    if (name == "Rejang") { return ucdRangeContains(p1.SC_REJANG[0..p1.SC_REJANG.len], cp); }
    if (name == "Runic") { return ucdRangeContains(p1.SC_RUNIC[0..p1.SC_RUNIC.len], cp); }
    if (name == "Samaritan") { return ucdRangeContains(p1.SC_SAMARITAN[0..p1.SC_SAMARITAN.len], cp); }
    if (name == "Saurashtra") { return ucdRangeContains(p1.SC_SAURASHTRA[0..p1.SC_SAURASHTRA.len], cp); }
    if (name == "Sharada") { return ucdRangeContains(p1.SC_SHARADA[0..p1.SC_SHARADA.len], cp); }
    if (name == "Shavian") { return ucdRangeContains(p1.SC_SHAVIAN[0..p1.SC_SHAVIAN.len], cp); }
    if (name == "Siddham") { return ucdRangeContains(p1.SC_SIDDHAM[0..p1.SC_SIDDHAM.len], cp); }
    if (name == "SignWriting") { return ucdRangeContains(p1.SC_SIGNWRITING[0..p1.SC_SIGNWRITING.len], cp); }
    if (name == "Sinhala") { return ucdRangeContains(p1.SC_SINHALA[0..p1.SC_SINHALA.len], cp); }
    if (name == "Sogdian") { return ucdRangeContains(p1.SC_SOGDIAN[0..p1.SC_SOGDIAN.len], cp); }
    if (name == "Sora_Sompeng") { return ucdRangeContains(p1.SC_SORA_SOMPENG[0..p1.SC_SORA_SOMPENG.len], cp); }
    if (name == "Soyombo") { return ucdRangeContains(p1.SC_SOYOMBO[0..p1.SC_SOYOMBO.len], cp); }
    if (name == "Sundanese") { return ucdRangeContains(p2.SC_SUNDANESE[0..p2.SC_SUNDANESE.len], cp); }
    if (name == "Sunuwar") { return ucdRangeContains(p2.SC_SUNUWAR[0..p2.SC_SUNUWAR.len], cp); }
    if (name == "Syloti_Nagri") { return ucdRangeContains(p2.SC_SYLOTI_NAGRI[0..p2.SC_SYLOTI_NAGRI.len], cp); }
    if (name == "Syriac") { return ucdRangeContains(p2.SC_SYRIAC[0..p2.SC_SYRIAC.len], cp); }
    if (name == "Tagalog") { return ucdRangeContains(p2.SC_TAGALOG[0..p2.SC_TAGALOG.len], cp); }
    if (name == "Tagbanwa") { return ucdRangeContains(p2.SC_TAGBANWA[0..p2.SC_TAGBANWA.len], cp); }
    if (name == "Tai_Le") { return ucdRangeContains(p2.SC_TAI_LE[0..p2.SC_TAI_LE.len], cp); }
    if (name == "Tai_Tham") { return ucdRangeContains(p2.SC_TAI_THAM[0..p2.SC_TAI_THAM.len], cp); }
    if (name == "Tai_Viet") { return ucdRangeContains(p2.SC_TAI_VIET[0..p2.SC_TAI_VIET.len], cp); }
    if (name == "Takri") { return ucdRangeContains(p2.SC_TAKRI[0..p2.SC_TAKRI.len], cp); }
    if (name == "Tamil") { return ucdRangeContains(p2.SC_TAMIL[0..p2.SC_TAMIL.len], cp); }
    if (name == "Tangsa") { return ucdRangeContains(p2.SC_TANGSA[0..p2.SC_TANGSA.len], cp); }
    if (name == "Tangut") { return ucdRangeContains(p2.SC_TANGUT[0..p2.SC_TANGUT.len], cp); }
    if (name == "Telugu") { return ucdRangeContains(p2.SC_TELUGU[0..p2.SC_TELUGU.len], cp); }
    if (name == "Thaana") { return ucdRangeContains(p2.SC_THAANA[0..p2.SC_THAANA.len], cp); }
    if (name == "Thai") { return ucdRangeContains(p2.SC_THAI[0..p2.SC_THAI.len], cp); }
    if (name == "Tibetan") { return ucdRangeContains(p2.SC_TIBETAN[0..p2.SC_TIBETAN.len], cp); }
    if (name == "Tifinagh") { return ucdRangeContains(p2.SC_TIFINAGH[0..p2.SC_TIFINAGH.len], cp); }
    if (name == "Tirhuta") { return ucdRangeContains(p2.SC_TIRHUTA[0..p2.SC_TIRHUTA.len], cp); }
    if (name == "Todhri") { return ucdRangeContains(p2.SC_TODHRI[0..p2.SC_TODHRI.len], cp); }
    if (name == "Toto") { return ucdRangeContains(p2.SC_TOTO[0..p2.SC_TOTO.len], cp); }
    if (name == "Tulu_Tigalari") { return ucdRangeContains(p2.SC_TULU_TIGALARI[0..p2.SC_TULU_TIGALARI.len], cp); }
    if (name == "Ugaritic") { return ucdRangeContains(p2.SC_UGARITIC[0..p2.SC_UGARITIC.len], cp); }
    if (name == "Vai") { return ucdRangeContains(p2.SC_VAI[0..p2.SC_VAI.len], cp); }
    if (name == "Vithkuqi") { return ucdRangeContains(p2.SC_VITHKUQI[0..p2.SC_VITHKUQI.len], cp); }
    if (name == "Wancho") { return ucdRangeContains(p2.SC_WANCHO[0..p2.SC_WANCHO.len], cp); }
    if (name == "Warang_Citi") { return ucdRangeContains(p2.SC_WARANG_CITI[0..p2.SC_WARANG_CITI.len], cp); }
    if (name == "Yezidi") { return ucdRangeContains(p2.SC_YEZIDI[0..p2.SC_YEZIDI.len], cp); }
    if (name == "Yi") { return ucdRangeContains(p2.SC_YI[0..p2.SC_YI.len], cp); }
    if (name == "Zanabazar_Square") { return ucdRangeContains(p2.SC_ZANABAZAR_SQUARE[0..p2.SC_ZANABAZAR_SQUARE.len], cp); }
    return false;
}

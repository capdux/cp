// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Script_Extensions dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/script_extension.rs`).
const FEATURE_UNICODE_SCRIPT: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./script_extension_p1.cp";
export * from "./script_extension_p1.cp";
import * as p2 from "./script_extension_p2.cp";
export * from "./script_extension_p2.cp";

/// Looks up a `Unicode Script_Extensions` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupScriptExtensionContains` to query across all parts.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn lookupScriptExtension(name: string): ([]const UcdRange)? {
    if (name == "Adlam") { return p1.SCX_ADLAM[0..p1.SCX_ADLAM.len]; }
    if (name == "Ahom") { return p1.SCX_AHOM[0..p1.SCX_AHOM.len]; }
    if (name == "Anatolian_Hieroglyphs") { return p1.SCX_ANATOLIAN_HIEROGLYPHS[0..p1.SCX_ANATOLIAN_HIEROGLYPHS.len]; }
    if (name == "Arabic") { return p1.SCX_ARABIC[0..p1.SCX_ARABIC.len]; }
    if (name == "Armenian") { return p1.SCX_ARMENIAN[0..p1.SCX_ARMENIAN.len]; }
    if (name == "Avestan") { return p1.SCX_AVESTAN[0..p1.SCX_AVESTAN.len]; }
    if (name == "Balinese") { return p1.SCX_BALINESE[0..p1.SCX_BALINESE.len]; }
    if (name == "Bamum") { return p1.SCX_BAMUM[0..p1.SCX_BAMUM.len]; }
    if (name == "Bassa_Vah") { return p1.SCX_BASSA_VAH[0..p1.SCX_BASSA_VAH.len]; }
    if (name == "Batak") { return p1.SCX_BATAK[0..p1.SCX_BATAK.len]; }
    if (name == "Bengali") { return p1.SCX_BENGALI[0..p1.SCX_BENGALI.len]; }
    if (name == "Bhaiksuki") { return p1.SCX_BHAIKSUKI[0..p1.SCX_BHAIKSUKI.len]; }
    if (name == "Bopomofo") { return p1.SCX_BOPOMOFO[0..p1.SCX_BOPOMOFO.len]; }
    if (name == "Brahmi") { return p1.SCX_BRAHMI[0..p1.SCX_BRAHMI.len]; }
    if (name == "Braille") { return p1.SCX_BRAILLE[0..p1.SCX_BRAILLE.len]; }
    if (name == "Buginese") { return p1.SCX_BUGINESE[0..p1.SCX_BUGINESE.len]; }
    if (name == "Buhid") { return p1.SCX_BUHID[0..p1.SCX_BUHID.len]; }
    if (name == "Canadian_Aboriginal") { return p1.SCX_CANADIAN_ABORIGINAL[0..p1.SCX_CANADIAN_ABORIGINAL.len]; }
    if (name == "Carian") { return p1.SCX_CARIAN[0..p1.SCX_CARIAN.len]; }
    if (name == "Caucasian_Albanian") { return p1.SCX_CAUCASIAN_ALBANIAN[0..p1.SCX_CAUCASIAN_ALBANIAN.len]; }
    if (name == "Chakma") { return p1.SCX_CHAKMA[0..p1.SCX_CHAKMA.len]; }
    if (name == "Cham") { return p1.SCX_CHAM[0..p1.SCX_CHAM.len]; }
    if (name == "Cherokee") { return p1.SCX_CHEROKEE[0..p1.SCX_CHEROKEE.len]; }
    if (name == "Chorasmian") { return p1.SCX_CHORASMIAN[0..p1.SCX_CHORASMIAN.len]; }
    if (name == "Common") { return p1.SCX_COMMON[0..p1.SCX_COMMON.len]; }
    if (name == "Coptic") { return p1.SCX_COPTIC[0..p1.SCX_COPTIC.len]; }
    if (name == "Cuneiform") { return p1.SCX_CUNEIFORM[0..p1.SCX_CUNEIFORM.len]; }
    if (name == "Cypriot") { return p1.SCX_CYPRIOT[0..p1.SCX_CYPRIOT.len]; }
    if (name == "Cypro_Minoan") { return p1.SCX_CYPRO_MINOAN[0..p1.SCX_CYPRO_MINOAN.len]; }
    if (name == "Cyrillic") { return p1.SCX_CYRILLIC[0..p1.SCX_CYRILLIC.len]; }
    if (name == "Deseret") { return p1.SCX_DESERET[0..p1.SCX_DESERET.len]; }
    if (name == "Devanagari") { return p1.SCX_DEVANAGARI[0..p1.SCX_DEVANAGARI.len]; }
    if (name == "Dives_Akuru") { return p1.SCX_DIVES_AKURU[0..p1.SCX_DIVES_AKURU.len]; }
    if (name == "Dogra") { return p1.SCX_DOGRA[0..p1.SCX_DOGRA.len]; }
    if (name == "Duployan") { return p1.SCX_DUPLOYAN[0..p1.SCX_DUPLOYAN.len]; }
    if (name == "Egyptian_Hieroglyphs") { return p1.SCX_EGYPTIAN_HIEROGLYPHS[0..p1.SCX_EGYPTIAN_HIEROGLYPHS.len]; }
    if (name == "Elbasan") { return p1.SCX_ELBASAN[0..p1.SCX_ELBASAN.len]; }
    if (name == "Elymaic") { return p1.SCX_ELYMAIC[0..p1.SCX_ELYMAIC.len]; }
    if (name == "Ethiopic") { return p1.SCX_ETHIOPIC[0..p1.SCX_ETHIOPIC.len]; }
    if (name == "Garay") { return p1.SCX_GARAY[0..p1.SCX_GARAY.len]; }
    if (name == "Georgian") { return p1.SCX_GEORGIAN[0..p1.SCX_GEORGIAN.len]; }
    if (name == "Glagolitic") { return p1.SCX_GLAGOLITIC[0..p1.SCX_GLAGOLITIC.len]; }
    if (name == "Gothic") { return p1.SCX_GOTHIC[0..p1.SCX_GOTHIC.len]; }
    if (name == "Grantha") { return p1.SCX_GRANTHA[0..p1.SCX_GRANTHA.len]; }
    if (name == "Greek") { return p1.SCX_GREEK[0..p1.SCX_GREEK.len]; }
    if (name == "Gujarati") { return p1.SCX_GUJARATI[0..p1.SCX_GUJARATI.len]; }
    if (name == "Gunjala_Gondi") { return p1.SCX_GUNJALA_GONDI[0..p1.SCX_GUNJALA_GONDI.len]; }
    if (name == "Gurmukhi") { return p1.SCX_GURMUKHI[0..p1.SCX_GURMUKHI.len]; }
    if (name == "Gurung_Khema") { return p1.SCX_GURUNG_KHEMA[0..p1.SCX_GURUNG_KHEMA.len]; }
    if (name == "Han") { return p1.SCX_HAN[0..p1.SCX_HAN.len]; }
    if (name == "Hangul") { return p1.SCX_HANGUL[0..p1.SCX_HANGUL.len]; }
    if (name == "Hanifi_Rohingya") { return p1.SCX_HANIFI_ROHINGYA[0..p1.SCX_HANIFI_ROHINGYA.len]; }
    if (name == "Hanunoo") { return p1.SCX_HANUNOO[0..p1.SCX_HANUNOO.len]; }
    if (name == "Hatran") { return p1.SCX_HATRAN[0..p1.SCX_HATRAN.len]; }
    if (name == "Hebrew") { return p1.SCX_HEBREW[0..p1.SCX_HEBREW.len]; }
    if (name == "Hiragana") { return p1.SCX_HIRAGANA[0..p1.SCX_HIRAGANA.len]; }
    if (name == "Imperial_Aramaic") { return p1.SCX_IMPERIAL_ARAMAIC[0..p1.SCX_IMPERIAL_ARAMAIC.len]; }
    if (name == "Inherited") { return p1.SCX_INHERITED[0..p1.SCX_INHERITED.len]; }
    if (name == "Inscriptional_Pahlavi") { return p1.SCX_INSCRIPTIONAL_PAHLAVI[0..p1.SCX_INSCRIPTIONAL_PAHLAVI.len]; }
    if (name == "Inscriptional_Parthian") { return p1.SCX_INSCRIPTIONAL_PARTHIAN[0..p1.SCX_INSCRIPTIONAL_PARTHIAN.len]; }
    if (name == "Javanese") { return p1.SCX_JAVANESE[0..p1.SCX_JAVANESE.len]; }
    if (name == "Kaithi") { return p1.SCX_KAITHI[0..p1.SCX_KAITHI.len]; }
    if (name == "Kannada") { return p1.SCX_KANNADA[0..p1.SCX_KANNADA.len]; }
    if (name == "Katakana") { return p1.SCX_KATAKANA[0..p1.SCX_KATAKANA.len]; }
    if (name == "Kawi") { return p1.SCX_KAWI[0..p1.SCX_KAWI.len]; }
    if (name == "Kayah_Li") { return p1.SCX_KAYAH_LI[0..p1.SCX_KAYAH_LI.len]; }
    if (name == "Kharoshthi") { return p1.SCX_KHAROSHTHI[0..p1.SCX_KHAROSHTHI.len]; }
    if (name == "Khitan_Small_Script") { return p1.SCX_KHITAN_SMALL_SCRIPT[0..p1.SCX_KHITAN_SMALL_SCRIPT.len]; }
    if (name == "Khmer") { return p1.SCX_KHMER[0..p1.SCX_KHMER.len]; }
    if (name == "Khojki") { return p1.SCX_KHOJKI[0..p1.SCX_KHOJKI.len]; }
    if (name == "Khudawadi") { return p1.SCX_KHUDAWADI[0..p1.SCX_KHUDAWADI.len]; }
    if (name == "Kirat_Rai") { return p1.SCX_KIRAT_RAI[0..p1.SCX_KIRAT_RAI.len]; }
    if (name == "Lao") { return p1.SCX_LAO[0..p1.SCX_LAO.len]; }
    if (name == "Latin") { return p1.SCX_LATIN[0..p1.SCX_LATIN.len]; }
    if (name == "Lepcha") { return p1.SCX_LEPCHA[0..p1.SCX_LEPCHA.len]; }
    if (name == "Limbu") { return p1.SCX_LIMBU[0..p1.SCX_LIMBU.len]; }
    if (name == "Linear_A") { return p1.SCX_LINEAR_A[0..p1.SCX_LINEAR_A.len]; }
    if (name == "Linear_B") { return p1.SCX_LINEAR_B[0..p1.SCX_LINEAR_B.len]; }
    if (name == "Lisu") { return p1.SCX_LISU[0..p1.SCX_LISU.len]; }
    if (name == "Lycian") { return p1.SCX_LYCIAN[0..p1.SCX_LYCIAN.len]; }
    if (name == "Lydian") { return p1.SCX_LYDIAN[0..p1.SCX_LYDIAN.len]; }
    if (name == "Mahajani") { return p1.SCX_MAHAJANI[0..p1.SCX_MAHAJANI.len]; }
    if (name == "Makasar") { return p1.SCX_MAKASAR[0..p1.SCX_MAKASAR.len]; }
    if (name == "Malayalam") { return p1.SCX_MALAYALAM[0..p1.SCX_MALAYALAM.len]; }
    if (name == "Mandaic") { return p1.SCX_MANDAIC[0..p1.SCX_MANDAIC.len]; }
    if (name == "Manichaean") { return p1.SCX_MANICHAEAN[0..p1.SCX_MANICHAEAN.len]; }
    if (name == "Marchen") { return p1.SCX_MARCHEN[0..p1.SCX_MARCHEN.len]; }
    if (name == "Masaram_Gondi") { return p1.SCX_MASARAM_GONDI[0..p1.SCX_MASARAM_GONDI.len]; }
    if (name == "Medefaidrin") { return p1.SCX_MEDEFAIDRIN[0..p1.SCX_MEDEFAIDRIN.len]; }
    if (name == "Meetei_Mayek") { return p1.SCX_MEETEI_MAYEK[0..p1.SCX_MEETEI_MAYEK.len]; }
    if (name == "Mende_Kikakui") { return p1.SCX_MENDE_KIKAKUI[0..p1.SCX_MENDE_KIKAKUI.len]; }
    if (name == "Meroitic_Cursive") { return p1.SCX_MEROITIC_CURSIVE[0..p1.SCX_MEROITIC_CURSIVE.len]; }
    if (name == "Meroitic_Hieroglyphs") { return p1.SCX_MEROITIC_HIEROGLYPHS[0..p1.SCX_MEROITIC_HIEROGLYPHS.len]; }
    if (name == "Miao") { return p1.SCX_MIAO[0..p1.SCX_MIAO.len]; }
    if (name == "Modi") { return p1.SCX_MODI[0..p1.SCX_MODI.len]; }
    if (name == "Mongolian") { return p1.SCX_MONGOLIAN[0..p1.SCX_MONGOLIAN.len]; }
    if (name == "Mro") { return p1.SCX_MRO[0..p1.SCX_MRO.len]; }
    if (name == "Multani") { return p1.SCX_MULTANI[0..p1.SCX_MULTANI.len]; }
    if (name == "Myanmar") { return p1.SCX_MYANMAR[0..p1.SCX_MYANMAR.len]; }
    if (name == "Nabataean") { return p1.SCX_NABATAEAN[0..p1.SCX_NABATAEAN.len]; }
    if (name == "Nag_Mundari") { return p1.SCX_NAG_MUNDARI[0..p1.SCX_NAG_MUNDARI.len]; }
    if (name == "Nandinagari") { return p1.SCX_NANDINAGARI[0..p1.SCX_NANDINAGARI.len]; }
    if (name == "New_Tai_Lue") { return p1.SCX_NEW_TAI_LUE[0..p1.SCX_NEW_TAI_LUE.len]; }
    if (name == "Newa") { return p1.SCX_NEWA[0..p1.SCX_NEWA.len]; }
    if (name == "Nko") { return p2.SCX_NKO[0..p2.SCX_NKO.len]; }
    if (name == "Nushu") { return p2.SCX_NUSHU[0..p2.SCX_NUSHU.len]; }
    if (name == "Nyiakeng_Puachue_Hmong") { return p2.SCX_NYIAKENG_PUACHUE_HMONG[0..p2.SCX_NYIAKENG_PUACHUE_HMONG.len]; }
    if (name == "Ogham") { return p2.SCX_OGHAM[0..p2.SCX_OGHAM.len]; }
    if (name == "Ol_Chiki") { return p2.SCX_OL_CHIKI[0..p2.SCX_OL_CHIKI.len]; }
    if (name == "Ol_Onal") { return p2.SCX_OL_ONAL[0..p2.SCX_OL_ONAL.len]; }
    if (name == "Old_Hungarian") { return p2.SCX_OLD_HUNGARIAN[0..p2.SCX_OLD_HUNGARIAN.len]; }
    if (name == "Old_Italic") { return p2.SCX_OLD_ITALIC[0..p2.SCX_OLD_ITALIC.len]; }
    if (name == "Old_North_Arabian") { return p2.SCX_OLD_NORTH_ARABIAN[0..p2.SCX_OLD_NORTH_ARABIAN.len]; }
    if (name == "Old_Permic") { return p2.SCX_OLD_PERMIC[0..p2.SCX_OLD_PERMIC.len]; }
    if (name == "Old_Persian") { return p2.SCX_OLD_PERSIAN[0..p2.SCX_OLD_PERSIAN.len]; }
    if (name == "Old_Sogdian") { return p2.SCX_OLD_SOGDIAN[0..p2.SCX_OLD_SOGDIAN.len]; }
    if (name == "Old_South_Arabian") { return p2.SCX_OLD_SOUTH_ARABIAN[0..p2.SCX_OLD_SOUTH_ARABIAN.len]; }
    if (name == "Old_Turkic") { return p2.SCX_OLD_TURKIC[0..p2.SCX_OLD_TURKIC.len]; }
    if (name == "Old_Uyghur") { return p2.SCX_OLD_UYGHUR[0..p2.SCX_OLD_UYGHUR.len]; }
    if (name == "Oriya") { return p2.SCX_ORIYA[0..p2.SCX_ORIYA.len]; }
    if (name == "Osage") { return p2.SCX_OSAGE[0..p2.SCX_OSAGE.len]; }
    if (name == "Osmanya") { return p2.SCX_OSMANYA[0..p2.SCX_OSMANYA.len]; }
    if (name == "Pahawh_Hmong") { return p2.SCX_PAHAWH_HMONG[0..p2.SCX_PAHAWH_HMONG.len]; }
    if (name == "Palmyrene") { return p2.SCX_PALMYRENE[0..p2.SCX_PALMYRENE.len]; }
    if (name == "Pau_Cin_Hau") { return p2.SCX_PAU_CIN_HAU[0..p2.SCX_PAU_CIN_HAU.len]; }
    if (name == "Phags_Pa") { return p2.SCX_PHAGS_PA[0..p2.SCX_PHAGS_PA.len]; }
    if (name == "Phoenician") { return p2.SCX_PHOENICIAN[0..p2.SCX_PHOENICIAN.len]; }
    if (name == "Psalter_Pahlavi") { return p2.SCX_PSALTER_PAHLAVI[0..p2.SCX_PSALTER_PAHLAVI.len]; }
    if (name == "Rejang") { return p2.SCX_REJANG[0..p2.SCX_REJANG.len]; }
    if (name == "Runic") { return p2.SCX_RUNIC[0..p2.SCX_RUNIC.len]; }
    if (name == "Samaritan") { return p2.SCX_SAMARITAN[0..p2.SCX_SAMARITAN.len]; }
    if (name == "Saurashtra") { return p2.SCX_SAURASHTRA[0..p2.SCX_SAURASHTRA.len]; }
    if (name == "Sharada") { return p2.SCX_SHARADA[0..p2.SCX_SHARADA.len]; }
    if (name == "Shavian") { return p2.SCX_SHAVIAN[0..p2.SCX_SHAVIAN.len]; }
    if (name == "Siddham") { return p2.SCX_SIDDHAM[0..p2.SCX_SIDDHAM.len]; }
    if (name == "SignWriting") { return p2.SCX_SIGNWRITING[0..p2.SCX_SIGNWRITING.len]; }
    if (name == "Sinhala") { return p2.SCX_SINHALA[0..p2.SCX_SINHALA.len]; }
    if (name == "Sogdian") { return p2.SCX_SOGDIAN[0..p2.SCX_SOGDIAN.len]; }
    if (name == "Sora_Sompeng") { return p2.SCX_SORA_SOMPENG[0..p2.SCX_SORA_SOMPENG.len]; }
    if (name == "Soyombo") { return p2.SCX_SOYOMBO[0..p2.SCX_SOYOMBO.len]; }
    if (name == "Sundanese") { return p2.SCX_SUNDANESE[0..p2.SCX_SUNDANESE.len]; }
    if (name == "Sunuwar") { return p2.SCX_SUNUWAR[0..p2.SCX_SUNUWAR.len]; }
    if (name == "Syloti_Nagri") { return p2.SCX_SYLOTI_NAGRI[0..p2.SCX_SYLOTI_NAGRI.len]; }
    if (name == "Syriac") { return p2.SCX_SYRIAC[0..p2.SCX_SYRIAC.len]; }
    if (name == "Tagalog") { return p2.SCX_TAGALOG[0..p2.SCX_TAGALOG.len]; }
    if (name == "Tagbanwa") { return p2.SCX_TAGBANWA[0..p2.SCX_TAGBANWA.len]; }
    if (name == "Tai_Le") { return p2.SCX_TAI_LE[0..p2.SCX_TAI_LE.len]; }
    if (name == "Tai_Tham") { return p2.SCX_TAI_THAM[0..p2.SCX_TAI_THAM.len]; }
    if (name == "Tai_Viet") { return p2.SCX_TAI_VIET[0..p2.SCX_TAI_VIET.len]; }
    if (name == "Takri") { return p2.SCX_TAKRI[0..p2.SCX_TAKRI.len]; }
    if (name == "Tamil") { return p2.SCX_TAMIL[0..p2.SCX_TAMIL.len]; }
    if (name == "Tangsa") { return p2.SCX_TANGSA[0..p2.SCX_TANGSA.len]; }
    if (name == "Tangut") { return p2.SCX_TANGUT[0..p2.SCX_TANGUT.len]; }
    if (name == "Telugu") { return p2.SCX_TELUGU[0..p2.SCX_TELUGU.len]; }
    if (name == "Thaana") { return p2.SCX_THAANA[0..p2.SCX_THAANA.len]; }
    if (name == "Thai") { return p2.SCX_THAI[0..p2.SCX_THAI.len]; }
    if (name == "Tibetan") { return p2.SCX_TIBETAN[0..p2.SCX_TIBETAN.len]; }
    if (name == "Tifinagh") { return p2.SCX_TIFINAGH[0..p2.SCX_TIFINAGH.len]; }
    if (name == "Tirhuta") { return p2.SCX_TIRHUTA[0..p2.SCX_TIRHUTA.len]; }
    if (name == "Todhri") { return p2.SCX_TODHRI[0..p2.SCX_TODHRI.len]; }
    if (name == "Toto") { return p2.SCX_TOTO[0..p2.SCX_TOTO.len]; }
    if (name == "Tulu_Tigalari") { return p2.SCX_TULU_TIGALARI[0..p2.SCX_TULU_TIGALARI.len]; }
    if (name == "Ugaritic") { return p2.SCX_UGARITIC[0..p2.SCX_UGARITIC.len]; }
    if (name == "Vai") { return p2.SCX_VAI[0..p2.SCX_VAI.len]; }
    if (name == "Vithkuqi") { return p2.SCX_VITHKUQI[0..p2.SCX_VITHKUQI.len]; }
    if (name == "Wancho") { return p2.SCX_WANCHO[0..p2.SCX_WANCHO.len]; }
    if (name == "Warang_Citi") { return p2.SCX_WARANG_CITI[0..p2.SCX_WARANG_CITI.len]; }
    if (name == "Yezidi") { return p2.SCX_YEZIDI[0..p2.SCX_YEZIDI.len]; }
    if (name == "Yi") { return p2.SCX_YI[0..p2.SCX_YI.len]; }
    if (name == "Zanabazar_Square") { return p2.SCX_ZANABAZAR_SQUARE[0..p2.SCX_ZANABAZAR_SQUARE.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Script_Extensions` property value `name`.
@cfg(FEATURE_UNICODE_SCRIPT)
pub fn lookupScriptExtensionContains(name: string, cp: u32): bool {
    if (name == "Adlam") { return ucdRangeContains(p1.SCX_ADLAM[0..p1.SCX_ADLAM.len], cp); }
    if (name == "Ahom") { return ucdRangeContains(p1.SCX_AHOM[0..p1.SCX_AHOM.len], cp); }
    if (name == "Anatolian_Hieroglyphs") { return ucdRangeContains(p1.SCX_ANATOLIAN_HIEROGLYPHS[0..p1.SCX_ANATOLIAN_HIEROGLYPHS.len], cp); }
    if (name == "Arabic") { return ucdRangeContains(p1.SCX_ARABIC[0..p1.SCX_ARABIC.len], cp); }
    if (name == "Armenian") { return ucdRangeContains(p1.SCX_ARMENIAN[0..p1.SCX_ARMENIAN.len], cp); }
    if (name == "Avestan") { return ucdRangeContains(p1.SCX_AVESTAN[0..p1.SCX_AVESTAN.len], cp); }
    if (name == "Balinese") { return ucdRangeContains(p1.SCX_BALINESE[0..p1.SCX_BALINESE.len], cp); }
    if (name == "Bamum") { return ucdRangeContains(p1.SCX_BAMUM[0..p1.SCX_BAMUM.len], cp); }
    if (name == "Bassa_Vah") { return ucdRangeContains(p1.SCX_BASSA_VAH[0..p1.SCX_BASSA_VAH.len], cp); }
    if (name == "Batak") { return ucdRangeContains(p1.SCX_BATAK[0..p1.SCX_BATAK.len], cp); }
    if (name == "Bengali") { return ucdRangeContains(p1.SCX_BENGALI[0..p1.SCX_BENGALI.len], cp); }
    if (name == "Bhaiksuki") { return ucdRangeContains(p1.SCX_BHAIKSUKI[0..p1.SCX_BHAIKSUKI.len], cp); }
    if (name == "Bopomofo") { return ucdRangeContains(p1.SCX_BOPOMOFO[0..p1.SCX_BOPOMOFO.len], cp); }
    if (name == "Brahmi") { return ucdRangeContains(p1.SCX_BRAHMI[0..p1.SCX_BRAHMI.len], cp); }
    if (name == "Braille") { return ucdRangeContains(p1.SCX_BRAILLE[0..p1.SCX_BRAILLE.len], cp); }
    if (name == "Buginese") { return ucdRangeContains(p1.SCX_BUGINESE[0..p1.SCX_BUGINESE.len], cp); }
    if (name == "Buhid") { return ucdRangeContains(p1.SCX_BUHID[0..p1.SCX_BUHID.len], cp); }
    if (name == "Canadian_Aboriginal") { return ucdRangeContains(p1.SCX_CANADIAN_ABORIGINAL[0..p1.SCX_CANADIAN_ABORIGINAL.len], cp); }
    if (name == "Carian") { return ucdRangeContains(p1.SCX_CARIAN[0..p1.SCX_CARIAN.len], cp); }
    if (name == "Caucasian_Albanian") { return ucdRangeContains(p1.SCX_CAUCASIAN_ALBANIAN[0..p1.SCX_CAUCASIAN_ALBANIAN.len], cp); }
    if (name == "Chakma") { return ucdRangeContains(p1.SCX_CHAKMA[0..p1.SCX_CHAKMA.len], cp); }
    if (name == "Cham") { return ucdRangeContains(p1.SCX_CHAM[0..p1.SCX_CHAM.len], cp); }
    if (name == "Cherokee") { return ucdRangeContains(p1.SCX_CHEROKEE[0..p1.SCX_CHEROKEE.len], cp); }
    if (name == "Chorasmian") { return ucdRangeContains(p1.SCX_CHORASMIAN[0..p1.SCX_CHORASMIAN.len], cp); }
    if (name == "Common") { return ucdRangeContains(p1.SCX_COMMON[0..p1.SCX_COMMON.len], cp); }
    if (name == "Coptic") { return ucdRangeContains(p1.SCX_COPTIC[0..p1.SCX_COPTIC.len], cp); }
    if (name == "Cuneiform") { return ucdRangeContains(p1.SCX_CUNEIFORM[0..p1.SCX_CUNEIFORM.len], cp); }
    if (name == "Cypriot") { return ucdRangeContains(p1.SCX_CYPRIOT[0..p1.SCX_CYPRIOT.len], cp); }
    if (name == "Cypro_Minoan") { return ucdRangeContains(p1.SCX_CYPRO_MINOAN[0..p1.SCX_CYPRO_MINOAN.len], cp); }
    if (name == "Cyrillic") { return ucdRangeContains(p1.SCX_CYRILLIC[0..p1.SCX_CYRILLIC.len], cp); }
    if (name == "Deseret") { return ucdRangeContains(p1.SCX_DESERET[0..p1.SCX_DESERET.len], cp); }
    if (name == "Devanagari") { return ucdRangeContains(p1.SCX_DEVANAGARI[0..p1.SCX_DEVANAGARI.len], cp); }
    if (name == "Dives_Akuru") { return ucdRangeContains(p1.SCX_DIVES_AKURU[0..p1.SCX_DIVES_AKURU.len], cp); }
    if (name == "Dogra") { return ucdRangeContains(p1.SCX_DOGRA[0..p1.SCX_DOGRA.len], cp); }
    if (name == "Duployan") { return ucdRangeContains(p1.SCX_DUPLOYAN[0..p1.SCX_DUPLOYAN.len], cp); }
    if (name == "Egyptian_Hieroglyphs") { return ucdRangeContains(p1.SCX_EGYPTIAN_HIEROGLYPHS[0..p1.SCX_EGYPTIAN_HIEROGLYPHS.len], cp); }
    if (name == "Elbasan") { return ucdRangeContains(p1.SCX_ELBASAN[0..p1.SCX_ELBASAN.len], cp); }
    if (name == "Elymaic") { return ucdRangeContains(p1.SCX_ELYMAIC[0..p1.SCX_ELYMAIC.len], cp); }
    if (name == "Ethiopic") { return ucdRangeContains(p1.SCX_ETHIOPIC[0..p1.SCX_ETHIOPIC.len], cp); }
    if (name == "Garay") { return ucdRangeContains(p1.SCX_GARAY[0..p1.SCX_GARAY.len], cp); }
    if (name == "Georgian") { return ucdRangeContains(p1.SCX_GEORGIAN[0..p1.SCX_GEORGIAN.len], cp); }
    if (name == "Glagolitic") { return ucdRangeContains(p1.SCX_GLAGOLITIC[0..p1.SCX_GLAGOLITIC.len], cp); }
    if (name == "Gothic") { return ucdRangeContains(p1.SCX_GOTHIC[0..p1.SCX_GOTHIC.len], cp); }
    if (name == "Grantha") { return ucdRangeContains(p1.SCX_GRANTHA[0..p1.SCX_GRANTHA.len], cp); }
    if (name == "Greek") { return ucdRangeContains(p1.SCX_GREEK[0..p1.SCX_GREEK.len], cp); }
    if (name == "Gujarati") { return ucdRangeContains(p1.SCX_GUJARATI[0..p1.SCX_GUJARATI.len], cp); }
    if (name == "Gunjala_Gondi") { return ucdRangeContains(p1.SCX_GUNJALA_GONDI[0..p1.SCX_GUNJALA_GONDI.len], cp); }
    if (name == "Gurmukhi") { return ucdRangeContains(p1.SCX_GURMUKHI[0..p1.SCX_GURMUKHI.len], cp); }
    if (name == "Gurung_Khema") { return ucdRangeContains(p1.SCX_GURUNG_KHEMA[0..p1.SCX_GURUNG_KHEMA.len], cp); }
    if (name == "Han") { return ucdRangeContains(p1.SCX_HAN[0..p1.SCX_HAN.len], cp); }
    if (name == "Hangul") { return ucdRangeContains(p1.SCX_HANGUL[0..p1.SCX_HANGUL.len], cp); }
    if (name == "Hanifi_Rohingya") { return ucdRangeContains(p1.SCX_HANIFI_ROHINGYA[0..p1.SCX_HANIFI_ROHINGYA.len], cp); }
    if (name == "Hanunoo") { return ucdRangeContains(p1.SCX_HANUNOO[0..p1.SCX_HANUNOO.len], cp); }
    if (name == "Hatran") { return ucdRangeContains(p1.SCX_HATRAN[0..p1.SCX_HATRAN.len], cp); }
    if (name == "Hebrew") { return ucdRangeContains(p1.SCX_HEBREW[0..p1.SCX_HEBREW.len], cp); }
    if (name == "Hiragana") { return ucdRangeContains(p1.SCX_HIRAGANA[0..p1.SCX_HIRAGANA.len], cp); }
    if (name == "Imperial_Aramaic") { return ucdRangeContains(p1.SCX_IMPERIAL_ARAMAIC[0..p1.SCX_IMPERIAL_ARAMAIC.len], cp); }
    if (name == "Inherited") { return ucdRangeContains(p1.SCX_INHERITED[0..p1.SCX_INHERITED.len], cp); }
    if (name == "Inscriptional_Pahlavi") { return ucdRangeContains(p1.SCX_INSCRIPTIONAL_PAHLAVI[0..p1.SCX_INSCRIPTIONAL_PAHLAVI.len], cp); }
    if (name == "Inscriptional_Parthian") { return ucdRangeContains(p1.SCX_INSCRIPTIONAL_PARTHIAN[0..p1.SCX_INSCRIPTIONAL_PARTHIAN.len], cp); }
    if (name == "Javanese") { return ucdRangeContains(p1.SCX_JAVANESE[0..p1.SCX_JAVANESE.len], cp); }
    if (name == "Kaithi") { return ucdRangeContains(p1.SCX_KAITHI[0..p1.SCX_KAITHI.len], cp); }
    if (name == "Kannada") { return ucdRangeContains(p1.SCX_KANNADA[0..p1.SCX_KANNADA.len], cp); }
    if (name == "Katakana") { return ucdRangeContains(p1.SCX_KATAKANA[0..p1.SCX_KATAKANA.len], cp); }
    if (name == "Kawi") { return ucdRangeContains(p1.SCX_KAWI[0..p1.SCX_KAWI.len], cp); }
    if (name == "Kayah_Li") { return ucdRangeContains(p1.SCX_KAYAH_LI[0..p1.SCX_KAYAH_LI.len], cp); }
    if (name == "Kharoshthi") { return ucdRangeContains(p1.SCX_KHAROSHTHI[0..p1.SCX_KHAROSHTHI.len], cp); }
    if (name == "Khitan_Small_Script") { return ucdRangeContains(p1.SCX_KHITAN_SMALL_SCRIPT[0..p1.SCX_KHITAN_SMALL_SCRIPT.len], cp); }
    if (name == "Khmer") { return ucdRangeContains(p1.SCX_KHMER[0..p1.SCX_KHMER.len], cp); }
    if (name == "Khojki") { return ucdRangeContains(p1.SCX_KHOJKI[0..p1.SCX_KHOJKI.len], cp); }
    if (name == "Khudawadi") { return ucdRangeContains(p1.SCX_KHUDAWADI[0..p1.SCX_KHUDAWADI.len], cp); }
    if (name == "Kirat_Rai") { return ucdRangeContains(p1.SCX_KIRAT_RAI[0..p1.SCX_KIRAT_RAI.len], cp); }
    if (name == "Lao") { return ucdRangeContains(p1.SCX_LAO[0..p1.SCX_LAO.len], cp); }
    if (name == "Latin") { return ucdRangeContains(p1.SCX_LATIN[0..p1.SCX_LATIN.len], cp); }
    if (name == "Lepcha") { return ucdRangeContains(p1.SCX_LEPCHA[0..p1.SCX_LEPCHA.len], cp); }
    if (name == "Limbu") { return ucdRangeContains(p1.SCX_LIMBU[0..p1.SCX_LIMBU.len], cp); }
    if (name == "Linear_A") { return ucdRangeContains(p1.SCX_LINEAR_A[0..p1.SCX_LINEAR_A.len], cp); }
    if (name == "Linear_B") { return ucdRangeContains(p1.SCX_LINEAR_B[0..p1.SCX_LINEAR_B.len], cp); }
    if (name == "Lisu") { return ucdRangeContains(p1.SCX_LISU[0..p1.SCX_LISU.len], cp); }
    if (name == "Lycian") { return ucdRangeContains(p1.SCX_LYCIAN[0..p1.SCX_LYCIAN.len], cp); }
    if (name == "Lydian") { return ucdRangeContains(p1.SCX_LYDIAN[0..p1.SCX_LYDIAN.len], cp); }
    if (name == "Mahajani") { return ucdRangeContains(p1.SCX_MAHAJANI[0..p1.SCX_MAHAJANI.len], cp); }
    if (name == "Makasar") { return ucdRangeContains(p1.SCX_MAKASAR[0..p1.SCX_MAKASAR.len], cp); }
    if (name == "Malayalam") { return ucdRangeContains(p1.SCX_MALAYALAM[0..p1.SCX_MALAYALAM.len], cp); }
    if (name == "Mandaic") { return ucdRangeContains(p1.SCX_MANDAIC[0..p1.SCX_MANDAIC.len], cp); }
    if (name == "Manichaean") { return ucdRangeContains(p1.SCX_MANICHAEAN[0..p1.SCX_MANICHAEAN.len], cp); }
    if (name == "Marchen") { return ucdRangeContains(p1.SCX_MARCHEN[0..p1.SCX_MARCHEN.len], cp); }
    if (name == "Masaram_Gondi") { return ucdRangeContains(p1.SCX_MASARAM_GONDI[0..p1.SCX_MASARAM_GONDI.len], cp); }
    if (name == "Medefaidrin") { return ucdRangeContains(p1.SCX_MEDEFAIDRIN[0..p1.SCX_MEDEFAIDRIN.len], cp); }
    if (name == "Meetei_Mayek") { return ucdRangeContains(p1.SCX_MEETEI_MAYEK[0..p1.SCX_MEETEI_MAYEK.len], cp); }
    if (name == "Mende_Kikakui") { return ucdRangeContains(p1.SCX_MENDE_KIKAKUI[0..p1.SCX_MENDE_KIKAKUI.len], cp); }
    if (name == "Meroitic_Cursive") { return ucdRangeContains(p1.SCX_MEROITIC_CURSIVE[0..p1.SCX_MEROITIC_CURSIVE.len], cp); }
    if (name == "Meroitic_Hieroglyphs") { return ucdRangeContains(p1.SCX_MEROITIC_HIEROGLYPHS[0..p1.SCX_MEROITIC_HIEROGLYPHS.len], cp); }
    if (name == "Miao") { return ucdRangeContains(p1.SCX_MIAO[0..p1.SCX_MIAO.len], cp); }
    if (name == "Modi") { return ucdRangeContains(p1.SCX_MODI[0..p1.SCX_MODI.len], cp); }
    if (name == "Mongolian") { return ucdRangeContains(p1.SCX_MONGOLIAN[0..p1.SCX_MONGOLIAN.len], cp); }
    if (name == "Mro") { return ucdRangeContains(p1.SCX_MRO[0..p1.SCX_MRO.len], cp); }
    if (name == "Multani") { return ucdRangeContains(p1.SCX_MULTANI[0..p1.SCX_MULTANI.len], cp); }
    if (name == "Myanmar") { return ucdRangeContains(p1.SCX_MYANMAR[0..p1.SCX_MYANMAR.len], cp); }
    if (name == "Nabataean") { return ucdRangeContains(p1.SCX_NABATAEAN[0..p1.SCX_NABATAEAN.len], cp); }
    if (name == "Nag_Mundari") { return ucdRangeContains(p1.SCX_NAG_MUNDARI[0..p1.SCX_NAG_MUNDARI.len], cp); }
    if (name == "Nandinagari") { return ucdRangeContains(p1.SCX_NANDINAGARI[0..p1.SCX_NANDINAGARI.len], cp); }
    if (name == "New_Tai_Lue") { return ucdRangeContains(p1.SCX_NEW_TAI_LUE[0..p1.SCX_NEW_TAI_LUE.len], cp); }
    if (name == "Newa") { return ucdRangeContains(p1.SCX_NEWA[0..p1.SCX_NEWA.len], cp); }
    if (name == "Nko") { return ucdRangeContains(p2.SCX_NKO[0..p2.SCX_NKO.len], cp); }
    if (name == "Nushu") { return ucdRangeContains(p2.SCX_NUSHU[0..p2.SCX_NUSHU.len], cp); }
    if (name == "Nyiakeng_Puachue_Hmong") { return ucdRangeContains(p2.SCX_NYIAKENG_PUACHUE_HMONG[0..p2.SCX_NYIAKENG_PUACHUE_HMONG.len], cp); }
    if (name == "Ogham") { return ucdRangeContains(p2.SCX_OGHAM[0..p2.SCX_OGHAM.len], cp); }
    if (name == "Ol_Chiki") { return ucdRangeContains(p2.SCX_OL_CHIKI[0..p2.SCX_OL_CHIKI.len], cp); }
    if (name == "Ol_Onal") { return ucdRangeContains(p2.SCX_OL_ONAL[0..p2.SCX_OL_ONAL.len], cp); }
    if (name == "Old_Hungarian") { return ucdRangeContains(p2.SCX_OLD_HUNGARIAN[0..p2.SCX_OLD_HUNGARIAN.len], cp); }
    if (name == "Old_Italic") { return ucdRangeContains(p2.SCX_OLD_ITALIC[0..p2.SCX_OLD_ITALIC.len], cp); }
    if (name == "Old_North_Arabian") { return ucdRangeContains(p2.SCX_OLD_NORTH_ARABIAN[0..p2.SCX_OLD_NORTH_ARABIAN.len], cp); }
    if (name == "Old_Permic") { return ucdRangeContains(p2.SCX_OLD_PERMIC[0..p2.SCX_OLD_PERMIC.len], cp); }
    if (name == "Old_Persian") { return ucdRangeContains(p2.SCX_OLD_PERSIAN[0..p2.SCX_OLD_PERSIAN.len], cp); }
    if (name == "Old_Sogdian") { return ucdRangeContains(p2.SCX_OLD_SOGDIAN[0..p2.SCX_OLD_SOGDIAN.len], cp); }
    if (name == "Old_South_Arabian") { return ucdRangeContains(p2.SCX_OLD_SOUTH_ARABIAN[0..p2.SCX_OLD_SOUTH_ARABIAN.len], cp); }
    if (name == "Old_Turkic") { return ucdRangeContains(p2.SCX_OLD_TURKIC[0..p2.SCX_OLD_TURKIC.len], cp); }
    if (name == "Old_Uyghur") { return ucdRangeContains(p2.SCX_OLD_UYGHUR[0..p2.SCX_OLD_UYGHUR.len], cp); }
    if (name == "Oriya") { return ucdRangeContains(p2.SCX_ORIYA[0..p2.SCX_ORIYA.len], cp); }
    if (name == "Osage") { return ucdRangeContains(p2.SCX_OSAGE[0..p2.SCX_OSAGE.len], cp); }
    if (name == "Osmanya") { return ucdRangeContains(p2.SCX_OSMANYA[0..p2.SCX_OSMANYA.len], cp); }
    if (name == "Pahawh_Hmong") { return ucdRangeContains(p2.SCX_PAHAWH_HMONG[0..p2.SCX_PAHAWH_HMONG.len], cp); }
    if (name == "Palmyrene") { return ucdRangeContains(p2.SCX_PALMYRENE[0..p2.SCX_PALMYRENE.len], cp); }
    if (name == "Pau_Cin_Hau") { return ucdRangeContains(p2.SCX_PAU_CIN_HAU[0..p2.SCX_PAU_CIN_HAU.len], cp); }
    if (name == "Phags_Pa") { return ucdRangeContains(p2.SCX_PHAGS_PA[0..p2.SCX_PHAGS_PA.len], cp); }
    if (name == "Phoenician") { return ucdRangeContains(p2.SCX_PHOENICIAN[0..p2.SCX_PHOENICIAN.len], cp); }
    if (name == "Psalter_Pahlavi") { return ucdRangeContains(p2.SCX_PSALTER_PAHLAVI[0..p2.SCX_PSALTER_PAHLAVI.len], cp); }
    if (name == "Rejang") { return ucdRangeContains(p2.SCX_REJANG[0..p2.SCX_REJANG.len], cp); }
    if (name == "Runic") { return ucdRangeContains(p2.SCX_RUNIC[0..p2.SCX_RUNIC.len], cp); }
    if (name == "Samaritan") { return ucdRangeContains(p2.SCX_SAMARITAN[0..p2.SCX_SAMARITAN.len], cp); }
    if (name == "Saurashtra") { return ucdRangeContains(p2.SCX_SAURASHTRA[0..p2.SCX_SAURASHTRA.len], cp); }
    if (name == "Sharada") { return ucdRangeContains(p2.SCX_SHARADA[0..p2.SCX_SHARADA.len], cp); }
    if (name == "Shavian") { return ucdRangeContains(p2.SCX_SHAVIAN[0..p2.SCX_SHAVIAN.len], cp); }
    if (name == "Siddham") { return ucdRangeContains(p2.SCX_SIDDHAM[0..p2.SCX_SIDDHAM.len], cp); }
    if (name == "SignWriting") { return ucdRangeContains(p2.SCX_SIGNWRITING[0..p2.SCX_SIGNWRITING.len], cp); }
    if (name == "Sinhala") { return ucdRangeContains(p2.SCX_SINHALA[0..p2.SCX_SINHALA.len], cp); }
    if (name == "Sogdian") { return ucdRangeContains(p2.SCX_SOGDIAN[0..p2.SCX_SOGDIAN.len], cp); }
    if (name == "Sora_Sompeng") { return ucdRangeContains(p2.SCX_SORA_SOMPENG[0..p2.SCX_SORA_SOMPENG.len], cp); }
    if (name == "Soyombo") { return ucdRangeContains(p2.SCX_SOYOMBO[0..p2.SCX_SOYOMBO.len], cp); }
    if (name == "Sundanese") { return ucdRangeContains(p2.SCX_SUNDANESE[0..p2.SCX_SUNDANESE.len], cp); }
    if (name == "Sunuwar") { return ucdRangeContains(p2.SCX_SUNUWAR[0..p2.SCX_SUNUWAR.len], cp); }
    if (name == "Syloti_Nagri") { return ucdRangeContains(p2.SCX_SYLOTI_NAGRI[0..p2.SCX_SYLOTI_NAGRI.len], cp); }
    if (name == "Syriac") { return ucdRangeContains(p2.SCX_SYRIAC[0..p2.SCX_SYRIAC.len], cp); }
    if (name == "Tagalog") { return ucdRangeContains(p2.SCX_TAGALOG[0..p2.SCX_TAGALOG.len], cp); }
    if (name == "Tagbanwa") { return ucdRangeContains(p2.SCX_TAGBANWA[0..p2.SCX_TAGBANWA.len], cp); }
    if (name == "Tai_Le") { return ucdRangeContains(p2.SCX_TAI_LE[0..p2.SCX_TAI_LE.len], cp); }
    if (name == "Tai_Tham") { return ucdRangeContains(p2.SCX_TAI_THAM[0..p2.SCX_TAI_THAM.len], cp); }
    if (name == "Tai_Viet") { return ucdRangeContains(p2.SCX_TAI_VIET[0..p2.SCX_TAI_VIET.len], cp); }
    if (name == "Takri") { return ucdRangeContains(p2.SCX_TAKRI[0..p2.SCX_TAKRI.len], cp); }
    if (name == "Tamil") { return ucdRangeContains(p2.SCX_TAMIL[0..p2.SCX_TAMIL.len], cp); }
    if (name == "Tangsa") { return ucdRangeContains(p2.SCX_TANGSA[0..p2.SCX_TANGSA.len], cp); }
    if (name == "Tangut") { return ucdRangeContains(p2.SCX_TANGUT[0..p2.SCX_TANGUT.len], cp); }
    if (name == "Telugu") { return ucdRangeContains(p2.SCX_TELUGU[0..p2.SCX_TELUGU.len], cp); }
    if (name == "Thaana") { return ucdRangeContains(p2.SCX_THAANA[0..p2.SCX_THAANA.len], cp); }
    if (name == "Thai") { return ucdRangeContains(p2.SCX_THAI[0..p2.SCX_THAI.len], cp); }
    if (name == "Tibetan") { return ucdRangeContains(p2.SCX_TIBETAN[0..p2.SCX_TIBETAN.len], cp); }
    if (name == "Tifinagh") { return ucdRangeContains(p2.SCX_TIFINAGH[0..p2.SCX_TIFINAGH.len], cp); }
    if (name == "Tirhuta") { return ucdRangeContains(p2.SCX_TIRHUTA[0..p2.SCX_TIRHUTA.len], cp); }
    if (name == "Todhri") { return ucdRangeContains(p2.SCX_TODHRI[0..p2.SCX_TODHRI.len], cp); }
    if (name == "Toto") { return ucdRangeContains(p2.SCX_TOTO[0..p2.SCX_TOTO.len], cp); }
    if (name == "Tulu_Tigalari") { return ucdRangeContains(p2.SCX_TULU_TIGALARI[0..p2.SCX_TULU_TIGALARI.len], cp); }
    if (name == "Ugaritic") { return ucdRangeContains(p2.SCX_UGARITIC[0..p2.SCX_UGARITIC.len], cp); }
    if (name == "Vai") { return ucdRangeContains(p2.SCX_VAI[0..p2.SCX_VAI.len], cp); }
    if (name == "Vithkuqi") { return ucdRangeContains(p2.SCX_VITHKUQI[0..p2.SCX_VITHKUQI.len], cp); }
    if (name == "Wancho") { return ucdRangeContains(p2.SCX_WANCHO[0..p2.SCX_WANCHO.len], cp); }
    if (name == "Warang_Citi") { return ucdRangeContains(p2.SCX_WARANG_CITI[0..p2.SCX_WARANG_CITI.len], cp); }
    if (name == "Yezidi") { return ucdRangeContains(p2.SCX_YEZIDI[0..p2.SCX_YEZIDI.len], cp); }
    if (name == "Yi") { return ucdRangeContains(p2.SCX_YI[0..p2.SCX_YI.len], cp); }
    if (name == "Zanabazar_Square") { return ucdRangeContains(p2.SCX_ZANABAZAR_SQUARE[0..p2.SCX_ZANABAZAR_SQUARE.len], cp); }
    return false;
}

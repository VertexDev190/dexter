/* strings.h - every text the player sees, in Turkish and English.
 * One ID per text; the two tables use designated initializers, so an entry can not slip
 * to another ID. A table entry that is a format string must take the same arguments, in
 * the same order, in both languages: tests/test_logic.c checks that, and that no entry
 * is missing. The log stays English and is not in here.
 * S(STR_X) returns the text in the active language; dx_lang_set() switches at run time. */
#ifndef DEXTER_STRINGS_H
#define DEXTER_STRINGS_H

#include <wchar.h>

enum { DX_LANG_TR, DX_LANG_EN, DX_LANG_COUNT };

enum {
    /* tabs */
    STR_TAB_STATUS, STR_TAB_TARGET, STR_TAB_CARRY, STR_TAB_LEVEL, STR_TAB_MARKET, STR_TAB_HISTORY, STR_TAB_SETTINGS,
    /* common words */
    STR_ON, STR_OFF, STR_NONE_UP, STR_NONE, STR_ACTIVE, STR_YES_UP, STR_ENTER_TWICE, STR_APP_HINT,
    /* bag states */
    STR_BAG_GROUND, STR_BAG_HAND, STR_BAG_THROWN, STR_BAG_TRUNK, STR_BAG_BOAT, STR_BAG_LAKE,
    /* menu corners */
    STR_POS_TL, STR_POS_TR, STR_POS_BL, STR_POS_BR,
    /* rule names (level-up message) */
    STR_RULE_POLICE2, STR_RULE_SILENT, STR_RULE_PATROL, STR_RULE_DOUBLE, STR_RULE_MASTER,
    /* events */
    STR_EV_RAIN_L, STR_EV_RUSH_L, STR_EV_CONTRACT_L, STR_EV_HOTZONE_L, STR_EV_QUIET_L,
    STR_EV_RAIN, STR_EV_RUSH, STR_EV_CONTRACT, STR_EV_HOTZONE, STR_EV_QUIET,
    /* gear and weapons */
    STR_GEAR_SPEED, STR_GEAR_SILENT, STR_GEAR_TRUNK, STR_GEAR_PHONE,
    STR_GEARS_SPEED, STR_GEARS_SILENT, STR_GEARS_TRUNK, STR_GEARS_PHONE,
    STR_GEARD_SPEED, STR_GEARD_SILENT, STR_GEARD_TRUNK, STR_GEARD_PHONE,
    STR_WPN_KNIFE, STR_WPN_PISTOL, STR_WPN_RIFLE, STR_WPNS_PISTOL,
    /* corpse */
    STR_CORPSE_ALIVE, STR_CORPSE_DEAD, STR_CORPSE_BAGGED,
    /* STATUS tab */
    STR_SEC_SYSTEM, STR_L_NATIVE, STR_V_HOOKED, STR_V_READONLY, STR_V_SEARCHING, STR_L_BASE,
    STR_SEC_ROOM, STR_L_KILLROOM, STR_V_ROOM_SET, STR_A_ROOM_SET, STR_A_ROOM_GPS,
    STR_SEC_COUNTER, STR_L_SLAY_COUNT, STR_L_CORPSE, STR_L_BEST, STR_L_AVG, STR_V_AVG, STR_L_LATE, STR_L_CLEAN, STR_V_CLEAN,
    STR_L_HOT, STR_L_ESCAPES, STR_L_CANCELLED,
    STR_SEC_CLOCK, STR_L_CLOCK, STR_V_NIGHT, STR_V_DAY, STR_V_CLOCK_GAME, STR_V_CLOCK_PICK, STR_V_CLOCK_UNKNOWN,
    STR_V_CLOCK_SEARCH, STR_A_SKIP_NIGHT, STR_V_SKIP_NIGHT, STR_L_CAND, STR_A_CLK_H, STR_A_CLK_M, STR_A_CLK_SCAN,
    STR_V_CLK_FIRST, STR_L_WITNESS,
    /* TARGET tab */
    STR_SEC_TARGET, STR_L_SEL_TARGET, STR_L_DIST, STR_L_PULSE, STR_V_PULSE_HP, STR_SEC_ACTIONS, STR_A_PICK_NPC, STR_A_SEAT,
    STR_A_TELEPORT, STR_A_SHRED,
    /* CARRY tab */
    STR_SEC_BAGS, STR_A_CANCEL, STR_V_CANCEL_ARMED, STR_L_BAG, STR_V_BAG_UNTRACKED, STR_V_BAG_VISIBLE, STR_SEC_STATE,
    STR_L_NEXT, STR_A_ACTION_SHORT, STR_L_BAG_MODEL, STR_A_CLONE_BAG, STR_V_BAG_MODEL_NONE,
    /* LEVEL tab */
    STR_SEC_LEVEL, STR_L_LEVEL, STR_L_SLAY, STR_L_NEXT_LEVEL, STR_V_NEXT_LEVEL, STR_V_TOP_LEVEL, STR_SEC_RULES, STR_L_RULE,
    STR_R1, STR_R3, STR_R5, STR_R7, STR_R9, STR_R10, STR_W1, STR_W3, STR_W5, STR_W7, STR_W9, STR_W10,
    STR_V_EARNED, STR_V_OPEN, STR_V_LOCKED,
    STR_SEC_PAY, STR_L_PAY_BASE, STR_L_PAY_CLEAN, STR_L_PAY_FAST, STR_L_PAY_WIT, STR_L_PAY_LATE, STR_L_STREAK, STR_V_STREAK,
    STR_SEC_THIS_JOB, STR_L_EVENT, STR_L_TARGETS,
    /* MARKET tab */
    STR_SEC_MARKET, STR_L_CASH, STR_L_LAST_JOB, STR_SEC_GEAR, STR_SEC_WEAPON, STR_L_WEAPON_NOW, STR_L_UPGRADE_TO, STR_L_UPGRADE,
    STR_V_TOP, STR_L_EFFECT, STR_V_EFFECT, STR_SEC_SUPPLIES, STR_A_BRIBE_BUY, STR_V_BRIBE_BUY, STR_A_BRIBE_USE,
    STR_V_NO_ENVELOPE, STR_V_BRIBE_STARS, STR_V_NOT_WANTED, STR_A_BUY_TIME, STR_V_BOUGHT, STR_V_NO_JOB_PRICE, STR_A_CLEANER,
    STR_A_INSURE,
    /* HISTORY tab */
    STR_SEC_RECORDS, STR_L_BEST_STREAK, STR_L_BEST_PAY, STR_L_EARNED, STR_SEC_VICTIMS, STR_L_NO_RECORDS, STR_SEC_FILE,
    STR_L_FULL_LIST,
    /* SETTINGS tab */
    STR_SEC_MENU, STR_L_MENU_SCALE, STR_L_POSITION, STR_L_HUD, STR_L_LANGUAGE, STR_L_NIGHT_ONLY, STR_L_TIME_LIMIT, STR_V_MIN,
    STR_SEC_POLICE, STR_L_POLICE_ON, STR_V_POLICE_ON, STR_L_STARS_NOW, STR_L_WANTED_SCORE, STR_L_GAME_WIT, STR_V_REPORTING,
    STR_L_NAT_TABLE, STR_V_NAT_N, STR_V_NOT_BUILT, STR_SEC_KEYS,
    STR_K_MENU, STR_K_HUD, STR_K_TELEPORT, STR_K_ROOM, STR_K_ROOM_GPS, STR_K_SEAT, STR_K_TARGET, STR_K_ACTION,
    STR_FOOTER,
    /* HUD */
    STR_H_HOOKED, STR_H_READONLY, STR_H_SEARCHING, STR_H_TARGET, STR_H_TARGET_V, STR_H_CORPSE, STR_H_BAGS, STR_H_SLAY,
    STR_H_SLAY_STREAK, STR_H_SLAY_ROOM, STR_H_ROOM_SET, STR_H_TIME, STR_H_TIME_UP, STR_H_UNLIMITED, STR_H_LEFT_POLICE,
    STR_H_LEFT, STR_H_NIGHT, STR_H_DAY, STR_H_CLOCK_UNK, STR_H_WIT, STR_H_WIT_YES, STR_H_WIT_NO, STR_H_POLICE, STR_H_FLEE,
    STR_H_PATROL, STR_H_STARS, STR_H_CLEAN, STR_H_GEAR, STR_H_GEAR_NONE,
    /* toasts */
    STR_T_EVENT, STR_T_DOUBLE, STR_T_PATROL_PHONE, STR_T_PATROL, STR_T_PATROL_NEAR, STR_T_PATROL_FAR, STR_T_PATROL_SAW,
    STR_T_PATROL_PASSED, STR_T_POLICE_CUT, STR_T_SEARCH, STR_T_ESCAPED, STR_T_TIME_UP, STR_T_LATE_INS, STR_T_LATE,
    STR_T_CLEAN_MULT, STR_T_CLEAN, STR_T_HOT, STR_T_SLAY, STR_T_MASTER, STR_T_LEVEL_RULE, STR_T_LEVEL, STR_T_NO_JOB_CANCEL,
    STR_T_CANCEL_ARM, STR_T_CANCELLED, STR_T_NO_CLOCK, STR_T_ALREADY_NIGHT, STR_T_NIGHT_NOW, STR_T_SEEN,
    STR_T_FLEE_CLEARING, STR_T_FLEE_FAIL, STR_T_TARGET_DONE, STR_T_NO_MONEY, STR_T_BRIBE_OK, STR_T_FLED_OK,
    STR_T_BRIBE_REFUND, STR_T_CLEAR_FAIL, STR_T_HAVE_GEAR, STR_T_BOUGHT, STR_T_BRIBE_BOUGHT, STR_T_NO_BRIBE, STR_T_CLEARING,
    STR_T_NOT_WANTED, STR_T_STARS_UNREAD, STR_T_BRIBE_GIVEN, STR_T_ONLY_TIMED, STR_T_TIME_ADDED, STR_T_ONLY_JOB,
    STR_T_NO_WITNESS, STR_T_CLEANER, STR_T_BEST_WEAPON, STR_T_WEAPON, STR_T_HAVE_INSURE, STR_T_INSURED,
    /* hint line */
    STR_HN_NO_MODEL, STR_HN_PICK, STR_HN_FROM_TRUNK, STR_HN_TO_TRUNK, STR_HN_TO_BOAT, STR_HN_THROW, STR_HN_DROP,
    STR_HN_TOO_CLOSE, STR_HN_TRUNK_FIRST, STR_HN_GO_BAG, STR_HN_GO_BOAT, STR_HN_BOAT_OUT, STR_HN_GO_CORPSE,
    STR_HN_PICK_TARGET, STR_HN_ALIVE,
    /* the Code, stalking, blood, detective */
    STR_TAB_CASES, STR_SIN_0, STR_SIN_1, STR_SIN_2, STR_SIN_3, STR_SIN_4, STR_SIN_5,
    STR_SEC_CODE, STR_L_CODE_RULE, STR_L_SUSPICION, STR_V_DET_ON, STR_SEC_CASES, STR_V_CASE, STR_V_CASE_SEL,
    STR_L_CASE_EMPTY, STR_V_CASE_EMPTY, STR_SEC_TRACK, STR_L_TRAIL, STR_V_TRAIL, STR_V_KNOWN, STR_L_STALK_STATE,
    STR_ST_FAR, STR_ST_CLOSE, STR_ST_TRAIL, STR_ST_SPOTTED, STR_L_AREA, STR_V_CODE_OFF, STR_L_DETECTIVE, STR_L_BLOOD,
    STR_V_BLOOD_NONE, STR_V_BLOOD_SPOT, STR_V_BLOOD_TRUNK, STR_V_BLOOD_BOTH,
    STR_H_CASE, STR_H_CASE_V, STR_H_CASE_KNOWN, STR_H_CASE_NONE, STR_H_SUS, STR_H_DET, STR_H_DET_LOSING, STR_H_DET_CLOSE,
    STR_LB_GUILTY, STR_LB_BLOOD, STR_LB_TRUNK, STR_LB_DET,
    STR_T_CASE_SEL, STR_T_CASE_UNSEL, STR_T_CASE_COLD, STR_T_KNOWN, STR_T_SPOTTED, STR_T_GUILTY, STR_T_INNOCENT,
    STR_T_CLEANING, STR_T_CLEANED, STR_T_CLEAN_ABORT, STR_T_BLOOD_LEFT, STR_T_DET_START, STR_T_DET_LOST, STR_T_DET_CAUGHT,
    STR_T_DET_GONE, STR_T_SUS_FULL, STR_HN_CLEAN, STR_HN_CLEAN_TRUNK, STR_HN_CASE_AREA, STR_HN_CASE_NEAR,
    /* PandaMart-inspired: police look away, begging, map blips */
    STR_A_LOOKAWAY, STR_V_LOOK_LEFT, STR_T_LOOK_ON, STR_T_LOOK_OFF, STR_T_LOOK_ACTIVE, STR_T_LOOK_WANTED, STR_T_BEG, STR_T_BAGS_FIRST,
    STR_COUNT
};

static const wchar_t *const k_str_tr[STR_COUNT] = {
    [STR_TAB_STATUS] = L"DURUM", [STR_TAB_TARGET] = L"HEDEF", [STR_TAB_CARRY] = L"TAŞIMA", [STR_TAB_LEVEL] = L"SEVİYE",
    [STR_TAB_MARKET] = L"MARKET", [STR_TAB_HISTORY] = L"GEÇMİŞ", [STR_TAB_SETTINGS] = L"AYAR",

    [STR_ON] = L"AÇIK", [STR_OFF] = L"KAPALI", [STR_NONE_UP] = L"YOK", [STR_NONE] = L"yok", [STR_ACTIVE] = L"AKTİF",
    [STR_YES_UP] = L"VAR", [STR_ENTER_TWICE] = L"Enter (2 kez)", [STR_APP_HINT] = L"sıradaki dosyayı takip et",

    [STR_BAG_GROUND] = L"YERDE", [STR_BAG_HAND] = L"ELDE", [STR_BAG_THROWN] = L"ATILDI", [STR_BAG_TRUNK] = L"BAGAJDA",
    [STR_BAG_BOAT] = L"TEKNEDE", [STR_BAG_LAKE] = L"GÖLDE",

    [STR_POS_TL] = L"SOL ÜST", [STR_POS_TR] = L"SAĞ ÜST", [STR_POS_BL] = L"SOL ALT", [STR_POS_BR] = L"SAĞ ALT",

    [STR_RULE_POLICE2] = L"tanık başına yıldız (en çok 2)", [STR_RULE_SILENT] = L"3 yıldız, uzun arama, sessiz bonus",
    [STR_RULE_PATROL] = L"devriye", [STR_RULE_DOUBLE] = L"çift hedef", [STR_RULE_MASTER] = L"temiz iş başarımı",

    [STR_EV_RAIN_L] = L"Yağmur - tanıklar az görüyor (menzil x0.6)",
    [STR_EV_RUSH_L] = L"Acele müşteri - süre -2 dk, ödeme x1.5",
    [STR_EV_CONTRACT_L] = L"Özel sipariş - temiz biterse +$400",
    [STR_EV_HOTZONE_L] = L"Sıcak bölge - her tanık 2 kat ceza",
    [STR_EV_QUIET_L] = L"Sessiz gece - tanık cezası yok",
    [STR_EV_RAIN] = L"Yağmur", [STR_EV_RUSH] = L"Acele", [STR_EV_CONTRACT] = L"Özel sipariş", [STR_EV_HOTZONE] = L"Sıcak bölge",
    [STR_EV_QUIET] = L"Sessiz gece",

    [STR_GEAR_SPEED] = L"Hız eldiveni", [STR_GEAR_SILENT] = L"Susturucu", [STR_GEAR_TRUNK] = L"Geniş bagaj",
    [STR_GEAR_PHONE] = L"Telefon",
    [STR_GEARS_SPEED] = L"Eldiven", [STR_GEARS_SILENT] = L"Susturucu", [STR_GEARS_TRUNK] = L"Bagaj", [STR_GEARS_PHONE] = L"Telefon",
    [STR_GEARD_SPEED] = L"2 torba birden taşı", [STR_GEARD_SILENT] = L"tanıklar yarıya",
    [STR_GEARD_TRUNK] = L"bagaja 3 m uzaktan koy", [STR_GEARD_PHONE] = L"devriyeyi önceden haber verir",
    [STR_WPN_KNIFE] = L"Bıçak", [STR_WPN_PISTOL] = L"Susturuculu tabanca", [STR_WPN_RIFLE] = L"Tüfek", [STR_WPNS_PISTOL] = L"Tabanca",

    [STR_CORPSE_ALIVE] = L"HEDEF CANLI", [STR_CORPSE_DEAD] = L"CESET (%.0f m)", [STR_CORPSE_BAGGED] = L"TORBADA (%d/4 gölde)",

    [STR_SEC_SYSTEM] = L"SİSTEM", [STR_L_NATIVE] = L"Native", [STR_V_HOOKED] = L"BAĞLI", [STR_V_READONLY] = L"SALT-OKUMA",
    [STR_V_SEARCHING] = L"ARANIYOR...", [STR_L_BASE] = L"İmaj tabanı",
    [STR_SEC_ROOM] = L"ODA", [STR_L_KILLROOM] = L"Kill room", [STR_V_ROOM_SET] = L"KURULU (%.0f m)",
    [STR_A_ROOM_SET] = L"Odayı burada kur", [STR_A_ROOM_GPS] = L"Odaya GPS",
    [STR_SEC_COUNTER] = L"SAYAÇ", [STR_L_SLAY_COUNT] = L"Slay sayısı", [STR_L_CORPSE] = L"Ceset", [STR_L_BEST] = L"En iyi süre",
    [STR_L_AVG] = L"Ortalama süre", [STR_V_AVG] = L"%02u:%02u (%d slay)", [STR_L_LATE] = L"Geç kalınan",
    [STR_L_CLEAN] = L"Temiz iş", [STR_V_CLEAN] = L"%d  (tanıksız, yıldızsız)", [STR_L_HOT] = L"Aranırken biten",
    [STR_L_ESCAPES] = L"Polisten kaçış", [STR_L_CANCELLED] = L"İptal edilen",
    [STR_SEC_CLOCK] = L"OYUN SAATİ", [STR_L_CLOCK] = L"Saat", [STR_V_NIGHT] = L"GECE", [STR_V_DAY] = L"GÜNDÜZ",
    [STR_V_CLOCK_GAME] = L"%02d:%02d  %ls (oyundan)", [STR_V_CLOCK_PICK] = L"oyundakine uyanı seç",
    [STR_V_CLOCK_UNKNOWN] = L"bilinmiyor - aşağıdan gir", [STR_V_CLOCK_SEARCH] = L"aranıyor... (durdurma)",
    [STR_A_SKIP_NIGHT] = L"Geceye kadar bekle", [STR_V_SKIP_NIGHT] = L"saati %02d:00 yap  Enter", [STR_L_CAND] = L"Aday %d",
    [STR_A_CLK_H] = L"Oyundaki saat (+1)", [STR_A_CLK_M] = L"Oyundaki dakika (+5)", [STR_A_CLK_SCAN] = L"Bu saatle ara",
    [STR_V_CLK_FIRST] = L"önce saati gir", [STR_L_WITNESS] = L"Tanık",

    [STR_SEC_TARGET] = L"HEDEF", [STR_L_SEL_TARGET] = L"Seçili hedef", [STR_L_DIST] = L"Mesafe", [STR_L_PULSE] = L"Nabız",
    [STR_V_PULSE_HP] = L"VAR (%.0f)", [STR_SEC_ACTIONS] = L"İŞLEM", [STR_A_PICK_NPC] = L"En yakın NPC'yi seç",
    [STR_A_SEAT] = L"Arabaya oturt (arka)", [STR_A_TELEPORT] = L"Odaya ışınla", [STR_A_SHRED] = L"SHRED / al / koy / at",

    [STR_SEC_BAGS] = L"TORBALAR", [STR_A_CANCEL] = L"İşi iptal et", [STR_V_CANCEL_ARMED] = L"EMİN MİSİN? tekrar Enter",
    [STR_L_BAG] = L"Torba %d", [STR_V_BAG_UNTRACKED] = L"%ls (izlenmiyor)", [STR_V_BAG_VISIBLE] = L"%ls (görünür)",
    [STR_SEC_STATE] = L"DURUM", [STR_L_NEXT] = L"Sıradaki", [STR_A_ACTION_SHORT] = L"Al / koy / at",
    [STR_L_BAG_MODEL] = L"Torba modeli", [STR_A_CLONE_BAG] = L"Baktığın objeyi torba yap",
    [STR_V_BAG_MODEL_NONE] = L"YOK (ilk SHRED'de aranır)",

    [STR_SEC_LEVEL] = L"SEVİYE", [STR_L_LEVEL] = L"Seviye", [STR_L_SLAY] = L"Slay", [STR_L_NEXT_LEVEL] = L"Sonraki seviye",
    [STR_V_NEXT_LEVEL] = L"%d slay daha (Sv %d)", [STR_V_TOP_LEVEL] = L"EN ÜST SEVİYE", [STR_SEC_RULES] = L"KURALLAR",
    [STR_L_RULE] = L"Sv %d  %ls",
    [STR_R1] = L"Tanık: 1 yıldız", [STR_R3] = L"Tanık başına yıldız", [STR_R5] = L"3 yıldız + sessiz bonus", [STR_R7] = L"Devriye",
    [STR_R9] = L"Çift hedef", [STR_R10] = L"Başarım",
    [STR_W1] = L"15 sn'de 40 m kaç, silinir", [STR_W3] = L"en çok 2", [STR_W5] = L"uzun arama, tanıksız 2x para",
    [STR_W7] = L"SHRED'de 4'te 1 ihtimal", [STR_W9] = L"bir işte 2 hedef", [STR_W10] = L"temiz iş +$2000 bir kez",
    [STR_V_EARNED] = L"KAZANILDI", [STR_V_OPEN] = L"AÇIK · %ls", [STR_V_LOCKED] = L"kilitli · %ls",
    [STR_SEC_PAY] = L"ÖDEME", [STR_L_PAY_BASE] = L"Her iş", [STR_L_PAY_CLEAN] = L"Temiz iş", [STR_L_PAY_FAST] = L"Hızlı (5 dk altı)",
    [STR_L_PAY_WIT] = L"Tanık başına", [STR_L_PAY_LATE] = L"Geç kalma", [STR_L_STREAK] = L"Temiz seri",
    [STR_V_STREAK] = L"2. iş x2 · 3. iş+ x3   (şimdi %d)", [STR_SEC_THIS_JOB] = L"BU İŞ", [STR_L_EVENT] = L"Olay",
    [STR_L_TARGETS] = L"Hedef",

    [STR_SEC_MARKET] = L"DEXTER MARKET", [STR_L_CASH] = L"Kasa", [STR_L_LAST_JOB] = L"Son iş", [STR_SEC_GEAR] = L"EKİPMAN (kalıcı)",
    [STR_SEC_WEAPON] = L"SİLAH (yükseltilir)", [STR_L_WEAPON_NOW] = L"Elindeki", [STR_L_UPGRADE_TO] = L"Yükselt: %ls",
    [STR_L_UPGRADE] = L"Yükselt", [STR_V_TOP] = L"EN ÜST", [STR_L_EFFECT] = L"Etkisi",
    [STR_V_EFFECT] = L"hedef canı %%%d · tanık menzili %%%d", [STR_SEC_SUPPLIES] = L"SARF",
    [STR_A_BRIBE_BUY] = L"Rüşvet zarfı al", [STR_V_BRIBE_BUY] = L"$%d  (elde %d)", [STR_A_BRIBE_USE] = L"Rüşvet ver · yıldızları sil",
    [STR_V_NO_ENVELOPE] = L"zarf yok", [STR_V_BRIBE_STARS] = L"Enter (%d yıldız)", [STR_V_NOT_WANTED] = L"aranmıyorsun",
    [STR_A_BUY_TIME] = L"Ek süre +3 dk · bu iş", [STR_V_BOUGHT] = L"  (alındı)", [STR_V_NO_JOB_PRICE] = L"$%d · iş yok",
    [STR_A_CLEANER] = L"Temizlikçi · tanıkları sustur", [STR_A_INSURE] = L"Sigorta · geç kalma cezasız",

    [STR_SEC_RECORDS] = L"REKORLAR", [STR_L_BEST_STREAK] = L"En uzun temiz seri", [STR_L_BEST_PAY] = L"En büyük kazanç",
    [STR_L_EARNED] = L"Toplam kazanç", [STR_SEC_VICTIMS] = L"SON KURBANLAR", [STR_L_NO_RECORDS] = L"Henüz kayıt yok",
    [STR_SEC_FILE] = L"DOSYA", [STR_L_FULL_LIST] = L"Tam liste",

    [STR_SEC_MENU] = L"MENÜ", [STR_L_MENU_SCALE] = L"Menü ölçeği", [STR_L_POSITION] = L"Konum", [STR_L_HUD] = L"HUD",
    [STR_L_LANGUAGE] = L"DİL / LANGUAGE", [STR_L_NIGHT_ONLY] = L"Sadece gece", [STR_L_TIME_LIMIT] = L"Zaman sınırı",
    [STR_V_MIN] = L"%d dk", [STR_SEC_POLICE] = L"POLİS", [STR_L_POLICE_ON] = L"Tanık polisi arar",
    [STR_V_POLICE_ON] = L"%ls (en çok %d yıldız)", [STR_L_STARS_NOW] = L"Şu anki yıldız", [STR_L_WANTED_SCORE] = L"Aranma puanı",
    [STR_L_GAME_WIT] = L"Oyunun tanığı", [STR_V_REPORTING] = L"İHBAR EDİYOR", [STR_L_NAT_TABLE] = L"Native tablosu",
    [STR_V_NAT_N] = L"%d native", [STR_V_NOT_BUILT] = L"kurulmadı", [STR_SEC_KEYS] = L"TUŞLAR (dexter.ini)",
    [STR_K_MENU] = L"Menü", [STR_K_HUD] = L"HUD", [STR_K_TELEPORT] = L"Işınla", [STR_K_ROOM] = L"Oda kur", [STR_K_ROOM_GPS] = L"Oda GPS",
    [STR_K_SEAT] = L"Araca oturt", [STR_K_TARGET] = L"Hedef seç", [STR_K_ACTION] = L"İşlem / SHRED",
    [STR_FOOTER] = L"←/→ sekme    ↑/↓ satır    Enter seç    %ls kapat",

    [STR_H_HOOKED] = L"● BAĞLI", [STR_H_READONLY] = L"● SALT-OKUMA", [STR_H_SEARCHING] = L"● ARANIYOR", [STR_H_TARGET] = L"Hedef",
    [STR_H_TARGET_V] = L"#%u   %.0f m   nabız %ls", [STR_H_CORPSE] = L"Ceset", [STR_H_BAGS] = L"Torba", [STR_H_SLAY] = L"Slay",
    [STR_H_SLAY_STREAK] = L"%d   Sv %d   $%d   seri x%d", [STR_H_SLAY_ROOM] = L"%d   Sv %d   $%d   oda %ls",
    [STR_H_ROOM_SET] = L"kurulu", [STR_H_TIME] = L"Süre", [STR_H_TIME_UP] = L"SÜRE DOLDU - slay sayılmayacak",
    [STR_H_UNLIMITED] = L"sınırsız", [STR_H_LEFT_POLICE] = L"%02d:%02d kaldı   (polis: %d dk)", [STR_H_LEFT] = L"%02d:%02d kaldı",
    [STR_H_NIGHT] = L"gece", [STR_H_DAY] = L"gündüz", [STR_H_CLOCK_UNK] = L"saat ?", [STR_H_WIT] = L"Tanık",
    [STR_H_WIT_YES] = L"TANIK VAR (%d)     %ls", [STR_H_WIT_NO] = L"yok     %ls", [STR_H_POLICE] = L"Polis",
    [STR_H_FLEE] = L"KAÇ! %d sn - 40 m uzaklaş", [STR_H_PATROL] = L"DEVRİYE %d sn - uzaklaş", [STR_H_STARS] = L"%ls  %d yıldız",
    [STR_H_CLEAN] = L"temiz", [STR_H_GEAR] = L"Ekip.", [STR_H_GEAR_NONE] = L"yok - MARKET'ten al",

    [STR_T_EVENT] = L"OLAY: %ls", [STR_T_DOUBLE] = L"ÇİFT KONTRAT: bu işte 2 hedef var",
    [STR_T_PATROL_PHONE] = L"TELEFON: devriye geliyor! %d sn içinde %.0f m uzaklaş",
    [STR_T_PATROL] = L"DEVRİYE! %d sn içinde %.0f m uzaklaş", [STR_T_PATROL_NEAR] = L"Devriye 5 sn'de burada - uzaklaş! (%.0f m)",
    [STR_T_PATROL_FAR] = L"Devriye geliyor - uzakta kal (%.0f m)", [STR_T_PATROL_SAW] = L"Devriye seni gördü! 2 yıldız",
    [STR_T_PATROL_PASSED] = L"Devriye geçti, görmedi (%.0f m)", [STR_T_POLICE_CUT] = L"Polis peşinde: süre %d dk'ya indi",
    [STR_T_SEARCH] = L"Polis aramayı sürdürüyor - 1 yıldız", [STR_T_ESCAPED] = L"Polisten kurtuldun (%d. kaçış)",
    [STR_T_TIME_UP] = L"SÜRE DOLDU - bu iş sayılmayacak", [STR_T_LATE_INS] = L"Geç kaldın - sigorta cezayı ödedi",
    [STR_T_LATE] = L"Geç kaldın - slay yok, -$%d", [STR_T_CLEAN_MULT] = L"TEMİZ İŞ! +$%d (x%d)  seri %d",
    [STR_T_CLEAN] = L"TEMİZ İŞ! Slay %d  +$%d", [STR_T_HOT] = L"Slay %d  +$%d - ama polis hâlâ peşinde",
    [STR_T_SLAY] = L"Slay %d  +$%d", [STR_T_MASTER] = L"BAŞARIM: TEMİZ İŞ USTASI  +$2000",
    [STR_T_LEVEL_RULE] = L"SEVİYE %d - %ls açıldı", [STR_T_LEVEL] = L"SEVİYE %d", [STR_T_NO_JOB_CANCEL] = L"İptal edilecek iş yok",
    [STR_T_CANCEL_ARM] = L"İptal için 3 sn içinde tekrar Enter", [STR_T_CANCELLED] = L"İş iptal edildi",
    [STR_T_NO_CLOCK] = L"Saat oyundan okunamıyor - atlanamaz", [STR_T_ALREADY_NIGHT] = L"Zaten gece",
    [STR_T_NIGHT_NOW] = L"Gece oldu: %02d:00", [STR_T_SEEN] = L"TANIK GÖRDÜ! %d sn içinde %.0f m kaç, yıldız silinsin",
    [STR_T_FLEE_CLEARING] = L"Kaçtın! Yıldız siliniyor...", [STR_T_FLEE_FAIL] = L"Kaçamadın - yıldız kaldı",
    [STR_T_TARGET_DONE] = L"Hedef %d/%d tamam - sıradakini getir", [STR_T_NO_MONEY] = L"Para yetmiyor: $%d lazım, sende $%d",
    [STR_T_BRIBE_OK] = L"Rüşvet işe yaradı - aranmıyorsun", [STR_T_FLED_OK] = L"Kaçtın - yıldız silindi",
    [STR_T_BRIBE_REFUND] = L"Rüşvet tutmadı - iade edildi", [STR_T_CLEAR_FAIL] = L"Yıldız silinemedi - polisten kaç",
    [STR_T_HAVE_GEAR] = L"%ls zaten sende", [STR_T_BOUGHT] = L"Aldın: %ls", [STR_T_BRIBE_BOUGHT] = L"Rüşvet zarfı alındı (%d)",
    [STR_T_NO_BRIBE] = L"Rüşvet zarfın yok - önce al", [STR_T_CLEARING] = L"Yıldız siliniyor...",
    [STR_T_NOT_WANTED] = L"Aranmıyorsun - rüşvete gerek yok", [STR_T_STARS_UNREAD] = L"Yıldız okunamıyor",
    [STR_T_BRIBE_GIVEN] = L"Rüşvet verildi...", [STR_T_ONLY_TIMED] = L"Sadece süreli bir iş sürerken",
    [STR_T_TIME_ADDED] = L"+%d dk: süre %d dk", [STR_T_ONLY_JOB] = L"Sadece bir iş sürerken",
    [STR_T_NO_WITNESS] = L"Tanık yok - temizlikçiye gerek yok", [STR_T_CLEANER] = L"Temizlikçi tanıkları susturdu",
    [STR_T_BEST_WEAPON] = L"En iyi silah zaten sende", [STR_T_WEAPON] = L"Silah: %ls", [STR_T_HAVE_INSURE] = L"Sigorta zaten var",
    [STR_T_INSURED] = L"Sigorta: bir sonraki geç kalma cezasız",

    [STR_HN_NO_MODEL] = L"Torba modeli yok: TAŞIMA > Baktığın objeyi torba yap", [STR_HN_PICK] = L"%ls: torbayı al",
    [STR_HN_FROM_TRUNK] = L"%ls: bagajdan torba al (%d bagajda)", [STR_HN_TO_TRUNK] = L"%ls: bagaja koy",
    [STR_HN_TO_BOAT] = L"%ls: tekneye koy", [STR_HN_THROW] = L"%ls: torbayı göle at (%d/4 gölde)",
    [STR_HN_DROP] = L"Arabanın arkasına götür · %ls: yere bırak", [STR_HN_TOO_CLOSE] = L"Tekneyle açıl (%.0f / %.0f m)",
    [STR_HN_TRUNK_FIRST] = L"Önce bagaja: arabanın arkasına git", [STR_HN_GO_BAG] = L"Torbaya yaklaş (%d/4 bagajda)",
    [STR_HN_GO_BOAT] = L"Tekneye git, arabanın arkasından %ls (%d bagajda)",
    [STR_HN_BOAT_OUT] = L"Tekneye bin, açıl, %ls ile at (%d teknede)", [STR_HN_GO_CORPSE] = L"Cesede yaklaş (%.0f m)",
    [STR_HN_PICK_TARGET] = L"%ls: hedef seç", [STR_HN_ALIVE] = L"Hedef canlı · %ls araç · %ls oda",

    [STR_TAB_CASES] = L"DOSYA", [STR_SIN_0] = L"tefeci", [STR_SIN_1] = L"kundakçı", [STR_SIN_2] = L"katil",
    [STR_SIN_3] = L"insan kaçakçısı", [STR_SIN_4] = L"sarhoş sürücü", [STR_SIN_5] = L"şantajcı",
    [STR_SEC_CODE] = L"KOD", [STR_L_CODE_RULE] = L"Kod kuralı (sadece dosyadakiler)", [STR_L_SUSPICION] = L"Şüphe",
    [STR_V_DET_ON] = L"DEDEKTİF PEŞİNDE", [STR_SEC_CASES] = L"DOSYALAR", [STR_V_CASE] = L"$%d · %.0f m",
    [STR_V_CASE_SEL] = L"TAKİPTE · %.0f m", [STR_L_CASE_EMPTY] = L"Dosya %d", [STR_V_CASE_EMPTY] = L"aranıyor...",
    [STR_SEC_TRACK] = L"TAKİP", [STR_L_TRAIL] = L"İz", [STR_V_TRAIL] = L"%d / %d sn", [STR_V_KNOWN] = L"TANINDI",
    [STR_L_STALK_STATE] = L"Durum", [STR_ST_FAR] = L"iz yok - bölgeyi dolaş", [STR_ST_CLOSE] = L"çok yakın",
    [STR_ST_TRAIL] = L"iz sürüyorsun", [STR_ST_SPOTTED] = L"FARK EDİLDİN", [STR_L_AREA] = L"Bölge merkezi",
    [STR_V_CODE_OFF] = L"kapalı: herkes hedef olabilir", [STR_L_DETECTIVE] = L"Dedektif", [STR_L_BLOOD] = L"Kan izi",
    [STR_V_BLOOD_NONE] = L"yok", [STR_V_BLOOD_SPOT] = L"olay yerinde", [STR_V_BLOOD_TRUNK] = L"bagajda",
    [STR_V_BLOOD_BOTH] = L"olay yeri + bagaj",
    [STR_H_CASE] = L"Dosya", [STR_H_CASE_V] = L"%hs · iz %d/%d · %ls", [STR_H_CASE_KNOWN] = L"%hs · SUÇLU · %.0f m",
    [STR_H_CASE_NONE] = L"yok - menü > DOSYA", [STR_H_SUS] = L"Şüphe", [STR_H_DET] = L"DEDEKTİF %.0f m - 200 m uzaklaş",
    [STR_H_DET_LOSING] = L"DEDEKTİF %.0f m - ekiyorsun %d/%d sn", [STR_H_DET_CLOSE] = L"DEDEKTİF YANINDA! kanıtla yakalanma",
    [STR_LB_GUILTY] = L"SUÇLU", [STR_LB_BLOOD] = L"KAN [%ls]", [STR_LB_TRUNK] = L"BAGAJ KANLI [%ls]", [STR_LB_DET] = L"DEDEKTİF",
    [STR_T_CASE_SEL] = L"Takip: %hs - bölge haritada işaretli", [STR_T_CASE_UNSEL] = L"Takip bırakıldı",
    [STR_T_CASE_COLD] = L"İz soğudu: %hs ortadan kayboldu", [STR_T_KNOWN] = L"TANINDI: %hs bu! Başının üstünde işaret var",
    [STR_T_SPOTTED] = L"Fark edildin! İz -%d sn, şüphe +%d", [STR_T_GUILTY] = L"DOSYA KAPANDI: %hs  +$%d",
    [STR_T_INNOCENT] = L"KOD BOZULDU: masum biri! -$%d, şüphe +%d", [STR_T_CLEANING] = L"Temizleniyor... %d sn",
    [STR_T_CLEANED] = L"Kan temizlendi", [STR_T_CLEAN_ABORT] = L"Temizlik yarıda kaldı",
    [STR_T_BLOOD_LEFT] = L"Geride kan kaldı: -$%d, şüphe +%d",
    [STR_T_DET_START] = L"Bir dedektif peşinde! 200 m uzaklaş, 20 sn uzak dur", [STR_T_DET_LOST] = L"Dedektifi ektin - şüphe %d",
    [STR_T_DET_CAUGHT] = L"DEDEKTİF YAKALADI! İş yandı, -$%d", [STR_T_DET_GONE] = L"Dedektif ortadan kayboldu",
    [STR_T_SUS_FULL] = L"Şüphe doldu: sıradaki işte bir dedektif gelecek", [STR_HN_CLEAN] = L"%ls: kanı temizle",
    [STR_HN_CLEAN_TRUNK] = L"%ls: bagajı temizle", [STR_HN_CASE_AREA] = L"Dosya bölgesine git (%.0f m)",
    [STR_HN_CASE_NEAR] = L"Yakında! 12-45 m mesafede takip et (iz %d/%d)",
    [STR_A_LOOKAWAY] = L"Polis görmezden gelsin · 5 dk", [STR_V_LOOK_LEFT] = L"aktif %d:%02d",
    [STR_T_LOOK_ON] = L"Polis %d dakika seni görmezden gelecek", [STR_T_LOOK_OFF] = L"Süre doldu: polis yine seni görüyor",
    [STR_T_LOOK_ACTIVE] = L"Zaten aktif: %d:%02d kaldı", [STR_T_LOOK_WANTED] = L"Aranırken olmaz: önce rüşvet ver",
    [STR_T_BEG] = L"%hs ellerini kaldırdı. Yalvarıyor...",
    [STR_T_BAGS_FIRST] = L"Önce önceki işi bitir: %d torba hâlâ dışarıda",
};

static const wchar_t *const k_str_en[STR_COUNT] = {
    [STR_TAB_STATUS] = L"STATUS", [STR_TAB_TARGET] = L"TARGET", [STR_TAB_CARRY] = L"CARRY", [STR_TAB_LEVEL] = L"LEVEL",
    [STR_TAB_MARKET] = L"MARKET", [STR_TAB_HISTORY] = L"HISTORY", [STR_TAB_SETTINGS] = L"SETTINGS",

    [STR_ON] = L"ON", [STR_OFF] = L"OFF", [STR_NONE_UP] = L"NONE", [STR_NONE] = L"none", [STR_ACTIVE] = L"ACTIVE",
    [STR_YES_UP] = L"YES", [STR_ENTER_TWICE] = L"Enter (twice)", [STR_APP_HINT] = L"track the next file",

    [STR_BAG_GROUND] = L"GROUND", [STR_BAG_HAND] = L"HAND", [STR_BAG_THROWN] = L"THROWN", [STR_BAG_TRUNK] = L"TRUNK",
    [STR_BAG_BOAT] = L"BOAT", [STR_BAG_LAKE] = L"LAKE",

    [STR_POS_TL] = L"TOP LEFT", [STR_POS_TR] = L"TOP RIGHT", [STR_POS_BL] = L"BOTTOM LEFT", [STR_POS_BR] = L"BOTTOM RIGHT",

    [STR_RULE_POLICE2] = L"one star per witness (max 2)", [STR_RULE_SILENT] = L"3 stars, longer search, silent bonus",
    [STR_RULE_PATROL] = L"patrol", [STR_RULE_DOUBLE] = L"double target", [STR_RULE_MASTER] = L"clean job achievement",

    [STR_EV_RAIN_L] = L"Rain - witnesses see less (range x0.6)",
    [STR_EV_RUSH_L] = L"Rush client - 2 min less, pay x1.5",
    [STR_EV_CONTRACT_L] = L"Special order - +$400 if clean",
    [STR_EV_HOTZONE_L] = L"Hot zone - every witness costs double",
    [STR_EV_QUIET_L] = L"Quiet night - no witness penalty",
    [STR_EV_RAIN] = L"Rain", [STR_EV_RUSH] = L"Rush", [STR_EV_CONTRACT] = L"Special order", [STR_EV_HOTZONE] = L"Hot zone",
    [STR_EV_QUIET] = L"Quiet night",

    [STR_GEAR_SPEED] = L"Speed gloves", [STR_GEAR_SILENT] = L"Silencer", [STR_GEAR_TRUNK] = L"Wide trunk", [STR_GEAR_PHONE] = L"Phone",
    [STR_GEARS_SPEED] = L"Gloves", [STR_GEARS_SILENT] = L"Silencer", [STR_GEARS_TRUNK] = L"Trunk", [STR_GEARS_PHONE] = L"Phone",
    [STR_GEARD_SPEED] = L"carry 2 bags at once", [STR_GEARD_SILENT] = L"witnesses halved",
    [STR_GEARD_TRUNK] = L"load the trunk from 3 m", [STR_GEARD_PHONE] = L"warns of patrols early",
    [STR_WPN_KNIFE] = L"Knife", [STR_WPN_PISTOL] = L"Silenced pistol", [STR_WPN_RIFLE] = L"Rifle", [STR_WPNS_PISTOL] = L"Pistol",

    [STR_CORPSE_ALIVE] = L"TARGET ALIVE", [STR_CORPSE_DEAD] = L"CORPSE (%.0f m)", [STR_CORPSE_BAGGED] = L"BAGGED (%d/4 in lake)",

    [STR_SEC_SYSTEM] = L"SYSTEM", [STR_L_NATIVE] = L"Natives", [STR_V_HOOKED] = L"HOOKED", [STR_V_READONLY] = L"READ-ONLY",
    [STR_V_SEARCHING] = L"SEARCHING...", [STR_L_BASE] = L"Image base",
    [STR_SEC_ROOM] = L"ROOM", [STR_L_KILLROOM] = L"Kill room", [STR_V_ROOM_SET] = L"SET (%.0f m)",
    [STR_A_ROOM_SET] = L"Set the room here", [STR_A_ROOM_GPS] = L"GPS to the room",
    [STR_SEC_COUNTER] = L"COUNTER", [STR_L_SLAY_COUNT] = L"Slay count", [STR_L_CORPSE] = L"Corpse", [STR_L_BEST] = L"Best time",
    [STR_L_AVG] = L"Average time", [STR_V_AVG] = L"%02u:%02u (%d slays)", [STR_L_LATE] = L"Late jobs",
    [STR_L_CLEAN] = L"Clean jobs", [STR_V_CLEAN] = L"%d  (no witness, no star)", [STR_L_HOT] = L"Finished while wanted",
    [STR_L_ESCAPES] = L"Police escapes", [STR_L_CANCELLED] = L"Cancelled",
    [STR_SEC_CLOCK] = L"GAME CLOCK", [STR_L_CLOCK] = L"Time", [STR_V_NIGHT] = L"NIGHT", [STR_V_DAY] = L"DAY",
    [STR_V_CLOCK_GAME] = L"%02d:%02d  %ls (from the game)", [STR_V_CLOCK_PICK] = L"pick the one matching the game",
    [STR_V_CLOCK_UNKNOWN] = L"unknown - enter it below", [STR_V_CLOCK_SEARCH] = L"searching... (don't pause)",
    [STR_A_SKIP_NIGHT] = L"Wait until night", [STR_V_SKIP_NIGHT] = L"set to %02d:00  Enter", [STR_L_CAND] = L"Candidate %d",
    [STR_A_CLK_H] = L"Game hour (+1)", [STR_A_CLK_M] = L"Game minute (+5)", [STR_A_CLK_SCAN] = L"Search with this time",
    [STR_V_CLK_FIRST] = L"enter the time first", [STR_L_WITNESS] = L"Witnesses",

    [STR_SEC_TARGET] = L"TARGET", [STR_L_SEL_TARGET] = L"Selected target", [STR_L_DIST] = L"Distance", [STR_L_PULSE] = L"Pulse",
    [STR_V_PULSE_HP] = L"YES (%.0f)", [STR_SEC_ACTIONS] = L"ACTIONS", [STR_A_PICK_NPC] = L"Pick the nearest NPC",
    [STR_A_SEAT] = L"Seat in the car (rear)", [STR_A_TELEPORT] = L"Teleport to the room",
    [STR_A_SHRED] = L"SHRED / pick up / load / throw",

    [STR_SEC_BAGS] = L"BAGS", [STR_A_CANCEL] = L"Cancel the job", [STR_V_CANCEL_ARMED] = L"SURE? Enter again",
    [STR_L_BAG] = L"Bag %d", [STR_V_BAG_UNTRACKED] = L"%ls (not tracked)", [STR_V_BAG_VISIBLE] = L"%ls (visible)",
    [STR_SEC_STATE] = L"STATE", [STR_L_NEXT] = L"Next", [STR_A_ACTION_SHORT] = L"Pick up / load / throw",
    [STR_L_BAG_MODEL] = L"Bag model", [STR_A_CLONE_BAG] = L"Use the object you look at as bag",
    [STR_V_BAG_MODEL_NONE] = L"NONE (searched at the first SHRED)",

    [STR_SEC_LEVEL] = L"LEVEL", [STR_L_LEVEL] = L"Level", [STR_L_SLAY] = L"Slays", [STR_L_NEXT_LEVEL] = L"Next level",
    [STR_V_NEXT_LEVEL] = L"%d more slays (Lv %d)", [STR_V_TOP_LEVEL] = L"TOP LEVEL", [STR_SEC_RULES] = L"RULES",
    [STR_L_RULE] = L"Lv %d  %ls",
    [STR_R1] = L"Witness: 1 star", [STR_R3] = L"Star per witness", [STR_R5] = L"3 stars + silent bonus", [STR_R7] = L"Patrol",
    [STR_R9] = L"Double target", [STR_R10] = L"Achievement",
    [STR_W1] = L"run 40 m in 15 s to clear it", [STR_W3] = L"max 2", [STR_W5] = L"longer search, 2x pay unseen",
    [STR_W7] = L"1 in 4 at SHRED", [STR_W9] = L"2 targets in one job", [STR_W10] = L"clean job +$2000 once",
    [STR_V_EARNED] = L"EARNED", [STR_V_OPEN] = L"OPEN · %ls", [STR_V_LOCKED] = L"locked · %ls",
    [STR_SEC_PAY] = L"PAY", [STR_L_PAY_BASE] = L"Every job", [STR_L_PAY_CLEAN] = L"Clean job", [STR_L_PAY_FAST] = L"Fast (under 5 min)",
    [STR_L_PAY_WIT] = L"Per witness", [STR_L_PAY_LATE] = L"Late", [STR_L_STREAK] = L"Clean streak",
    [STR_V_STREAK] = L"2nd x2 · 3rd+ x3   (now %d)", [STR_SEC_THIS_JOB] = L"THIS JOB", [STR_L_EVENT] = L"Event",
    [STR_L_TARGETS] = L"Targets",

    [STR_SEC_MARKET] = L"DEXTER MARKET", [STR_L_CASH] = L"Cash", [STR_L_LAST_JOB] = L"Last job", [STR_SEC_GEAR] = L"GEAR (permanent)",
    [STR_SEC_WEAPON] = L"WEAPON (upgrades)", [STR_L_WEAPON_NOW] = L"Current", [STR_L_UPGRADE_TO] = L"Upgrade: %ls",
    [STR_L_UPGRADE] = L"Upgrade", [STR_V_TOP] = L"MAXED", [STR_L_EFFECT] = L"Effect",
    [STR_V_EFFECT] = L"target health %d%% · witness range %d%%", [STR_SEC_SUPPLIES] = L"SUPPLIES",
    [STR_A_BRIBE_BUY] = L"Buy a bribe envelope", [STR_V_BRIBE_BUY] = L"$%d  (have %d)", [STR_A_BRIBE_USE] = L"Pay a bribe · clear stars",
    [STR_V_NO_ENVELOPE] = L"no envelope", [STR_V_BRIBE_STARS] = L"Enter (%d stars)", [STR_V_NOT_WANTED] = L"not wanted",
    [STR_A_BUY_TIME] = L"Extra time +3 min · this job", [STR_V_BOUGHT] = L"  (bought)", [STR_V_NO_JOB_PRICE] = L"$%d · no job",
    [STR_A_CLEANER] = L"Cleaner · silence the witnesses", [STR_A_INSURE] = L"Insurance · no late penalty",

    [STR_SEC_RECORDS] = L"RECORDS", [STR_L_BEST_STREAK] = L"Longest clean streak", [STR_L_BEST_PAY] = L"Biggest payout",
    [STR_L_EARNED] = L"Total earned", [STR_SEC_VICTIMS] = L"RECENT VICTIMS", [STR_L_NO_RECORDS] = L"No records yet",
    [STR_SEC_FILE] = L"FILE", [STR_L_FULL_LIST] = L"Full list",

    [STR_SEC_MENU] = L"MENU", [STR_L_MENU_SCALE] = L"Menu scale", [STR_L_POSITION] = L"Position", [STR_L_HUD] = L"HUD",
    [STR_L_LANGUAGE] = L"DİL / LANGUAGE", [STR_L_NIGHT_ONLY] = L"Night only", [STR_L_TIME_LIMIT] = L"Time limit",
    [STR_V_MIN] = L"%d min", [STR_SEC_POLICE] = L"POLICE", [STR_L_POLICE_ON] = L"Witnesses call the police",
    [STR_V_POLICE_ON] = L"%ls (max %d stars)", [STR_L_STARS_NOW] = L"Current stars", [STR_L_WANTED_SCORE] = L"Wanted score",
    [STR_L_GAME_WIT] = L"Game's witness", [STR_V_REPORTING] = L"REPORTING", [STR_L_NAT_TABLE] = L"Native table",
    [STR_V_NAT_N] = L"%d natives", [STR_V_NOT_BUILT] = L"not built", [STR_SEC_KEYS] = L"KEYS (dexter.ini)",
    [STR_K_MENU] = L"Menu", [STR_K_HUD] = L"HUD", [STR_K_TELEPORT] = L"Teleport", [STR_K_ROOM] = L"Set room", [STR_K_ROOM_GPS] = L"Room GPS",
    [STR_K_SEAT] = L"Seat in car", [STR_K_TARGET] = L"Pick target", [STR_K_ACTION] = L"Action / SHRED",
    [STR_FOOTER] = L"←/→ tab    ↑/↓ row    Enter select    %ls close",

    [STR_H_HOOKED] = L"● HOOKED", [STR_H_READONLY] = L"● READ-ONLY", [STR_H_SEARCHING] = L"● SEARCHING", [STR_H_TARGET] = L"Target",
    [STR_H_TARGET_V] = L"#%u   %.0f m   pulse %ls", [STR_H_CORPSE] = L"Corpse", [STR_H_BAGS] = L"Bags", [STR_H_SLAY] = L"Slays",
    [STR_H_SLAY_STREAK] = L"%d   Lv %d   $%d   streak x%d", [STR_H_SLAY_ROOM] = L"%d   Lv %d   $%d   room %ls",
    [STR_H_ROOM_SET] = L"set", [STR_H_TIME] = L"Time", [STR_H_TIME_UP] = L"TIME UP - the slay won't count",
    [STR_H_UNLIMITED] = L"no limit", [STR_H_LEFT_POLICE] = L"%02d:%02d left   (police: %d min)", [STR_H_LEFT] = L"%02d:%02d left",
    [STR_H_NIGHT] = L"night", [STR_H_DAY] = L"day", [STR_H_CLOCK_UNK] = L"time ?", [STR_H_WIT] = L"Seen",
    [STR_H_WIT_YES] = L"WITNESS (%d)     %ls", [STR_H_WIT_NO] = L"none     %ls", [STR_H_POLICE] = L"Police",
    [STR_H_FLEE] = L"RUN! %d s - get 40 m away", [STR_H_PATROL] = L"PATROL %d s - get away", [STR_H_STARS] = L"%ls  %d stars",
    [STR_H_CLEAN] = L"clean", [STR_H_GEAR] = L"Gear", [STR_H_GEAR_NONE] = L"none - buy in the MARKET",

    [STR_T_EVENT] = L"EVENT: %ls", [STR_T_DOUBLE] = L"DOUBLE CONTRACT: 2 targets in this job",
    [STR_T_PATROL_PHONE] = L"PHONE: patrol coming! %d s to get %.0f m away",
    [STR_T_PATROL] = L"PATROL! %d s to get %.0f m away", [STR_T_PATROL_NEAR] = L"Patrol here in 5 s - move! (%.0f m)",
    [STR_T_PATROL_FAR] = L"Patrol coming - stay away (%.0f m)", [STR_T_PATROL_SAW] = L"The patrol saw you! 2 stars",
    [STR_T_PATROL_PASSED] = L"Patrol passed, didn't see you (%.0f m)", [STR_T_POLICE_CUT] = L"Police on you: limit down to %d min",
    [STR_T_SEARCH] = L"Police keep searching - 1 star", [STR_T_ESCAPED] = L"You lost the police (escape #%d)",
    [STR_T_TIME_UP] = L"TIME UP - this job won't count", [STR_T_LATE_INS] = L"Late - the insurance paid the penalty",
    [STR_T_LATE] = L"Late - no slay, -$%d", [STR_T_CLEAN_MULT] = L"CLEAN JOB! +$%d (x%d)  streak %d",
    [STR_T_CLEAN] = L"CLEAN JOB! Slay %d  +$%d", [STR_T_HOT] = L"Slay %d  +$%d - but the police are still on you",
    [STR_T_SLAY] = L"Slay %d  +$%d", [STR_T_MASTER] = L"ACHIEVEMENT: CLEAN JOB MASTER  +$2000",
    [STR_T_LEVEL_RULE] = L"LEVEL %d - %ls unlocked", [STR_T_LEVEL] = L"LEVEL %d", [STR_T_NO_JOB_CANCEL] = L"No job to cancel",
    [STR_T_CANCEL_ARM] = L"Press Enter again within 3 s to cancel", [STR_T_CANCELLED] = L"Job cancelled",
    [STR_T_NO_CLOCK] = L"Can't read the game clock - can't skip", [STR_T_ALREADY_NIGHT] = L"It's already night",
    [STR_T_NIGHT_NOW] = L"Night now: %02d:00", [STR_T_SEEN] = L"A WITNESS SAW YOU! %d s to run %.0f m and clear the star",
    [STR_T_FLEE_CLEARING] = L"You got away! Clearing the star...", [STR_T_FLEE_FAIL] = L"You didn't get away - the star stays",
    [STR_T_TARGET_DONE] = L"Target %d/%d done - bring the next one", [STR_T_NO_MONEY] = L"Not enough money: need $%d, have $%d",
    [STR_T_BRIBE_OK] = L"The bribe worked - you're not wanted", [STR_T_FLED_OK] = L"You got away - star cleared",
    [STR_T_BRIBE_REFUND] = L"The bribe failed - refunded", [STR_T_CLEAR_FAIL] = L"Couldn't clear the star - run",
    [STR_T_HAVE_GEAR] = L"You already have the %ls", [STR_T_BOUGHT] = L"Bought: %ls", [STR_T_BRIBE_BOUGHT] = L"Bribe envelope bought (%d)",
    [STR_T_NO_BRIBE] = L"No bribe envelope - buy one first", [STR_T_CLEARING] = L"Clearing the stars...",
    [STR_T_NOT_WANTED] = L"You're not wanted - no bribe needed", [STR_T_STARS_UNREAD] = L"Can't read the stars",
    [STR_T_BRIBE_GIVEN] = L"Bribe paid...", [STR_T_ONLY_TIMED] = L"Only while a timed job runs",
    [STR_T_TIME_ADDED] = L"+%d min: limit %d min", [STR_T_ONLY_JOB] = L"Only while a job runs",
    [STR_T_NO_WITNESS] = L"No witnesses - no cleaner needed", [STR_T_CLEANER] = L"The cleaner silenced the witnesses",
    [STR_T_BEST_WEAPON] = L"You already have the best weapon", [STR_T_WEAPON] = L"Weapon: %ls", [STR_T_HAVE_INSURE] = L"Already insured",
    [STR_T_INSURED] = L"Insurance: the next late penalty is waived",

    [STR_HN_NO_MODEL] = L"No bag model: CARRY > Use the object you look at as bag", [STR_HN_PICK] = L"%ls: pick up the bag",
    [STR_HN_FROM_TRUNK] = L"%ls: take a bag from the trunk (%d in trunk)", [STR_HN_TO_TRUNK] = L"%ls: put it in the trunk",
    [STR_HN_TO_BOAT] = L"%ls: load it into the boat", [STR_HN_THROW] = L"%ls: throw the bag in the lake (%d/4 in lake)",
    [STR_HN_DROP] = L"Take it behind the car · %ls: drop", [STR_HN_TOO_CLOSE] = L"Head out with the boat (%.0f / %.0f m)",
    [STR_HN_TRUNK_FIRST] = L"Trunk first: go behind the car", [STR_HN_GO_BAG] = L"Go to a bag (%d/4 in trunk)",
    [STR_HN_GO_BOAT] = L"Go to the boat, %ls behind the car (%d in trunk)",
    [STR_HN_BOAT_OUT] = L"Board the boat, head out, %ls to throw (%d in boat)", [STR_HN_GO_CORPSE] = L"Go to the corpse (%.0f m)",
    [STR_HN_PICK_TARGET] = L"%ls: pick a target", [STR_HN_ALIVE] = L"Target alive · %ls car · %ls room",

    [STR_TAB_CASES] = L"CASES", [STR_SIN_0] = L"loan shark", [STR_SIN_1] = L"arsonist", [STR_SIN_2] = L"killer",
    [STR_SIN_3] = L"trafficker", [STR_SIN_4] = L"drunk driver", [STR_SIN_5] = L"blackmailer",
    [STR_SEC_CODE] = L"THE CODE", [STR_L_CODE_RULE] = L"Code rule (only case files)", [STR_L_SUSPICION] = L"Suspicion",
    [STR_V_DET_ON] = L"DETECTIVE ON YOU", [STR_SEC_CASES] = L"CASE FILES", [STR_V_CASE] = L"$%d · %.0f m",
    [STR_V_CASE_SEL] = L"TRACKING · %.0f m", [STR_L_CASE_EMPTY] = L"File %d", [STR_V_CASE_EMPTY] = L"searching...",
    [STR_SEC_TRACK] = L"TRACKING", [STR_L_TRAIL] = L"Trail", [STR_V_TRAIL] = L"%d / %d s", [STR_V_KNOWN] = L"IDENTIFIED",
    [STR_L_STALK_STATE] = L"State", [STR_ST_FAR] = L"no trail - search the area", [STR_ST_CLOSE] = L"too close",
    [STR_ST_TRAIL] = L"on the trail", [STR_ST_SPOTTED] = L"SPOTTED", [STR_L_AREA] = L"Area centre",
    [STR_V_CODE_OFF] = L"off: anyone can be a target", [STR_L_DETECTIVE] = L"Detective", [STR_L_BLOOD] = L"Blood",
    [STR_V_BLOOD_NONE] = L"none", [STR_V_BLOOD_SPOT] = L"at the scene", [STR_V_BLOOD_TRUNK] = L"in the trunk",
    [STR_V_BLOOD_BOTH] = L"scene + trunk",
    [STR_H_CASE] = L"File", [STR_H_CASE_V] = L"%hs · trail %d/%d · %ls", [STR_H_CASE_KNOWN] = L"%hs · GUILTY · %.0f m",
    [STR_H_CASE_NONE] = L"none - menu > CASES", [STR_H_SUS] = L"Heat", [STR_H_DET] = L"DETECTIVE %.0f m - get 200 m away",
    [STR_H_DET_LOSING] = L"DETECTIVE %.0f m - losing him %d/%d s", [STR_H_DET_CLOSE] = L"DETECTIVE CLOSE! don't be caught with evidence",
    [STR_LB_GUILTY] = L"GUILTY", [STR_LB_BLOOD] = L"BLOOD [%ls]", [STR_LB_TRUNK] = L"TRUNK BLOOD [%ls]", [STR_LB_DET] = L"DETECTIVE",
    [STR_T_CASE_SEL] = L"Tracking: %hs - area marked on the map", [STR_T_CASE_UNSEL] = L"Tracking stopped",
    [STR_T_CASE_COLD] = L"Trail gone cold: %hs vanished", [STR_T_KNOWN] = L"IDENTIFIED: it's %hs! Marked above the head",
    [STR_T_SPOTTED] = L"Spotted! Trail -%d s, suspicion +%d", [STR_T_GUILTY] = L"CASE CLOSED: %hs  +$%d",
    [STR_T_INNOCENT] = L"CODE BROKEN: an innocent! -$%d, suspicion +%d", [STR_T_CLEANING] = L"Cleaning... %d s",
    [STR_T_CLEANED] = L"Blood cleaned", [STR_T_CLEAN_ABORT] = L"Cleaning interrupted",
    [STR_T_BLOOD_LEFT] = L"Blood left behind: -$%d, suspicion +%d",
    [STR_T_DET_START] = L"A detective is on you! Get 200 m away for 20 s", [STR_T_DET_LOST] = L"You lost the detective - suspicion %d",
    [STR_T_DET_CAUGHT] = L"THE DETECTIVE CAUGHT YOU! Job burned, -$%d", [STR_T_DET_GONE] = L"The detective is gone",
    [STR_T_SUS_FULL] = L"Suspicion full: a detective comes on the next job", [STR_HN_CLEAN] = L"%ls: clean the blood",
    [STR_HN_CLEAN_TRUNK] = L"%ls: clean the trunk", [STR_HN_CASE_AREA] = L"Go to the case area (%.0f m)",
    [STR_HN_CASE_NEAR] = L"Close! Trail at 12-45 m (trail %d/%d)",
    [STR_A_LOOKAWAY] = L"Police look away · 5 min", [STR_V_LOOK_LEFT] = L"active %d:%02d",
    [STR_T_LOOK_ON] = L"The police will ignore you for %d minutes", [STR_T_LOOK_OFF] = L"Time's up: the police see you again",
    [STR_T_LOOK_ACTIVE] = L"Already active: %d:%02d left", [STR_T_LOOK_WANTED] = L"Not while wanted: use a bribe first",
    [STR_T_BEG] = L"%hs raises their hands. Begging...",
    [STR_T_BAGS_FIRST] = L"Finish the last job first: %d bags still out",
};

static const wchar_t *const *const k_str_tables[DX_LANG_COUNT] = { k_str_tr, k_str_en };
static const wchar_t *const *volatile dx_str_tab = k_str_tr;
static volatile int dx_lang_cur = DX_LANG_TR;

static void dx_lang_set(int lang) {
    if (lang < 0 || lang >= DX_LANG_COUNT) lang = DX_LANG_TR;
    dx_lang_cur = lang;
    dx_str_tab = k_str_tables[lang];
}

/* entries filled in a table (STR_COUNT when nothing is missing) */
static int dx_str_filled(int lang) {
    int n = 0;
    for (int i = 0; i < STR_COUNT; i++) n += k_str_tables[lang][i] != 0;
    return n;
}

#define S(id) (dx_str_tab[(id)])

#endif

# DEXTER — a disposal loop for GTA VI

DEXTER turns the city into a night-shift job: pick a target, make it quiet, and get rid of every trace before the clock runs out.
Clean work pays, sloppy work brings witnesses and police, and the money goes into the DEXTER MARKET.

> Version **0.11.0-beta**. Menus in English and Turkish. [Release notes](https://github.com/VertexDev190/dexter/releases/tag/v0.11.0-beta) · [Changelog](CHANGELOG.md)

## Requirements

- GTA VI Xbox build **1.0.2.1**, running under **LARP** (or VIctory/darner).
- Windows only.
- **VISE is optional.** `dexter.dll` works on its own; VISE only adds the DEXTER app in the game's phone (and VISE is not needed for anything else).

## Install

Copy `dexter.dll` to the game's `mods\` folder. Done.

On first start DEXTER writes `mods\dexter.ini` (settings, keys, progress) and `mods\dexter.log`.
On the first start the language follows Windows: Turkish Windows starts in Turkish, any other in English.
To change it later: the menu row **SETTINGS > DİL / LANGUAGE** (applies at once), or `lang=en` / `lang=tr` under `[hud]` in `dexter.ini`.

With [VISE](https://github.com/letilav0/VISE) (written against VISE 0.6.2), the game's phone gets a **DEXTER app**, red on black. Open the phone and pick the DEXTER tile on its home screen: the phone's own display shows the menu's case files tab, the Code rows (rule, suspicion, detective, blood), every open case with its sin, pay and distance, and the one you are tracking in red. **Keys in the app:** ↑/↓ pick a case, Enter tracks it or lets it go, → opens the **blood slide box**, ← goes back (box, files, the phone's home screen). The phone does not see these keys while the app is open. With a pad, A on the tile goes through the cases and the box one by one. Moving off the tile or closing the phone gives the display back. `[rules] phone_app=0` in `dexter.ini` takes it out. Without VISE the app is skipped and everything else works.

DEXTER works next to VISE: both hook the game's text lookup; with VISE loaded, DEXTER waits for VISE's hook and goes in front of it, so VISE's game UI and DEXTER's blip names both work. `dexter.log` says which way it went (`text hook:` lines).

While a case is tracked, the satnav draws a **GPS route** to it (to its map marker), and takes it off when you get there or stop tracking. `[rules] gps_route=0` turns it off.

## Keys

| Key | Action |
|---|---|
| F1 | Menu open / close |
| F2 | HUD on / off |
| F3 | Teleport to the kill room |
| F4 | Set the kill room here |
| Home | GPS to the kill room |
| End | Seat the target in the car (rear) |
| K | Pick the nearest NPC as target |
| J | Action: SHRED / pick up / load / throw |
| ← → ↑ ↓ Enter | Move in the menu, select |

All keys can be changed in `dexter.ini` under `[keys]`. The host's own keys (F5–F10, F12, G, H, X) are left alone.

## The loop

1. **Set the room.** Stand where the work happens and press F4.
2. **Pick a target.** K selects the identified person near you, else the one you look at or the nearest NPC. The clock starts.
3. **Bring it in.** Seat it in the car (End) or teleport (F3), and finish it in the room.
4. **SHRED.** J at the body turns it into 4 bags.
5. **Move the bags.** Pick up, load the trunk, drive to the lake, load the boat.
6. **Throw.** Head out on the boat and throw all 4 bags. That is one slay, and you get paid.

Witnesses who see you within 20 m call the police, so work at night and keep your back to the wall.

## Levels & Economy

- **Levels 1–10.** One level every 3 slays. Higher levels bring more stars per witness, a longer police search, patrols, double contracts and a one-time achievement.
- **Pay.** $250 per job, +$500 clean (no witness, no star), +$300 under 5 minutes, −$100 per witness, −$200 when late. Clean streaks multiply the pay x2, then x3.
- **Random events.** Rain, rush client, special order, hot zone, quiet night: each changes the pay or the witness rules for one job.
- **DEXTER MARKET.** Permanent gear (gloves, silencer, wide trunk, phone), weapon upgrades (knife, silenced pistol, rifle) and supplies (bribe, extra time, cleaner, insurance).
- Records and the last victims are in the HISTORY tab. The full list is in `mods\dexter_history.txt`.

## The Code, stalking and the detective

- **Case files (CASES tab).** Up to 3 files at a time: a name, a sin, a reward and a search circle on the map. Each file is a real person somewhere in the city. Pick one to track; with the **Code rule** on, killing anyone who is not on the board halves the pay, costs $300 and adds suspicion.
- **Stalking.** Inside the circle, stay 12–45 m from the right person for 20 s without being seen. The trail meter only fills near the real one, so it works as hot/cold. Once identified, a **GUILTY** label appears over their head and the file pays +$300 more. If they turn and see you within 20 m, you lose trail and gain suspicion.
- **Blood.** SHRED leaves blood at the scene, the first trunk load leaves blood in the trunk. Press J next to it for 4 s to clean. Blood still there when the job ends costs $150 and suspicion each.
- **Blood slides.** Kill someone from a case file and their blood is worth a slide. The first J after the SHRED takes the slide, before the bags; once the bags are off the spot, J cleans the blood. Each slide keeps the name, the sin and the date; see the box in the HISTORY tab or in the phone app. Innocents give none, and a slide not taken before the job ends (or before the second target's SHRED) is lost. All of them are in `mods\dexter_slides.txt`.
- **M99 needle.** $400 in the market, 5 at most, the first one is free. Walk up to an identified person (or your target) **from behind** and press J: they sleep for 5 minutes, without a shot. J next to a car puts them in the back, J near your room carries them in, J in the room finishes it. If they face you, the needle is seen (+5 suspicion) and not used. If they wake up, +10.
- **The room on plastic.** J at the room's point lays plastic (5 s). The next SHRED there leaves no blood and pays +$400. The slide can still be taken. One kill per plastic.
- **K picks the identified person first** when one is within 25 m; press it again for someone else.
- **Rain** washes the scene in about a minute and a half (not indoors). A slide you did not take goes with it.
- **The bay.** A bag thrown less than 120 m (by boat) from where you loaded the boat may be found 4–8 minutes later: news and suspicion. After 4 the press has a name for you.
- **Slide ranks.** 5 slides: Careful, +$1000. 10: Collector, +$2500 and 10% off in the market. 20: Archivist, +$6000 and 20% off.
- **Inner voice.** Short thoughts at the right moments. SETTINGS tab or `[rules] inner_voice=0` turns it off.
- **Suspicion and the detective.** Witnesses, late jobs, innocents and blood raise suspicion (0–100); clean jobs lower it. At 100 a detective tails your next job. Stay 200 m away for 20 s to lose him. If he is within 8 m for 3 s while you carry evidence, the job burns: −$1000 and the police.
- **Begging, police look away.** An identified suspect raises their hands and begs when you walk up to them. Market: **Police look away** ($2500) keeps your wanted level at 0 for 5 minutes; not while you are wanted. K picks the person the game says you are aiming at, if any.
- **Map blips.** Each open case file shows a named marker that follows the person (the search area only if the person cannot be found), and the detective shows as a red blip that follows him. They are made on a game script thread (see Credits); `[rules] map_blips=0` in the ini turns them off.

## Credits

The aim target, the hands-up task and the 5-minute police look-away follow what [PandaMart](https://github.com/Leering/PandaMart) (Leering, MIT licence) found on this same game build: native addresses and argument shapes. No PandaMart code is copied; DEXTER's C is written anew.

The script-thread hook uses what [VISE](https://github.com/letilav0/VISE) (MIT licence) documented: scrThread_interp, its caller, the script-thread TLS fields and the native result buffer size, and how to give a blip free text through the game's text lookup. The phone app's tile, pick and picture go through VISE's game UI table; `src/dexter_vise.h` repeats that table's layout from VISE's headers (`tests/test_vise_abi.c` checks every offset against them). No VISE code is copied. How to put a screen of one's own on the phone in the player's hand and draw into it, and the satnav's script route form, were shown by VICEHUSTLING 1.4.1 by sylvester (CC BY-NC 4.0); DEXTER's code for them is its own.

The game's hint box and clock come from addresses and byte patterns published in Z-ROX, the mod runtime of VITrainer, as shipped in [Vice City Studio](https://github.com/DVS-code/Vice-City-Studio) (GPL-3.0). Only these facts are used; no Z-ROX code is copied.

The red entity blip uses the blip style and modifier hashes that [cop-blips](https://github.com/PhialsBasement/cop-blips) found; none of its code is used.

## Screenshots

![HUD, target picked](docs/screenshot-hud.png)
*The HUD while a job is open: target, corpse, bag states, slays, level, police, gear.*

![Bags, dock and boats](docs/screenshot-lake.png)
*Four bags at the dock: pick up, load the trunk, drive to the water.*

![DEXTER MARKET](docs/screenshot-market.png)
*The MARKET tab: permanent gear, weapon upgrades, supplies.*

## Known limitations

- Only build 1.0.2.1 is supported. Other builds will not hook, and DEXTER stays read-only.
- The overlay is a window above the game: use windowed or borderless mode. Exclusive fullscreen hides it.
- Witness counting is a heuristic (distance, height, facing). Near water it can still count more peds than you see.
- Police stars are set and cleared through the game. The game's own police can add stars on its own, outside DEXTER's rules.
- If the game clock can not be read, it has to be confirmed once in the STATUS tab.
- The history file keeps short ASCII Turkish tags (`sure`, `tanik`) in both languages.
- The log (`dexter.log`) is English only, for debugging.

## Disclaimer

Grand Theft Auto, GTA VI and GTA V are trademarks of Take-Two Interactive and Rockstar Games.
This project is not affiliated with or endorsed by them. No game files are included.

---

## Türkçe

**DEXTER**, şehri bir gece vardiyasına çeviriyor: hedefi seç, sessizce hallet, süre bitmeden her izi yok et.
Temiz iş para getirir. Dikkatsiz iş tanık ve polis getirir. Kazandığın para DEXTER MARKET'te harcanır.

**Gereksinimler:** GTA VI Xbox build 1.0.2.1, LARP (ya da VIctory/darner) altında. Sadece Windows. **VISE isteğe bağlıdır:** `dexter.dll` kendi başına çalışır; VISE sadece oyunun telefonuna DEXTER uygulamasını ekler, başka hiçbir şey için gerekmez.

**Kurulum:** `dexter.dll` dosyasını oyunun `mods\` klasörüne kopyala. Bu kadar.
Dil ilk açılışta Windows diline göre seçilir: Türkçe Windows ise Türkçe, değilse İngilizce.
Sonradan değiştirmek için: menüde **AYAR > DİL / LANGUAGE** satırı (anında uygulanır) ya da `dexter.ini` içinde `[hud]` altında `lang=tr` / `lang=en`.

**Tuşlar:** F1 menü · F2 HUD · F3 odaya ışınla · F4 odayı kur · Home odaya GPS · End araca oturt · K hedef seç · J işlem (SHRED / al / koy / at).
Hepsi `dexter.ini` içindeki `[keys]` bölümünden değiştirilebilir.

**Döngü:**
1. F4 ile odayı kur.
2. K ile hedef seç; süre başlar.
3. Hedefi odaya getir (End ile araba ya da F3 ile ışınlanma).
4. J ile SHRED: ceset 4 torba olur.
5. Torbaları bagaja koy, göle sür, tekneye yükle.
6. Tekneyle açıl, 4 torbayı da at. Slay +1, para hesaba.

**Seviye ve ekonomi:**
- 10 seviye var, her 3 slay'de bir atlanır.
- İş başına $250. Temiz iş +$500, 5 dakika altı +$300, tanık başına −$100, geç kalma −$200.
- Temiz seri ödemeyi x2 ve x3 yapar.
- Rastgele olaylar o işin kurallarını değiştirir.
- Market'te kalıcı ekipman, silah yükseltmeleri ve sarf malzemeleri satılır.

**Kod, iz sürme, dedektif:**
- **DOSYA sekmesi:** 3 dosya; her biri şehirde gerçek bir kişi. Birini takibe al, bölgesi haritada işaretlenir. Kod kuralı açıkken dosyada olmayan birini öldürmek ödemeyi yarıya indirir, −$300 ve şüphe getirir.
- **İz sürme:** Bölgede doğru kişiye 12–45 m mesafede 20 sn görünmeden kal. Sayaç sadece gerçek kişinin yakınında dolar (sıcak/soğuk). Dolunca başının üstünde **SUÇLU** yazar ve dosya +$300 fazla öder.
- **Kan:** SHRED olay yerinde, ilk bagaj yüklemesi bagajda kan bırakır. Yanında 4 sn J ile temizle. İş bittiğinde kalan her iz −$150 ve şüphe.
- **Kan lamı:** Dosyadaki birini öldürünce kanından lam alabilirsin. SHRED'den sonraki ilk J lamı alır, torbalar ondan sonra gelir; torbaları oradan kaldırınca J kanı temizler. Lam isim, suç ve tarihle kutuya girer; kutu GEÇMİŞ sekmesinde ve telefon uygulamasında. Masumdan lam çıkmaz. İş bitmeden (ya da ikinci hedefin SHRED'inden önce) almazsan kaybolur. Hepsi `mods\dexter_slides.txt` içinde.
- **M99 iğnesi:** Markette $400, en fazla 5 tane, ilki bedava. Tanıdığın kişiye (ya da hedefine) **arkadan** yaklaşıp J'ye bas: 5 dakika sessizce uyur. Yanında araba varken J arkaya koyar, odana yakınken J içeri taşır, odada J işi bitirir. Sana bakıyorsa iğneyi görür (şüphe +5), iğne harcanmaz. Uyanırsa şüphe +10.
- **Naylonlu oda:** Oda noktasında J naylon serer (5 sn). Orada yapılan sonraki SHRED kan bırakmaz ve +$400 öder. Lam yine alınır. Her naylon bir kişilik.
- **K önce tanıdığın kişiyi seçer** (25 m içindeyse). Başkası için bir daha bas.
- **Yağmur** olay yerindeki kanı yaklaşık bir buçuk dakikada temizler (bina içinde değil). Almadığın lam da gider.
- **Körfez:** Tekneye yüklediğin yerden 120 m uzaklaşmadan atılan torba 4–8 dakika sonra bulunabilir: haber ve şüphe. 4 torbadan sonra basın sana isim takar.
- **Lam unvanları:** 5 lam Titiz, +$1000. 10 lam Koleksiyoncu, +$2500 ve markette %10 indirim. 20 lam Arşivci, +$6000 ve %20 indirim.
- **İç ses:** Doğru anlarda kısa düşünceler. AYAR sekmesinden ya da `[rules] inner_voice=0` ile kapanır.
- **Şüphe ve dedektif:** Şüphe 100 olunca sıradaki işte bir dedektif peşine düşer. 20 sn boyunca 200 m uzak dur, ekersin. Kanıt üzerindeyken 8 m'de 3 sn yakalarsa iş yanar: −$1000 ve polis.
- **Yalvarma, polis görmezden gelsin:** Tanınmış şüpheli yanına gelince ellerini kaldırıp yalvarır. Market: **Polis görmezden gelsin** ($2500) 5 dakika aranma seviyeni 0 tutar; aranırken alınamaz. K, oyunun nişan aldığın kişi dediği kişiyi seçer. Bu kısım PandaMart'ın (Leering, MIT) bulgularına dayanır.
- **Harita işaretleri:** Açık her dosyanın kişisinin üstünde, onu takip eden ve adını taşıyan bir işaret (kişi bulunamazsa arama bölgesinde), dedektifin üstünde de onu takip eden kırmızı bir işaret görünür. Kapatmak için ini'de `[rules] map_blips=0`.
- **Telefon uygulaması (VISE ile):** VISE kuruluysa telefonun ana ekranında kırmızı-siyah bir **DEXTER uygulaması** var. Telefonu aç, DEXTER kutucuğunu seç: telefonun kendi ekranında menüdeki DOSYA sekmesi görünür; Kod satırları (kural, şüphe, dedektif, kan izi), her açık dosya suçu, ödülü ve uzaklığıyla, takip ettiğin dosya kırmızı. **Uygulamadaki tuşlar:** ↑/↓ dosya seçer, Enter takibe alır ya da bırakır, → **kan lamı kutusunu** açar, ← geri gider (kutu, dosyalar, telefonun ana ekranı). Uygulama açıkken telefon bu tuşları görmez. Gamepad'de kutucukta A, dosyaları ve kutuyu sırayla gezer. Kutucuktan çıkınca ya da telefonu kapatınca ekran telefona geri verilir. Kapatmak için ini'de `[rules] phone_app=0`. VISE yoksa uygulama atlanır, diğer her şey çalışır.
- **GPS rotası:** Bir dosyayı takip ederken navigasyon ona (haritadaki işaretine) yol çizer; vardığında ya da takibi bırakınca kalkar. Kapatmak için `[rules] gps_route=0`.

**Bilinen kısıtlar:**
- Sadece 1.0.2.1 desteklenir.
- Overlay pencereli ya da kenarlıksız modda görünür.
- Tanık sayımı tahmine dayanır.
- Oyunun kendi polisi DEXTER'dan bağımsız yıldız verebilir.
- Log sadece İngilizce.

**Yasal not:** Grand Theft Auto, GTA VI ve GTA V, Take-Two Interactive ve Rockstar Games'in ticari markalarıdır.
Bu proje onlarla bağlantılı değildir ve onlar tarafından onaylanmamıştır. Hiçbir oyun dosyası içermez.
